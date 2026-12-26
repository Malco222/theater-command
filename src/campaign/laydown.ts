// A LOST WAR IS THE PLAYER'S TO END (release 2; the playtest of late wars, second night, 26 December 2026).
//
// "A player's own country is spared: he decides when he is beaten" (game.ts checkTerms). Nothing let him decide it. Japan of
// January 1944 lost Tokyo and led the war on from its colonies; from June 1945 it held two provinces no enemy cared to take, no
// enemy named a price for peace any more, GOALS read "Nothing left to win", and nine months went by with nothing to do and no end.
//
// A country led from its colonies (exile.ts), with next to nothing of its home left, little ground anywhere or a war that has
// stood still for half a year, great powers against it and none beside it, can lay down its arms: he says so on the page THE
// LAST ACT, may take his word back until the month ends, and as his next month opens the country falls as any other does,
// with the card and the count of his war (war-ends.ts). Everywhere else a player's war ends as it did.
//
// What is kept in the save: 'laydown', the month he said it (gone once it is taken back, or done); 'laydown:no', the month he said
// that he fights on, for the list, which then says no more of it for a year.
import { allied, atWar, capitulate, homeOf, theName, victorOf } from './game';
import { inExile } from './exile';
import { majorsOf } from './diplomacy';
import type { Game } from './types';

export const LAID = 'laydown', ON = 'laydown:no';
/** Months from the day his government sailed before the end is offered: the first are for finding his feet. */
const MONTHS = 3;
/** The most of his home ground, and of all he began with, he may still hold where the war is lost. */
const HOME = 0.1, ALL = 0.25;
/**
 * Months without a province won or lost after which more ground abroad than that no longer counts. (The same night, a third
 * look: Italy fell in April 1945 and led on from Tripoli with 75 provinces of Africa. Nobody came for them, he had no road
 * home, no enemy named a price any more, and the save stood still from June 1945 on.)
 */
const STILL = 6;

export interface LostWar { home: number; homeAll: number; held: number; began: number; foes: string[]; to: string; still: number }

/** How the player's war stands where it is lost past help: null everywhere else. */
export function lostWar(g: Game): LostWar | null {
  const me = g.human, n = me ? g.nations[me] : null;
  if (!me || !n?.alive || g.flags.open !== 1 || g.flags.dom || !inExile(g, me) || g.turn - g.flags[`exile:${me}`] < MONTHS) return null;
  const great = majorsOf(g).filter((id) => id !== me && g.nations[id]?.alive), foes = great.filter((id) => atWar(g, me, id));
  if (!foes.length || great.some((id) => allied(g, me, id) && foes.some((f) => atWar(g, id, f)))) return null;
  let home = 0, homeAll = 0, held = 0, began = 0, moved = 0;
  const taken: Record<string, number> = {};
  for (const r of g.regions) {
    if (r.ctrl === me) held++;
    if (r.ctrl === me || r.prev === me) moved = Math.max(moved, r.since);
    if ((r.first ?? r.owner) === me) began++;
    if (r.owner !== me || r.overseas) continue;
    homeAll++;
    if (r.ctrl === me) home++;
    else if (foes.includes(r.ctrl)) taken[r.ctrl] = (taken[r.ctrl] ?? 0) + 1 + r.vp;
  }
  const still = g.turn - moved;
  // (Once he has said it, a province lost in the same month doesn't take his word back.)
  if (home > HOME * homeAll || (held > ALL * began && still < STILL && !laidDown(g))) return null;
  // (Whom it gives in to: the great power that holds most of its home, and before that whoever stands at its seat.)
  const by = victorOf(g, me), most = foes.filter((f) => taken[f]).sort((a, b) => taken[b] - taken[a] || (a < b ? -1 : 1))[0];
  return { home, homeAll, held, began, foes, still, to: by && foes.includes(by) && homeOf(g, g.regions[n.capital]) === me && g.regions[n.capital].ctrl === by ? by : most ?? by ?? foes[0] };
}

/** Whether he has said it this month. */
export const laidDown = (g: Game): boolean => !!g.flags[LAID];

/** Whether he has said within the year that he fights on. */
export const foughtOn = (g: Game): boolean => g.flags[ON] !== undefined && g.turn - g.flags[ON] < 12;

/** He says that his country lays down its arms (`yes`), or that it fights on, which takes the other back. False where his war is not lost, or it is said already. */
export function orderLayDown(g: Game, yes: boolean): boolean {
  if (!lostWar(g) || (yes && laidDown(g))) return false;
  if (yes) { g.flags[LAID] = g.turn; delete g.flags[ON]; } else { g.flags[ON] = g.turn; delete g.flags[LAID]; }
  return true;
}

/** His month opens (turn.ts): the word he gave last month is kept, unless the war has turned since. */
export function layDownMonth(g: Game, nat: string): void {
  if (nat !== g.human || !laidDown(g)) return;
  const lost = lostWar(g);
  g.flags[LAID] = 0; // (exile.ts seatFor: this fall is the last, and no government sails on from it)
  if (lost) capitulate(g, nat, lost.to, `${theName(g.nations[nat], true)} lays down its arms.`);
  delete g.flags[LAID];
}
