/**
 * The 3D field's tree trunks, for the drawn vehicles only (release 2, the switch "bigtrees"; Brian, 22 December 2026: "can
 * tansk really navigate through trees", then "keep going" to going round the big ones). A tank pushes over a tree up to
 * about a foot thick (US Army FM 5-102: single trees up to 30 cm) and no thicker, a lorry far less, a gun none: whatever
 * is thicker she goes round. Here are the trunks as the field laid them, filed by square: what stands on a straight run
 * (leg), a way round it (way), and how far a hull that touches one is put off it (off). Drill.wind and Drill.offTrunks
 * drive by them. Looks only: the fight never reads them.
 */

/** What a way costs besides its length, for each metre of it. */
export interface Going {
  /** A bank that no gate or lane opens; a house; a trunk she cannot push over (where there is no way round it, through). */
  bank: number; house: number; trunk: number;
  /** A trunk that falls with the bank as she drives through a lane or a gate there. */
  lane?: number;
  /** Close by a trunk: most right beside it, none 'room' metres off it. */
  near: number; room: number;
}

/** What else is in the way of a leg, by the drill: the river (never), a bank or a house (their Going). */
export type Ground = (x: number, y: number) => 'river' | 'house' | 'bank' | null;

const SQUARE = 8;
/** The way's squares, metres, how far past its two ends it may swing, and the most squares a side. */
const STEP = 0.75, SWING = 14, SIDE = 96;

export class Trunks {
  /** How many stand in the field. */
  readonly n: number;
  readonly x: Float32Array; readonly y: Float32Array; readonly r: Float32Array;
  /** How thick each is at a man's chest, 1.3 m up, its radius: what a vehicle pushes over goes by this, what it takes up at the foot by r. */
  readonly chest: Float32Array;
  /** Gone over (Trunks.fell). */
  readonly down: Uint8Array;
  /** The thickest one's radius. */
  readonly most: number;
  private readonly cols: number; private readonly rows: number;
  private readonly first: Uint32Array; private readonly order: Uint32Array;

  /** list: x, y, radius at the foot and radius at chest height of each, metres, one after another. */
  constructor(list: ArrayLike<number>, w: number, h: number) {
    const N = Math.floor(list.length / 4), X: number[] = [], Y: number[] = [], R: number[] = [], H: number[] = [];
    let most = 0;
    for (let i = 0; i < N; i++) {
      const x = list[4 * i], y = list[4 * i + 1], r = list[4 * i + 2], c = list[4 * i + 3];
      if (!(x >= 0 && y >= 0 && x <= w && y <= h && r > 0 && r < 5 && c > 0)) continue;
      X.push(x); Y.push(y); R.push(r); H.push(c); most = Math.max(most, r);
    }
    this.n = X.length; this.most = most;
    this.x = Float32Array.from(X); this.y = Float32Array.from(Y); this.r = Float32Array.from(R); this.chest = Float32Array.from(H);
    this.down = new Uint8Array(this.n);
    this.cols = Math.max(1, Math.ceil(w / SQUARE)); this.rows = Math.max(1, Math.ceil(h / SQUARE));
    const at = (i: number): number => Math.min(this.rows - 1, Math.floor(this.y[i] / SQUARE)) * this.cols + Math.min(this.cols - 1, Math.floor(this.x[i] / SQUARE));
    this.first = new Uint32Array(this.cols * this.rows + 1); this.order = new Uint32Array(this.n);
    for (let i = 0; i < this.n; i++) this.first[at(i) + 1]++;
    for (let k = 0; k < this.cols * this.rows; k++) this.first[k + 1] += this.first[k];
    const fill = this.first.slice();
    for (let i = 0; i < this.n; i++) this.order[fill[at(i)]++] = i;
  }

  /** Every standing trunk thicker than lim whose middle lies in a box, till each says stop (true). */
  private within(x0: number, y0: number, x1: number, y1: number, lim: number, each: (i: number) => boolean | void): void {
    const c0 = Math.max(0, Math.floor(x0 / SQUARE)), c1 = Math.min(this.cols - 1, Math.floor(x1 / SQUARE));
    const r0 = Math.max(0, Math.floor(y0 / SQUARE)), r1 = Math.min(this.rows - 1, Math.floor(y1 / SQUARE));
    for (let r = r0; r <= r1; r++) for (let k = this.first[r * this.cols + c0], e = this.first[r * this.cols + c1 + 1]; k < e; k++) {
      const i = this.order[k];
      if (this.down[i] || this.chest[i] <= lim || this.x[i] < x0 || this.x[i] > x1 || this.y[i] < y0 || this.y[i] > y1) continue;
      if (each(i)) return;
    }
  }

  /** Whether a run from (x0, y0) to (x1, y1), 'half' metres either side of it, is clear of trunks thicker than lim (but those she goes through: thru). */
  leg(x0: number, y0: number, x1: number, y1: number, half: number, lim: number, thru?: ReadonlySet<number>): boolean {
    const dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, pad = half + this.most;
    let clear = true;
    this.within(Math.min(x0, x1) - pad, Math.min(y0, y1) - pad, Math.max(x0, x1) + pad, Math.max(y0, y1) + pad, lim, (i) => {
      const px = this.x[i] - x0, py = this.y[i] - y0, k = l2 > 0 ? Math.max(0, Math.min(1, (px * dx + py * dy) / l2)) : 0;
      const ex = px - k * dx, ey = py - k * dy, room = half + this.r[i];
      // (one abreast of her or behind her as she sets off is no matter: she is past it)
      if (ex * ex + ey * ey >= room * room || (k === 0 && px * dx + py * dy <= 0) || thru?.has(i)) return false;
      clear = false;
      return true;
    });
    return clear;
  }

  /** A point brought clear of the trunks thicker than lim by 'room' metres: a place she can stand. */
  clear(x: number, y: number, room: number, lim: number): [number, number] {
    for (let pass = 0; pass < 8; pass++) {
      let worst = 0.01, wx = 0, wy = 0;
      const pad = room + this.most;
      this.within(x - pad, y - pad, x + pad, y + pad, lim, (i) => {
        const dx = x - this.x[i], dy = y - this.y[i], d = Math.hypot(dx, dy), in1 = room + this.r[i] - d;
        if (in1 > worst) { worst = in1; const k = d > 1e-6 ? in1 / d : 0; wx = d > 1e-6 ? dx * k : in1; wy = d > 1e-6 ? dy * k : 0; }
      });
      if (!wx && !wy) break;
      x += wx * 1.02; y += wy * 1.02;
    }
    return [x, y];
  }

  /**
   * How far a hull (its middle, the way it points, half its length and width) is to go so as to touch no trunk thicker
   * than lim: out of the one it is deepest in, by the least way, and again; at most 'most' metres. Null where it touches
   * none.
   */
  off(x: number, y: number, face: number, hl: number, hw: number, lim: number, most: number, thru?: ReadonlySet<number>): [number, number] | null {
    const fx = Math.sin(face), fy = Math.cos(face), R = Math.hypot(hl, hw) + this.most;
    let sx = 0, sy = 0, any = false;
    for (let pass = 0; pass < 4; pass++) {
      let worst = 0.005, mx = 0, my = 0;
      this.within(x + sx - R, y + sy - R, x + sx + R, y + sy + R, lim, (i) => {
        if (thru?.has(i)) return;
        const dx = this.x[i] - x - sx, dy = this.y[i] - y - sy, along = dx * fx + dy * fy, across = dx * fy - dy * fx;
        const al = Math.abs(along), ac = Math.abs(across), r = this.r[i];
        if (al >= hl + r || ac >= hw + r) return;
        let depth: number, ax: number, ay: number; // (out of it: how far, and which way along and across her)
        if (al <= hl && ac <= hw) {
          // (its middle is inside her: by the nearer side)
          if (hw - ac <= hl - al) { depth = hw - ac + r; ax = 0; ay = across < 0 ? 1 : -1; } else { depth = hl - al + r; ax = along < 0 ? 1 : -1; ay = 0; }
        } else {
          const ex = Math.max(0, al - hl), ey = Math.max(0, ac - hw), e = Math.hypot(ex, ey);
          depth = r - e;
          if (depth <= 0) return;
          ax = (along < 0 ? 1 : -1) * (ex / e); ay = (across < 0 ? 1 : -1) * (ey / e);
        }
        if (depth > worst) { worst = depth; mx = (ax * fx + ay * fy) * depth; my = (ax * fy - ay * fx) * depth; }
      });
      if (!mx && !my) break;
      any = true; sx += mx; sy += my;
    }
    if (!any) return null;
    const d = Math.hypot(sx, sy), k = d > most ? most / d : 1;
    return [sx * k, sy * k];
  }

  /**
   * What goes over under a hull on the move, as the 3D game sees it (LandTopple's Meet): each trunk she can push over as
   * she touches it, so that a lorry behind a tank does not go round a tree that lies flat; and, there being no way round
   * it, each thicker than lim that she has driven well into (FELLS). Called once she has been put off the rest.
   */
  fell(x: number, y: number, face: number, hl: number, hw: number, lim: number): void {
    const fx = Math.sin(face), fy = Math.cos(face), R = Math.hypot(hl, hw) + this.most;
    this.within(x - R, y - R, x + R, y + R, 0, (i) => {
      const dx = this.x[i] - x, dy = this.y[i] - y, ex = Math.abs(dx * fx + dy * fy) - hl, ey = Math.abs(dx * fy - dy * fx) - hw;
      const into = this.r[i] - (ex > 0 || ey > 0 ? Math.hypot(Math.max(0, ex), Math.max(0, ey)) : Math.max(ex, ey));
      if (into >= (this.chest[i] <= lim ? 0 : Math.max(FELLS.least, FELLS.share * this.r[i]))) this.down[i] = 1;
    });
  }

  /** Every trunk thicker than lim that touches a hull is in nobody's way from now on (one held by them drives through). */
  give(x: number, y: number, face: number, hl: number, hw: number, lim: number): void {
    const fx = Math.sin(face), fy = Math.cos(face), R = Math.hypot(hl, hw) + this.most;
    this.within(x - R, y - R, x + R, y + R, lim, (i) => {
      const dx = this.x[i] - x, dy = this.y[i] - y;
      if (Math.abs(dx * fx + dy * fy) < hl + this.r[i] && Math.abs(dx * fy - dy * fx) < hw + this.r[i]) this.down[i] = 1;
    });
  }

  /** Every standing trunk thicker than lim within R metres of a point. */
  about(x: number, y: number, R: number, lim: number): Set<number> {
    const out = new Set<number>();
    this.within(x - R, y - R, x + R, y + R, lim, (i) => { if (Math.hypot(this.x[i] - x, this.y[i] - y) < R) out.add(i); });
    return out;
  }

  /**
   * A way from (x0, y0) to (x1, y1) for a hull 'half' metres either side of its middle, round the trunks thicker than
   * lim: over squares of STEP metres, the least of its length and what it crosses (go), then pulled straight wherever a
   * straight run is no dearer. Its points after the first, and the trunks it has to go through where no way leads round.
   * Undefined where the river shuts her in.
   */
  way(x0: number, y0: number, x1: number, y1: number, half: number, lim: number, go: Going, ground?: Ground, lane?: (i: number) => boolean): { pts: [number, number][]; thru: Set<number> } | undefined {
    const X0 = Math.min(x0, x1) - SWING, Y0 = Math.min(y0, y1) - SWING;
    const C = Math.min(SIDE, Math.ceil((Math.abs(x1 - x0) + 2 * SWING) / STEP) + 1), R = Math.min(SIDE, Math.ceil((Math.abs(y1 - y0) + 2 * SWING) / STEP) + 1), N = C * R;
    // Each square's room to the nearest trunk past her side, then what a metre over it costs.
    const cost = new Float32Array(N).fill(go.room), span = half + go.room, soft = lane ? new Uint8Array(N) : null;
    this.within(X0 - span - this.most, Y0 - span - this.most, X0 + C * STEP + span + this.most, Y0 + R * STEP + span + this.most, lim, (i) => {
      const x = this.x[i], y = this.y[i], r = this.r[i], reach = r + span, falls = lane?.(i) === true;
      const c0 = Math.max(0, Math.ceil((x - reach - X0) / STEP)), c1 = Math.min(C - 1, Math.floor((x + reach - X0) / STEP));
      const r0 = Math.max(0, Math.ceil((y - reach - Y0) / STEP)), r1 = Math.min(R - 1, Math.floor((y + reach - Y0) / STEP));
      for (let q = r0; q <= r1; q++) for (let c = c0; c <= c1; c++) {
        const d = Math.hypot(X0 + c * STEP - x, Y0 + q * STEP - y) - r - half, k = q * C + c;
        if (falls) { if (d < HARD && soft) soft[k] = 1; } else if (d < cost[k]) cost[k] = d;
      }
    });
    // (Only for the squares the search comes to: asking the ground is the dear part of a way.)
    const known = new Uint8Array(N);
    const dear = (k: number): number => {
      if (known[k]) return cost[k];
      known[k] = 1;
      const d = cost[k];
      let v = d < HARD ? go.trunk : soft?.[k] ? go.lane ?? 0 : d < go.room ? (go.near * (go.room - d)) / go.room : 0;
      const g = ground?.(X0 + (k % C) * STEP, Y0 + Math.floor(k / C) * STEP);
      if (g === 'river') v = Infinity;
      else if (g === 'house') v = Math.max(v, go.house);
      else if (g === 'bank') v += go.bank;
      cost[k] = 1 + v;
      return cost[k];
    };
    const at = (x: number, y: number): number => Math.max(0, Math.min(R - 1, Math.round((y - Y0) / STEP))) * C + Math.max(0, Math.min(C - 1, Math.round((x - X0) / STEP)));
    const s = at(x0, y0), g = at(x1, y1);
    if (s === g) return { pts: [[x1, y1]], thru: new Set() };
    if (dear(s) === Infinity) cost[s] = 1;
    // The least way over the squares (a binary heap by the way so far and the least still to go).
    const gs = new Float32Array(N).fill(Infinity), from = new Int32Array(N).fill(-1), shut = new Uint8Array(N), gc = g % C, gr = (g - gc) / C;
    const h = (i: number): number => { const c = i % C, dx = Math.abs(c - gc), dy = Math.abs((i - c) / C - gr); return STEP * (Math.max(dx, dy) + 0.4142 * Math.min(dx, dy)); };
    const hi: number[] = [], hv: number[] = [];
    const push = (i: number, v: number): void => {
      let k = hi.length;
      hi.push(i); hv.push(v);
      while (k > 0) { const p = (k - 1) >> 1; if (hv[p] <= v) break; hi[k] = hi[p]; hv[k] = hv[p]; k = p; }
      hi[k] = i; hv[k] = v;
    };
    const pop = (): number => {
      const top = hi[0], li = hi.pop()!, lv = hv.pop()!;
      if (hi.length) {
        let k = 0;
        for (;;) { const a = 2 * k + 1, b = a + 1; let c = k, cv = lv; if (a < hi.length && hv[a] < cv) { c = a; cv = hv[a]; } if (b < hi.length && hv[b] < cv) c = b; if (c === k) break; hi[k] = hi[c]; hv[k] = hv[c]; k = c; }
        hi[k] = li; hv[k] = lv;
      }
      return top;
    };
    gs[s] = 0; push(s, h(s));
    while (hi.length) {
      const i = pop();
      if (shut[i]) continue;
      shut[i] = 1;
      if (i === g) break;
      const c = i % C, r = (i - c) / C;
      for (let a = -1; a <= 1; a++) for (let b = -1; b <= 1; b++) {
        const cc = c + a, rr = r + b;
        if ((!a && !b) || cc < 0 || rr < 0 || cc >= C || rr >= R) continue;
        const j = rr * C + cc;
        if (shut[j] || dear(j) === Infinity) continue;
        const v = gs[i] + STEP * (a && b ? 1.4142 : 1) * 0.5 * (cost[i] + cost[j]);
        if (v < gs[j]) { gs[j] = v; from[j] = i; push(j, v + h(j)); }
      }
    }
    if (!shut[g]) return undefined;
    const cells = [g];
    for (let i = g; i !== s; ) { i = from[i]; cells.push(i); }
    cells.reverse();
    // Pulled straight: from each point on to the furthest one a straight run reaches as cheaply.
    const X = (i: number): number => X0 + (i % C) * STEP, Y = (i: number): number => Y0 + Math.floor(i / C) * STEP;
    const run = (ax: number, ay: number, bx: number, by: number): number => {
      const d = Math.hypot(bx - ax, by - ay), n = Math.max(1, Math.ceil(d / (STEP * 0.75)));
      let sum = 0;
      for (let k = 0; k <= n; k++) { const v = dear(at(ax + ((bx - ax) * k) / n, ay + ((by - ay) * k) / n)); sum += k && k < n ? v : v / 2; }
      return (sum / n) * d;
    };
    const pts: [number, number][] = [];
    let P: [number, number] = [x0, y0], k = 0;
    const last = cells.length - 1;
    while (k < last) {
      let j = k + 1;
      for (let q = last; q > k + 1; q = q - k > 8 ? q - 3 : q - 1) {
        const tx = q === last ? x1 : X(cells[q]), ty = q === last ? y1 : Y(cells[q]);
        if (run(P[0], P[1], tx, ty) <= gs[cells[q]] - gs[cells[k]] + 0.35) { j = q; break; }
      }
      P = j === last ? [x1, y1] : [X(cells[j]), Y(cells[j])];
      pts.push(P);
      k = j;
    }
    // What stands on it all the same: the trunks she goes through, there being no way round them.
    const thru = new Set<number>();
    let A: [number, number] = [x0, y0];
    for (const B of pts) {
      const dx = B[0] - A[0], dy = B[1] - A[1], l2 = dx * dx + dy * dy || 1, pad = half + this.most;
      this.within(Math.min(A[0], B[0]) - pad, Math.min(A[1], B[1]) - pad, Math.max(A[0], B[0]) + pad, Math.max(A[1], B[1]) + pad, lim, (i) => {
        const px = this.x[i] - A[0], py = this.y[i] - A[1], t = Math.max(0, Math.min(1, (px * dx + py * dy) / l2));
        if (Math.hypot(px - t * dx, py - t * dy) < half + this.r[i] - THRU) thru.add(i);
      });
      A = B;
    }
    return { pts, thru };
  }
}

/** A square nearer a trunk than this past her side is not open to her, metres. */
const HARD = 0.08;
/** One her side overlaps by more than this on her way is one she goes through (less, she is eased off it), metres. */
const THRU = 0.12;
/** How far into a trunk she is when it goes: this share of its radius, and at least so much, metres (LandTopple.cpp has the same two). */
export const FELLS = { share: 0.6, least: 0.25 };
