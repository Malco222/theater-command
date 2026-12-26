import { cmdWinter } from './commanders';
import { tieBars } from './far';
import { allied, moveCost } from './game';
import { straitOpen } from './history';
import { lookAt, type Look } from './look';
import { blocked, blockedStill, crossingOf } from './rivers';
import type { Corps, Game } from './types';

/**
 * The roads over friendly ground, as a corps on a march of many months would take them: from a province, each neighbour
 * of its own side it may go on into, and the weeks that step costs. A flat row: the neighbour, the weeks, the next
 * neighbour, the weeks, in the order the map names them.
 *
 * (Speed, 26 December 2026. Late in a war his staff asks for some 60 grounds an order, one for every place a corps waits
 * in, each over most of a continent, and every one asked anew of every border whether that kind of corps may cross it and
 * at what cost.) On ground of its own side a step hangs on the corps' country, its kind, the army it is lent to and
 * whether its general winters well, and on nothing else of the corps (rivers.ts `blocked`, game.ts `moveCost`: the length
 * of its own supply line counts on the enemy's ground alone). So those corps share one set of roads for as long as a look
 * at the war lasts. And where no river lies between two provinces and no strait, what a step costs hangs on the province
 * it goes into, whichever side it comes from. Whoever makes a step hang on something more names it here;
 * tests/road-steps-r2.test.ts asks every corps' own steps, one by one, beside these.
 */
export type Steps = (from: number) => readonly number[];

/** All of a corps that a step over friendly ground hangs on. */
const sort = (g: Game, c: Corps): string => `${c.nat}|${c.kind}|${c.joint ?? ''}|${cmdWinter(g, c) >= 1}`;
interface Roads { into: Float64Array; steps: Steps; mended: Steps }
const kept = new WeakMap<Look, Map<string, Roads>>();

/** The steps for a corps like this one. `mended`: as they would be with every bridge standing. */
export function roadsFor(g: Game, c: Corps, mended = false): Steps {
  const L = lookAt(g);
  let all = L && kept.get(L);
  if (L && !all) kept.set(L, (all = new Map()));
  const key = all ? sort(g, c) : '';
  let roads = all?.get(key);
  if (!roads) {
    const into = new Float64Array(g.regions.length);
    roads = { into, steps: rowsOf(g, c, into, false), mended: rowsOf(g, c, into, true) };
    all?.set(key, roads);
  }
  return mended ? roads.mended : roads.steps;
}

function rowsOf(g: Game, c: Corps, into: Float64Array, mended: boolean): Steps {
  const rows: (readonly number[] | undefined)[] = [];
  return (from) => rows[from] ?? (rows[from] = rowNow(g, c, into, from, mended));
}

/** `into`: the weeks each province costs whoever marches into it over no river, -1 where it lets no such corps in, 0 as long as nobody has asked. */
function rowNow(g: Game, c: Corps, into: Float64Array, from: number, mended: boolean): number[] {
  const row: number[] = [];
  for (const j of g.regions[from].nb) {
    const r = g.regions[j];
    let weeks = into[j];
    // (Asked as if it came from that province itself, where no river, strait or border lies between.)
    if (!weeks) into[j] = weeks = allied(g, c.nat, r.ctrl) && !blockedStill(g, c, r, j) ? Math.max(1, moveCost(g, c, r, j)) : -1;
    if (weeks < 0 || tieBars(g, c, r, from) || !straitOpen(g, c, g.regions[from], r)) continue;
    if (crossingOf(from, j)) { if (!mended && blocked(g, c, r, from)) continue; weeks = Math.max(1, moveCost(g, c, r, from)); }
    row.push(j, weeks);
  }
  return row;
}
