// Follow the first wave ashore (release 2; built switched off on 24 December 2026, for Brian to choose). Found by
// playing America through a whole war on the whole-world map that day: four corps landed in Normandy and took it, and
// no second force could follow them, for troops are shipped only from port to port: "Normandy has no port". A landing
// that was still fighting could be joined; one that had won could not.
//
// Where this rule reads, a coast that a side has landed on and taken stays open to that side's troopships for the
// table's months, port or no port. A corps is shipped to it as to a port (navy.ts whyNotQuay, one line there), with
// three differences: it sails from a harbour within a landing's reach, as the first wave did; the beach must have been
// taken from the sea, never marched into; and when the months are over the place needs a port like any other. The
// crossing's danger, the lift it takes, the room ashore and a harbour's own rules stand as for every sailing.
//
// It reads two marks the landing itself has always left (navy.ts landCorps): 'shoreWon', the month a shore was won
// from the sea or the air, and 'landedAt', who landed there and when. So it is for the country that landed and all its
// allies, the player and the computer alike; a computer staff sends its men ashore first to a beach that is still a
// front (ai.ts `lodged` and `followAshore`).
//
// Behind the flag 'secondwave', in the grand campaign at the stops the table names, on the chart that reaches the far
// side (as postroom.ts reads). It keeps nothing: a save has no new field. With the switch off nothing here is read.
//
// A leaf beside navy.ts: it calls navy.ts's and game.ts's functions only when it is asked, never as the files load.

import data from '../../data/campaign/secondwave.json';
import type { Game, Region } from './types';
import { allied, placeName } from './game';
import { NAVY, seaPath } from './navy';
import { stopOf } from './history';
import { farOn } from './world';

interface Rules { months: number; staff: number; stops: number[]; says: Record<string, string> }
export const WAVE = data as unknown as Rules;

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));

/** The switch as set (the options row). */
export const waveSet = (g: Game): boolean => g.flags.secondwave === 1;
/** Switches the rule on or off in a campaign under way. It keeps nothing: troops already ashore stay there. */
export function setWave(g: Game, on: boolean): boolean {
  if (on) g.flags.secondwave = 1;
  else delete g.flags.secondwave;
  return waveSet(g);
}
/** True where the rule reads: the switch on, in the grand campaign, at the stops that keep no book, on the whole-world chart. */
export const waveOn = (g: Game): boolean => g.flags.secondwave === 1 && g.flags.open === 1 && WAVE.stops.includes(stopOf(g)) && farOn(g);

/** The switch's own words. */
export const waveSays = (on: boolean): string => fill(on ? WAVE.says.on : WAVE.says.off, { months: WAVE.months });

/** The month a country's side took this portless coast from the sea, or null: marched into, another side's landing, or none. */
function wonIn(g: Game, nat: string, r: Region): number | null {
  if (!waveOn(g) || r.port || !r.seas.length || !allied(g, nat, r.ctrl)) return null;
  const won = g.flags[`shoreWon:${r.id}`];
  if (won === undefined) return null;
  // (Whoever of the side landed there: the mark is written as the ships sail, in the month the shore is won or before it.)
  const ours = Object.keys(g.nations).some((n) => { const at = g.flags[`landedAt:${r.id}:${n}`]; return at !== undefined && at >= won - WAVE.months && allied(g, nat, n); });
  return ours ? won : null;
}

/** How many months more a beach takes a country's ships, this one counted: 0 where it takes none. */
export function beachMonths(g: Game, nat: string, r: Region): number {
  const won = wonIn(g, nat, r);
  return won === null ? 0 : Math.max(0, won + WAVE.months + 1 - g.turn);
}
/** Whether a coast without a port takes a country's troopships this month, because its side has just landed there. */
export const beachOpen = (g: Game, nat: string, r: Region): boolean => beachMonths(g, nat, r) > 0;

/** Why no ship lands troops over an open beach from this harbour, or null if one can: it lies beyond a landing's reach. */
export function beachFar(g: Game, nat: string, from: Region, to: Region): string | null {
  if (to.port || seaPath(g, nat, from, to, { max: NAVY.landing.range })) return null;
  return fill(WAVE.says.far, { place: placeName(to.name, true), from: placeName(from.name), range: NAVY.landing.range });
}

/** What a coast without a port is told once its beach has closed; null where the side never took it from the sea. */
export const beachShut = (g: Game, nat: string, r: Region): string | null =>
  (wonIn(g, nat, r) === null || beachOpen(g, nat, r) ? null : fill(WAVE.says.shut, { place: placeName(r.name, true), months: WAVE.months }));

/** The line on a province's card while its beach is open: for how long, and what to press. Empty otherwise. */
export function beachSays(g: Game, nat: string, r: Region): string {
  const n = beachMonths(g, nat, r);
  if (!n) return '';
  return fill(WAVE.says.open, { left: n === 1 ? WAVE.says.this : fill(WAVE.says.more, { n: n - 1, s: n === 2 ? '' : 's' }), range: NAVY.landing.range });
}
