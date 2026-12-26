// A campaign won in its last month (release 2, src/campaign/goals.ts; the second night of late wars, 26 December 2026).
// America besieged Tokyo from October 1945, Japan asked for terms while December was played out, and the card that told of
// it read "VICTORY ON TWO OCEANS: THE CHANCE IS GONE" over "Washington: done; Germany beaten: done; Japan beaten: done".
import { vi } from 'vitest';
// (the goal of two oceans is the whole world's: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { goalChecks, goalOf, goalState, judgeGoals } from '../src/campaign/goals';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

const SAVE = '../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1944-07-no-way-to-japan.json.gz';
let text = '';
beforeAll(() => { text = gunzipSync(readFileSync(new URL(SAVE, import.meta.url))).toString(); });
/** The war of July 1944 with December 1945 just handed over: Germany beaten, an American corps in Germany, Japan still up. */
function lastMonth(): Game {
  const g = loadGame(text)!, goal = goalOf(g, 'USA', 'long')!;
  g.turn = 77;
  g.nations.GER.alive = false; g.nations.JAP.alive = true;
  expect([goal.title, goal.beaten, goal.by, goalState(g, 'long')]).toEqual(['Victory on two oceans', ['GER', 'JAP'], 76, 'open']);
  const c = g.corps.find((x) => x.nat === 'USA' && !x.dead && x.kind !== 'fort')!, to = g.byName.Hamburg;
  g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
  c.reg = to.id; to.units.push(c);
  expect(goalChecks(g, 'USA', goal).filter((x) => !x.done).map((x) => x.label)).toEqual(['Japan beaten']);
  return g;
}
const long = (g: Game, early = false): (boolean | undefined)[] => judgeGoals(g, 'USA', early).filter((x) => x.key === 'long').map((x) => x.won);

describe('a campaign with a last month', () => {
  it('is not lost while the others are still at their moves, and is won if the enemy falls in them', () => {
    const g = lastMonth();
    expect([long(g, true), goalState(g, 'long')]).toEqual([[], 'open']);
    g.nations.JAP.alive = false;
    expect([long(g), goalState(g, 'long')]).toEqual([[true], 'won']);
  });

  it('is lost when the next month opens with the enemy still up', () => {
    const g = lastMonth();
    expect([long(g, true), long(g), goalState(g, 'long')]).toEqual([[], [false], 'lost']);
  });

  it('is lost a month later even where nobody asked in between', () => {
    const g = lastMonth(); g.turn = 78;
    expect(long(g, true)).toEqual([false]);
  });

  it('counts the army that was ashore against the first enemy when it has sailed for the second', () => {
    const g = lastMonth(); g.turn = 70;
    expect(long(g)).toEqual([]);
    for (const c of g.corps) if (c.nat === 'USA' && !c.dead) { const r = g.regions[c.reg]; r.units = r.units.filter((x) => x !== c); c.reg = g.byName.Honolulu.id; g.byName.Honolulu.units.push(c); }
    g.nations.JAP.alive = false;
    expect(long(g)).toEqual([true]);
    // (And without that day ashore it is no victory of his: the rule as it was.)
    const h = lastMonth(); h.turn = 70;
    for (const c of h.corps) if (c.nat === 'USA' && !c.dead) { const r = h.regions[c.reg]; r.units = r.units.filter((x) => x !== c); c.reg = h.byName.Honolulu.id; h.byName.Honolulu.units.push(c); }
    h.nations.JAP.alive = false;
    expect(long(h)).toEqual([false]);
  });
});
