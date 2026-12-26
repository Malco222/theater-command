// A big attack leaves the corps it can spare to the next one (the campaign's seventh batch, 26 December 2026). Germany
// against the Soviet Union, October 1941: ATTACK sent eighteen corps to Volhynia at 94%, and nobody was left for Vinnitsa
// beside it. The best chance chose its corps first, and took every one that added a little.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import ship from '../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp?raw';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { ENOUGH, SURE, attacksNow, readAgain, type GoodAttack } from '../src/campaign/goodattacks';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; r2Ship(acts: string[]): unknown; act(a: string): { ok: boolean; note: string } } }).TC;
const SHIP: string[] = [];
for (const m of ship.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const open = (at: string): Game => {
  TC.load(gunzipSync(readFileSync(new URL(at, import.meta.url))).toString());
  TC.r2Ship(SHIP);
  return loadGame(TC.save().text)!;
};
const at = (g: Game, list: GoodAttack[], name: string): GoodAttack | undefined => list.find((x) => g.regions[x.at].name === name);
const once = (list: GoodAttack[]): void => {
  const all = list.flatMap((x) => x.corps);
  expect(new Set(all).size).toBe(all.length);
};

describe('a big attack and the one beside it', () => {
  it('share the corps where both are sure: Volhynia keeps enough, and Vinnitsa is taken in the same month', () => {
    const g = open('./attacks/ger-1941-10-two-provinces.save.gz'), list = attacksNow(g), big = at(g, list, 'Volhynia')!, next = at(g, list, 'Vinnitsa')!;
    expect(big.sure && next.sure).toBe(true);
    expect(Math.round(big.chance * 100)).toBeGreaterThanOrEqual(ENOUGH * 100);
    expect(next.chance).toBeGreaterThanOrEqual(SURE);
    expect(next.corps.length).toBeGreaterThan(2);
    once(list);
    // (each stands as it is written: read again with those corps, it is as sure)
    for (const x of [big, next]) expect(readAgain(g, x)?.sure).toBe(true);
    // (the sure ones stand first, as ever)
    const k = list.findIndex((x) => !x.sure);
    expect(list.slice(k < 0 ? list.length : k).some((x) => x.sure)).toBe(false);
  });

  it('and one press orders both: the corps that were too many at the one province fight at the other', () => {
    const g = open('./attacks/ger-1941-10-two-provinces.save.gz'), list = attacksNow(g), big = at(g, list, 'Volhynia')!, next = at(g, list, 'Vinnitsa')!;
    expect(TC.act('strike:all').ok).toBe(true);
    const h = loadGame(TC.save().text)!, tired = (x: GoodAttack): number => x.corps.filter((id) => {
      const c = h.corps.find((y) => y.id === id), was = g.corps.find((y) => y.id === id)!;
      return !c || c.str < was.str || c.reg !== was.reg;
    }).length;
    expect(tired(big)).toBe(big.corps.length);
    expect(tired(next)).toBe(next.corps.length);
    // (a sure attack can still fail: one of the two at least is his)
    expect([big, next].some((x) => h.regions[x.at].ctrl === 'GER')).toBe(true);
  });

  it('Japan in China, March 1940: Pakhoi needs five of its six corps, and Wuchow falls to the others', () => {
    const g = open('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1940-03-southern-army-gathered.json.gz'), list = attacksNow(g);
    expect(at(g, list, 'Pakhoi')?.sure).toBe(true);
    expect(at(g, list, 'Wuchow')?.sure).toBe(true);
    once(list);
  });
});
