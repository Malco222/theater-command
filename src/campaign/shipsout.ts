// The army that waits for a ship sets out (release 2, behind g.flags.shipsout; on in the ship list since Brian's pick of 26 December 2026).
//
// The find (the computer opponent thread, 26 December 2026, from a list of every shipload of whole computer wars):
// from the spring of 1942 on computer America keeps 15 to 32 divisions at home while its troopships cross half empty
// or not at all. Two of the reasons are no reasons:
//
//   - An enemy at the door who is not there. While an enemy from across the ocean holds any province on the Americas'
//     side of the chart, the whole army stays home to throw him out (world.ts enemyAtTheDoor). The Atlantic's islands
//     are drawn on that side. In one war Spain came in, and the Canary Islands, off Africa and with nobody on them,
//     held 20 to 32 American divisions at home from the winter of 1942 on. An enemy country of the Americas' own beyond
//     the sea does not do that, for the reason the rule itself gives: the army has no road to him.
//   - A full harbour. The staff picks one harbour across the Atlantic to build its army up in (staff.ts oceanBase),
//     the one with the most enemy shores in reach, and its ships put corps down there and in the harbours within
//     three marches. In half the wars that is Gibraltar, with neutral Spain around it. Five corps fill it, and the
//     next four or five stand on the quay at Philadelphia with their ships waiting, month after month.
//
// With this on, for every computer country that ships its army across an ocean:
//   - an enemy from across the ocean is at its door where he stands on its homeland, where a road leads to him over
//     friendly ground, or where he holds ground on a sea its own coast lies on (Cuba, for America). The guard at home
//     (world.json 'guard') stays as it was;
//   - the harbour the army is built up in must have room for 'room' corps more, it and the harbours within three
//     marches of it together. One that is full gives its place to the next best the month it fills.
//
// Nothing in it follows the calendar, and it reads only what the staff read before: who holds which province, and
// how many corps stand in its own side's harbours. The player's country is his own to ship.
//
// Eight whole wars from February 1942 on, against the same wars without it: in August 1943 America has 11 fit divisions
// at home and 22 abroad (19 and 15 without), 8 of them within a march of an enemy (4). The first landing in France and
// the month Germany falls stay where they were (0.7 months later on the average), so it moves an army, not the war's end.
//
// With the switch off nothing here is read or written, and it keeps no notes of its own.

import data from '../../data/campaign/shipsout.json';
import { allied } from './game';
import { roomLeft } from './islands';
import type { Game, Region } from './types';

export const SHIPSOUT = data as unknown as { room: number };

/** The rule is in play in this campaign. */
export const shipsOutOn = (g: Game): boolean => g.flags.open === 1 && g.flags.shipsout === 1;

/** The Options switch. */
export function setShipsOut(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.shipsout = 1; else delete g.flags.shipsout;
  return shipsOutOn(g) === on;
}

/** What lies at a country's door: the ground its army at home can march to (its homeland and the friendly ground that hangs together with it), and the seas its own coast lies on. */
export interface Doorstep { ground: Uint8Array; seas: Uint8Array }
export function doorstep(g: Game, nat: string): Doorstep {
  const on = new Uint8Array(g.regions.length), seas = new Uint8Array(g.seas.length);
  const q: number[] = [];
  for (const r of g.regions) if (r.owner === nat && !r.overseas) for (const z of r.seas) seas[z] = 1;
  for (const r of g.regions) if (r.owner === nat && !r.overseas && allied(g, nat, r.ctrl)) { on[r.id] = 1; q.push(r.id); }
  for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (!on[j] && allied(g, nat, g.regions[j].ctrl)) { on[j] = 1; q.push(j); }
  return { ground: on, seas };
}

/** Whether an enemy's province is at that door: homeland he has taken, ground next to where its army can march, or a shore of a sea its own coast lies on. */
export const onTheStep = (d: Doorstep, nat: string, r: Region): boolean => (r.owner === nat && !r.overseas) || r.nb.some((j) => d.ground[j] === 1) || r.seas.some((z) => d.seas[z] === 1);

/** Whether a harbour and those within three marches of it over friendly ground take 'room' corps more between them. */
export function roomAround(g: Game, nat: string, p: Region): boolean {
  const d = new Map<number, number>([[p.id, 0]]), q = [p.id];
  let room = 0;
  for (let i = 0; i < q.length; i++) {
    const r = g.regions[q[i]];
    if (r.port && r.seas.length > 0) { room += Math.max(0, roomLeft(g, r, nat)); if (room >= SHIPSOUT.room) return true; }
    if (d.get(r.id)! < 3) for (const j of r.nb) if (!d.has(j) && allied(g, nat, g.regions[j].ctrl)) { d.set(j, d.get(r.id)! + 1); q.push(j); }
  }
  return false;
}

/** The line the Options screen shows when the switch is thrown. */
export function shipsOutHelp(g: Game): string {
  return shipsOutOn(g)
    ? 'Armies overseas set out: computer America, Canada and Brazil no longer keep the whole army at home because of an enemy on a far island, and when the harbour they fill across the Atlantic is full they send the next corps to another.'
    : 'Computer America, Canada and Brazil keep the whole army at home while an enemy from across the ocean holds any ground on their side of it, and wait for room when the harbour they fill across the Atlantic is full.';
}
