// Orders answered sooner (speed, 26 December 2026): what the short ways say has to be what the long ways said. The copy
// of the war that an order is tried on (save.ts copyGame) is the war a save and a load make; the chief's list asks the
// peace talks two short questions (parley.ts parleyOffered, parleyDue) that every enemy's card would have answered.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { existsSync, readFileSync, readdirSync, statSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { chartDist } from '../src/campaign/wrap';
import { looking } from '../src/campaign/look';
import { farGround } from '../src/campaign/marches';
import { parleyDue, parleyOffered, parleyView, setAnyWar } from '../src/campaign/parley';
import { ARMIES_RENAMED, FLEETS_RENAMED, copyGame, loadGame, saveGame } from '../src/campaign/save';
import { reach } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const at = (f: string): URL => new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${f}.json.gz`, import.meta.url);
const WARS: [string, () => Game][] = ['usa-1942-03-landings-on', 'jap-1943-04-oil-is-short', 'usa-1944-07-one-march-from-tokyo'].filter((f) => existsSync(at(f)))
  .map((f) => [f, () => loadGame(gunzipSync(readFileSync(at(f))).toString() as string)!]);
const told = (v: unknown): string => JSON.stringify(v, (_k, x) => (x instanceof Map || x instanceof Set ? [...x] : ArrayBuffer.isView(x) ? [...(x as unknown as number[])] : x));

describe.each(WARS)('%s', (_name, load) => {
  it('is copied as a save and a load would copy it, and stays as it was', () => {
    const g = load(), text = saveGame(g);
    const long = loadGame(text)!, short = copyGame(g)!;
    expect(told(short) === told(long)).toBe(true);
    expect(Object.keys(short.capDist)).toEqual(Object.keys(long.capDist));
    expect(saveGame(g) === text).toBe(true);
  }, 300000);

  it('tells its offers and its falling enemies as the cards of the talks do', () => {
    // (With Peace talks in every war, row anywar, and without it.)
    const g = load();
    for (const on of [false, true]) {
      setAnyWar(g, on);
      const v = parleyView(g);
      expect(parleyOffered(g)).toBe((v?.cards ?? []).some((c) => c.offer));
      expect(parleyDue(g)).toEqual([...(v?.cards ?? []).filter((c) => c.fallDue).map((c) => ({ name: c.name, line: c.fall })), ...(v?.falls ?? []).filter((f) => f.due).map((f) => ({ name: f.name, line: f.line }))]);
    }
  }, 300000);

  it('finds the same ground for every corps inside a look as outside one, asked twice', () => {
    const g = load(), mine: Corps[] = g.regions.flatMap((r) => r.units).filter((u) => !u.dead && u.nat === g.human).slice(0, 40);
    expect(mine.length).toBeGreaterThan(0);
    const bare = mine.map((c) => told([reach(g, c), farGround(g, c)]));
    looking(g, () => { for (const _ of [0, 1]) expect(mine.map((c) => told([reach(g, c), farGround(g, c)]))).toEqual(bare); });
  }, 300000);

  it('has no two places nearer to each other than they lie north and south', () => {
    // (radiosilence.ts passes over ground by it.)
    const g = load();
    for (let i = 0; i < g.regions.length; i += 7) for (const r of g.regions) if (chartDist(g, g.regions[i], r) < Math.abs(r.y - g.regions[i].y) - 1) throw new Error(`${g.regions[i].name} and ${r.name}`);
  }, 300000);
});

it('no name an older save is mended of stands in the game\'s own files, so a war in play has none to look for', () => {
  const root = new URL('../data/campaign/', import.meta.url);
  const files = (dir: URL): URL[] => (readdirSync(dir) as string[]).flatMap((f) => { const u = new URL(f, dir); return statSync(u).isDirectory() ? files(new URL(`${f}/`, dir)) : /\.json$/.test(f) ? [u] : []; });
  const old = [...FLEETS_RENAMED.map(([, plain]) => plain), ...ARMIES_RENAMED.map(([was]) => was)];
  const found = files(root).flatMap((u) => { const t = readFileSync(u, 'utf8') as string; return old.filter((w) => t.includes(w)).map((w) => `${u.pathname.split('/').pop()}: ${w}`); });
  expect(found).toEqual([]);
});
