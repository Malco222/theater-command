// The hooks of Japan's war plans (roads.ts; release 2, behind that rule's switch). A leaf file that imports types alone,
// so that staff.ts, planfronts.ts, game.ts and pacific.ts can ask and roads.ts can answer whatever order the game's files
// load in.
// All are null until roads.ts loads, and answer "the date stands" wherever that rule does not read: with its switch
// off, and at stops 1 and 2 of the history dial, nothing changes.

import type { Corps, Game } from './types';
import type { Op } from './staff';
import type { PlanFront } from './planfronts';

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

/**
 * What Japan's war plans change in a staff's reading (release 2, roads.ts, which sets them as it loads; null and
 * unread until then, and they answer null wherever that rule does not read): `way`, whom a great choice declares on
 * in the place of history's list, and `off`, the shores its landings are kept off though it is at war with their
 * holder (`asGoes`); `press`, how much harder a staff presses its fronts (`temper`).
 */
export const roadHooks: {
  way: ((g: Game, nat: string, op: { id: string }) => string[] | null) | null;
  off: ((g: Game, nat: string, op: { id: string }) => string[]) | null;
  press: ((g: Game, nat: string) => { attackAt: number; minOdds: number } | null) | null;
} = { way: null, off: null, press: null };

/**
 * A plan as this war has it (release 2, Japan's war plans: roads.ts sets it as it loads; null and unread until then,
 * and it answers null wherever that rule does not read): the plan's choice as it goes on the road taken, and its
 * fronts as that road has them.
 */
export const planHook: { read: ((g: Game, nat: string, op: Op) => { op: Op; fronts: PlanFront[] } | null) | null } = { read: null };

/**
 * The southern army of a player's Japan (release 2, roads.ts, which sets it as it loads; null and unread until then):
 * whether this corps is a landing force of the plan that waits on a quay for its crossing. No press that orders many
 * corps at once takes such a force for the front (reserves.ts, goodattacks.ts); an order of his own to it does.
 */
export const seatHook: { waits: ((g: Game, c: Corps) => boolean) | null } = { waits: null };
