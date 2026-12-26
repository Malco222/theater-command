// The next corps for a beachhead (release 2, the night playtest of 26 December 2026; seareserves.ts, Rules/moves-sea.ts).
// America, November 1945: three corps ashore at Kushiro, five marches from Tokyo, room for three more, and the sea open. The
// enemy beside them was no more than they could hold, so no front "was short of troops", and MOVE THE ARMY sent the next
// seven corps to Alaska and California. With three more ashore they took Sapporo in January and Tokyo fell in March.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore the same
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, ensureSupply } from '../src/campaign/game';
import { planReserves } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { NIGHT } from '../src/campaign/nightpresses';
import { planSea } from '../src/campaign/seareserves';
import type { Game, Region } from '../src/campaign/types';

const TC = (): any => (globalThis as any).TC;
const war = gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/usa-1944-07-no-way-to-japan.json.gz')).toString();
const at = (g: Game, n: string): Region => g.regions.find((r) => r.name === n)!;

/** July 1944: three American corps ashore at Kushiro, no one else there, and the Pacific Fleet in harbour at Midway. */
let g: Game, beach: Region;
beforeEach(() => {
  g = loadGame(war)!; beach = at(g, 'Kushiro');
  for (const c of beach.units) c.dead = true;
  beach.units = []; beach.garr = []; beach.ctrl = 'USA'; g.supplyDirty = true; g.flags.wayover = 1;
  for (const n of ['LXXI Corps', 'LXXII Corps', 'LXXIII Corps']) addCorps(g, 'USA', n, 'inf', 3, beach.id, {});
  ensureSupply(g);
});

describe('a foothold across the water', () => {
  it('is offered the next corps while there is room, also where the enemy beside it is weak', () => {
    const sea = planSea(g, planReserves(g)), x = sea?.goals.find((y) => y.front.region === beach.id);
    expect(x?.foothold).toBe(true);
    expect(x!.send.length).toBeGreaterThan(0);
    g.flags.wayover = 0;
    expect(planSea(g, planReserves(g))?.goals.some((y) => y.foothold)).toBe(false);
    g.flags.wayover = 1;
    NIGHT.foothold = false;
    try { expect(planSea(g, planReserves(g))?.goals.some((y) => y.foothold)).toBe(false); } finally { NIGHT.foothold = true; }
    TC().load(saveGame(g));
    const row = TC().page('moves').sections.flatMap((s: any) => s.rows).find((r: any) => r.title.startsWith('Kushiro  ') && r.buttons.some((b: any) => b.act === `moves:sea:${beach.id}`));
    expect(row.lines.join(' ')).toContain('It is your foothold there: the more of your corps are ashore, the sooner they can attack from it.');
  });
});
