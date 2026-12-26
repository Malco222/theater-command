// Taken harbours (release 2, behind g.flags.farquay; on in the ship list since 26 December 2026 by the coordinator's choice on Brian's word that night, his to drop).
//
// The find (the computer opponent thread, 26 December 2026, from late wars played to 1947 and beyond): a computer
// staff's home army gathers its landing force only at a home port of its own country (staff.ts seaFoe, quayPick),
// and its army abroad only on ground that is NOT in one piece with its capital (staff.ts abroad). So the harbours a
// country has conquered on its own landmass serve neither. In a World Domination war a Soviet Union that held every
// harbour from Brest to Shanghai and Douala stood at 60 in a hundred of the world for years, with 494 divisions and
// one troopship: its landing force was named month after month for a quay in Kamchatka that no corps could reach,
// while Brazil lay a crossing from West Africa and Japan a crossing from China. A player sails from any harbour he
// holds and buys troopships; no computer staff ordered one.
//
// With this on, for a computer country (never the player's, never one named in FARQUAY.leave):
//   - once its war by land is done (no field corps of an enemy, and none of a great power that is not its ally,
//     stands on or beside the ground in one piece with its capital), its army abroad's staff may name one of the harbours it has conquered there for its quay, beside
//     those of the quiet shores across the sea: for corps that stand free within three marches (a garrison on hold
//     is no part of a force), and only where a crossing from it could reach a beach of the enemy today at the
//     staff's own risk, under a sky his fighters do not hold. Where none could, nothing is named and nobody
//     gathers. (Computer Germany of 1940, France beaten and the Red Army at peace beyond the Bug, is not served: in
//     test wars it named Brittany for Britain and sent 16 divisions to a crossing every month's risk refused, then
//     Zealand for Norway, six divisions for eight months the dice refused, and met Russia in another order.)
//   - the month an enemy army stands on that ground again, the quay is given up and its force is the army's;
//   - a quay so named where the force stands ready is kept for FARQUAY.keep months, while its ships are built or
//     the dice say no;
//   - and while such a quay is named its programme orders a troopship when its ships cannot lift the landing force,
//     then one more whenever every ship it has was used in each of the last FARQUAY.busy months: at the arsenal's
//     price, in its yards, under its limit, as for a player.
// Every test of a landing stands as it was: the crossing's risk, the odds on the beach, the test of strength, the
// forecast of the sea behind the beach. Nothing in it follows the calendar.
//
// With the switch off nothing here is read or written; its one mark a country ('st:quayTaken:') goes with the switch.

import data from '../../data/campaign/farquay.json';
import open from '../../data/campaign/open.json';
import { majorsOf } from './diplomacy';
import { allied, atWar } from './game';
import type { Game, Region } from './types';

export const FARQUAY = data as unknown as { busy: number; keep: number; leave: string[] };

/** The rule is in play in this campaign. */
export const farQuayOn = (g: Game): boolean => g.flags.open === 1 && g.flags.farquay === 1;

/** The Options switch. */
export function setFarQuay(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.farquay = 1;
  else {
    delete g.flags.farquay;
    // (The quay a staff named under the rule goes with it: its army abroad chooses afresh, by the old reading.)
    for (const k of Object.keys(g.flags)) {
      if (!k.startsWith('st:quayTaken:')) continue;
      const nat = k.slice('st:quayTaken:'.length);
      for (const x of [k, `st:foe:${nat}:o`, `st:quay:${nat}:o`, `st:quayAt:${nat}:o`]) delete g.flags[x];
    }
  }
  return farQuayOn(g) === on;
}

/** True for a country whose landing staff the rule serves: a computer's, alive, not one whose crossings are the Pacific's own. */
export const farQuayFor = (g: Game, nat: string): boolean => farQuayOn(g) && nat !== g.human && !FARQUAY.leave.includes(nat) && !!g.nations[nat]?.alive;

/**
 * For a country the rule serves whose war by land is done (no field corps of an enemy, nor of a great power that is
 * not its ally, stands on or beside the ground in one piece with its capital, `home`): that ground with only its own country's soil marked, so that the rest of it
 * is the ground it has conquered there, whose harbours its army abroad's staff may weigh as quays (staff.ts
 * `abroad`). Null for anyone else, and while an enemy army is still to be fought by land.
 */
export function conqueredShore(g: Game, nat: string, home: { list: number[]; on: Uint8Array }): Uint8Array | null {
  if (!farQuayFor(g, nat)) return null;
  const great = majorsOf(g);
  const foe = (r: Region): boolean => r.units.some((u) => !u.dead && u.kind !== 'fort' && u.town === undefined && u.nat !== nat && (atWar(g, nat, u.nat) || (great.includes(u.nat) && !allied(g, nat, u.nat))));
  let taken = false;
  for (const id of home.list) {
    const r = g.regions[id];
    if (r.owner !== nat || r.overseas) taken = true;
    if (foe(r)) return null;
    for (const j of r.nb) if (!home.on[j] && foe(g.regions[j])) return null;
  }
  if (!taken) return null;
  const own = new Uint8Array(g.regions.length);
  for (const id of home.list) { const r = g.regions[id]; if (r.owner === nat && !r.overseas) own[id] = 1; }
  return own;
}

/**
 * True where this country's programme should order a troopship: its army abroad's staff has named a crossing from a
 * harbour it took on its own landmass (staff.ts `abroad` marks it), none is on the slips, and either its ships
 * cannot lift the landing force (open.json 'descent.force'), or every ship it has carried a corps in each of the
 * last FARQUAY.busy months. Reads the staff's mark and the months' lift notes only: it chooses nothing.
 */
export function wantsTroopship(g: Game, nat: string): boolean {
  if (!farQuayFor(g, nat)) return false;
  const force = (open as unknown as { descent?: { force?: number } }).descent?.force ?? 3;
  const n = g.nations[nat];
  if (g.flags[`st:quayTaken:${nat}`] !== 1 || n.queue.some((b) => b.what === 'ship' && b.item === 'tp')) return false;
  if (n.sealift < force) return true;
  for (let k = 1; k <= FARQUAY.busy; k++) if ((g.flags[`lift:${nat}:${g.turn - k}`] ?? 0) < n.sealift) return false;
  return true;
}

/** The line the Options screen shows when the switch is thrown. */
export function farQuayHelp(g: Game): string {
  return farQuayOn(g)
    ? 'Conquerors take to the sea: a computer country with no enemy army left on its own continent sails from the harbours it has taken and builds the troopships it needs.'
    : 'A computer country sails only from its own country\'s harbours and builds no troopships, so one that has conquered its continent stays there.';
}
