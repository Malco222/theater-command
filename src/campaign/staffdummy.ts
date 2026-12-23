// The enemy's dummy armies (release 2; Brian, 15 December 2026 13:54Z "do all 3": the computer opponent plans like a
// general with everything December added, "like spies, dummy armies and battle groups"; piece 3 of five). The numbers
// and the rules' words are in data/campaign/staffdummy.json.
//
// Until now only the player could set out rubber tanks and a radio unit playing an army's traffic (spyops.ts): a
// computer staff believed his, and never answered in kind. With this switch on a computer staff at war with him sets
// out dummy armies of its own, by his own rule and at his own price, and for a general's two reasons:
//   - THE FEINT: while it has a blow of its own in hand against him, a dummy army far along the front from where the
//     blow is to fall, so that he holds his reserves in the wrong place;
//   - THE SHIELD: where his divisions next door outnumber its own, a dummy army on that weak place, so that his
//     attack card counts an army he would have to beat.
// Like a boxer's feint and a pufferfish: one makes him guard the wrong side, the other makes a small thing look too
// big to bite.
//
// His forward posts see it across the line and hear it on the radio: it stands on his map as corps reported and not
// confirmed, and his attack odds count it, exactly as a plant fed to one of his agents does (spyreport.ts, whose
// ghosts these are). He finds it out as a computer staff finds out his: by time, sooner with an agent watching that
// ground, and at once by an air photograph or a battle.
//
// The grand campaign only, and only against the player's own country. The switch is g.flags.staffDummy: the release 2
// ship list sets it, Options turns it off or on in any month. It works only while his own Dummy armies rule and the
// intelligence report's false reports are on too. With it off nothing here is read, no money is spent, no die is
// thrown, and every war plays out exactly as before. What a staff knows of his army it reads at its own sight, and it
// decides by what stands on the field and in its treasury this month, never by the calendar.

import data from '../../data/campaign/staffdummy.json';
import { Rng, hashString } from '../core/rng';
import type { Corps, Game, Ghost } from './types';
import { allied, atWar } from './game';
import { inOrAt } from './towns';
import { SIGHT, agentsOf, atWork, intelRules, skillOf, sightOf } from './intel';
import { SPYOPS, dummiesOf, dummyOn } from './spyops';
import { creditSaw, foundOut, ghostWords, ghostsOf, liesOn, troopsOf, usualDivs } from './spyreport';
import { sectorsOn } from './spystaff';
import { characterOf } from './staff';
import { reckonSeen, staffEye, type StaffEye } from './staffknows';

export const STAFF_DUMMY = data as unknown as { keep: number; threat: number; least: number; away: number; rest: number };

// ---- The switch -------------------------------------------------------------------------------------------

/** The enemy's dummy armies are in this campaign. */
export const staffDummyOn = (g: Game): boolean => intelRules(g) && g.flags.staffDummy === 1;

/**
 * The Options switch. Off, no computer staff sets out a dummy army and those standing leave his map; on again, a
 * staff may set out new ones.
 */
export function setStaffDummy(g: Game, on: boolean): boolean {
  if (!intelRules(g)) return false;
  if (on) g.flags.staffDummy = 1;
  else {
    delete g.flags.staffDummy;
    for (const k of Object.keys(g.flags)) if (k.startsWith('sd:r:')) delete g.flags[k];
  }
  return staffDummyOn(g) === on;
}

/** True while a computer staff's dummy armies count: this switch, his own Dummy armies rule and false reports, all on. */
export const enemyDummiesLive = (g: Game): boolean => staffDummyOn(g) && dummyOn(g) && liesOn(g);

/** For measuring (tools/general, the tests): told of each dummy army set out, and each found out by time. Null in play. */
export const dummyWatch: { tell: ((e: { what: 'feint' | 'shield' | 'posts' | 'agent'; nat: string; reg: number }) => void) | null } = { tell: null };

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`staffdummy:${g.seed}:${key.join(':')}`)).next();

/** The computer staffs' dummy armies standing on the player's map now: all of them, or one country's. */
export function enemyDummies(g: Game, nat?: string): Ghost[] {
  return ghostsOf(g).filter((x) => x.dummy !== undefined && (nat === undefined || x.nat === nat));
}

// ---- Where a staff wants one ------------------------------------------------------------------------------

/** A division's worth of fighting men: a worn corps counts for less. */
const worth = (c: { divs: number; str: number }): number => c.divs * Math.max(0.05, c.str);

/**
 * The player's divisions this staff believes stand in the field next door to a province: those it can see, and his
 * dummy armies there, which it weighs as he means it to (spyops.ts) until it has seen through them.
 */
function hisBeside(g: Game, me: string, reg: number, sight: Uint8Array, eye: StaffEye | null): number {
  const rubber = new Set(dummiesOf(g, me).map((d) => d.reg));
  const his = (c: Corps): boolean => !c.dead && c.nat === me && c.kind !== 'fort' && c.town === undefined;
  // (The enemy under your fog, release 2, staffknows.ts: with an eye, his corps at the staff's estimate until it has identified them.)
  let n = 0;
  for (const j of g.regions[reg].nb) {
    if (sight[j] !== SIGHT.full) continue;
    if (eye) for (const x of reckonSeen(g, eye, g.regions[j], his)) n += x.divs;
    else for (const c of g.regions[j].units) if (his(c)) n += worth(c);
    if (rubber.has(j)) n += SPYOPS.dummy.corps * usualDivs(g, me);
  }
  return n;
}

/** What this staff's side has in a province to hold it. */
const ownAt = (g: Game, nat: string, reg: number): number =>
  g.regions[reg].units.reduce((s, c) => s + (!c.dead && (c.nat === nat || allied(g, c.nat, nat)) ? worth(c) : 0), 0);

/**
 * The places this staff has attacked this month or last (the battle reports the game keeps): the ground beside them is
 * no quiet sector, and an attack out of a province shows him what really stands there.
 */
function struckLately(g: Game, nat: string): Set<number> {
  const out = new Set<number>();
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn >= g.turn - 1; i--) if (g.reports[i].attNat === nat) out.add(g.reports[i].region);
  return out;
}

/** How many provinces each province is from the nearest of these: -1 where no road leads. */
function stepsFrom(g: Game, from: number[]): Int16Array {
  const dist = new Int16Array(g.regions.length).fill(-1);
  let ring: number[] = [];
  for (const id of from) if (g.regions[id] && dist[id] < 0) { dist[id] = 0; ring.push(id); }
  for (let d = 1; ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (dist[j] < 0) { dist[j] = d; next.push(j); }
    ring = next;
  }
  return dist;
}

/** Where a dummy army was last set out on a province: the first month of the player's it stood. */
const restKey = (reg: number): string => `sd:r:${reg}`;
/** True while the same trick would be played twice in one place: a dummy army stood there within the rule's rest. */
const resting = (g: Game, reg: number): boolean => {
  const at = g.flags[restKey(reg)];
  return at !== undefined && g.turn < at + SPYOPS.dummy.months + STAFF_DUMMY.rest;
};

/** A dummy army a staff would set out now: where, and which of a general's two reasons it has. */
export interface DummyPlan { reg: number; why: 'feint' | 'shield'; kind: 'arm' | 'inf' }

/**
 * Where this computer staff would set out a dummy army against the player this month, or null: the rules on, at war
 * with him, the price in its treasury over what it keeps, fewer standing than his own rule allows. The feint first,
 * while it has a blow of its own against him and no feint standing; else the shield, on the weakest place he
 * threatens. Only on a quiet sector: never beside the target of its own blow or a place it has attacked this month or
 * last, never where a report of its troops already stands false or unchecked, never where a dummy army stood within
 * the rule's rest (the same trick twice in one place fools nobody), and only where real troops of its own stand for
 * the dummy army to stand with.
 */
export function dummyPlan(g: Game, nat: string): DummyPlan | null {
  const me = g.human;
  if (!enemyDummiesLive(g) || !me || nat === me || !g.nations[me]?.alive || !g.nations[nat]?.alive || !atWar(g, nat, me)) return null;
  const D = SPYOPS.dummy, S = STAFF_DUMMY;
  if (g.nations[nat].pp - D.cost < S.keep) return null;
  const standing = enemyDummies(g, nat);
  if (standing.length >= D.most) return null;
  // Its own blow against him: the target and the ground beside it are where the real army gathers, so no dummy there.
  const sectors = sectorsOn(g, me, nat);
  const doors = new Set<number>();
  for (const s of sectors) { doors.add(s.target); for (const j of g.regions[s.target].nb) doors.add(j); }
  // A province that carries a report of its troops still believed, or a dummy army of its own found out this month or last.
  const spent = new Set<number>(ghostsOf(g).filter((x) => x.nat === nat).map((x) => x.reg));
  for (const x of g.intel.ghosts ?? []) if (x.nat === nat && x.dummy !== undefined && x.out) spent.add(x.reg);
  const sight = sightOf(g, nat);
  const eye = staffEye(g, nat, characterOf(g, nat));
  const struck = struckLately(g, nat);
  const front: { reg: number; his: number; own: number; faces: boolean }[] = [];
  for (const r of g.regions) {
    if (r.ctrl !== nat || doors.has(r.id) || spent.has(r.id) || resting(g, r.id) || !troopsOf(g, nat, r.id).length || r.nb.some((j) => struck.has(j))) continue;
    const faces = r.nb.some((j) => g.regions[j].ctrl === me);
    const his = hisBeside(g, me, r.id, sight, eye);
    if (faces || his > 0) front.push({ reg: r.id, his, own: ownAt(g, nat, r.id), faces });
  }
  if (sectors.length) {
    const far = stepsFrom(g, sectors.map((s) => s.target));
    const away = (reg: number): number => (far[reg] < 0 ? 999 : far[reg]);
    if (!standing.some((x) => away(x.reg) >= S.away)) {
      const pick = front.filter((f) => f.faces && away(f.reg) >= S.away).sort((a, b) => away(b.reg) - away(a.reg) || b.his - a.his || a.reg - b.reg)[0];
      if (pick) return { reg: pick.reg, why: 'feint', kind: g.corps.some((c) => c.nat === nat && !c.dead && c.kind === 'arm') ? 'arm' : 'inf' };
    }
  }
  const odds = (f: { his: number; own: number }): number => f.his / Math.max(0.01, f.own);
  const weak = front.filter((f) => f.his >= S.least && f.his >= S.threat * f.own).sort((a, b) => odds(b) - odds(a) || a.reg - b.reg)[0];
  return weak ? { reg: weak.reg, why: 'shield', kind: 'inf' } : null;
}

/**
 * A computer staff's month (ai.ts runAI, with its moves made and before its new orders): it sets out the dummy army it
 * wants, if any, and pays his price for it. His forward posts report it from his next month on. Returns the ghost, or
 * null. Nothing with the switch off, or for the player's country.
 */
export function staffDummies(g: Game, nat: string): Ghost | null {
  const plan = dummyPlan(g, nat);
  const me = g.human;
  if (!plan || !me) return null;
  const D = SPYOPS.dummy;
  g.nations[nat].pp -= D.cost;
  // (The first month of his it stands on his map: this one where his month is still to come, else the next.)
  const first = g.order.indexOf(me) > g.phase ? g.turn : g.turn + 1;
  const x: Ghost = {
    id: g.intel.ghostNext ?? 1, nat, reg: plan.reg, corps: D.corps, divs: D.corps * usualDivs(g, nat), kind: plan.kind,
    by: 0, turn: first, eyes: true, dummy: first + D.months - 1,
  };
  g.intel.ghostNext = x.id + 1;
  (g.intel.ghosts ??= []).push(x);
  g.flags[restKey(plan.reg)] = first;
  dummyWatch.tell?.({ what: plan.why, nat, reg: plan.reg });
  return x;
}

// ---- How he finds one out ---------------------------------------------------------------------------------

/**
 * The player's month (intel.ts, after the month's plants): each dummy army that has stood on his map a month or more
 * may be seen through, at the odds a computer staff sees through his: by his forward posts, or likelier by an agent
 * of his at work in that province or beside it. (An air photograph and a battle find it out at once: spyreport.ts.)
 */
export function enemyDummyMonth(g: Game, me: string): void {
  if (!enemyDummiesLive(g) || me !== g.human) return;
  const D = SPYOPS.dummy;
  // (A place rested long enough is forgotten.)
  for (const k of Object.keys(g.flags)) if (k.startsWith('sd:r:') && g.turn >= g.flags[k] + D.months + STAFF_DUMMY.rest) delete g.flags[k];
  const mine = agentsOf(g, me).filter((a) => atWork(g, a) && a.turned === undefined).sort((p, q) => skillOf(q) - skillOf(p) || p.id - q.id);
  for (const x of enemyDummies(g).sort((p, q) => p.id - q.id)) {
    if (x.turn >= g.turn) continue;
    const r = g.regions[x.reg];
    const eye = mine.find((a) => a.reg === x.reg || r.nb.includes(a.reg));
    if (draw(g, g.turn, 'blown', x.id) >= (eye ? D.watcher : D.blown)) continue;
    const adj = g.nations[x.nat].adj;
    if (eye) creditSaw(g, eye);
    foundOut(g, x, eye ? 'agent' : 'posts', eye
      ? `Agent ${eye.name}, watching that ground, has seen through the ${adj} dummy army ${inOrAt(r)}: the ${ghostWords(x)} your forward posts reported were rubber tanks, empty tents and a radio unit playing an army's traffic.`
      : `Your forward posts have seen through the ${adj} dummy army ${inOrAt(r)}: the same radio traffic night after night, and no smoke from a single cookhouse. The ${ghostWords(x)} they reported were never there.`);
    dummyWatch.tell?.({ what: eye ? 'agent' : 'posts', nat: x.nat, reg: x.reg });
  }
}

// ---- Words ------------------------------------------------------------------------------------------------

/** The intelligence report's lines on the enemy's dummy armies; '' with the rule not working. */
export function enemyDummyHelp(g: Game): string {
  if (!enemyDummiesLive(g)) return '';
  const D = SPYOPS.dummy;
  return `An enemy staff sets out dummy armies as you can: rubber tanks, empty tents and a radio unit playing an army's traffic, for ${D.months} months. It does it to hide a weak place you threaten, or to hold your reserves far from where its real blow will fall. Your forward posts report one as they would report an army: it stands on your map as corps reported and not confirmed, and your attack odds count it. An air photograph or a battle there finds it out at once; left alone, your forward posts see through it in time, and an agent of yours at work there or next door much sooner.`;
}
