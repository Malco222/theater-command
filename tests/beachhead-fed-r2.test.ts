// The men who are ashore already (release 2, the night playtest of 26 December 2026; navy.ts beachheads and
// feeds). America, October 1945: two corps landed at Kushiro, five marches from Tokyo, the plan was done, its fleets sailed
// off, and the enemy closed the sea behind them the same month.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore the same
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, ensureSupply } from '../src/campaign/game';
import { beachheads, closedTo } from '../src/campaign/navy';
import { NIGHT } from '../src/campaign/nightpresses';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Game, Region } from '../src/campaign/types';

const TC = (): any => (globalThis as any).TC;
const war = gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/usa-1944-07-no-way-to-japan.json.gz')).toString();
const at = (g: Game, n: string): Region => g.regions.find((r) => r.name === n)!;
const mine = (g: Game, r: Region): Corps[] => r.units.filter((c) => !c.dead && c.nat === 'USA' && c.kind !== 'fort');
const now = (): Game => { const g = loadGame(TC().save().text)!; ensureSupply(g); return g; };

/** July 1944: three American corps ashore at Kushiro, no one else there, and the Pacific Fleet in harbour at Midway. */
let g: Game, beach: Region;
beforeEach(() => {
  g = loadGame(war)!; beach = at(g, 'Kushiro');
  for (const c of beach.units) c.dead = true;
  beach.units = []; beach.garr = []; beach.ctrl = 'USA'; g.supplyDirty = true; g.flags.wayover = 1;
  for (const n of ['LXXI Corps', 'LXXII Corps', 'LXXIII Corps']) addCorps(g, 'USA', n, 'inf', 3, beach.id, {});
  ensureSupply(g);
});

describe('troops ashore that live by ship', () => {
  it('keep a fleet behind them: the sea stays open and they are fed', () => {
    expect(beachheads(g, 'USA').some((x) => x.front && x.ground.includes(beach.id))).toBe(true);
    TC().load(saveGame(g));
    TC().endMonth();
    const n = now(), b = n.regions[beach.id], there = n.fleets.filter((f) => f.nat === 'USA' && b.seas.includes(f.zone) && /so that supplies reach your troops ashore at Kushiro/.test(f.why?.[1] ?? ''));
    expect([b.ctrl, b.seas.some((z) => !closedTo(n, z, 'USA')), !!n.supply.USA![b.id]]).toEqual(['USA', true, true]);
    expect(there.map((f) => f.name)).toContain('Pacific Fleet');
    expect(mine(n, b).length).toBeGreaterThan(0);
    expect(mine(n, b).every((c) => c.supplied)).toBe(true);
  }, 120_000);

  it('with the switch off the fleets go where they went before, and the enemy closes the sea', () => {
    g.flags.wayover = 0;
    expect(beachheads(g, 'USA')).toEqual([]);
    TC().load(saveGame(g));
    TC().endMonth();
    const n = now(), b = n.regions[beach.id];
    expect(b.seas.every((z) => closedTo(n, z, 'USA'))).toBe(true);
    expect(mine(n, b).some((c) => c.supplied)).toBe(false);
  }, 120_000);

  it('the same with that habit alone taken out (data/campaign/nightpresses.json)', () => {
    NIGHT.beachfleet = false;
    try {
      TC().load(saveGame(g));
      TC().endMonth();
      const n = now();
      expect(n.regions[beach.id].seas.every((z) => closedTo(n, z, 'USA'))).toBe(true);
    } finally { NIGHT.beachfleet = true; }
  }, 120_000);

  it('without an enemy beside them count only once they go hungry, and stay named while they are there', () => {
    const isle = at(g, 'Etorofu');
    for (const c of isle.units) c.dead = true;
    isle.units = []; isle.garr = []; isle.ctrl = 'USA'; g.supplyDirty = true;
    for (const u of beach.units) u.dead = true;
    beach.units = []; beach.ctrl = 'JAP';
    const c = addCorps(g, 'USA', 'LXXIV Corps', 'inf', 3, isle.id, {})!;
    ensureSupply(g);
    // (The other places across the water, his foothold in the Philippines among them, are nobody's here: two are kept fed at a time.)
    for (const x of beachheads(g, 'USA')) for (const id of x.ground) for (const u of mine(g, g.regions[id])) if (id !== isle.id) u.kind = 'fort';
    const named = (): boolean => beachheads(g, 'USA').some((x) => !x.front && x.at.id === isle.id);
    expect(isle.nb).toEqual([]);
    expect(named()).toBe(false);
    c.supplied = false;
    expect(named()).toBe(true);
    c.supplied = true; g.flags['st:feeds:USA'] = isle.id + 1;
    expect(named()).toBe(true);
  });
});
