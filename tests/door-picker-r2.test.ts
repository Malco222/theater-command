// The 3D game's country picker with the whole world off (the front door; release 2, 25 November 2026). The picker
// now lays the great powers' row in as many columns as there are great powers, and never fewer than seven, and puts
// the rules' lines about who is not on the list under it. This pins that nothing moves on today's maps: seven great
// powers and no more, no seat with a line of its own, and 1941 the third year, where the photographer looks for it.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Seat { nat: string; major: boolean; small: boolean; door: string }
interface Door { chart: string; beyond: string; nations: Seat[]; absent: { nat: string; line: string }[] }

describe('the country picker with the whole world off', () => {
  it('Europe and the Americas: seven great powers, as the row was laid', () => {
    const d = TC().grand(1, 1939, true) as Door;
    expect(d.nations.filter((n) => n.major).map((n) => n.nat)).toEqual(['GER', 'UK', 'FRA', 'SOV', 'ITA', 'USA', 'POL']);
    expect(d.nations.some((n) => n.major && n.small)).toBe(false);
    expect(d.nations.every((n) => n.door === '')).toBe(true);
  }, 600000);

  it('Europe alone: six, with no United States, and nothing said by the rules of who is missing', () => {
    const d = TC().grand(1, 1939) as Door;
    expect(d.nations.filter((n) => n.major).map((n) => n.nat)).toEqual(['GER', 'UK', 'FRA', 'SOV', 'ITA', 'POL']);
    expect(d.beyond).toBe('');
    expect(d.absent).toEqual([]);
  }, 600000);

  it('a later year: fewer great powers on the row, and a whole sentence for each that is not on it', () => {
    const d = TC().grand(17, 1939, true) as Door;
    const great = d.nations.filter((n) => n.major).map((n) => n.nat);
    expect(great.length).toBeLessThan(7);
    expect(great).not.toContain('POL');
    expect(d.absent.length).toBeGreaterThan(0);
    for (const a of d.absent) {
      expect(great).not.toContain(a.nat);
      expect(a.line, a.nat).toMatch(/^[A-Z].* can be led from \d{4}( or \d{4})*\.$/);
    }
    // The line about Japan's map is said in every year.
    expect(d.beyond).toBe("Japan, China and the Pacific are on the whole-world map. To lead them, switch 'The map: the whole world' ON in OPTIONS and start the game again.");
  }, 900000);

  it('1941 is the third year on the row', () => {
    const s = TC().starts() as { years: { year: string }[]; only: string };
    expect(s.years.map((y) => y.year).indexOf('1941')).toBe(2);
    expect(s.only).toBe('');
  }, 300000);
});
