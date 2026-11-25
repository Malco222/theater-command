// The 3D game's country picker on the whole-world map (the front door; release 2, Japan and the Pacific, 25 November
// 2026). The picker lays out what the rules tell it: the great powers in one row of as many columns as there are, a
// far seat's own line after its sentence, and under the list the rules' lines about who is not on it. This pins what
// the 3D game counts on there: eight great powers with Japan the eighth, the thirteen far seats' lines, one year, and
// no line about another map.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Seat { nat: string; name: string; major: boolean; small: boolean; blurb: string; door: string }
interface Door { chart: string; beyond: string; nations: Seat[]; absent: unknown[] }

describe('the country picker on the whole-world map', () => {
  it('eight great powers for the one row, Japan the eighth', () => {
    const d = TC().grand(1, 1939, true) as Door;
    expect(d.chart).toBe('whole');
    const great = d.nations.filter((n) => n.major);
    expect(great.map((n) => n.nat)).toEqual(['GER', 'UK', 'FRA', 'SOV', 'ITA', 'USA', 'POL', 'JAP']);
    // The picker sorts each card into one row by these two marks: no country carries both.
    expect(d.nations.some((n) => n.major && n.small)).toBe(false);
    // The great powers come first in the list, as the row is laid in the list's own order.
    expect(d.nations.slice(0, 8).every((n) => n.major)).toBe(true);
    // Each has its sentence for the summary, Japan too.
    expect(great.every((n) => n.blurb.length > 0)).toBe(true);
  }, 600000);

  it('the far seats each bring a line of their own for the summary, and nobody else does', () => {
    const d = TC().grand(1, 1939, true) as Door;
    const withLine = d.nations.filter((n) => n.door !== '');
    expect(withLine.map((n) => n.nat).sort()).toEqual(['AFG', 'AUS', 'CHN', 'IRN', 'IRQ', 'LBR', 'MAN', 'MGL', 'NEP', 'NZL', 'SAF', 'SAU', 'YEM']);
    // They are smaller nations, each with its sentence first and its line after: whole sentences, shown as they are.
    for (const n of withLine) {
      expect(n.small, n.nat).toBe(true);
      expect(n.blurb.length, n.nat).toBeGreaterThan(0);
      expect(n.door, n.nat).toMatch(/^[A-Z].*\.$/);
    }
    // Japan is a great power with a sentence and no line after it.
    expect(d.nations.find((n) => n.nat === 'JAP')).toMatchObject({ major: true, door: '' });
  }, 600000);

  it('nothing is said of another map, nor of another year', () => {
    const d = TC().grand(1, 1939, true) as Door;
    expect(d.beyond).toBe('');
    expect(d.absent).toEqual([]);
  }, 600000);

  it('one year on the row: there is no 1941 to picture, and the sentence that says why', () => {
    const s = TC().starts() as { years: { year: string }[]; only: string };
    expect(s.years.map((y) => y.year)).toEqual(['1939']);
    expect(s.only).toBe('On the whole-world map the war begins in September 1939.');
  }, 300000);
});
