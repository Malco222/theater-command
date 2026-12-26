// The picture steps of the convoys on the campaign map (Tools/map_feel/trueconvoys.steps.txt, release 2, row "trueconvoys"):
// they look at places on the open sea by the map's own measure, so the lanes of the saved war they load must pass there, the one
// raided and the other open. Asked of the rules here, so a change of the lanes is seen before a Mac run is read against a stale file.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
type Lane = { state: string; path: number[] };
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/trueconvoys.steps.txt').split('\n').filter((l) => l && !l.startsWith('#'));

/** How near a lane's line comes to a place, in the map's own measure. */
function near(path: number[], x: number, y: number): number {
  let best = Infinity;
  for (let i = 0; i + 3 < path.length; i += 2) {
    const [ax, ay, bx, by] = path.slice(i, i + 4);
    const long = (bx - ax) ** 2 + (by - ay) ** 2;
    const t = long ? Math.min(1, Math.max(0, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / long)) : 0;
    best = Math.min(best, Math.hypot(ax + (bx - ax) * t - x, ay + (by - ay) * t - y));
  }
  return best;
}

describe('the picture steps of the convoys look where the lanes are', () => {
  /** The states of the lanes that pass a place the steps look at, in the saved war they have loaded by then. */
  const seen: string[] = [];
  it('one lane raided, one open', () => {
    for (const line of steps) {
      const [verb, words] = line.split('\t');
      if (verb === 'load') TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${words}`));
      if (verb !== 'look-at' && verb !== 'pan-zoom') continue;
      const [x, y] = words.split(' ')[0].split(',').map(Number);
      const lanes: Lane[] = TC().view().lanes;
      seen.push(`${words}: ${lanes.filter((l) => near(l.path, x, y) < 25).map((l) => l.state).join()}`);
    }
    expect([...new Set(seen)]).toEqual(['66,452 middle: raided', '66,452 near: raided', '75,1433 near: open']);
  }, 60000);
});
