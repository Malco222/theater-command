// Rifle works (release 2, behind g.flags.rifleworks): the switch, its numbers, its words and the bare marks.
//
// The find (the campaign playtest of Saturday's update, 26 December 2026, find 5): China's player was rich and could
// not buy an army. From autumn 1941 the treasury climbed without end, 43,000 at the end of 1942, with 45 divisions; what
// refused every corps was rifles: 21,300 to a division, 200 in store, 4,500 a month from the three arsenals of the
// record, whatever he built. The gain was a figure no building, research or purchase could raise, which is the one
// thing this game promises not to do to a player: his army is what he builds, not what the record built.
//
// With the switch on, a country whose rifles bind (rifles.json) orders RIFLE WORKS from the arsenal, as it orders guns
// or an airfield: up to three levels a place, in a city of its home country or where one of the record's arsenals
// stands. Each level makes RIFLEWORKS.each rifles a month for as long as the country holds the place: a works is lost
// with its ground and stands again when the ground is won back, as the record's arsenals do. The levels are marks on
// the game ('wk:rifles:<region>'), so a save carries them; nothing reads a mark while the switch is off.
//
// This file is a leaf: rifles.ts gives the built works to the shelf (arms.ts builtFrom), arsenal.ts offers, delivers
// and lets a computer staff order them. With the switch off nothing here is read or written.

import data from '../../data/campaign/rifleworks.json';
import type { Game } from './types';

export const RIFLEWORKS = data as unknown as {
  /** Rifles a month one level makes. */
  each: number;
  /** A computer staff's own orders: whether it gives any, and the infantry corps its store and a year's rifles should arm before it stops. */
  ai: { on: boolean; corps: number };
  says: { on: string; off: string; no: string; note: string; none: string; full: string; home: string; site: string; sites: string; done: string; hint: string };
};

/** The switch as set (the flag 'rifleworks'; Options row "Build your own rifle works"). */
export const rifleWorksOn = (g: Game): boolean => g.flags.rifleworks === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. */
export function setRifleWorks(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.rifleworks = 1; else delete g.flags.rifleworks;
  return rifleWorksOn(g) === on;
}

/** What the Options row answers when it is pressed. */
export const rifleWorksHelp = (g: Game): string => (g.flags.open !== 1 ? RIFLEWORKS.says.no : rifleWorksOn(g) ? RIFLEWORKS.says.on : RIFLEWORKS.says.off);

/** The level of rifle works built in a province: the bare mark, whoever holds the ground and whatever the switch says. */
export const rifleWorksMark = (g: Game, region: number): number => g.flags[`wk:rifles:${region}`] ?? 0;

/** The level of rifle works at work in a province: none with the switch off. */
export const rifleWorksAt = (g: Game, region: number): number => (rifleWorksOn(g) ? rifleWorksMark(g, region) : 0);

/** Fills a sentence's {words}. */
export const fill = (s: string, w: Record<string, string | number>): string => s.replace(/\{(\w+)\}/g, (_, k: string) => String(w[k] ?? ''));
