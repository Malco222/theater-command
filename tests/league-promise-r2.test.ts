// What the League binds him to, and what it keeps from him (the campaign playtest of 24 December 2026, find 7). Greece
// was in the League's war from one month to the next and its player had never been told that a member is not asked. And
// Finland beside Sweden was not attacked in three wars of three, where Finland alone was at war in December 1939, and
// nothing said what the League had done. Now the promise stands in one sentence wherever he gives it, and a war the
// League alone turned from his door is told him once, the month after, in what his own side can see and what is said
// abroad. No country decides otherwise than it did.
import { beforeAll, describe, expect, it } from 'vitest';
import { LEAGUE, LEAGUE_SIGNS, leagueFounded } from '../src/campaign/league';
import { loadGame } from '../src/campaign/save';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const game = () => loadGame(TC().save().text)!;
const option = (id: string) => TC().diplomacy().path.options.find((o: { id: string }) => o.id === id);
const start = (human: string, seed: number): void => { TC().start({ human, view: 'grand', seed, world: false }); };
/** Ends months, and gives back the League's lines on what it kept away, with the month each was read in. */
const months = (n: number): { at: string; text: string }[] => {
  const out: { at: string; text: string }[] = [];
  for (let i = 0; i < n; i++) { const r = TC().endMonth(); for (const h of r.headlines) if (h.head === 'The League holds, for now') out.push({ at: r.view.date, text: h.text }); }
  return out;
};
beforeAll(async () => { await import('../unreal/TheaterCommand/Rules/campaign-bridge'); });

describe('what he signs', () => {
  it('is said before he founds the League, and stands on his path once he is a member', () => {
    start('FIN', 1);
    expect(LEAGUE_SIGNS).toBe('What you sign: war on one member is war on every member, at once and without asking, so the day another member is attacked you are at war too.');
    const found = option('found');
    expect(found.ok).toBe(true);
    expect(found.text).toBe(`A third alliance, of smaller nations, apart from the Axis and the Allies. ${LEAGUE_SIGNS} An alliance, once joined, is not left. Pick the country that founds it with you; as a member you can invite more.`);
    expect(TC().path('found', 'SWE').ok).toBe(true);
    const mine = option('join');
    expect(mine.now).toBe(true);
    expect(mine.text).toBe(`The third alliance, of smaller nations, apart from the Axis and the Allies. ${LEAGUE_SIGNS} Its members today: Sweden. Every country you invite is one more whose war becomes yours.`);
  });

  it('is said before he joins one that stands', () => {
    const was = { ...LEAGUE.found };
    try {
      Object.assign(LEAGUE.found, { shock: 1, month: 1, after: 0 }); // (the computers' League, founded without waiting years for the dice)
      start('GRE', 1);
      for (let i = 0; i < 6 && !leagueFounded(game()); i++) TC().endMonth();
    } finally { Object.assign(LEAGUE.found, was); }
    const join = option('join');
    expect([join.ok, join.now, join.final]).toEqual([true, false, true]);
    expect(join.text).toContain(LEAGUE_SIGNS);
    expect(join.text).toMatch(/ Its members today: .+\.$/);
  });
});

describe('a war the League kept away', () => {
  it('is told once, the month after, and only to a member it was kept from', () => {
    for (const seed of [1, 2, 3]) {
      // Alone, Finland is attacked in December 1939.
      start('FIN', seed);
      expect(months(4)).toEqual([]);
      expect(game().nations.FIN.atWar).toContain('SOV');
      expect(game().flags['lgkept:SOV']).toBeUndefined();
      // Beside Sweden it is not, and the month that war would have come is the month the note is of.
      start('FIN', seed);
      TC().path('found', 'SWE');
      const told = months(3);
      expect(told).toEqual([]);
      expect(game().flags['lgkept:SOV']).toBe(4);
      expect(months(5)).toEqual([{ at: 'January 1940', text: 'The Soviet Union has not moved against Finland, and its neighbours say the League is why: war on Finland would be war on Sweden too. The League makes that war dearer, not impossible.' }]);
      expect(game().nations.FIN.atWar).not.toContain('SOV');
    }
  }, 240_000);
});
