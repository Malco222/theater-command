// No way to an enemy round the whole world (the second night of whole campaigns, 26 December 2026; wayover.ts). Japan, at
// war with Britain in Burma and Malaya, read under THE WAY TO THE UNITED KINGDOM that five corps should gather at Oslo or
// Stettin, two months at sea, and land in the Highlands; with the plan named, its admirals sent their carriers to the
// North Sea and lost them there.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { loadGame } from '../src/campaign/save';
import { waysOver } from '../src/campaign/wayover';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string)
  .matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

it('an ally\'s harbour months away by sea is no way to an enemy his army already stands beside', () => {
  TC.load(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1943-04-oil-is-short.json.gz', import.meta.url))).toString());
  TC.r2Ship(SHIP);
  const ways = (g: Game): string[] => waysOver(g).map((w) => `${w.foe} ${g.regions[w.quay].ctrl}`);
  const war = (): Game => loadGame(TC.save().text)!;
  // America, whose shores lie one sea from his own islands, has its way still.
  expect(ways(war())).toEqual(['USA JAP']);
  // (Since an order over the sea is looked at to its last port, seamarch.ts, no corps of Japan's gets past Sumatra here at
  // all. With German harbors all the way round the Cape and no enemy ship at sea it could sail to Oslo in some months.)
  const round = (): Game => {
    const g = war();
    for (const name of ['Colombo', 'Mombasa', 'Cape Town', 'Luanda', 'Dakar', 'Casablanca']) g.byName[name].ctrl = 'GER';
    g.fleets = g.fleets.filter((f) => !g.nations.JAP.atWar.includes(f.nat));
    g.supplyDirty = true;
    return g;
  };
  expect(ways(round())).toEqual(['USA JAP']);
  // With no ground of Britain's beside any army of his there is no nearer war to fight, and the long way is named as before.
  const g = round();
  for (const r of g.regions) if (r.ctrl === 'UK' && r.nb.some((j) => g.regions[j].units.some((u) => !u.dead && u.nat === 'JAP'))) r.ctrl = 'SOV';
  expect(ways(g)).toEqual(['UK GER', 'USA JAP']);
}, 120_000);
