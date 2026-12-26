// A fleet laid up to save oil (release 2; a leaf: it imports only types, so turn.ts can ask it as a month opens).
//
// (The Pacific playtest of 25 December 2026, on the mended OIL page: "INTO HARBOUR and FLEETS AWAIT YOUR ORDER
// contradict each other. Every month after he follows the page, an amber row says 8 FLEETS AWAIT YOUR ORDER".) A fleet
// he sends into harbour from the OIL page is marked, and while the oil is short the chief's list does not ask what it
// should do (forgotten.ts fleetRow, asked by the bridge): it is doing what he sent it in for. The mark goes when the
// fleet leaves harbour or is handed back to his admirals.
//
// (Whole campaigns, the second night, 26 December 2026: with the fleets in, the oil was no longer short, and the same
// amber row came back for fourteen months.) So a marked fleet is never in that row. What the list says of it, and when,
// is runningdry.ts laidUpRow: that the depots can bear it at sea again.
import type { Game } from './types';

const laidKey = (id: number): string => `oilport:${id}`;
/** The OIL page's INTO HARBOUR was pressed for this fleet (the bridge's order): it is marked as laid up to save oil. */
export function layUp(g: Game, id: number): void { g.flags[laidKey(id)] = g.turn; }
/** The month he sent it in, as a turn. */
export const laidSince = (g: Game, id: number): number => g.flags[laidKey(id)] ?? g.turn;
/** True for a fleet of his that lies in harbour because he sent it in from the OIL page, and has had no other order since. */
export const laidUp = (g: Game, f: { id: number; stance: string; ordered?: boolean }): boolean => g.flags[laidKey(f.id)] !== undefined && f.stance === 'port' && f.ordered === true;
/** As his month opens (turn.ts beginHuman): the mark is taken off every fleet that is no longer laid up. Nothing where none was marked. */
export function laidUpSweep(g: Game): void {
  for (const f of g.fleets) if (g.flags[laidKey(f.id)] !== undefined && !laidUp(g, f)) delete g.flags[laidKey(f.id)];
}
