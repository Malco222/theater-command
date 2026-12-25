// How far stores travel by road beyond Europe (the whole-world map).
//
// As first laid, supply ran down any length of road for as long as friends held it. So Italy's army in Ethiopia,
// which no ship could reach once its war with Britain opened, was fed from Tripoli over two thousand kilometres of
// Sahara, or from depots in Ethiopia that never ran down, and with nobody following history it walked through Kenya,
// the Congo and the Rhodesias and took South Africa in nearly every war (found in the play of 22 December 2026).
//
// Two limits, on the far side's ground alone (game.ts byLorry says which counts, and for whom):
//   road   a source of supply that is refilled (a port ships still reach, a capital, an industrial province) feeds an
//          army up to so many provinces of road past the last railway. A railway that runs on from the source costs
//          nothing. One that begins at the far end of a road has no trains of his, and counts as a road.
//   inland the same inside another people's own country (China first, found in the play of the same day: a player's
//          Japan stood at Kashgar and Khotan by its first summer, fed over 3,000 kilometres of caravan track). The
//          country's own army lives off its own land.
//   rivers the great rivers whose steamers carry stores as a railway does (the Yangtze as far as Ichang).
//   depot  a depot the far side's files mark (far-africa.json 'setup.depots', the command seats of Italian East
//          Africa) stands for stores that are already there. While no refilled source reaches it, it feeds its country's
//          own ground round it, and so many provinces past the border, and it runs down.
//   stock  what is in such a depot, in divisions fed for a month. The troops they feed eat it, from all of
//          a country's cut-off depots alike (game.ts depotsMonth).
//          Past half of it no lorry crosses the border any more. The fewer there are to feed, the longer it lasts. No
//          replacements come from home either. Ships that reach it again fill it, `refill` of it a month.
//   fade   with the stores spent the army lives off its own colony's land, and melts: this share of its strength goes
//          each month to sickness and desertion, down to `floor` of its full size, and its order never comes back
//          above `order`. Hunger alone does not make it lay down its arms, as on a large island (wither.ts): it is
//          beaten, or it holds.
// Nothing here reads the date or the country: whoever is cut off there has the same reach, the player too.
//
// Only computeSupply (game.ts) calls this, inside the picture it keeps, so it is worked out from nothing but what that
// picture is kept by: the sources, which of them are cut depots, the roads, and the railways as they were built (not
// whether one is torn up this month: the railhead's own count, rails.ts, does that).
//
// Imports only types, and beside.ts, which does the same, so that no file waits on another when the rules load.

import data from '../../data/campaign/cutoff.json';
import { besideOf } from './beside';
import type { Region } from './types';

export const CUTOFF = data as unknown as { road: number; inland: number; rivers: string[][]; depot: number; stock: number; refill: number; fade: number; floor: number; order: number };

/** What a depot that nothing refills has given out so far is kept as `dep:<province>`, in tenths of a division's month. */
export const depotEaten = (id: number): string => `dep:${id}`;
/** And what went out of it in its country's last month: a staff reckons on as much again (`depm:<province>`). */
export const depotMeal = (id: number): string => `depm:${id}`;
/** How far such a depot still feeds: 1 its country's own ground round it, and a province past the border for each more. */
export const depotCarry = (eaten: number): number => 1 + Math.ceil(CUTOFF.depot * Math.max(0, 1 - eaten / (5 * CUTOFF.stock)));
/** True once there is nothing left in it. */
export const depotSpent = (eaten: number): boolean => eaten >= 10 * CUTOFF.stock;

/**
 * Takes out of a freshly drawn picture ('ok': 1 where supply comes, 2 at its sources) the ground that lies past both
 * limits. `cuts` are the depots among the sources that no ship fills, and `carry` how far each still feeds. `lorry`
 * says how many steps of road reach a province at most, 0 where its ground does not count them, `own` which is the
 * country's own, `rails` which provinces a railway or a river's steamers join to one. `left`, where it is given, is filled with the steps of road still to go beyond each province that is fed (past the border, for a depot's). Gives back, for each province that
 * lives on a cut-off depot, which depot that is, and -1 for every other; null where no depot is cut off.
 */
export function trimRoads(regions: Region[], ok: Uint8Array, seeds: number[], cuts: number[], carry: number[], lorry: (r: Region) => number, own: (r: Region) => boolean, rails: (r: number) => number[], left?: Uint8Array): Int16Array | null {
  return trimRoadsBy(regions, ok, seeds, cuts, carry, Uint8Array.from(regions, lorry), own, rails, left);
}
/** The same with `lorry` set down for every province beforehand (the supply picture draws thirty countries at a time). */
export function trimRoadsBy(regions: Region[], ok: Uint8Array, seeds: number[], cuts: number[], carry: number[], lorry: Uint8Array, own: (r: Region) => boolean, rails: (r: number) => number[], left?: Uint8Array): Int16Array | null {
  const near = new Uint8Array(ok.length), { from, to } = besideOf(regions);
  const take = (j: number, ring: number[]): void => { near[j] = 1; ring.push(j); };
  // First the sources that are refilled, a ring at a time: what the source's own railway joins on is the first ring's,
  // and ground where roads are not counted (Europe's map, a country's own) is the ring's it is reached in. (`q` holds
  // the rings one after the other: a province is taken once.)
  const q = new Int32Array(ok.length);
  let done = 0, n = 0;
  for (const s of seeds) if (!near[s] && !cuts.includes(s)) { near[s] = 1; q[n++] = s; }
  for (let step = 0; done < n; step++) {
    const first = done;
    for (; done < n; done++) {
      const a = q[done];
      let joined: number[] | null = null;
      for (let k = from[a], end = from[a + 1]; k < end; k++) {
        const j = to[k];
        if (!ok[j] || near[j]) continue;
        if (lorry[j] && (step > 0 || !(joined ??= rails(a)).includes(j))) continue;
        near[j] = 1; q[n++] = j;
      }
    }
    if (left) for (let i = first; i < done; i++) left[q[i]] = CUTOFF.road - step;
    if (step === CUTOFF.road) break;
    for (let i = first; i < done; i++) for (let a = q[i], k = from[a], end = from[a + 1]; k < end; k++) { const j = to[k]; if (ok[j] && !near[j] && step < lorry[j]) { near[j] = 1; q[n++] = j; } }
  }
  // Then the depots none of that reached, those that still carry furthest first. One that carries less joins in at its
  // own ring, unless a fuller one's lorries came there before.
  const alone = cuts.map((_, i) => i).filter((i) => !near[cuts[i]]);
  const by = alone.length ? new Int16Array(ok.length).fill(-1) : null;
  if (by) {
    let ring: number[] = [];
    for (let far = Math.max(...alone.map((i) => carry[i])); far > 0; far--) {
      const next: number[] = [];
      for (const a of ring) for (let k = from[a], end = from[a + 1]; k < end; k++) { const j = to[k]; if (ok[j] && !near[j]) { take(j, next); by[j] = by[a]; } }
      for (const i of alone) if (carry[i] === far && !near[cuts[i]]) { take(cuts[i], next); by[cuts[i]] = cuts[i]; }
      for (let i = 0; i < next.length; i++) for (let a = next[i], k = from[a], end = from[a + 1]; k < end; k++) { const j = to[k]; if (ok[j] && !near[j] && own(regions[j])) { take(j, next); by[j] = by[a]; } }
      if (left) for (const a of next) left[a] = far - 1;
      ring = next;
    }
  }
  for (let j = 0; j < ok.length; j++) if (ok[j] && !near[j]) ok[j] = 0;
  return by;
}
