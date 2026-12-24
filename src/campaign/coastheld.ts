// The conquered coast is watched (release 2, behind g.flags.coastheld, off as shipped).
//
// The find (the campaign playtest of 24 December 2026, round two, point 4; relayed to the computer opponent thread
// by the playtest thread, built on the coordinator's word, and not yet asked of Brian): computer Germany kept no
// corps on the coast from Antwerp to Nantes from 1941 on, though at war with Britain, and fifteen of twenty-seven
// British landings read "The coast is undefended". The coast watch (staff.ts coastWatch) covered the harbours of a
// staff's own homeland alone: by the design director's old ruling a landing on conquered ground was to be met by
// the reserves, "as any other front is". They came, three months later, and the coast stood empty again.
//
// With this on, a staff that keeps a coast watch also keeps one on the harbours it has taken, where they are joined
// by land to its capital and the enemy's ships can reach them. Nothing in it follows the calendar. The watch is
// sized by what the staff can count across the water:
//   - one corps for every few of his corps it has in its own sight in his ports within a landing's range of that
//     shore (its agents, its ships off his coast, its photographs): an army seen gathering opposite draws a watch,
//     and a larger army a fuller one. The watch keeps its size for some months after the count that called for it
//     (COASTHELD.keep), so that no corps rides back and forth as the sightings come and go;
//   - and, where COASTHELD.lift is above 0 (0 as shipped), a standing watch for what he could put ashore in a
//     month: the corps his shipping carries, or fewer where the staff reckons fewer of his corps to stand in those
//     ports (those it sees, and its estimate of those it does not: staffknows.ts unseenSpread).
// The harbours manned first are those its own reserves would reach last and his ships first (COASTHELD.far): how
// many provinces the harbour lies by land from the staff's own soil for each sea it lies from his nearest port.
// Then those that face the largest part of his army.
//
// Why these numbers (24 December 2026: whole wars between the computers to September 1943, each form against the
// same wars without the rule, paired by seed, 128 pairs for the forms kept and 64 for the two set aside; and about
// 120 landings the campaign playtest played against the forms):
//   - Germany's field army has no corps to spare: all of it stands in the east or on the home watch, and every
//     corps on the taken coast comes by rail out of an eastern stack, wherever on the coast it stands. Germany's
//     lead over the Soviet Union in provinces in September 1943, 80 without the rule: a standing watch of about
//     five corps (lift 1) cost 45 of it (standard error 12); a small standing watch of two and a half (lift 0.5,
//     share 0.06) cost 24 (7); a watch by sight alone, about two corps, cost 14 (8), and nothing by 1942. About
//     nine provinces for each corps kept on the coast. The wars are of two kinds (in a few of every hundred
//     Germany or the Soviet Union collapses), so fewer than a hundred pairs tell little: the first 64 put the
//     watch by sight at 22 behind and at 3 behind for the same count of corps in two orders of the harbours, and
//     64 fresh seeds turned the two round.
//   - Place decides what a landing meets. A weak landing near the homeland is thrown out by the reserves with no
//     watch at all; at the far end of the conquest it had months to grow. Opposite his fullest ports the watch stood
//     where it was not needed, and Normandy stayed open; one corps at Cotentin threw a weak landing in Normandy out
//     five times in six, and a prepared landing in 1943 had to fight for its harbour.
//   - The home watch lends (COASTHELD.lend, 0: it does not): the watch on the taken coast and the watch at home are
//     one allowance. For each taken harbour it mans, the staff stands down the least of its home harbours while
//     more than `lend` of them are left, and that harbour's corps goes to the taken harbour itself by rail (ai.ts
//     mass). A landing on the homeland is the one its reserves reach first, so the first corps of the watch comes
//     off the home coast and only the rest out of the field army.
// So a watcher who gathers an army in his ports is met, one who hides it (or shows a false one) by less or by more
// than he deserves, and one with no army in his ports by nothing. The corps come as the home watch's do: the
// nearest that can be spared, by rail from a place that keeps two behind (ai.ts mass). No more than a share of the
// field army is ever tied to it. Once he is ashore (he holds ground next to the ground joined to the staff's
// capital), the taken coast is not watched: every corps that can be spared goes for him, as the reserves always
// have, and the watch is set again when he has been thrown back. And a taken harbour within a few provinces of
// ground an enemy still holds (COASTHELD.front) is not watched either: it lies in a campaign that is still being
// fought, and no corps is taken out of that fight to stand on a quay behind it. (Without that, Germany stood four
// or five corps on the Channel harbours behind its own advance in the summer of 1940, and France fell two to four
// months later.)
//
// Nothing here is read with the switch off, and nothing is written.

import data from '../../data/campaign/coastheld.json';
import type { Game } from './types';

export const COASTHELD = data as unknown as { share: number; least: number; each: number; lift: number; seenPer: number; corpsDivs: number; front: number; keep: number; stay: number; far: number; lend: number };

/** The rule is in play in this campaign. */
export const coastHeldOn = (g: Game): boolean => g.flags.open === 1 && g.flags.coastheld === 1;

/** The Options switch. */
export function setCoastHeld(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.coastheld = 1;
  else {
    delete g.flags.coastheld;
    // (What a staff remembered of its watch goes with the rule: staff.ts takenWatch.)
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:held:') || k.startsWith('st:heldAt:')) delete g.flags[k];
  }
  return coastHeldOn(g) === on;
}

/** For measuring (the tests, whole-war tools): told each time a staff sizes its watch on a taken coast. Null in play. */
export const coastHeldWatch: { tell: ((e: { turn: number; nat: string; harbours: number; lift: number; reckoned: number; seen: number; want: number; cap: number; names: string[]; order: string[] }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function coastHeldHelp(g: Game): string {
  return coastHeldOn(g)
    ? 'The conquered coast is watched: a computer country at war with a sea power posts corps in the harbours it has taken when it sees an army gathering in his ports across the water, one for every three corps it counts there, and first in the harbours its own reserves would reach last.'
    : 'The conquered coast is not watched: a computer country guards only the harbours of its own homeland, and meets a landing on taken ground with its reserves.';
}
