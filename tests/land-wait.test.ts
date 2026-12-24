// Tanks and lorries of the drawn battle that stood still for no good reason (src/battle/land/drill.ts), 23 December 2026:
// in eight battles 956 vehicle seconds of standing over 5 s with the engine in gear, one tank 159 s in the middle of a
// firefight. Three causes, each mended: two vehicles whose places lay behind each other each waited for the other (steer);
// a machine gunner at work in a tank's way stepped aside and went straight back to his gun, over and over (clearOfVehicles,
// steer); a lorry that drove on to the last of her men stood against the first, who were climbing in (board). And two more
// the same evening: a wreck that lay on a corner of her way counted as one standing on her place (a lorry past the bridge
// at Vinnitsa, 21 s), and a way round a house that took no notice of the next house behind it, or of a wreck beside it.
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle } from '../src/battle/land/live';

const ROWS = { me: null, setup: false, cutters: true, hide: true, relief: true, rider: true, phones: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worked: true, bearers: true, armour: true, staff: true, tankmind: true, life: true, exits: true, ownkit: true, fallen: true, sight: true, pierce: true, longshot: true, runs: true, crossing: true } as never;
interface M { role: string; pose: string; x: number; y: number; v: number; face: number; fell?: number; lv?: number; lvOut?: boolean; lined?: boolean; deck?: unknown }
interface Sq { u: { id: number; side: string; state: string }; men: M[]; veh: M[] }
const DRIVES = new Set(['drive', 'reverse']);

/** The battle fought to its end: the longest any vehicle stood with her pose and pace of one on the move, and how long all did over 5 s. */
function stands(L: LiveBattle): { most: number; who: string; sum: number; steps: number } {
  const D = L.drill as unknown as { squads: Map<number, Sq>; stands(sq: Sq, m: M): boolean }, at = new Map<M, [number, number, number]>();
  let most = 0, who = '', sum = 0, steps = 0;
  while (!L.sim.over) {
    L.tick(0.1, 1);
    const t = L.sim.t;
    for (const sq of D.squads.values()) for (const m of [...sq.men, ...sq.veh]) {
      if (m.role !== 'tank' && m.role !== 'lorry') continue;
      if (m.fell !== undefined || m.lvOut || (m.lv === undefined && !D.stands(sq, m)) || !DRIVES.has(m.pose) || !(m.v > 0.3) || m.lined || m.deck) { at.delete(m); continue; }
      steps++;
      const h = at.get(m);
      if (!h || Math.hypot(m.x - h[0], m.y - h[1]) > 0.6) { at.set(m, [m.x, m.y, t]); continue; }
      const s = t - h[2];
      if (s > 5) sum += 0.1;
      if (s > most) { most = s; who = `${m.role} of ${sq.u.side} ${sq.u.id} at ${t.toFixed(0)} s, ${m.x.toFixed(0)}, ${m.y.toFixed(0)}`; }
    }
  }
  return { most, who, sum, steps };
}

describe('nobody at the wheel waits for nothing', () => {
  // (before the mends: 52 s, 159 s and 22 s the longest)
  for (const seed of [14, 23, 9]) it(`Normandy, seed ${seed}: a vehicle told to drive drives`, () => {
    const s = stands(livePiece('normandy-1944', seed, ROWS));
    expect(s.steps).toBeGreaterThan(5000);
    expect(s.most, `the longest: ${s.who}`).toBeLessThan(8);
    expect(s.sum).toBeLessThan(10);
  });

  it('a wreck by the corner of a house: she goes round both, and wedges herself in between neither', () => {
    for (const [blk, off] of [[1, 0], [3, 1.5], [5, 2.5], [1, 3.5], [3, 3.5]]) {
      const L = livePiece('prokhorovka-1943', 14, ROWS), D = L.drill as unknown as { squads: Map<number, { men: (M & { spot: [number, number] })[] }> };
      while (L.sim.t < 2) L.tick(0.1, 1);
      // (a house 14 by 9 m square across a tank's way 25 m on, a burnt-out tank by each of its corners, 'off' metres further out than she would turn it)
      const tanks = (id: number) => D.squads.get(id)!.men.filter((m) => m.role === 'tank'), m = tanks(blk)[0], wrecks = tanks(17), way = Math.atan2(m.spot[0] - m.x, m.spot[1] - m.y);
      const h = { x: m.x + Math.sin(way) * 25, y: m.y + Math.cos(way) * 25, yaw: Math.atan2(-Math.sin(way), Math.cos(way)), long: 14, deep: 9 }, c = Math.cos(h.yaw), s = Math.sin(h.yaw);
      expect(L.solids([h])).toBe(1);
      [[1, 1], [1, -1], [-1, 1], [-1, -1]].forEach(([a, b], i) => {
        const w = wrecks[i], u = a * (9.7 + off), v = b * 7.2;
        w.x = h.x + u * c - v * s; w.y = h.y + u * s + v * c; w.spot = [w.x, w.y]; w.fell = 0; w.pose = 'down'; w.v = 0;
      });
      let at = [m.x, m.y, L.sim.t], most = 0;
      while (L.sim.t < 20) {
        L.tick(0.1, 1);
        if (Math.hypot(m.x - at[0], m.y - at[1]) > 0.6) at = [m.x, m.y, L.sim.t];
        most = Math.max(most, L.sim.t - at[2]);
      }
      // (before: 5 to 9 s)
      expect(most, `block ${blk}, ${off} m`).toBeLessThan(2.5);
      expect(Math.hypot(m.x - h.x, m.y - h.y), `block ${blk}, ${off} m`).toBeGreaterThan(60);
    }
  });

  it('no tank takes the ground under a wreck for her place in the line', () => {
    // (Normandy, seed 3: she backed and turned before one for two minutes, till the battle was over)
    const L = livePiece('prokhorovka-1943', 14, ROWS), D = L.drill as unknown as { squads: Map<number, { u: { x: number; y: number }; men: M[] }>; seek(sq: unknown, m: M, p: [number, number], dir: [number, number], mates: M[]): { x: number; y: number } };
    while (L.sim.t < 2) L.tick(0.1, 1);
    let n = 0;
    for (const sq of D.squads.values()) {
      const tanks = sq.men.filter((m) => m.role === 'tank');
      if (tanks.length < 2) continue;
      const w = tanks[1], p: [number, number] = [sq.u.x, sq.u.y];
      w.fell = 0; w.pose = 'down'; w.v = 0; w.x = p[0]; w.y = p[1];
      const at = D.seek(sq, tanks[0], p, [0, 1], sq.men);
      n++;
      expect(Math.hypot(at.x - w.x, at.y - w.y)).toBeGreaterThan(5.5);
    }
    expect(n).toBeGreaterThan(5);
  });

  it('her way among the big trees never leads through a house', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), D = L.drill as unknown as { squads: Map<number, { men: (M & { wind?: { pts: [number, number][]; to: [number, number]; thru: Set<number> } })[] }>; wind(sq: unknown, m: M, to: [number, number]): [number, number] | null };
    const sq = D.squads.get(1)!, m = sq.men.find((q) => q.role === 'tank')!;
    // (Pomerania: a house right before her, the corner she makes for on her right, a big tree behind her and one by the corner; the point she
    // still had from before lay beyond the house, and she stood pushing at its wall)
    m.x = 1005; m.y = 805.3; m.pose = 'drive'; m.v = 8;
    expect(L.solids([{ x: 1000, y: 800, yaw: 0, long: 11, deep: 6.6 }])).toBe(1);
    expect(L.trunks([1007.3, 806.4, 0.24, 0.2, 995, 806, 0.24, 0.2])).toBe(2);
    m.wind = { pts: [[1005, 795], [991.8, 806.2]], to: [991.8, 806.2], thru: new Set() };
    const p = D.wind(sq, m, [991.8, 806.2]);
    expect(p).not.toBeNull();
    for (let k = 0; k <= 20; k++) { const x = m.x + ((p![0] - m.x) * k) / 20, y = m.y + ((p![1] - m.y) * k) / 20; expect(Math.abs(x - 1000) < 5.5 && Math.abs(y - 800) < 3.3, `${x}, ${y}`).toBe(false); }
  });
});
