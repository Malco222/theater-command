// The staff's strafing runs fly over what they hit (release 2; the land playtest's HITS-7: men 200 metres from the strip
// fell to it; LandBattle.runs, the Battle rules card's "Planes hit what they fly over"). Each run is laid where its guns
// rake the most of what is owed; a block under neither waits for the next strike; all that is owed is paid, as ever.
import { describe, expect, it } from 'vitest';
import type { AirOnCall, Side } from '../src/battle/core';
import { LAND, LandBattle, sampleTicket, type LandUnit } from '../src/battle/land';

const AIR = (share: number, strikes: number, nat: string): AirOnCall => ({ share, strikes, groups: [{ id: 1, name: '1 Group', nat, planes: 40, lose: 0.5 }] });
const ticket = (seed: number, air: Partial<Record<Side, AirOnCall>>) => sampleTicket('plains', 1.25, { seed: 7919 * seed + 13, date: 'June 1942', air });

type Leg = { flight: { run: [number, number, number, number] }; owed: Map<number, number>; total: number };
/** The rules' own private parts this test looks at. */
type Inside = Pick<LandBattle, 'runs' | 'ai' | 'over' | 'step' | 'units' | 'airLedger'> & { strikes: { side: Side; by: string; legs: Leg[] }[]; airBank: Record<Side, Map<number, number>>; airLeft: Record<Side, number>; callAir(s: Side): boolean;
  runPoints(r: number[], n: number): [number, number][]; underRun(s: Side, x: number, y: number): LandUnit[]; frontageRun(b: LandUnit): number[]; contactAt: number | null; airNext: Record<Side, number> };

/** Fights it out with both armies on the computer; each staff strike as it is called: the share of what it carries that lies under its runs, and whether it was the last. */
function fight(runs: boolean, seed: number): { b: Inside; strikes: { side: Side; under: number; all: number; last: boolean; most: number; first: number }[] } {
  const b = new LandBattle(ticket(seed, { att: AIR(0.12, 3, 'GER'), def: AIR(0.08, 2, 'SOV') })) as unknown as Inside, strikes: { side: Side; under: number; all: number; last: boolean; most: number; first: number }[] = [];
  b.runs = runs; b.ai.att = true; b.ai.def = true;
  const call = b.callAir.bind(b);
  b.callAir = (s) => {
    const last = b.airLeft[s] <= 1, owed = [...b.airBank[s]].sort((x, y) => y[1] - x[1]);
    if (!call(s)) return false;
    let under = 0, all = 0;
    for (const l of b.strikes[b.strikes.length - 1].legs) {
      const on = new Set(b.runPoints(l.flight.run, 40).flatMap(([x, y]) => b.underRun(s, x, y).map((e) => e.id)));
      for (const [id, v] of l.owed) { all += v; if (on.has(id)) under += v; }
    }
    strikes.push({ side: s, under, all, last, most: owed[0][0], first: [...b.strikes[b.strikes.length - 1].legs[0].owed.keys()][0] });
    return true;
  };
  for (let i = 0; i < 1e5 && !b.over; i++) b.step();
  return { b, strikes };
}

describe('Planes hit what they fly over', () => {
  const on = [1, 2, 3].map((s) => fight(true, s)), off = [1, 2, 3].map((s) => fight(false, s));
  it('is off unless turned on, and off a run goes down the front of the block owed most', () => {
    expect(new LandBattle(ticket(1, {})).runs).toBe(false);
    for (const f of off) for (const k of f.strikes) expect(k.first).toBe(k.most);
  });
  it('every block a run pays lies under it, while another strike is still to come', () => {
    const early = on.flatMap((f) => f.strikes.filter((k) => !k.last));
    expect(early.length).toBeGreaterThan(3);
    for (const k of early) expect(k.under / k.all).toBeCloseTo(1, 9);
    const share = (F: typeof on): number => { const q = F.flatMap((f) => f.strikes); return q.reduce((a, k) => a + k.under, 0) / q.reduce((a, k) => a + k.all, 0); };
    expect(share(on)).toBeGreaterThan(share(off));
  });
  it('all that is owed is paid all the same: the ledger adds up', () => {
    for (const { b } of on) for (const s of ['att', 'def'] as Side[]) {
      const l = b.airLedger[s];
      expect(l.withheld).toBeGreaterThan(0);
      expect(Math.abs(l.withheld - l.landed - l.wasted)).toBeLessThan(1e-9 * Math.max(1, l.withheld));
      expect(l.wasted).toBe(0);
    }
  });
  it('one run takes two blocks standing within its length of each other, never over its own men', () => {
    const b = new LandBattle(ticket(2, { att: AIR(0.12, 3, 'GER') })) as unknown as Inside;
    b.runs = true;
    const [p, q] = b.units.filter((u) => u.side === 'def' && u.kind !== 'fort'), rest = b.units.filter((u) => u !== p && u !== q);
    // The two in depth, one behind the other, everyone else far off.
    p.x = 600; p.y = 700; q.x = 600; q.y = 700 + LAND.air.len * 0.6;
    for (const u of rest) { u.x = 60; u.y = 60; }
    b.contactAt = 0; b.airNext.att = 0;
    b.airBank.att.set(p.id, 3); b.airBank.att.set(q.id, 2);
    expect(b.callAir('att')).toBe(true);
    const legs = b.strikes[0].legs;
    expect(legs.length).toBe(1);
    expect([...legs[0].owed.keys()].sort()).toEqual([p.id, q.id].sort());
    expect(b.airBank.att.size).toBe(0);
  });
});
