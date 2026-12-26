// The way to an enemy overseas (release 2, behind g.flags.wayover): the switch, its numbers and its words.
//
// The find (the playtest of late wars, 26 December 2026): an America played by hand beat Germany by January 1944 and
// then never got at Japan. For 23 months its army stood at home, 23 to 45 corps of it on quays, its battle fleet lay in
// harbour under his admirals, and the pages offered Borneo, Tarakan and the Philippines. Three things were missing:
//
//   - nobody said where the army has to go. The page of sea crossings lists ways over and the danger of each; which of
//     them leads to the enemy's capital, from which quay, and with how many corps, was the player's to work out over
//     three pages (wayover.ts works it out);
//   - the reserves over the sea go only to a front that is short of troops (seareserves.ts), and a quay is no front;
//   - his admirals clear a crossing he has named only with fleets on patrol duty, and the fleet table has America's two
//     strongest on harbour duty (navy.ts hisWay).
//
// This file is a leaf: navy.ts reads it. With the switch off nothing here or in wayover.ts is read or written. No
// computer country asks anything of it.

import data from '../../data/campaign/wayover.json';
import type { Game } from './types';

export const WAYOVER = data as unknown as {
  cover: { odds: number; least: number; move: number };
  /** Corps in the force; the chance from which his staff would land; months within which a corps must reach the quay; a corps's least strength in divisions; the share lost at sea from which his staff would not sail. */
  force: number; win: number; gather: number; corps: number; risk: number;
  /** Fewer corps than this at one harbour are no landing force on a great power's shore: no way is named for them. */
  few: number;
  /** Corps ashore in an enemy's country from which they are a front of their own, and his staff stops planning the next wave. */
  foothold: number;
  /** The places whose corps are looked at, the strongest first. */
  places: number;
  /** Fighters called up for the sky over his beach: past the margin that wins it, and the share of the groups elsewhere that moves each month (air.ts callUp). */
  sky: { over: number; share: number };
  says: { on: string; off: string; no: string };
};

/** The switch as set (the flag 'wayover'; Options row "The way to an enemy overseas"). */
export const wayOverOn = (g: Game): boolean => g.flags.wayover === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. */
export function setWayOver(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.wayover = 1; else delete g.flags.wayover;
  return wayOverOn(g) === on;
}

/** What the Options row answers when it is pressed. */
export const wayOverHelp = (g: Game): string => (g.flags.open !== 1 ? WAYOVER.says.no : wayOverOn(g) ? WAYOVER.says.on : WAYOVER.says.off);
