// Openings (release 2; Brian, 16 December 2026: "i want countries to be oppertunistic. if they see your bogged down in
// one thearter they might try and take advantage of it else where", "really work well and try and support your
// allies", and his example: "japan attacked the US to help them with oil but also distract them from helping the
// british vs the germans").
//
// Two readings, and nothing else: pure, with no dice and no side effects, so that any staff's choice can weigh them
// (staff.ts, claims.ts, and Japan's plans in pacific.ts, which belong to the Pacific thread).
//   - tiedDown(g, watcher, target): how much of the target's army, as the watcher knows it, stands against somebody
//     else and away from the watcher's own ground. 0 is an army with nothing else to do; 1 is an army wholly taken up
//     elsewhere.
//   - helpsAlly(g, nat, target): how much a blow at the target would do for a friend of nat's who is fighting it, or
//     fighting someone the target stands behind. 0 is no help to anyone; 1 is a friend in real trouble, with most of
//     the target's army on his neck.
// Both read what the watcher knows and no more. With 'The enemy under your fog' on (staffknows.ts) that is what its
// side can see and has identified, and what it reckons of the rest from public facts; with it off, or for the
// player's own country, the true map, as every staff reads it then. Like a boxer watching a rival's other fight from
// the ropes: he cannot see every punch, but he can tell when the man's hands are full.

import openingsData from '../../data/campaign/openings.json';
import type { Game, Nation } from './types';
import { allied, atWar, bloc, fieldArmy, headline, homeLost, newsName, theName, warning } from './game';
import { stopOf } from './history';
import { acrossSea, bigEnough, bordering, covets, homeFrontier, numbersOn, wants } from './ownwars';
import { noScript, playerSpared } from './noscript';
import { SIGHT } from './intel';
import { characterOf, monthly, ops, type Character, type Front, type Op } from './staff';
import { armyReckoned, reckonSeen, staffEye, unseenSpread, type StaffEye } from './staffknows';
import { cedeSet } from './cedepeace';
import { truceBars } from './parley';

/** Ground this many provinces or fewer from the watcher's own counts as facing the watcher, unless another enemy of the target's stands nearer to it. */
export const HERE = 2;
/** An army stands against a country where it is this many provinces or fewer from ground that country holds. */
export const AGAINST = 2;
/** Months within which a battle between two countries still counts as fighting: after that the front is only watched. */
export const LATELY = 2;
/** What an army merely watching a quiet front counts for beside one that is fighting on it. */
export const WATCHING = 0.5;
/** Ground more than this many provinces by land from the watcher's, or with no way to it by land at all, is far away. */
export const FAR = 6;
/** What an army far away counts for while its country has another war on its hands: it is held there, and cannot come in a month. */
export const DISTANT = 0.35;

/** How far each province is from a set of provinces, up to `steps`; -1 beyond. */
function rings(g: Game, from: number[], steps: number): Int8Array {
  const dist = new Int8Array(g.regions.length).fill(-1);
  let ring = from;
  for (const id of from) dist[id] = 0;
  for (let d = 1; d <= steps && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (dist[j] < 0) { dist[j] = d; next.push(j); }
    ring = next;
  }
  return dist;
}

// (The speed pass of 22 December 2026: these readings were a tenth of a late month's end.) A staff that takes several
// readings at one moment, with nothing moving on the map in between, shares what the first of them works out: its
// own eye, how far every province lies from each country's ground, the share of its home a friend has lost, and a
// whole reading asked for twice. `atOnce` opens such a moment round a piece of pure reading and closes it after;
// inside another moment it joins that one. Nothing kept outlives the call, so every reading is what a fresh one
// would have been. Like a staff officer who looks at the wall map once for the whole briefing, not once a question.
interface Moment { g: Game; eye: Map<string, StaffEye | null>; own: Map<string, Int8Array>; near: Map<string, Int8Array>; lost: Map<string, number>; tied: Map<string, Tied> }
let moment: Moment | null = null;
export function atOnce<T>(g: Game, read: () => T): T {
  if (moment?.g === g) return read();
  const before = moment;
  moment = { g, eye: new Map(), own: new Map(), near: new Map(), lost: new Map(), tied: new Map() };
  try { return read(); } finally { moment = before; }
}
const now = (g: Game): Moment | null => (moment?.g === g ? moment : null);
/** How far each province is from the ground a country holds, up to `steps`: asked once a moment for each country. */
function ringsOf(g: Game, book: Map<string, Int8Array> | undefined, nat: string, steps: number): Int8Array {
  let v = book?.get(nat);
  if (!v) { v = rings(g, g.regions.filter((r) => r.ctrl === nat).map((r) => r.id), steps); book?.set(nat, v); }
  return v;
}

/** The divisions of one country a watcher reckons to stand in each province: what its side sees and what it reckons unseen; the true map where it reads that. */
function divsBy(g: Game, eye: StaffEye | null, of: string): Float64Array {
  const out = new Float64Array(g.regions.length);
  if (!eye) {
    for (const c of g.corps) if (c.nat === of && !c.dead && c.reg >= 0) out[c.reg] += c.divs * c.str;
    return out;
  }
  const want = (u: { nat: string }): boolean => u.nat === of;
  for (const r of g.regions) {
    if (eye.sight[r.id] === SIGHT.none || !r.units.length) continue;
    for (const x of reckonSeen(g, eye, r, want)) out[r.id] += x.divs;
  }
  for (const [id, divs] of unseenSpread(g, eye, of)) out[id] += divs;
  return out;
}

/** A watcher's reading of how a country's army is taken up. */
export interface Tied {
  /** The target's army in divisions, as the watcher knows it. */
  army: number;
  /** What of it stands on or near the watcher's own ground. */
  here: number;
  /** What of it stands against other countries, away from the watcher: fighting counted whole, watching a quiet front by half. */
  away: number;
  /** `away` by the country it stands against. */
  against: Record<string, number>;
  /** away / army, from 0 to 1. */
  tied: number;
}

/**
 * The reading behind tiedDown, with its parts: for a headline's words, a staff's choice and the tests.
 * `ground`: the provinces the watcher looks from, where that is not all the ground it holds: a staff at war weighs
 * one front, and the enemy's army on the rest of the line it shares with its allies is not "elsewhere" to it.
 * `self` (with `ground`; a chance at sea, staff.ts seaChance): the watcher's own war with the target counts as one
 * of his wars too, where his troops stand beside ground the watcher holds, away from the ground looked at. An army
 * fighting Britain in Africa is taken up there, to a British staff that looks at Sardinia. His troops beside nobody's
 * ground are held where they stand only by a war with somebody else, as before.
 */
/** A staff's own picture for this reading (null where it reads the true map): made once while a moment is kept. */
function eyeOf(g: Game, watcher: string): StaffEye | null {
  const M = now(g);
  let eye = M?.eye.get(watcher);
  if (eye === undefined) { eye = staffEye(g, watcher, characterOf(g, watcher)); M?.eye.set(watcher, eye); }
  return eye;
}

export function tiedRead(g: Game, watcher: string, target: string, ground?: number[], self = false): Tied {
  const M = now(g), key = ground ? '' : `${watcher}:${target}`;
  const had = key ? M?.tied.get(key) : undefined;
  if (had) return had;
  const out: Tied = { army: 0, here: 0, away: 0, against: {}, tied: 0 };
  if (key) M?.tied.set(key, out);
  const T = g.nations[target];
  if (!T?.alive || !g.nations[watcher]?.alive || watcher === target) return out;
  const eye = eyeOf(g, watcher);
  out.army = eye ? armyReckoned(g, eye, target) : fieldArmy(g, target);
  if (!(out.army > 0)) return out;
  const divs = divsBy(g, eye, target);
  const own = ground ? rings(g, ground, FAR) : ringsOf(g, M?.own, watcher, FAR);
  // Whoever else the target is at war with, and how near each province is to that country's ground.
  const others = T.atWar.filter((e) => (e !== watcher || (self && !!ground)) && g.nations[e]?.alive);
  const near = others.map((e) => ringsOf(g, M?.near, e, AGAINST));
  const last = others.map((e) => T.lastFight?.[e] ?? -99);
  const busy = last.map((t) => (g.turn - t <= LATELY ? 1 : WATCHING));
  // (The war that holds its far-away troops where they are: the one it fought in last.)
  let chief = -1;
  for (let k = 0; k < others.length; k++) if (others[k] !== watcher && (chief < 0 || last[k] > last[chief])) chief = k;
  for (let id = 0; id < divs.length; id++) {
    const d = divs[id];
    if (!(d > 0)) continue;
    // The nearest of its other enemies claims it; the watcher's own ground does where that is as near or nearer.
    let best = -1;
    for (let k = 0; k < others.length; k++) if (near[k][id] >= 0 && (best < 0 || near[k][id] < near[best][id])) best = k;
    if (own[id] >= 0 && own[id] <= HERE && (best < 0 || own[id] <= near[best][id])) { out.here += d; continue; }
    // Beside none of them: far from the watcher while another war is on, it is held where it stands; nearer, it is free to come.
    const k = best >= 0 ? best : own[id] < 0 ? chief : -1;
    if (k < 0) continue;
    const v = d * (best >= 0 ? busy[k] : DISTANT);
    out.away += v;
    out.against[others[k]] = (out.against[others[k]] ?? 0) + v;
  }
  out.tied = Math.max(0, Math.min(1, out.away / out.army));
  return out;
}

/**
 * How much of the target's army, as the watcher knows it, is taken up against other countries and away from the
 * watcher's own ground: from 0 to 1. Pure: no dice, nothing written.
 */
export const tiedDown = (g: Game, watcher: string, target: string): number => tiedRead(g, watcher, target).tied;

/** A friend of a country's: an ally, or a country of its own bloc, itself apart. */
export const friendOf = (g: Game, nat: string, x: string): boolean => {
  if (x === nat || !g.nations[x]?.alive) return false;
  if (allied(g, nat, x)) return true;
  const b = bloc(g.nations[nat]);
  return b !== null && b === bloc(g.nations[x]);
};

/**
 * Standing by a friend ("support your allies"): the friends whose own country a staff's reserves may go to hold, and
 * how much each one's ground weighs beside the staff's own, from `least` to 1 (openings.json, help). A friend is an
 * ally still in the field, at war with a country this staff is at war with too. Its ground weighs by the staff's
 * loyalty, as dealt for this war, and by the friend's need: the share of its home country it has lost, and whether an
 * enemy holds a province next to its capital, both of which every map shows. A faithful staff comes before anything
 * is lost; the coldest comes once the friend is in mortal danger, because a fallen friend is an open flank. Null where
 * nobody is stood by: the switch off, history's book in force, the player's own country (he sends his own help), a
 * staff with no war, and Japan's, whose army the Pacific rules place (`leave`). Pure: no dice, nothing written.
 */
export function standsBy(g: Game, nat: string): Map<string, number> | null {
  const H = OPENINGS.help, n = g.nations[nat];
  if (!H || !openingsOn(g) || !stopRule(g) || nat === g.human || !n?.alive || n.dormant || !n.atWar.length || H.leave.includes(nat)) return null;
  const loyalty = tasteOf(g, nat).loyalty;
  let out: Map<string, number> | null = null;
  for (const f of Object.keys(g.nations)) {
    const F = g.nations[f];
    if (f === nat || !F.alive || F.dormant || !allied(g, nat, f)) continue;
    if (!F.atWar.some((e) => g.nations[e]?.alive && atWar(g, nat, e))) continue;
    const need = friendNeed(g, f);
    const w = Math.max(loyalty * (H.base + (1 - H.base) * need), H.dire * need);
    if (w >= H.least) (out ??= new Map()).set(f, Math.min(1, w));
  }
  return out;
}

/** How hard pressed a friend is, 0 to 1, from the map alone: its home country lost, and the enemy at its capital's gate. */
export function friendNeed(g: Game, f: string): number {
  const H = OPENINGS.help, F = g.nations[f];
  if (!H || !F) return 0;
  const seat = F.capital >= 0 ? g.regions[F.capital] : null;
  const gate = !!seat && allied(g, f, seat.ctrl) && seat.nb.some((j) => atWar(g, f, g.regions[j].ctrl));
  return Math.max(Math.min(1, homeLost(g, f) * 2), gate ? H.gate : 0);
}

/** The share of a staff's field corps that may stand on friends' ground at once, how far one is sent, and the room it leaves the player on his own. */
export const helpAsks = (): { most: number; reach: number; room: number; march: number } => ({ most: OPENINGS.help?.most ?? 0, reach: OPENINGS.help?.reach ?? 0, room: OPENINGS.help?.room ?? 0, march: OPENINGS.help?.march ?? 0 });

/**
 * What the player is told when a computer ally sends a corps to stand on his own ground (ai.ts defend): once in
 * 'again' months for the same ally. Help between other countries is not told: he sees what his own eyes show him.
 */
export function helpTold(g: Game, nat: string, corps: string, to: { id: number; name: string; owner: string }): void {
  const me = g.human, H = OPENINGS.help;
  if (!H || me === null || to.owner !== me || nat === me || !g.nations[me]?.alive) return;
  const key = `hlp:told:${nat}`;
  if (g.flags[key] !== undefined && g.turn - g.flags[key] < H.again) return;
  g.flags[key] = g.turn;
  headline(g, 'info', `${Name(g, nat)} stands by you: its ${corps} is coming up to help hold ${to.name}. It stays its own to command, and goes home when its own line needs it.`, nat, to.id, { head: `${Name(g, nat)} stands by you at ${to.name}` });
}

/** A country's reading of whom a blow at a target would help. */
export interface Helped { friend: string | null; help: number; direct: boolean }

/** The reading behind helpsAlly, with the friend it would help most. */
export function helpRead(g: Game, nat: string, target: string): Helped {
  let out: Helped = { friend: null, help: 0, direct: false };
  const T = g.nations[target];
  if (!T?.alive || !g.nations[nat]?.alive || nat === target) return out;
  let read: Tied | null = null;
  for (const f of Object.keys(g.nations)) {
    if (!friendOf(g, nat, f)) continue;
    // The friend fights the target itself, or fights someone the target stands behind (its ally, or of its bloc).
    const direct = atWar(g, f, target);
    const behind = !direct && g.nations[f].atWar.some((e) => g.nations[e]?.alive && friendOf(g, target, e));
    if (!direct && !behind) continue;
    // How hard-pressed the friend is, from what every newspaper prints: the share of his home country he has lost.
    const M = now(g);
    let lost = M?.lost.get(f);
    if (lost === undefined) { lost = homeLost(g, f); M?.lost.set(f, lost); }
    const need = Math.max(0, Math.min(1, lost * 2));
    let help: number;
    if (direct) {
      read ??= tiedRead(g, nat, target);
      const onHim = read.army > 0 ? Math.min(1, (read.against[f] ?? 0) / read.army) : 0;
      help = Math.min(1, 0.25 + 0.5 * onHim + 0.5 * need);
    } else {
      help = Math.min(1, 0.15 + 0.35 * need);
    }
    if (help > out.help) out = { friend: f, help, direct };
  }
  return out;
}

/**
 * How much a blow at the target would do for a friend of nat's who is fighting it, or fighting someone the target
 * stands behind: from 0 to 1. Pure: no dice, nothing written.
 */
export const helpsAlly = (g: Game, nat: string, target: string): number => helpRead(g, nat, target).help;


// ---- The choice (release 2, behind its own switch) ---------------------------------------------------------
//
// What a staff does with the two readings. The numbers are in data/campaign/openings.json; the switch is
// g.flags.openings ('Countries take their chance' in Options, bridge act `openingsrule`). With it off nothing below
// answers, and every staff decides as it did.
//   - At war (staff.ts decide, mainEffort): `openingFor` shortens the odds a staff asks on a front whose enemy looks
//     taken up elsewhere, or whose enemy is on a hard-pressed friend's neck.
//   - At peace (staff.ts opsOf, cond 'opening'): `openingOps` gives a staff one more great choice for every country it
//     could go for, made from the map and not from history's list. It is taken up, prepared, called off and carried
//     out by the same lines as history's choices: the army comes up, and the blow falls only if the odds on the
//     frontier still hold and the army watched is still taken up.
//   - `openingBoost`: a great choice the staff has already (open.json) is taken up likelier while its target is tied down.
//   - A country that made war on a member of a side, beat it and still holds its ground is that side's enemy too
//     (`tookFrom`), also once nobody is at war with it any more: a member staff faithful enough, and with an army
//     fit to face the taker's, may go for it on that account alone, by the same lines. Nothing is automatic: the
//     odds on the frontier decide, and the country is warned while the army comes up.
// Each staff's eye, appetite and loyalty are dealt from the war's seed (`tasteOf`), so no two wars go alike.

export const OPENINGS = openingsData as unknown as {
  stops: Record<string, { who: ('bloc' | 'leaning' | 'independent')[]; keen: number } | string>;
  leave: string[];
  taste: { eye: [number, number]; appetite: [number, number]; loyalty: [number, number]; sits: number; keen: [number, number]; prep: number; lean: Record<Character, { eye: number; appetite: number }> };
  atWar: { relief: number; helpFrom: number; floor: number; show: number; effort: boolean; local: boolean; again: number };
  atPeace: { odds: number; keep: number; helpFrom: number; push: number; boost: number; alone: number; took: number; shield: number; back: number };
  help?: { base: number; dire: number; gate: number; least: number; most: number; reach: number; march?: number; room: number; again: number; leave: string[] };
  /** A chance at sea (staff.ts `seaChance`): off where the file has none. */
  atSea?: boolean;
};

/** True where countries take their chances: the grand campaign, with the switch on. */
export const openingsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.openings === 1;
/** True where the computer staffs act on their own reading of the map: the switch on, at a stop of the history dial that lets them. */
export const staffsOwn = (g: Game): boolean => openingsOn(g) && stopRule(g) !== null;

/** The dial's word: who may take a chance at this stop; null where history's book stands (stops 1 and 2). */
const stopRule = (g: Game): { who: ('bloc' | 'leaning' | 'independent')[]; keen: number } | null => {
  const r = OPENINGS.stops[String(stopOf(g))];
  return r && typeof r !== 'string' ? r : null;
};

/** The id of the great choice a staff makes up for itself against one country. */
export const OPENING_OP = 'opening:';

/** Turns the rule on or off. Off, what it remembered is forgotten and an army being brought up for a chance is stood down. */
export function setOpenings(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) { g.flags.openings = 1; return true; }
  delete g.flags.openings;
  for (const k of Object.keys(g.flags)) if (k.startsWith('opn:')) delete g.flags[k];
  // (A choice being prepared is remembered by its place in the staff's list: one past history's own was made up here.)
  for (const nat of Object.keys(g.nations)) if ((g.flags[`st:op:${nat}`] ?? 0) > ops(nat).length) { delete g.flags[`st:op:${nat}`]; delete g.flags[`st:opAt:${nat}`]; }
  return true;
}

const clamp = (x: number, lo: number, hi: number): number => Math.max(lo, Math.min(hi, x));
const between = (r: [number, number], x: number): number => r[0] + (r[1] - r[0]) * x;
/** How far past a bar a reading stands: 0 at the bar or under it, 1 at the top. */
const pull = (x: number, bar: number): number => (x <= bar || bar >= 1 ? 0 : (x - bar) / (1 - bar));

/** What a staff is dealt for this war: see openings.json, 'taste'. */
export interface Taste { eye: number; appetite: number; loyalty: number; keen: number; prep: number }

/** A staff's taste for a chance in this war: drawn once from the war's seed, with its character's lean. Pure. */
export function tasteOf(g: Game, nat: string): Taste {
  const D = OPENINGS.taste, L = D.lean[characterOf(g, nat)] ?? { eye: 0, appetite: 0 };
  const d = (k: string): number => monthly(g, nat, 'opening', k);
  return {
    eye: clamp(between(D.eye, d('eye')) + L.eye, 0.2, 0.9),
    appetite: clamp(between(D.appetite, d('appetite')) + L.appetite, 0, 0.45),
    loyalty: between(D.loyalty, d('loyalty')),
    keen: d('sits') < D.sits ? 0 : between(D.keen, d('keen')),
    prep: 1 + Math.min(D.prep - 1, Math.floor(d('prep') * D.prep)),
  };
}

// (The readings of one staff's month are asked several times over: kept while staff.ts decide runs, and no longer.
// Nothing moves on the map while a staff decides, so what is kept is what a fresh reading would give.)
let kept: { g: Game; tied: Map<string, Tied>; help: Map<string, Helped> } | null = null;
export function keepReadings(g: Game | null): void { kept = g ? { g, tied: new Map(), help: new Map() } : null; }
type Line = Pick<Front, 'enemies'> & Partial<Pick<Front, 'ours' | 'edge' | 'key'>> & { self?: boolean };
/** The ground a front is looked at from: its own provinces and the enemy's they face. Undefined for a reading from all the watcher's ground. */
const groundOf = (f?: Line): number[] | undefined => (f?.ours && f.edge ? [...f.ours, ...f.edge] : undefined);
const tiedOf = (g: Game, w: string, t: string, f?: Line): Tied => {
  const ground = groundOf(f);
  if (kept?.g !== g) return tiedRead(g, w, t, ground, f?.self);
  const k = ground ? `${w}:${t}:${f!.edge![0] ?? -1}:${f!.edge!.length}:${f!.ours!.length}${f!.self ? ':s' : ''}` : `${w}:${t}`;
  let v = kept.tied.get(k);
  if (!v) kept.tied.set(k, v = tiedRead(g, w, t, ground, f?.self));
  return v;
};
const helpOf = (g: Game, w: string, t: string): Helped => {
  if (kept?.g !== g) return helpRead(g, w, t);
  const k = `${w}:${t}`;
  let v = kept.help.get(k);
  if (!v) kept.help.set(k, v = helpRead(g, w, t));
  return v;
};

/** A staff's reading of a country's army, kept while the staff decides: for ownwars.ts. */
export const readOn = (g: Game, w: string, t: string): Tied => tiedOf(g, w, t);

/** Whom most of a country's army away from the watcher stands against, by the watcher's reading. */
const busyWith = (r: Tied): string | null => {
  let best: string | null = null;
  for (const [e, v] of Object.entries(r.against)) if (v > 0 && (best === null || v > r.against[best])) best = e;
  return best;
};

/** An opening a staff sees against an enemy it is at war with. */
export interface Opening {
  /** What the odds it asks are multiplied by: under 1. */
  ask: number;
  /** The enemy whose army is taken up, or who is on a friend's neck. */
  enemy: string;
  /** The greater of the two reasons. */
  why: 'tied' | 'help';
  tied: number;
  /** Whom the enemy's army is taken up against, and the friend the blow would help. */
  with: string | null;
  friend: string | null;
}

/**
 * The opening a staff at war sees on one of its fronts, or null: with the switch off, where history's book stands,
 * for the player's own country, and where it sees none. Pure: no dice but the war's deal, nothing written.
 */
export function openingFor(g: Game, nat: string, f: Line): Opening | null {
  return atOnce(g, () => openingNow(g, nat, f));
}
function openingNow(g: Game, nat: string, f: Line): Opening | null {
  if (!openingsOn(g) || nat === g.human || !stopRule(g)) return null;
  const A = OPENINGS.atWar, t = tasteOf(g, nat);
  let out: Opening | null = null;
  // (The enemy who holds the country behind the front is the one weighed: a guest's corps on his line does not make it another country's front.)
  for (const e of f.key !== undefined ? [f.key] : f.enemies) {
    if (!g.nations[e]?.alive || !atWar(g, nat, e)) continue;
    // (How much of his army stands away from this front: the rest of a line shared with allies is not elsewhere.)
    const r = tiedOf(g, nat, e, f);
    const h = helpOf(g, nat, e);
    const byTied = t.appetite * pull(r.tied, t.eye);
    const byHelp = h.direct ? A.relief * t.loyalty * pull(h.help, A.helpFrom) : 0;
    const ask = Math.max(A.floor, 1 - byTied - byHelp);
    // (A cut too small to tell anybody about is no opening.)
    if (1 - ask < A.show) continue;
    if (ask < (out?.ask ?? 1)) out = { ask, enemy: e, why: byHelp > byTied ? 'help' : 'tied', tied: r.tied, with: busyWith(r), friend: byHelp > 0 ? h.friend : null };
  }
  return out;
}

/** Told to whoever is reading the chances taken: tests and the measuring tool. Nothing in the game hears it. */
export const openingWatch: { tell: ((e: { turn: number; nat: string; on: string; what: 'attack' | 'local' | 'effort' | 'up' | 'off' | 'go' | 'landing'; why?: 'tied' | 'help' | 'took' | 'covet'; tied?: number; with?: string | null; friend?: string | null; ask?: number }) => void) | null } = { tell: null };

/** A main effort named without its wait because of an opening: noted for whoever is reading. (The player learns of a main effort by his own means: staff.ts effortNamed.) */
export function openingEffort(g: Game, nat: string, o: Opening): void {
  openingWatch.tell?.({ turn: g.turn, nat, on: o.enemy, what: 'effort', why: o.why, tied: o.tied, with: o.with, friend: o.friend, ask: o.ask });
}

const ofName = (name: string): string => (name.endsWith('s') ? `${name}'` : `${name}'s`);
// (Britain by the name the rest of a war's news gives it, game.ts `newsName`: in a war played as China every other
// headline said "Britain" and this file's said "The United Kingdom stands by you". Found by the war meetings' thread,
// 26 December 2026.)
const told = (g: Game, id: string, start = false): string => (id === 'UK' ? newsName(g.nations[id]) : theName(g.nations[id], start));
const nameOf = (g: Game, id: string | null): string => (id && g.nations[id] ? told(g, id) : 'its other enemies');
const Name = (g: Game, id: string): string => told(g, id, true);

/**
 * What the player is told when a staff takes a chance at war: an offensive opened on shorter odds than it would
 * otherwise ask (staff.ts decide, the month it opens), or with `at` a weak point of a quiet front struck (ai.ts
 * localAttacks; told once in 'again' months for the same two countries). Against him, for him, or by an ally of his:
 * nobody else's wars are told.
 */
export function openingTold(g: Game, nat: string, o: Opening, at?: number): void {
  const local = at !== undefined, key = `opn:loc:${nat}:${o.enemy}`;
  if (local && g.flags[key] && g.turn - g.flags[key] < OPENINGS.atWar.again) return;
  if (local) g.flags[key] = g.turn;
  openingWatch.tell?.({ turn: g.turn, nat, on: o.enemy, what: local ? 'local' : 'attack', why: o.why, tied: o.tied, with: o.with, friend: o.friend, ask: o.ask });
  const me = g.human;
  if (me === null || !g.nations[me]?.alive || nat === me) return;
  const foe = o.enemy === me || allied(g, me, o.enemy), friend = allied(g, me, nat);
  if (!foe && !friend) return;
  const yours = o.enemy === me;
  const whose = yours ? 'your' : `${nameOf(g, o.enemy)}'s`;
  const does = local ? `strikes at a weak point of ${whose} line${g.regions[at!] ? `, ${g.regions[at!].name}` : ''}` : `opens an offensive against ${yours ? 'you' : nameOf(g, o.enemy)}`;
  if (o.why === 'help' && o.friend) {
    const him = o.friend === me ? 'you' : nameOf(g, o.friend);
    headline(g, foe ? 'event' : 'info', `${Name(g, nat)} ${does}${local && g.regions[at!] ? ',' : ''} to take the weight off ${him}${local ? '.' : `: its staff attacks on shorter odds than it would for itself.`}`, nat, at,
      o.friend === me ? { head: `${Name(g, nat)} attacks to take the weight off you` } : yours ? { head: `${Name(g, nat)} attacks you to take the weight off ${him}` } : undefined);
    return;
  }
  const busy = o.with === me ? 'you' : nameOf(g, o.with);
  headline(g, foe ? 'event' : 'info', `${Name(g, nat)} takes its chance: its staff reckons ${whose} army is taken up against ${busy}, and ${does}${local ? '. It will keep at it while the army it watches is away.' : ' on shorter odds than it would otherwise ask.'}`, nat, at,
    yours ? { head: `${Name(g, nat)} takes its chance against you` } : undefined);
}

/**
 * What the player is told when a landing is a chance taken at sea (staff.ts `seaChance`; ai.ts crossSea, the month
 * it is made): against him or an ally of his, or by an ally of his. Nobody else's wars are told.
 */
export function openingLanded(g: Game, nat: string, o: Opening, at: number): void {
  openingWatch.tell?.({ turn: g.turn, nat, on: o.enemy, what: 'landing', why: o.why, tied: o.tied, with: o.with, friend: o.friend, ask: o.ask });
  const me = g.human;
  if (me === null || !g.nations[me]?.alive || nat === me) return;
  const foe = o.enemy === me || allied(g, me, o.enemy), friend = allied(g, me, nat);
  if (!foe && !friend) return;
  const where = g.regions[at]?.name ?? 'the coast';
  if (o.why === 'help' && o.friend) {
    headline(g, foe ? 'event' : 'info', `${Name(g, nat)} lands at ${where} to take the weight off ${o.friend === me ? 'you' : nameOf(g, o.friend)}.`, nat, at,
      o.friend === me || o.enemy === me ? { head: `${Name(g, nat)} lands at ${where}` } : undefined);
    return;
  }
  const whose = o.enemy === me ? 'your' : `${nameOf(g, o.enemy)}'s`;
  // (Taken up against the lander itself, in another theatre: "elsewhere" says it.)
  const busy = o.with === nat ? 'elsewhere' : `against ${o.with === me ? 'you' : nameOf(g, o.with)}`;
  headline(g, foe ? 'event' : 'info', `${Name(g, nat)} takes its chance by sea: its staff reckons ${whose} army is taken up ${busy}, and lands at ${where}.`, nat, at,
    o.enemy === me ? { head: `${Name(g, nat)} takes its chance by sea at ${where}` } : undefined);
}

/** The side a country stands on or leans to, for a chance at peace: null outside both. */
const sideOf = (n: Nation): 'axis' | 'allies' | null => {
  const b = bloc(n);
  if (b === 'axis' || b === 'allies') return b;
  return n.align === 'leaning_axis' ? 'axis' : n.align === 'leaning_allies' ? 'allies' : null;
};

/**
 * The member of a side that a country made war on, beat, and still holds ground of: the friend that side would take
 * the country back for, or null. The one it holds most of, where there are several. Read from what every newspaper
 * printed and every map shows: who declared war on whom, who has fallen, and whose flag flies over his provinces.
 * (A member that began the war itself is no case of this: only the country that declared a war is answerable for it.)
 */
export function tookFrom(g: Game, side: 'axis' | 'allies', x: string): string | null {
  let best: string | null = null, most = 0;
  for (const m of Object.keys(g.nations)) {
    const M = g.nations[m];
    if (m === x || M.alive || bloc(M) !== side || !g.flags[`war:${x}:${m}`]) continue;
    let held = 0;
    for (const r of g.regions) if (r.owner === m && r.ctrl === x) held++;
    if (held > most) { most = held; best = m; }
  }
  return best;
}

/** The fallen friend a member of a side would go for a country over: null for a country that is no member, and where there is none. */
const wrongedFriend = (g: Game, nat: string, x: string): string | null => {
  const b = bloc(g.nations[nat]);
  return b === 'axis' || b === 'allies' ? tookFrom(g, b, x) : null;
};

/** True where a country at peace with another could go for it at all: the gates that cost nothing, before any reading. */
export function couldPounce(g: Game, nat: string, x: string): boolean {
  const S = stopRule(g);
  if (!openingsOn(g) || !S || nat === x || nat === g.human || OPENINGS.leave.includes(nat)) return false;
  const n = g.nations[nat], X = g.nations[x];
  if (!n?.alive || n.dormant || !X?.alive || X.dormant || n.league || allied(g, nat, x) || atWar(g, nat, x)) return false;
  // (Peace at a price; the playtest of 25 December 2026: "BRITAIN MAY ATTACK NEXT MONTH" in his list for most of a
  // truce that barred Britain from declaring war at all.) No staff gathers against a country a truce stands with:
  // parley.ts truceBars would stop the declaration, so the army would stand on the frontier for nothing and his list
  // would warn him of a war that cannot come. Read with that rule's switch on only, so that nothing changes without it.
  if (cedeSet(g) && truceBars(g, nat, x)) return false;
  // Someone else has to be at war with it already: an army with nothing to do is tied down by nobody. Or it holds
  // the country of a member of this staff's side that it made war on: that is a cause by itself (tookFrom).
  const others = X.atWar.filter((e) => g.nations[e]?.alive);
  const took = wrongedFriend(g, nat, x) !== null;
  if (!others.length && !took) return false;
  const side = sideOf(n);
  if (side) {
    if (!S.who.includes(bloc(n) ? 'bloc' : 'leaning')) return false;
    // Its own side's enemy, and nobody of its own side.
    if (sideOf(X) === side || !(took || others.some((e) => bloc(g.nations[e]) === side))) return false;
  } else if (!S.who.includes('independent')) return false;
  // A frontier of its own with that country: the chance is taken where the two already face each other.
  for (const r of g.regions) if (r.ctrl === nat) for (const j of r.nb) if (g.regions[j].ctrl === x) return true;
  return false;
}

/**
 * Why a staff would go for a country at peace with it: its army is taken up ('tied'), a friend is fighting it or
 * someone it stands behind ('help', `friend`), or it holds the country of a fallen friend it made war on ('took',
 * `friend` the fallen one). Where nothing is read off history, also because the staff has marked it for itself
 * ('covet': ownwars.ts).
 */
export interface Reason { why: 'tied' | 'help' | 'took' | 'covet'; tied: number; with: string | null; friend: string | null }

/** Why a staff would go for a country, by its own reading, whatever stands between the two: null where it sees no reason. */
function reasonOf(g: Game, nat: string, x: string, keeping: boolean): Reason | null {
  return atOnce(g, () => reasonNow(g, nat, x, keeping));
}
function reasonNow(g: Game, nat: string, x: string, keeping: boolean): Reason | null {
  const P = OPENINGS.atPeace, t = tasteOf(g, nat);
  const r = tiedOf(g, nat, x);
  if (r.tied >= t.eye * (keeping ? P.keep : 1)) return { why: 'tied', tied: r.tied, with: busyWith(r), friend: null };
  // A friend's trouble is a reason by itself to a staff faithful enough.
  const h = helpOf(g, nat, x);
  if (h.friend && h.help * t.loyalty >= (keeping ? P.helpFrom * P.keep : P.helpFrom)) return { why: 'help', tied: r.tied, with: busyWith(r), friend: h.friend };
  // So is a friend's country in the hands of the one who made war on it, for as long as he holds any of it. The staff
  // goes on its own account then, whoever else is fighting him: like a country outside both sides it weighs the whole
  // army it would face once that army comes free, and not the frontier alone. (As first built Greece, at peace with a
  // Germany that had beaten the Soviet Union, declared war on it with 21 divisions "to take back the Soviet Union".)
  const lost = wrongedFriend(g, nat, x);
  if (lost && t.loyalty >= P.took && fieldArmy(g, nat) >= P.alone * r.army * (1 - r.tied)) return { why: 'took', tied: r.tied, with: busyWith(r), friend: lost };
  return null;
}

/**
 * The country a staff would set free by going for a target: one the target is at war with, no friend of the staff's
 * and not of its side, that the staff is itself at war with, or that stands on the staff's own frontier with an army
 * (as the staff knows it) of at least `shield` of the staff's own field army. The target is the staff's shield then:
 * the army it keeps busy would come free on the staff's own border. Null where there is none. (The Soviet Union went
 * for China in the third month of a war while China held most of Japan's army, and the Netherlands for Britain with
 * Germany at its door: each would have done its most dangerous neighbour's work for it.) Read from the map, from who
 * is at war with whom and from the army's size as the staff knows it: nothing of history's.
 */
export function shieldOf(g: Game, nat: string, x: string): string | null {
  const share = OPENINGS.atPeace.shield;
  const n = g.nations[nat], X = g.nations[x];
  if (!(share > 0) || !n?.alive || !X?.alive) return null;
  const side = sideOf(n);
  let mine = -1, eye: StaffEye | null | undefined;
  for (const z of X.atWar) {
    const Z = g.nations[z];
    if (z === nat || !Z?.alive || allied(g, nat, z) || (side !== null && sideOf(Z) === side)) continue;
    if (atWar(g, nat, z)) return z;
    let faces = false;
    for (const r of g.regions) { if (r.ctrl === nat) for (const j of r.nb) if (g.regions[j].ctrl === z) { faces = true; break; } if (faces) break; }
    if (!faces) continue;
    if (mine < 0) mine = fieldArmy(g, nat);
    if (eye === undefined) eye = eyeOf(g, nat);
    if ((eye ? armyReckoned(g, eye, z) : fieldArmy(g, z)) >= share * mine) return z;
  }
  return null;
}

/**
 * The neighbour that would stand at a staff's back if it went for a target, or null: a country at war, no friend of
 * the staff's, not of its side and no part of the war it would be choosing, that holds ground next to the staff's own
 * with an army still free, as the staff reads it (`tiedRead`), of at least `back` of the staff's own field army. A
 * staff does not march off to a war of its choosing with such an army behind it: tied down in its turn, it would be
 * that neighbour's chance. (The Pacific rules' find, 22 December 2026: at the history dial's last stop the Soviet
 * Union went for Japan in three wars of three in the autumn of 1940, with Germany's army, 98 divisions of 120 free,
 * on its own frontier.) The target's allies that the same declaration brings in are weighed on the frontier itself
 * (staff.ts prospect), an enemy the staff is fighting already is held by the front it keeps against it, and a
 * neighbour at peace with everyone is nobody's danger by its size alone. Read from the map, from who is at war with
 * whom and from the staff's own reckoning: nothing of history's.
 */
export function backOf(g: Game, nat: string, x: string): string | null {
  const share = OPENINGS.atPeace.back, n = g.nations[nat];
  if (!(share > 0) || !n?.alive) return null;
  const side = sideOf(n);
  const near = new Set<string>();
  for (const r of g.regions) if (r.ctrl === nat) for (const j of r.nb) { const z = g.regions[j].ctrl; if (z && z !== nat && z !== x) near.add(z); }
  let mine = -1;
  for (const z of near) {
    const Z = g.nations[z];
    if (!Z?.alive || Z.dormant || allied(g, nat, z) || (side !== null && sideOf(Z) === side)) continue;
    // (An enemy it is fighting already has a front of the staff's own against it, which the staff keeps as it keeps
    // any front; a neighbour at peace with everyone is watched, not feared.)
    if (atWar(g, nat, z) || !Z.atWar.some((e) => g.nations[e]?.alive)) continue;
    // (Part of the war itself: an ally of the target's already fighting the staff's side is declared on with it.)
    if (side && allied(g, x, z) && Z.atWar.some((e) => g.nations[e]?.alive && bloc(g.nations[e]) === side)) continue;
    if (mine < 0) mine = fieldArmy(g, nat);
    const r = tiedOf(g, nat, z);
    if (r.army * (1 - r.tied) >= share * mine) return z;
  }
  return null;
}

/** The reading behind a chance at peace: why the staff would go, or null where it may not or sees no opening. `keeping`: the army is already coming up. */
export function pounceRead(g: Game, nat: string, x: string, keeping = false, own = false): Reason | null {
  return atOnce(g, () => (own ? covetNow(g, nat, x, keeping) : pounceNow(g, nat, x, keeping)));
}
/** A neighbour marked on the staff's own account (ownwars.ts). */
function covetNow(g: Game, nat: string, x: string, keeping: boolean): Reason | null {
  if (!covets(g, nat, x, keeping)) return null;
  const r = tiedOf(g, nat, x);
  return { why: 'covet', tied: r.tied, with: busyWith(r), friend: null };
}
function pounceNow(g: Game, nat: string, x: string, keeping: boolean): Reason | null {
  if (!couldPounce(g, nat, x) || !(tasteOf(g, nat).keen > 0)) return null;
  // A country that belongs to no alliance goes alone, with nobody's army to cover it, whether it stands outside both
  // sides or only leans to one: it weighs the whole army it would face once that army comes free, and not the
  // frontier alone. (On the whole-world map Liberia, leaning to the Axis with a third of a division, declared war on
  // the British Empire because Sierra Leone stood empty while Britain fought Italy.)
  if (!bloc(g.nations[nat])) {
    const r = tiedOf(g, nat, x);
    if (fieldArmy(g, nat) < OPENINGS.atPeace.alone * r.army * (1 - r.tied)) return null;
  }
  // (Anything goes with no script, where any country may go for any: only where the two countries' own soil meets, by
  // one that is no dwarf beside the other, and with as many divisions as the other has free. In the first test wars
  // Liberia went for France, and South Africa for Britain's colonies in the third month of every war Britain opened in.)
  if (noScript(g) && (!homeFrontier(g, nat, x) || !bigEnough(g, nat, x) || numbersOn(g, nat, x) < 1)) return null;
  // (The Pacific thread, 24 December 2026: nor the player's country in the campaign's first year, or while a neighbour's demand stands on his ground. noscript.ts playerSpared.)
  if (playerSpared(g, nat, x)) return null;
  // Nor does a staff knock down the country that keeps a dangerous neighbour busy.
  if (shieldOf(g, nat, x)) return null;
  // Nor does it turn its back on a strong neighbour that is at war and free to march.
  if (backOf(g, nat, x)) return null;
  return reasonOf(g, nat, x, keeping);
}

/** True for one of the great choices a staff makes up for itself. */
export const isOpeningOp = (op: { id: string } | null | undefined): boolean => !!op && op.id.startsWith(OPENING_OP);

/**
 * The great choices a staff makes up for itself, as they stand this month: one against every other country, in the
 * order the countries are kept (so a choice keeps its place in the list from month to month, and a country added
 * later comes last). Each names the country whose frontier it weighs ('chief') and declares on that country's allies
 * already at war with the staff's own side as well. Empty with the switch off, where history's book stands, for the player, and for a staff that sits this war
 * out. staff.ts reads them after history's own (`opsOf`), and its condition 'opening:X' is `pounceRead`.
 */
export function openingOps(g: Game, nat: string): Op[] {
  const S = stopRule(g);
  if (!openingsOn(g) || !S || nat === g.human || OPENINGS.leave.includes(nat) || !g.nations[nat]) return [];
  const P = OPENINGS.atPeace, t = tasteOf(g, nat);
  if (!(t.keen > 0)) return [];
  const out: Op[] = [];
  const side = sideOf(g.nations[nat]);
  for (const x of Object.keys(g.nations)) {
    if (x === nat) continue;
    // War on one of an alliance at war with its own side is war on those of them already fighting that side: one war.
    const declare = [x];
    if (side && couldPounce(g, nat, x)) for (const y of Object.keys(g.nations)) {
      const Y = g.nations[y];
      if (y === x || y === nat || !Y.alive || Y.dormant || !allied(g, x, y) || allied(g, nat, y) || atWar(g, nat, y)) continue;
      if (Y.atWar.some((e) => g.nations[e]?.alive && bloc(g.nations[e]) === side)) declare.push(y);
    }
    out.push({ id: `${OPENING_OP}${x}`, name: `its chance against ${g.nations[x].name}`, declare, chief: x, if: ['quiet', `opening:${x}`], ratio: P.odds, prep: t.prep, chance: Math.min(1, t.keen * S.keen), push: P.push });
  }
  return out;
}

/**
 * How much likelier a staff takes up a great choice it has already (open.json) while the country it would declare
 * on looks taken up elsewhere, or is on a friend's neck: from 1 to 1 + boost. 1 with the switch off.
 */
export function openingBoost(g: Game, nat: string, who: string[]): number {
  return atOnce(g, () => boostNow(g, nat, who));
}
function boostNow(g: Game, nat: string, who: string[]): number {
  if (!openingsOn(g) || nat === g.human || !stopRule(g) || OPENINGS.leave.includes(nat) || !who.length) return 1;
  const t = tasteOf(g, nat);
  let best = 0;
  for (const x of who) {
    if (!g.nations[x]?.alive) continue;
    const h = helpOf(g, nat, x);
    best = Math.max(best, pull(tiedOf(g, nat, x).tied, t.eye), t.loyalty * pull(h.help, OPENINGS.atPeace.helpFrom));
  }
  return 1 + OPENINGS.atPeace.boost * best;
}

/** The province of a country's that lies on its frontier with another: for a warning's map pin. */
const frontierOf = (g: Game, of: string, facing: string): number | undefined => g.regions.find((r) => r.ctrl === of && r.nb.some((j) => g.regions[j].ctrl === facing))?.id;

/**
 * News of a chance at peace, as the player meets it. `what`: 'up' the month the army begins to come up, 'off' when
 * it is stood down, and for 'go' the words that follow the declaration of war in the same line (returned, not told).
 * `also`: the countries it would declare on besides the one whose frontier it weighs.
 */
export function pounceTold(g: Game, nat: string, x: string, what: 'up' | 'off' | 'go', months = 1, also: string[] = [], own = false): string {
  const me = g.human, key = `opn:up:${nat}:${x}`, warned = `opn:me:${nat}:${x}`;
  const r: Reason | null = what === 'off' ? null : own ? { why: 'covet', tied: 0, with: null, friend: null } : reasonOf(g, nat, x, what !== 'up');
  const busy = r?.with === me ? 'you' : nameOf(g, r?.with ?? null);
  openingWatch.tell?.({ turn: g.turn, nat, on: x, what, why: r?.why, tied: r?.tied, with: r?.with, friend: r?.friend });
  if (what === 'go') {
    delete g.flags[key]; delete g.flags[warned];
    if (own) {
      g.flags[`own:last:${nat}`] = g.turn;
      // (A war begun with ships does not wait a year to look for its beach: staff.ts seaFoe, as for a claim across the sea.)
      if (!bordering(g, nat, x)) g.flags[`st:claim:${nat}`] = Object.keys(g.nations).indexOf(x) + 1;
      return `Its staff wants ${wants(g, nat, x)} and reckons its army the stronger.`;
    }
    // (Said so that it is true of a country that took a part as of one that took the whole.)
    if (r?.why === 'took' && r.friend) return `It means to take back what ${x === me ? 'you' : nameOf(g, x)} took from ${nameOf(g, r.friend)}.`;
    if (r?.why === 'help' && r.friend) return `It comes in to take the weight off ${r.friend === me ? 'you' : nameOf(g, r.friend)}.`;
    return `It has watched ${x === me ? 'your army' : `${nameOf(g, x)}'s army`} taken up against ${busy}, and takes its chance.`;
  }
  if (what === 'up') g.flags[key] = g.turn; else if (g.flags[key]) delete g.flags[key]; else return '';
  if (me === null || !g.nations[me]?.alive) return '';
  const span = months <= 1 ? 'next month' : `in ${months} months`;
  // (The player is warned where the war would be declared on him: as the country watched, or as one of its allies.)
  const mine = what === 'up' ? x === me || also.includes(me) : g.flags[warned] === 1;
  if (what === 'off') delete g.flags[warned];
  if (mine) {
    if (what === 'up') {
      g.flags[warned] = 1;
      const whose = x === me ? 'your army' : `${nameOf(g, x)}'s army`;
      if (own && acrossSea(g, nat, x)) {
        warning(g, 'Ships are gathering against you', `${Name(g, nat)} is gathering ships and troops in its harbours: its staff wants ${wants(g, nat, x)} and reckons its army the stronger. It may declare war as soon as ${span}. Raise more troops and guard your harbours, and it will think again.`,
          me, g.regions.find((r) => r.ctrl === me && r.port && !r.overseas)?.id, nat);
        return '';
      }
      // (The month's band holds 76 letters, monthcard.ts BAND_ROOM, and is cut at a comma or a colon where it can be: "Bulgaria
      // is bringing its army up to the frontiers of the Soviet Union and…" had neither. The Mac's night of 25 December 2026.)
      const where = x === me ? 'your frontier' : `your frontier, and ${ofName(nameOf(g, x))}`;
      warning(g, 'An army on your frontier', r?.why === 'covet'
        // (The playtest of 24 December 2026, Bolivia: "man the frontier ... and it will think again" was no promise the game
        // could keep against an army twice his own. What would do it is on his list while the army is up: gathering.ts.)
        ? `${Name(g, nat)} is bringing its army up to ${where}: its staff wants ${wants(g, nat, x)} and reckons its army the stronger. It may declare war as soon as ${span}. ${x === me ? 'Your list says what would hold it off.' : 'Man the frontier you share with it and it will think again.'}`
        : r?.why === 'took' && r.friend
        ? `${Name(g, nat)} is bringing its army up to ${where}: ${x === me ? 'you' : nameOf(g, x)} made war on ${nameOf(g, r.friend)}, which stood on its side, and ${x === me ? 'hold what you took' : 'holds what it took'}. Its staff means to take it back. It may declare war as soon as ${span}. Man the frontier you share with it and it will think again.`
        : r?.why === 'help' && r.friend
        ? `${Name(g, nat)} is bringing its army up to ${where}, to take the weight off ${nameOf(g, r.friend)}. It may declare war as soon as ${span}. Man the frontier you share with it and it will think again.`
        : `${Name(g, nat)} is bringing its army up to ${where}: its staff reckons ${whose} is taken up against ${busy}. It may declare war as soon as ${span}. Man the frontier you share with it, or see that army freed, and it will think again.`,
      me, frontierOf(g, me, nat), nat);
    } else headline(g, 'event', `${Name(g, nat)} has stood its army down from your frontier: the moment has passed.`, nat, undefined, { head: `${Name(g, nat)} stands its army down from your frontier` });
  } else if (allied(g, me, x) || allied(g, me, nat)) {
    if (what === 'up') headline(g, 'info', r?.why === 'covet' && acrossSea(g, nat, x)
      ? `${Name(g, nat)} is gathering ships and troops against ${nameOf(g, x)}: its staff wants ${wants(g, nat, x)}.`
      : r?.why === 'covet'
      ? `${Name(g, nat)} is bringing its army up to ${nameOf(g, x)}'s frontier: its staff wants ${wants(g, nat, x)}.`
      : r?.why === 'took' && r.friend
      ? `${Name(g, nat)} is bringing its army up to ${nameOf(g, x)}'s frontier: ${nameOf(g, x)} made war on ${nameOf(g, r.friend)}, which stood on its side, and holds what it took.`
      : `${Name(g, nat)} is bringing its army up to ${nameOf(g, x)}'s frontier: its staff reckons ${nameOf(g, x)}'s army is taken up against ${busy}.`, nat, frontierOf(g, x, nat));
    else headline(g, 'info', `${Name(g, nat)} has stood its army down from ${nameOf(g, x)}'s frontier.`, nat);
  }
  return '';
}
