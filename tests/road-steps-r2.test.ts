// Speed, 26 December 2026: the steps over friendly ground are reckoned once for all corps of one country, kind, lent army
// and winter (src/campaign/roadsteps.ts), and marches.ts farGround and seamarch.ts go by them. Here every corps in the war is
// asked for its own steps by the rules themselves, `blocked` and `moveCost`, beside the shared ones.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { allied, moveCost } from '../src/campaign/game';
import { looking } from '../src/campaign/look';
import { farGround } from '../src/campaign/marches';
import { blocked, blockedStill, crossingsOf } from '../src/campaign/rivers';
import { roadsFor } from '../src/campaign/roadsteps';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';

const war = (name: string): Game => loadGame(gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${name}.json.gz`, import.meta.url))).toString())!;
/** The steps of this very corps, by the rules a march goes by. */
function own(g: Game, c: Corps, from: number, mended: boolean): number[] {
  const row: number[] = [];
  for (const j of g.regions[from].nb) {
    const r = g.regions[j];
    if (allied(g, c.nat, r.ctrl) && !(mended ? blockedStill(g, c, r, from) : blocked(g, c, r, from))) row.push(j, Math.max(1, moveCost(g, c, r, from)));
  }
  return row;
}
/** The way farGround was reckoned before: of all places not yet settled the nearest next, the one found first among equals. */
function plain(g: Game, c: Corps, mended: boolean): [number, number, number][] {
  const out = new Map<number, { cost: number; prev: number }>([[c.reg, { cost: 0, prev: -1 }]]), open = [c.reg], done = new Set<number>();
  while (open.length && done.size < 900) {
    let best = 0;
    for (let i = 1; i < open.length; i++) if (out.get(open[i])!.cost < out.get(open[best])!.cost) best = i;
    const a = open.splice(best, 1)[0];
    if (done.has(a)) continue;
    done.add(a);
    const row = own(g, c, a, mended), ca = out.get(a)!.cost;
    for (let k = 0; k < row.length; k += 2) {
      const j = row[k], old = out.get(j);
      if (done.has(j) || (old && old.cost <= ca + row[k + 1])) continue;
      out.set(j, { cost: ca + row[k + 1], prev: a });
      open.push(j);
    }
  }
  return [...out].map(([id, x]) => [id, x.cost, x.prev]);
}

const WARS = ['usa-1942-09-coast-watch', 'jap-1944-06-manchuria-falling', 'sov-1944-01-war-in-the-west'];
describe('the steps over friendly ground', () => {
  it.each(WARS)('are each corps own, in %s', (name) => {
    const g = war(name);
    // (Every third bridge down, and the deep of winter: what a step can hang on is all there.)
    crossingsOf(g).forEach((x, k) => { if (k % 3 === 0) g.flags[`br:${x.a}:${x.b}`] = g.turn; });
    const corps = g.corps.filter((c) => !c.dead && c.kind !== 'fort');
    // (A few of every country and kind, wherever in the army's list they stand.)
    const few = corps.filter((c, i) => corps.slice(0, i).filter((x) => x.nat === c.nat && x.kind === c.kind).length % 7 === 0);
    let asked = 0;
    looking(g, () => {
      for (const c of few) for (const mended of [false, true]) {
        const steps = roadsFor(g, c, mended);
        const wrong = g.regions.filter((r) => allied(g, c.nat, r.ctrl)).map((r) => r.id).filter((id) => { asked++; return steps(id).join() !== own(g, c, id, mended).join(); });
        expect(wrong, `${c.name}, ${mended}`).toEqual([]);
      }
    });
    expect(asked).toBeGreaterThan(5000);
  });

  it.each(WARS)('and the far ground is the one the plain reckoning finds, road for road and in its order, in %s', (name) => {
    const g = war(name), mine = g.corps.filter((c) => !c.dead && c.nat === g.human && c.kind !== 'fort');
    for (const c of mine.filter((_, i) => i % 6 === 0)) for (const mended of [false, true]) {
      expect([...farGround(g, c, undefined, mended)].map(([id, x]) => [id, x.cost, x.prev]), c.name).toEqual(plain(g, c, mended));
    }
  });
});
