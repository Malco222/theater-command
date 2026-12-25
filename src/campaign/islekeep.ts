// Taken islands keep a guard (release 2, behind g.flags.islekeep, on by the owner's pick of 25 December 2026).
//
// The find (the Pacific thread, 25 December 2026: sixteen whole wars between the computers with the Pacific's three
// rules of that day on, the whole world, History's shape). Islands change hands again and again. One war from
// September 1943 to June 1944: America holds Iwo Jima with a worn division, a tank group and a base command of 1,000
// men, and Okinawa with a third of a division. Its ships then take the division to land in Korea and the tank group
// to Flores; a Japanese army of one division lands on Okinawa, then on Iwo Jima and Saipan, sails on in its turn, and
// leaves Okinawa with nobody. In ten months America made fourteen landings and Japan twelve, nearly every one a single
// corps on a shore with nobody to fight, among them Japanese landings on Maui and Kiska in 1944. Japan asks for terms
// when an enemy holds enough of its home ground (game.ts checkTerms), and its home ground went back and forth between
// one province and five for thirty months before the end.
//
// Why. A staff's ships take the force for the next landing from whoever stands ready in a harbour within reach of the
// shore (ai.ts hop), "the weakest single corps that will do". They ask whether that force would hold the new shore
// (staff.ts holdsAshore) and never whether the island it leaves would hold. What stays is the rear garrison of a
// taken port (staff.ts rearMonth), 750 to 1,500 men, which was made so that the landing force could go on; an island
// lost once gets a stronger one (againGuard), and by then it has been lost.
//
// With this on, a computer staff's ships take nobody from an island its side took in this war, and an enemy still
// fought could land on, beyond what leaves a guard he must stop for (heldisles.ts):
//   - the guard is reckoned from the enemy, not from a table: the strongest wave he has standing in one harbour within
//     a landing's reach, as the island's holder knows it (its staff's own eye under the fog), and no more than the
//     island has room for. Only a harbour his ships take a landing's force from counts (ai.ts hop): not one with a
//     front of the army's next door by land, and from his homeland no more corps than his floor at home lets sail;
//   - it is the share of that wave at which his own staff would not land: the odds a staff asks of its landings
//     (open.json descent.odds) against men fighting from their boats (navy.json landing.assault). No number is new;
//   - everybody of its side on the island counts toward it: the base command, a garrison, an ally's corps, a corps
//     under repair. Of the corps ready to sail the fewest and weakest that make it up stay, and the rest may go;
//   - once the enemy's harbours within reach are taken, or his troops there have gone, nobody is kept;
//   - and an island of its own that stands short of its guard is relieved before anybody lands anywhere (ai.ts hop):
//     one corps a month to each, the worthiest island first, the weakest free corps the ships can bring this month
//     that makes up what is short, by a way open to the troopships and within the floor at home every departure
//     respects.
// So a landing force is relieved before it leaves, an island next to a strong enemy gathers a force before the next
// landing sails from it, and an island far behind the front is held by its base command as before.
//
// Nothing in it follows the calendar or names a country. It binds the computer's staffs alone: a player's corps sail
// when he says. The landings a great choice's own plan names are the plan's, as before.
//
// With the switch off nothing here is read or written, and it keeps nothing in a save. This file is a leaf: the
// switch, its numbers and its words.

import data from '../../data/campaign/islekeep.json';
import type { Game } from './types';

/** The switch as set (the flag 'islekeep'; Options row "Taken islands keep a guard"). */
export const isleKeepOn = (g: Game): boolean => g.flags.islekeep === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. */
export function setIsleKeep(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.islekeep = 1;
  else delete g.flags.islekeep;
  return isleKeepOn(g) === on;
}

const SAYS = (data as unknown as { says: { on: string; off: string; no: string } }).says;

/** What the Options row answers when it is pressed. */
export const isleKeepHelp = (g: Game): string => (g.flags.open !== 1 ? SAYS.no : isleKeepOn(g) ? SAYS.on : SAYS.off);
