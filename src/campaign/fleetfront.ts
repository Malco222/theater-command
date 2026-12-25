// Fleets go back to the front (release 2, behind g.flags.fleetfront, off as shipped; not yet offered to the owner).
//
// The find (the Pacific thread, 25 December 2026: thirty saves of whole wars between the computers, History's shape,
// the whole world). In twelve of them America's Pacific Fleet, fourteen to twenty battleships, lay at Santa Barbara in
// California from its first bad month to the end of the war and fought nothing. The seas around Japan stayed shut, no
// landing on its home islands could sail, and those were the wars in which Japan held out longest.
//
// Why. A fleet struck at anchor withdraws to a harbour out of the strikers' reach (navy.ts withdraws), and nothing ever
// brings it forward again. The rule that should, standing forward (the design director's ruling of 25 November 2026),
// waits for the balance work's record of a danger at peace, which never joined, so it has never acted in a game. And
// the staff that sends a fleet to cover a landing looks only among fleets based on the Pacific's own ground, which
// California is not (navy.ts coverBases).
//
// With this on, each month a computer staff at war, and the player's admirals where they run his navy, look at every
// fleet on patrol duty that meets no enemy within its reach, or meets one only at the very edge of it:
//   - it moves its base to a friendly harbour no more than a month's voyage away from which it reaches at least twice
//     as many of the enemy's coasts, ships and sea lanes: the harbour it was driven from first, then one with a town or
//     works before a bare anchorage, then the shortest voyage, then the most of the enemy;
//   - never one within reach of an enemy airfield's bombers, and one that enemy carriers could strike only where its
//     side's ships there would be the stronger;
//   - not in the four months after it has withdrawn from a harbour;
//   - and it keeps to its own war: a fleet that faces the Pacific never leaves for the Atlantic, nor the other way
//     round, which is what kept the November rule waiting.
// So a fleet driven off comes back once the danger has passed, and when the front moves on it follows, harbour by
// harbour.
//
// Nothing in it follows the calendar. It reads the map and what the fleet's own side has found of the enemy. A fleet
// the player has ordered himself, one tied to a station, one covering a landing and the raiders stay as they are, and so
// does Japan's main fleet, which has a rule of its own (navy.ts keptTogether).
//
// With the switch off nothing here is read or written. This file is a leaf: the switch, its numbers and its words.

import data from '../../data/campaign/fleetfront.json';
import type { Game } from './types';

export const FLEETFRONT: { edge: number; gain: number; odds: number; rest: number; coast: string[] } =
  data as unknown as { edge: number; gain: number; odds: number; rest: number; coast: string[] };

/** The switch as set (the flag 'fleetfront'; Options row "Fleets go back to the front"). */
export const fleetFrontOn = (g: Game): boolean => g.flags.fleetfront === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. Off takes its marks with it. */
export function setFleetFront(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.fleetfront = 1;
  else {
    delete g.flags.fleetfront;
    for (const k of Object.keys(g.flags)) if (k.startsWith('ff:') || k.startsWith('fh:')) delete g.flags[k];
  }
  return fleetFrontOn(g) === on;
}

const SAYS = {
  on: 'Fleets go back to the front: a fleet that has withdrawn, or that the war has left behind, moves its base forward again to a safe harbor nearer the enemy.',
  off: 'Fleets go back to the front is switched off: a fleet that has withdrawn from a bombed harbor stays where it went, as before.',
  no: 'Fleets go back to the front is a rule of the grand campaign on the whole world.',
};

/** What the Options row answers when it is pressed. */
export const fleetFrontHelp = (g: Game): string => (g.flags.open !== 1 ? SAYS.no : fleetFrontOn(g) ? SAYS.on : SAYS.off);

/** Marks a fleet that withdraws this month (navy.ts withdraws), and the harbour it leaves: it rests before it goes forward again, and goes back there first. */
export function noteWithdrawn(g: Game, id: number, from: number): void {
  if (!fleetFrontOn(g)) return;
  g.flags[`ff:${id}`] = g.turn;
  if (from >= 0) g.flags[`fh:${id}`] = from + 1;
}

/** The harbour a fleet was last driven from, or -1. */
export const leftHarbour = (g: Game, id: number): number => (g.flags[`fh:${id}`] ?? 0) - 1;

/** Whether a fleet still rests from its last withdrawal. */
export const restsFromFront = (g: Game, id: number): boolean => { const t = g.flags[`ff:${id}`]; return t !== undefined && g.turn - t < FLEETFRONT.rest; };
