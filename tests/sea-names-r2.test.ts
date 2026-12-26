// Battleships and carriers fight under the names the campaign knows them by (release 2; src/battle/sea/ticket.ts nameShips,
// campaign/hulls.ts fleetHulls), where the admiral's orders count: their dispatches, their cards and the after card say
// "the battleship Rodney", and the ships the player saw go down are the ones his war's report names. Only words: no figure
// of the field changes with a name, and with the switch off a ticket carries none.
import { describe, expect, it } from 'vitest';
import { runOut } from '../src/battle/core/clock';
import { seaAfter } from '../src/battle/sea/desk';
import { closeWith, foughtOf, seaAhead, type SeaPlayed } from '../src/battle/sea/handoff';
import { SeaSim, type SeaLosses } from '../src/battle/sea/sim';
import { plainTicket, setSeaOrders, type PlainFleet } from '../src/battle/sea/ticket';
import type { SeaTicket, SeaUnit } from '../src/battle/sea/types';
import { createGame } from '../src/campaign/game';
import { sail, seaBattles, zoneOf } from '../src/campaign/navy';
import { startOpen } from '../src/campaign/staff';
import type { Fleet, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const OURS: PlainFleet = { name: 'Home Fleet', nat: 'UK', ships: { bb: 3, cv: 1, ca: 2, dd: 8 }, hulls: { bb: [{ name: 'Rodney' }, { name: 'Hood', type: 'battlecruiser' }], cv: [{ name: 'Ark Royal' }] } };
const THEIRS: PlainFleet = { name: 'Force H', nat: 'GER', ships: { bb: 3, ca: 2, dd: 8 }, hulls: { bb: [{ name: 'Bismarck' }, { name: 'Tirpitz' }, { name: 'Gneisenau' }] } };
const bare = ({ hulls, ...f }: PlainFleet): PlainFleet => { void hulls; return f; };
const big = (sim: SeaSim): SeaUnit[] => sim.units.filter((u) => u.extra.cls === 'bb' || u.extra.cls === 'cv');

describe('ships by name on the field', () => {
  it('each battleship and carrier the campaign knows bears her name, the rest a number, and every line about one says it', () => {
    let sunk = 0;
    // Theirs the weaker fleet by far, then ours, so that big ships are lost on both sides.
    for (const [seed, a, d] of [[1, 3, 1], [2, 5, 1], [3, 1, 3], [4, 1, 5], [5, 1, 1]]) {
      const t = plainTicket({ att: [{ ...OURS, mul: a }], def: [{ ...THEIRS, mul: d }], seed, admiral: true }), sim = new SeaSim(t), said: string[] = [];
      expect(big(sim).filter((u) => u.side === 'att').map((u) => [u.name, u.extra.named])).toEqual([['Rodney', 'battleship'], ['Hood', 'battlecruiser'], ['Battleship 3', undefined], ['Ark Royal', 'carrier']]);
      while (!sim.over) { runOut(sim, 40); for (const e of sim.view().events) if (e.unit !== undefined && (e.what === 'sea:sunk' || e.what === 'sea:burning')) said.push(`${e.unit}|${e.what}|${e.text}`); }
      const x = sim.over.extra as unknown as SeaLosses;
      for (const line of said) {
        const [id, what, text] = line.split('|'), u = sim.units.find((q) => q.id === Number(id))!;
        if (!u.extra.named) { expect(text).toMatch(/^An? /); continue; }
        expect(text).toBe(`The ${u.extra.named} ${u.name} of ${u.side === 'att' ? 'the Home Fleet' : 'Force H'} ${what === 'sea:sunk' ? 'goes down.' : 'is out of the fight, burning, and makes for port.'}`);
        if (what === 'sea:sunk') sunk++;
        // The hand-back: gone are those that went down, and those out burning are afloat.
        const f = t.place.fleets.find((q) => q.side === u.side)!.id;
        expect(x.hulls![f][what === 'sea:sunk' ? 'gone' : 'safe']).toContain(u.name);
      }
      for (const f of t.place.fleets) expect([...x.hulls![f.id].gone, ...x.hulls![f.id].safe].sort()).toEqual(big(sim).filter((u) => u.side === f.side && u.extra.named).map((u) => u.name).sort());
      // The after card names the ones that went down beside their count.
      const card = seaAfter(t, sim.over, 'att').lines.join(' ');
      for (const f of t.place.fleets) for (const n of x.hulls![f.id].gone) expect(card, card).toContain(n);
      for (const f of t.place.fleets) for (const n of x.hulls![f.id].safe) expect(card, card).not.toContain(n);
    }
    expect(sunk).toBeGreaterThan(2);
  }, 60_000);

  it('a name moves nothing: the same action, step for step, as with numbers', () => {
    const play = (named: boolean): string => {
      const sim = new SeaSim(plainTicket({ att: [named ? OURS : bare(OURS)], def: [named ? THEIRS : bare(THEIRS)], seed: 5, admiral: true })), out: unknown[] = [];
      while (!sim.over) {
        runOut(sim, 50);
        out.push(sim.units.map((u) => [u.x, u.y, u.face, u.str, u.mor, u.state]));
        for (const e of sim.view().events) out.push([e.t, e.what, e.unit]);
      }
      return JSON.stringify([out, sim.over.R, sim.over.winner, sim.over.seconds, (sim.over.extra as unknown as SeaLosses).sunk]);
    };
    expect(play(true)).toBe(play(false));
  }, 60_000);
});

describe("the campaign's own names", () => {
  const fleet = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
  const close = (g: Game): void => { seaBattles(g, 'UK'); };
  /** The Home Fleet and the Battle Fleet both on patrol in the Norwegian Sea. */
  const met = (seed: number, on: boolean): Game => {
    const g = startOpen(createGame(seed, 'GER'));
    setSeaOrders(g, on);
    for (const n of ['Home Fleet', 'Battle Fleet']) expect(sail(g, fleet(g, n), zoneOf(g, 'norw'), 'patrol')).toBe(true);
    return g;
  };
  const names = (t: SeaTicket, side: string): string[] => t.place.fleets.filter((f) => f.side === side).flatMap((f) => [...f.hulls?.bb ?? [], ...f.hulls?.cv ?? []].map((h) => h.name));

  it('a ticket has them only with the switch on, never one twice in a navy, no more than its ships, and the same each time', () => {
    const [off] = seaAhead(met(5, false), close), [on] = seaAhead(met(5, true), close), [again] = seaAhead(met(5, true), close);
    expect(JSON.stringify(off.ticket)).not.toContain('"hulls"');
    expect(JSON.stringify(again.ticket)).toBe(JSON.stringify(on.ticket));
    for (const side of ['att', 'def']) {
      const all = names(on.ticket, side);
      expect(all.length).toBeGreaterThan(1);
      expect(new Set(all).size).toBe(all.length);
    }
    for (const f of on.ticket.place.fleets) for (const c of ['bb', 'cv'] as const) expect(f.hulls?.[c]?.length ?? 0).toBeLessThanOrEqual(f.ships[c]);
    // Nothing else on the ticket moves with the names.
    const { admiral, fleets, ...rest } = on.ticket.place;
    const { fleets: offFleets, ...offRest } = off.ticket.place;
    void admiral;
    expect(JSON.stringify({ ...on.ticket, place: { ...rest, fleets: fleets.map(({ hulls, ...f }) => { void hulls; return f; }) } })).toBe(JSON.stringify({ ...off.ticket, place: { ...offRest, fleets: offFleets } }));
  });

  it('the ships he saw go down are the ones the report names, and the others keep theirs for the next battle', () => {
    let lost = 0;
    for (let seed = 1; seed <= 6; seed++) {
      const g = met(seed, true), [a] = seaAhead(g, close), sim = new SeaSim(a.ticket);
      runOut(sim);
      const r = sim.over!, x = r.extra as unknown as SeaLosses;
      const played: SeaPlayed = new Map([[a.key, { meeting: a.meeting, fought: foughtOf(r) }]]);
      closeWith(g, played, close);
      const rep = g.seaReports[g.seaReports.length - 1];
      for (const [i, id] of [...a.meeting.mine, ...a.meeting.met].entries()) {
        const row = [...rep.att, ...rep.def][i], gone = x.hulls![id].gone;
        expect((row.hulls ?? []).map((h) => h.name).sort()).toEqual([...gone].sort());
        lost += gone.length;
      }
    }
    expect(lost).toBeGreaterThan(2);
  }, 120_000);

  it('three fleets of a navy in one action share no name', () => {
    const g = met(5, true), extra = g.fleets.filter((f) => f.nat === 'UK' && f.name !== 'Home Fleet').slice(0, 2);
    expect(extra.length).toBe(2);
    for (const f of extra) { f.zone = zoneOf(g, 'norw'); f.stance = 'patrol'; f.ships.bb = 2; }
    const [a] = seaAhead(g, close), all = names(a.ticket, 'att');
    expect(a.meeting.mine.length).toBe(3);
    expect(all.length).toBeGreaterThan(4);
    expect(new Set(all).size).toBe(all.length);
  });

  it('a sea battle of his own shows them too, as the 3D game is told them, with the rule on and not without', () => {
    const TC = (globalThis as unknown as { TC: { customOffer: (o: unknown) => { seaPlaces: { id: string }[]; kit: number }; customSeaStart: (s: unknown) => { view: { units: { name: string; extra: { cls: string; named?: string } }[]; sea: { called: Record<string, string> } } } } }).TC;
    const offer = TC.customOffer({ sea: true });
    const spec = { domain: 'sea', place: offer.seaPlaces[0].id, size: 'battle', role: 'att', kind: 'bomb', seed: 5, me: { nat: 'UK', kit: offer.kit, train: 1 }, them: { nat: 'GER', kit: offer.kit, train: 1 } };
    const bbs = (rules: string[]) => { const v = TC.customSeaStart({ ...spec, rules }).view; return { v, bb: v.units.filter((u) => u.extra.cls === 'bb') }; };
    const on = bbs(['seaordersrule']), off = bbs([]);
    expect(on.bb.length).toBeGreaterThan(1);
    for (const u of on.bb) { expect(u.extra.named).toMatch(/^battle(ship|cruiser)$/); expect(u.name).not.toMatch(/\d/); expect(Object.values(on.v.sea.called)).toContain(u.name); }
    expect(new Set(on.bb.map((u) => u.name)).size).toBe(on.bb.length);
    for (const u of off.bb) { expect(u.extra.named).toBeUndefined(); expect(u.name).toMatch(/^Battleship \d+$/); }
  }, 60_000);
});
