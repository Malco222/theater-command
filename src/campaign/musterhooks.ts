// The muster's hooks (Japan's war plans, roads.ts; release 2, behind that rule's switch). A leaf file with no imports
// of its own, so that game.ts and pacific.ts can ask and roads.ts can answer whatever order the game's files load in.
// All are null until roads.ts loads, and answer "the date stands" wherever that rule does not read: with its switch
// off, and at stops 1 and 2 of the history dial, nothing changes.

import type { Game } from './types';

/**
 * The dated rows (game.ts expeditions, rowComes). Where the rule reads, the landing forces a war plan needs are dated
 * rows no longer. The hook answers for one unsent row of `nat`'s: null where the row is the date's; `hold` while the
 * staff has not called it (it waits, and no half year runs against it: its wait is written from its date on); or the
 * month the staff called it (`at`, in the place of the row's date, earlier or later), with the quay it gathers on
 * where its own is not its country's (`place`). Everything else a row waits for stands.
 */
export const rowHooks: { when: ((g: Game, nat: string, i: number, row: any[]) => { hold: true } | { at: number; place?: string } | null) | null } = { when: null };

/**
 * The record's sea lift (pacific.ts liftMonth). Where the rule reads, the shipping is gathered by the staff as it
 * prepares, not on the date: false, and the date adds nothing; a number where part was gathered before the rule
 * stopped reading (the rest then comes by the date); undefined wherever the date stands. `month` is a player's Japan as
 * the month opens: what he has ordered gathered is called and paid for (nothing for anyone else).
 */
export const liftHook: {
  own: ((g: Game, nat: string, i: number, add: number) => number | false | undefined) | null;
  month: ((g: Game) => void) | null;
} = { own: null, month: null };
