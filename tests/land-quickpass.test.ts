// The way past a quiet stretch of a land battle in seconds (release 2, the land rule row `quickpass`): a copy of the
// battle with no men in it is sent ahead as a scout (LiveBattle.scout), and the battle itself fights on up to the next
// moment with nobody drawn (LiveBattle.pass), its men standing again where their blocks have got to.
//
// What must hold: the scout's word is what then happens; he never touches the battle he rides from; the fight passed
// unseen is the fight watched, to the last roll of the dice; every man is there again, near his own block, the fallen as
// many as they would be; an order calls the scout home; and he stops where the battle ends.
import { describe, expect, it } from 'vitest';
import { aheadOf } from '../src/battle/land/ahead';
import { livePiece, type LiveBattle, type LiveDelta, type LiveOpts } from '../src/battle/land/live';

/** Most of the rows of release 2, as Saturday's game has them. */
const ROWS: LiveOpts = {
  me: 'att', pursue: true, runs: true, atguns: true, mech: true, trucks: true, stand: true, facing: true, blast: true, escort: true, pierce: true, longshot: true, sight: true, life: true,
  soundranging: true, crossing: true, exits: true, teamwork: true, cars: true, aa: true, seasoned: true, shellwise: true, leaders: true, tankmind: true, tankmg: true, hatches: true, fallen: true,
};
const open = (key: string, opts: LiveOpts = ROWS): LiveBattle => { const L = livePiece(key, 11, opts); L.header(); return L; };
/** Fought on to t as the game asks for it, watched; the deltas kept as the game reads them. */
function watch(L: LiveBattle, t: number, into: LiveDelta[] = []): LiveDelta[] {
  while (L.sim.t < t - 1e-6 && !L.sim.over && L.sim.aftermath?.phase !== 'ask') into.push(JSON.parse(JSON.stringify(L.to(Math.min(t, L.sim.t + 0.5)))));
  return into;
}
function pass(L: LiveBattle, t: number, into: LiveDelta[] = []): LiveDelta[] {
  for (let was = -1; L.sim.t > was && L.sim.t < t - 1e-6 && !L.sim.over; ) { was = L.sim.t; into.push(JSON.parse(JSON.stringify(L.pass(t)))); }
  return into;
}
function scout(L: LiveBattle, t: number, into: LiveDelta[] = []): LiveDelta[] {
  for (let at = L.sim.t; at < t - 1e-6 && !into.at(-1)?.halt; at = into.at(-1)!.t) into.push(JSON.parse(JSON.stringify(L.scout(Math.min(t, at + 5)))));
  return into;
}
/** All that decides how a fight goes on. */
const fight = (L: LiveBattle): string => {
  const s = L.sim as unknown as Record<string, unknown>;
  return JSON.stringify([s.t, s.over, s.power, s.bar, s.contactAt, s.units, s.rng, s.pending, s.wrecks]);
};
/** What was told of it, but for the drawn men's own: the place a shell of the picture fell, and its hole. */
const views = (d: LiveDelta[]): string[] => d.flatMap((x) => x.views).map((v) => JSON.stringify({ ...v, zones: (v.zones as { kind: string }[]).filter((z) => z.kind !== 'crater') }));
const events = (d: LiveDelta[]): string[] => d.flatMap((x) => x.events).map((e) => ((e as { what: string }).what === 'shell' ? `shell ${(e as { on?: number }).on}` : JSON.stringify(e)));
type Man = { k: number; j?: number; x: number; y: number; d?: number; p: string };
const men = (L: LiveBattle): Map<string, Man & { off: number }> => {
  const out = new Map<string, Man & { off: number }>();
  for (const b of (L as unknown as { drill: { view(): { id: number; men: Man[] }[] } }).drill.view()) {
    const u = L.sim.units.find((x) => x.id === b.id)!;
    for (const m of b.men) out.set(`${b.id}:${m.k}.${m.j ?? ''}`, { ...m, off: Math.hypot(m.x - u.x, m.y - u.y) });
  }
  return out;
};
const high = (xs: number[], share: number): number => xs.sort((a, b) => a - b)[Math.floor(share * (xs.length - 1))];

describe('the quiet of a land battle passed over unseen', () => {
  for (const [key, me, to] of [['normandy-1944', 'att', 90], ['prokhorovka-1943', 'def', 75]] as const) {
    it(`is the fight that is watched, in ${key} (${me})`, () => {
      const A = open(key, { ...ROWS, me }), B = open(key, { ...ROWS, me });
      const seen = watch(A, 8), told = watch(B, 8);
      // The scout rides ahead, and the battle he left has not moved.
      const was = fight(B);
      const word = scout(B, to);
      expect(word.at(-1)!.t).toBeCloseTo(to, 6);
      expect(fight(B)).toBe(was);
      // The battle follows with nobody drawn, then five seconds with its men.
      const before = told.length;
      pass(B, to, told);
      expect(B.sim.t).toBeCloseTo(to, 6);
      // (the first piece leaves each man where he was last seen; after it there is nothing of them)
      expect(told[before].men.every((m) => m.at!.every(([t]) => t <= 8 + 1e-6))).toBe(true);
      for (const d of told.slice(before + 1)) expect(d.men).toEqual([]);
      for (const d of told.slice(before)) expect(d.rounds).toEqual([]);
      watch(B, to + 5, told); watch(A, to + 5, seen);
      const a = men(A), b = men(B);
      expect([...b.keys()].sort()).toEqual([...a.keys()].sort());
      // (whom it cost lies there already as the men are seen again: no more of them fall in the first seconds than in the
      // battle watched, and in all as many, but for a lightly wounded man or two back on his feet)
      const down = (m: Map<string, Man>, since = -1): number => [...m.values()].filter((x) => x.d !== undefined && x.d > since).length;
      expect(Math.abs(down(b) - down(a))).toBeLessThan(6);
      expect(down(b, to + 0.05)).toBeLessThanOrEqual(down(a, to + 0.05) + 2);
      const off = (m: Map<string, Man & { off: number }>): number[] => [...m.values()].filter((x) => x.d === undefined).map((x) => x.off);
      expect(high(off(b), 0.5)).toBeLessThan(high(off(a), 0.5) * 1.15 + 5);
      expect(high(off(b), 0.99)).toBeLessThan(high(off(a), 0.99) * 1.15 + 5);
      // And on, watched: the same fight, told in the same words.
      watch(B, to + 20, told); watch(A, to + 20, seen);
      expect(fight(B)).toBe(fight(A));
      expect(views(told)).toEqual(views(seen));
      expect(events(told)).toEqual(events(seen));
      const really = new Set(views(seen)), happened = new Set(events(seen));
      expect(views(word).length).toBeGreaterThan(to - 12);
      expect(views(word).filter((v) => !really.has(v))).toEqual([]);
      expect(events(word).filter((e) => !happened.has(e))).toEqual([]);
    }, 120_000);
  }

  it('is not touched by a scout nobody follows: a battle that sends one every ten seconds is the battle that sends none', () => {
    const A = open('normandy-1944'), B = open('normandy-1944');
    const seen: LiveDelta[] = [], told: LiveDelta[] = [];
    for (let t = 10; t <= 40; t += 10) { scout(B, t + 40); watch(A, t, seen); watch(B, t, told); }
    expect(JSON.stringify(told)).toBe(JSON.stringify(seen));
  }, 120_000);

  it('is the same fight with his chief of staff thinking besides (row `opening`), whose advice is still true after it', () => {
    const A = open('normandy-1944'), B = open('normandy-1944');
    const over = { thinking: 0, offered: 0 };
    let last = 0;
    /** The quiet passed over up to t; what he still offers then stands: in its time, a unit and an enemy both on their feet. */
    const skip = (t: number): void => {
      scout(B, t); pass(B, t);
      const o = B.counsel(1).opening;
      if (!o) return;
      expect(B.sim.t).toBeLessThanOrEqual(o.until);
      for (const id of [o.unit, o.target]) expect(['steady', 'wavering']).toContain(B.sim.units.find((u) => u.id === id)!.state);
    };
    while (B.sim.t < 125) {
      B.to(B.sim.t + 0.5);
      const { busy, opening } = B.counsel(600);
      // (once in the middle of a thought; and each time he has said something, a short way first, then beyond its time)
      if (opening && opening.n !== last) { last = opening.n; over.offered++; skip(B.sim.t + 5); skip(B.sim.t + 15); }
      else if (busy && !over.thinking) { over.thinking++; skip(B.sim.t + 8); }
    }
    expect(over.thinking).toBe(1);
    expect(over.offered).toBeGreaterThan(0);
    watch(A, B.sim.t);
    expect(fight(B)).toBe(fight(A));
  }, 240_000);

  it('sends the scout home at an order, and the next one knows of it', () => {
    const L = open('normandy-1944');
    watch(L, 5);
    const mine = L.sim.units.filter((u) => u.side === 'att' && u.kind !== 'art').slice(0, 3).map((u) => u.id);
    const first = scout(L, 60);
    expect(L.order({ do: 'hold', units: mine } as Parameters<LiveBattle['order']>[0])).toBe(true);
    const next = scout(L, 60);
    expect(next[0].t).toBeCloseTo(10, 6);
    expect(views(next)).not.toEqual(views(first));
    const really = new Set(views(watch(L, 60)));
    expect(views(next).filter((v) => !really.has(v))).toEqual([]);
  }, 120_000);

  it('goes no further than the end, which the pass then tells as ever', () => {
    const L = open('normandy-1944', { me: 'att' });
    const word = scout(L, 1000);
    expect(word.at(-1)!.halt).toBe(true);
    expect(word.slice(0, -1).some((d) => d.halt)).toBe(false);
    const told = pass(L, 1000);
    expect(L.sim.over).toBeTruthy();
    expect(L.sim.t).toBeCloseTo(word.at(-1)!.t, 6);
    expect(told.at(-1)!.end).toBeDefined();
    expect(told.at(-1)!.men.length).toBeGreaterThan(0);
  }, 120_000);

  it('copies nothing that still holds on to the battle it was copied from', () => {
    const L = open('prokhorovka-1943', { ...ROWS, me: 'def' });
    watch(L, 6);
    const its = new Set<unknown>();
    const walk = (o: unknown, met: (x: object, way: string) => boolean, way = ''): void => {
      if (o === null || (typeof o !== 'object' && typeof o !== 'function') || !met(o as object, way)) return;
      if (o instanceof Map) for (const [k, v] of o) { walk(k, met, `${way}<`); walk(v, met, `${way}>`); }
      else if (o instanceof Set) for (const v of o) walk(v, met, `${way}{}`);
      else if (!ArrayBuffer.isView(o)) for (const k of Object.keys(o)) walk((o as Record<string, unknown>)[k], met, `${way}.${k}`);
    };
    const copy = aheadOf(L.sim), shared = new Set<unknown>([L.sim.ticket, L.sim.field]);
    const drill = L.sim.drill;
    L.sim.drill = null;
    walk(L.sim, (x) => { if (shared.has(x) || its.has(x)) return false; its.add(x); return true; });
    L.sim.drill = drill;
    const done = new Set<unknown>(), held: string[] = [];
    walk(copy, (x, way) => { if (shared.has(x) || done.has(x)) return false; done.add(x); if (its.has(x) || typeof x === 'function') held.push(way); return true; });
    expect(held).toEqual([]);
  }, 60_000);
});
