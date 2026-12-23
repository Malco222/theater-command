// The vehicles waiting before a bridge, for the drawn battle (looks only; the fight never reads any of it).
//
// A deck lets one vehicle through at a time in each lane, so a division that crosses waits in front of it. They used to
// take places in the line in the order they came within sixty metres of the bridge, wherever they came from, and stood as
// they happened to arrive: those whose place was at the back drove against those going forward, two columns met side by
// side at the bridge's mouth, and three in four stood across the road (Brian's Battle of Vinnitsa, 23 December 2026).
// Here they stand in files along the road, as a column does: a file's order is that of the vehicles in it, front to back;
// whoever comes up goes round the outside of the files to the tail of one and into it from behind; one who comes from the
// road's other side takes a file on that side while nobody comes over the bridge the other way, and the two merge by turns.
//
// All in the bridge's own measure: s metres along its run from the dry ground before it (less than 0: before it), v metres
// to the right of its middle, going over.

/** A wreck by a deck's run: how far along it (going its own way), how far to the right of its middle, and its half reach each way. */
export interface Block { s: number; v: number; rs: number; rv: number }
/** The files of the line (drill.json ways.deck): how far right of the middle each stands (left: less than 0), how far back its first vehicle, how much further back for each metre further out; the room between two in a file; the run a vehicle takes to come into a file straight, on wheels and on tracks; and the furthest back a file goes. */
export interface LineNums { files: number[]; up: number; slope: number; gap: number; run: [number, number]; most: number }
/** One in the line: who (m), her file, whether a tank, since when, last seen in it; the length she takes up in it, half her own length and width; her place, metres back from the bridge; where she is and since when she has not got on; whether she is in her file or still on her way to it; and since when she has headed it. */
export interface Waiting<M> {
  m: M; file: number; tank: boolean; since: number; seen: number; long: number; hl: number; hw: number; back: number; s: number; v: number; still?: number; in: boolean; first?: number;
}

/** In a file within this much of its line; out of it again past that much. */
const IN = 1.6, OUT = 5;
/** One on her way to her place who gets no further for so many seconds stays where she is, in the file she is nearest to (within so many metres of its line; the innermost, on its road side, within so many). */
const HELD = 1.5, NEAR = 2.8, ROAD = 4.4;
/** One in a file moves up once her place is this far ahead of her. */
const MOVE_UP = 2.5;

export class BridgeLine<M> {
  readonly all: Waiting<M>[] = [];
  /** Per file, metre by metre back from the bridge: where nobody can stand (the river, a house). */
  private readonly shut: Uint8Array[];
  private blocks: readonly Block[] = [];

  constructor(private readonly n: LineNums, shut: (s: number, v: number) => boolean) {
    this.shut = n.files.map((v) => Uint8Array.from({ length: n.most + 1 }, (_, i) => (shut(-i, v) ? 1 : 0)));
  }

  /** How far back from the bridge a file's first vehicle stands: the outer files' further, so that she comes in at a slant. */
  up(f: number): number { return this.n.up + this.n.slope * (Math.abs(this.n.files[f]) - Math.abs(this.n.files[0])); }

  /** The nearest place in a file from 'back' metres on that has room for her: no wreck there, nor water, nor a house; Infinity for none. */
  private free(f: number, back: number, hl: number, hw: number): number {
    const v = this.n.files[f], shut = this.shut[f];
    for (let b = back; b + hl <= this.n.most; ) {
      let to = b;
      for (const q of this.blocks) {
        const r = q.rs + hl + 0.4;
        if (Math.abs(q.v - v) < q.rv + hw + 0.4 && Math.abs(q.s + b) < r - 1e-6) to = Math.max(to, r - q.s);
      }
      if (to === b) for (let i = Math.min(this.n.most, Math.ceil(b + hl)); i >= Math.max(0, Math.floor(b - hl)); i--) if (shut[i]) { to = i + hl + 1; break; }
      if (to === b) return b;
      b = to;
    }
    return Infinity;
  }

  /** How far back a file's tail is: the place the next to come would have. */
  private tail(f: number, hl: number, hw: number, but?: Waiting<M>): number {
    let b = this.up(f);
    for (const q of this.all) if (q !== but && q.file === f && Number.isFinite(q.back)) b = Math.max(b, q.back + q.long);
    return this.free(f, b, hl, hw);
  }

  /** The file whose line she stands by; -1 for none. */
  private nearest(v: number): number {
    let best = -1, least = Infinity;
    this.n.files.forEach((off, f) => {
      const d = Math.abs(v - off), inner = !this.n.files.some((o) => o * off > 0 && Math.abs(o) < Math.abs(off));
      if (d < (inner && Math.abs(v) < Math.abs(off) ? ROAD : NEAR) && d < least) { least = d; best = f; }
    });
    return best;
  }

  /** The file a newcomer at (s, v) takes: the one she is soonest in; tanks near the road, the rest outside them; one on the other side of the road only where 'both' sides are free. */
  pick(tank: boolean, s: number, v: number, hl: number, hw: number, both: boolean): number {
    let best = 0, least = Infinity;
    this.n.files.forEach((off, f) => {
      if (off < 0 && !both) return;
      const b = this.tail(f, hl, hw);
      const outer = this.n.files.some((o) => o * off > 0 && Math.abs(o) > Math.abs(off)), side = off * v < 0 ? 25 : 0;
      const cost = (Number.isFinite(b) ? b : 1000) + 0.4 * Math.abs(v - off) + side + (tank === outer || off === this.n.files[1] ? 0 : 12);
      if (cost < least) { least = cost; best = f; }
    });
    return best;
  }

  /** Takes a newcomer in. */
  join(m: M, file: number, tank: boolean, t: number, long: number, hl: number, hw: number, s: number, v: number): Waiting<M> {
    const q: Waiting<M> = { m, file, tank, since: t, seen: t, long, hl, hw, back: this.tail(file, hl, hw), s, v, in: false };
    this.all.push(q);
    return q;
  }

  /** Each step ('blocks': the wrecks and whoever else stands in the way): who is in her file, in the order they stand there, then those on their way to it, the nearest first; and everyone's place. */
  arrange(t: number, blocks: readonly Block[]): void {
    this.blocks = blocks;
    for (const q of this.all) {
      const dv = Math.abs(q.v - this.n.files[q.file]);
      q.in = q.in ? dv < OUT && q.s < 6 : dv < IN && q.s < 1 && q.s > -q.back - 25;
      if (!q.in && q.still !== undefined && t - q.still > HELD && q.s < 4 && q.s > -this.n.most) {
        const f = this.nearest(q.v);
        if (f >= 0) { q.file = f; q.in = true; }
      }
    }
    this.n.files.forEach((v, f) => {
      const file = this.all.filter((q) => q.file === f), far = (q: Waiting<M>): number => Math.hypot(q.s + q.back, q.v - v);
      if (!file.length) return;
      file.sort((a, b) => (a.in !== b.in ? (a.in ? -1 : 1) : a.in ? b.s - a.s : far(a) - far(b) || a.since - b.since));
      let back = this.up(f);
      file.forEach((q, i) => {
        q.back = this.free(f, back, q.hl, q.hw);
        if (Number.isFinite(q.back)) back = q.back + q.long;
        q.first = i ? undefined : q.first ?? t;
      });
    });
  }

  /** Whether she heads her file and has come up to the bridge: in her place; or anywhere near it once she has headed it for a while (something stands where she should). */
  ready(q: Waiting<M>, t: number): boolean {
    if (q.first === undefined) return false;
    const dv = Math.abs(q.v - this.n.files[q.file]), b = Math.min(q.back, this.n.up + 25);
    if (q.in && q.s > -b - 4) return true;
    return t - q.first > 6 && q.s > -b - 10 && q.s < 6 && dv < 12;
  }

  /** Where she makes for next: her place by the way into her file from behind, or undefined where she stands (in it, up to those before her). */
  next(q: Waiting<M>): [number, number] | undefined {
    const n = this.n, off = n.files[q.file], dv = q.v - off;
    if (q.in) {
      if (!Number.isFinite(q.back)) return undefined;
      return q.s >= -q.back - MOVE_UP ? undefined : [Math.min(q.s + 8, -q.back), off];
    }
    if (!Number.isFinite(q.back)) return undefined;
    // (the files between her and her own, and her own: she goes behind them all, along the outside of them till she is)
    let deep = q.back, out: number | undefined;
    n.files.forEach((w, f) => {
      if (f === q.file || (w - off) * dv <= 0 || Math.abs(w - off) > Math.abs(dv) + 3) return;
      let b = -Infinity;
      for (const o of this.all) if (o.file === f && o.in) b = Math.max(b, -o.s + o.hl);
      if (b > -Infinity) { deep = Math.max(deep, b + q.hl); out = out === undefined || Math.abs(w - off) > Math.abs(out - off) ? w : out; }
    });
    const run = n.run[q.tank ? 1 : 0], from = -deep - run, side = Math.sign(dv) || 1;
    // (her own file's others are beside her too, where she is level with them)
    if (out === undefined && q.s > -q.back && this.all.some((o) => o !== q && o.file === q.file && o.in)) out = off;
    if (q.s > from + 2 && out !== undefined) {
      const lane = out + side * 5.5;
      return [from - 2, side * (q.v - lane) > 0 ? q.v : lane];
    }
    if (q.s > from) return [from - 1, off];
    // (behind it: onto its line at a slant, then up along it)
    return [Math.min(q.s + Math.max(8, 1.2 * Math.abs(dv)), Math.abs(dv) > IN ? from + run / 2 : -q.back), off];
  }
}
