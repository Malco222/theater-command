// Big trees (release 2, the switch "bigtrees"; Brian, 22 December 2026: "can tansk really navigate through trees", then
// "keep going" to going round the big ones): a drawn vehicle goes round a trunk too thick for her to push over, and never
// stands on one; the thin ones, hedges and fences she flattens as before. Looks only: a battle ends the very same with the
// trees told or not, and without them every man and vehicle is drawn as ever. The 3D game's own half (LandTopple.cpp: what
// goes over) has the same limit, held together with the rules' here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle } from '../src/battle/land/live';
import { GROUNDS } from '../src/battle/land/field';
import { DRILL } from '../src/battle/land/drill';
import { FELLS, Trunks, type Going } from '../src/battle/land/trunks';

const ROWS = {
  me: null, setup: false, platoons: true, staff: true, armour: true, cutters: true, blast: true, escort: true, trucks: true, mech: true,
  spg: true, td: true, cars: true, aa: true, light: true, tankmind: true, life: true, exits: true, sight: true, crossing: true, ownpace: true,
};
const K = (DRILL as unknown as { trunks: { tracks: number; size: number; least: number; most: number; wheels: number; soft: string[]; going: Going } }).trunks;
const GO: Going = { ...K.going };

/** Trees in every wood of a battle's field: one each 5 m or so, two in three of them grown (90 cm at the foot), the rest young. */
function planted(L: LiveBattle): number[] {
  const f = L.sim.field, out: number[] = [];
  let s = 77;
  const luck = (): number => (s = (s * 16807) % 2147483647) / 2147483647;
  for (let y = 2.5; y < f.h; y += 5) for (let x = 2.5; x < f.w; x += 5) {
    const X = x + (luck() - 0.5) * 2.4, Y = y + (luck() - 0.5) * 2.4, big = luck() < 0.67;
    const c = Math.min(f.cols - 1, Math.max(0, Math.floor(X / f.cell))), r = Math.min(f.rows - 1, Math.max(0, Math.floor(Y / f.cell)));
    if (GROUNDS[f.ground[r * f.cols + c]] === 'woods') out.push(X, Y, big ? 0.45 : 0.12, big ? 0.36 : 0.08);
  }
  return out;
}

interface InMan { role: string; pose: string; x: number; y: number; face: number; v: number; fell?: number; ml?: string }
interface InDrill {
  trunks: Trunks | null; squads: Map<number, { u: { id: number; state: string }; men: InMan[]; veh: InMan[] }>;
  stands(sq: unknown, m: InMan): boolean; hullOf(sq: unknown, m: InMan): [number, number]; hullFace(m: InMan): number; pushes(sq: unknown, m: InMan): number;
}
const drillOf = (L: LiveBattle): InDrill => L.drill as unknown as InDrill;

/** Every vehicle on the field as it is drawn: her place, her hull and what she can push over. */
function hulls(L: LiveBattle, each: (m: InMan, long: number, wide: number, face: number, lim: number) => void): void {
  const D = drillOf(L);
  for (const sq of D.squads.values()) {
    if (sq.u.state === 'gone' || sq.u.state === 'withdrawn') continue;
    for (const m of [...sq.men, ...sq.veh]) if (['tank', 'lorry', 'gun'].includes(m.role) && m.fell === undefined && D.stands(sq, m)) each(m, ...D.hullOf(sq, m), D.hullFace(m), D.pushes(sq, m));
  }
}

const result = (L: LiveBattle): string => {
  const sim = L.sim;
  return JSON.stringify({ over: sim.over, t: sim.t, log: sim.log, units: sim.units.map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged]) });
};
const drawn = (L: LiveBattle): string => {
  const out: string[] = [];
  for (const sq of drillOf(L).squads.values()) for (const m of [...sq.men, ...sq.veh]) out.push(`${m.x},${m.y},${m.face},${m.pose}`);
  return out.join(';');
};

describe('big trees: the vehicles go round what they cannot push over', () => {
  // (Prokhorovka's vehicles come to its woods after two minutes)
  for (const [key, seed, upto] of [['normandy-1944', 11, 100], ['prokhorovka-1943', 12, 160]] as const) {
    it(`ends the battle the very same, and keeps the vehicles off the trunks without anyone stuck (${key})`, () => {
      const run = (told: boolean): { L: LiveBattle; steps: number; inside: number; still: number; far: number; jumps: number } => {
        const L = livePiece(key, seed, ROWS as never), list = planted(L), mine = new Trunks(list, L.sim.field.w, L.sim.field.h);
        expect(mine.n).toBeGreaterThan(key === 'normandy-1944' ? 1000 : 100);
        if (told) expect(L.trunks(list)).toBe(mine.n);
        const last = new Map<InMan, [number, number]>();
        let steps = 0, inside = 0, still = 0, far = 0, jumps = 0;
        while (!L.sim.over && L.sim.t < upto - 1e-6) {
          L.tick(0.1, 1);
          hulls(L, (m, long, wide, face, lim) => {
            const p = last.get(m), d = p ? Math.hypot(m.x - p[0], m.y - p[1]) : 0;
            last.set(m, [m.x, m.y]);
            far += d;
            if (d > 2.5) jumps++;
            if (L.sim.t < 5) return;
            steps++;
            const T = told ? drillOf(L).trunks! : mine;
            // (one gone over under her, there being no way round, is no longer there)
            let on = false;
            for (const i of T.about(m.x, m.y, 4.5, lim)) {
              const dx = T.x[i] - m.x, dy = T.y[i] - m.y;
              if (Math.abs(dx * Math.sin(face) + dy * Math.cos(face)) < long / 2 && Math.abs(dx * Math.cos(face) - dy * Math.sin(face)) < wide / 2) on = true;
            }
            if (on) { inside++; if (d < 0.02) still++; }
          });
        }
        return { L, steps, inside, still, far, jumps };
      };
      const off = run(false), on = run(true);
      expect(result(on.L), key).toBe(result(off.L));
      // (with none told she drives through them and halts on them)
      expect(off.inside / off.steps, `${key} off`).toBeGreaterThan(0.001);
      expect(on.inside / on.steps, `${key} on`).toBeLessThan(Math.min(0.001, off.inside / off.steps / 3));
      expect(on.still / on.steps, `${key} standing on one`).toBeLessThan(0.0005);
      // Nobody is held up for good, nor put forward by a leap to make up for it.
      expect(on.far / off.far, `${key} driven`).toBeGreaterThan(0.93);
      expect(on.far / off.far, `${key} driven`).toBeLessThan(1.1);
      expect(on.jumps, `${key} leaps`).toBeLessThanOrEqual(off.jumps + 6);
    }, 240_000);
  }

  // Tanks whose block falls back, 30 m from their own edge: past trees that stand on it, and through a row of them with no gap.
  for (const [what, row] of [['trees on the edge', (x: number) => [[x - 1, 1.5], [x + 4, 2]]], ['a row with no gap', (x: number) => [-7, -4.6, -2.2, 0.2, 2.6, 5, 7.4].map((d) => [x + d, 14])]] as const) {
    it(`lets no tank that leaves the field be held up (${what})`, () => {
      const L = livePiece('normandy-1944', 11, ROWS as never), D = L.drill as unknown as { squads: Map<number, { u: { kind: string; side: string; state: string }; esc?: unknown; men: (InMan & { spot: [number, number]; lv?: number; lvOut?: true; lvDir?: number })[] }> }, f = L.sim.field;
      for (let i = 0; i < 10; i++) L.tick(0.1, 1);
      const list: number[] = [], blocks = [...D.squads.values()].filter((sq) => sq.u.kind === 'arm' && !sq.esc), tanks: { m: (typeof blocks)[0]['men'][0]; top: number; back: number }[] = [];
      // (two by two, near enough to touch on the way)
      let k = 0;
      for (const sq of blocks) for (const m of sq.men) if (m.role === 'tank' && m.fell === undefined) {
        const att = sq.u.side === 'att', at = 100 + Math.floor(k / 2) * 90 + (k % 2) * 5;
        k++;
        m.x = at; m.y = att ? 30 : f.h - 30; m.spot = [m.x, m.y]; m.face = att ? Math.PI : 0; m.v = 0; m.pose = 'halt';
        for (const [x, y] of row(at)) list.push(x, att ? y : f.h - y, 0.45, 0.36);
        tanks.push({ m, top: -Infinity, back: 0 });
      }
      expect(tanks.length).toBeGreaterThan(8);
      L.trunks(list);
      for (let i = 0; i < 300; i++) {
        for (const sq of blocks) sq.u.state = 'withdrawn';
        L.tick(0.1, 1);
        for (const q of tanks) if (q.m.lv !== undefined && !q.m.lvOut) { const on = q.m.y * q.m.lvDir!; q.top = Math.max(q.top, on); q.back = Math.max(q.back, q.top - on); }
      }
      expect(tanks.filter((q) => !q.m.lvOut).map((q) => [q.m.x, q.m.y]), 'still there after 30 s').toEqual([]);
      expect(Math.max(...tanks.map((q) => q.back)), 'turned back').toBeLessThan(3);
    }, 120_000);
  }

  it('draws everyone as ever where no trunks are told', () => {
    const [a, b] = [livePiece('normandy-1944', 5, ROWS as never), livePiece('normandy-1944', 5, ROWS as never)];
    expect(b.trunks([])).toBe(0);
    for (let i = 0; i < 400; i++) { a.tick(0.1, 1); b.tick(0.1, 1); if (i % 50 === 0) expect(drawn(b)).toBe(drawn(a)); }
  }, 60_000);

  it('finds the way round, through where there is none, and never by the river', () => {
    // A row of grown trees across her way, 2 m apart, with one gap of 6 m to the side.
    const row: number[] = [];
    for (let x = 0; x <= 100; x += 2) if (Math.abs(x - 58) > 3.1) row.push(x, 50, 0.4, 0.3);
    const T = new Trunks(row, 100, 100), w = T.way(50, 38, 50, 62, 1.6, 0.15, GO)!;
    expect(w.thru.size).toBe(0);
    let A: [number, number] = [50, 38], crossed = 0;
    for (const B of w.pts) {
      expect(T.leg(...A, ...B, 1.6 - 0.12, 0.15)).toBe(true);
      if ((A[1] - 50) * (B[1] - 50) <= 0 && A[1] !== B[1]) crossed = A[0] + ((50 - A[1]) / (B[1] - A[1])) * (B[0] - A[0]);
      A = B;
    }
    expect(Math.abs(crossed - 58)).toBeLessThan(1.3);
    expect(A).toEqual([50, 62]);
    // Every one young enough for her: straight on.
    expect(T.leg(50, 38, 50, 62, 1.6, 0.35)).toBe(true);
    // No gap at all: through, by as few as may be, and those go over as she comes well into them.
    const shut: number[] = [];
    for (let x = 0; x <= 100; x += 2) shut.push(x, 50, 0.4, 0.3);
    const S = new Trunks(shut, 100, 100), t = S.way(50, 38, 50, 62, 1.6, 0.15, GO)!;
    expect(t.thru.size).toBeGreaterThan(0);
    expect(t.thru.size).toBeLessThanOrEqual(2);
    S.fell(50, 47.6, 0, 3, 1.6, 0.15);
    expect([...S.down].reduce((a, b) => a + b, 0)).toBeGreaterThan(0);
    // A river between: no way at all.
    expect(S.way(50, 38, 50, 62, 1.6, 0.15, GO, (_x, y) => (y > 44 && y < 47 ? 'river' : null))).toBeUndefined();
  });

  it('pushes a hull off a trunk by the short way', () => {
    const T = new Trunks([50, 50, 0.4, 0.3, 80, 80, 0.1, 0.08], 100, 100);
    const o = T.off(48.5, 50, 0, 3, 1.4, 0.15, 5)!; // (she points north, the trunk just inside her right side)
    expect(o[0]).toBeCloseTo(-0.3, 5);
    expect(o[1]).toBeCloseTo(0, 5);
    expect(T.off(80, 80, 0, 3, 1.4, 0.15, 5)).toBeNull(); // (a young one she flattens)
    expect(T.off(80, 80, 0, 3, 1.4, 0, 5)).not.toBeNull(); // (a gun does not)
  });

  it('sends nobody round a tree that a tank has flattened', () => {
    const T = new Trunks([50, 50, 0.13, 0.1, 54, 50, 0.4, 0.3], 100, 100); // (a young one in her way, a grown one beside it)
    expect(T.leg(50, 38, 50, 62, 1.2, 0.05)).toBe(false); // (a lorry goes round it while it stands)
    for (let y = 40; y <= 60; y += 0.5) T.fell(50, y, 0, 3, 1.4, 0.15);
    expect([...T.down]).toEqual([1, 0]);
    expect(T.leg(50, 38, 50, 62, 1.2, 0.05)).toBe(true);
    expect(T.off(50, 50, 0, 3, 1.2, 0.05, 5)).toBeNull();
  });

  it('has the same limit as the 3D game, by the same kinds of vehicle', () => {
    const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Battle/LandTopple.cpp', 'utf8');
    const n = (name: string): number => Number(new RegExp(`\\b${name} = ([0-9.]+)`).exec(cpp)?.[1] ?? NaN);
    expect([n('PushTracks'), n('PushSize'), n('PushLeast'), n('PushMost'), n('PushWheels')]).toEqual([K.tracks, K.size, K.least, K.most, K.wheels]);
    expect([n('FellsShare'), n('FellsLeast')]).toEqual([FELLS.share, FELLS.least]);
    // The 3D game goes by whether a model runs on tracks, the rules by a list of those on wheels.
    const at = 'unreal/TheaterCommand/Content/Models/Battle', vehicles = Object.keys((DRILL as unknown as { hulls: { models: object } }).hulls.models);
    let seen = 0;
    for (const v of vehicles) {
      if (!existsSync(`${at}/${v}.json`)) continue;
      seen++;
      expect(readFileSync(`${at}/${v}.json`, 'utf8').includes('"track_l"'), v).toBe(!K.soft.includes(v));
    }
    expect(seen).toBeGreaterThan(25);
    for (const v of K.soft) expect(vehicles).toContain(v);
    expect(readdirSync(at).length).toBeGreaterThan(seen);
  });
});
