// The enemy under your fog (release 2; Brian, 16 December 2026: "have the other countries go off what they can see or
// know with spies or intel from their allies" and "i dont want them to have an advantage vs the player and have the
// same type of fog of war impact"). The numbers and the rule's words are in data/campaign/stafffog.json.
//
// Until now every computer staff read the true map: each enemy corps, however deep behind his lines, at its true
// strength. With this switch on a staff reads an enemy's army by the player's own rules (intel.ts, intel.json):
//   - a corps its side has identified this month (a battle, an agent, a photograph) as it is;
//   - one known from a report gone stale, inside that report's band;
//   - the rest of an army in full sight (a province from its side's ground or troops) as the staff's estimate, a band
//     that holds the truth, read as infantry: what an unidentified corps is made of is not known;
//   - an army two provinces off as a flag and a number of corps;
//   - and nothing beyond.
// Allies share what they see, as the player's do. What a staff cannot see it has to reckon, as a general does: it
// knows a foreign army's size as the player does (to the nearest ten divisions unless its books are read), takes away
// what its side can see, and spreads the rest over the ground that country holds out of its sight, thicker where
// that country has another war's front. So a country seen to be at war elsewhere is reckoned thin here, and a staff
// can be wrong: reserves kept out of sight are a surprise to it, as they would be to the player.
// At sea an admiral goes by what a search has found, as the player does: navy.ts fleetReckoned and seaReckoned.
// In the air a staff goes by the fields it sees, the groups it has met and, before a raid, its own photographs:
// airfog.ts skiesReckoned and the fog on raids.
// Like poker: until now the computer played with the player's cards face up. Now it sees the cards on the table and
// what its spies tell it.
//
// The grand campaign only, and never the player's own country. The switch is g.flags.staffFog: the release 2 ship list
// sets it, Options turns it off or on in any month. With it off nothing here is read or written and every war plays
// out as before. Lifting the fog of war (the secret service's room) lifts it for the staffs too: both sides see all.

import data from '../../data/campaign/stafffog.json';
import type { Corps, Game, Region } from './types';
import { allied, atWar } from './game';
import { INTEL, SIGHT, armyKnown, divisionsBand, fogOn, photographedBy, sightOf, strengthBand } from './intel';
import { lookAt } from './look';
import { techMul } from './research';
import { hushed, lostTrack } from './radiosilence';

export type StaffCharacter = 'bold' | 'cautious' | 'opportunist';

export const STAFF_FOG = data as unknown as {
  reads: Record<StaffCharacter, number>;
  assume: { org: number; xp: number };
  few: number;
  typical: number;
  unseen: { near: number; home: number; held: number; far: number; front: number; capital: number };
  sea: { few: number; small: number; fleet: number; boats: number };
  air: { met: number; fill: { home: number; held: number; far: number; capital: number; small: number }; fighters: number };
};

// ---- The switch -------------------------------------------------------------------------------------------

/** 'The enemy under your fog', as set (any month of a grand campaign). */
export const staffFogOn = (g: Game): boolean => g.flags.open === 1 && g.flags.staffFog === 1;

/** The Options switch. Off, every staff reads the true map again from that month; what the staffs had identified is forgotten. */
export function setStaffFog(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.staffFog = 1; else { delete g.flags.staffFog; delete g.intel.staffKnown; }
  return staffFogOn(g) === on;
}

/** True where this country's choices are read through what it knows: the switch on, a computer staff, the fog on the map. */
export const underFog = (g: Game, nat: string): boolean => staffFogOn(g) && nat !== g.human && fogOn(g, nat);

// ---- What a staff has identified --------------------------------------------------------------------------

/**
 * Marks corps as identified this month by a computer country (it fought them, its agent has them in view, its aircraft
 * photographed them). The player's own reports are kept by intel.ts as they always were. Nothing with the switch off.
 */
export function staffIdentified(g: Game, corps: Corps[], by: string | null): void {
  if (!by || by === g.human || !staffFogOn(g) || !g.nations[by]?.alive) return;
  let K: Record<number, number> | undefined;
  for (const c of corps) {
    if (c.dead || allied(g, c.nat, by)) continue;
    K ??= ((g.intel.staffKnown ??= {})[by] ??= {});
    K[c.id] = g.turn;
  }
}

/** The report books a country reads: its own, its allies', and the player's where he is its ally. */
function booksOf(g: Game, nat: string): Record<number, number>[] {
  const K = g.intel.staffKnown, mine = g.intel.known;
  // (Asked once a month for each country, and again when a new book is opened or an alliance could have changed.)
  // (The player may walk out of his alliance, or join one, between two orders: whose friend he is stands in it too.)
  const me = g.human;
  const stamp = `${g.turn}:${K ? Object.keys(K).length : 0}:${mine ? 1 : 0}:${g.nations[nat]?.atWar.length ?? 0}:${me && me !== nat && allied(g, me, nat) ? 1 : 0}`;
  let per = BOOKS.get(g);
  if (!per) BOOKS.set(g, (per = new Map()));
  const had = per.get(nat);
  if (had && had.stamp === stamp) return had.books;
  const out: Record<number, number>[] = [];
  if (K) for (const by of Object.keys(K)) if (by === nat || allied(g, by, nat)) out.push(K[by]);
  if (me && me !== nat && allied(g, me, nat) && mine) out.push(mine);
  per.set(nat, { stamp, books: out });
  return out;
}
const BOOKS = new WeakMap<Game, Map<string, { stamp: string; books: Record<number, number>[] }>>();

const lastKnown = (books: Record<number, number>[], c: Corps): number | undefined => {
  let best: number | undefined;
  for (const K of books) { const t = K[c.id]; if (t !== undefined && (best === undefined || t > best)) best = t; }
  return best;
};

const levelOf = (g: Game, seen: number | undefined): { level: 'exact' | 'report' | 'none'; age: number } => {
  if (seen === undefined) return { level: 'none', age: -1 };
  const age = Math.max(0, g.turn - seen);
  return age <= INTEL.reports.fresh ? { level: 'exact', age } : age <= INTEL.reports.keep ? { level: 'report', age } : { level: 'none', age: -1 };
};

/** Whether a report last had in that month still tells anything: levelOf's level, 'none' or not. */
const isKnown = (g: Game, seen: number | undefined): boolean => {
  if (seen === undefined) return false;
  const age = Math.max(0, g.turn - seen);
  return age <= INTEL.reports.fresh || age <= INTEL.reports.keep;
};

/**
 * How well a computer staff knows a corps, and how old its report is: as intel.ts corpsKnown answers the player.
 * Everything is 'exact' with the switch off, with the fog lifted, and of its own side's corps.
 */
export function staffKnows(g: Game, nat: string, c: Corps): { level: 'exact' | 'report' | 'none'; age: number } {
  if (!underFog(g, nat) || allied(g, c.nat, nat)) return { level: 'exact', age: 0 };
  const k = levelOf(g, lastKnown(booksOf(g, nat), c));
  // (Radio silence, release 2, radiosilence.ts: a report of a quiet corps is worth nothing once it has gone off the air.)
  return k.level !== 'exact' && hushed(g, c, nat) ? { level: 'none', age: -1 } : k;
}

/** The provinces round a set of provinces that an agent's eyes or a camera cover: each one's own and those around it. */
function cover(g: Game, from: number[]): Set<number> {
  const out = new Set<number>(from);
  let ring = from;
  for (let d = 1; d <= INTEL.sight.full && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (!out.has(j)) { out.add(j); next.push(j); }
    ring = next;
  }
  return out;
}

/** The provinces where a country's own agents stand on foreign ground: its watchers and saboteurs on the player's (intel.foes). */
export function staffEyes(g: Game, nat: string): number[] {
  if (!staffFogOn(g)) return [];
  const out: number[] = [];
  for (const f of g.intel.foes ?? []) if ((f.nat === nat || allied(g, f.nat, nat)) && !out.includes(f.reg)) out.push(f.reg);
  return out;
}

/**
 * A staff's month opens: the corps its agents have in view and those its aircraft photographed are identified now,
 * as the player's are (intel.ts reconnoitre), and reports too old to be worth anything are thrown away.
 */
export function staffLooks(g: Game, nat: string): void {
  if (!underFog(g, nat)) return;
  const eyes = (g.intel.foes ?? []).filter((f) => f.nat === nat).map((f) => f.reg);
  for (const id of cover(g, [...eyes, ...photographedBy(g, nat)])) staffIdentified(g, g.regions[id].units, nat);
  const K = g.intel.staffKnown?.[nat];
  if (!K) return;
  const alive = new Set<number>();
  for (const c of g.corps) if (!c.dead) alive.add(c.id);
  for (const k of Object.keys(K)) if (!alive.has(+k) || g.turn - K[+k] > INTEL.reports.keep) delete K[+k];
}

// ---- What a staff reckons with ----------------------------------------------------------------------------

/** One staff's eye for one reading: what it sees, how it reads a band, and what it has worked out so far. */
export interface StaffEye {
  nat: string;
  /** What it sees of each province (intel.ts SIGHT). */
  sight: Uint8Array;
  /** Where in a band it reads an enemy's strength: 0 the low end, 1 the high end. */
  q: number;
  books: Record<number, number>[];
  typical: Map<string, number>;
  located: Map<string, number> | null;
  spread: Map<string, Map<number, number>>;
}

/** A staff's eye for this reading, or null where it reads the true map (the switch off, the player's country, the fog lifted). */
export function staffEye(g: Game, nat: string, character: StaffCharacter): StaffEye | null {
  if (!underFog(g, nat)) return null;
  const K = eyesNow !== null && eyesNow.g === g ? eyesNow : null, k = `${nat}|${character}`;
  if (!K) {
    // (Speed, 26 December 2026: in one look at the war, a picture or a page of the player's, a staff has the one eye. The
    // chief's list asked for a new one for every shore a landing can sail for, and PEACE for every price.)
    const L = lookAt(g);
    if (!L) return freshEye(g, nat, character);
    const eye = L.once(`staff eye ${k}`, () => freshEye(g, nat, character));
    if (EYES_CHECK) eyeChecked(g, eye, character);
    return eye;
  }
  let eye = K.eyes.get(k);
  if (!eye) K.eyes.set(k, (eye = freshEye(g, nat, character)));
  else if (EYES_CHECK) eyeChecked(g, eye, character);
  return eye;
}
const freshEye = (g: Game, nat: string, character: StaffCharacter): StaffEye =>
  ({ nat, sight: sightOf(g, nat), q: STAFF_FOG.reads[character] ?? 0.5, books: booksOf(g, nat), typical: new Map(), located: null, spread: new Map() });

/**
 * (Speed, the far map: the month's wait, 25 December 2026.) A staff's eyes kept between its own orders. An eye works
 * out what it sees, what its side has located and where it reckons the rest to stand once, and keeps that for as long
 * as it is used (`typical`, `located`, `spread`). But a staff weighing its landings (ai.ts hop, by staff.ts
 * holdsAshore) asked for a new eye for every force, harbour and shore it tried, and each walked the whole chart and
 * every corps again: a tenth of a late month's wait. Inside `staffEyesKept` the same staff of the same character is
 * handed the eye it had, with what that eye has worked out. The staff asks its questions inside and gives its orders
 * outside, and empties `eyes` with every order of its own (as navy.ts seaReadingKept has it), so no eye is read
 * across a move, a fight or a new report, and each answer is the one a new eye would give. Inside another it adds nothing.
 */
export interface EyesKept { g: Game | null; eyes: Map<string, StaffEye> }
let eyesNow: EyesKept | null = null;
export const eyesKept = (): EyesKept => ({ g: null, eyes: new Map() });
export function staffEyesKept<T>(g: Game, kept: EyesKept, f: () => T): T {
  if (eyesNow) return f();
  if (kept.g !== g) { kept.g = g; kept.eyes.clear(); }
  eyesNow = kept;
  try { return f(); } finally { eyesNow = null; }
}

// (TC_EYES_CHECK=1, in the environment or on globalThis, for the proof: every time a kept eye is handed out again it is
// laid beside a new one, in what it sees, the report books it reads, what its side has located and where it reckons
// the unseen divisions to stand, and the run stops on any difference. Nothing is asked with it off.)
const eyesCheckEnv = (globalThis as { TC_EYES_CHECK?: unknown }).TC_EYES_CHECK ?? (globalThis as { process?: { env?: Record<string, string | undefined> } }).process?.env?.TC_EYES_CHECK;
const EYES_CHECK = eyesCheckEnv !== undefined && !!eyesCheckEnv && eyesCheckEnv !== '0';
function eyeChecked(g: Game, eye: StaffEye, character: StaffCharacter): void {
  const now = freshEye(g, eye.nat, character);
  const bad = (what: string): never => { throw new Error(`TC_EYES_CHECK: the kept eye of ${eye.nat} differs from a new one in ${what} (turn ${g.turn})`); };
  if (now.q !== eye.q || now.sight.length !== eye.sight.length) bad('its reading');
  for (let i = 0; i < now.sight.length; i++) if (now.sight[i] !== eye.sight[i]) bad(`what it sees of province ${i}`);
  if (JSON.stringify(now.books) !== JSON.stringify(eye.books)) bad('its report books');
  const same = <K>(a: Map<K, number>, b: Map<K, number>): boolean => a.size === b.size && [...a].every(([k, v]) => b.get(k) === v);
  for (const [of, v] of eye.typical) if (typicalOf(g, now, of) !== v) bad(`the divisions to a corps of ${of}`);
  if (eye.located && !same(eye.located, locatedBy(g, now))) bad('what its side has located');
  for (const [of, m] of eye.spread) if (!same(m, unseenSpread(g, now, of))) bad(`where the unseen divisions of ${of} stand`);
}

/**
 * What a staff makes of one enemy corps or of a group it has only counted. `corps` with `mul` is a corps it has a
 * report of: its own figures, times `mul` for a report gone stale. With no corps it is so many divisions of that
 * country reckoned as infantry (genericDiv).
 */
export interface Reckoned { nat: string; corps: Corps | null; mul: number; divs: number; how: 'exact' | 'report' | 'estimate' | 'count'; /** How many corps the row stands for. */ n: number }

/** What one division of a country is taken to be worth where its corps is not identified, before its kind's figure and the ground (corpsBase for a division of infantry at the assumed order and experience). */
export function genericDiv(g: Game, nat: string): number {
  const A = STAFF_FOG.assume;
  return Math.sqrt(0.15 + 0.85 * A.org) * g.nations[nat].quality * (0.85 + 0.4 * A.xp) * techMul(g, nat, 'infantry');
}

/**
 * What a staff takes so many corps of a country to be worth where it has only their number, in the measure of a
 * division of infantry (to be multiplied by the kind's figure): the count times its guess of divisions to a corps.
 */
export const countWorth = (g: Game, eye: StaffEye, of: string, corps: number): number => corps * typicalOf(g, eye, of) * genericDiv(g, of);

/** Divisions to a corps of a country, as this staff would guess from a bare count: the mean of that country's corps its side has a report of, or failing those of its own. */
function typicalOf(g: Game, eye: StaffEye, of: string): number {
  let v = eye.typical.get(of);
  if (v !== undefined) return v;
  let sum = 0, n = 0, own = 0, m = 0;
  for (const c of g.corps) {
    if (c.dead || c.kind === 'fort' || c.reg < 0) continue;
    if (c.nat !== of && c.nat !== eye.nat) continue;
    if (c.nat === of && isKnown(g, lastKnown(eye.books, c))) { sum += c.divs * c.str; n++; }
    else if (c.nat === eye.nat) { own += c.divs * c.str; m++; }
  }
  v = n ? sum / n : m ? own / m : STAFF_FOG.typical;
  eye.typical.set(of, v);
  return v;
}

/**
 * The enemy corps a staff reckons with in one province, by the player's rules of sight: nothing where it sees
 * nothing; a flag and a count two provinces off; in full sight each corps it has a report of, and the staff's
 * estimate of the rest. A fortress garrison is known for what it is wherever it is seen: works stand where they
 * are built.
 */
export function reckonSeen(g: Game, eye: StaffEye, r: Region, want: (u: Corps) => boolean): Reckoned[] {
  const s = eye.sight[r.id];
  const out: Reckoned[] = [];
  if (s === SIGHT.none) return out;
  const rest = new Map<string, Corps[]>();
  // (Radio silence, release 2, radiosilence.ts: the quiet corps of the player's this staff has lost track of here.)
  const lost = g.intel.quiet ? lostTrack(g, eye.nat, r.units.filter(want), (c) => levelOf(g, lastKnown(eye.books, c)).level === 'exact') : null;
  for (const u of r.units) {
    if (u.dead || !want(u) || lost?.has(u)) continue;
    if (u.kind === 'fort') { out.push({ nat: u.nat, corps: u, mul: 1, divs: u.divs * u.str, how: 'exact', n: 1 }); continue; }
    const k = levelOf(g, lastKnown(eye.books, u));
    if (k.level === 'exact') { out.push({ nat: u.nat, corps: u, mul: 1, divs: u.divs * u.str, how: 'exact', n: 1 }); continue; }
    if (k.level === 'report') {
      const b = strengthBand(g, u, k.age);
      const str = b.lo + eye.q * (b.hi - b.lo);
      out.push({ nat: u.nat, corps: u, mul: u.str > 0 ? str / u.str : 1, divs: u.divs * str, how: 'report', n: 1 });
      continue;
    }
    const list = rest.get(u.nat);
    if (list) list.push(u); else rest.set(u.nat, [u]);
  }
  for (const [nat, list] of rest) {
    if (s === SIGHT.full) {
      const b = divisionsBand(g, r.id, nat, list);
      out.push({ nat, corps: null, mul: 1, divs: b.lo + eye.q * (b.hi - b.lo), how: 'estimate', n: list.length });
    } else {
      out.push({ nat, corps: null, mul: 1, divs: list.length * typicalOf(g, eye, nat), how: 'count', n: list.length });
    }
  }
  return out;
}

/** The divisions of every foreign country that this staff's side has in sight anywhere, as it reckons them. */
export function locatedBy(g: Game, eye: StaffEye): Map<string, number> {
  if (eye.located) return eye.located;
  const out = new Map<string, number>();
  const foreign = (u: Corps): boolean => !allied(g, u.nat, eye.nat);
  for (const r of g.regions) {
    if (!r.units.length || eye.sight[r.id] === SIGHT.none) continue;
    for (const x of reckonSeen(g, eye, r, foreign)) out.set(x.nat, (out.get(x.nat) ?? 0) + x.divs);
  }
  return (eye.located = out);
}

/** A foreign army's size as this staff knows it, in divisions: the player's own figure in its seat (intel.ts armyKnown). */
export function armyReckoned(g: Game, eye: StaffEye, of: string): number {
  const A = armyKnown(g, of, eye.nat);
  return A.few ? STAFF_FOG.few : A.divs;
}

/**
 * Where a staff reckons a country's divisions that it cannot see to be: the army as it knows it, less what its side
 * has in sight, spread over the ground that country holds out of its sight; thicker near that country's other
 * fronts and at its capital, thinner in a conquered country and thinnest in its possessions over the sea. By
 * province: so many divisions. Only public facts go into it: who holds what, whose country it is, who is at war
 * with whom, and the army's size as anyone may know it.
 */
export function unseenSpread(g: Game, eye: StaffEye, of: string): Map<number, number> {
  let out = eye.spread.get(of);
  if (out) return out;
  out = new Map<number, number>();
  eye.spread.set(of, out);
  const rest = armyReckoned(g, eye, of) - (locatedBy(g, eye).get(of) ?? 0);
  if (rest <= 0) return out;
  const U = STAFF_FOG.unseen;
  // Ground within `near` steps of a country at war with it: its fronts, whoever they face.
  const N = g.regions.length;
  const dist = new Int8Array(N).fill(-1);
  let ring: number[] = [];
  // (Whether a holder is at war with it is asked once a holder, not once a province.)
  const foe = new Map<string, boolean>();
  for (const r of g.regions) {
    if (!r.ctrl || r.ctrl === of) continue;
    let w = foe.get(r.ctrl);
    if (w === undefined) foe.set(r.ctrl, (w = atWar(g, r.ctrl, of)));
    if (w) { dist[r.id] = 0; ring.push(r.id); }
  }
  for (let d = 1; d <= U.near && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (dist[j] < 0) { dist[j] = d; next.push(j); }
    ring = next;
  }
  const cap = g.nations[of]?.capital ?? -1;
  let all = 0;
  const w: [number, number][] = [];
  for (const r of g.regions) {
    if (r.ctrl !== of || eye.sight[r.id] !== SIGHT.none) continue;
    const x = (r.overseas ? U.far : r.owner === of ? U.home : U.held) + (dist[r.id] > 0 ? U.front : 0) + (r.id === cap ? U.capital : 0);
    w.push([r.id, x]); all += x;
  }
  if (all > 0) for (const [id, x] of w) out.set(id, rest * x / all);
  return out;
}

/** The divisions of a country that this staff reckons to stand in one province it cannot see (unseenSpread). */
export const unseenAt = (g: Game, eye: StaffEye, of: string, region: number): number => unseenSpread(g, eye, of).get(region) ?? 0;
