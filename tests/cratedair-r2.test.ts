// More air groups by sea (release 2, src/campaign/cratedair.ts; built switched off on 24 December 2026 for Brian to
// choose). The fault, found by playing America through a whole war on the whole-world map: one air group a month crosses
// an ocean, however many ships there are, so 22 of 52 groups still stood at home in November 1943. Here: how many sail
// with the ships a country has, what each costs, the words, the way by stages, the computer's own groups, where the
// rule reads, what the switch leaves alone when off, the bridge, and the C++ rows (NOT COMPILED where they were written).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { SHIP_AIR_ONE, SHIP_AIR_TIP, airFleetsOf, overOcean, shipAir, whyNotMoveAir } from '../src/campaign/air';
import { CRATED, cratedOn, cratedSays, cratedSet, cratesCost, cratesLeft, cratesTip, noCrates, setCrated } from '../src/campaign/cratedair';
import { createGame, setWar } from '../src/campaign/game';
import { liftLeft, useLift } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { AirFleet, Game, Region } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: { load(text: string): unknown; view(): { cratedAir: boolean }; act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown } }).TC;

let world: string;
beforeAll(() => { const g = startOpen(createGame(17, null)); g.flags.hist = 3; world = saveGame(g); }, 300000);

/** The whole world in its first month at stop 3, America seated and in Britain's war, with ships for `lift` corps. */
function war(on: boolean, lift = 6): Game {
  const g = loadGame(world)!;
  if (on) setCrated(g, true);
  g.human = 'USA';
  setWar(g, 'USA', 'GER');
  g.nations.USA.align = 'allies';
  g.nations.USA.sealift = lift;
  return g;
}
/** Four small American groups at home, each able to land beside the others. */
function groups(g: Game): AirFleet[] {
  const own = airFleetsOf(g, 'USA').filter((f) => f.ship === undefined && f.base >= 0 && overOcean(g, f, g.byName.London));
  const four = own.slice(0, 4);
  expect(four.length).toBe(4);
  for (const f of four) { f.ftr = Math.min(f.ftr, 20); f.bmr = Math.min(f.bmr, 20); if (!f.ftr && !f.bmr) f.ftr = 20; f.moved = -1; f.flew = -1; }
  return four;
}
/** British fields with room: every other group of theirs is thinned so that room is never what refuses. */
function fields(g: Game): Region {
  for (const f of g.airFleets) if (f.nat === 'UK') { f.ftr = Math.min(f.ftr, 5); f.bmr = Math.min(f.bmr, 5); }
  return g.byName.London;
}

describe('how many groups cross in a month', () => {
  it('with ships for six corps: the first for nothing, three more in a corps\' place each, and a fifth is refused', () => {
    const g = war(true), to = fields(g), four = groups(g);
    expect(cratesLeft(g, 'USA')).toBe(3);
    expect(shipAir(g, four[0], to)).toBe(true);
    expect(liftLeft(g, 'USA')).toBe(6);
    expect(shipAir(g, four[1], to)).toBe(true);
    expect(liftLeft(g, 'USA')).toBe(5);
    expect(shipAir(g, four[2], to)).toBe(true);
    expect(shipAir(g, four[3], to)).toBe(true);
    expect(liftLeft(g, 'USA')).toBe(3);
    expect(noCrates(g, 'USA')).toBe(CRATED.says.share);
    g.turn++;
    expect(noCrates(g, 'USA')).toBeNull();
    expect(cratesLeft(g, 'USA')).toBe(3);
  });
  it('off: one group a month and no more, for nothing, in the words there were', () => {
    const g = war(false), to = fields(g), four = groups(g);
    const before = Object.keys(g.flags).length;
    expect(shipAir(g, four[0], to)).toBe(true);
    expect(whyNotMoveAir(g, four[1], to)).toBe(SHIP_AIR_ONE);
    expect(shipAir(g, four[1], to)).toBe(false);
    expect(liftLeft(g, 'USA')).toBe(6);
    expect(Object.keys(g.flags).length).toBe(before + 1);
    expect(cratesTip(g, 'USA')).toBe(SHIP_AIR_TIP);
    expect(cratesCost(g, 'USA')).toBe('');
  });
  it('the army\'s ships come first: with none left over only the free one sails, and it is told why', () => {
    const g = war(true), to = fields(g), four = groups(g);
    useLift(g, 'USA', 6);
    expect(shipAir(g, four[0], to)).toBe(true);
    expect(whyNotMoveAir(g, four[1], to)).toBe(CRATED.says.lift);
  });
  it('a country with ships for one corps still sends one group a month', () => {
    const g = war(true, 1), to = fields(g), four = groups(g);
    expect(shipAir(g, four[0], to)).toBe(true);
    expect(whyNotMoveAir(g, four[1], to)).toBe(CRATED.says.none);
    expect(liftLeft(g, 'USA')).toBe(1);
  });
  it('a group that has moved this month, or a field with no room for it, is refused as before', () => {
    const g = war(true), to = fields(g), four = groups(g);
    expect(shipAir(g, four[0], to)).toBe(true);
    four[1].moved = g.turn;
    expect(shipAir(g, four[1], to)).toBe(false);
    four[2].ftr = 9000;
    expect(shipAir(g, four[2], to)).toBe(false);
    expect(liftLeft(g, 'USA')).toBe(6);
  });
});

describe('the words', () => {
  it('say what the next one costs and how many can still go', () => {
    const g = war(true), to = fields(g), four = groups(g);
    expect(cratesTip(g, 'USA')).toContain('sails at no cost, and 3 more can follow');
    shipAir(g, four[0], to);
    expect(cratesTip(g, 'USA')).toContain('3 more air groups can sail this month');
    expect(cratesCost(g, 'USA')).toBe(CRATED.says.place);
    shipAir(g, four[1], to); shipAir(g, four[2], to);
    expect(cratesTip(g, 'USA')).toContain('1 more air group can sail this month');
    shipAir(g, four[3], to);
    expect(cratesTip(g, 'USA')).toBe(CRATED.says.share);
    for (const line of [cratedSays(true), cratedSays(false), ...Object.values(CRATED.says)]) expect(line).not.toMatch(/—|\bdeck\b/);
  });
});

describe('where the rule reads, and the save', () => {
  it('only in the grand campaign on the whole-world chart, at the stops that keep no book', () => {
    const g = war(true);
    expect(cratedOn(g)).toBe(true);
    g.flags.hist = 1; expect(cratedOn(g)).toBe(false);
    g.flags.hist = 2; expect(cratedOn(g)).toBe(false);
    g.flags.hist = 5; expect(cratedOn(g)).toBe(true);
    g.flags.open = 0; expect(cratedOn(g)).toBe(false);
  });
  it('the count of a month is kept through a save, and an old month\'s count is nothing', () => {
    const g = war(true), to = fields(g), four = groups(g);
    shipAir(g, four[0], to); shipAir(g, four[1], to);
    const back = loadGame(saveGame(g))!;
    expect(cratesLeft(back, 'USA')).toBe(2);
    back.turn += 1;
    expect(cratesLeft(back, 'USA')).toBe(3);
  });
});

describe('the bridge and the C++ rows', () => {
  it('the switch goes on and off in any month, and the view says how it stands', () => {
    TC.load(saveGame(war(false)));
    expect(TC.view().cratedAir).toBe(false);
    const on = TC.act('cratedairrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toBe(cratedSays(true));
    expect(TC.view().cratedAir).toBe(true);
    expect(TC.act('cratedairrule:off').note).toBe(cratedSays(false));
    expect(TC.view().cratedAir).toBe(false);
  });
  it('ships off, with its row in Options', () => {
    const at = (p: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${p}`, 'utf8');
    const row = at('Release2Ship.cpp').split('\n').find((l) => l.includes('TEXT("cratedair")'))!;
    expect(row).toContain('TEXT("cratedairrule"), false,');
    expect(at('Campaign/CampaignPlayerController.cpp')).toContain('Add(TEXT("cratedairrule"), TEXT("More air groups by sea")');
    expect(at('Campaign/CampaignSession.cpp')).toContain('TEXT("cratedAir"), Out.bCratedAir');
    expect(cratedSet(war(false))).toBe(false);
  });
});
