// Round the 3D field's houses, for the drawn men and vehicles (looks only; the fight never reads any of it).
//
// The rules know a town as ground, not as houses, so a man's place lies as often behind a house as beside one. The drill
// put whoever walked into one out by its nearest face and slid him along it (GROUND-5), three houses a step at most: he
// went sideways with his nose to the wall, and between two houses close together he was thrown from the one to the other,
// 2 to 17 metres in a tenth of a second (at Voronezh some thirty men a second, and the lorries as well). Here is the way
// round: whoever sees a house on his way a few metres ahead goes round it by its corners and by those of the houses that
// stand against it, by the side that is the shorter way, till his place lies clear ahead. No map of the town and no search:
// a few boxes a step for those near a house, and the corners counted off once for each side when he comes up to one.

/** A house's or a wall's box as the drill keeps it (Drill.solidsOn): its middle, the cosine and sine of its turn, half its length and depth. */
export interface Box { x: number; y: number; c: number; s: number; hl: number; hd: number; wall: boolean }
/** The filing square of the houses' and walls' boxes, metres, and its key. */
export const BOX_CELL = 8;
/** Metres a square of the coarse map that says where there are houses at all (Houses.between). */
const AREA = 32;
export const boxKey = (x: number, y: number): number => (Math.floor(x / BOX_CELL) + 4096) * 8192 + Math.floor(y / BOX_CELL) + 4096;

/** Someone on his way round: the corners still to pass, with the houses on this hand (1 his left); where he came up to the first, the place he was going to then, and the steps since. No corners: his place is no nearer by any way he would take, and he stays on this side of the houses till it moves. */
export interface Turn { side: 1 | -1; pts: [number, number][]; x: number; y: number; to: [number, number]; n: number }
/** How a man or a vehicle goes round: clear of a wall by 'r', by the corners 'gap' further out, looking 'look' metres ahead, past a corner within 'reach' metres of it, and no way longer than 'far' metres and three times the straight one; 'hulks': round the wrecks by its corners too (Houses.hulks); 'open': round those that stand clear of any house as well. */
export interface Girth { r: number; gap: number; look: number; reach: number; far: number; hulks?: boolean; open?: boolean }

/** The most corners a way round is followed over, and how far his place moves before it is found again, metres. */
const CORNERS = 40;
const AGAIN = 6;

export class Houses {
  /** The wrecks and those at a halt, numbered on from the last house, and the squares they stand in. */
  private wrecks: readonly Box[] = [];
  private readonly wreckAt = new Map<number, number[]>();

  constructor(private readonly boxes: readonly Box[], private readonly at: ReadonlyMap<number, readonly number[]>) {}

  /** Which squares of AREA metres hold a house at all (not a garden's wall): most of a field has none, and a line over it need not ask (between). Made at the first asking. */
  private built: { x: number; y: number; w: number; on: Uint8Array } | null = null;
  private towns(): { x: number; y: number; w: number; on: Uint8Array } {
    if (this.built) return this.built;
    let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
    const all = this.boxes.filter((b) => !b.wall).map((b) => ({ b, r: Math.hypot(b.hl, b.hd) }));
    for (const { b, r } of all) { x0 = Math.min(x0, b.x - r); y0 = Math.min(y0, b.y - r); x1 = Math.max(x1, b.x + r); y1 = Math.max(y1, b.y + r); }
    const x = all.length ? Math.floor(x0 / AREA) : 0, y = all.length ? Math.floor(y0 / AREA) : 0, w = all.length ? Math.floor(x1 / AREA) - x + 1 : 0, h = all.length ? Math.floor(y1 / AREA) - y + 1 : 0;
    const on = new Uint8Array(w * h);
    for (const { b, r } of all) for (let gx = Math.floor((b.x - r) / AREA); gx <= Math.floor((b.x + r) / AREA); gx++) for (let gy = Math.floor((b.y - r) / AREA); gy <= Math.floor((b.y + r) / AREA); gy++) on[(gy - y) * w + gx - x] = 1;
    return (this.built = { x, y, w, on });
  }

  /**
   * The wrecks on the field and the vehicles at a halt, as they stand now. A vehicle goes round one in the open by herself
   * (Drill.steer); one that stands on a house's corner is a part of the house for her, or she would nose in between the two
   * and stand there. Given each step.
   */
  hulks(list: readonly Box[]): void {
    const was = this.wrecks;
    if (list.length === was.length && list.every((b, i) => b.x === was[i].x && b.y === was[i].y)) return;
    this.wrecks = list; this.wreckAt.clear();
    list.forEach((b, i) => {
      const R = Math.hypot(b.hl, b.hd) + 3;
      for (let gx = Math.floor((b.x - R) / BOX_CELL); gx <= Math.floor((b.x + R) / BOX_CELL); gx++)
        for (let gy = Math.floor((b.y - R) / BOX_CELL); gy <= Math.floor((b.y + R) / BOX_CELL); gy++) {
          const k = boxKey(gx * BOX_CELL, gy * BOX_CELL), l = this.wreckAt.get(k);
          if (l) l.push(this.boxes.length + i); else this.wreckAt.set(k, [this.boxes.length + i]);
        }
    });
  }

  private box(j: number): Box { return j < this.boxes.length ? this.boxes[j] : this.wrecks[j - this.boxes.length]; }

  /** The first house a straight run comes to, r metres of room either side of it; -1 for none. One he stands in already (put out of it by Drill.clearOf) is no matter. 'hulks': or the first wreck. */
  private first(x0: number, y0: number, x1: number, y1: number, r: number, hulks = false): number {
    const dx = x1 - x0, dy = y1 - y0, n = Math.max(1, Math.ceil(Math.hypot(dx, dy) / (BOX_CELL / 2)));
    let best = -1, bt = 1, last = -1;
    for (let i = 0; i <= n; i++) {
      const key = boxKey(x0 + (dx * i) / n, y0 + (dy * i) / n);
      if (key === last) continue;
      last = key;
      for (const l of hulks ? [this.at.get(key), this.wreckAt.get(key)] : [this.at.get(key)]) if (l) for (const j of l) {
        const b = this.box(j);
        if (b.wall || j === best) continue;
        const ax = x0 - b.x, ay = y0 - b.y, u = ax * b.c + ay * b.s, v = -ax * b.s + ay * b.c, U = b.hl + r, V = b.hd + r;
        if (Math.abs(u) < U && Math.abs(v) < V) continue;
        const du = dx * b.c + dy * b.s, dv = -dx * b.s + dy * b.c;
        let t0 = 0, t1 = bt;
        if (Math.abs(du) < 1e-9) { if (Math.abs(u) >= U) continue; } else { const p = (-U - u) / du, q = (U - u) / du; t0 = Math.max(t0, Math.min(p, q)); t1 = Math.min(t1, Math.max(p, q)); }
        if (Math.abs(dv) < 1e-9) { if (Math.abs(v) >= V) continue; } else { const p = (-V - v) / dv, q = (V - v) / dv; t0 = Math.max(t0, Math.min(p, q)); t1 = Math.min(t1, Math.max(p, q)); }
        if (t0 < t1 - 1e-9) { best = j; bt = t0; }
      }
    }
    return best;
  }

  /**
   * The nearest place to a point that is in no house and r metres clear of every one: out by the wall of the one it is in,
   * and of the next where that leads into another built against it. Walls of stone count where 'walls' says so (out on the
   * side he is on). The point itself where it is in none; undefined where no way out of the lot is found.
   */
  out(x: number, y: number, r: number, walls: boolean): [number, number] | undefined {
    let best: [number, number] | undefined, least = Infinity;
    const E = 0.02;
    const go = (px: number, py: number, deep: number): void => {
      let inn: Box | undefined;
      const l = this.at.get(boxKey(px, py));
      if (l) for (const j of l) {
        const b = this.boxes[j];
        if (b.wall && !walls) continue;
        const ax = px - b.x, ay = py - b.y;
        if (Math.abs(ax * b.c + ay * b.s) < b.hl + r && Math.abs(-ax * b.s + ay * b.c) < b.hd + r) { inn = b; if (!b.wall) break; }
      }
      const d = Math.hypot(px - x, py - y);
      if (d >= least) return;
      if (!inn) { best = [px, py]; least = d; return; }
      if (deep <= 0) return;
      const b = inn, ax = px - b.x, ay = py - b.y, u = ax * b.c + ay * b.s, v = -ax * b.s + ay * b.c, su = u < 0 ? -1 : 1, sv = v < 0 ? -1 : 1, U = b.hl + r + E, V = b.hd + r + E;
      const ways: [number, number][] = b.wall ? [[u, sv * V]] : [[su * U, v], [u, sv * V], [-su * U, v], [u, -sv * V]];
      if (!b.wall) ways.sort((p, q) => Math.abs(p[0] - u) + Math.abs(p[1] - v) - Math.abs(q[0] - u) - Math.abs(q[1] - v));
      for (const [nu, nv] of ways) go(b.x + nu * b.c - nv * b.s, b.y + nu * b.s + nv * b.c, deep - 1);
    };
    go(x, y, 4);
    return best;
  }

  /** Corner c of a house, e metres out from its walls (0 to 3, against the clock). */
  private corner(b: number, c: number, e: number): [number, number] {
    const q = this.box(b), u = (c === 0 || c === 3 ? 1 : -1) * (q.hl + e), v = (c < 2 ? 1 : -1) * (q.hd + e);
    return [q.x + u * q.c - v * q.s, q.y + u * q.s + v * q.c];
  }

  /** The corner he passes a house by from (x, y), keeping it on his left (side 1) or his right: the outermost one he sees on that side. */
  private outer(b: number, side: 1 | -1, x: number, y: number, e: number): number {
    const q = this.box(b), dx = q.x - x, dy = q.y - y;
    let best = 0, most = -Infinity;
    for (let c = 0; c < 4; c++) {
      const [cx, cy] = this.corner(b, c, e), ex = cx - x, ey = cy - y, a = -side * Math.atan2(dx * ey - dy * ex, dx * ex + dy * ey);
      if (a > most) { most = a; best = c; }
    }
    return best;
  }

  /** Round house b and those that stand in the way to its corner c: the first house and corner he can walk straight to. */
  private open(b: number, c: number, side: 1 | -1, x: number, y: number, g: Girth): [number, number] {
    for (let k = 0; k < 5; k++) {
      const [cx, cy] = this.corner(b, c, g.r + g.gap), q = this.first(x, y, cx, cy, g.r, g.hulks);
      if (q < 0) break;
      const o = this.outer(q, side, x, y, g.r + g.gap);
      if (q === b && o === c) break;
      b = q; c = o;
    }
    return [b, c];
  }

  /** The corners from (x, y) round house 'hit' on one hand till (tx, ty) lies clear ahead, and how long that way is; undefined where it leads back to where it began, or into ground he keeps off (bad). 'on': at a corner from which another house stands before his place, on to that one (else round and round the first). */
  private way(hit: number, side: 1 | -1, x: number, y: number, tx: number, ty: number, g: Girth, bad?: (x: number, y: number) => boolean, on = false): { pts: [number, number][]; len: number } | undefined {
    const e = g.r + g.gap, d0 = Math.hypot(tx - x, ty - y), look = Math.max(8, g.look), pts: [number, number][] = [];
    let b = hit, c = this.outer(hit, side, x, y, e), px = x, py = y, len = 0;
    for (let n = 0; n < CORNERS; n++) {
      [b, c] = this.open(b, c, side, px, py, g);
      const [cx, cy] = this.corner(b, c, e);
      if (bad?.(cx, cy) || (pts.length > 2 && pts.some((q) => Math.hypot(q[0] - cx, q[1] - cy) < 0.1))) return undefined;
      len += Math.hypot(cx - px, cy - py); px = cx; py = cy;
      pts.push([cx, cy]);
      if (len > g.far + 3 * d0) return undefined;
      const d = Math.hypot(tx - px, ty - py), k = Math.min(1, look / Math.max(d, 1e-6));
      const q = this.first(px, py, px + (tx - px) * k, py + (ty - py) * k, g.r, g.hulks);
      if (q < 0 && (d < d0 - 0.3 || (d < 60 && this.first(px, py, tx, ty, g.r, g.hulks && g.open) < 0))) return this.taut(pts, x, y, tx, ty, g, bad);
      if ((on || q >= this.boxes.length) && q >= 0 && q !== b) { b = q; c = this.outer(q, side, px, py, e); } else c = (c + side + 4) % 4;
    }
    return undefined;
  }

  /** Whether a straight run comes to a house, r metres of room either side of it. */
  meets(x0: number, y0: number, x1: number, y1: number, r: number): boolean { return this.first(x0, y0, x1, y1, r) >= 0; }

  /**
   * How far along a straight line from (x0, y0) to (x1, y1) the first house stands in it, metres; Infinity where none does.
   * A house that either end stands in or against ('own' metres of its walls) is no matter: he fires from its corner or its
   * window, or it is the house the man fired at keeps to. 'under' says whether the line is lower than a house there, by the
   * house's middle and the way to it (a line down from a hill goes over the roofs).
   */
  between(x0: number, y0: number, x1: number, y1: number, own: number, under: (x: number, y: number, s: number) => boolean): number {
    const dx = x1 - x0, dy = y1 - y0, L = Math.hypot(dx, dy), n = Math.max(1, Math.ceil(L / (BOX_CELL / 2))), T = this.towns();
    let at = Infinity, last = -1;
    const inIt = (b: Box, x: number, y: number): boolean => Math.abs((x - b.x) * b.c + (y - b.y) * b.s) < b.hl + own && Math.abs(-(x - b.x) * b.s + (y - b.y) * b.c) < b.hd + own;
    for (let i = 0; i <= n; i++) {
      if ((i * L) / n > at + BOX_CELL) break;
      const px = x0 + (dx * i) / n, py = y0 + (dy * i) / n, tx = Math.floor(px / AREA) - T.x;
      if (tx < 0 || tx >= T.w || T.on[(Math.floor(py / AREA) - T.y) * T.w + tx] !== 1) continue;
      const key = boxKey(px, py);
      if (key === last) continue;
      last = key;
      const here = this.at.get(key);
      if (here) for (const j of here) {
        const b = this.boxes[j];
        if (b.wall) continue;
        const ax = x0 - b.x, ay = y0 - b.y, u = ax * b.c + ay * b.s, v = -ax * b.s + ay * b.c, du = dx * b.c + dy * b.s, dv = -dx * b.s + dy * b.c;
        let t0 = 0, t1 = 1;
        if (Math.abs(du) < 1e-9) { if (Math.abs(u) >= b.hl) continue; } else { const p = (-b.hl - u) / du, q = (b.hl - u) / du; t0 = Math.max(t0, Math.min(p, q)); t1 = Math.min(t1, Math.max(p, q)); }
        if (Math.abs(dv) < 1e-9) { if (Math.abs(v) >= b.hd) continue; } else { const p = (-b.hd - v) / dv, q = (b.hd - v) / dv; t0 = Math.max(t0, Math.min(p, q)); t1 = Math.min(t1, Math.max(p, q)); }
        // (half a metre through a corner is no wall in the way)
        if ((t1 - t0) * L < 0.5 || t0 * L >= at || inIt(b, x0, y0) || inIt(b, x1, y1) || !under(b.x, b.y, ((t0 + t1) / 2) * L)) continue;
        at = t0 * L;
      }
    }
    return at;
  }

  /**
   * The walls a man in a house could fire on (x, y) from, near to far metres off: the middle of each that faces it (as far
   * along it as a window may be), half a metre out.
   */
  windows(x: number, y: number, near: number, far: number): [number, number][] {
    const out: [number, number][] = [], E = 0.5;
    for (const b of this.boxes) {
      if (b.wall || Math.hypot(x - b.x, y - b.y) > far + b.hl + b.hd) continue;
      const ax = x - b.x, ay = y - b.y, u = ax * b.c + ay * b.s, v = -ax * b.s + ay * b.c, U = b.hl + E, V = b.hd + E;
      for (const [on, pu, pv] of [[Math.abs(u) > U + 4, Math.sign(u) * U, Math.max(-b.hd + 1.5, Math.min(b.hd - 1.5, 0.5 * v))], [Math.abs(v) > V + 4, Math.max(-b.hl + 1.5, Math.min(b.hl - 1.5, 0.5 * u)), Math.sign(v) * V]] as const) {
        const px = b.x + pu * b.c - pv * b.s, py = b.y + pu * b.s + pv * b.c, d = Math.hypot(px - x, py - y);
        if (on && d >= near && d <= far) out.push([px, py]);
      }
    }
    return out;
  }

  /** The way by those corners pulled straight, past each he need not touch (all along the inside of a yard, say), and its length. */
  private taut(way: readonly [number, number][], x: number, y: number, tx: number, ty: number, g: Girth, bad?: (x: number, y: number) => boolean): { pts: [number, number][]; len: number } {
    const pts: [number, number][] = [];
    let ax = x, ay = y, len = 0;
    way.forEach((p, i) => {
      if (i < way.length - 1 && this.sees(ax, ay, way[i + 1][0], way[i + 1][1], g, bad)) return;
      len += Math.hypot(p[0] - ax, p[1] - ay); [ax, ay] = p; pts.push(p);
    });
    return { pts, len: len + Math.hypot(tx - ax, ty - ay) };
  }

  /** Whether a straight line lies clear of every house (and wreck), and over no ground he keeps off. */
  private sees(x0: number, y0: number, x1: number, y1: number, g: Girth, bad?: (x: number, y: number) => boolean): boolean {
    if (this.first(x0, y0, x1, y1, g.r, g.hulks) >= 0) return false;
    if (bad) for (let n = Math.ceil(Math.hypot(x1 - x0, y1 - y0) / 4), i = 1; i < n; i++) if (bad(x0 + ((x1 - x0) * i) / n, y0 + ((y1 - y0) * i) / n)) return false;
    return true;
  }

  /**
   * Where he makes for next on his way from (x, y) to (tx, ty): null, straight there, or the corner of a house; his own
   * place, where he stays on this side of the houses. 'who' keeps the way round he has taken (turn).
   */
  next(who: { turn?: Turn }, x: number, y: number, tx: number, ty: number, g: Girth, bad?: (x: number, y: number) => boolean): [number, number] | null {
    const dx = tx - x, dy = ty - y, d = Math.hypot(dx, dy), T = who.turn;
    if (d < 0.3) { who.turn = undefined; return null; }
    // (a wreck in the open is no matter here to a vehicle, but on her way round she goes on till she is by those too)
    const ahead = (): number => { const k = Math.min(1, g.look / d); return this.first(x, y, x + dx * k, y + dy * k, g.r, g.hulks && (g.open || !!T)); };
    let hit = -1;
    if (T) {
      // (a place far off that goes on with his block hardly turns his way: found again every few metres it moved, the way out
      // of a yard began anew at each step he took back out of it, and he went round in the yard)
      const moved = Math.hypot(T.to[0] - tx, T.to[1] - ty) > (T.pts.length ? Math.max(AGAIN, d / 4) : AGAIN);
      if (!T.pts.length && !moved) return [x, y];
      let on = T.n++ % 5 === 0;
      while (T.pts.length && Math.hypot(T.pts[0][0] - x, T.pts[0][1] - y) < g.reach) { T.pts.shift(); on = true; }
      if (!on && !moved) return T.pts[0];
      hit = ahead();
      if (hit < 0 && (d < Math.hypot(T.x - tx, T.y - ty) - 0.3 || (d < 60 && this.first(x, y, tx, ty, g.r, g.hulks && g.open) < 0))) { who.turn = undefined; return null; }
      while (T.pts.length > 1 && this.sees(x, y, T.pts[1][0], T.pts[1][1], g, bad)) T.pts.shift();
      if (T.pts.length && !moved && this.first(x, y, T.pts[0][0], T.pts[0][1], g.r, g.hulks) < 0) return T.pts[0];
    } else hit = ahead();
    if (hit < 0) { who.turn = undefined; return null; }
    let best: { pts: [number, number][]; len: number } | undefined, side: 1 | -1 = 1, least = Infinity;
    for (const q of [1, -1] as const) {
      const w = this.way(hit, q, x, y, tx, ty, g, bad) ?? this.way(hit, q, x, y, tx, ty, g, bad, true), len = w ? w.len * (T?.side === q ? 0.8 : 1) : Infinity;
      if (w && len < least) { best = w; least = len; side = q; }
    }
    // (a vehicle no way leads round for goes straight on, as she always did)
    if (!best && g.far === Infinity) { who.turn = undefined; return null; }
    who.turn = { side, pts: best?.pts ?? [], x, y, to: [tx, ty], n: 1 };
    return best ? best.pts[0] : [x, y];
  }
}
