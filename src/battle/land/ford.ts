// The river as the 3D game draws it, for the drawn vehicles (release 2, looks only; Brian, 23 December 2026, with a
// screenshot of the Battle of Vinnitsa: "the tanks are driving in the water", "they should only go over bridges").
//
// The rules know the river and its bridges only as squares 25 m wide, and the drill (GROUND-6) kept its vehicles to the
// squares that are dry: over the whole width of a bridge's square, and up to the very edge of a river's. But the 3D field
// draws the river through a bridge's square too, with a deck 6 to 16 m wide over it from bank to bank, and its water runs
// on some metres past the squares' edges. So vehicles that kept to the squares were drawn driving in the water: 52 of the
// 74 at Vinnitsa. Here is the river as drawn: its squares with a margin round them, and the decks as the field laid them
// (LandField's Decks, handed over with the hedges: Drill.decksOn). A vehicle comes round to a deck's end, waits her turn
// where others are coming over it the other way, goes over in file, in one lane along its middle or in two where it is wide enough, and never stands on it or in the
// water. Men on foot wade as they did. The fight never reads any of it.
import { GROUNDS, type Ground, type LandField } from './field';
import { type LineNums } from './line';

/** A bridge's deck as the 3D field laid it: the ends of its middle line, on either bank, and its half width. */
export interface Deck { ax: number; ay: number; bx: number; by: number; half: number; blown?: boolean }
/** The numbers (drill.json ways.deck). */
export interface FordNums { bank: number; lead: number; look: number; pace: number; swing: number; two: number; turn: number; tank: number; aside: number; up: number; line: LineNums; go: number; abreast: number; ahead: number; past: number; round: number }
/** A point of a vehicle's way: a place to pass, or (k, dir) the far end of deck k's run, gone to along its middle. */
export interface Leg { x: number; y: number; k?: number; dir?: 1 | -1 }

/** A deck's run: from dry ground before one end (x, y), along (ux, uy), len metres to dry ground past the other. */
interface Run { x: number; y: number; ux: number; uy: number; len: number; half: number; cell: [number, number] }

const FINE = 2.5;
const wetGround = (g: Ground): boolean => g === 'water' || g === 'blown' || g === 'bridge';

export class Ford {
  readonly runs: Run[] = [];
  private readonly f: LandField;
  private readonly n: FordNums;
  private readonly cols: number;
  private readonly rows: number;
  private readonly near: Uint8Array;

  /** Undefined where the field has no river, or no deck stands over it (the drill then keeps to the squares, as before). */
  static of(f: LandField, decks: readonly Deck[], n: FordNums): Ford | undefined {
    const ok = (Array.isArray(decks) ? decks : []).filter((d) => d && typeof d === 'object'
      && [d.ax, d.ay, d.bx, d.by, d.half].every((v) => typeof v === 'number' && Number.isFinite(v)) && d.half > 0 && Math.hypot(d.bx - d.ax, d.by - d.ay) > 1);
    if (!ok.length || !f.ground.some((g) => wetGround(GROUNDS[g]))) return undefined;
    return new Ford(f, ok, n);
  }

  private constructor(f: LandField, decks: readonly Deck[], n: FordNums) {
    this.f = f; this.n = n;
    this.cols = Math.ceil(f.w / FINE); this.rows = Math.ceil(f.h / FINE);
    // Within 'bank' metres of a river's square, by 2.5 m.
    this.near = new Uint8Array(this.cols * this.rows);
    const cs = f.cell, M = n.bank;
    for (let r = 0; r < f.rows; r++) for (let c = 0; c < f.cols; c++) {
      if (!wetGround(GROUNDS[f.ground[r * f.cols + c]])) continue;
      const x0 = c * cs, x1 = x0 + cs, y0 = r * cs, y1 = y0 + cs;
      for (let j = Math.max(0, Math.floor((y0 - M) / FINE)); j < Math.min(this.rows, Math.ceil((y1 + M) / FINE)); j++)
        for (let i = Math.max(0, Math.floor((x0 - M) / FINE)); i < Math.min(this.cols, Math.ceil((x1 + M) / FINE)); i++) {
          const x = (i + 0.5) * FINE, y = (j + 0.5) * FINE;
          if (Math.hypot(Math.max(x0 - x, 0, x - x1), Math.max(y0 - y, 0, y - y1)) < M) this.near[j * this.cols + i] = 1;
        }
    }
    for (const d of decks) {
      if (d.blown) continue;
      const l = Math.hypot(d.bx - d.ax, d.by - d.ay), ux = (d.bx - d.ax) / l, uy = (d.by - d.ay) / l;
      // (from either end on along its line till the bank is behind her, and 'lead' more to line up on it)
      const out = (x: number, y: number, s: 1 | -1): number => { let e = 0; while (e < 60 && this.wet(x + ux * s * e, y + uy * s * e)) e++; return e < 60 ? e + n.lead : -1; };
      const e0 = out(d.ax, d.ay, -1), e1 = out(d.bx, d.by, 1);
      if (e0 < 0 || e1 < 0) continue;
      const x = d.ax - ux * e0, y = d.ay - uy * e0, len = l + e0 + e1;
      const run: Run = { x, y, ux, uy, len, half: d.half, cell: [-1, -1] };
      run.cell = [this.dryCell(x, y), this.dryCell(x + ux * len, y + uy * len)];
      if (run.cell[0] >= 0 && run.cell[1] >= 0) this.runs.push(run);
    }
  }

  /** Whether a point is in the river or within 'bank' metres of its squares: where no vehicle goes but over a deck. */
  wet(x: number, y: number): boolean {
    if (x < 0 || y < 0 || x >= this.f.w || y >= this.f.h) return false;
    return this.near[Math.floor(y / FINE) * this.cols + Math.floor(x / FINE)] === 1;
  }

  /** How far along deck k's run a point is, going dir, and how far to the right of its middle. */
  along(k: number, dir: 1 | -1, x: number, y: number): [number, number] {
    const R = this.runs[k], dx = x - R.x, dy = y - R.y, s = dx * R.ux + dy * R.uy, v = dx * R.uy - dy * R.ux;
    return dir > 0 ? [s, v] : [R.len - s, -v];
  }

  /** The point s metres along deck k's run, going dir, v to the right of its middle. */
  at(k: number, dir: 1 | -1, s: number, v = 0): [number, number] {
    const R = this.runs[k], q = dir > 0 ? s : R.len - s, w = dir > 0 ? v : -v;
    return [R.x + R.ux * q + R.uy * w, R.y + R.uy * q - R.ux * w];
  }

  /** Whether a point lies on a deck's run (its deck and the way onto it), 'pad' metres wider each side. */
  onRun(x: number, y: number, pad = 0, ends = pad): boolean {
    for (const R of this.runs) {
      const dx = x - R.x, dy = y - R.y, s = dx * R.ux + dy * R.uy;
      if (s > -ends && s < R.len + ends && Math.abs(dx * R.uy - dy * R.ux) < R.half + pad) return true;
    }
    return false;
  }

  /** Where no vehicle may stand: the river, its edge, and the bridges and the ways onto them. */
  bars(x: number, y: number): boolean { return this.wet(x, y) || this.onRun(x, y, this.n.aside, this.n.up); }

  /** Whether the straight way between two points keeps out of the river (a deck counts as the river here: she takes it by its run). */
  clear(x0: number, y0: number, x1: number, y1: number): boolean {
    const n = Math.max(1, Math.ceil(Math.hypot(x1 - x0, y1 - y0) / 4));
    for (let i = 0; i <= n; i++) if (this.wet(x0 + ((x1 - x0) * i) / n, y0 + ((y1 - y0) * i) / n)) return false;
    return true;
  }

  /** The nearest place to a point where a vehicle may stand (bars), or merely be out of the water; within 90 m. */
  dry(x: number, y: number, stand = true): [number, number] | undefined {
    const bad = stand ? (a: number, b: number): boolean => this.bars(a, b) : (a: number, b: number): boolean => this.wet(a, b);
    for (let r = 2; r <= 90; r += 2) {
      const n = Math.max(12, Math.ceil(r));
      for (let i = 0; i < n; i++) {
        const a = (i * 2 * Math.PI) / n, px = x + Math.sin(a) * r, py = y + Math.cos(a) * r;
        if (px >= 1 && py >= 1 && px <= this.f.w - 1 && py <= this.f.h - 1 && !bad(px, py)) return [px, py];
      }
    }
    return undefined;
  }

  /** Where a vehicle drives to for a place in the river: the nearest where she may stand, and up to 3 m further from the water, for she stops a little past it as often as short of it. */
  shore(x: number, y: number): [number, number] | undefined {
    const to = this.dry(x, y);
    if (!to) return undefined;
    const d = Math.hypot(to[0] - x, to[1] - y);
    for (let e = 3; e > 0; e--) {
      const px = to[0] + ((to[0] - x) / d) * e, py = to[1] + ((to[1] - y) / d) * e;
      if (px >= 1 && py >= 1 && px <= this.f.w - 1 && py <= this.f.h - 1 && !this.bars(px, py)) return [px, py];
    }
    return to;
  }

  /** The rules' square at a point, or the nearest that is not the river's; -1 for none within three. */
  private dryCell(x: number, y: number): number {
    const f = this.f, C = f.cols, R = f.rows;
    const c0 = Math.min(C - 1, Math.max(0, Math.floor(x / f.cell))), r0 = Math.min(R - 1, Math.max(0, Math.floor(y / f.cell)));
    let best = -1, bd = Infinity;
    for (let k = 0; k <= 3 && best < 0; k++) for (let a = -k; a <= k; a++) for (let b = -k; b <= k; b++) {
      const c = c0 + a, r = r0 + b;
      if (Math.max(Math.abs(a), Math.abs(b)) !== k || c < 0 || r < 0 || c >= C || r >= R || wetGround(GROUNDS[f.ground[r * C + c]])) continue;
      const e = Math.hypot((c + 0.5) * f.cell - x, (r + 0.5) * f.cell - y);
      if (e < bd) { bd = e; best = r * C + c; }
    }
    return best;
  }

  /** The way over the squares from one to another, dry all along but where a run carries it from one bank to the other. */
  private squares(s: number, g: number): number[] | undefined {
    const f = this.f, C = f.cols, R = f.rows, N = C * R;
    const dry = (i: number): boolean => !wetGround(GROUNDS[f.ground[i]]);
    const gs = new Float64Array(N).fill(Infinity), from = new Int32Array(N).fill(-1), shut = new Uint8Array(N);
    const gc = g % C, gr = (g - gc) / C;
    const span = (i: number, j: number): number => { const a = Math.abs((i % C) - (j % C)), b = Math.abs(Math.floor(i / C) - Math.floor(j / C)); return Math.max(a, b) + 0.4142 * Math.min(a, b); };
    const h = (i: number): number => { const c = i % C, dx = Math.abs(c - gc), dy = Math.abs((i - c) / C - gr); return Math.max(dx, dy) + 0.4142 * Math.min(dx, dy); };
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
    const reach = (i: number, j: number, cost: number): void => { const v = gs[i] + cost; if (v < gs[j]) { gs[j] = v; from[j] = i; push(j, v + h(j)); } };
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
        if (shut[j] || !dry(j) || (a && b && (!dry(r * C + cc) || !dry(rr * C + c)))) continue;
        reach(i, j, a && b ? 1.4142 : 1);
      }
      for (const q of this.runs) for (const e of [0, 1] as const) if (q.cell[e] === i && !shut[q.cell[1 - e]]) reach(i, q.cell[1 - e], Math.max(q.len / f.cell, span(i, q.cell[1 - e])));
    }
    if (!shut[g]) return undefined;
    const out = [g];
    for (let i = g; i !== s; ) { i = from[i]; out.push(i); }
    return out.reverse();
  }

  /**
   * A vehicle's way from (x, y) to (tx, ty) where the straight way runs into the river: her next few points, a deck's
   * run among them where the place lies over the water (the whole way is found again as she goes). Undefined where she may
   * go straight, or where nothing leads there. The squares' way is kept in 'was' while her place keeps to its square.
   */
  way(x: number, y: number, tx: number, ty: number, was: { g: number; s: number; cells: number[] | undefined } | undefined): { legs?: Leg[]; kept?: { g: number; s: number; cells: number[] | undefined } } {
    if (this.clear(x, y, tx, ty)) return { kept: was };
    const f = this.f, C = f.cols, cs = f.cell, s = this.dryCell(x, y), g = this.dryCell(tx, ty);
    if (s < 0 || g < 0) return { kept: was };
    let cells: number[] | undefined;
    if (was && was.g === g) {
      if (!was.cells) { if (was.s === s) return { kept: was }; }
      else { const k = was.cells.indexOf(s); if (k >= 0) cells = was.cells.slice(k); }
    }
    let kept = was;
    if (!cells) { cells = s === g ? [s] : this.squares(s, g); kept = { g, s, cells }; }
    if (!cells) return { kept };
    const mid = (i: number): [number, number] => [((i % C) + 0.5) * cs, (Math.floor(i / C) + 0.5) * cs];
    const legs: Leg[] = [], last = cells.length - 1;
    // (where a run takes the way over the water: from square q to q + 1, along run k going dir)
    const over = (q: number): [number, 1 | -1] | undefined => {
      if (q >= last) return undefined;
      const a = cells![q], b = cells![q + 1];
      if (Math.max(Math.abs((a % C) - (b % C)), Math.abs(Math.floor(a / C) - Math.floor(b / C))) <= 1 && this.clear(...mid(a), ...mid(b))) return undefined;
      for (let k = 0; k < this.runs.length; k++) for (const e of [0, 1] as const) if (this.runs[k].cell[e] === a && this.runs[k].cell[1 - e] === b) return [k, e === 0 ? 1 : -1];
      return undefined;
    };
    let [px, py] = [x, y], q = 0;
    while (legs.length < 6) {
      // (the next run on the way, else its end; and as far toward it as she sees straight)
      let to = q, run = over(q);
      while (!run && to < last && to < q + 14) run = over(++to);
      const end: [number, number] | undefined = run ? this.at(run[0], run[1], 0) : to === last ? [tx, ty] : undefined;
      if (end && this.clear(px, py, end[0], end[1])) {
        if (!run) break;
        legs.push({ x: end[0], y: end[1] });
        [px, py] = this.at(run[0], run[1], this.runs[run[0]].len);
        legs.push({ x: px, y: py, k: run[0], dir: run[1] });
        q = to + 1;
        continue;
      }
      let j = -1;
      for (let i = q; i <= to; i++) { const [ax, ay] = mid(cells[i]); if (this.clear(px, py, ax, ay)) { if (Math.hypot(ax - px, ay - py) > 1) j = i; } else if (j >= 0) break; }
      if (j < 0) {
        // (not even the first square's middle is in a clear line: she is in the river's margin, or her place is)
        if (q >= to) { if (run) { legs.push({ x: end![0], y: end![1] }); [px, py] = this.at(run[0], run[1], this.runs[run[0]].len); legs.push({ x: px, y: py, k: run[0], dir: run[1] }); q = to + 1; continue; } break; }
        j = q + 1;
      }
      [px, py] = mid(cells[j]);
      legs.push({ x: px, y: py });
      if (j === last) break;
      q = j;
    }
    return { legs: legs.length ? legs : undefined, kept };
  }
}
