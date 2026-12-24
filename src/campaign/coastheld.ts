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
//   - what the enemy could put ashore in a month: the corps his shipping carries, or fewer where the staff reckons
//     fewer of his corps to stand in his ports within a landing's range of that shore (those it sees, and its
//     estimate of those it does not: staffknows.ts unseenSpread, which the fog rule gave it);
//   - and one corps more for every few of his corps it has in its own sight in those ports (its agents, its ships
//     off his coast, its photographs): an army seen gathering opposite draws a fuller watch.
// The harbours that face the largest part of his army are manned first.
// So a watcher who builds ships is met by more, one who hides his army (or shows a false one) by less or by more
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

export const COASTHELD = data as unknown as { share: number; least: number; each: number; lift: number; seenPer: number; corpsDivs: number; front: number; keep: number; stay: number; far: number };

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
    ? 'The conquered coast is watched: a computer country at war with a sea power keeps corps in the harbours it has taken, as many as that enemy\'s ships could land in a month, and more when it sees an army gathering in his ports.'
    : 'The conquered coast is not watched: a computer country guards only the harbours of its own homeland, and meets a landing on taken ground with its reserves.';
}
