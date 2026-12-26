// The infantry's own mortars (release 2, looks only; Drill.ownmortars, drill.ts OWN_MORTARS; the land testers' REALISM2-1 of
// 26 December 2026: nine of ten men fell to bullets, where in the real war most were hit by shells and bombs). These tests
// hold that
//   the fight    is the same to the last digit with it and without it, and as many men fall;
//   the bombs    take a good share of the men whom foot takes from foot, some of them together, from beyond close range,
//                nobody on the field seen to fire them, each man near his bomb, and misses fall about them.
import { describe, expect, it } from 'vitest';
import { liveTicket, type LiveBattle } from '../src/battle/land/live';
import { customLook } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { REACH } from '../src/battle/land/shells';

const ROWS = { me: null, setup: false, cutters: true, hide: true, relief: true, rider: true, phones: true, trucks: true, blast: true, escort: true, worn: true, wet: true, life: true };
const end = (L: LiveBattle): string => JSON.stringify({ t: L.sim.t, over: L.sim.over, units: L.sim.allBlocks().map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures]) });
interface M { k: number; j?: number; x: number; y: number; role: string; doomAt?: [number, number] }

/** A battle of foot against foot to its end, or for five minutes, and how its men fell. */
function fight(ownmortars: boolean): { end: string; men: number; bombed: number; near: number; seen: number; strays: number; bombs: number[] } {
  const look = customLook({ domain: 'land', place: 'pomorze', size: 'normal', role: 'att', seed: 21, me: { nat: 'GER', kit: 3, buys: { inf: 3 } }, them: { nat: 'POL', kit: 3, buys: { inf: 3 } } } as never);
  const L = liveTicket(look.ticket as never, { ...look.live, ...ROWS, ownmortars } as never), D = L.drill as unknown as { squads: Map<number, { men: M[]; veh: M[] }> };
  const n = { men: 0, bombed: 0, near: 0, seen: 0, strays: 0 }, at = new Map<string, number>();
  let last = 0;
  while (!L.sim.over && L.sim.t < 300) {
    L.sim.step();
    for (const r of L.drill!.rounds()) {
      if (r.n <= last) continue;
      last = r.n;
      if (r.w === 'mortar' && r.r === 'miss') n.strays++;
      if (r.r !== 'kill' || r.on === undefined) continue;
      const v = D.squads.get(r.on)?.men.find((m) => m.k === r.ok && m.j === r.oj);
      if (!v || v.role === 'tank' || v.role === 'gun') continue;
      n.men++;
      if (r.w !== 'mortar') continue;
      n.bombed++;
      if (r.k !== undefined) n.seen++;
      expect(L.sim.unit(r.by!)!.kind).not.toBe('art');
      if (Math.hypot((v.doomAt?.[0] ?? v.x) - r.x, (v.doomAt?.[1] ?? v.y) - r.y) <= REACH.mortar + 1) n.near++;
      const key = `${r.x},${r.y},${r.l}`;
      at.set(key, (at.get(key) ?? 0) + 1);
    }
  }
  return { end: end(L), ...n, bombs: [...at.values()] };
}

describe("the infantry's own mortars", () => {
  it('is the same fight to the last digit, and a good share of the men fall to bombs', () => {
    const off = fight(false), on = fight(true);
    expect(on.end).toBe(off.end);
    expect(off.bombed).toBe(0);
    expect(off.men).toBeGreaterThan(40);
    // (as many men fall: a salvo waits for its men, and none is forgotten but those owed as the battle ends)
    expect(Math.abs(on.men - off.men)).toBeLessThanOrEqual(Math.max(6, off.men * 0.05));
    expect(on.bombed / on.men).toBeGreaterThan(0.2);
    expect(on.bombed / on.men).toBeLessThan(0.75);
    expect(on.near / on.bombed).toBeGreaterThan(0.9);
    expect(on.seen).toBe(0);
    expect(on.strays).toBeGreaterThan(on.bombs.length * 0.5);
    expect(Math.max(...on.bombs)).toBeGreaterThan(1);
  }, 240_000);
});
