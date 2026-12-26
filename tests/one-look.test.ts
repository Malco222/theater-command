// One look at the war (speed, 26 December 2026; src/campaign/look.ts). Every order the 3D game gives is answered with a
// whole new picture of the war, and every press on a page with the page as well; what several of their parts ask of the
// same books is worked out once a look and kept to its end. This file holds what that rests on: each kept reading gives
// inside a look, in whatever order it is asked and however often, what it gives asked alone; nothing that was handed out
// can spoil what is kept; and a question about a war changed for the moment neither reads the look nor leaves a mark in it.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { slipSite } from '../src/campaign/arsenal';
import { placesLeft } from '../src/campaign/billets';
import { CIVIC, civicSum, whyNotCivic } from '../src/campaign/buildings';
import { fleetFound, searchOf } from '../src/campaign/carriers';
import { income, ledger, provinceYield } from '../src/campaign/economy';
import { atWar } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { flagNames, lookAt, looking, whatIf } from '../src/campaign/look';
import { airOver, crossingsOf } from '../src/campaign/navy';
import { harbourShut } from '../src/campaign/neutralports';
import { parleyGround, parleyLand, parleySea } from '../src/campaign/parley';
import { prizeIncome } from '../src/campaign/prizes';
import { lostPay } from '../src/campaign/repairs';
import { lanesTo, needOf, stores } from '../src/campaign/resources';
import { armyRound } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { staffPick } from '../src/campaign/tech';
import { townsWorth } from '../src/campaign/townworth';
import { tradeIncome } from '../src/campaign/trade';
import { declarable, lastAct, rivalStaff } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

const SAVES = [
  'unreal/TheaterCommand/Tools/map_feel/feel4-ger-dec1941.save.json',
  'unreal/TheaterCommand/Tools/map_feel/feel3-uk-jan1946.save.json',
  'unreal/TheaterCommand/Tools/map_feel/feel5-ita-mar1941.save.json',
];
const wars = new Map<string, Game>();
const war = (file: string): Game => { let g = wars.get(file); if (!g) wars.set(file, (g = loadGame(readFileSync(file, 'utf8') as string)!)); return g; };

/** Everything a look keeps, asked the way the picture and the pages ask it. */
function questions(g: Game): [string, () => unknown][] {
  const me = g.human!, foes = Object.keys(g.nations).filter((n) => n !== me && atWar(g, me, n)).slice(0, 3), all = [me, ...foes];
  const towns = g.regions.filter((r) => r.ctrl === me && r.fac > 0).slice(0, 12), lands = g.regions.filter((_, i) => i % 29 === 0);
  const q: [string, () => unknown][] = [
    ['flags', () => [...flagNames(g)]], ['sight', () => sightOf(g)], ['foes to be', () => declarable(g)], ['last act', () => lastAct(g)],
    ['round', () => armyRound(g).map((a) => a)], ['ledger', () => ledger(g, me)], ['towns', () => townsWorth(g, me, { farms: 3, men: true })], ['crossings', () => crossingsOf(g, me, { short: true })],
  ];
  for (const n of all) q.push(
    [`income ${n}`, () => income(g, n)], [`trade ${n}`, () => tradeIncome(g, n)], [`prizes ${n}`, () => prizeIncome(g, n)], [`stores ${n}`, () => stores(g, n)],
    [`lanes ${n}`, () => lanesTo(g, n)], [`oil ${n}`, () => [needOf(g, n, 'oil'), needOf(g, n, 'oil', true)]], [`civic ${n}`, () => [civicSum(g, n), civicSum(g, n, true)]],
    [`beds ${n}`, () => [placesLeft(g, n), ...towns.map((r) => placesLeft(g, n, r.id))]], [`pick ${n}`, () => [staffPick(g, n), staffPick(g, n, g.turn, true)]],
    [`their staff ${n}`, () => rivalStaff(g, n)],
    [`seas ${n}`, () => g.seas.map((z) => [searchOf(g, n, z.id), airOver(g, z.id, n), airOver(g, z.id, n, true)])],
    [`found by ${n}`, () => g.fleets.map((f) => fleetFound(g, f, n))],
    [`closed to ${n}`, () => g.regions.filter((r) => r.port).map((r) => harbourShut(g, n, r))],
    [`talks ${n}`, () => foes.map((f) => [parleySea(g, n, f), parleyLand(g, n, f), parleyGround(g, n, f)])],
    [`town books ${n}`, () => [...towns, ...lands].map((r) => [CIVIC.lines.map((l) => whyNotCivic(g, n, r, l.id)), lostPay(g, r, n), provinceYield(g, r, n), provinceYield(g, r, n, true), provinceYield(g, r, n, false, true)])],
  );
  q.push(['slips', () => towns.map((r) => [slipSite(g, me, r.id), slipSite(g, me, r.id, 2)])]);
  return q;
}
const told = (v: unknown): string => JSON.stringify(v, (_k, x) => (x instanceof Map || x instanceof Set ? [...x] : typeof x === 'number' && !Number.isFinite(x) ? `${x}` : ArrayBuffer.isView(x) ? [...(x as Uint8Array)] : x)) ?? 'nothing';

describe.each(SAVES)('one look at %s', (file) => {
  it('answers each question as it is answered alone, in any order and however often', () => {
    const g = war(file), q = questions(g), before = saveGame(g);
    const alone = q.map(([, f]) => told(f()));
    const same = (order: number[]): void => { for (const i of order) expect(told(q[i][1]()), q[i][0]).toBe(alone[i]); };
    const order = q.map((_, i) => i);
    looking(g, () => { same(order); same(order); });
    looking(g, () => same([...order].reverse()));
    expect(lookAt(g)).toBeNull();
    same(order);
    expect(saveGame(g)).toBe(before);
  });

  it('hands out lists that can be written into without spoiling what is kept', () => {
    const g = war(file), sight = told(sightOf(g)), may = told(declarable(g));
    looking(g, () => {
      sightOf(g).fill(9); declarable(g).push('nobody');
      expect(told(sightOf(g))).toBe(sight);
      expect(told(declarable(g))).toBe(may);
    });
  });

  it('asks a war changed for the moment afresh, and forgets it again', () => {
    const g = war(file), me = g.human!;
    const town = g.regions.filter((r) => r.ctrl === me).sort((a, b) => provinceYield(g, b, me).total - provinceYield(g, a, me).total)[0];
    looking(g, () => {
      const his = provinceYield(g, town, me).total, purse = income(g, me), held = town.ctrl;
      expect(his).toBeGreaterThan(0);
      const without = whatIf(() => {
        expect(lookAt(g)).toBeNull();
        town.ctrl = Object.keys(g.nations).find((n) => atWar(g, me, n)) ?? 'nobody';
        try { return income(g, me); } finally { town.ctrl = held; }
      });
      expect(without).toBeLessThan(purse);
      expect(income(g, me)).toBe(purse);
      expect(provinceYield(g, town, me).total).toBe(his);
    });
  });
});

describe('the look itself', () => {
  const a = { flags: { one: 1 } } as unknown as Game, b = { flags: { two: 2 } } as unknown as Game;
  it('keeps nothing of another war, and nothing past its end', () => {
    looking(a, () => {
      expect(flagNames(a)).toEqual(['one']);
      expect(lookAt(b)).toBeNull();
      expect(flagNames(b)).toEqual(['two']);
      looking(b, () => { expect(lookAt(a)).toBeNull(); expect(flagNames(b)).toEqual(['two']); });
      expect(lookAt(a)).not.toBeNull();
    });
    expect(lookAt(a)).toBeNull();
    expect(() => looking(a, () => { throw new Error('x'); })).toThrow('x');
    expect(lookAt(a)).toBeNull();
  });
  it('works a thing out once, one of nothing too, and again only when it failed', () => {
    let asked = 0;
    looking(a, () => {
      const L = lookAt(a)!;
      for (let i = 0; i < 3; i++) expect(L.once('n', () => { asked++; return null; })).toBeNull();
      for (let i = 0; i < 3; i++) expect(L.onceOf(b, 'n', () => { asked++; return undefined; })).toBeUndefined();
      expect(asked).toBe(2);
      expect(() => L.once('f', () => { throw new Error('no'); })).toThrow('no');
      expect(L.once('f', () => 5)).toBe(5);
      looking(a, () => expect(lookAt(a)).toBe(L));
    });
  });
});
