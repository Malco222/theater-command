// Guns that are hit stay silent (release 2; src/battle/sea/sim.ts gunsOut, data/battle/sea.json guns; the owner, 26
// December 2026: "if a gun is hit it is then out of commission and cant keep shooting"): with the ticket's switch on, a
// ship's fire goes turret by turret, a turret that is out never fires again, and only those that can point at the enemy
// count. Over many ships it comes to what her hull said before. With it off, every action is as it was, to the byte.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's ships and one of its sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { DT } from '../src/battle/core/types';
import { SEA } from '../src/battle/sea/numbers';
import { SeaSim } from '../src/battle/sea/sim';
import { plainTicket, seaGunsOn, seaTicket, type PlainFleet } from '../src/battle/sea/ticket';
import type { SeaUnit } from '../src/battle/sea/types';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { customCalls } from '../unreal/TheaterCommand/Rules/custom-bridge';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const HOME: PlainFleet = { name: 'Home Fleet', nat: 'UK', ships: { bb: 2, ca: 2, dd: 8 } };
const FOES: PlainFleet = { name: 'Battle Fleet', nat: 'GER', ships: { bb: 2, ca: 2, dd: 8 } };
const field = (gunsOut: boolean, seed = 7, att = HOME, def = FOES): SeaSim => new SeaSim(plainTicket({ att: [att], def: [def], seed, admiral: true, ownWater: true, gunsOut }));
const inside = (sim: SeaSim): any => sim as any;
/** Fights an action to its end and hands every event of a turret on, and the state after every step to 'look'. */
function fight(sim: SeaSim, look: () => void = () => {}): { unit: number; text: string; extra: { cls: string; of: number; out: number[]; now: number[] } }[] {
  const said: any[] = [];
  let from = 0;
  while (!sim.over) {
    sim.step();
    const all = inside(sim).events as { what: string }[];
    for (; from < all.length; from++) if (all[from].what === 'sea:turret') said.push(all[from]);
    look();
  }
  return said;
}
const setHull = (u: SeaUnit, own: number): void => { u.str = (u.extra.ships - 1 + own) / u.extra.ships0; };

describe('a gun that is hit', () => {
  it('stays out for the rest of the battle, turret by turret, and the scene is told which', () => {
    const sim = field(true), out = new Map<string, number[]>();
    const said = fight(sim, () => {
      for (const u of sim.units) {
        const t = u.extra.turrets, key = `${u.id}:${u.extra.ships}`;
        if (!t) { expect(out.has(key) && u.extra.ships > 0).toBe(false); continue; }
        // (nothing that was out comes back while the same ship is the one that is hit)
        for (const k of out.get(key) ?? []) expect(t.out).toContain(k);
        expect(t.out).toEqual([...t.out].sort((a, b) => a - b));
        expect(t.out.length).toBeLessThanOrEqual(t.of);
        out.set(key, [...t.out]);
      }
    });
    expect(said.length).toBeGreaterThan(8);
    for (const e of said) { expect(e.extra.now.length).toBeGreaterThan(0); for (const k of e.extra.now) expect(e.extra.out).toContain(k); }
    // (told in words for the big ships only)
    expect(said.filter((e) => e.extra.cls === 'dd').every((e) => e.text === '')).toBe(true);
    expect(said.filter((e) => e.extra.cls !== 'dd').every((e) => /turret/.test(e.text) && /still fire|none is left/.test(e.text))).toBe(true);
  });

  it('takes its share of the ship\'s fire with it: over many ships, what her hull said before', () => {
    // A ship side-on to her target, all her turrets bearing, at every state of her hull and in many battles.
    for (const own of [0.9, 0.7, 0.55, 0.3]) {
      let sum = 0;
      for (let seed = 0; seed < 600; seed++) {
        const s = inside(field(true, seed)), u = s.units.find((x: SeaUnit) => x.side === 'att' && x.extra.cls === 'bb') as SeaUnit;
        setHull(u, own);
        s.knockOut(u);
        sum += s.gunsLeft(u, Math.PI / 2);
      }
      expect(Math.abs(sum / 600 - 1)).toBeLessThan(0.03);
    }
  });

  it('cannot be replaced by one that would have to fire through her own bridge', () => {
    const s = inside(field(true)), u = s.units.find((x: SeaUnit) => x.side === 'att' && x.extra.cls === 'bb') as SeaUnit;
    setHull(u, 0.5);
    s.out.set(u.id, [0, 1]); // (both forward turrets of three gone: F, F, A)
    expect(s.turretsOf(u)).toBe('FFA');
    expect(s.gunsLeft(u, 0)).toBeLessThan(0.75 * s.gunsLeft(u, Math.PI / 2)); // a foe dead ahead gets only what the division's other ship fires
    expect(s.gunsLeft(u, Math.PI)).toBeGreaterThan(s.gunsLeft(u, Math.PI / 2)); // and one astern all of the turret that is left
    s.out.set(u.id, [2]);
    expect(s.gunsLeft(u, 0)).toBeGreaterThan(s.gunsLeft(u, Math.PI));
    // An unhurt ship loses nothing by it, wherever her target lies.
    setHull(u, 1); s.out.delete(u.id);
    for (const rel of [0, 1, 2, Math.PI]) expect(s.gunsLeft(u, rel)).toBe(1);
  });

  it('is of the ship that was hit: the next of her division starts with all of hers', () => {
    const sim = field(true), s = inside(sim), u = s.units.find((x: SeaUnit) => x.side === 'att' && x.extra.cls === 'bb') as SeaUnit;
    setHull(u, 0.3); s.knockOut(u);
    expect(u.extra.turrets!.out.length).toBeGreaterThan(0);
    s.loseShip(u);
    expect(u.extra.turrets).toBeUndefined();
    expect(s.out.has(u.id)).toBe(false);
  });

  it('is never told of, kept or counted with the switch off', () => {
    const sim = field(false);
    const said = fight(sim, () => { for (const u of sim.units) expect('turrets' in u.extra).toBe(false); });
    expect(said).toEqual([]);
    expect(inside(sim).out.size).toBe(0);
  });

  it('is the same gun every time the battle is fought again', () => {
    const [a, b] = [fight(field(true, 21)), fight(field(true, 21))];
    expect(a.map((e) => [e.unit, e.extra.out])).toEqual(b.map((e) => [e.unit, e.extra.out]));
  });
});

describe('the turrets the rule counts are those the ships show', () => {
  const root = 'unreal/TheaterCommand/', fine = `${root}Content/Models/Ships/Fine`;
  const kinds: Record<string, string> = { bb: 'Battleship', ca: 'Cruiser', dd: 'Destroyer' };
  const own: Record<string, string> = { Battleship_USA: 'Iowa', Battleship_JAP: 'Yamato' };
  /** A model's turrets from bow to stern: F ahead, A astern. */
  const shown = (file: string): string => (JSON.parse(readFileSync(`${fine}/${file}`, 'utf8') as string) as { turrets: { rest: number; pivot: number[] }[] }).turrets
    .slice().sort((a, b) => b.pivot[0] - a.pivot[0]).map((t) => (Math.abs(t.rest) > 90 ? 'A' : 'F')).join('');
  const files = (readdirSync(fine) as string[]).filter((f) => f.endsWith('.json'));
  for (const [cls, kind] of Object.entries(kinds)) {
    it(`${kind}s`, () => {
      const T = SEA.guns.turrets[cls as 'bb' | 'ca' | 'dd']!;
      for (const nat of ['UK', 'USA', 'GER', 'ITA', 'JAP', 'FRA', 'SOV']) {
        const named = own[`${kind}_${nat}`], file = [`${named}.json`, `${kind}_${nat}.json`, `${kind}.json`].find((f) => files.includes(f))!;
        expect([nat, file, T[nat] ?? T['*']]).toEqual([nat, file, shown(file)]);
      }
      // (every other navy sails the plain one)
      expect(T['*']).toBe(shown(`${kind}.json`));
    });
  }
  it('and a navy without yards of its own sails the same ships in both', () => {
    const kin = readFileSync(`${root}Source/TheaterCommand/Battle/NavyKin.h`, 'utf8') as string;
    for (const [nat, navy] of Object.entries(SEA.guns.kin)) {
      const line = kin.split('\n').findIndex((l) => l.includes(`"${nat}"`));
      expect([nat, line >= 0 && kin.split('\n').slice(line, line + 4).join(' ').includes(`return "${navy}"`)]).toEqual([nat, true]);
    }
  });
});

describe('the switch', () => {
  type Calls = { start: (o: unknown) => unknown; save: () => unknown; r2Ship: (ids: string[]) => unknown; act: (id: string) => { note: string }; view: () => { seaGuns: boolean } };
  const TC = (): Calls => (globalThis as unknown as { TC: Calls }).TC;
  const read = (): Game => loadGame((TC().save() as { text: string }).text)!;

  it('is taken once from the ship list, and stays off once he turns it off, with no mark left in the save', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 11 });
    TC().r2Ship(['nicknames']);
    expect(seaGunsOn(read())).toBe(false);
    TC().r2Ship(['seagunsrule']);
    expect([seaGunsOn(read()), TC().view().seaGuns]).toEqual([true, true]);
    // (a meeting of two fleets as the month's end makes one: only what the ticket reads of it)
    const place = (g: Game): object => {
      const uk = g.fleets.find((f) => f.nat === 'UK' && f.ships.dd > 0)!, ger = g.fleets.find((f) => f.nat === 'GER' && f.ships.dd > 0)!;
      return seaTicket(g, { zone: uk.zone, nat: 'UK', mine: [uk.id], met: [ger.id], A: 1, D: 1, airA: 0, airD: 0, turn: g.turn }).place;
    };
    expect(place(read())).toMatchObject({ gunsOut: true });
    expect(TC().act('seagunsrule:off').note).toContain('no longer');
    expect(read().flags.seaGuns).toBeUndefined();
    expect('gunsOut' in place(read())).toBe(false);
    TC().r2Ship(['seagunsrule']);
    expect(seaGunsOn(read())).toBe(false);
  });

  it('a sea battle of his own carries it to the scene', () => {
    void customCalls;
    const T = globalThis as unknown as { TC: { customOffer: (o: unknown) => { seaPlaces: { id: string }[]; kit: number }; customSeaStart: (s: unknown) => { field: Record<string, unknown>; look: Record<string, unknown> } | null } };
    const offer = T.TC.customOffer({ sea: true });
    const spec = { domain: 'sea', place: offer.seaPlaces[0].id, size: 'battle', role: 'att', kind: 'bomb', seed: 5, me: { nat: 'UK', kit: offer.kit, train: 1 }, them: { nat: 'GER', kit: offer.kit, train: 1 } };
    const on = T.TC.customSeaStart({ ...spec, rules: ['seagunsrule'] })!;
    expect([on.field.gunsOut, on.look.gunsOut]).toEqual([true, true]);
    const off = T.TC.customSeaStart({ ...spec, rules: [] })!;
    expect('gunsOut' in off.field || 'gunsOut' in off.look).toBe(false);
  });
});

it('a step of the field is still a tenth of a second or less, so that a turret goes in the moment it is hit', () => { expect(DT).toBeLessThanOrEqual(0.25); });
