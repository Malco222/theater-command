// The coast watch reports real sailings (release 2; built 25 December 2026, ON since the owner's pick of that day). From the
// Pacific playtest of 24 December 2026, notes J56, J67 and A61: as Japan the watch warned thirteen times of landings
// at Kushiro and Kyoto that never came, and none of the four landings that did come was warned of; as America it
// warned four months running of the same force. "After the second a player stops moving troops for it."
//
// The older watch reports any two corps left standing on any quay within a landing of the player's home coast, and
// names the coast nearest that quay. It never asks whether they can cross. Where this rule reads, the watch asks what
// the enemy's staff asks itself before a landing, of every shore the player holds, as his month opens: is there a
// force free for it in a harbour within reach, is the way open, is the sky over the shore his, is the crossing safe
// enough, and would the force win the beach and hold it. A shore that passes is reported, by a card and a red row,
// and one he then covers leaves the row at once. A landing that cannot sail is not reported at all.
//
// How this was found. Two earlier models were measured on three of the playtest's wars (sixteen landings on shores the
// player held, all of them hops of a computer staff, ai.ts hop) and put aside. Reading the shores a staff had named
// for its fleet (the flags st:hop) named four of the sixteen ahead and listed forty that never sailed: a staff names
// only the shores it cannot yet sail for, and lands wherever a way lies open first. Playing every enemy's hops on a
// copy of the game as the month opened named seven of the sixteen and cost a third of a month's end. This model asks
// the same questions of the map as it stands, for a tenth of that: eight of the sixteen stood in the row as their
// month opened, and the older watch had warned of none (the figures are in truewatch.json, _about.limit).
//
// It changes what the player is told and nothing else: no staff plans or lands differently, and a war between
// computers is the same war with the switch on or off.
//
// This file is a leaf: the switch, the table and the words. What is asked of the map is watchnow.ts's.
import data from '../../data/campaign/truewatch.json';
import type { Game } from './types';

export const TRUEWATCH = data as unknown as {
  again: number; cardVp: number; news: number; thin: number; names: number; cardNames: number; keep: number; quays: number;
  says: Record<'on' | 'off' | 'card' | 'cardMany' | 'cardMore' | 'stop' | 'stopBare' | 'stopMany' | 'rowOne' | 'rowMany' | 'rowTip' | 'rowLine' | 'rowMore' | 'rowMoreOne' | 'rowOldOne' | 'rowOld' | 'oldOne' | 'oldMany' | 'oldLong' | 'oldTip' | 'oldSaid' | 'oldSaidOne' | 'page' | 'pageHead' | 'pageHeadOne' | 'pageHeadNone' | 'pageNote' | 'pageNews' | 'pageOld' | 'pageForce' | 'pageForceMany' | 'pageBare' | 'pageHeld' | 'pageHeldOne' | 'truceTheir' | 'truceIts' | 'truceBoth' | 'truceBare' | 'truceThin', string>;
};

/** The switch as set (the flag 'truewatch'; Options row "The coast watch reports real sailings"). */
export const trueWatchSet = (g: Game): boolean => g.flags.truewatch === 1;

/** Sets the switch. Switched off, the open shores kept for the row and the months each was last warned of go with it. */
export function setTrueWatch(g: Game, on: boolean): boolean {
  if (on) { g.flags.truewatch = 1; return true; }
  delete g.flags.truewatch;
  for (const k of Object.keys(g.flags)) if (k.startsWith('tw:') || k.startsWith('twc:')) delete g.flags[k];
  return false;
}

/** True where the rule reads: the switch on, in the grand campaign. */
export const trueWatchOn = (g: Game): boolean => trueWatchSet(g) && g.flags.open === 1;

/** The switch's own words. */
export const trueWatchSays = (on: boolean): string => (on ? TRUEWATCH.says.on : TRUEWATCH.says.off);

/** A sentence of the table with its words filled in. */
export const watchFill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));
