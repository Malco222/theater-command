// How far stores travel by road beyond Europe (the whole-world map).
//
// As first laid, supply ran down any length of road for as long as friends held it. So Italy's army in Ethiopia,
// which no ship could reach once its war with Britain opened, was fed from Tripoli over two thousand kilometres of
// Sahara, or from depots in Ethiopia that never ran down, and with nobody following history it walked through Kenya,
// the Congo and the Rhodesias and took South Africa in nearly every war (found in the play of 22 December 2026).
//
// Two limits, both on the far side's overseas ground alone (Africa south of the desert, southern Asia, the islands):
//   road   a source of supply that is refilled (a port ships still reach, a capital, an industrial province) feeds an
//          army up to so many provinces of road past the last railway. A railway that runs on from the source costs
//          nothing. One that begins at the far end of a road has no trains of his, and counts as a road.
//   depot  a depot the far side's files mark (far-africa.json 'setup.depots', the command seats of Italian East
//          Africa) stands for stores that are already there. While no refilled source reaches it, it feeds the ground
//          this many provinces round it and no more.
// Nothing here reads the date or the country: whoever is cut off there has the same reach, the player too.
//
// Only computeSupply (game.ts) calls this, inside the picture it keeps, so it is worked out from nothing but what that
// picture is kept by: the sources, which of them are cut depots, the roads, and the railways as they were built (not
// whether one is torn up this month: the railhead's own count, rails.ts, does that).
//
// Imports only types, so that no file waits on another when the rules load.

import data from '../../data/campaign/cutoff.json';
import type { Region } from './types';

export const CUTOFF = data as unknown as { road: number; depot: number };

/**
 * Takes out of a freshly drawn picture ('ok': 1 where supply comes, 2 at its sources) the ground that lies past both
 * limits. `lorry` says which ground counts a step of road, `rails` which provinces a railway joins to one. `left`,
 * where it is given, is filled with the steps of road still to go beyond each province that is fed.
 */
export function trimRoads(regions: Region[], ok: Uint8Array, seeds: number[], cuts: number[], lorry: (r: Region) => boolean, rails: (r: number) => number[], left?: Uint8Array): void {
  const near = new Uint8Array(ok.length);
  // A ring at a time: what the source's own railway joins on is the first ring's, and ground where roads are not
  // counted (Europe's map, a country's own) is the ring's it is reached in.
  const flood = (from: number[], most: number, byRail: boolean): void => {
    let ring = from;
    for (const a of ring) near[a] = 1;
    for (let step = 0; ring.length; step++) {
      if (byRail) for (let i = 0; i < ring.length; i++) {
        const joined = rails(ring[i]);
        for (const j of regions[ring[i]].nb) if (ok[j] && !near[j] && (!lorry(regions[j]) || (step === 0 && joined.includes(j)))) { near[j] = 1; ring.push(j); }
      }
      if (left) for (const a of ring) left[a] = most - step;
      if (step === most) return;
      const next: number[] = [];
      for (const a of ring) for (const j of regions[a].nb) if (ok[j] && !near[j]) { near[j] = 1; next.push(j); }
      ring = next;
    }
  };
  flood(cuts.length ? seeds.filter((s) => !cuts.includes(s)) : seeds.slice(), CUTOFF.road, true);
  const alone = cuts.filter((c) => !near[c]);
  if (alone.length) flood(alone, CUTOFF.depot, false);
  for (let j = 0; j < ok.length; j++) if (ok[j] && !near[j]) ok[j] = 0;
}
