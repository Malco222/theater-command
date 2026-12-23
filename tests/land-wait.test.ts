// Tanks and lorries of the drawn battle that stood still for no good reason (src/battle/land/drill.ts), 23 December 2026:
// in eight battles 956 vehicle seconds of standing over 5 s with the engine in gear, one tank 159 s in the middle of a
// firefight. Three causes, each mended: two vehicles whose places lay behind each other each waited for the other (steer);
// a machine gunner at work in a tank's way stepped aside and went straight back to his gun, over and over (clearOfVehicles,
// steer); a lorry that drove on to the last of her men stood against the first, who were climbing in (board).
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
});
