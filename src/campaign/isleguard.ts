// Island countries guard their home (release 2, behind g.flags.isleguard, off as shipped; not yet offered to the owner).
//
// The find (the Pacific thread, 25 December 2026: over thirty saves of whole wars between the computers, History's
// shape, the whole world). Computer Japan's home islands stood almost empty in every one: six or seven divisions of
// forty-five to seventy-five, one-division garrisons that never move, and nobody on 17 to 19 of 22 home coasts. One
// American corps at a time took Akita, Aomori and Tokyo. Its army was not away: it had never been raised. Followed
// month by month, Japan sat on men for 25 to 40 more divisions and on 50 to 90 points of treasury from September
// 1939 to its fall, and ordered next to nothing.
//
// Why, twice over. A staff an ocean away from every enemy raises no more corps than it has a use for at home
// (world.ts armyIdle): eight for the United States, four for any country with no number of its own. The rule was
// written when the map ended at the Pacific coast of America, for countries nobody could reach. The whole world
// brought Japan in under the four, and its first garrisons filled them. And a staff raises nobody with men its armies
// in the field are waiting for (manpower.ts menSpare), which counted every corps as short up to a whole one: an island
// garrison that is never meant to be more than a tenth of a division was nine tenths of a division short for good. By
// September 1941 Japan's small garrisons were short of 81 divisions by that count, and of less than one in truth
// (Britain's of 31, and less than one).
//
// With this on, for every computer-run country whose home the sea surrounds:
//   - the men its armies in the field are waiting for are counted up to what each corps can ever hold (`full`), as its
//     drafts already fill it (for those countries alone: counted so for everybody, Germany raised more too, and in one
//     test war had half as many divisions again by October 1943);
//   - the staff reckons a guard for its home, in divisions: so many for each harbour and more for the capital, times
//     how near an enemy with troopships stands by sea (isleguard.json). While the troops at home are fewer it goes on
//     raising corps, as far as its men, its treasury and their upkeep allow, whatever the count of four says;
//   - its yards and its aircraft works are paid first: while a ship or a wing it wants waits for the money it raises
//     no corps, unless an enemy stands on the islands (homeisles.ts yardsFirst). Without this, eight whole wars gave
//     Japan its home army at the price of its fleet: five new carriers in two years in place of eight;
//   - no landing force, ferry or relief takes a corps out of the home islands while they hold no more than that
//     guard, or than ISLEGUARD.share of the whole army where that is less (middleeast.ts mayLeave, which kept this
//     floor for Britain alone).
// Where they stand is the coast watch's business, as before (staff.ts coastWatch): it has always asked for a corps
// in each harbour an enemy could reach, and now there are corps to send.
//
// Nothing in it follows the calendar. It reads the map (who holds which harbour, which is no secret) and the staff's
// own army. The player's country raises and ships what the player orders.
//
// With the switch off nothing here is read or written. This file is a leaf: the switch, its numbers and its words; the
// reckoning of the islands is homeisles.ts.

import data from '../../data/campaign/isleguard.json';
import type { Game } from './types';

export const ISLEGUARD: { harbour: number; capital: number; near: [number, number][]; share: number; not: string[] } =
  data as unknown as { harbour: number; capital: number; near: [number, number][]; share: number; not: string[] };

/** The switch as set (the flag 'isleguard'; Options row "Island countries guard their home"). */
export const isleGuardOn = (g: Game): boolean => g.flags.isleguard === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. It keeps no marks of its own. */
export function setIsleGuard(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.isleguard = 1;
  else delete g.flags.isleguard;
  return isleGuardOn(g) === on;
}

const SAYS = {
  on: 'Island countries guard their home: a computer-run country surrounded by sea, as Japan is, raises an army for its home islands and keeps it there, and more of it the nearer an enemy with troopships comes.',
  off: 'Island countries guard their home is switched off: a computer-run country beyond Europe stops raising troops once four corps stand at home, as before.',
  no: 'Island countries guard their home is a rule of the grand campaign.',
};

/** What the Options row answers when it is pressed. */
export const isleGuardHelp = (g: Game): string => (g.flags.open !== 1 ? SAYS.no : isleGuardOn(g) ? SAYS.on : SAYS.off);
