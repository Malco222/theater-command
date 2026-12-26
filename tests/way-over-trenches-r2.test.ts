// Speed, 26 December 2026: the staff's way to an enemy overseas (src/campaign/wayover.ts) is worked out once a month and
// again when the war changes, and a march he orders by hand does not ask for it again. A corps that had dug in did: the
// trenches it leaves are three flags of the province (game.ts leaveWorks), and every flag was counted. In March 1942 that
// was nearly every march America ordered, each with the whole crossing reckoned anew, a third of what the order cost. Now
// they ask who could go and from which harbours, and only where that has changed is the crossing worked out again.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { groundWorks, moveCorps } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';
import { waysOver, type WayOver } from '../src/campaign/wayover';

const war = (): Game => {
  const g = loadGame(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz', import.meta.url))).toString())!;
  g.flags.wayover = 1;
  return g;
};
const marching = (g: Game): Corps[] => g.corps.filter((c) => !c.dead && c.nat === g.human && c.dug && c.ap > 0 && c.town === undefined);

/** Every own corps that is dug in marched to ground of his own beside it; `then` after each that left trenches behind. */
function march(g: Game, then: (c: Corps) => void): void {
  for (const c of marching(g)) {
    const from = c.reg, before = groundWorks(g, from)?.corps ?? 0;
    const to = g.regions[from].nb.map((j) => g.regions[j]).find((r) => r.ctrl === g.human);
    if (to && moveCorps(g, c, to) && !before && (groundWorks(g, from)?.corps ?? 0) > 0) then(c);
  }
}
/** What the page says of a way: the enemy, the harbour, the beach, the odds, and who goes. */
const said = (ways: WayOver[]): unknown => ways.map((w) => [w.foe, w.quay, w.beach, w.chance, w.risk, w.fair, w.after, w.months, w.force.map((x) => [x.c.id, x.by, x.months]), w.second?.beach, w.second?.force.map((x) => x.c.id)]);

describe('the trenches a corps leaves behind it', () => {
  it('ask for the way overseas again only where they change who could go', () => {
    const g = war();
    let ways = waysOver(g), left = 0, again = 0;
    expect(ways.length).toBeGreaterThan(0);
    march(g, () => { left++; const now = waysOver(g); if (now !== ways) again++; ways = now; });
    expect(left).toBeGreaterThan(5);
    expect(again).toBeLessThan(left / 2);
  });

  it('and the way stays the one his staff would find with a fresh look', () => {
    const g = war();
    waysOver(g);
    let left = 0;
    march(g, (c) => { left++; expect(said(waysOver(g)), c.name).toEqual(said(waysOver(loadGame(saveGame(g))!))); });
    expect(left).toBeGreaterThan(5);
  });

  it('and every other flag still does', () => {
    const g = war(), ways = waysOver(g);
    g.flags['held:1'] = 1;
    const again = waysOver(g);
    expect(again).not.toBe(ways);
    expect(waysOver(g)).toBe(again);
  });
});
