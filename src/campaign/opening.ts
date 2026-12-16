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

import type { Game } from './types';
import { allied, atWar, bloc, fieldArmy, homeLost } from './game';
import { SIGHT } from './intel';
import { characterOf } from './staff';
import { armyReckoned, reckonSeen, staffEye, unseenSpread, type StaffEye } from './staffknows';

/** Ground this many provinces or fewer from the watcher's own counts as facing the watcher, unless another enemy of the target's stands nearer to it. */
export const HERE = 2;
/** An army stands against a country where it is this many provinces or fewer from ground that country holds. */
export const AGAINST = 2;
/** Months within which a battle between two countries still counts as fighting: after that the front is only watched. */
export const LATELY = 2;
/** What an army merely watching a quiet front counts for beside one that is fighting on it. */
export const WATCHING = 0.5;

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

/** The reading behind tiedDown, with its parts: for a headline's words, a staff's choice and the tests. */
export function tiedRead(g: Game, watcher: string, target: string): Tied {
  const out: Tied = { army: 0, here: 0, away: 0, against: {}, tied: 0 };
  const T = g.nations[target];
  if (!T?.alive || !g.nations[watcher]?.alive || watcher === target) return out;
  const eye = staffEye(g, watcher, characterOf(g, watcher));
  out.army = eye ? armyReckoned(g, eye, target) : fieldArmy(g, target);
  if (!(out.army > 0)) return out;
  const divs = divsBy(g, eye, target);
  const own = rings(g, g.regions.filter((r) => r.ctrl === watcher).map((r) => r.id), HERE);
  // Whoever else the target is at war with, and how near each province is to that country's ground.
  const others = T.atWar.filter((e) => e !== watcher && g.nations[e]?.alive);
  const near = others.map((e) => rings(g, g.regions.filter((r) => r.ctrl === e).map((r) => r.id), AGAINST));
  const busy = others.map((e) => (g.turn - (T.lastFight?.[e] ?? -99) <= LATELY ? 1 : WATCHING));
  for (let id = 0; id < divs.length; id++) {
    const d = divs[id];
    if (!(d > 0)) continue;
    // The nearest of its other enemies claims it; the watcher's own ground does where that is as near or nearer.
    let best = -1;
    for (let k = 0; k < others.length; k++) if (near[k][id] >= 0 && (best < 0 || near[k][id] < near[best][id])) best = k;
    if (own[id] >= 0 && (best < 0 || own[id] <= near[best][id])) { out.here += d; continue; }
    if (best < 0) continue;
    const v = d * busy[best];
    out.away += v;
    out.against[others[best]] = (out.against[others[best]] ?? 0) + v;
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
    const need = Math.max(0, Math.min(1, homeLost(g, f) * 2));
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
