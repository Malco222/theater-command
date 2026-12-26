// The harbour under a raid on a harbour (AIR-SCENE.md item 216; Brian, 24 November 2026: "i want every air battle
// playable"). Pearl Harbor and Midway have stages of their own (stages.ts). Every other harbour of the world is laid
// here, on the province's own coast as the campaign map draws it: the coast nearest the real naval port (the book,
// data/battle/air-harbours.json), a bay bitten into it with a headland either side, breakwaters across its mouth, a
// quay with sheds, piers and cranes along its back, the oil tanks to one side, and the warships of the fleets that lie
// there at their moorings: the big ships at anchor in the middle, the destroyers nested, the rest along the piers.
//
// The campaign's coast is drawn with a point every ten kilometres or so, so at the scale of a bombing run it is a
// straight line: the bay is made up, the same each time for the same province, and no real harbour's plan is claimed.
//
// The board's target is the middle of the anchorage. Only what is drawn hangs on any of this: the airfields' bearings,
// the counts and the sinkings are the campaign's as before (ruling 217).

import book from '../../../data/battle/air-harbours.json';
import mapData from '../../generated/campaign-map.json';
import { AIR } from '../../campaign/air';
import type { Game, ShipClass } from '../../campaign/types';
import { WORLD_MAP } from '../../campaign/world';
import { hashString } from '../../core/rng';
import { SKY } from './book';
import type { AirGround } from './ground';

type Pt = [number, number];
const PORTS = book.ports as unknown as Record<string, [string, number, number]>;
/** Metres to one unit of the campaign map. */
const UNIT = AIR.kmPerUnit * 1000;

/**
 * What the harbour adds to the ticket, in board metres (x east, y north; the raid comes on from y = 0). The 3D game
 * builds it as it builds the works of a stage (AAirStage::BuildWorks), so the rows are a stage file's own rows.
 */
export interface HarbourPlace {
  /** The port's own name, where the book has one ('Wilhelmshaven'). */
  port: string | null;
  /** The quay's front, from end to end: the town lies behind it. */
  quay: [Pt, Pt];
  /** The bay's outline, from headland to headland (its first and last points lie on the open coast). */
  shore: Pt[];
  /** [x, y, ground, length, width, height, the length's compass heading in degrees on the board, kind], KIND below. */
  yard: number[][];
  /** The oil tanks: [x, y, ground, radius, height]. */
  tanks: number[][];
}

/** The kinds of a row of 'yard': 0 to 4 are a stage file's (tools/stages/yard.py), 5 to 7 are the harbours' own. */
export const KIND = { shed: 0, dock: 1, apron: 2, pier: 4, mole: 5, crane: 6, light: 7 } as const;

/** A place to moor: where, which way she lies, how open to a torpedo, how long a ship it takes, and how many side by side. */
interface Mooring { at: Pt; face: number; open: number; long: number; nest: number }

/** A harbour found and laid for one raid. */
export interface Harbour {
  place: HarbourPlace;
  moorings: Mooring[];
  /** Where the target, the middle of the anchorage, lies on the campaign map. */
  map: Pt;
  /** The campaign map's point (x, y) on the board, with the harbour under the target. */
  at: (x: number, y: number) => Pt;
  /** The board's land with the bay bitten into it. */
  carve: (land: Pt[][]) => Pt[][];
}

/** The height the drawn land stands at over the sea, in metres (AirGround::BoardLand::LandHigh in the 3D game). */
const LAND = 2, PAD = 2.6, FRONT = 2.7;
/** Overall length and beam, in metres, that a mooring has to hold. */
const LONG: Record<ShipClass, number> = { cv: 270, bb: 260, ca: 200, dd: 120, ss: 95 };
const BEAM: Record<ShipClass, number> = { cv: 40, bb: 36, ca: 24, dd: 14, ss: 9 };

const dist = (a: Pt, b: Pt): number => Math.hypot(a[0] - b[0], a[1] - b[1]);
const lerp = (a: Pt, b: Pt, t: number): Pt => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
const round1 = (v: number): number => Math.round(v * 10) / 10;

function awayFrom(p: Pt, a: Pt, b: Pt): number {
  const vx = b[0] - a[0], vy = b[1] - a[1], L = vx * vx + vy * vy;
  const t = L > 0 ? Math.max(0, Math.min(1, ((p[0] - a[0]) * vx + (p[1] - a[1]) * vy) / L)) : 0;
  return Math.hypot(p[0] - a[0] - t * vx, p[1] - a[1] - t * vy);
}

/** Whether a point is on the land: inside an odd number of the rings (a lake is a ring inside its land's). */
function onLand(rings: Pt[][], p: Pt): boolean {
  let on = false;
  for (const r of rings) {
    for (let i = 0, j = r.length - 1; i < r.length; j = i++) {
      if ((r[i][1] > p[1]) !== (r[j][1] > p[1]) && p[0] < ((r[j][0] - r[i][0]) * (p[1] - r[i][1])) / (r[j][1] - r[i][1]) + r[i][0]) on = !on;
    }
  }
  return on;
}

/** A stretch of coast inside a circle: the ring, the points where it comes in and goes out, and what it drops between them. */
interface Bite { ring: number; seg: number; mid: Pt; from: Pt; to: Pt; first: number; dropped: number; seaward: Pt }

/**
 * The coast inside the circle of radius R round p, a point of ring r's segment i: where the ring enters and leaves the
 * circle, and which side is the sea. Null where any other coast lies in the circle too, or the ring never leaves it.
 */
function biteOf(rings: Pt[][], r: number, i: number, p: Pt, R: number): Bite | null {
  const ring = rings[r], n = ring.length;
  const leaves = (step: 1 | -1): { at: Pt; seg: number; passed: number } | null => {
    let last: Pt = p;
    for (let k = 0; k < n; k++) {
      const v = step > 0 ? (i + 1 + k) % n : (i - k + n) % n;
      const q = ring[v];
      if (dist(q, p) > R) {
        let lo = 0, hi = 1;
        for (let z = 0; z < 40; z++) { const m = (lo + hi) / 2; if (dist(lerp(last, q, m), p) > R) hi = m; else lo = m; }
        return { at: lerp(last, q, lo), seg: step > 0 ? (v - 1 + n) % n : v, passed: k };
      }
      last = q;
    }
    return null;
  };
  const out = leaves(1), back = leaves(-1);
  if (!out || !back) return null;
  // The segments the stretch itself runs along, from the one it comes in on to the one it goes out on.
  const mine = new Set<number>();
  for (let k = back.seg; ; k = (k + 1) % n) { mine.add(k); if (k === out.seg) break; }
  for (let q = 0; q < rings.length; q++) {
    const m = rings[q].length;
    for (let k = 0; k < m; k++) if (!(q === r && mine.has(k)) && awayFrom(p, rings[q][k], rings[q][(k + 1) % m]) < R) return null;
  }
  const L = dist(back.at, out.at) || 1, side: Pt = [-(out.at[1] - back.at[1]) / L, (out.at[0] - back.at[0]) / L], mid = lerp(back.at, out.at, 0.5);
  const left = onLand(rings, [mid[0] + side[0] * R * 1.05, mid[1] + side[1] * R * 1.05]);
  const right = onLand(rings, [mid[0] - side[0] * R * 1.05, mid[1] - side[1] * R * 1.05]);
  if (left === right) return null;
  return { ring: r, seg: i, mid: p, from: back.at, to: out.at, first: (back.seg + 1) % n, dropped: back.passed + out.passed, seaward: left ? [-side[0], -side[1]] : side };
}

/** The land's rings near a map point, in metres east and north of it. */
function ringsBy(g: Game, x0: number, y0: number, reach: number): Pt[][] {
  const maps = [mapData as unknown as { land: Pt[][][] }, ...(g.flags.world === 1 ? [WORLD_MAP as unknown as { land: Pt[][][] }] : [])];
  const out: Pt[][] = [];
  for (const m of maps) for (const poly of m.land) for (const ring of poly) {
    let west = Infinity, east = -Infinity, south = Infinity, north = -Infinity;
    const pts = ring.map(([x, y]): Pt => {
      const p: Pt = [(x - x0) * UNIT, -(y - y0) * UNIT];
      west = Math.min(west, p[0]); east = Math.max(east, p[0]); south = Math.min(south, p[1]); north = Math.max(north, p[1]);
      return p;
    });
    if (!(west < reach && east > -reach && south < reach && north > -reach)) continue;
    if (pts.length > 1 && dist(pts[0], pts[pts.length - 1]) < 1) pts.pop();
    if (pts.length > 2) out.push(pts);
  }
  return out;
}

const KX = Math.cos((50 * Math.PI) / 180);
/** Where a place on the earth lies on the campaign map (sky.ts latLonOf, the other way), on the side of the world its province is on. */
function mapPoint(lat: number, lon: number, near: number): Pt {
  const at = (l: number): number => (l + 11) * KX * 40;
  const x = [at(lon - 360), at(lon), at(lon + 360)].sort((a, b) => Math.abs(a - near) - Math.abs(b - near))[0];
  return [x, (71.4 - lat) * 40];
}

interface Site { middle: Pt; bite: Bite; scale: number }

/** How far from the port's own place its harbour may be laid, for a straight enough piece of coast with open sea before it. */
const STRAY = 14_000;
/** The circle the bay is cut in, at scale 1, and the least of straight coast across it. */
const CIRCLE = 3_300, ACROSS = 2_420;

/** The coast for a bay of this scale nearest to the point (0, 0) of the rings' frame; null where none fits (a port up a narrow river). */
function siteOf(rings: Pt[][], want: number): Site | null {
  const spots: { d: number; r: number; i: number; p: Pt }[] = [];
  rings.forEach((ring, r) => {
    for (let i = 0; i < ring.length; i++) {
      const a = ring[i], b = ring[(i + 1) % ring.length];
      if (awayFrom([0, 0], a, b) > 220_000) continue;
      const n = Math.max(1, Math.ceil(dist(a, b) / 750));
      for (let k = 0; k < n; k++) { const p = lerp(a, b, (k + 0.5) / n); spots.push({ d: Math.hypot(p[0], p[1]), r, i, p }); }
    }
  });
  if (!spots.length) return null;
  spots.sort((a, b) => a.d - b.d);
  const open = (b: Bite, s: number): boolean => {
    const mid = lerp(b.from, b.to, 0.5), across: Pt = [b.seaward[1], -b.seaward[0]];
    for (const v of [1_500 * s, 3_000 * s, 5_500]) for (const u of [-1_600 * s, 0, 1_600 * s]) {
      if (onLand(rings, [mid[0] + b.seaward[0] * v + across[0] * u, mid[1] + b.seaward[1] * v + across[1] * u])) return false;
    }
    return true;
  };
  const near = spots.filter((q) => q.d < spots[0].d + STRAY);
  for (const shrink of [1, 0.85, 0.7]) {
    const scale = want * shrink;
    if (scale < 0.5) break;
    for (const q of near) {
      const bite = biteOf(rings, q.r, q.i, q.p, CIRCLE * scale);
      if (!bite || dist(bite.from, bite.to) < 2 * ACROSS * scale || !open(bite, scale)) continue;
      return { middle: lerp(bite.from, bite.to, 0.5), bite, scale };
    }
  }
  return null;
}

/** The bay's outline at scale 1 and in kilometres, u along the coast and v out to sea, between the ends of the cut coast. */
const WEST: Pt[] = [[-2.32, 0.03], [-2.08, 0.2], [-1.82, 0.13], [-1.66, -0.22], [-1.76, -0.62], [-1.6, -0.98], [-1.3, -1.2]];
const QUAY = -1.25;
const EAST: Pt[] = [[1.3, -1.18], [1.62, -0.92], [1.74, -0.5], [1.6, -0.12], [1.84, 0.17], [2.1, 0.22], [2.32, 0.03]];
/** Where the board's target lies: the middle of the anchorage. */
const AIM = -0.28;

/** A smooth line through the points (Catmull and Rom's), a point about every 'step' of a kilometre. */
function smooth(pts: Pt[], step: number): Pt[] {
  const out: Pt[] = [];
  for (let k = 0; k + 1 < pts.length; k++) {
    const p0 = pts[Math.max(0, k - 1)], p1 = pts[k], p2 = pts[k + 1], p3 = pts[Math.min(pts.length - 1, k + 2)];
    const n = Math.max(1, Math.round(dist(p1, p2) / step));
    for (let i = 0; i < n; i++) {
      const t = i / n, t2 = t * t, t3 = t2 * t;
      const c = (j: 0 | 1): number => 0.5 * (2 * p1[j] + (p2[j] - p0[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2 + (3 * p1[j] - p0[j] - 3 * p2[j] + p3[j]) * t3);
      out.push([c(0), c(1)]);
    }
  }
  out.push(pts[pts.length - 1]);
  return out;
}

/**
 * The harbour of a province for a raid: found on its coast, turned as the board is turned, with moorings for the ships
 * that lie there. 'turn' is the board's own turn (airTicket's). Null for a province with no coast a harbour fits on.
 */
export function harbourFor(g: Game, target: number, ships: Record<ShipClass, number>, turn: number): Harbour | null {
  const region = g.regions[target];
  if (!region) return null;
  const known = PORTS[region.name] ?? null;
  const [px, py] = known ? mapPoint(known[1], known[2], region.x) : [region.x, region.y];
  const rings = ringsBy(g, px, py, 240_000);
  const count = ships.bb + ships.cv + ships.ca + ships.dd + ships.ss;
  // (big ships take the room: a battleship swings where four destroyers nest)
  const big = 2 * (ships.bb + ships.cv) + 1.3 * ships.ca + 0.45 * (ships.dd + ships.ss);
  const site = siteOf(rings, Math.max(0.78, Math.min(1.75, Math.sqrt(big / 17))));
  if (!site) return null;
  const s = site.scale, km = 1000 * s;
  // (the same harbour every time it is raided, whatever lies in it)
  const dice = ((): (() => number) => { let k = 0; return () => { const h = Math.imul(hashString(`harbour:${region.name}:${k++}`) ^ 0x9e3779b9, 0x85ebca6b) >>> 0; return ((h ^ (h >>> 15)) >>> 0) / 4294967296; }; })();
  const out = site.bite.seaward, along: Pt = [out[1], -out[0]];
  const cos = Math.cos(turn), sin = Math.sin(turn);
  const spin = ([x, y]: Pt): Pt => [x * cos - y * sin, x * sin + y * cos];
  // The board's target, in the rings' frame.
  const heart: Pt = [site.middle[0] + out[0] * AIM * km, site.middle[1] + out[1] * AIM * km];
  const board = (p: Pt): Pt => { const [x, y] = spin([p[0] - heart[0], p[1] - heart[1]]); return [SKY.target.x + x, SKY.target.y + y]; };
  const at = (x: number, y: number): Pt => board([(x - px) * UNIT, -(y - py) * UNIT]);
  /** A point of the harbour, in kilometres at scale 1 (u along the coast, v out to sea), on the board. */
  const lay = (u: number, v: number): Pt => { const a = u * km, b = v * km; return board([site.middle[0] + along[0] * a + out[0] * b, site.middle[1] + along[1] * a + out[1] * b]); };
  const U = spin(along), V = spin(out);
  /** The way a ship faces, as the pieces carry it: radians round from north, eastward; and the same as a compass heading. */
  const faceOf = (w: Pt): number => Math.atan2(w[0], w[1]);
  const heading = (w: Pt): number => round1(((faceOf(w) * 180) / Math.PI + 360) % 360);
  // Each harbour's own shape: how wide and how deep its bay is, which side is which, where its quay lies and how far it is askew.
  const flip = dice() < 0.5 ? -1 : 1, wide = 0.9 + 0.12 * dice(), deep = 0.86 + 0.32 * dice();
  const half = 0.84 + 0.26 * dice(), quayU = (1.12 - half) * (dice() - 0.5) * 1.3, quayV = QUAY * deep, askew = ((dice() - 0.5) * 18 * Math.PI) / 180;
  const ca = Math.cos(askew), sa = Math.sin(askew);
  /** A point by the quay: along it from its middle, and out from it over the water, in kilometres at scale 1. */
  const by = (a: number, b: number): Pt => [quayU + a * ca - b * sa, quayV + a * sa + b * ca];
  const front: Pt = [U[0] * ca + V[0] * sa, U[1] * ca + V[1] * sa], ahead: Pt = [V[0] * ca - U[0] * sa, V[1] * ca - U[1] * sa];
  const alongShore = heading(front), toSea = heading(ahead);
  const yard: number[][] = [], tanks: number[][] = [];
  const row = ([u, v]: Pt, ground: number, long: number, across: number, high: number, turned: number, kind: number): void => {
    const [x, y] = lay(u, v);
    yard.push([round1(x), round1(y), ground, round1(long), round1(across), round1(high), turned, kind]);
  };

  // The shore: the headlands and the bay's sides as the sea wore them, the quay a straight wall.
  const worn = (pts: Pt[], end: boolean): Pt[] => {
    const bent = pts.map(([u, v], k): Pt => (k === (end ? pts.length - 1 : 0) ? [u, v] : [u * wide + (dice() - 0.5) * 0.18, (v < 0 ? v * deep : v) + (dice() - 0.5) * 0.12]));
    return smooth(bent, 0.11).map(([u, v]): Pt => [u + (dice() - 0.5) * 0.03, v + (dice() - 0.5) * 0.03]);
  };
  const side = (pts: Pt[]): Pt[] => (flip > 0 ? pts : pts.map(([u, v]): Pt => [-u, v]).reverse());
  const shore = [...worn(side(flip > 0 ? WEST : EAST), false), by(-half, 0), by(half, 0), ...worn(side(flip > 0 ? EAST : WEST), true)].map(([u, v]) => lay(u, v));

  // The quay and what stands on it: sheds in two rows, cranes at its edge, and a big port's dry dock.
  const m = (metres: number): number => metres / km;
  row(by(0, -m(22)), FRONT, 2 * half * km, 46, 0.3, alongShore, KIND.apron);
  const sheds = Math.max(3, Math.round((2 * half * km) / 190));
  for (let k = 0; k < sheds; k++) {
    const a = -half + (2 * half * (k + 0.5)) / sheds;
    if (dice() < 0.86) row(by(a + m(20 * (dice() - 0.5)), -m(74 + 6 * dice())), PAD, 96 + 44 * dice(), 26 + 8 * dice(), 9 + 5 * dice(), alongShore, KIND.shed);
    if (dice() < 0.5) row(by(a, -m(142)), PAD, 60 + 50 * dice(), 24 + 14 * dice(), 8 + 8 * dice(), alongShore, KIND.shed);
    if (dice() < 0.8) row(by(a + m(60), -m(12)), 3, 14, 14, 26 + 8 * dice(), alongShore, KIND.crane);
  }
  if (s >= 0.95) row(by(-flip * (half - m(60)), -m(160)), PAD, 270, 52, 1, toSea, KIND.dock);

  // The piers, out from the quay, with a shed down the middle and a crane at the end, and a berth along either side.
  const moorings: Mooring[] = [];
  const piers = Math.max(2, Math.min(5, Math.round(3.4 * s * half)));
  for (let k = 0; k < piers; k++) {
    const a = -half * 0.82 + (2 * half * 0.82 * k) / (piers - 1) + m(60 * (dice() - 0.5)), long = Math.round(290 + 120 * dice()), across = 40 + Math.round(8 * dice());
    row(by(a, m(long / 2 - 4)), 0, long, across, 3, toSea, KIND.pier);
    row(by(a, m(long * 0.52)), 2.7, long * 0.55, 15, 8, toSea, KIND.shed);
    row(by(a + (dice() < 0.5 ? -1 : 1) * m(12.5), m(long * 0.9)), 3, 12, 12, 26, toSea, KIND.crane);
    for (const w of [-1, 1]) moorings.push({ at: lay(...by(a + w * m(across / 2 + 3 + BEAM.ca / 2), m(long * 0.58))), face: faceOf(dice() < 0.7 ? ahead : [-ahead[0], -ahead[1]]), open: 0.35, long: 205, nest: 1 });
  }

  // The oil tanks, on the shore to one side of the town.
  const farm = Math.round(4 + 6 * Math.min(1.3, s) * dice() + (count > 15 ? 4 : 0));
  for (let k = 0; k < farm; k++) {
    const [x, y] = lay(flip * 1.62 * wide + flip * m(75 * (k % 3) + 12 * dice()), -1.2 * deep - m(75 * Math.floor(k / 3) + 12 * dice()));
    tanks.push([round1(x), round1(y), LAND, round1(15 + 8 * dice()), round1(9 + 4 * dice())]);
  }

  // The breakwaters across the mouth, each of a few straight lengths bent inward, a light on its end.
  const gap = 0.06 * dice(), swell = 0.8 + 0.4 * dice();
  const moles: Pt[][] = [[[-1.92, 0.1], [-1.45, 0.41], [-0.85, 0.56], [-0.3, 0.55]], [[1.95, 0.1], [1.5, 0.36], [0.9, 0.46], [0.28 + gap, 0.42]]];
  for (const mole of moles) {
    const line = mole.map(([u, v]): Pt => [flip * u * (Math.abs(u) > 1.9 ? wide : 1), v * swell]);
    for (let k = 0; k + 1 < line.length; k++) {
      const a = line[k], b = line[k + 1], w: Pt = [U[0] * (b[0] - a[0]) + V[0] * (b[1] - a[1]), U[1] * (b[0] - a[0]) + V[1] * (b[1] - a[1])];
      row([(a[0] + b[0]) / 2, (a[1] + b[1]) / 2], 0, dist(a, b) * km + 10, 12, 4.5, heading(w), KIND.mole);
    }
    row(line[line.length - 1], 4.5, 7, 7, 14, alongShore, KIND.light);
  }

  // The anchorage: rows of berths along the bay, nearest the middle first, the ships all swung the one way.
  const swing = ((dice() - 0.5) * 24 * Math.PI) / 180 + (dice() < 0.5 ? 0 : Math.PI);
  const lies = faceOf([U[0] * Math.cos(swing) - U[1] * Math.sin(swing), U[0] * Math.sin(swing) + U[1] * Math.cos(swing)]);
  const berths: { m: Mooring; far: number }[] = [];
  const reach = 1.4 * wide, low = -0.72 * deep, high = 0.2, du = m(430), dv = m(300);
  const cols = Math.max(1, Math.floor((2 * reach) / du) + 1), rows = Math.max(1, Math.floor((high - low) / dv) + 1);
  for (let j = 0; j < rows; j++) for (let i = 0; i < cols; i++) {
    const u = (i - (cols - 1) / 2 + (j % 2 ? 0.25 : -0.25)) * du, v = (low + high) / 2 + (j - (rows - 1) / 2) * dv;
    if (Math.abs(u) > reach) continue;
    berths.push({ m: { at: lay(u + m(40 * (dice() - 0.5)), v + m(40 * (dice() - 0.5))), face: lies + (dice() - 0.5) * 0.07, open: 0.9, long: 290, nest: 4 }, far: Math.hypot(u * 0.8, v - (low + high) / 2) });
  }
  // (more ships than the bay holds lie in rows off the breakwaters)
  for (let j = 0; j < 12; j++) for (let i = 0; i < 7; i++) {
    berths.push({ m: { at: lay((i - 3) * du * 1.05, 0.95 + j * dv * 1.1), face: lies, open: 1, long: 290, nest: 4 }, far: 10 + j + Math.abs(i - 3) * 0.1 });
  }
  berths.sort((a, b) => a.far - b.far);
  moorings.push(...berths.map((b) => b.m));

  const r1 = ([x, y]: Pt): Pt => [round1(x), round1(y)];
  const carve = (land: Pt[][]): Pt[][] => {
    // (the same stretch of coast on the board's rings, which keep every point of it: groundOf's 'whole')
    const c = board(site.bite.mid), rings = land.map((q) => (q.length > 1 && dist(q[0], q[q.length - 1]) < 1 ? q.slice(0, -1) : q));
    let ring = -1, seg = -1, d = 50;
    rings.forEach((q, r) => q.forEach((a, i) => { const e = awayFrom(c, a, q[(i + 1) % q.length]); if (e < d) { d = e; ring = r; seg = i; } }));
    const bite = ring < 0 ? null : biteOf(rings, ring, seg, c, CIRCLE * s);
    if (!bite) return land;
    const q = rings[ring], kept: Pt[] = [];
    for (let k = 0; k < q.length - bite.dropped; k++) kept.push(q[(bite.first + bite.dropped + k) % q.length]);
    const forward = dist(bite.from, shore[0]) <= dist(bite.to, shore[0]);
    rings[ring] = [...kept, bite.from, ...(forward ? shore : [...shore].reverse()), bite.to].map(r1);
    return rings;
  };
  return { place: { port: known?.[0] ?? null, quay: [r1(lay(...by(-half, 0))), r1(lay(...by(half, 0)))], shore: shore.map(r1), yard, tanks }, moorings, map: [px + heart[0] / UNIT, py - heart[1] / UNIT], at, carve };
}

/** A ship at a mooring of the harbour. */
export interface Moored { x: number; y: number; face: number; open: number }

/**
 * The moorings of a harbour's ships, in the order they are given: the carriers, battleships and cruisers at anchor from
 * the middle of the bay outward, the destroyers four to a buoy, the submarines and what is left of the small ships along
 * the piers first.
 */
export function moorAll(h: Harbour, ships: readonly ShipClass[]): Moored[] {
  const out: Moored[] = new Array(ships.length), left = h.moorings.map((m) => ({ m, n: 0, cls: null as ShipClass | null }));
  const put = (k: number, slot: (typeof left)[number], c: ShipClass): void => {
    // (side by side: each next one outboard of the last, on alternate sides at a buoy, outward from a pier)
    const at = slot.m.nest > 1 ? (slot.n % 2 ? 1 : -1) * Math.ceil(slot.n / 2) : 0, step = (BEAM[c] + 3.5) * at;
    out[k] = { x: round1(slot.m.at[0] + Math.cos(slot.m.face) * step), y: round1(slot.m.at[1] - Math.sin(slot.m.face) * step), face: slot.m.face, open: slot.m.nest > 1 && slot.n > 0 ? 0.4 : slot.m.open };
    slot.n++;
    slot.cls = c;
  };
  const order: ShipClass[] = ['cv', 'bb', 'ca', 'ss', 'dd'];
  for (const c of order) {
    let piers = 0;
    ships.forEach((q, k) => {
      if (q !== c) return;
      const small = c === 'dd' || c === 'ss';
      const pier = (x: (typeof left)[number]): boolean => x.m.nest === 1 && x.n === 0 && x.m.long >= LONG[c];
      // Every third cruiser lies at a pier, and the first submarines and destroyers do.
      let slot = (small && piers < 4) || (c === 'ca' && k % 3 === 1) ? left.find(pier) : undefined;
      if (slot) piers++;
      if (!slot && small) slot = left.find((x) => x.m.nest > 1 && x.cls === c && x.n < x.m.nest);
      if (!slot) slot = left.find((x) => x.m.nest > 1 && x.n === 0) ?? left[left.length - 1];
      put(k, slot, c);
    });
  }
  return out;
}

/** How far round the target the coast is kept point for point, so that the bay is cut where it was found (groundOf's 'whole'). */
export const NEAR = 14_000;

/** The ground under the raid with the harbour's bay bitten into its coast. */
export const withBay = (ground: AirGround, h: Harbour): AirGround => ({ ...ground, land: h.carve(ground.land) });
