// "2 CORPS HAVE NO SUPPLIES" for corps that have them again (release 2, the night playtest of 26 December 2026; the chief's
// list, campaign-bridge.ts). America, February 1946: two corps on their way by road through Burma would "lay down their arms
// when next month ends", though the ground they had reached was fed and their march went on next month.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore the same
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { ensureSupply } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Game, Region } from '../src/campaign/types';

const TC = (): any => (globalThis as any).TC;
const war = gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/usa-1944-07-no-way-to-japan.json.gz')).toString();
const mine = (g: Game, r: Region): Corps[] => r.units.filter((c) => !c.dead && c.nat === 'USA' && c.kind !== 'fort');

let g: Game;
beforeEach(() => { g = loadGame(war)!; ensureSupply(g); });

describe('the red row for corps without supplies', () => {
  it('leaves out a corps that went hungry on its way and stands on fed ground now', () => {
    const r = g.regions.find((x) => x.ctrl === 'USA' && g.supply.USA![x.id] === 2 && x.nb.length > 2 && mine(g, x).length)!, c = mine(g, r)[0];
    c.supplied = false; c.org = 0.4;
    TC().load(saveGame(g));
    const said = (): string[] => TC().view().todo.map((t: any) => `${t.t} ${t.tip}`).filter((t: string) => /NO SUPPLIES/.test(t) && t.includes(c.name));
    expect(said()).toEqual([]);
  });
});
