// Ships in harbour (release 2; built switched off on 22 December 2026, for Brian to choose). His rule for the whole
// game: battles are decided by what is on the field, never by the calendar or by what really happened, and "it doesnt
// always happen the same way. i want it to feel diferent each time." The fault this mends: a surprise raid on Pearl
// Harbor by the computer's Japan sank half of everything in the harbour, and the same half every war.
//
// Two things behind one switch (the flag 'berths'), the grand campaign only, the same for every navy and for the player
// on either end:
//   1. A harbour's own law of hits (air.ts shipHitsBy reads it from the law object, where it is absent with the switch
//      off): crews go for the big ships, each class has its own limit, the later hits pile on ships already sinking,
//      and each raid has its own luck, drawn here from the war's seed and never from the battle dice.
//   2. A computer's fleet waiting at a forward base in a tense peace spends some months at sea (navy.ts, navalUpkeep,
//      which holds that part beside the far side's own row 'cruise').
// Everything is in data/campaign/berths.json. With the switch off nothing here is read or written.
//
// A leaf: it imports types, the seed's hash and its own data alone, so air.ts and navy.ts can read it whatever order
// the game's files load in.

import data from '../../data/campaign/berths.json';
import { Rng, hashString } from '../core/rng';
import type { Game, Ships } from './types';

interface Rules {
  harbour: { aim: Ships; takes: Ships; most: Ships; pile: number; luck: { all: number; each: number; least: number; most: number } };
  sea: { ships: number; near: number; out: number; post: number; chance: { cv: number; bb: number }; oilMonths: number; oil: number; seen: number; most: number; ferry: number };
  says: { on: string; off: string; why: { ferry: string; drill: string; plain: string }; goneOwn: string; goneFoeCv: string; goneFoeBb: string; goneFoe: string };
}
export const BERTHS = data as unknown as Rules;

/** The switch as set (the options row). */
export const berthsSet = (g: Game): boolean => g.flags.berths === 1;
/** Switches it on or off in a campaign under way. Ships already sunk stay sunk, and a fleet at sea comes in as its month opens. */
export function setBerths(g: Game, on: boolean): boolean {
  if (on) g.flags.berths = 1;
  else delete g.flags.berths;
  return berthsSet(g);
}
/** True where it reads: the switch on, in the grand campaign. */
export const berthsOn = (g: Game): boolean => g.flags.berths === 1 && g.flags.open === 1;

/**
 * A harbour's own law, as a raid's law of hits carries it (air.ts ShipLaw.berths): where the hits fall by class, what a
 * ship of each class takes, the most of each class a raid can sink, how fast later hits pile on ships already hit,
 * and this raid's luck by class (1: even luck).
 */
export interface BerthsLaw { aim: Ships; takes: Ships; most: Ships; pile: number; luck: Ships; /** (Every bomber counts, everyhit.ts, only with its switch on: the first ship of a class has at least this much of her to lose.) */ alone?: Ships }

const CLASSES = ['bb', 'cv', 'ca', 'dd', 'ss'] as const;
const clamp = (x: number, a: number, b: number): number => Math.max(a, Math.min(b, x));
/** A draw from the bell curve (mean 0, spread 1) on the war's seed and a key: the same key, the same draw. */
function bell(g: Game, key: string): number {
  const r = new Rng(hashString(`${g.seed}:berths:${key}`));
  const u = Math.max(1e-9, r.next()), v = r.next();
  return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v);
}

/**
 * The harbour's law for one raid, or null where the switch is off: berths.json's numbers and the raid's own luck. The
 * luck is drawn from the war's seed, the month, the harbour, who raids it and the groups that fly, so a raid asked
 * twice (the forecast's assessment, the battle's, the booking's) is the same raid, and nothing of the battle's dice
 * moves. `even`: at even luck, for a forecast.
 */
export function berthsLaw(g: Game, nat: string, harbour: number, groups: number[], even = false): BerthsLaw | null {
  if (!berthsOn(g)) return null;
  const H = BERTHS.harbour, L = H.luck;
  const luck: Ships = { bb: 1, cv: 1, ca: 1, dd: 1, ss: 1 };
  if (!even) {
    const key = `${g.turn}:${harbour}:${nat}:${[...groups].sort((a, b) => a - b).join('.')}`;
    const all = bell(g, `${key}:all`) * L.all;
    for (const c of CLASSES) luck[c] = clamp(Math.exp(all + bell(g, `${key}:${c}`) * L.each), L.least, L.most);
  }
  return { aim: { ...H.aim }, takes: { ...H.takes }, most: { ...H.most }, pile: H.pile, luck };
}

/** A raid's law of the harbour at even luck (a forecast never knows the raid's luck). */
export const evenBerths = (b: BerthsLaw): BerthsLaw => ({ ...b, luck: { bb: 1, cv: 1, ca: 1, dd: 1, ss: 1 } });

/** A line of berths.json with its {words} filled. */
export const berthsSay = (line: string, words: Record<string, string>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => words[k] ?? m);
