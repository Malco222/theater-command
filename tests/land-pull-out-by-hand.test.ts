// An army the player pulls out one block at a time (the screens' tester, 26 December 2026, find 6): where more of its power
// went back in order than ran, the day reads as a withdrawal, not as an army driven from the field, and what stands
// under a day the campaign books the other way says who holds the ground.
import { describe, expect, it } from 'vitest';
import { PIECES, ticketOf } from '../src/battle/land/pieces';
import { LandBattle } from '../src/battle/land/sim';
import { aboutMen } from '../src/battle/core/result';
import type { FieldResult, Side } from '../src/battle/core/types';

interface Out { how: string; line: string; back: number; ran: number }

/** One battle: his staff fights it till his bar stands at `at`, then he orders every block of his back, one by one. */
function pulledOut(key: string, seed: number, me: Side, at: number): Out | null {
  const sim = new LandBattle(ticketOf(PIECES.find((x) => x.key === key)!, seed, me));
  sim.ai = { att: true, def: true };
  sim.pursue = true;
  for (let i = 0; i < 40000 && !sim.over && !sim.aftermath && !(sim.contactAt !== null && sim.breaking(me) >= at); i++) sim.step();
  if (sim.over || sim.aftermath) return null;
  sim.ai = { att: me !== 'att', def: me !== 'def' };
  for (let i = 0; i < 40000 && !sim.over && !sim.aftermath; i++) {
    if (i % 10 === 0) for (const u of sim.units) if (u.side === me && (u.state === 'steady' || u.state === 'wavering')) sim.command({ do: 'withdraw', units: [u.id] }, me);
    sim.step();
  }
  const over = sim.over as FieldResult | null;
  if (!over) return null;
  const power = (states: string[]): number => sim.units.reduce((n, u) => n + (u.side === me && states.includes(u.state) ? u.power0 : 0), 0);
  return { how: over.winner === me ? 'won' : over.how, line: over.lines[0], back: power(['withdrawn']), ran: power(['routing', 'gone']) };
}

describe('an army pulled out one block at a time', () => {
  it('withdrew where more of it went back in order than ran, and was driven off where it did not', () => {
    const outs: Out[] = [];
    for (const p of PIECES.slice(0, 5)) for (const seed of [1, 2]) for (const me of ['att', 'def'] as Side[]) for (const at of [0.35, 0.7]) {
      const o = pulledOut(p.key, seed, me, at);
      if (o) outs.push(o);
    }
    const mixed = outs.filter((o) => o.how === 'withdrew' && o.ran > 0);
    for (const o of outs.filter((x) => x.how === 'withdrew')) { expect(o.back).toBeGreaterThan(o.ran); expect(o.line).toBe('Your army withdrew from the field.'); }
    for (const o of outs.filter((x) => x.how === 'destroyed')) expect(o.back).toBeLessThanOrEqual(o.ran);
    expect(mixed.length).toBeGreaterThan(0);
  }, 300_000);
});

describe('a count of men in a sentence', () => {
  it('is exact while small and rounded from a thousand up', () => {
    expect([7, 840, 999, 1000, 3287, 24549].map(aboutMen)).toEqual(['7', '840', '999', 'about 1,000', 'about 3,300', 'about 24,500']);
  });
});
