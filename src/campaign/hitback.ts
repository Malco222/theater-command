// Armies under attack hit back (release 2, behind g.flags.hitback, on by Brian's pick of 25 December 2026).
//
// The find (the computer opponent thread, 25 December 2026, while measuring ownarmy.ts): in this game the Soviet
// general offensive against Germany begins by accident. A staff opens a general offensive on a front when the
// strength it can bring there, over the whole of the enemy's defence there, reaches the advantage its character asks
// (open.json temper: 1.3 for the Soviet staff, times its character's and its mood's share: 1.1 to 1.8). On the
// eastern front that reading stands at 0.4 to 1.0 from the German attack onward. A staff on the defensive makes
// local attacks only once the front has been quiet for nine months, and counter-attacks only ground lost in the last
// two months at odds of 1.8. So the Red Army, sixty to eighty corps, attacks nowhere: 0.04 attacks a month over 189
// months of four whole wars without a general offensive, against 5.3 a month with one.
//
// What starts it in the wars played: on Europe's old chart a staff keeps its word by enemy, so any small separate
// front that reads over the mark for one month opens the offensive for every front against that enemy. A pocket at
// Helsinki with five corps before it; Britain's lodgment at Trondheim, no Soviet corps near; Rostov. From that month
// the main front attacks under the word at its plan's odds battle by battle, six to ten times a month, wins, and
// reads over the mark itself within two months (0.71 to 1.26 in a month in one war; 0.60 to 1.00 in two in another).
// Where no such front turns up the word is never opened: in one whole war the Red Army sent four attacks in
// thirty-five months and the Soviet Union fell in month 62 of a war it wins in month 53 with the accident.
//
// The sums and the battles disagree: the reading is the whole front's attack over the whole of his defence, works
// and depth counted, and an attack is made by five corps against the one place they stand beside.
//
// With this on, two things:
//   - Hit back (staff.ts probing). Against an enemy who has attacked this country in the field in this war, a staff
//     standing on the defensive makes its local attacks at once, without waiting for the front to go quiet: the same
//     attacks as a quiet front's (open.json impatience: two a month, at odds of 1.4 or better as the staff reads
//     them, an empty place walked into by one corps that leaves another behind).
//   - Widen what works (staff.ts decideMonth and ownMonth). On a front with no general offensive on, its rest over,
//     the staff opens one when the reading would be enough to keep one going (its 'persist') and it can see three
//     places (hitback.json) where its own corps, as they stand, would attack at its plan's odds or better, each corps
//     counted at one place (staff.ts thinPlaces: what the staff knows of the defenders, no more). From there the
//     offensive is kept or called off as any other.
//
// What it leaves alone. A war nobody has begun to fight: before an enemy has attacked, a quiet front waits its nine
// months as before (no local attack is made in the first winter in the west that was not made before). A front the
// book tells to wait for a dated choice. A staff that opens no general offensive by its own odds at all (no
// attackAt of its own). The player's own country. Nothing follows the calendar or the record: the test is what
// stands on the map that month.
//
// What it does to a war, measured on 25 December 2026 in whole wars between the computers (History's shape, the same
// seeds without and with it). The whole world, 84 months, seeds 1 to 8: the Soviet general offensive against Germany
// begins in month 25, 27, 27, 29, 33, 35, 37 and 46 without it, in 24, 24, 26, 26, 27, 28, 28 and 41 with it; the
// longest spell in which the Red Army attacks nowhere is twelve months without it and seven with it. Germany falls in
// all eight wars either way, in month 56.6 and 54.2 on the average, no more than chance; the Soviet Union in none.
// The old chart of Europe alone, 60 months, seeds 1 to 12: Germany has fallen by month 60 in 3 wars without it and in
// 11 with it, the Soviet Union in 2 and in none. So it takes back something of the edge Germany's staff had won over
// Russia's; on the map the 3D game plays on the difference is small.
// With the second front on as well (secondfront.ts, on since 25 December), the whole world again, seeds 1 to 8, in
// months from the German attack to the first three months with nine Soviet attacks: 0, 2, 3, 4, 4, 7, 12 and 14
// without it, 0, 1, 2, 3, 4, 4, 5 and 8 with it, 0, 0, 2, 3, 4, 4, 4 and 8 with it and ownarmy.ts. Germany falls in
// month 57.9, 56.0 and 55.5 on the average. All sixteen wars without it against all thirty-two with it: 6.5 months
// and 4.0. (The staff's word alone misleads: it can be given for a small front while the main army stands still.)
//
// Nothing here is read with the switch off, and nothing is written.

import data from '../../data/campaign/hitback.json';
import type { Game } from './types';

export const HITBACK = data as unknown as { places: number };

/** The rule is in play in this campaign. */
export const hitBackOn = (g: Game): boolean => g.flags.open === 1 && g.flags.hitback === 1;

/** True where `e` has attacked `nat` in the war they are fighting now: a battle, or ground of his walked into. (A battle of an earlier war between the two, before a peace, does not count.) */
export function attackedBy(g: Game, nat: string, e: string): boolean {
  const last = g.nations[e]?.lastFight[nat] ?? 0;
  return last > 0 && last >= Math.max(g.flags[`war:${nat}:${e}`] ?? 0, g.flags[`war:${e}:${nat}`] ?? 0);
}
/** The Options switch. (The rule keeps no notes of its own: an offensive it opened is the staff's like any other.) */
export function setHitBack(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.hitback = 1; else delete g.flags.hitback;
  return hitBackOn(g) === on;
}

/** For measuring (the tests, whole-war tools): told of each local attack made against an enemy only because he had attacked ('local'), and of each general offensive opened on the places seen ('opened'). */
export const hitBackWatch: { tell: ((e: { turn: number; nat: string; what: 'local' | 'opened'; enemy: string; ratio?: number; places?: number }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function hitBackHelp(g: Game): string {
  return hitBackOn(g)
    ? 'Armies under attack hit back: a computer country that has been attacked strikes weak points in the enemy\'s line at once, up to two a month at good odds, and opens its general offensive when it sees three such places and has the strength to keep one going.'
    : 'A computer country on the defensive waits nine quiet months before it strikes a weak point, and opens a general offensive only on the overall advantage its character asks.';
}
