// The drawn battle's ways round a house (src/battle/land/round.ts) and its line before a bridge (line.ts), 23 December
// 2026. Brian's Battle of Vinnitsa: lorries raced at 30 to 170 m/s for a moment (put out of one house after another by
// their nearest walls), and the vehicles waiting for the bridge stood in a knot, three in four of them across the road.
//   Houses.next    whoever comes up to a house goes round it by the shorter side, a row of houses built together as one;
//   BridgeLine     the vehicles stand in files along the road, in the order they stand there, each with room for herself;
//                  who comes from in front goes round behind them, and none stands in the water or against a wreck;
//   the drill      in a battle among houses nobody covers more ground in a step than he could, and the fight is the same.
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle, type LiveOpts } from '../src/battle/land/live';
import { BOX_CELL, Houses, boxKey, type Box, type Girth, type Turn } from '../src/battle/land/round';
import { BridgeLine, type LineNums } from '../src/battle/land/line';
import { DRILL, type Solid } from '../src/battle/land/drill';

const box = (x: number, y: number, long: number, deep: number, yaw = 0): Box => ({ x, y, c: Math.cos(yaw), s: Math.sin(yaw), hl: long / 2, hd: deep / 2, wall: false });
function housesOf(list: Box[]): Houses {
  const at = new Map<number, number[]>();
  list.forEach((b, i) => {
    const R = Math.hypot(b.hl, b.hd) + 3;
    for (let gx = Math.floor((b.x - R) / BOX_CELL); gx <= Math.floor((b.x + R) / BOX_CELL); gx++) for (let gy = Math.floor((b.y - R) / BOX_CELL); gy <= Math.floor((b.y + R) / BOX_CELL); gy++) {
      const k = boxKey(gx * BOX_CELL, gy * BOX_CELL);
      at.set(k, [...(at.get(k) ?? []), i]);
    }
  });
  return new Houses(list, at);
}
const inside = (list: Box[], x: number, y: number): boolean => list.some((b) => { const dx = x - b.x, dy = y - b.y; return Math.abs(dx * b.c + dy * b.s) < b.hl && Math.abs(-dx * b.s + dy * b.c) < b.hd; });
const MAN = { r: 0.45, gap: 0.25, look: 6, reach: 0.5, far: 60 }, TANK = { r: 1.9, gap: 0.8, look: 16, reach: 2.5, far: Infinity };

/** A walk from a to b, 0.5 m a step: how long it was, whether it got there, and the steps inside a house. */
function walk(list: Box[], a: [number, number], b: [number, number], g: Girth = MAN): { len: number; there: boolean; inn: number } {
  const H = housesOf(list), who: { turn?: Turn } = {};
  let [x, y] = a, len = 0, inn = 0;
  for (let i = 0; i < 2000; i++) {
    const p = H.next(who, x, y, b[0], b[1], g) ?? b, d = Math.hypot(p[0] - x, p[1] - y);
    if (p !== b && d < 1e-9) return { len, there: false, inn };
    const s = Math.min(0.5, d);
    if (d > 0) { x += ((p[0] - x) / d) * s; y += ((p[1] - y) / d) * s; }
    len += s;
    if (inside(list, x, y)) inn++;
    if (Math.hypot(b[0] - x, b[1] - y) < 0.3) return { len, there: true, inn };
  }
  return { len, there: false, inn };
}

describe('round the houses', () => {
  it('goes round a house by the shorter side, never through it', () => {
    // (a house 20 m long across his way, he comes at it 6 m left of its middle: some 5 m to walk to that corner)
    const near = walk([box(0, 0, 20, 8)], [-6, -20], [-6, 20]);
    expect(near).toMatchObject({ there: true, inn: 0 });
    expect(near.len).toBeLessThan(43);
    for (let k = 0; k < 12; k++) {
      const yaw = k * 0.26, w = walk([box(0, 0, 14, 9, yaw)], [-3 + k * 0.5, -25], [2, 25]);
      expect(w, `turned ${yaw}`).toMatchObject({ there: true, inn: 0 });
      expect(w.len, `turned ${yaw}`).toBeLessThan(62);
    }
  });

  it('takes a row of houses built together as one, and stays on this side of one too long to go round', () => {
    const row = (n: number): Box[] => Array.from({ length: n }, (_, i) => box((i - (n - 1) / 2) * 10, i % 2 ? 1 : 0, 10, 8));
    const w = walk(row(3), [4, -15], [4, 15]);
    expect(w).toMatchObject({ there: true, inn: 0 });
    expect(w.len).toBeLessThan(55);
    const far = walk(row(60), [0, -15], [0, 15]);
    expect(far.there).toBe(false);
    expect(far.inn).toBe(0);
  });

  it('goes on round the next house where one stands behind the first', () => {
    // (two farmhouses 23 m apart in the tank battle of Pomerania: no corner of the first showed the way clear, so the tank
    // was sent straight on and stood pushing at its wall)
    const farm = [box(1362.2, 1382.3, 11, 6.6, 3.12), box(1362.8, 1359.1, 9.8, 6.6, 0.03)], w = walk(farm, [1367.27, 1387.6], [1362.15, 1325], TANK);
    expect(w).toMatchObject({ there: true, inn: 0 });
    expect(w.len).toBeLessThan(85);
    // (and through scattered villages, whatever the way each house is turned)
    for (let k = 0; k < 40; k++) {
      const list: Box[] = [], some = (n: number): number => { const q = Math.sin(k * 91.7 + n * 12.9898) * 43758.5453; return q - Math.floor(q); };
      for (let i = 0; i < 25; i++) list.push(box((i % 5) * 24 - 48 + some(i) * 5, Math.floor(i / 5) * 24 - 48 + some(i + 50) * 5, 9 + some(i + 100) * 4, 7, some(i + 150) * 3.1));
      const v = walk(list, [some(200) * 80 - 40, -75], [some(201) * 80 - 40, 75], TANK);
      expect(v, `village ${k}`).toMatchObject({ there: true, inn: 0 });
      expect(v.len, `village ${k}`).toBeLessThan(230);
    }
  });

  it('finds its way out of a yard though its far place moves on, and cuts straight past the corners', () => {
    // (eleven houses past the bridge at Voronezh, two rows that meet in a corner: a dozen tanks and lorries drove round in it for 40 s)
    const rows: [number, number, number][] = [[0, -43, 54], [6, -35, 54], [12, -27, 54], [17, -19, 54], [23, -12, 54], [16, -4, 144], [9, 1, 144], [1, 7, 144], [-6, 12, -126], [-12, 4, -126], [-18, -3, -126]];
    const yard = rows.map(([x, y, a]) => box(x, y, 9.6, 9, (a * Math.PI) / 180)), H = housesOf(yard);
    for (const from of [[5, -5], [9, -14], [-2, -2], [-8, -12]] as [number, number][]) {
      const who: { turn?: Turn } = {};
      let [x, y] = from, inn = 0, out = 0, corners = 0, was: unknown;
      for (let i = 1; i <= 400 && !out; i++) {
        // (his place 250 m off to the east, going on at 12 m a second)
        const p = H.next(who, x, y, 250 + i * 1.2, 20, TANK), to = p ?? [250 + i * 1.2, 20], d = Math.hypot(to[0] - x, to[1] - y), s = Math.min(0.8, d);
        if (p && p !== was) { corners++; was = p; }
        x += ((to[0] - x) / d) * s; y += ((to[1] - y) / d) * s;
        if (inside(yard, x, y)) inn++;
        if (x > 40) out = i / 10;
      }
      expect(inn, `from ${from}`).toBe(0);
      expect(out, `from ${from}, seconds to get out`).toBeGreaterThan(0);
      expect(out, `from ${from}, seconds to get out`).toBeLessThan(22);
      expect(corners, `from ${from}`).toBeLessThan(9);
    }
  });

  it('puts one who stands in a row of houses out of all of it at once', () => {
    const row = [box(0, 0, 10, 8), box(10, 1, 10, 8), box(20, 0, 10, 8)], H = housesOf(row);
    for (const [x, y] of [[9.9, 0], [10, 3], [0, 0], [14.8, -1]]) {
      const o = H.out(x, y, 0.45, false)!;
      expect(inside(row, o[0], o[1])).toBe(false);
      expect(H.out(o[0], o[1], 0.45, false)).toEqual(o);
      expect(Math.hypot(o[0] - x, o[1] - y)).toBeLessThan(6);
    }
  });
});

const LINE = (DRILL as unknown as { ways: { deck: { line: LineNums } } }).ways.deck.line;

describe('the line before a bridge', () => {
  interface V { n: number; s: number; v: number }
  /** Vehicles 6.2 m long come up from all round, each straight to where the line sends her, 1 m a step, by 'every' steps one after another; from 'open' on the first who is ready goes over each 40 steps. */
  function run(from: [number, number][], every: number, steps: number, open: number, shut: (s: number, v: number) => boolean = () => false, wrecks: { s: number; v: number; rs: number; rv: number }[] = []): { L: BridgeLine<V>; over: number[]; close: number } {
    const L = new BridgeLine<V>(LINE, shut), all = from.map(([s, v], n) => ({ n, s, v })), over: number[] = [];
    let close = 0;
    for (let i = 0; i < steps; i++) {
      const t = i / 10;
      all.forEach((m, n) => { if (n * every === i) { const f = L.pick(n % 2 === 0, m.s, m.v, 3.1, 1.5, true); L.join(m, f, n % 2 === 0, t, 9.2, 3.1, 1.5, m.s, m.v); } });
      for (const q of L.all) { q.s = q.m.s; q.v = q.m.v; q.seen = t; }
      L.arrange(t, wrecks);
      for (const q of L.all) {
        const p = L.next(q);
        if (!p) continue;
        const d = Math.hypot(p[0] - q.m.s, p[1] - q.m.v), k = Math.min(1, 1 / Math.max(d, 1e-9));
        q.m.s += (p[0] - q.m.s) * k; q.m.v += (p[1] - q.m.v) * k;
      }
      const go = i >= open && i % 40 === 0 ? L.all.find((q) => L.ready(q, t)) : undefined;
      if (go) { over.push(go.m.n); L.all.splice(L.all.indexOf(go), 1); }
    }
    for (const a of L.all) for (const b of L.all) if (a.m.n < b.m.n && a.file === b.file && Math.abs(a.m.s - b.m.s) < 6) close++;
    return { L, over, close };
  }
  const ALL_ROUND: [number, number][] = [[-60, 10], [-50, 40], [-5, 45], [-40, -30], [-70, 0], [5, 30], [-30, 50], [-80, 20], [-45, -45], [-20, -50], [-90, 5], [-60, 60]];

  it('stands them in files along the road, one behind the other with room between them', () => {
    const { L, close } = run(ALL_ROUND, 12, 1500, 1e9);
    expect(L.all).toHaveLength(ALL_ROUND.length);
    for (const q of L.all) {
      expect(q.in, `${q.m.n} in her file`).toBe(true);
      expect(Math.abs(q.m.v - LINE.files[q.file]), `${q.m.n} on its line`).toBeLessThan(1.7);
      expect(L.next(q), `${q.m.n} stands`).toBeUndefined();
    }
    expect(close).toBe(0);
    // (those from the left of the road on that side)
    expect(L.all.some((q) => LINE.files[q.file] < 0)).toBe(true);
    expect(Math.max(...LINE.files.map((_, f) => L.all.filter((q) => q.file === f).length))).toBeLessThan(6);
  });

  it('lets every one of them over', () => {
    const { L, over } = run(ALL_ROUND, 12, 2500, 100);
    expect(L.all).toHaveLength(0);
    expect(new Set(over).size).toBe(ALL_ROUND.length);
  });

  it('gives nobody a place in the river, in a house or against a wreck', () => {
    const wreck = { s: -20, v: 7, rs: 3.4, rv: 1.8 }, shut = (s: number, v: number): boolean => v > 10 && s > -40;
    const { L } = run(ALL_ROUND, 12, 1500, 1e9, shut, [wreck]);
    for (const q of L.all) {
      if (LINE.files[q.file] > 10) expect(q.back - q.hl).toBeGreaterThan(39);
      if (LINE.files[q.file] === 7) expect(Math.abs(q.back - 20)).toBeGreaterThan(6.4);
    }
  });
});

describe('a battle among houses', () => {
  const ROWS = { me: null, setup: false, cutters: true, hide: true, relief: true, rider: true, phones: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worn: true, wet: true, life: true, exits: true, fallen: true, tankmind: true } as unknown as LiveOpts;
  interface M { role: string; pose: string; x: number; y: number; v: number; fell?: number; job?: unknown; lv?: number }
  const town = (L: LiveBattle): Solid[] => {
    // (streets of houses built together, over the ground the two armies meet on)
    const f = L.sim.field, out: Solid[] = [];
    for (let y = f.h * 0.3; y < f.h * 0.7; y += 40) for (let x = 60; x < f.w - 60; x += 11) if (Math.floor(x / 11) % 6) out.push({ x, y, yaw: 0, long: 11, deep: 9 });
    return out;
  };
  const end = (L: LiveBattle): string => JSON.stringify({ t: L.sim.t, over: L.sim.over, units: L.sim.allBlocks().map((u) => [u.id, u.state, u.str, u.x, u.y, u.figures]) });

  it('draws nobody going faster than he could, and few inside a house, and is the same fight', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), D = L.drill as unknown as { squads: Map<number, { u: { state: string }; men: M[]; veh: M[] }> };
    const solids = town(L), boxes = solids.map((q) => box(q.x, q.y, q.long, q.deep, q.yaw));
    expect(L.solids(solids)).toBe(solids.length);
    const was = new Map<M, [number, number, string]>();
    let fast = 0, steps = 0, inn = 0, seen = 0, most = 0;
    while (!L.sim.over && L.sim.t < 150 - 1e-6) {
      L.tick(0.1, 1);
      for (const sq of D.squads.values()) for (const m of [...sq.men, ...sq.veh]) {
        const p = was.get(m), veh = m.role === 'tank' || m.role === 'lorry' || m.role === 'gun';
        if (p && p[2] !== 'mounted' && m.fell === undefined && m.pose !== 'mounted' && !m.job && m.lv === undefined && sq.u.state !== 'lost') {
          const v = Math.hypot(m.x - p[0], m.y - p[1]) / 0.1;
          steps++;
          // (hulls that touch are eased apart, half a metre a step at the most)
          if (v > (veh ? 23.5 : 15.5)) { fast++; most = Math.max(most, v); }
          if (Math.round(L.sim.t * 10) % 10 === 0) { seen++; if (inside(boxes, m.x, m.y)) inn++; }
        }
        was.set(m, [m.x, m.y, m.pose]);
      }
    }
    expect(steps).toBeGreaterThan(100000);
    expect(fast, `faster than he could, the fastest ${most.toFixed(0)} m/s`).toBeLessThan(steps * 1e-5);
    expect(inn / seen).toBeLessThan(0.004);
    const bare = livePiece('prokhorovka-1943', 14, ROWS);
    (bare.sim as unknown as { drill: unknown }).drill = null;
    while (!bare.sim.over && bare.sim.t < 150 - 1e-6) bare.tick(0.1, 1);
    expect(end(L)).toBe(end(bare));
  }, 240000);
});
