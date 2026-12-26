// Every bomber counts against ships (release 2; the air battle tester, 26 December 2026). One rule behind one switch, the
// flag 'everyhit': on, each class of ship has its own limit in a strike at sea, where one limit for the whole fleet let a
// ship alone get away two times in three and made a bigger strike sink fewer big ships than a smaller one. The numbers,
// what they were held against and the words are data/campaign/everyhit.json's. Read by air.ts alone (assessAir hands it
// to the law of hits); off, nothing here is read. No imports from air.ts here: it imports this.
import data from '../../data/campaign/everyhit.json';
import type { Game, ShipClass } from './types';

type Ships = Record<ShipClass, number>;
/** A strike at sea by this rule: the most of each class one strike sinks, as a share of it and in ships at the least, and how sharply it comes up to that. */
export interface SeaLaw { most: Ships; alone: Ships; sharp: number }
interface Rules { sea: SeaLaw; harbour: { alone: Ships }; says: { on: string; off: string } }
export const EVERYHIT = data as unknown as Rules;

/** The switch as set (the options row). */
export const everyHitSet = (g: Game): boolean => g.flags.everyhit === 1;
/** Switches it on or off in a campaign under way, in any month. Ships already sunk stay sunk. */
export function setEveryHit(g: Game, on: boolean): boolean {
  if (on) g.flags.everyhit = 1;
  else delete g.flags.everyhit;
  return everyHitSet(g);
}
/** True where it reads: the switch on, in the grand campaign. */
export const everyHitOn = (g: Game): boolean => g.flags.everyhit === 1 && g.flags.open === 1;

/** The most ships of a class one strike sinks: a share of them, but never less of the first than of a ship alone. */
export const hitRoom = (have: number, most: number, alone: number): number => Math.min(have, Math.max(have * most, alone));

/** What a strike at sea sinks of a class: `asked` is what its hits come to in ships, and the room is come up to, never passed. */
export function sunkAtSea(L: SeaLaw, c: ShipClass, have: number, asked: number): number {
  const room = hitRoom(have, L.most[c], L.alone[c]);
  return room > 0 && asked > 0 ? room * Math.pow(1 - Math.exp(-Math.pow(asked / room, L.sharp)), 1 / L.sharp) : 0;
}
