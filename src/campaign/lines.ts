// Where a country builds its units (release 2, quickbuild.ts; Brian, 24 December 2026 13:05Z: "some of the larger
// cities should be able to make multiple units at one time ... they're leveraging the cities size and manufacturing and
// production might").
//
// A city has as many lines as it has factories, and a line builds one thing at a time: a corps of tanks, lorries or
// guns, or a wing of aircraft. Every town also trains one unit of foot or crews at a time, and a shipyard has as many
// slips as its level. An order keeps the city whose line it holds in Build.line until it is handed over. When the city
// asked for has no line free the order goes to the next that has one, so a big country is never told to wait while a
// factory stands idle. A captured town's factories count for the country that holds it once the town has settled
// (buildings.ts settleLeft). All of it only with the switch on; off, no order carries a line and nothing here is asked.

import { QUICK, quick, quickNeeds } from './quickbuild';
import { settleLeft } from './buildings';
import { canRaise, isHome, needsOf } from './economy';
import { ARSENAL, yardLevel, type Wing } from './arsenal';
import { besieged } from './siege';
import type { Build, Game, Region } from './types';

/** What an order holds while it is built: a factory's line, a town's drill ground, a shipyard's slip. */
export type Slot = 'works' | 'foot' | 'slip';
export interface Lines { works: number; foot: number; slip: number }

/** Which of the three an order takes, or null for one that takes none (works, town buildings, what comes from abroad). */
export function slotOf(g: Game, b: { what: string; kind?: string }): Slot | null {
  if (b.what === 'air') return 'works';
  if (b.what === 'ship') return 'slip';
  return b.what === 'corps' ? kindSlot(g, b.kind ?? 'inf') : null;
}
export const kindSlot = (g: Game, kind: string): Slot => (needsOf(g, kind) > 0 ? 'works' : 'foot');

/** True for a captured town whose factories work for the country that holds it: its own no longer, settled, and open. */
export const captured = (g: Game, nat: string, r: Region): boolean =>
  quick(g) && r.ctrl === nat && r.owner !== nat && r.fac > 0 && settleLeft(g, nat, r) === 0 && !besieged(g, r);

/** The factories a country can build with in this province: its own ground's, or a captured town's once it has settled. */
export const worksAt = (g: Game, nat: string, r: Region): number => ((isHome(g, nat, r) && !besieged(g, r)) || captured(g, nat, r) ? r.fac : 0);

/** What every city has building, by region. */
export function busyLines(g: Game, nat: string): Map<number, Lines> {
  const out = new Map<number, Lines>();
  for (const b of g.nations[nat]?.queue ?? []) {
    if (b.line === undefined || b.waits !== undefined) continue; // (a corps that is ready and waits for room holds none: billets.ts)
    const s = slotOf(g, b);
    if (!s) continue;
    let l = out.get(b.line);
    if (!l) out.set(b.line, (l = { works: 0, foot: 0, slip: 0 }));
    l[s]++;
  }
  return out;
}

const NONE: Lines = { works: 0, foot: 0, slip: 0 };

/** What this province could have building at once, whatever is on order. */
export const linesAt = (g: Game, nat: string, r: Region): Lines => ({
  works: worksAt(g, nat, r),
  foot: canRaise(g, nat, r) ? 1 : 0,
  slip: r.port && (isHome(g, nat, r) || (r.ctrl === nat && settleLeft(g, nat, r) === 0)) ? yardLevel(g, r) : 0,
});

/** How many more orders of this sort the province could take now. */
export function freeLines(g: Game, nat: string, r: Region, slot: Slot, busy = busyLines(g, nat)): number {
  return Math.max(0, linesAt(g, nat, r)[slot] - (busy.get(r.id) ?? NONE)[slot]);
}

/** True where a new corps of this kind finds a line in this province: always with the switch off. */
export const lineFree = (g: Game, nat: string, kind: string, r: Region): boolean => !quick(g) || freeLines(g, nat, r, kindSlot(g, kind)) > 0;

/** The turns this city takes over a factory's work: a turn less where many factories stand together. */
export const cityTurns = (r: Region | undefined, turns: number): number => (r && r.fac >= QUICK.big.factories ? Math.max(1, turns - QUICK.big.faster) : turns);

/** A corps' turns where it is raised (`turns`, its kind's own, with the switch off or for foot). */
export const corpsTurns = (g: Game, kind: string, region: number, turns: number): number => (quick(g) && needsOf(g, kind) > 0 ? cityTurns(g.regions[region], turns) : turns);

/**
 * The best of the places that will do: the one asked for; else, for foot, the capital; else the city that builds it
 * soonest, on the country's own ground before a captured town's, the capital before others, and then the one with most
 * lines free. -1 where every one is busy, or there is none.
 */
export function pickSite(g: Game, nat: string, slot: Slot, will: (r: Region) => boolean, want = -1): number {
  const busy = busyLines(g, nat);
  const free = (r: Region | undefined): boolean => !!r && will(r) && freeLines(g, nat, r, slot, busy) > 0;
  if (free(g.regions[want])) return want;
  const cap = g.nations[nat].capital;
  if (slot === 'foot' && free(g.regions[cap])) return cap;
  let best = -1, rank = -Infinity;
  for (const r of g.regions) {
    if (!free(r)) continue;
    const k = (slot === 'works' && r.fac >= QUICK.big.factories ? 1e4 : 0) + (r.owner === nat ? 1e3 : 0) + (r.id === cap ? 500 : 0) + freeLines(g, nat, r, slot, busy) + r.fac / 100;
    if (k > rank) { rank = k; best = r.id; }
  }
  return best;
}

/** True where this country has a city that could build this wing, busy or not. */
export const buildsWing = (g: Game, nat: string, wing: Wing): boolean => {
  const need = quickNeeds(g, wing, ARSENAL.air[wing].factories);
  return g.regions.some((r) => worksAt(g, nat, r) >= need);
};

/** The city that builds a new wing now, or -1: `want` first, if it can. */
export function wingSite(g: Game, nat: string, wing: Wing, want = -1): number {
  const need = quickNeeds(g, wing, ARSENAL.air[wing].factories);
  return pickSite(g, nat, 'works', (r) => worksAt(g, nat, r) >= need, want);
}

/** The turns until the first of these orders is handed over and frees its place: 0 where none is on order. */
export function nextFree(g: Game, nat: string, slot: Slot, will: (r: Region) => boolean): number {
  let soon = Infinity;
  for (const b of g.nations[nat].queue as Build[]) if (b.line !== undefined && b.waits === undefined && slotOf(g, b) === slot && g.regions[b.line] && will(g.regions[b.line])) soon = Math.min(soon, b.eta - g.turn);
  return soon === Infinity ? 0 : Math.max(1, soon);
}

/** The place whose line of this sort is free soonest, where every one is taken: where the next order will go. -1 where none is at work. */
export function nextSite(g: Game, nat: string, slot: Slot, will: (r: Region) => boolean): number {
  let best = -1, soon = Infinity;
  for (const b of g.nations[nat].queue as Build[]) if (b.line !== undefined && b.waits === undefined && slotOf(g, b) === slot && b.eta < soon && g.regions[b.line] && will(g.regions[b.line])) { soon = b.eta; best = b.line; }
  return best;
}

const turns = (n: number): string => (n === 1 ? 'next turn' : `in ${n} turns`);
/** Why nothing more can be started though the country has the place for it: every line of that sort is at work. Null where that is not the reason. */
export function busyWords(g: Game, nat: string, slot: Slot, will: (r: Region) => boolean): string | null {
  if (!quick(g)) return null;
  const at = nextFree(g, nat, slot, will);
  if (!at) return null;
  return slot === 'works' ? `Every factory that could build it is busy: the next is free ${turns(at)}.`
    : slot === 'slip' ? `Every slip big enough is taken: the next is free ${turns(at)}.`
    : `Every town is training a unit already: the next is free ${turns(at)}.`;
}
