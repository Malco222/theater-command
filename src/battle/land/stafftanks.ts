// The general plans around tanks (release 2, LandBattle.tankwise). The coordinator's job of 24 December 2026 for the
// computer opponent thread: "teach the computer's general to plan its land attacks and defences around tanks that
// rifles and machine guns can't destroy", the rule Brian picked on 22 December knowing that "the computer's army
// doesn't plan around it yet".
//
// What a staff does with its tanks and its foot once only anti-tank weapons take a tank (LAND.pierce), beyond the four
// older readings of the same rule in ai.ts (knowsKit: laneFor, stretchFor, gunsOnTanks, underTanks) and what it does
// with its guns and teams (staffguns.ts). Orders only: every one is an order the player can give his own blocks. No
// weapon's figure is read that the staff's side would not know, no die is drawn, and nothing is read of an enemy block
// its side has not found. Both staffs alike.
//
// The weapons themselves (LAND.pierce, who a block strikes) are the land thread's and are not changed here.

import { dist } from '../core/geometry';
import type { Side } from '../core/types';
import type { LandBattle } from './sim';
import { LAND, reachOf } from './rules';
import type { LandUnit } from './units';

/**
 * The habits' own numbers (metres), none of them a weapon's.
 *   answer: tanks answer tanks. 'on': the habit. 'call': how far from where it was drawn up a tank block of the line
 *     goes to an enemy tank block in a fight with its side's foot. 'clear': it goes only while nothing of theirs that
 *     is found stands within this of it (it has no front of its own to hold). 'dug': whether one in its works goes too.
 *   foot: foot with little that stops a tank. 'across': how far across the field it looks for a block of their line
 *     that is no tank, where none stands in its own lane (0: its lane alone, as the older reading).
 *   pin: an attack's tank blocks that pin. 'on': one takes the tank block of their line in its own lane that its foot
 *     has been sent away from, in place of going with that foot.
 */
export const TANKWISE = {
  answer: { on: true, call: 600, clear: 250, dug: true },
  foot: { across: 9999 },
  pin: { on: true },
};

const ok = (u: LandUnit): boolean => u.state !== 'gone' && u.state !== 'withdrawn' && u.state !== 'routing';
/** A block of an army's line: not its guns or teams, nor its works. */
const ofLine = (u: LandUnit): boolean => !u.team && u.kind !== 'art' && u.kind !== 'fort';

/** Whether this side's staff has the habits: the rule on, with the rule it reads (and, for a measuring tool, the one side it names). */
export const tankwise = (b: LandBattle, side: Side): boolean => b.tankwise && b.pierce && b.pierceStaff && (b.tankwiseOnly === null || b.tankwiseOnly === side);

/** The found enemy tank blocks in a fight with a block of this side's foot, and that foot. */
function tankFights(b: LandBattle, side: Side, foes: LandUnit[]): { tank: LandUnit; foot: LandUnit }[] {
  const out: { tank: LandUnit; foot: LandUnit }[] = [];
  const foot = b.units.filter((f) => f.side === side && ok(f) && ofLine(f) && LAND.pierce.foot.includes(f.kind));
  for (const t of foes) {
    if (t.kind !== 'arm' || t.team || t.hid) continue;
    // (the foot she is fighting that is worst off, as the guns' own reading has it)
    const f = foot.filter((q) => q.engaged === t.id || t.engaged === q.id).reduce<LandUnit | null>((m, q) => (!m || q.str / q.str0 < m.str / m.str0 ? q : m), null);
    if (f) out.push({ tank: t, foot: f });
  }
  return out;
}

/**
 * Tanks answer tanks (the defence's tank blocks of its line; never its held reserve, which is sent as it always was).
 * A tank block standing where it was drawn up, in no fight, with nothing of theirs found within 'clear' of it, goes at
 * a found enemy tank block that is in a fight with its side's foot within 'call' of its place: the nearest such, and
 * of two as near the one with fewer of its side's tanks already on her. It is on that errand until she is broken, out
 * of the fight with its foot or out of 'call'; then the defence's own orders take it home. Foot stops a tank only
 * with what it carries for it, and a tank block does with its whole fire.
 * 'barred': the defence's own bar on an enemy it never goes out to (a city's street edge, defend's 'outside').
 * True while the block is on the errand: the defence's leash is then not read for it.
 */
export function answerTanks(b: LandBattle, side: Side, u: LandUnit, foes: LandUnit[], barred: (f: LandUnit) => boolean): boolean {
  const A = TANKWISE.answer;
  if (!A.on || u.kind !== 'arm' || u.team || u.reserve !== undefined) return false;
  if (u.order?.kind === 'withdraw' || (u.waits && !u.waits.free)) { b.tankCalls.delete(u.id); return false; }
  const fights = tankFights(b, side, foes).filter((p) => !barred(p.tank) && dist(p.tank.x, p.tank.y, u.home[0], u.home[1]) <= A.call);
  const was = b.tankCalls.get(u.id);
  if (was !== undefined) {
    // (in a fight of its own with her counts as hers still: it holds her as its foot did)
    const still = fights.some((p) => p.tank.id === was) || (u.engaged === was && foes.some((f) => f.id === was && !barred(f) && dist(f.x, f.y, u.home[0], u.home[1]) <= A.call));
    if (still) {
      if (!(u.order?.kind === 'attack' && u.order.target === was)) b.command({ do: 'attack', units: [u.id], target: was }, side);
      return true;
    }
    b.tankCalls.delete(u.id);
    if (u.order?.kind === 'attack' && u.order.target === was && u.engaged !== was) b.command({ do: 'move', units: [u.id], x: u.home[0], y: u.home[1], face: Math.PI }, side);
  }
  if (!fights.length || u.engaged !== undefined || u.order) return false;
  if (!A.dug && u.dug) return false;
  if (foes.some((f) => !f.hid && b.gap(u, f) <= A.clear)) return false;
  const on = (t: LandUnit): number => { let n = 0; for (const id of b.tankCalls.values()) if (id === t.id) n++; return n; };
  const pick = fights.reduce((m, p) => {
    const dm = dist(m.tank.x, m.tank.y, u.x, u.y), dp = dist(p.tank.x, p.tank.y, u.x, u.y);
    return on(p.tank) < on(m.tank) || (on(p.tank) === on(m.tank) && (dp < dm - 1e-9 || (Math.abs(dp - dm) <= 1e-9 && p.tank.id < m.tank.id))) ? p : m;
  });
  b.tankCalls.set(u.id, pick.tank.id);
  b.command({ do: 'attack', units: [u.id], target: pick.tank.id }, side);
  return true;
}

/**
 * Tanks take the tanks (an attack's pinning line). A tank block that pins goes with the nearest pinning foot, at that
 * foot's target. Where that foot has little that stops a tank and so was sent at one that is none (laneFor), the tank
 * block of their line it was sent away from is left to nobody: this tank block takes her, the nearest found tank block
 * of their line within LAND.quiet across the field of it that none of its side's blocks is yet sent at. Null where its
 * partner needs no such help, or there is none: it goes with its foot as it did.
 */
export function tanksForTanks(b: LandBattle, side: Side, u: LandUnit, partner: LandUnit | null, foes: LandUnit[]): LandUnit | null {
  if (!TANKWISE.pin.on || u.kind !== 'arm' || u.team) return null;
  const mine = b.units.filter((q) => q.side === side && ok(q) && q !== u);
  const free = foes.filter((f) => f.kind === 'arm' && !f.team && !f.hid && Math.abs(f.x - u.x) < LAND.quiet
    && !mine.some((q) => q.order?.kind === 'attack' && q.order.target === f.id));
  if (!free.length) return null;
  // (only where its side's foot would have had to take her: the partner, or with none any foot of the attack, is shy of her)
  const foot = partner ? [partner] : mine.filter((q) => ofLine(q) && LAND.pierce.foot.includes(q.kind));
  // (shy as ai.ts reads it: at the edge of its own reach, less than LAND.pierce.shy of its fire takes her)
  const shy = (f: LandUnit): boolean => foot.some((q) => b.pierceShare(q, f, reachOf(q)) < LAND.pierce.shy);
  const need = free.filter(shy);
  if (!need.length) return null;
  return need.reduce((m, f) => (Math.abs(f.x - u.x) + 0.3 * Math.abs(f.y - u.y) < Math.abs(m.x - u.x) + 0.3 * Math.abs(m.y - u.y) ? f : m), need[0]);
}

/**
 * Foot with little that stops a tank (ai.ts laneFor's block, LAND.pierce.shy), where its own lane holds only tanks:
 * the nearest block of their line across the field that is no tank, within 'across' of it; null where there is none
 * (it takes the tank block, as it did), and with 'across' 0.
 */
export function footElsewhere(b: LandBattle, u: LandUnit, foes: LandUnit[]): LandUnit | null {
  const across = TANKWISE.foot.across;
  if (!(across > 0) || !tankwise(b, u.side)) return null;
  const wide = foes.filter((f) => f.kind !== 'arm' && ofLine(f) && Math.abs(f.x - u.x) < across);
  if (!wide.length) return null;
  return wide.reduce((m, f) => (Math.abs(f.x - u.x) + 0.3 * Math.abs(f.y - u.y) < Math.abs(m.x - u.x) + 0.3 * Math.abs(m.y - u.y) ? f : m), wide[0]);
}
