// Neutral harbours are closed (release 2; built 24 December 2026, switched on by Brian's pick that day). His rule for
// the whole game: what is on the map decides, never the calendar. Found by playing whole Pacific wars that day: while
// Japan and the Soviet Union were at peace, Australian troops gathered at Sovetskaya Gavan to land at Kyoto, and
// America's fleet sailed out of Vladivostok into the Tsushima Strait. A harbour was open to every ally of its holder,
// whatever wars the holder was in.
//
// Where this rule reads, a harbour held by a friend is shut to a country's warships and troopships while that country
// is at war with a great power the holder is at peace with, and that power's own home coast lies within a landing's reach
// of the harbour (neutralports.json 'reach' seas, counted on the plain chart of the seas). So Vladivostok is shut to
// everyone fighting Japan until the Soviet Union fights Japan too, and Murmansk, far from any coast of Japan's, stays
// open. Shut means (navy.ts holds the hooks, one line each):
//   1. no fleet of that country takes it as its base, and one found there as its month opens moves out (leaveShut);
//   2. no landing is launched from it, and no corps is shipped into it. Shipping out of it stays allowed.
// Supply and trade are not touched. It reads who is at war with whom and who holds what, never the date, for the
// player and the computer alike.
//
// Behind the flag 'neutralports', in the grand campaign at the stops the table names, on the chart that reaches the far
// side (as takenheld.ts reads). It keeps nothing: a save has no new field. With the switch off nothing here is read.
//
// A leaf beside game.ts: it calls game.ts's functions only when it is asked, never as the files load.

import data from '../../data/campaign/neutralports.json';
import { lookAt } from './look';
import type { Game, Region } from './types';
import { allied, atWar, placeName, theName } from './game';
import { stopOf } from './history';
import { farOn } from './world';

export const NEUTRAL = data as unknown as { reach: number; stops: number[]; foes?: string[]; says: Record<string, string> };

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m)).replace(/(States|Netherlands)'s/g, "$1'");

/** The switch as set (the options row). */
export const neutralSet = (g: Game): boolean => g.flags.neutralports === 1;
/** Switches the rule on or off in a campaign under way. It keeps nothing, so there is nothing to strike. */
export function setNeutral(g: Game, on: boolean): boolean {
  if (on) g.flags.neutralports = 1;
  else delete g.flags.neutralports;
  return neutralSet(g);
}
/** True where the rule reads. */
export const neutralOn = (g: Game): boolean => g.flags.neutralports === 1 && g.flags.open === 1 && NEUTRAL.stops.includes(stopOf(g)) && farOn(g);

// The coasts within reach of each harbour, on the plain chart of the seas: the chart never changes in a campaign, so
// they are counted once for each harbour asked about and kept beside the campaign's own list of seas.
const NEAR = new WeakMap<object, Map<number, number[]>>();
const ON_SEA = new WeakMap<object, number[][]>();

/** The provinces with a coast within `reach` seas of r (a coast on one of r's own seas is 1 away), r itself left out. */
export function coastsNear(g: Game, r: Region): number[] {
  let kept = NEAR.get(g.seas);
  if (!kept) NEAR.set(g.seas, (kept = new Map()));
  let out = kept.get(r.id);
  if (out) return out;
  let onSea = ON_SEA.get(g.seas);
  if (!onSea) {
    onSea = g.seas.map(() => [] as number[]);
    for (const c of g.regions) for (const z of c.seas) onSea[z]?.push(c.id);
    ON_SEA.set(g.seas, onSea);
  }
  const d = new Int16Array(g.seas.length);
  const q: number[] = [];
  for (const z of r.seas) if (g.seas[z] && !d[z]) { d[z] = 1; q.push(z); }
  for (let i = 0; i < q.length; i++) {
    if (d[q[i]] >= NEUTRAL.reach) continue;
    for (const j of g.seas[q[i]].adj) if (!d[j]) { d[j] = d[q[i]] + 1; q.push(j); }
  }
  const seen = new Set<number>();
  for (const z of q) for (const id of onSea[z]) if (id !== r.id) seen.add(id);
  out = [...seen].sort((a, b) => a - b);
  kept.set(r.id, out);
  return out;
}

/** Why a harbour is shut to a country: who holds it, and the enemy that holder is at peace with. */
export interface Shut { host: string; foe: string }

/**
 * Whether harbour r is shut to nat's warships and troopships, and why; null where it is open to them as far as this
 * rule goes (its own harbour, one no friend holds, which is closed to it already, and every harbour with the switch
 * off). Shut: its holder is a friend of nat's at peace with an enemy nat is fighting, and that enemy still holds a
 * coast of its own home country within reach.
 */
export function harbourShut(g: Game, nat: string, r: Region | undefined | null): Shut | null {
  const L = r ? lookAt(g) : null;
  return L ? L.onceOf(r!, `shut:${nat}`, () => shutNow(g, nat, r)) : shutNow(g, nat, r);
}
function shutNow(g: Game, nat: string, r: Region | undefined | null): Shut | null {
  if (!r || !r.port || !r.seas.length || g.flags.neutralports !== 1 || !neutralOn(g)) return null;
  const host = r.ctrl;
  if (host === nat || !allied(g, nat, host)) return null;
  const wars = g.nations[nat]?.atWar;
  if (!wars?.length) return null;
  // (The table names the only enemies whose peace with the holder shuts a harbour, the great powers: 'foes'. Empty, every
  // enemy counts; small quarrels then shut harbours nobody would expect, Thailand's to Japan over China.)
  const only = NEUTRAL.foes?.length ? NEUTRAL.foes : null;
  let near: number[] | null = null;
  for (const foe of wars) {
    if (foe === host || (only && !only.includes(foe)) || !g.nations[foe]?.alive || atWar(g, host, foe)) continue;
    near ??= coastsNear(g, r);
    for (const id of near) { const c = g.regions[id]; if (c.owner === foe && c.ctrl === foe && !c.overseas) return { host, foe }; }
  }
  return null;
}

const words = (g: Game, r: Region, s: Shut): Record<string, string> => ({
  PLACE: placeName(r.name, true), place: placeName(r.name), host: theName(g.nations[s.host]), foe: theName(g.nations[s.foe]),
});

/** The sentence that refuses a harbour as a fleet's base or a corps' port of arrival, or null where it is open. */
export function shutLine(g: Game, nat: string, r: Region | undefined | null): string | null {
  const s = harbourShut(g, nat, r);
  return s ? cap(fill(NEUTRAL.says.shut, words(g, r!, s))) : null;
}

/** The sentence that refuses a landing from a shut harbour, or null where it is open. */
export function shutFromLine(g: Game, nat: string, r: Region | undefined | null): string | null {
  const s = harbourShut(g, nat, r);
  return s ? cap(fill(NEUTRAL.says.shutFrom, words(g, r!, s))) : null;
}

/** The news of a fleet that leaves a shut harbour for `to`, or turns back from it (no `to`). */
export function leftLine(g: Game, fleet: string, r: Region, s: Shut, to?: Region): string {
  const w = { ...words(g, r, s), Fleet: cap(fleet), to: to ? placeName(to.name) : '' };
  return fill(to ? NEUTRAL.says.left : NEUTRAL.says.leftBack, w);
}

const cap = (t: string): string => (t ? t[0].toUpperCase() + t.slice(1) : t);

/** What the switch does, for the act's answer and the options row. */
export const neutralSays = (on: boolean): string => (on ? NEUTRAL.says.on : NEUTRAL.says.off);
