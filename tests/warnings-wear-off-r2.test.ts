// A WARNING THAT NEVER CHANGES (release 2; the campaign playtest of 26 December 2026, find 14: THE OIL HAS RUN OUT stood red
// for 21 months in Italy, A TRADE ROUTE IS CUT for 28 in China, three British corps with BACKS TO THE SEA for 22). Red for
// three months and whenever it gets a quarter worse; in between a standing job at the foot of the list. Played through the
// game's own bridge: Germany's corps on foot ride in lorries, so more oil goes out than comes in, and its depot is empty.
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; view(): { todo: Row[] }; save(): { text: string }; endMonth(): unknown;
  quietBegin(): unknown; needsYou(): { reasons: { key: string; why: string }[] };
} }).TC;
const change = (make: (g: Game) => void): void => { const g = loadGame(TC.save().text)!; make(g); TC.load(saveGame(g)); };
/** The depot is empty this month too; what share of the need came in is the month's own reckoning. */
const dry = (): void => change((g) => { g.nations.GER.res!.oil = 0; });
const met = (): number => loadGame(TC.save().text)!.nations.GER.res!.oilMet!;
/** So many times the lorries on the road, and the same oil. */
const hungrier = (by: number): void => change((g) => { for (const c of g.corps) if (c.nat === 'GER' && c.kind === 'mot') c.divs *= by; });
/** How the oil stands on the list: its colour, and whether it is the last row or stands inside the row of standing jobs. */
const stands = (): [number | undefined, string] => {
  const todo = TC.view().todo, at = todo.findIndex((r) => r.k === 'page:oil' && /OIL HAS RUN OUT/.test(r.t));
  if (at >= 0) return [todo[at].tone, at === todo.length - 1 ? 'last' : 'row'];
  const fold = todo.find((r) => /STANDING JOBS$|CHORES WAIT$/.test(r.t) && /the oil has run out \(OIL\)/.test(r.tip));
  return fold ? [fold.tone, 'fold'] : [undefined, 'none'];
};
let start = '';
beforeAll(() => {
  const g = startOpen(createGame(5, 'GER'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  for (const c of g.corps) if (c.nat === 'GER' && c.kind === 'inf') c.kind = 'mot';
  start = saveGame(g);
}, 120000);

describe('a warning that never changes', () => {
  it('is red for three months, then a standing job, and red again when it gets worse', () => {
    TC.load(start);
    dry();
    const seen: (number | undefined)[] = [], where: string[] = [];
    const month = (): void => { TC.endMonth(); dry(); const [tone, place] = stands(); seen.push(tone); where.push(place); };
    for (let k = 0; k < 7; k++) month();
    const short = 1 - met();
    expect(short).toBeGreaterThan(0.05);
    // (The count is taken as each month opens, so the row is laid down in the fourth month it is found standing.)
    const first = seen.indexOf(2), after = seen.findIndex((x, i) => i > first && x !== 2);
    expect(after - first).toBe(3);
    expect(seen.slice(after).every((x) => x === undefined)).toBe(true);
    expect(where.slice(after).every((w) => w === 'last' || w === 'fold')).toBe(true);
    // Twice the lorries: more of the need is missing, and the row is red the month that is reckoned.
    hungrier(2);
    month();
    expect(1 - met()).toBeGreaterThan(short * 1.4);
    month();
    expect(seen.slice(-2)).toContain(2);
  }, 240000);

  it('stops a run of quiet months no more and no less than it did: the month it comes', () => {
    TC.load(start);
    dry();
    let stops = 0;
    for (let k = 0; k < 6; k++) {
      TC.quietBegin();
      TC.endMonth();
      stops += TC.needsYou().reasons.filter((r) => /oil has run out/i.test(r.why)).length;
      dry();
    }
    expect(stops).toBeLessThanOrEqual(1);
  }, 240000);
});
