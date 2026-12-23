// Vehicles' ways (the tanks helper's route halves of GROUND-4 and GROUND-6): a tank, half-track, lorry, car or gun
// drawn in a live battle goes through a hedge by a gap in it and never stands on its bank (Normandy: "tanks drive
// straight through Normandy's hedgerow banks"), and goes round the river and over a bridge, never through the water
// beside it ("tanks drive through the river beside the bridge"). Looks only: a battle ends the very same with the
// drill off or on. Where the 3D game hands over its bridges' decks as drawn (Brian, 23 December 2026: "the tanks are
// driving in the water", "they should only go over bridges"), they cross on those alone: the rules' bridge is a square
// 25 m wide, and the river is drawn under all of it but a deck 6 to 16 m wide.
import { describe, expect, it } from 'vitest';
import { livePiece, liveTicket, type LiveBattle } from '../src/battle/land/live';
import { customLook } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { GROUNDS } from '../src/battle/land/field';
import { DRILL } from '../src/battle/land/drill';

const UPTO = 200;
// (his rows on, as the playtest ran them, and tanks with minds of their own as they ship)
const ROWS = {
  me: null, platoons: true, staff: true, radio: true, hide: true, armour: true, names: true, relief: true, rider: true, cutters: true,
  phones: true, patrol: true, captured: true, worn: true, wrecks: true, wet: true, blast: true, escort: true, trucks: true, mech: true,
  spg: true, td: true, cars: true, aa: true, light: true, tankmind: true,
};

interface InMan { k: number; j?: number; role: string; pose: string; x: number; y: number; face: number; fell?: number; ml?: string }
interface InSquad { u: { id: number; state: string; figures: number }; men: InMan[]; veh: InMan[] }
const HULLS = (DRILL as unknown as { hulls: { tank: [number, number]; lorry: [number, number]; gun: [number, number]; models: Record<string, [number, number]> } }).hulls;

/** The river battle: a GER v FRA mix on Pomorze's ground with the Meuse across it and its bridge standing (the playtester's Sedan). */
function river(seed: number, drill = true): LiveBattle {
  const look = customLook({ domain: 'land', place: 'pomorze', size: 'great', role: 'att', seed, me: { nat: 'GER', kit: 3, buys: { inf: 2, arm: 1, art: 1 } }, them: { nat: 'FRA', kit: 3, buys: { inf: 2, arm: 1, art: 1 } } } as never) as unknown as { ticket: { place: Record<string, unknown> }; live: Record<string, unknown> };
  look.ticket.place = { ...look.ticket.place, river: 'Meuse', bridgeDown: false };
  const L = liveTicket(look.ticket as never, { ...look.live, ...ROWS } as never);
  if (!drill) (L.sim as unknown as { drill: unknown }).drill = null;
  return L;
}

/** The river battle's bridges as the 3D game lays them (LandField::Decks): over each of the rules' bridges a deck `half` metres either side of its middle, 10 m back from the water on each bank. */
function decksOf(L: LiveBattle, half: number, blown = false): { ax: number; ay: number; bx: number; by: number; half: number; blown?: boolean }[] {
  const f = L.sim.field, seen = new Set<number>(), out = [];
  for (let i = 0; i < f.ground.length; i++) {
    if (seen.has(i) || !['bridge', 'blown'].includes(GROUNDS[f.ground[i]])) continue;
    const cells = [i], c = i % f.cols;
    for (let j = i + f.cols; ['bridge', 'blown'].includes(GROUNDS[f.ground[j]]); j += f.cols) cells.push(j);
    cells.forEach((j) => seen.add(j));
    const x = (c + 0.5) * f.cell, r0 = Math.floor(i / f.cols), r1 = r0 + cells.length;
    out.push({ ax: x, ay: r0 * f.cell - 10, bx: x, by: r1 * f.cell + 10, half, ...(blown ? { blown: true } : {}) });
  }
  return out;
}

/** Normandy with hedge lines across the whole field every 150 m, each with a gateway every 100 m along it. */
function hedged(seed: number, drill = true): { L: LiveBattle; hedges: [number, number][][]; gates: { x: number; y: number; width: number }[] } {
  const L = livePiece('normandy-1944', seed, ROWS as never);
  const f = L.sim.field, hedges: [number, number][][] = [], gates: { x: number; y: number; width: number; yaw: number; kind: string }[] = [];
  for (let y = 150; y < f.h - 50; y += 150) {
    hedges.push([[0, y], [f.w, y]]);
    for (let x = 50; x < f.w; x += 100) gates.push({ x, y, width: 3.2, yaw: 0, kind: 'gate' });
  }
  expect(L.hedges(hedges.map((points) => ({ kind: 'hedgerow', points })) as never, gates)).toBe(true);
  if (!drill) (L.sim as unknown as { drill: unknown }).drill = null;
  return { L, hedges, gates };
}

/** Every vehicle standing drawn, as the 3D game draws them: her centre and half width. */
function vehicles(L: LiveBattle): [InMan, number][] {
  const out: [InMan, number][] = [];
  for (const sq of (L.drill as unknown as { squads: Map<number, InSquad> }).squads.values()) {
    if (sq.u.state === 'gone' || sq.u.state === 'withdrawn') continue;
    const half = (m: InMan): number => (HULLS.models[(m.ml ?? '').split('|')[0]] ?? (m.role === 'lorry' ? HULLS.lorry : m.role === 'gun' ? HULLS.gun : HULLS.tank))[1] / 2;
    for (const m of sq.men) if ((m.role === 'tank' || m.role === 'gun') && m.fell === undefined && (m.j !== undefined || m.k < sq.u.figures)) out.push([m, half(m)]);
    for (const v of sq.veh) if (v.fell === undefined) out.push([v, half(v)]);
  }
  return out;
}

const result = (L: LiveBattle): string => {
  const sim = L.sim;
  return JSON.stringify({ over: sim.over, t: sim.t, log: sim.log, units: sim.units.map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged]) });
};

describe("vehicles' ways: through the gaps in the hedges and over the bridges (GROUND-4, GROUND-6)", () => {
  it('fights the very same battle with the drill off or on, river and hedges', () => {
    const decked = river(11);
    expect(decked.decks(decksOf(decked, 4.8))).toBeGreaterThan(0);
    for (const [a, b] of [[river(11, false), river(11)], [river(11, false), decked], [hedged(11, false).L, hedged(11).L]]) {
      for (const L of [a, b]) while (!L.sim.over && L.sim.t < 120 - 1e-6) L.tick(0.1, 1);
      expect(result(b)).toBe(result(a));
    }
  });

  it('draws no vehicle in the river: over the bridge, never through the water beside it (GROUND-6)', () => {
    for (const seed of [11, 12]) {
      const L = river(seed), f = L.sim.field;
      let samples = 0, wet = 0, over = 0;
      for (let i = 0; !L.sim.over && L.sim.t < UPTO - 1e-6; i++) {
        L.tick(0.1, 1);
        if (i % 2) continue;
        for (const [m] of vehicles(L)) {
          const c = Math.min(f.cols - 1, Math.max(0, Math.floor(m.x / f.cell))), r = Math.min(f.rows - 1, Math.max(0, Math.floor(m.y / f.cell)));
          const g = GROUNDS[f.ground[r * f.cols + c]];
          samples++;
          if (g === 'water' || g === 'blown') wet++;
          if (g === 'bridge') over++;
        }
      }
      // (before: 2.7% to 3.4% of the vehicle samples in the water, seeds 11 to 13; a vehicle's middle a metre into the
      // river's edge cell still counts)
      expect(samples).toBeGreaterThan(10000);
      expect(over).toBeGreaterThan(0);
      expect(wet / samples).toBeLessThan(0.002);
    }
  });

  it('takes every vehicle over the river on a deck as the 3D game drew it, and nowhere else', () => {
    // (a bridge of one lane, one of two, and none left standing)
    for (const [seed, half, blown] of [[11, 3.2, false], [12, 4.8, false], [11, 4.8, true]] as [number, number, boolean][]) {
      const L = river(seed), f = L.sim.field, decks = decksOf(L, half, blown);
      expect(decks.length).toBeGreaterThan(0);
      expect(L.decks(decks)).toBe(blown ? 0 : decks.length);
      const river9 = (x: number, y: number): boolean => [[0, 0], [9, 0], [-9, 0], [0, 9], [0, -9]].some(([dx, dy]) => {
        const c = Math.floor((x + dx) / f.cell), r = Math.floor((y + dy) / f.cell);
        return c >= 0 && r >= 0 && c < f.cols && r < f.rows && ['water', 'blown', 'bridge'].includes(GROUNDS[f.ground[r * f.cols + c]]);
      });
      let samples = 0, wet = 0, over = 0, thrown = 0;
      const was = new Map<InMan, [number, number]>();
      for (let i = 0; !L.sim.over && L.sim.t < UPTO - 1e-6; i++) {
        L.tick(0.1, 1);
        for (const [m] of vehicles(L)) {
          samples++;
          const deck = !blown && decks.some((d) => Math.abs(m.x - d.ax) < half && m.y > d.ay - 1 && m.y < d.by + 1), in9 = river9(m.x, m.y);
          if (in9 && deck) over++;
          if (in9 && !deck) wet++;
          const w = was.get(m);
          if (w && Math.hypot(w[0] - m.x, w[1] - m.y) > 20 && decks.some((d) => (w[1] < d.ay) !== (m.y < d.ay) && (w[1] < d.by) !== (m.y < d.by))) thrown++;
          was.set(m, [m.x, m.y]);
        }
      }
      expect(samples).toBeGreaterThan(20000);
      if (!blown) expect(over).toBeGreaterThan(0);
      expect(wet / samples, `seed ${seed}, half ${half}: ${wet} of ${samples}`).toBeLessThan(0.0005);
      expect(thrown).toBe(0);
    }
  });

  it('takes every vehicle through a hedge by a gap in it, and stands none on a bank (GROUND-4)', () => {
    const { L, hedges, gates } = hedged(11);
    let samples = 0, onBank = 0, crossings = 0, atGap = 0;
    const was = new Map<InMan, number>();
    for (let i = 0; !L.sim.over && L.sim.t < UPTO - 1e-6; i++) {
      L.tick(0.1, 1);
      if (i % 2) continue;
      // (the gaps: the gateways, and the gaps the hedge cutters have cut open)
      const gaps = [...gates, ...L.sim.cuts.filter((c) => c.open)];
      for (const [m, half] of vehicles(L)) {
        samples++;
        const line = hedges.find((h) => Math.abs(m.y - h[0][1]) < half + 0.5);
        if (line && !gaps.some((g) => Math.abs(g.y - line[0][1]) < 2 && Math.abs(g.x - m.x) < g.width / 2 + 2.5)) onBank++;
        // (which field she is in: a change is a hedge crossed, at a gap where one is within 5 m of her)
        const field = Math.floor(m.y / 150), before = was.get(m);
        if (before !== undefined && before !== field) { crossings++; if (gaps.some((g) => Math.abs(g.x - m.x) < 5 && Math.abs(g.y - Math.max(before, field) * 150) < 2)) atGap++; }
        was.set(m, field);
      }
    }
    // (before: 1.1% of the vehicle samples on a bank, and 31% of the crossings at a gap)
    expect(samples).toBeGreaterThan(10000);
    expect(onBank / samples).toBeLessThan(0.001);
    expect(crossings).toBeGreaterThan(10);
    expect(atGap / crossings).toBeGreaterThan(0.9);
  });
});
