// More air groups by sea (release 2; built switched off on 24 December 2026, for Brian to choose). Found by playing
// America through a whole war on the whole-world map that day: one air group a month crosses an ocean, however many
// ships a country has built, so in November 1943 22 of America's 52 groups still stood in Georgia, Louisiana,
// Washington and Atlanta, and every month ended with the same order for one group more. What a country has on hand
// decides, never a fixed count.
//
// Where this rule reads, the first group of a month still crosses for nothing, as it always did, and more can follow it
// in the same month: each takes the place of one corps in the month's troopships (navy.ts liftLeft), and at most the
// table's share of those ships carries aircraft, so the army never finds every ship full of crates. A country with
// ships for one corps still sends one group a month. Every other condition of the crossing stands (air.ts
// whyNotShipAir): a friendly airfield, room there for the whole group, a group that has not moved or flown.
//
// The player and the computer alike: a staff whose army has crossed an ocean sends its air groups after it (ai.ts
// `follow`) with the shipping its army leaves over that month.
//
// Behind the flag 'cratedair', in the grand campaign at the stops the table names, on the chart that reaches the far
// side (as postroom.ts reads). It keeps one key in a save, and only once a second group has sailed in a month:
// 'fy:airs:<country>', the month and how many followed the first. With the switch off nothing here is read or written.
//
// A leaf beside air.ts and navy.ts: nothing of any of them runs as the files load.

import data from '../../data/campaign/cratedair.json';
import type { Game } from './types';
import { SHIP_AIR_ONE, SHIP_AIR_TIP } from './air';
import { liftLeft, useLift } from './navy';
import { stopOf } from './history';
import { farOn } from './world';

interface Rules { share: number; stops: number[]; says: Record<string, string> }
export const CRATED = data as unknown as Rules;

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));

/** The switch as set (the options row). */
export const cratedSet = (g: Game): boolean => g.flags.cratedair === 1;
/** Switches the rule on or off in a campaign under way. Groups already sent stay sent. */
export function setCrated(g: Game, on: boolean): boolean {
  if (on) g.flags.cratedair = 1;
  else delete g.flags.cratedair;
  return cratedSet(g);
}
/** True where the rule reads: the switch on, in the grand campaign, at the stops that keep no book, on the whole-world chart. */
export const cratedOn = (g: Game): boolean => g.flags.cratedair === 1 && g.flags.open === 1 && CRATED.stops.includes(stopOf(g)) && farOn(g);

/** The switch's own words. */
export const cratedSays = (on: boolean): string => (on ? CRATED.says.on : CRATED.says.off);

// How many followed the first this month, kept in one number with the month they sailed in.
const MONTH = 100;
const key = (nat: string): string => `fy:airs:${nat}`;
const followed = (g: Game, nat: string): number => {
  const v = g.flags[key(nat)] ?? 0;
  return Math.floor(v / MONTH) === g.turn ? v % MONTH : 0;
};
/** Whether the month's first group, the one that sails for nothing, has gone. */
const firstGone = (g: Game, nat: string): boolean => g.flags[`fy:air:${nat}`] === g.turn;
/** The corps' places that may carry aircraft in a month, whatever has sailed. */
const places = (g: Game, nat: string): number => Math.floor(g.nations[nat].sealift * CRATED.share + 1e-6);

/** How many more groups can take a corps' place in this month's ships (0 where the rule does not read). */
export const cratesLeft = (g: Game, nat: string): number =>
  (cratedOn(g) ? Math.max(0, Math.min(places(g, nat) - followed(g, nat), Math.floor(liftLeft(g, nat) + 1e-6))) : 0);

/** Why no air group of a country can put to sea this month, whichever it is and wherever it is bound; null if one can. */
export function noCrates(g: Game, nat: string): string | null {
  if (!firstGone(g, nat)) return null;
  if (!cratedOn(g)) return SHIP_AIR_ONE;
  if (cratesLeft(g, nat) > 0) return null;
  return places(g, nat) < 1 ? CRATED.says.none : places(g, nat) - followed(g, nat) < 1 ? CRATED.says.share : CRATED.says.lift;
}

/** Counts a group that has put to sea: the month's first, or one more in a corps' place. */
export function cratesSailed(g: Game, nat: string): void {
  if (firstGone(g, nat) && cratedOn(g)) {
    g.flags[key(nat)] = g.turn * MONTH + followed(g, nat) + 1;
    useLift(g, nat);
  }
  g.flags[`fy:air:${nat}`] = g.turn;
}

/** What a button that sends a group over the ocean says before it is pressed. */
export function cratesTip(g: Game, nat: string): string {
  if (!cratedOn(g)) return SHIP_AIR_TIP;
  const n = cratesLeft(g, nat);
  if (firstGone(g, nat)) return noCrates(g, nat) ?? fill(CRATED.says.next, { n, s: n === 1 ? '' : 's' });
  return fill(CRATED.says.first, { more: n > 0 ? fill(CRATED.says.more, { n }) : '' });
}

/** What the next group to sail costs, for the line that gives its way (ferry.ts); empty where it costs nothing or none can sail. */
export const cratesCost = (g: Game, nat: string): string => (firstGone(g, nat) && cratesLeft(g, nat) > 0 ? CRATED.says.place : '');
