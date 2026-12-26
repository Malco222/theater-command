// An offensive needs an army of its own (release 2, behind g.flags.ownarmy, on by Brian's pick of 25 December 2026).
//
// The find (the allied meetings thread's playtest save of 25 December 2026, America's seat, December 1942; traced by
// the computer opponent thread): in January 1943 the computer's Soviet staff opened a general offensive against four
// empty Italian oases in the Fezzan (Sebha, Murzuk, Waw el Kebir, Kufra), on ground only Britain held, where it had
// not one soldier, and kept it for the rest of the replay. The front read forty thousand to one: Britain's desert
// army over a defence of nothing. The player, its ally, was told of "a general offensive against Italy".
//
// Why. A staff finds a front wherever friendly ground that some of its army stands on touches an enemy's (staff.ts
// fronts, `manned`). Friendly ground is one piece from Murmansk to the Cape once Persia, Iraq and Egypt are in
// allied hands, so the Red Army "mans" the desert and the Sudan, and Britain's staff has the whole eastern front
// for one of its own. On such a front every corps is an ally's, the reading is the ally's strength over the enemy's,
// and the staff opens a general offensive on it when the ally is strong enough.
//
// What it costs. A staff has one plan a month (staff.ts build): while a general offensive is on anywhere, the plan
// is that offensive, the army attacks the ground it names and nothing else, no front makes an attack of its own
// (ai.ts: local attacks are a quiet month's business), and a main effort named for the season is given no orders.
// Where the only fronts under the staff's word are ones its army is not on, the army is told to attack and attacks
// nowhere. In the replay the Red Army, ninety corps on a line from Leningrad to the Banat, sent no attack from
// December 1942 to June 1943, a spring offensive named in May among its plans; with this rule on, from the same save,
// its staff named that offensive in March and the army sent eight attacks from April to June.
//
// How often (four whole wars between the computers, History's shape, the whole world, 84 months, seeds 1 to 4, the
// rows as shipped on 25 December 2026): Britain's staff had a general offensive on in 169 months, in 111 of them on
// a front with no British corps, and in 100 the front its plan was named for was such a one; the Soviet staff 88 of
// 147, America's 36 of 100, Italy's 26 of 74. Months when only such fronts were under the word, the army with orders
// to attack and nowhere it could: Britain 13, the Soviet Union 7, Italy 9, Australia 31 of 47, South Africa 94 of
// 159, Nepal 99, Poland in exile 27.
//
// With this on, three things and no more:
//   - The month's orders (staff.ts build). A front under the staff's word is `led` where the staff has troops of
//     its own to send in: a corps of its own, fortress troops apart, on the front's provinces or one march behind
//     them; beyond the old chart, where a front reads its members, one of its own among them (staff.ts armyOn). The
//     plan's word (a great choice or a march: an army is on its way) and a declaration of this month count as led.
//     Where no front under the word is led, the month is a quiet month's: every front may make its local attacks,
//     and a main effort named for the season gets its orders.
//   - The plan's name: for the first front the army stands on, not for one it does not.
//   - What a player is told of a staff (turn.ts rivalStaff: an ally's, or an enemy's whose books his agent reads):
//     a word against an enemy under which no front is led is none he is told of. The staff notes it where the
//     orders are made (the flag oa:<nation>:<enemy>, a note of the rule's own outside the staff's memory, gone when
//     the switch is thrown off).
//
// What it leaves alone. Everything the staff decides and remembers: its word by enemy on the old chart, its marks
// beyond it, its rests and clocks are the same with the switch on or off (tests/own-army-r2.test.ts holds the two
// side by side, month after month). And where a front the army stands on is under the word as well, the orders are
// what they were: the fronts without its army ride along as before.
//
// Why no more than this (measured, 25 December 2026; tools and tables in the shared folder, general-opponent/own-army).
// Three stricter rules were built first: (1) a front without the staff's army takes no part in its word, none is
// opened and one that is on is called off; (2) the same beyond the old chart only; (3) such a front is left out of
// every month's orders. In seeds 1 to 4 Germany fell in month 46, 56, 68 and 53 with no rule; with (1) in 67, 47, 71
// and never; with (2) in 70, 53, 79 and 77; with (3) in 70, 58, 74 and never; with the rule as it stands in 59, 58,
// 68 and never (Japan: 58, 57, 63, 59 with none; 77, 71, 62, never as it stands).
//
// The cause is not in what the rule makes an army do. 2,413 country-months of those four wars were played twice from
// the same position, with rule (3) and without (pair.ts): in the 82 months it touched the Soviet staff's orders the
// Red Army sent 526 attacks either way; Britain's army 85 and 83 in 105 months; America's 26 and 25 in 38. Only
// Australia's did more: 30 battles won against 11 in 34 months.
//
// The cause is how the Soviet general offensive against Germany begins in this game, which is not this rule's
// business and is the next thing to mend. The main front's reading stays under the staff's mark to open (0.6 to 0.9
// through the winter of 1941, sixty to seventy corps on it). The word against Germany is opened instead by whatever
// small separate front reads over the mark for one month: a pocket at Helsinki with five corps before it (seed 4,
// December 1941); Britain's lodgment at Trondheim, no Soviet corps within a thousand kilometres (seed 1, the same
// month); Rostov (seed 3, October 1942). The main front shares the word, its attacks go in at the plan's odds battle
// by battle, nine or ten a month, and its reading is over the mark within two months. Anything that changes a war
// before that month moves the accident. In seed 4 every war with a rule on parts from the war without in month 25
// (Slovakia's and Italy's orders in month 24), no pocket forms at Helsinki, the word is never opened, the Red Army
// attacks nowhere for two years and the Soviet Union falls in month 62. In seed 1 it is France's orders in month 8;
// with the rule on for Germany's side alone that war runs as it did (Germany falls in month 45, Trondheim opens the
// word in month 27 as before).
//
// Mended since by hitback.ts, which opens that offensive on what the staff sees. The two together, on the whole world,
// 84 months, seeds 1 to 8: with the second front off Germany falls in month 58.2 on the average against 56.6 with
// neither; with it on in 55.5 against 57.9; the Soviet Union falls in none. So this rule goes with that one, never alone.
//
// Nothing in the rule follows the calendar or the record. No number is new. A front counts for an ally's staff as
// before: Britain's staff decides for the desert, and the Red Army's corps on the eastern front still count toward
// what Britain's corps there could do.
//
// Nothing here is read with the switch off, and nothing is written.

import type { Game } from './types';

/** The rule is in play in this campaign. */
export const ownArmyOn = (g: Game): boolean => g.flags.open === 1 && g.flags.ownarmy === 1;

/** Where the month's orders note a word against an enemy that gave the main army none (staff.ts build). */
export const idleKey = (nat: string, e: string): string => `oa:${nat}:${e}`;

/** True where a staff's main army was given no orders under its word against `e` at its last move: no front the word covers has troops of its own. */
export function wordIdle(g: Game, nat: string, e: string): boolean {
  const at = g.flags[idleKey(nat, e)] ?? 0;
  return ownArmyOn(g) && at > 0 && at >= g.turn - 1;
}

/** The Options switch. (Off, the rule's notes go with it: the save keeps nothing of it.) */
export function setOwnArmy(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.ownarmy = 1;
  else { delete g.flags.ownarmy; for (const k of Object.keys(g.flags)) if (k.startsWith('oa:')) delete g.flags[k]; }
  return ownArmyOn(g) === on;
}

/** For measuring (the tests, whole-war tools): told of each front under the staff's word it has no army on, the month the orders are made: 'orders' where that left the army no orders to attack, 'rides' where it rode along with a front the army stands on. Null in play. */
export const ownArmyWatch: { tell: ((e: { turn: number; nat: string; what: 'orders' | 'rides'; key: string; enemies: string[]; edge: number[] }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function ownArmyHelp(g: Game): string {
  return ownArmyOn(g)
    ? 'An offensive needs an army of its own: where a computer country\'s only offensive is on a front with no troops of its own, its army is not held to it and fights where it stands. Its plan is named for a front its army is on, and its allies are told of no offensive where it has no troops.'
    : 'A computer country may open its offensive on a front where only its allies\' troops stand. While that is its only offensive, its own army attacks nowhere, and its allies are told of an offensive there.';
}
