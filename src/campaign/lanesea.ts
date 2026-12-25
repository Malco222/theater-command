// A sea that one of a nation's sea lanes crosses, and what holds it open (release 2; the Pacific playtest of 25
// December 2026, on the mended OIL page: "resting what the page tells him to rest lets America shut the oil lane, and
// the page does not see it". Four American carriers lay in the Luzon Strait, eleven Japanese air groups stood down as
// the page advised, and the row said only "The Luzon Strait is closed to the ships of Japan": any one of three resting
// groups at Shanghai would have opened it).
//
// A sea is closed to a nation's supply ships when the enemy there, ships at sea and aircraft over it, is strong enough
// and at least twice its own side (navy.ts closedNow, navy.json `closed`). This file asks the same sums one piece at a
// time, and changes nothing:
//   seaHold        both sides in a sea, and whether it is closed;
//   groupHolds     what one land air group puts over a sea on patrol (nothing while it rests, so it is asked as flying);
//   seasContested  the seas of his lanes that are closed to him, or where the enemy his side knows of is in strength;
//   foesFound      the enemy fleets holding a sea that his side has found, and how many more it has only a report of;
//   fleetToHold    a fleet of his that could go there and would be offered battle on its own attack card.
// Only what his own side has found is named or counted against a sea (carriers.ts fleetFound), except the closing
// itself, which the month's books already show him.
import { groupOverSea } from './air';
import { fleetFound } from './carriers';
import { planFleetAttack } from './fleetattack';
import { atWar } from './game';
import { NAVY, airOver, atSea, fleetPower, fleetReach, inPassage, seaSide, shipCount, surfaceShips } from './navy';
import { skiesOver } from './pacific';
import { laneSeasOf } from './resources';
import type { AirFleet, Fleet, Game } from './types';

/** A fleet that holds the sea it is in: at sea there, and not only crossing it (navy.ts holdsSea). */
const holds = (f: Fleet): boolean => atSea(f) && !inPassage(f);

/** Both sides' strength in a sea as the closing rule weighs them, read afresh, and whether it is closed to this nation. */
export function seaHold(g: Game, z: number, nat: string): { foe: number; own: number; shut: boolean } {
  const foe = seaSide(g, z, nat, true).total, own = seaSide(g, z, nat, false).total;
  return { foe, own, shut: opensAt(foe, own) === false };
}
/** True where a sea with this much of the enemy and this much of his own side is open to his ships. */
const opensAt = (foe: number, own: number): boolean => !(foe >= NAVY.closed.min && foe >= NAVY.closed.ratio * own);
/** True where so much more of his own side in the sea would open it. */
export const wouldOpen = (h: { foe: number; own: number }, more: number): boolean => opensAt(h.foe, h.own + more);

/**
 * What one land air group puts over a sea on patrol, in the weight the closing rule counts. Nothing where that sea's air
 * is not counted group by group (pacific.ts skiesOver), from a field out of reach, or from a carrier's wing. A resting
 * group is asked as if it flew: that is what the question is for.
 */
export function groupHolds(g: Game, f: AirFleet, z: number): number {
  const S = skiesOver(g, z);
  if (!S || f.ship !== undefined) return 0;
  const was = f.mission;
  if (was === 'rest') f.mission = 'support';
  try { return (groupOverSea(g, f, z, S) / S.per) * g.seas[z].air * NAVY.air.weight; } finally { f.mission = was; }
}

/** The enemy's strength in a sea as far as this nation's side knows of it: the fleets holding it that it has found or has a report of, and his aircraft over it. */
export function foeKnownIn(g: Game, z: number, nat: string): number {
  let ships = 0;
  for (const f of g.fleets) if (f.zone === z && holds(f) && atWar(g, f.nat, nat) && fleetFound(g, f, nat) !== 'none') ships += fleetPower(g, f);
  return ships + airOver(g, z, nat, true, null) * NAVY.air.weight;
}

/**
 * The seas of his sea lanes that the enemy contests: closed to his ships this month, or with an enemy his side knows of
 * there in the strength that closes a sea left unguarded. An air group whose patrol covers one is doing a job, however
 * quiet its own month was (groundstaff.ts).
 */
export function seasContested(g: Game, nat: string): number[] {
  return laneSeasOf(g, nat).filter((z) => seaHold(g, z, nat).shut || foeKnownIn(g, z, nat) >= NAVY.closed.min);
}

/** The enemy fleets holding a sea that his side has identified, the strongest first; how many more it has only a report of; and whether every ship that counts there is one it has identified. */
export function foesFound(g: Game, z: number, nat: string): { exact: Fleet[]; reported: number; whole: boolean } {
  const exact: Fleet[] = [];
  let reported = 0, unseen = 0;
  for (const f of g.fleets) {
    if (f.zone !== z || !holds(f) || !atWar(g, f.nat, nat) || fleetPower(g, f) <= 0) continue;
    const k = fleetFound(g, f, nat);
    if (k === 'exact') exact.push(f); else if (k === 'report') reported++; else unseen++;
  }
  exact.sort((a, b) => fleetPower(g, b) - fleetPower(g, a) || a.id - b.id);
  return { exact, reported, whole: reported + unseen === 0 };
}

/** A fleet of his that could go and hold a sea, with what its own page reads for the fight against the ships there (null where no enemy surface fleet his side has identified holds it). */
export interface HoldFleet { fleet: Fleet; odds: number | null; foe: Fleet | null }

/**
 * A fleet of his that could be sent to hold a sea and would be offered battle there on its own attack card
 * (fleetattack.ts planFleetAttack: its ships with those of his already there and the air from the coasts, against the
 * enemy's counted the same way, at the odds a patrolling fleet needs to offer battle, navy.json battle.seek).
 * `needed`, where the sea is shut and his aircraft alone would not open it: the fleet must also be strong enough to
 * open it with `more` of his side added besides (his resting air groups put back, where the caller counts them); a
 * fleet in harbour is named before one that has a job at sea, and of those the one with the best odds (where no enemy
 * fleet is identified there, the one that needs the least). Not `needed`, where the aircraft would do: the fleet with
 * the best odds, for the battle itself. Null where none in reach is.
 * (The playtest that asked for this sent one small fleet into the strait: the page showed the lane open at once, and
 * it was shut again when the month was counted. The playtest of the mended page, 25 December 2026: "None of your
 * fleets that can reach it outweighs the ships there", while the 2nd Fleet's own page read "Very likely to win: 1.3 to
 * 1"; sent, it opened the lane. The page had weighed ships alone, 59 against 53, and the card counts the air cover.)
 */
export function fleetToHold(g: Game, nat: string, z: number, h: { foe: number; own: number }, more = 0, needed = true): HoldFleet | null {
  const foe = foesFound(g, z, nat).exact.find((x) => surfaceShips(x) > 0) ?? null;
  if (!needed && !foe) return null;
  let best: HoldFleet | null = null, bestP = Infinity, bestPort = false;
  for (const f of g.fleets) {
    if (f.nat !== nat || inPassage(f) || !shipCount(f.ships) || surfaceShips(f) <= 0 || (f.zone === z && holds(f))) continue;
    if (f.ready < NAVY.ready.sortieAt) continue;
    const p = fleetPower(g, f);
    if (p <= 0 || (needed && !wouldOpen(h, more + p)) || !fleetReach(g, f).includes(z)) continue;
    const plan = foe ? planFleetAttack(g, f.id, foe.id, nat) : null;
    if (foe && !(plan?.odds && plan.enough)) continue;
    const odds = plan?.odds?.mid ?? null, port = !atSea(f);
    const finer = odds !== null ? odds > (best?.odds ?? 0) : p < bestP;
    const better = !best || (needed ? (port && !bestPort) || (port === bestPort && finer) : finer);
    if (better) { best = { fleet: f, odds, foe }; bestP = p; bestPort = port; }
  }
  return best;
}
