// Long shots (release 2; the land playtest's AI-10, 15 December 2026: tanks duelled at about 190 metres on open steppe;
// LandBattle.long, LAND.long, the Battle rules card's "Tanks duel at long range"). A tank block fires on enemy tanks it
// can see from about 600 metres and stands to fight them at about 330; against all else its reach is as ever. It needs
// line of sight, and off it is the old battle to the last figure.
import { describe, expect, it } from 'vitest';
import { LAND, type LandUnit } from '../src/battle/land';
import { livePiece } from '../src/battle/land/live';
import type { Round } from '../src/battle/land/drill';

const ROWS = { me: null, armour: true, names: true, blast: true, escort: true, tankmind: true, ownkit: true, light: true };
interface Blow { on: string; gap: number }
interface Inside { over: { how: string; winner: string; R: number; seconds: number; lost: { att: number; def: number } } | null; t: number; blow(u: LandUnit, t: LandUnit, ...r: unknown[]): { dmg: number }; gap(u: LandUnit, t: LandUnit): number; canSee(u: LandUnit, e: LandUnit): boolean }

function run(opts: Record<string, unknown>, upto = 1e9, drill = false) {
  const L = livePiece('prokhorovka-1943', 14, { ...ROWS, ...opts } as never), b = L.sim as unknown as Inside, blows: Blow[] = [], blow = b.blow.bind(L.sim), shells: number[] = [];
  let blind = 0;
  b.blow = (u, t, ...r) => {
    if (u.kind === 'arm') { const gap = b.gap(u, t); blows.push({ on: t.kind, gap }); if (gap > LAND.reach.arm && !b.canSee(u, t)) blind++; }
    return blow(u, t, ...r);
  };
  if (!drill) (L.sim as unknown as { drill: unknown }).drill = null;
  let n = 0;
  while (!b.over && b.t < upto - 1e-6) {
    if (!drill) { L.sim.step(); continue; }
    L.tick(0.1, 1);
    for (const r of L.drill.rounds() as (Round & { n: number })[]) if (r.n > n) {
      n = r.n;
      const by = L.sim.units.find((u) => u.id === r.by), on = L.sim.units.find((u) => u.id === r.on);
      if (r.w === 'tank' && by?.kind === 'arm' && on?.kind === 'arm') shells.push(Math.hypot(r.x - by.x, r.y - by.y));
    }
  }
  return { over: b.over, blows, blind, shells };
}
const middle = (a: number[]): number => [...a].sort((x, y) => x - y)[a.length >> 1];

describe('Tanks duel at long range', () => {
  const off = run({ sight: true }), on = run({ sight: true, longshot: true });
  const duel = (r: typeof on): number[] => r.blows.filter((b) => b.on === 'arm').map((b) => b.gap);
  it('does nothing without line of sight', () => {
    expect(run({ longshot: true }).over).toEqual(run({}).over);
  });
  it('tanks open on tanks at about 600 metres and fight them at a few hundred, not muzzle to muzzle', () => {
    expect(Math.max(...duel(off))).toBeLessThanOrEqual(LAND.reach.arm);
    expect(duel(on)[0]).toBeGreaterThan(450);
    expect(Math.max(...duel(on))).toBeLessThanOrEqual(LAND.long.reach);
    expect(middle(duel(on))).toBeGreaterThan(middle(duel(off)) + 100);
  });
  it('never at a tank it cannot see, and never further at anything else', () => {
    expect(on.blind).toBe(0);
    for (const b of on.blows) if (b.on !== 'arm') expect(b.gap).toBeLessThanOrEqual(LAND.reach.arm);
  });
  it('tanks coming on at tanks cover each other, so their fire keeps more of its weight than on the move elsewhere', () => {
    const first = (bounds: number): number => {
      const L = LAND.long as { bounds: number }, was = L.bounds;
      L.bounds = bounds;
      try {
        const live = livePiece('prokhorovka-1943', 14, { ...ROWS, sight: true, longshot: true } as never), b = live.sim as unknown as Inside, blow = b.blow.bind(live.sim);
        let hit = 0;
        b.blow = (u, t, ...r) => { const x = blow(u, t, ...r); if (!hit && u.kind === 'arm' && t.kind === 'arm' && u.order && u.path.length && u.speed > 0.5) hit = x.dmg; return x; };
        (live.sim as unknown as { drill: unknown }).drill = null;
        while (!hit && !b.over) live.sim.step();
        return hit;
      } finally { L.bounds = was; }
    };
    expect(LAND.long.bounds).toBeGreaterThan(LAND.moving);
    expect(first(LAND.long.bounds) / first(LAND.moving)).toBeCloseTo(LAND.long.bounds / LAND.moving, 6);
  });
  it('the shells are drawn that far too', () => {
    const near = run({ sight: true }, 150, true).shells, far = run({ sight: true, longshot: true }, 150, true).shells;
    expect(near.length).toBeGreaterThan(20);
    expect(far.length).toBeGreaterThan(20);
    expect(middle(far)).toBeGreaterThan(middle(near) + 100);
  });
});
