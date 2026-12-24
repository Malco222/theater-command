// Stretcher bearers find their way (release 2, the drawn battle: Drill.litterWay, carryStep), 23 December 2026. A pair
// walked a straight line from the man to the aid post 500 m back, so among houses they carried him through the walls, and
// at Vinnitsa through the river beside the bridge. These tests hold that a stretcher goes round the houses and over the
// river by the deck that stands, no faster than its bearers walk, that it gets there at the time the 3D game was told as
// he was lifted, and that where nothing stands in the way it goes straight, as it always did.
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle } from '../src/battle/land/live';
import { LAND } from '../src/battle/land/rules';
import { GROUNDS, groundAt } from '../src/battle/land/field';
import type { Solid } from '../src/battle/land/drill';

type P = [number, number];
interface M { x: number; y: number; face: number; role: string; j?: number; job?: unknown; fell?: number; gone?: number; pose: string; v: number }
interface Carry { man: M; front: M; rear: M; stage: string; from: P; to: P; way: number; t0: number; t1: number; by: P[]; on: [P[], P[]] }
interface D { squads: Map<number, { men: M[]; u: { x: number; y: number } }>; litterWay(a: P, b: P): P[]; carryStep(sq: unknown, c: Carry): void }

const X = 1200, Y = 700, FAR = 200;
const field = (): LiveBattle => {
  const L = livePiece('prokhorovka-1943', 14, { me: null, setup: false, bearers: true, hide: true });
  L.sim.field.ground.fill(GROUNDS.indexOf('open'));
  return L;
};
const inside = (list: Solid[], m: M): boolean => list.some((b) => { const dx = m.x - b.x, dy = m.y - b.y, c = Math.cos(b.yaw), s = Math.sin(b.yaw); return Math.abs(dx * c + dy * s) < b.long / 2 && Math.abs(-dx * s + dy * c) < b.deep / 2; });

/** One man fetched at (X, Y), his bearers starting 60 m off on the far side of what lies about him, and carried FAR metres; what they did on the way. */
function carry(L: LiveBattle, solids: Solid[]): { c: Carry; inn: number; wet: number; fastest: number; late: number; len: number } {
  const d = L.drill as unknown as D, sq = [...d.squads.values()].find((q) => q.men.filter((m) => m.role === 'rifle' && m.j !== undefined).length > 3)!;
  const [man, front, rear] = sq.men.filter((m) => m.role === 'rifle' && m.j !== undefined);
  man.x = X; man.y = Y; man.fell = 0; front.x = X - 3; front.y = Y + 60; rear.x = X + 3; rear.y = Y + 60;
  const by = d.litterWay([X, Y], [X, Y + FAR]), to = by[by.length - 1];
  const c: Carry = { man, front, rear, stage: 'fetch', from: [X, Y], to, way: Math.atan2(by[0][0] - X, by[0][1] - Y), t0: 0, t1: 0, by, on: [[], []] };
  for (const m of [front, rear]) { m.job = c; m.pose = 'walk'; }
  let inn = 0, wet = 0, fastest = 0, len = 0;
  for (let i = 0; i < 4000 && man.gone === undefined; i++) {
    const was = [front.x, front.y, rear.x, rear.y, man.x, man.y];
    (L.sim as unknown as { t: number }).t += 0.1;
    d.carryStep(sq, c);
    for (const m of [front, rear, man]) { if (inside(solids, m)) inn++; if (groundAt(L.sim.field, m.x, m.y) === 'water') wet++; }
    fastest = Math.max(fastest, Math.hypot(front.x - was[0], front.y - was[1]) / 0.1, Math.hypot(rear.x - was[2], rear.y - was[3]) / 0.1);
    len += Math.hypot(man.x - was[4], man.y - was[5]);
  }
  expect(man.gone).toBeDefined();
  return { c, inn, wet, fastest, late: man.gone! - c.t1, len };
}

describe('a stretcher on its way to the aid post', () => {
  it('goes straight there over open ground', () => {
    const r = carry(field(), []);
    expect(r.len).toBeCloseTo(FAR, 1);
    expect(Math.abs(r.late)).toBeLessThan(0.11);
    expect(r.fastest).toBeLessThan(LAND.bearers.pace + 0.01);
    expect((field().drill as unknown as D).litterWay([X, Y], [X, Y + FAR])).toEqual([[X, Y + FAR]]);
  });

  it('goes round the houses by their corners, and is there when the 3D game was told', () => {
    const L = field(), solids: Solid[] = [];
    // (three streets across the way, the gaps between their houses not in line, and a house on the aid post itself)
    for (const [k, y] of [30, 90, 150].entries()) for (let x = -5; x <= 5; x++) if ((x + 5 + k * 2) % 4) solids.push({ x: X + x * 11, y: Y + y, yaw: 0.1 * k, long: 11, deep: 9 });
    solids.push({ x: X, y: Y + FAR, yaw: 0, long: 14, deep: 9 });
    expect(L.solids(solids)).toBe(solids.length);
    const r = carry(L, solids);
    expect(r.inn).toBe(0);
    expect(r.len).toBeGreaterThan(FAR - 10);
    expect(r.len).toBeLessThan(FAR + 90);
    expect(Math.abs(r.late)).toBeLessThan(0.11);
    // (the bearer on the outside of a turn a little faster than they walk)
    expect(r.fastest).toBeLessThan(LAND.bearers.pace + 2.1);
  });

  it('crosses a river by the bridge that stands, and wades only where none does', () => {
    const river = (blown: boolean) => {
      const L = field(), f = L.sim.field, r0 = Math.floor((Y + 100) / f.cell), c0 = Math.floor((X + 150) / f.cell);
      for (let c = 0; c < f.cols; c++) f.ground[r0 * f.cols + c] = GROUNDS.indexOf(c === c0 ? (blown ? 'blown' : 'bridge') : 'water');
      const x = (c0 + 0.5) * f.cell;
      L.decks([{ ax: x, ay: r0 * f.cell, bx: x, by: (r0 + 1) * f.cell, half: 3, blown }]);
      return carry(L, []);
    };
    const r = river(false);
    expect(r.wet).toBe(0);
    expect(r.len).toBeGreaterThan(FAR + 60);
    expect(Math.abs(r.late)).toBeLessThan(0.11);
    const w = river(true);
    expect(w.wet).toBeGreaterThan(0);
    expect(w.len).toBeCloseTo(FAR, 1);
  });
});
