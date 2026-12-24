// The general uses his guns well (release 2, LandBattle.gunwise). Brian's go of 23 December 2026 21:06Z ("ok give all 3
// fable 5.2 on extra effort") was for the coordinator's item "teach the computer to fight well with the new pieces:
// anti-tank guns, machine gun and mortar teams, and tanks that rifles can't destroy".
//
// What a staff does with its anti-tank batteries and its machine-gun and mortar teams. Orders only: every one is an order the player can give his own blocks (move, attack, fire on). No weapon's
// figure is read that the staff's side would not know, no die is drawn, and nothing is read of an enemy block its
// side has not found (ai.ts thinkFor's own list: "the AI will not know they are there"). Both staffs alike: the
// player's own has the same habits with the blocks he leaves to it, and never touches one he placed or ordered himself
// (LandUnit.taken: thinkFor leaves those out).
//
// Why (438 battles with every new weapon on, 23 December, the staffs as they were): an attack left its support weapons
// behind (its machine-gun teams fired 28% of their time and 40 in 100 never fired at all, its anti-tank batteries 23%
// and 45 in 100; they ended the battle 500 m behind their foot), its mortars put 1 to 3% of their fire on the batteries
// that had its tanks under their guns, and one battery in four of a defence that tanks came at never fired on a tank.
//
// Not here, on purpose: keeping tanks out of the reach of a battery already found (they spent 60% of their time in
// one). By the weapons' own numbers the batteries take about 1% of a tank block's strength in a battle and the foot
// inside 200 m takes four fifths of what tanks lose, so standing off would cost more fighting time than it saves. What
// a staff does about its rifles before tanks is ai.ts's older reading of the same rule (knowsKit, laneFor, gunsOnTanks).
//
// The weapons themselves (LAND.teams, LAND.atguns, LAND.pierce, who a block strikes) are the land thread's and are not
// changed here.

import { aspectOf, dist } from '../core/geometry';
import type { Side } from '../core/types';
import { faceOfAspect } from './armour';
import type { LandBattle } from './sim';
import { LAND, reachOf } from './rules';
import type { LandUnit } from './units';

/**
 * The habits' own numbers (metres and seconds), none of them a weapon's.
 *   behind: how far behind the rear edge of the foot it goes in with a machine-gun team or a battery stands.
 *   bound: it is sent on again only when its place has moved this far (an order is a runner's errand, not a leash).
 *   edge: the share of its reach inside which a seen enemy is worth halting for (past it, one step back loses him).
 *   again: seconds before a block given one of these orders is given another.
 */
export const GUNWISE = {
  up: { behind: 40, bound: 60, edge: 0.92, again: 4 },
  /**
   * A battery with no tank to fire on goes to the tanks: 'far', the furthest it is sent (metres; at a gun's pace more is
   * the battle over); 'out', how far to a flank of the tank it looks for a place, from 'from' in steps of 'step' (a
   * side shot wants 60 degrees off her bow: about 350 m aside when she fights a block 200 m before it).
   */
  shift: { far: 500, from: 350, out: 600, step: 50 },
  /** 'onGuns': the mortar teams a staff lays on one found battery that has its tanks under its guns (0: none). */
  fire: { onGuns: 1 },
};

const ok = (u: LandUnit): boolean => u.state !== 'gone' && u.state !== 'withdrawn' && u.state !== 'routing';
/** A block of an army's line: not its guns or teams, nor its works. */
const ofLine = (u: LandUnit): boolean => !u.team && u.kind !== 'art' && u.kind !== 'fort';

/** Whether this side's staff has the habits: the rule on (and, for a measuring tool, the one side it names). */
export const gunwise = (b: LandBattle, side: Side): boolean => b.gunwise && (b.gunwiseOnly === null || b.gunwiseOnly === side);

/** An order of these habits, given once: the same errand is not sent again within GUNWISE.up.again seconds. */
function tell(b: LandBattle, side: Side, u: LandUnit, x: number, y: number, why: string, face?: number): void {
  const was = b.gunNotes.get(u.id);
  if (was && b.t - was.at < GUNWISE.up.again && was.why === why && dist(was.x, was.y, x, y) < GUNWISE.up.bound) return;
  b.gunNotes.set(u.id, { at: b.t, x, y, why });
  b.command({ do: 'move', units: [u.id], x, y, ...(face !== undefined ? { face } : {}) }, side);
}

/**
 * The line a support block goes in with: its own division's foot (a team's parent; a battery's corps, which it was
 * formed from) still fighting, else its side's line; of those, the block nearest it across the field.
 */
function footOf(b: LandBattle, side: Side, u: LandUnit): LandUnit | null {
  const all = b.units.filter((f) => f.side === side && ok(f) && ofLine(f) && f.kind !== 'arm' && f.reserve !== 'held');
  const own = (u.team === 'atg' ? all.filter((f) => f.corps === u.corps) : b.ownLine(u).filter((f) => all.includes(f)));
  const line = own.length ? own : all;
  return line.reduce<LandUnit | null>((m, f) => (!m || Math.abs(f.x - u.x) < Math.abs(m.x - u.x) || (Math.abs(f.x - u.x) === Math.abs(m.x - u.x) && f.id < m.id) ? f : m), null);
}

/**
 * A battery goes to the tanks (both staffs). While it has no tank block in its reach at all, and the enemy's tanks are
 * found and in a fight with its side's line, it leaves its place for one beside the block she is fighting: behind that
 * block's row, never before it, to the flank it would see her side from, the nearest such place first (a place that
 * only sees her front where none sees her side). A battery with a tank in its reach it does not yet see stays in its
 * ambush: she may come on into its sights. True when it was sent, or is on that errand.
 */
export function toTheTanks(b: LandBattle, side: Side, u: LandUnit, foes: LandUnit[]): boolean {
  if (u.team !== 'atg' || !b.sight || u.order?.kind === 'withdraw' || (u.waits && !u.waits.free)) return false;
  const S = GUNWISE.shift, reach = reachOf(u), dir = side === 'att' ? 1 : -1;
  const tanks = foes.filter((f) => f.kind === 'arm' && !f.hid);
  if (!tanks.length || tanks.some((t) => b.gap(u, t) <= reach)) return false;
  const note = b.gunNotes.get(u.id);
  if (u.order && note?.why === 'tanks') return true;
  // Each found tank block in a fight with a block of its side's line, and that block; the nearest first.
  let best: { x: number; y: number; d: number; side: boolean } | null = null;
  for (const t of tanks) {
    const o = b.units.find((q) => q.side === side && ok(q) && ofLine(q) && (q.engaged === t.id || t.engaged === q.id));
    if (!o) continue;
    const y = o.y - dir * ((o.d + u.d) / 2 + GUNWISE.up.behind);
    for (let out = S.from; out <= S.out; out += S.step) for (const sgn of [-1, 1]) {
      const x = t.x + sgn * out;
      if (x < u.w / 2 + 10 || x > b.field.w - u.w / 2 - 10) continue;
      const d = dist(u.x, u.y, x, y);
      if (d > S.far) continue;
      const flank = aspectOf(t.face, t.x, t.y, x, y) !== 'front';
      if (best && (best.side && !flank || (best.side === flank && best.d <= d))) continue;
      if (!b.wouldSee(u, x, y, t) || !b.roomAt(u, x, y)) continue;
      best = { x, y, d, side: flank };
    }
  }
  if (!best || best.d < GUNWISE.up.bound) return false;
  tell(b, side, u, best.x, best.y, 'tanks', dir > 0 ? 0 : Math.PI);
  return true;
}

/** Whether a team's or a battery's own weapon is any use on that enemy: a machine gun's on a tank is not. */
const worth = (u: LandUnit, f: LandUnit): boolean => f.kind !== 'fort' && (u.team === 'atg' || f.kind !== 'arm');

/**
 * Support weapons go in with their foot (the attack's machine-gun teams and anti-tank batteries, line of sight on).
 * A team that sees an enemy its weapon is any use on, inside its reach, stands and fires: on the march it halts the
 * moment it does. One that sees none goes on behind the foot of its own division, GUNWISE.up.behind metres behind
 * their rear edge, beside them where it would see the enemy from there and not from behind, and never ahead of them.
 * So it is up when they reach their start line, covers them over the last few hundred metres, and is with them when
 * the enemy shows himself. (As it was, it set off only once that foot was in a fight, and walked slower than they do.)
 * True when the block's march is this habit's: the staff's older orders for it are then left out.
 */
export function supportUp(b: LandBattle, side: Side, u: LandUnit, foes: LandUnit[]): boolean {
  if (side !== 'att' || !b.sight || (u.team !== 'mg' && u.team !== 'atg')) return false;
  if (u.order?.kind === 'withdraw' || (u.waits && !u.waits.free)) return true;
  const G = GUNWISE.up, reach = reachOf(u), dir = 1;
  const sees = (within: number): boolean => foes.some((f) => !f.hid && worth(u, f) && b.gap(u, f) <= within && b.canSee(u, f));
  const marching = !!u.order && u.path.length > 0;
  if (toTheTanks(b, side, u, foes)) return true;
  if (!marching && sees(reach)) return true;
  if (marching && sees(reach * G.edge)) { tell(b, side, u, u.x, u.y, 'halt'); return true; }
  const lead = footOf(b, side, u);
  if (!lead) return false;
  // Behind them, a little to one side of their middle (a battery to the right, a team to the left: two of them behind
  // one block do not stand on each other).
  const off = (u.team === 'atg' ? 1 : -1) * Math.min(lead.w / 4, 60);
  let x = Math.min(b.field.w - u.w / 2 - 10, Math.max(u.w / 2 + 10, lead.x + off)), y = lead.y - dir * ((lead.d + u.d) / 2 + G.behind);
  // Their foot in a fight, and from behind them it would see nobody (houses, a hedge, a wood's edge): beside them, on
  // the side it sees the enemy from.
  if (lead.engaged !== undefined) {
    const near = foes.filter((f) => !f.hid && worth(u, f) && b.gap(lead, f) <= reach), from = (px: number, py: number): boolean => near.some((f) => b.wouldSee(u, px, py, f));
    if (near.length && !from(x, y)) {
      const out = (lead.w + u.w) / 2 + 12, first = u.x < lead.x ? -1 : 1;
      const bx = [lead.x + first * out, lead.x - first * out].find((q) => b.roomAt(u, q, lead.y) && from(q, lead.y));
      if (bx !== undefined) { x = bx; y = lead.y; }
    }
  }
  // Only a bound at a time, and never back (their foot giving ground is no reason to leave a place it fires from):
  // forward a bound or more, or as far across the field without a step back worth the name.
  const on = dir * (y - u.y);
  if (on < G.bound && !(on > -G.bound && Math.abs(x - u.x) >= 2 * G.bound)) return true;
  if (marching && u.order && dist(u.order.x, u.order.y, x, y) < G.bound) return true;
  tell(b, side, u, x, y, 'up', 0);
  return true;
}

// ---- Who the support weapons fire on ---------------------------------------------------------------------------------

/** The found enemy block a line block is fighting, else the one it is sent at: where its division's fight is. */
function quarry(b: LandBattle, lead: LandUnit | null, foes: LandUnit[]): LandUnit | null {
  if (!lead) return null;
  const id = lead.engaged ?? (lead.order?.kind === 'attack' ? lead.order.target : undefined);
  const t = id === undefined ? undefined : foes.find((f) => f.id === id);
  return t && !t.hid ? t : null;
}

/**
 * What a battery's shot at a tank block is worth from where it stands, as the fight weighs it (sim blow): the face she
 * turns to it (LAND.aspect), and the plate there where armour is measured. A staff knows its own gun and the tank it sees.
 */
function shotAt(b: LandBattle, u: LandUnit, t: LandUnit): number {
  const aspect = aspectOf(t.face, t.x, t.y, u.x, u.y);
  return LAND.aspect[aspect][0] * (b.measured ? b.armourAt(u, t, faceOfAspect(aspect), b.gap(u, t)) ?? 1 : 1);
}

/**
 * Fire where the fight is (both staffs; never over an aim the player gave, nor a team hunting a sniper pair).
 *   A machine-gun team fires on the enemy its own division's foot is fighting, or going in at, while it sees him in its
 *     reach: its fire shakes men (LAND.teams' nerve) and is worth most where its own men are closing. Never a tank.
 *   A mortar team first on a found anti-tank battery that has one of its side's tank blocks inside its reach, one team
 *     to a battery (the nearest free): the crews are in the open behind their shields (LAND.atguns.blast). Then, an
 *     attack on a plan, on the main effort's target as its guns are; else on its own division's fight. Never a tank.
 *   An anti-tank battery fires on the tank block it sees that its shot is worth most on: the face she turns to it, and
 *     the plate there. Hidden, it still lets tanks come on to its holding range (LAND.atguns.hold): its ambush is for
 *     those still coming. One already in a fight with its side's line is coming no nearer, so it fires on her from
 *     wherever in its reach it sees her. (As it was, one battery in four of a defence that tanks came at never fired on
 *     a tank: she fought its foot 500 m along the line and it waited for her to come to 450.)
 * Where none of these names a target the block fires as it always did (sim targetOf).
 */
export function fireWhereTheFightIs(b: LandBattle, side: Side, mine: LandUnit[], foes: LandUnit[], main: LandUnit | null): void {
  const human = !!b.ticket[side].human;
  const want = new Map<number, number>();
  const live = (g: LandUnit): boolean => g.order?.kind !== 'withdraw' && g.hunts === undefined;
  const inReach = (g: LandUnit, t: LandUnit): boolean => !t.hid && b.gap(g, t) <= reachOf(g);
  // Mortars onto the batteries that have its tanks under their guns.
  const tanks = b.units.filter((u) => u.side === side && ok(u) && u.kind === 'arm');
  const mortars = mine.filter((g) => g.team === 'mor' && live(g));
  if (tanks.length && GUNWISE.fire.onGuns > 0) {
    const guns = foes.filter((f) => f.team === 'atg' && !f.hid && tanks.some((t) => b.gap(f, t) <= reachOf(f))).sort((a, c) => a.id - c.id);
    for (const f of guns) {
      const m = mortars.filter((g) => !want.has(g.id) && inReach(g, f)).reduce<LandUnit | null>((x, g) => (!x || b.gap(g, f) < b.gap(x, f) ? g : x), null);
      if (m) want.set(m.id, f.id);
    }
  }
  for (const g of mine) {
    if (!live(g) || want.has(g.id)) continue;
    if (g.team === 'mg' || g.team === 'mor') {
      const own = quarry(b, footOf(b, side, g), foes);
      const t = [g.team === 'mor' ? main : null, own].find((x) => !!x && x.kind !== 'arm' && x.kind !== 'fort' && inReach(g, x) && (g.team === 'mor' || b.canSee(g, x)));
      if (t) want.set(g.id, t.id);
    } else if (g.team === 'atg') {
      const hold = g.hid && g.order?.kind !== 'attack' ? LAND.atguns.hold.wheels : Infinity;
      let best: LandUnit | null = null, worth = 0;
      for (const t of foes) {
        if (t.kind !== 'arm' || !inReach(g, t) || !b.canSee(g, t)) continue;
        // (past its holding range a hidden battery fires only on one in a fight with its own side's line)
        if (b.gap(g, t) > hold && !b.units.some((o) => o.side === side && ok(o) && ofLine(o) && (o.engaged === t.id || t.engaged === o.id))) continue;
        const w = shotAt(b, g, t);
        if (w > worth + 1e-9 || (Math.abs(w - worth) <= 1e-9 && best && b.gap(g, t) < b.gap(g, best))) { best = t; worth = w; }
      }
      if (best) want.set(g.id, best.id);
    }
  }
  for (const g of mine) {
    if (!g.team || g.team === 'snp') continue;
    const was = b.gunAims.get(g.id);
    if (g.hunts !== undefined || g.order?.kind === 'withdraw') { b.gunAims.delete(g.id); continue; }
    // (an aim that is not this habit's own is the player's, or another habit's: left alone)
    if (g.aim !== undefined && g.aim !== was && human) continue;
    const t = want.get(g.id);
    if (t !== undefined) { g.aim = t; b.gunAims.set(g.id, t); }
    else if (was !== undefined) { if (g.aim === was) delete g.aim; b.gunAims.delete(g.id); }
  }
}
