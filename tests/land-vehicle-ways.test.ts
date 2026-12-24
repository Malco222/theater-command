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

/** The river battle: a GER v FRA mix on Pomorze's ground with the Meuse across it and its bridge standing, or blown (the playtester's Sedan). */
function river(seed: number, drill = true, bridgeDown = false): LiveBattle {
  const look = customLook({ domain: 'land', place: 'pomorze', size: 'great', role: 'att', seed, me: { nat: 'GER', kit: 3, buys: { inf: 2, arm: 1, art: 1 } }, them: { nat: 'FRA', kit: 3, buys: { inf: 2, arm: 1, art: 1 } } } as never) as unknown as { ticket: { place: Record<string, unknown> }; live: Record<string, unknown> };
  look.ticket.place = { ...look.ticket.place, river: 'Meuse', bridgeDown };
  const L = liveTicket(look.ticket as never, { ...look.live, ...ROWS } as never);
  if (!drill) (L.sim as unknown as { drill: unknown }).drill = null;
  return L;
}

interface TestDeck { ax: number; ay: number; bx: number; by: number; half: number; blown?: boolean }
const RIVER = new Set(['water', 'blown', 'bridge']);

/** The river battle's bridges as the 3D game lays them (LandField::Decks): over each of the rules' bridges (its squares, side by side or corner to corner) one straight deck `half` metres either side of its middle, from 10 m back from the water on one bank to 10 m back on the other. */
function decksOf(L: LiveBattle, half: number, blown = false): TestDeck[] {
  const f = L.sim.field, seen = new Set<number>(), out: TestDeck[] = [];
  const spans = (i: number): boolean => ['bridge', 'blown'].includes(GROUNDS[f.ground[i]]);
  for (let i = 0; i < f.ground.length; i++) {
    if (seen.has(i) || !spans(i)) continue;
    const cells = [i];
    seen.add(i);
    for (const j of cells) for (let dr = -1; dr <= 1; dr++) for (let dc = -1; dc <= 1; dc++) {
      const k = j + dr * f.cols + dc;
      if (Math.abs((k % f.cols) - (j % f.cols)) <= 1 && k >= 0 && k < f.ground.length && spans(k) && !seen.has(k)) { seen.add(k); cells.push(k); }
    }
    const row = (j: number): number => Math.floor(j / f.cols), rows = cells.map(row), r0 = Math.min(...rows), r1 = Math.max(...rows);
    const mid = (r: number): number => { const cs = cells.filter((j) => row(j) === r).map((j) => ((j % f.cols) + 0.5) * f.cell); return cs.reduce((a, b) => a + b, 0) / cs.length; };
    // (on along the line between its two end squares' middles till the river is 10 m behind)
    const [x0, y0, x1, y1] = [mid(r0), (r0 + 0.5) * f.cell, mid(r1), (r1 + 0.5) * f.cell], l = Math.hypot(x1 - x0, y1 - y0) || 1, ux = l > 1 ? (x1 - x0) / l : 0, uy = l > 1 ? (y1 - y0) / l : 1;
    const back = (x: number, y: number, s: number): [number, number] => { let e = 0; while (e < 100 && RIVER.has(GROUNDS[f.ground[Math.floor((y + uy * s * e) / f.cell) * f.cols + Math.floor((x + ux * s * e) / f.cell)]])) e++; return [x + ux * s * (e + 10), y + uy * s * (e + 10)]; };
    const [ax, ay] = back(x0, y0, -1), [bx, by] = back(x1, y1, 1);
    out.push({ ax, ay, bx, by, half, ...(blown ? { blown: true } : {}) });
  }
  return out;
}

/** Grown trees on both banks, one each 9 m or so in a belt 90 m deep, none on the ways onto the bridges. */
function banks(L: LiveBattle, decks: TestDeck[]): number[] {
  const f = L.sim.field, out: number[] = [], wetAt = (x: number, y: number): boolean => x >= 0 && y >= 0 && x < f.w && y < f.h && RIVER.has(GROUNDS[f.ground[Math.floor(y / f.cell) * f.cols + Math.floor(x / f.cell)]]);
  let s = 77;
  const luck = (): number => (s = (s * 16807) % 2147483647) / 2147483647;
  for (let y = 5; y < f.h; y += 9) for (let x = 5; x < f.w; x += 9) {
    const X = x + (luck() - 0.5) * 5, Y = y + (luck() - 0.5) * 5;
    if (wetAt(X, Y) || !(wetAt(X, Y + 90) || wetAt(X, Y - 90) || wetAt(X, Y + 45) || wetAt(X, Y - 45))) continue;
    if (decks.some((d) => { const dx = d.bx - d.ax, dy = d.by - d.ay, l = Math.hypot(dx, dy), a = ((X - d.ax) * dx + (Y - d.ay) * dy) / l; return a > -25 && a < l + 25 && Math.abs((X - d.ax) * dy - (Y - d.ay) * dx) / l < 12; })) continue;
    out.push(X, Y, 0.45, 0.36);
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

  it('never pulls a tank into the river after a block that went on without her where no bridge stands', () => {
    // (Vinnitsa, June 1944, its one bridge blown: her block 340 m off on the far bank and still going, and at the ring
    // round it she was drawn after it, half a metre a step, 4 s in the water)
    const L = livePiece('prokhorovka-1943', 14, ROWS as never), f = L.sim.field, r0 = Math.floor(f.rows / 2), y0 = r0 * f.cell;
    f.ground.fill(GROUNDS.indexOf('open'));
    for (let c = 0; c < f.cols; c++) f.ground[r0 * f.cols + c] = GROUNDS.indexOf(c === 20 ? 'blown' : 'water');
    expect(L.decks([{ ax: 20.5 * f.cell, ay: y0, bx: 20.5 * f.cell, by: y0 + f.cell, half: 3, blown: true }])).toBe(0);
    const D = L.drill as unknown as { squads: Map<number, { u: { x: number; y: number; w: number; d: number }; men: InMan[] }>; ford: { wet(x: number, y: number): boolean }; ring(sq: unknown, m: InMan, extra: number): void };
    const sq = [...D.squads.values()].find((q) => q.men.some((m) => m.role === 'tank'))!, m = sq.men.find((q) => q.role === 'tank')!, u = sq.u;
    m.x = 1200; m.y = y0 - 25;
    expect(D.ford.wet(m.x, m.y)).toBe(false);
    u.x = 1200; u.y = m.y + Math.hypot(u.w / 2 + 70, u.d / 2 + 70);
    for (let i = 0; i < 1500; i++) {
      u.y = Math.min(f.h, u.y + 0.4);
      D.ring(sq, m, 0);
      if (D.ford.wet(m.x, m.y)) throw new Error(`in the river after ${i} steps, at ${m.y - y0} m from its edge`);
    }
  });

  it('takes every vehicle over the river on a deck as the 3D game drew it, and nowhere else', () => {
    // (a bridge of one lane, one of two that runs slantwise, and one blown, in the rules as on the 3D field; and the slantwise
    // one among big trees on both banks, which they go round without going into the water: bigtrees)
    for (const [seed, half, blown, trees] of [[11, 3.2, false, false], [12, 4.8, false, false], [11, 4.8, true, false], [12, 4.8, false, true]] as [number, number, boolean, boolean][]) {
      const L = river(seed, true, blown), f = L.sim.field, decks = decksOf(L, half, blown);
      expect(decks.length).toBeGreaterThan(0);
      expect(L.decks(decks)).toBe(blown ? 0 : decks.length);
      const trunks = trees ? banks(L, decks) : [];
      if (trees) { expect(trunks.length / 4).toBeGreaterThan(200); expect(L.trunks(trunks)).toBe(trunks.length / 4); }
      // (the river as drawn: its squares and up to 9 m past them)
      const river9 = (x: number, y: number): boolean => [[0, 0], [9, 0], [-9, 0], [0, 9], [0, -9]].some(([dx, dy]) => {
        const c = Math.floor((x + dx) / f.cell), r = Math.floor((y + dy) / f.cell);
        return c >= 0 && r >= 0 && c < f.cols && r < f.rows && RIVER.has(GROUNDS[f.ground[r * f.cols + c]]);
      });
      // (how far along a deck a place is, 0 to 1, and how far off its middle)
      const on = (d: TestDeck, x: number, y: number): [number, number] => { const dx = d.bx - d.ax, dy = d.by - d.ay, l2 = dx * dx + dy * dy; return [((x - d.ax) * dx + (y - d.ay) * dy) / l2, Math.abs((x - d.ax) * dy - (y - d.ay) * dx) / Math.sqrt(l2)]; };
      let samples = 0, wet = 0, over = 0, thrown = 0;
      const was = new Map<InMan, [number, number]>(), last = new Map<InMan, [number, number, number, number]>(), shook = new Map<InMan, number>();
      for (let i = 0; !L.sim.over && L.sim.t < UPTO - 1e-6; i++) {
        L.tick(0.1, 1);
        // (a step back over the last one, each 10 cm and more: on the bank of a river no bridge led over they shook to and fro)
        for (const [m] of vehicles(L)) {
          const p = last.get(m), dx = p ? m.x - p[0] : 0, dy = p ? m.y - p[1] : 0;
          if (p && Math.hypot(dx, dy) > 0.1 && Math.hypot(p[2], p[3]) > 0.1 && dx * p[2] + dy * p[3] < -0.7 * Math.hypot(dx, dy) * Math.hypot(p[2], p[3])) shook.set(m, (shook.get(m) ?? 0) + 1);
          last.set(m, [m.x, m.y, dx, dy]);
        }
        if (i % 2) continue;
        for (const [m] of vehicles(L)) {
          samples++;
          const deck = !blown && decks.some((d) => { const [a, v] = on(d, m.x, m.y); return v < half && a > -0.02 && a < 1.02; }), in9 = river9(m.x, m.y);
          if (in9 && deck) over++;
          if (in9 && !deck) wet++;
          const w = was.get(m);
          if (w && Math.hypot(w[0] - m.x, w[1] - m.y) > 20 && decks.some((d) => (on(d, w[0], w[1])[0] < 0) !== (on(d, m.x, m.y)[0] < 0) && (on(d, w[0], w[1])[0] < 1) !== (on(d, m.x, m.y)[0] < 1))) thrown++;
          was.set(m, [m.x, m.y]);
        }
      }
      expect(samples).toBeGreaterThan(10000);
      if (!blown) expect(over).toBeGreaterThan(0);
      expect(wet / samples, `seed ${seed}, half ${half}${trees ? ', trees' : ''}: ${wet} of ${samples}`).toBeLessThan(0.0005);
      expect(thrown).toBe(0);
      expect(Math.max(0, ...shook.values()), `seed ${seed}, ${blown ? 'blown' : 'standing'}${trees ? ', trees' : ''}: steps back and forth`).toBeLessThan(60);
    }
  });

  it('takes them round a wreck at the end of a bridge, and past one on it, never through it', () => {
    // (the first to come that far along the way onto the bridge, or along the bridge, burns out there: at Vinnitsa those behind it
    // drove straight through a burning tank for 40 vehicle-seconds)
    for (const [seed, at] of [[12, 1], [13, 45]] as [number, number][]) {
      const L = river(seed), D = L.drill as unknown as { ford: { along(k: number, dir: 1 | -1, x: number, y: number): [number, number] } };
      expect(L.decks(decksOf(L, 4.8))).toBeGreaterThan(0);
      let hulk: (InMan & { deck?: [number, 1 | -1, number] }) | undefined, past = 0, through = 0, samples = 0;
      const short = new Set<InMan>();
      while (!L.sim.over && L.sim.t < 260 - 1e-6) {
        L.tick(0.1, 1);
        const all = vehicles(L).map(([m]) => m) as (InMan & { deck?: [number, 1 | -1, number] })[];
        if (!hulk) {
          hulk = all.find((m) => m.role === 'tank' && m.deck && D.ford.along(m.deck[0], m.deck[1], m.x, m.y)[0] >= at && D.ford.along(m.deck[0], m.deck[1], m.x, m.y)[0] < at + 3);
          if (hulk) { hulk.fell = L.sim.t; hulk.pose = 'wreck'; }
          continue;
        }
        for (const m of all) {
          if (!m.deck) continue;
          const [k, dir] = m.deck, s = D.ford.along(k, dir, m.x, m.y)[0], w = D.ford.along(k, dir, hulk.x, hulk.y)[0];
          samples++;
          if (Math.hypot(m.x - hulk.x, m.y - hulk.y) < 2) through++;
          if (s < w - 4) short.add(m);
          else if (s > w + 4 && short.delete(m)) past++;
        }
      }
      expect(past, `seed ${seed}: past the wreck`).toBeGreaterThan(4);
      expect(through, `seed ${seed}: through the wreck, of ${samples}`).toBe(0);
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
