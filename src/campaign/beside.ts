// Which provinces lie beside which, as two plain lists of numbers for the whole chart. (Speed, the month's wait, 25
// December 2026.) A month's end walks over the chart many hundreds of times, outward from some provinces to those beside
// them: what a staff can see (intel.ts sightOf), where the stores come (game.ts drawSupply, cutoff.ts), the fronts
// (staff.ts). Each step went to a province, from there to its own list and from there to the numbers in it, and the
// provinces lie all over the memory. The lists here hold the same numbers in the same order, one after the other, so a
// walk reads straight on and takes every province in the order it always did.
//
// Imports only types, so that no file waits on another when the rules load.

import type { Region } from './types';

/** Beside province a lie to[from[a]], to[from[a] + 1] and so on, up to but not at from[a + 1]: its `nb`, in its order. */
export interface Beside { from: Int32Array; to: Int16Array }

const kept = new WeakMap<Region[], Beside>();

/**
 * The lists of a game's chart, made the first time they are asked for. Who lies beside whom changes only as the wider
 * world is attached (world.ts attachWorld), and that lengthens the list of provinces before it joins any: lists made for
 * a chart of another length are made again.
 */
export function besideOf(regions: Region[]): Beside {
  const had = kept.get(regions);
  if (had && had.from.length === regions.length + 1) return had;
  const from = new Int32Array(regions.length + 1);
  let n = 0;
  for (let a = 0; a < regions.length; a++) { from[a] = n; n += regions[a].nb.length; }
  from[regions.length] = n;
  const to = new Int16Array(n);
  for (let a = 0, k = 0; a < regions.length; a++) for (const j of regions[a].nb) to[k++] = j;
  const made = { from, to };
  kept.set(regions, made);
  return made;
}
