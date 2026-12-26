// Peace at a price (release 2; the Pacific playtest of 24 December 2026, notes J38, J60 and A62).
//
// Peace by asking (parley.ts) lets the side that wins stop a war. The side that loses had no such door: a month after
// the Soviet Union marched into Manchuria, with that war going badly, PEACE TALKS told Japan's player that peace came
// once Moscow's ground was his ("When the war turns against you PEACE TALKS has no door"). Britain's dominions each
// wanted eight points' worth of their own home ground taken before they would talk, long after Britain might have
// signed. And a truce was broken at one press with no price named.
//
// Where this rule reads, three things change, all of them in parley.ts:
//   an enemy that will not sign as things stand names the price it would sign for today, in ground;
//   the dominions the computer runs sign when Britain does, and are counted with Britain until then;
//   a player who breaks a truce finds no enemy that signs with him for a year; and where he had given ground for that
//   peace, everyone else he gave ground to for theirs is at war with him again the same day (Brian's pick of 26 December
//   2026, "End all your peace deals"; `word` in the data, 0 for a year without peace alone).
//
// This file is a leaf: the switch, the numbers and the words.
import data from '../../data/campaign/cedepeace.json';
import type { Game } from './types';

export const CEDE = data as unknown as {
  rise: number; most: number; began: number; share: number; front: number; works: number; weak: number; enough: number;
  young: number; finish: number; broke: number; word: number; named: number; shift: number;
  losing: number; closing: number; closed: number; counts: number;
  says: Record<string, string>;
};

/** The switch as set (the flag 'cede'; Options row "Peace at a price"). */
export const cedeSet = (g: Game): boolean => g.flags.cede === 1;

/**
 * Sets the switch. Switched off, the mark of a truce broken goes with it, the marks of whose ground a peace settled
 * (parley.ts cededBy), the month a truce ran out, and the guards a peace posted, which come off their hold where they
 * still stand; a peace already signed stays signed.
 */
export function setCede(g: Game, on: boolean): void {
  if (on) { g.flags.cede = 1; return; }
  delete g.flags.cede;
  for (const k of Object.keys(g.flags)) {
    if (k.startsWith('cede:post:')) { const c = g.corps.find((u) => u.id === Number(k.slice(10))); if (c && !c.dead && c.reg === g.flags[k] - 1) c.hold = false; }
    if (k.startsWith('parley:broke:') || k.startsWith('parley:ran:') || k.startsWith('cede:')) delete g.flags[k];
  }
}

export const cedeSays = (on: boolean): string => (on ? CEDE.says.on : CEDE.says.off);
