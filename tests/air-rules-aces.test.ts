// Aces and veteran bomber crews (switch 'aces', src/battle/air/aces.ts; Brian, 11 December 2026: "some way to see when
// an ace is in the battle or a veteran bombing crew ... they should also perform better ... distinct difference"). Off,
// nothing of them. On, a fighter group's best pilots come from its record, are named, score at many times a common
// pilot's rate, are painted on the group's lead aircraft (extra.ace, which the 3D game reads), are told when they score
// and if they fall, and the campaign keeps their records; a veteran crew's box shoots better and is hit less. Each side's
// whole is the raid card's.
import { afterEach, describe, expect, it } from 'vitest';
import { AirSim } from '../src/battle/air/sim';
import { airRules, airRulesOff } from '../src/battle/air/rules';
import { ACES, aceLeft, aceLines, aceName, aceRate, acesOf, bookAces } from '../src/battle/air/aces';
import { foughtAir } from '../src/battle/air/ticket';
import type { AirPlace } from '../src/battle/air/types';
import type { FieldTicket } from '../src/battle/core/types';
import type { Game } from '../src/campaign/types';

type Ticket = FieldTicket<AirPlace>;
interface Spread { bremen: (escorted: boolean, defence?: number, prep?: (g: Game) => void) => { g: Game; t: Ticket; at: { x: number; y: number } } }
const spread = (): Promise<Spread> => import(/* @vite-ignore */ ['..', 'tools', 'air-record', 'spread'].join('/')) as Promise<Spread>;

/** The stock film's raid with records: the defence's Geschwader 600 victories, the escort's group 200, the bombers 20 missions. */
const seasoned = (g: Game): void => {
  for (const f of g.airFleets) {
    if (f.nat === 'GER' && f.ftr > 0) f.rec = { ...(f.rec ?? {}), saved: 600 };
    if (f.nat === 'UK' && f.ftr > 0) f.rec = { ...(f.rec ?? {}), kills: 200 };
    if (f.nat === 'UK' && f.bmr > 0) f.rec = { ...(f.rec ?? {}), missions: 20 };
  }
};
const fly = (t: Ticket, seed: number): AirSim => {
  const s = new AirSim({ ...t, seed }, { show: true });
  s.ai.att = true; s.ai.def = true;
  let g = 0;
  while (!s.over && g++ < 200_000) s.step();
  return s;
};

afterEach(() => airRulesOff());

describe('aces from the record', () => {
  it("a group's best pilots by their shares of its victories, aces from five; named in their air force's way, the same each time", async () => {
    const { bremen } = await spread();
    const { g } = bremen(true, 1, seasoned);
    const jg = g.airFleets.find((f) => f.nat === 'GER' && f.ftr > 0 && f.rec?.saved === 600)!;
    const A = acesOf(g, jg, 'GER');
    expect(A.map((a) => a.kills)).toEqual([24, 21, 18]);
    expect(A[0].name).toMatch(/^(Lt\.|Oblt\.|Hptm\.|Fw\.|Ofw\.) \w+ \w+$/);
    expect(acesOf(g, jg, 'GER')).toEqual(A);
    // A green group has none.
    expect(acesOf(g, { ...jg, rec: { saved: 100 } }, 'GER')).toEqual([]);
    // The rate: ten times a common pilot's at five, more for more, never past the most.
    expect(aceRate(5)).toBe(ACES.rate.r0);
    expect(aceRate(1000)).toBe(ACES.rate.rMax);
    expect(aceName('CAN', 'x')).toBe(aceName('UK', 'x'));
  });

  it("the campaign keeps what they score; one killed leaves his place to a new man, who starts from nothing", async () => {
    const { bremen } = await spread();
    const { g } = bremen(true, 1, seasoned);
    const jg = g.airFleets.find((f) => f.nat === 'GER' && f.ftr > 0 && f.rec?.saved === 600)!;
    const [a0, a1] = acesOf(g, jg, 'GER');
    bookAces(g, [{ corps: jg.id, slot: 0, name: a0.name, scored: 3, fell: false, back: false }, { corps: jg.id, slot: 1, name: a1.name, scored: 1, fell: true, back: false }]);
    const B = acesOf(g, jg, 'GER');
    expect(B[0]).toMatchObject({ name: a0.name, kills: 27 });
    // The second slot's new man has nothing yet; the third is as he was.
    expect(B.map((a) => a.slot)).toEqual([0, 2]);
    jg.rec = { ...jg.rec, saved: 600 + 200 };
    expect(acesOf(g, jg, 'GER').find((a) => a.slot === 1)).toMatchObject({ kills: 7 });
    expect(acesOf(g, jg, 'GER').find((a) => a.slot === 1)!.name).not.toBe(a1.name);
  });

  it("the after card's lines", () => {
    expect(aceLines({ aces: [
      { corps: 1, slot: 0, name: 'Hptm. Karl Brandt', scored: 2, fell: false, back: false, group: 'I./JG 1', kills: 26 },
      { corps: 1, slot: 1, name: 'Lt. Hans Vogel', scored: 0, fell: true, back: false, group: 'II./JG 1', kills: 12 },
    ], vets: { flew: 9, lost: ['Lucky Lady (19 missions)'] } })).toEqual([
      'Aces: Hptm. Karl Brandt (I./JG 1) shot down 2, now 26.',
      'Killed: Lt. Hans Vogel (II./JG 1), 12 victories.',
      'Veteran crews: 9 flew, 8 came home; lost Lucky Lady (19 missions).',
    ]);
    // Those who scored nothing together at the end; a big raid's lost crews: four by name, the rest as a number.
    const idle = (name: string) => ({ corps: 2, slot: 0, name, scored: 0, fell: false, back: false, group: 'JG 2', kills: 9 });
    expect(aceLines({ aces: [idle('Ofw. Karl Stein'), idle('Lt. Jan Roth'), { corps: 1, slot: 0, name: 'Hptm. Karl Brandt', scored: 2, fell: false, back: false, group: 'I./JG 1', kills: 26 }],
      vets: { flew: 90, lost: Array.from({ length: 79 }, (_, k) => `2-${k} (25 missions)`) } })).toEqual([
      'Aces: Hptm. Karl Brandt (I./JG 1) shot down 2, now 26; Ofw. Karl Stein (JG 2) and Lt. Jan Roth (JG 2) scored nothing.',
      'Veteran crews: 90 flew, 11 came home; lost 2-0 (25 missions), 2-1 (25 missions), 2-2 (25 missions), 2-3 (25 missions) and 75 more.',
    ]);
    // A great raid's aces: the three best by name, the others in one figure.
    const ace = (name: string, scored: number) => ({ corps: 3, slot: 0, name, scored, fell: false, back: false, group: 'JG 3', kills: 20 + scored });
    expect(aceLines({ aces: [ace('A', 1), ace('B', 9), ace('C', 2), ace('D', 4), ace('E', 1), idle('F'), idle('G'), idle('H'), idle('I')], vets: { flew: 0, lost: [] } })).toEqual([
      'Aces: B (JG 3) shot down 9, now 29, D (JG 3) shot down 4, now 24, C (JG 3) shot down 2, now 22 and 2 others shot down 2 between them; 4 scored nothing.',
    ]);
    // What the veteran crews' own gunners brought down, where they did.
    expect(aceLines({ aces: [], vets: { flew: 9, lost: [], shot: 3 } })).toEqual(['Veteran crews: 9 flew, 9 came home, their gunners shot down 3.']);
  });
});

describe('the Bremen raid with the switch', () => {
  it('off: no ace on the ticket or the view, no line, nothing handed back', async () => {
    const { bremen } = await spread();
    const { t } = bremen(true, 1, seasoned);
    expect(t.place.aces).toBeUndefined();
    const s = fly(t, t.seed);
    expect(s.units.some((u) => (u.extra as { ace?: unknown })?.ace || (u.extra as { vets?: unknown })?.vets)).toBe(false);
    expect(s.history().some((e) => e.what === 'air:ace' || e.what === 'air:vet')).toBe(false);
    expect(s.outcome().aces).toBeUndefined();
  });

  it("on: the aces fly painted on their groups' lead aircraft, are told as they score, and go back to the campaign and onto the after card", async () => {
    const { bremen } = await spread();
    airRules({ aces: true, units: true });
    const { t } = bremen(true, 1, seasoned);
    expect(Object.values(t.place.aces!).flat().length).toBe(6);
    const s = fly(t, t.seed);
    // With the units, a Geschwader's aces are shared over its Gruppen.
    const painted = s.units.filter((u) => (u.extra as { ace?: unknown })?.ace).map((u) => u.name);
    expect(painted).toEqual(expect.arrayContaining(['I./JG 1', 'II./JG 1', 'III./JG 1', '354th Fighter Group']));
    const said = s.history().filter((e) => e.what === 'air:ace');
    expect(said.length).toBeGreaterThan(0);
    expect(said[0].text).toMatch(/ of (I|II|III)\.\/JG 1 shoots down | of the 354th Fighter Group shoots down /);
    const o = s.outcome();
    expect(o.aces!.seen.length).toBe(6);
    expect(o.aces!.seen.reduce((t2, a) => t2 + a.scored, 0)).toBe(said.filter((e) => (e.extra as { ace: { scored?: boolean } }).ace.scored).length);
    expect(o.aces!.told[0]).toMatch(/^Aces: /);
    expect(foughtAir(o).aces).toEqual(o.aces);
    // The box carries its veteran crews for its tag.
    expect(s.units.some((u) => u.air === 'bmr' && ((u.extra as { vets?: number }).vets ?? 0) > 0)).toBe(true);
  });

  it("on: an ace scores at many times a common pilot's rate, and the sides' losses stay the card's", async () => {
    const { bremen } = await spread();
    const { t: t0 } = bremen(true, 1, seasoned);
    airRules({ aces: true });
    const { t } = bremen(true, 1, seasoned);
    let aceKills = 0, groupKills = 0, aces = 0, pilots = 0;
    const lost = { on: { b: 0, d: 0 }, off: { b: 0, d: 0 } };
    const N = 16;
    for (let k = 0; k < N; k++) {
      const seed = (t.seed + k * 7919) >>> 0;
      const s = fly(t, seed), o = s.outcome();
      for (const e of s.history()) {
        if (e.what !== 'air:lost' || e.side !== 'att' || (e.extra as { air?: string }).air !== 'bmr') continue;
        groupKills++;
      }
      const jgAces = o.aces!.seen.filter((a) => t.def.forces.some((f) => f.corps === a.corps));
      aceKills += jgAces.reduce((x, a) => x + a.scored, 0);
      aces = jgAces.length; pilots = t.def.forces.reduce((x, f) => x + f.men, 0);
      lost.on.b += o.groups.filter((x) => x.side === 'att').reduce((x, r) => x + r.lostBmr, 0);
      lost.on.d += o.groups.filter((x) => x.side === 'def').reduce((x, r) => x + r.lostFtr, 0);
      airRulesOff();
      const o0 = fly(t0, seed).outcome();
      airRules({ aces: true });
      lost.off.b += o0.groups.filter((x) => x.side === 'att').reduce((x, r) => x + r.lostBmr, 0);
      lost.off.d += o0.groups.filter((x) => x.side === 'def').reduce((x, r) => x + r.lostFtr, 0);
    }
    // Three aces in 161 pilots: by head they would get under 2% of the Geschwader's bombers; at their rates, over 10%.
    expect(aces).toBe(3);
    expect(aceKills / groupKills).toBeGreaterThan(0.1);
    expect(aces / pilots).toBeLessThan(0.02);
    // The sides' losses within a tenth of the battle without aces.
    expect(Math.abs(lost.on.b - lost.off.b) / lost.off.b).toBeLessThan(0.1);
    expect(Math.abs(lost.on.d - lost.off.d) / lost.off.d).toBeLessThan(0.15);
  }, 300_000);

  it("on: no pilot brings down more than his guns can, even in a slaughter; his group's other pilots get the rest", async () => {
    const { bremen } = await spread();
    airRules({ aces: true });
    // (bombers alone, and every group's record long: the raid on which one ace was credited with 26)
    const { t } = bremen(false, 1, seasoned);
    let best = 0, scored = 0, lost = 0;
    for (let k = 0; k < 8; k++) {
      const o = fly(t, (t.seed + k * 7919) >>> 0).outcome();
      for (const a of o.aces!.seen) { best = Math.max(best, a.scored); scored += a.scored; }
      lost += o.groups.filter((x) => x.side === 'att').reduce((x, r) => x + r.lostBmr, 0);
    }
    expect(best).toBeGreaterThan(1);
    expect(best).toBeLessThanOrEqual(ACES.most);
    expect(scored).toBeLessThan(lost);
    expect(aceLeft({ r: 12, scored: 0 })).toBe(12);
    expect(aceLeft({ r: 12, scored: ACES.most })).toBe(0);
  }, 300_000);

  it("on: a veteran crew's gunners are credited at one and a half times a green crew's, the share by which they make the box shoot harder", async () => {
    const { bremen } = await spread();
    airRules({ aces: true });
    const { t } = bremen(true, 1, seasoned);
    const s = new AirSim(t, { show: true }) as unknown as { seated: Map<number, { all: { crew: number }[]; form: number[] }>; vetGunner: (B: unknown, box: unknown, pool: number[]) => number; units: { id: number; nat: string }[]; vets: Map<number, number> };
    const [id, B] = [...s.seated].find(([k]) => s.vets.has(k))!;
    const box = s.units.find((u) => u.id === id)!;
    const tour = ACES.vet.from * 25;
    const vet = B.form.filter((k) => B.all[k].crew >= tour), green = B.form.filter((k) => B.all[k].crew < tour);
    expect(vet.length).toBeGreaterThan(0);
    expect(green.length).toBeGreaterThan(0);
    const pool = [vet[0], green[0]];
    let v = 0;
    const N = 20_000;
    for (let i = 0; i < N; i++) if (s.vetGunner(B, box, pool) === vet[0]) v++;
    // 1.5 to 1: three in five.
    expect(v / N).toBeGreaterThan(0.58);
    expect(v / N).toBeLessThan(0.62);
  });

  it("on: an ace who falls is the loss's (air:lost aceDown, his name) and a model falls for it; a box's tag counts the veteran crews still flying", async () => {
    const { bremen } = await spread();
    airRules({ aces: true, units: true });
    const { t } = bremen(true, 1, seasoned);
    let fell = 0;
    for (let k = 0; k < 40 && fell < 2; k++) {
      const s = new AirSim({ ...t, seed: (t.seed + k * 7919) >>> 0 }, { show: true });
      s.ai.att = true; s.ai.def = true;
      const vets = new Map<number, number[]>();
      let g = 0;
      while (!s.over && g++ < 200_000) {
        s.step();
        for (const u of s.units) { const n = (u.extra as { vets?: number }).vets; if (n !== undefined) vets.set(u.id, [...(vets.get(u.id) ?? []), n]); }
      }
      // (the veteran crews flying in a box only go down: lost, or fallen out of it)
      for (const xs of vets.values()) for (let i = 1; i < xs.length; i++) expect(xs[i]).toBeLessThanOrEqual(xs[i - 1]);
      const h = s.history();
      for (const [i, e] of h.entries()) {
        const down = (e.extra as { aceDown?: string } | undefined)?.aceDown;
        if (e.what !== 'air:lost' || !down) continue;
        fell++;
        expect((e.extra as { models: number }).models).toBeGreaterThanOrEqual(1);
        // Told straight after, by name.
        const told = h.slice(i + 1).find((x) => x.what === 'air:ace' && (x.extra as { ace: { fell?: boolean } }).ace.fell);
        expect(told?.text.startsWith(down)).toBe(true);
      }
      const o = s.outcome();
      expect(o.aces!.seen.filter((a) => a.fell).length).toBe(h.filter((e) => e.what === 'air:lost' && (e.extra as { aceDown?: string }).aceDown).length);
    }
    expect(fell).toBeGreaterThan(0);
  }, 300_000);
});
