// Words for guns and for handfuls (the land playtest's ODD3-11 and ODD3-12, 26 December 2026): a regiment of guns is
// called by its guns in every army, and the last lines of a battle of a few hundred men count them, never "none of its
// strength" with eight men dead.
import { describe, expect, it } from 'vitest';
import { PRACTICE_GROUNDS, practiceTicket, type LandPlace } from '../src/battle/land';
import { LiveBattle } from '../src/battle/land/live';
import { regimentWord } from '../src/battle/land/units';
import { guardWorth } from '../src/campaign/siege';
import type { FieldTicket, Side } from '../src/battle/core/types';

/** A practice fight with its armies cut to a few hundred men each. */
function few(seed: number, share: number): FieldTicket<LandPlace> {
  const t = practiceTicket(PRACTICE_GROUNDS.find((p) => p.terrain === 'plains')!, { seed, nat: { att: 'SOV', def: 'GER' } });
  for (const s of ['att', 'def'] as Side[]) for (const f of t[s].forces) { f.men = Math.max(20, Math.round(f.men * share)); for (const d of f.divisions ?? []) if (typeof d === 'object' && d && 'men' in d) (d as { men: number }).men = Math.round((d as { men: number }).men * share); }
  return t;
}
const lastLines = (t: FieldTicket<LandPlace>): { lines: string[]; men: Record<Side, number>; brought: Record<Side, number> } => {
  const b = new LiveBattle(t, null, { sight: false }).sim;
  (b as unknown as { drill: unknown }).drill = null;
  const brought = { att: 0, def: 0 };
  for (const u of b.units) brought[u.side] += u.men0;
  for (let i = 0; i < 60000 && !b.over; i++) b.step();
  return { lines: b.over!.lines, men: b.over!.men, brought };
};

describe('words for guns', () => {
  it('no army calls its guns infantry', () => {
    for (const nat of ['HUN', 'ROM', 'SOV', 'USA', 'UK', 'FRA', 'ITA', 'JAP', 'POL']) expect(regimentWord(nat, 'art', 1, 0, 1941 * 12 + 6)).toBe('1st Artillery Regiment');
    expect(regimentWord('GER', 'art', 33, 0, 1941 * 12 + 6)).toBe('Artillerie-Regiment 33');
    expect(regimentWord('HUN', 'inf', 1, 0, 1941 * 12 + 6)).toBe('1st Infantry Regiment');
  });
  it('whole divisions are said whole', () => {
    expect(guardWorth(2)).toBe("2 divisions' worth");
    expect(guardWorth(2.4)).toBe("2.4 divisions' worth");
  });
});

describe('the last lines of a small battle', () => {
  it('count the men of an army of a few hundred, and say a share of a big one', () => {
    const small = lastLines(few(3, 0.004));
    expect(small.brought.att).toBeLessThan(1000);
    const said = small.lines.join(' ');
    expect(said).toContain(`${small.men.att} of its ${Math.round(small.brought.att)} men`);
    expect(said).not.toMatch(/of its strength/);
    const big = lastLines(few(3, 1));
    expect(big.brought.att).toBeGreaterThan(1000);
    expect(big.lines.join(' ')).toMatch(/of its strength/);
  }, 60_000);
});
