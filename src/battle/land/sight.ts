// Line of sight (release 2; the land playtest's AI-6 and GROUND-1, 15 December 2026: "the rules have no line of sight";
// LandBattle.sight, LAND.los). What one block can see of another across the field: the hedges the 3D game hands over,
// woods, houses and the rise of the ground between. Pure: the field, the hedge lines and the two blocks as they stand;
// no dice, nothing of the card. The battle asks it once a second for each pair and keeps the answer (sim.ts canSee).

import { ahead } from '../core/geometry';
import { GROUNDS, type Ground, type LandField } from './field';
import { LAND } from './rules';

/** What the line needs of a block: where it stands, which way it faces, its ground's width and depth. */
export interface Body { x: number; y: number; face: number; w: number; d: number }

/** A hedge line as the 3D game hands it over (sim.ts Hedge). */
interface Line { kind: string; points: [number, number][] }

const WOODS = GROUNDS.indexOf('woods'), WORKS = GROUNDS.indexOf('works'), BUNKER = GROUNDS.indexOf('bunker');
const BUILT = [GROUNDS.indexOf('buildings'), GROUNDS.indexOf('industry')], HALF = GROUNDS.indexOf('suburb');
const WET = [GROUNDS.indexOf('water'), GROUNDS.indexOf('blown'), GROUNDS.indexOf('bridge')];
/** The hedge kinds the 3D game names (LandBattleLive.cpp's KindWord), in the order kept here; any other is a hedgerow. */
const KINDS = ['hedgerow', 'bank', 'garden', 'wall'];
/** How far the ground must rise over a man's own line to stand in it (Sightlines.stopped), metres: less is a fold he looks over. */
const CREST = 0.3;
/** Metres a square of the hedge index. */
const SQ = 25;

/** How far a block's own ground runs from its middle along a unit way (dx, dy): to the edge of its box that way. */
export function edgeAlong(b: Body, dx: number, dy: number): number {
  const [fx, fy] = ahead(b.face), [rx, ry] = ahead(b.face + Math.PI / 2);
  const across = Math.abs(dx * rx + dy * ry), deep = Math.abs(dx * fx + dy * fy);
  return Math.min(across > 1e-9 ? b.w / 2 / across : Infinity, deep > 1e-9 ? b.d / 2 / deep : Infinity);
}

/** How far a block's own ground spreads either side of its middle across a unit way (dx, dy): its box seen that way. */
export function spreadAcross(b: Body, dx: number, dy: number): number {
  const [fx, fy] = ahead(b.face), [rx, ry] = ahead(b.face + Math.PI / 2);
  return (b.w / 2) * Math.abs(dx * rx + dy * ry) + (b.d / 2) * Math.abs(dx * fx + dy * fy);
}

export class Sightlines {
  /** Each cell's height as the 3D game draws it: the rules' own, a river's bed raised to 2 m under its lowest bank. */
  readonly drawn: Float64Array;
  private readonly segs: Float64Array;
  private readonly kinds: Uint8Array;
  private readonly start: Int32Array;
  private readonly list: Int32Array;
  private readonly stamp: Int32Array;
  private mark = 0;
  private readonly sc: number;
  private readonly sr: number;

  constructor(private readonly f: LandField, hedges: readonly Line[]) {
    this.drawn = riverBeds(f);
    // The hedge index: each run of a line in every square its box covers.
    const segs: number[] = [], kinds: number[] = [];
    for (const h of hedges) {
      const k = Math.max(0, KINDS.indexOf(h.kind));
      for (let i = 1; i < h.points.length; i++) {
        const [ax, ay] = h.points[i - 1], [bx, by] = h.points[i];
        segs.push(ax, ay, bx, by); kinds.push(k);
      }
    }
    this.segs = Float64Array.from(segs); this.kinds = Uint8Array.from(kinds);
    this.sc = Math.max(1, Math.ceil(f.w / SQ)); this.sr = Math.max(1, Math.ceil(f.h / SQ));
    const n = this.sc * this.sr, count = new Int32Array(n + 1);
    const each = (s: number, fn: (q: number) => void): void => {
      const ax = this.segs[4 * s], ay = this.segs[4 * s + 1], bx = this.segs[4 * s + 2], by = this.segs[4 * s + 3];
      const c0 = this.col(Math.min(ax, bx)), c1 = this.col(Math.max(ax, bx)), r0 = this.row(Math.min(ay, by)), r1 = this.row(Math.max(ay, by));
      for (let r = r0; r <= r1; r++) for (let c = c0; c <= c1; c++) fn(r * this.sc + c);
    };
    const m = kinds.length;
    for (let s = 0; s < m; s++) each(s, (q) => { count[q + 1]++; });
    for (let q = 0; q < n; q++) count[q + 1] += count[q];
    this.start = count;
    const list = new Int32Array(count[n]), fill = count.slice(0, n);
    for (let s = 0; s < m; s++) each(s, (q) => { list[fill[q]++] = s; });
    this.list = list;
    this.stamp = new Int32Array(m);
  }

  private col(x: number): number { return Math.min(this.sc - 1, Math.max(0, Math.floor(x / SQ))); }
  private row(y: number): number { return Math.min(this.sr - 1, Math.max(0, Math.floor(y / SQ))); }

  /** The drawn height of the cell under a point (the rules' heightAt, the river's bed mended). */
  heightAt(x: number, y: number): number {
    const f = this.f, c = Math.min(f.cols - 1, Math.max(0, Math.floor(x / f.cell))), r = Math.min(f.rows - 1, Math.max(0, Math.floor(y / f.cell)));
    return this.drawn[r * f.cols + c];
  }

  /** The drawn ground's height at a point, between the cells' middles (so an even slope is a slope, not steps). */
  groundAt(x: number, y: number): number {
    const f = this.f, gx = x / f.cell - 0.5, gy = y / f.cell - 0.5;
    const c0 = Math.min(f.cols - 1, Math.max(0, Math.floor(gx))), r0 = Math.min(f.rows - 1, Math.max(0, Math.floor(gy)));
    const c1 = Math.min(f.cols - 1, c0 + 1), r1 = Math.min(f.rows - 1, r0 + 1);
    const tx = Math.min(1, Math.max(0, gx - c0)), ty = Math.min(1, Math.max(0, gy - r0)), H = this.drawn;
    const a = H[r0 * f.cols + c0] + (H[r0 * f.cols + c1] - H[r0 * f.cols + c0]) * tx;
    const b = H[r1 * f.cols + c0] + (H[r1 * f.cols + c1] - H[r1 * f.cols + c0]) * tx;
    return a + (b - a) * ty;
  }

  /** What the cell under a point hides: 1 woods, 2 houses, 3 houses standing apart (suburb), 0 nothing. */
  private veil(x: number, y: number): number {
    const f = this.f, c = Math.min(f.cols - 1, Math.max(0, Math.floor(x / f.cell))), r = Math.min(f.rows - 1, Math.max(0, Math.floor(y / f.cell)));
    const i = r * f.cols + c;
    let g = f.ground[i];
    if (g === WORKS && f.dugInto?.[i] !== undefined) g = f.dugInto[i];
    else if (g === BUNKER && f.beneath?.[i] !== undefined) g = f.beneath[i];
    return g === WOODS ? 1 : BUILT.includes(g) ? 2 : g === HALF ? 3 : 0;
  }

  /**
   * The hedges a straight line from (ax, ay) to (bx, by) crosses, each once: calls back with the share of the way it
   * crosses at (0 at a, 1 at b) and the hedge's kind; a true return stops the walk. Square by square along the line.
   */
  private crossings(ax: number, ay: number, bx: number, by: number, fn: (k: number, kind: number) => boolean): void {
    if (!this.list.length) return;
    this.mark++;
    if (this.mark > 2e9) { this.stamp.fill(0); this.mark = 1; }
    const dx = bx - ax, dy = by - ay;
    let c = this.col(ax), r = this.row(ay);
    const c1 = this.col(bx), r1 = this.row(by), sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1;
    const tdx = dx !== 0 ? Math.abs(SQ / dx) : Infinity, tdy = dy !== 0 ? Math.abs(SQ / dy) : Infinity;
    let tx = dx !== 0 ? ((dx > 0 ? (c + 1) * SQ : c * SQ) - ax) / dx : Infinity, ty = dy !== 0 ? ((dy > 0 ? (r + 1) * SQ : r * SQ) - ay) / dy : Infinity;
    for (let guard = 0; guard < 4 * (this.sc + this.sr); guard++) {
      const q = r * this.sc + c;
      for (let j = this.start[q]; j < this.start[q + 1]; j++) {
        const s = this.list[j];
        if (this.stamp[s] === this.mark) continue;
        this.stamp[s] = this.mark;
        const S = this.segs, cx = S[4 * s], cy = S[4 * s + 1], ex = S[4 * s + 2] - cx, ey = S[4 * s + 3] - cy;
        const den = dx * ey - dy * ex;
        if (Math.abs(den) < 1e-12) continue;
        const k = ((cx - ax) * ey - (cy - ay) * ex) / den, u = ((cx - ax) * dy - (cy - ay) * dx) / den;
        if (k >= 0 && k <= 1 && u >= 0 && u <= 1 && fn(k, this.kinds[s])) return;
      }
      if (c === c1 && r === r1) return;
      if (tx < ty) { if (tx > 1) return; tx += tdx; c += sx; } else { if (ty > 1) return; ty += tdy; r += sy; }
      if (c < 0 || r < 0 || c >= this.sc || r >= this.sr) return;
    }
  }

  /**
   * Whether one straight line between two points is open: a at (ax, ay), its eye za metres above its ground and its own
   * ground ea metres out toward b; b likewise. Hedges count beyond each one's own ground and LAND.hide.hedge.near;
   * woods, houses and the ground between the two fronts.
   */
  open(ax: number, ay: number, za: number, ea: number, bx: number, by: number, zb: number, eb: number): boolean {
    const L = Math.hypot(bx - ax, by - ay), gap = L - ea - eb;
    if (gap <= 0) return true;
    const ux = (bx - ax) / L, uy = (by - ay) / L, O = LAND.los, near = LAND.hide.hedge.near;
    // The line from the one's front to the other's, each end at its eye above its own ground there.
    const fx = ax + ux * ea, fy = ay + uy * ea, gx = bx - ux * eb, gy = by - uy * eb;
    const z0 = this.groundAt(fx, fy) + za, z1 = this.groundAt(gx, gy) + zb;
    const zAt = (s: number): number => z0 + ((z1 - z0) * (s - ea)) / gap;
    let shut = false;
    if (gap > 2 * near) this.crossings(ax, ay, bx, by, (k, kind) => {
      const s = k * L;
      if (s <= ea + near || L - s <= eb + near) return false;
      const x = ax + ux * s, y = ay + uy * s, top = this.groundAt(x, y) + O.hedge[KINDS[kind]];
      if (zAt(s) < top) shut = true;
      return shut;
    });
    if (shut) return false;
    let woods = 0, built = 0;
    const st = O.step;
    for (let s = ea + st / 2; s < L - eb; s += st) {
      const x = ax + ux * s, y = ay + uy * s, v = this.veil(x, y);
      if (v === 1 && (woods += st) > LAND.hide.forest) return false;
      if (v >= 2 && (built += v === 2 ? st : st / 2) > O.built) return false;
      if (this.groundAt(x, y) > zAt(s)) return false;
    }
    return true;
  }

  /**
   * How far a straight line from one man or tank to another gets before the ground, a closed hedge or a wood stands in it,
   * metres; Infinity where nothing does. za, zb: their eyes above their own ground. For one shooter's own line (the drill's
   * `clearline`), where `open` asks for two blocks' fronts: a crest, the hedgerows and banks beyond LAND.hide.hedge.near of
   * either end, and woods over LAND.hide.forest. The houses are the 3D field's own (round.ts between), not the ground's.
   */
  stopped(ax: number, ay: number, za: number, bx: number, by: number, zb: number): number {
    const L = Math.hypot(bx - ax, by - ay), O = LAND.los, near = LAND.hide.hedge.near;
    if (L < 1) return Infinity;
    const ux = (bx - ax) / L, uy = (by - ay) / L, z0 = this.groundAt(ax, ay) + za, z1 = this.groundAt(bx, by) + zb;
    const zAt = (s: number): number => z0 + ((z1 - z0) * s) / L;
    let at = Infinity;
    if (L > 2 * near) this.crossings(ax, ay, bx, by, (k, kind) => {
      const s = k * L;
      if (kind <= 1 && s < at && s > near && L - s > near && zAt(s) < this.groundAt(ax + ux * s, ay + uy * s) + O.hedge[KINDS[kind]]) at = s;
      return false;
    });
    // (the field's cells are 25 m and the ground runs evenly between them: every half cell finds each crest)
    let woods = 0;
    const st = Math.min(O.step, L / 2);
    for (let s = st / 2; s < L && s < at; s += st) {
      const x = ax + ux * s, y = ay + uy * s;
      if (this.groundAt(x, y) > zAt(s) + CREST) return s;
      if (this.veil(x, y) === 1 && (woods += st) > LAND.hide.forest) return s;
    }
    return at;
  }

  /**
   * Whether two blocks can see each other: along any of three lines, the middles' and either flank's (each end
   * LAND.los.flank of its half width out, as it lies across the way between them). za, zb: their eyes.
   */
  sees(a: Body, za: number, b: Body, zb: number): boolean {
    // (looked along from the same end whichever asks, so it is the same both ways to the last sample)
    if (a.x > b.x || (a.x === b.x && a.y > b.y)) return this.sees(b, zb, a, za);
    const L = Math.hypot(b.x - a.x, b.y - a.y);
    if (L < 1e-6) return true;
    const ux = (b.x - a.x) / L, uy = (b.y - a.y) / L, nx = -uy, ny = ux;
    const ea = edgeAlong(a, ux, uy), eb = edgeAlong(b, ux, uy);
    if (this.open(a.x, a.y, za, ea, b.x, b.y, zb, eb)) return true;
    const sa = LAND.los.flank * spreadAcross(a, nx, ny), sb = LAND.los.flank * spreadAcross(b, nx, ny);
    for (const k of [-1, 1]) if (this.open(a.x + nx * sa * k, a.y + ny * sa * k, za, ea, b.x + nx * sb * k, b.y + ny * sb * k, zb, eb)) return true;
    return false;
  }

  /**
   * The cover a hedge gives a block struck straight across it, where it lines that hedge: the hedge crossed by the line
   * from the striker's middle to its own, within its own ground and LAND.hide.hedge.near of its middle; the ground in
   * LAND.cover whose figure the bank gives (LAND.los.bank), the best of any it lines so. Null where it lines none.
   */
  bank(sx: number, sy: number, t: Body): Ground | null {
    const L = Math.hypot(t.x - sx, t.y - sy);
    if (L < 1e-6) return null;
    const lim = edgeAlong(t, (t.x - sx) / L, (t.y - sy) / L) + LAND.hide.hedge.near;
    let best: Ground | null = null;
    this.crossings(sx, sy, t.x, t.y, (k, kind) => {
      if ((1 - k) * L > lim) return false;
      const g = LAND.los.bank[KINDS[kind]];
      if (best === null || LAND.cover[g] < LAND.cover[best]) best = g;
      return false;
    });
    return best;
  }

  /** Whether a block standing here is in what the air cannot see into: woods or houses (not houses standing apart). */
  veiled(x: number, y: number): boolean { const v = this.veil(x, y); return v === 1 || v === 2; }
}

/**
 * The field's heights as the 3D game draws them (LandField.cpp, the rivers' beds, release 1.5): the rules lay a
 * river's water and bridges at sea level less 2 m (field.ts) whatever the ground round it; drawn, each body of water
 * whose every cell has dry ground within 3 cells sits 2 m under the lowest dry cell within 6 (the sea along a shore
 * keeps its level). The same cells, the same reach, the same order: what a man on the 3D field sees.
 */
export function riverBeds(f: LandField): Float64Array {
  const C = f.cols, R = f.rows, N = C * R, H = Float64Array.from(f.height);
  const wet = new Uint8Array(N);
  for (let k = 0; k < N; k++) wet[k] = WET.includes(f.ground[k]) ? 1 : 0;
  const Near = 3, Reach = 6, banked = new Uint8Array(N), low = new Float64Array(N).fill(Infinity);
  for (let j = 0; j < R; j++) for (let i = 0; i < C; i++) {
    const k = j * C + i;
    if (!wet[k]) continue;
    for (let b = Math.max(0, j - Reach); b <= Math.min(R - 1, j + Reach); b++) for (let a = Math.max(0, i - Reach); a <= Math.min(C - 1, i + Reach); a++) {
      const q = b * C + a;
      if (wet[q]) continue;
      if (f.height[q] < low[k]) low[k] = f.height[q];
      if (Math.abs(a - i) <= Near && Math.abs(b - j) <= Near) banked[k] = 1;
    }
  }
  const seen = new Uint8Array(N), body: number[] = [], todo: number[] = [];
  for (let k0 = 0; k0 < N; k0++) {
    if (!wet[k0] || seen[k0]) continue;
    body.length = 0; todo.length = 0; todo.push(k0); seen[k0] = 1;
    let river = true;
    while (todo.length) {
      const k = todo.pop()!;
      body.push(k);
      if (!banked[k] || !Number.isFinite(low[k])) river = false;
      const i = k % C, j = (k - i) / C;
      for (const [ni, nj] of [[i - 1, j], [i + 1, j], [i, j - 1], [i, j + 1]]) {
        if (ni < 0 || nj < 0 || ni >= C || nj >= R) continue;
        const q = nj * C + ni;
        if (!wet[q] || seen[q]) continue;
        seen[q] = 1; todo.push(q);
      }
    }
    if (river) for (const k of body) H[k] = Math.max(H[k], low[k] - 2);
  }
  return H;
}
