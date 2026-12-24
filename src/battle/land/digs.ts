/**
 * The 3D field's trenches, as the drawn men know them (release 2, the switch "trenches"; Brian, 24 December 2026:
 * "improving the graphics for all Lancy and air battles ... realistic like I'm watching a World War II movie"). The 3D
 * game digs them where a block stands dug in (Battle/LandTrench) and hands over the places in them where a man can stand
 * at the front wall and fire over its bank. Here they are, and who has which: the machine gunners take the pits sandbagged
 * out before the line with their loaders by them, the rest the fire trench and the rifle pits, the headquarters the
 * second line. Drill.digIn puts them there. Looks only: the fight never reads them.
 */

/** What a place is in (LandTrench::Kind): the front trench, the second line, a crawl trench, a rifle pit, a machine gun's pit. */
export const DIG = { fire: 0, support: 1, way: 2, pit: 3, post: 4 } as const;

/** Added to what a place is in where the bank has an opening before it for a machine gun (LandTrench::Nest). */
export const DIG_GUN = 8;

/** A place in a trench: metres from the field's corner, what it is in, which trench (its places follow each other), and
 * whether a machine gun has her opening there. */
export interface DigSlot { x: number; y: number; what: number; run: number; gun: boolean }

/** One who wants a place: where his place in the line is, and what he is. */
export interface Digger<T> { who: T; x: number; y: number; as: 'gun' | 'rifle' | 'staff'; /** Those who keep by him. */ by: T[] }

/** What a place costs a man, in metres of walking: how far he would go for a rifle pit over the trench, and so on. */
const COST: Record<'gun' | 'rifle' | 'staff', readonly number[]> = {
  gun: [12, 60, Infinity, 20, 0],
  rifle: [0, 22, Infinity, 3, 40],
  staff: [14, 0, Infinity, 20, 60],
};
/** What a gun gives for an opening through the bank, and how far another man would go round one, that she finds it free. */
const BLIND = 45, HERS = 9;
/** No man goes further along the line than this for one, metres; and how far they pass a near one by, each his own way. */
const FAR = 45, WHIM = 5;

export class Digs<T> {
  readonly slots: DigSlot[] = [];
  /** Who has each, and the block he is of. */
  private readonly has: ({ who: T; id: number } | undefined)[] = [];

  /** list: x, y, what it is in and which trench, of each, one after another; those off the field are left out. */
  constructor(list: ArrayLike<number>, w: number, h: number) {
    for (let i = 0; i + 3 < list.length; i += 4) {
      const x = list[i], y = list[i + 1], gun = list[i + 2] >= DIG_GUN, what = list[i + 2] - (gun ? DIG_GUN : 0), run = list[i + 3];
      if (!(x > 0 && y > 0 && x < w && y < h) || !(what >= 0 && what <= 4) || !Number.isFinite(run)) continue;
      this.slots.push({ x, y, what, run, gun });
    }
  }

  get n(): number { return this.slots.length; }

  /** A block's men give up their places. */
  leave(id: number): void { for (let i = 0; i < this.has.length; i++) if (this.has[i]?.id === id) this.has[i] = undefined; }

  /**
   * Shares the free places 'open' lets a block have out among its men, the guns first: who gets which. The nearest first,
   * along the line before across it; 'whim' (0 to 1, by the man and the place) keeps them from filling it like a rank.
   */
  share(id: number, men: Digger<T>[], open: (s: DigSlot) => boolean, whim: (who: T, slot: number) => number): Map<T, number> {
    const out = new Map<T, number>(), free: number[] = [];
    this.slots.forEach((s, i) => { if (!this.has[i] && open(s)) free.push(i); });
    const take = (who: T, i: number): void => { out.set(who, i); this.has[i] = { who, id }; };
    const cost = (g: { x: number; y: number }, i: number, as: Digger<T>['as']): number => {
      const s = this.slots[i], dx = Math.abs(s.x - g.x);
      return dx > FAR ? Infinity : dx + 0.3 * Math.abs(s.y - g.y) + COST[as][s.what] + (as === 'gun' ? (s.gun ? 0 : BLIND) : s.gun ? HERS : 0);
    };
    // A gun, and those who keep by it beside it in the same trench: the middle of a pit, or a stretch of the line.
    const beside = (i: number, n: number): number[] | undefined => {
      const at = this.slots[i], near: number[] = [];
      for (let d = 1; d <= 3 && near.length < n; d++) for (const j of [i - d, i + d]) if (near.length < n && !this.has[j] && this.slots[j]?.run === at.run && Math.hypot(this.slots[j].x - at.x, this.slots[j].y - at.y) < 5) near.push(j);
      return near.length === n ? near : undefined;
    };
    for (const g of men) {
      if (g.as !== 'gun') continue;
      let best = -1, bc = Infinity;
      for (const i of free) {
        if (this.has[i]) continue;
        const c = cost(g, i, 'gun');
        if (c < bc && beside(i, g.by.length)) { bc = c; best = i; }
      }
      if (best < 0) continue;
      const by = beside(best, g.by.length)!;
      take(g.who, best);
      g.by.forEach((w, k) => take(w, by[k]));
    }
    const pairs: [number, Digger<T>, number][] = [];
    for (const g of men) if (!out.has(g.who)) for (const i of free) {
      if (this.has[i]) continue;
      const c = cost(g, i, g.as) + WHIM * whim(g.who, i);
      if (c < Infinity) pairs.push([c, g, i]);
    }
    pairs.sort((a, b) => a[0] - b[0]);
    for (const [, g, i] of pairs) {
      if (this.has[i] || out.has(g.who)) continue;
      const by = g.by.length ? beside(i, g.by.length) : undefined;
      if (g.by.length && !by) continue;
      take(g.who, i);
      by?.forEach((j, k) => take(g.by[k], j));
    }
    return out;
  }
}
