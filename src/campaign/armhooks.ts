// The hooks of "America arms as the war comes closer" (armclock.ts; release 2, behind that rule's switch). A leaf file
// that imports types alone, so that game.ts, world.ts, navy.ts, footing.ts and roused.ts can ask and armclock.ts can
// answer whatever order the game's files load in (the trap of Japan's muster, musterhooks.ts).
// All are null until armclock.ts loads, and every one answers null wherever that rule does not read: with its switch
// off, with America's patience off, and at stops 1 and 2 of the history dial, the date stands and nothing changes.

import type { Game } from './types';

export const armHooks: {
  /**
   * The dated rows (game.ts expeditions, rowComes), for one unsent row of `nat`'s: null where the row is the date's;
   * `hold` while the army's clock has not reached the row's month (it waits, and no half year runs against it);
   * or the month that stands in the place of its date (`at`: this month, or its own date where that is earlier).
   */
  when: ((g: Game, nat: string, i: number, row: any[]) => { hold: true } | { at: number } | null) | null;
  /**
   * The formations list (game.ts startPhase): null where a row comes in its own month; else the months of the list
   * that come this month, later than the first and up to the second (none where the second is not later).
   */
  span: ((g: Game, nat: string) => [number, number] | null) | null;
  /** The peace table (world.ts peaceFooting): the share of industry on war work at peace, or null where the table's months stand. */
  peace: ((g: Game, nat: string, rows: [number, number][]) => number | null) | null;
  /** A dated ship row (navy.ts navalUpkeep): true where it is read this month, false where it is not, null where its date stands. */
  ships: ((g: Game, nat: string, turn: number, fleet: string) => boolean | null) | null;
  /** The words that stand for "by the army's own schedule" in the player's news of new formations, or null. */
  words: ((g: Game, nat: string) => string | null) | null;
  /** One more line for the card of America's patience, or null. */
  card: ((g: Game, me: boolean, over: boolean) => string | null) | null;
} = { when: null, span: null, peace: null, ships: null, words: null, card: null };
