// How many aircraft the battles in the air draw (src/battle/air/drawn.ts, TC.airDrawn; the Battle rules card's row "Every
// aircraft drawn", flyFullRaid). Brian, 25 December 2026: "why is the bomber movie showing only a few bombers?" Off, one
// model stands for several aircraft once more than 150 are up, as before; on, one for one up to 400. That the battle ends
// the same whatever is drawn is battle-air-scale.test.ts's.
import { afterEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { SKY } from '../src/battle/air/book';
import { airDrawn } from '../src/battle/air/drawn';
import { AirSim } from '../src/battle/air/sim';
import type { AirPlace } from '../src/battle/air/types';
import type { FieldTicket } from '../src/battle/core/types';
import { battleCalls } from '../unreal/TheaterCommand/Rules/battle-bridge';

type Ticket = FieldTicket<AirPlace>;
// The stand-in Bremen raid of the stock film (tools/air-record/spread.ts), imported as the module it is (tools/ is not in tsconfig).
interface Spread { bremen: (escorted: boolean) => { t: Ticket } }
const spread = (): Promise<Spread> => import(/* @vite-ignore */ ['..', 'tools', 'air-record', 'spread'].join('/')) as Promise<Spread>;

afterEach(() => { airDrawn(false); });

/** The aircraft up at the start and the models drawn for them. */
const seen = (t: Ticket, look?: number): { up: number; drawn: number; per: number } => {
  const s = new AirSim(t, { show: true, ...(look ? { look } : {}) });
  return { up: s.units.reduce((n, u) => n + u.n0, 0), drawn: s.units.reduce((n, u) => n + u.figures0, 0), per: s.units[0].per };
};

describe('every aircraft drawn (TC.airDrawn)', () => {
  it('off is the book\'s own budget; on, one model an aircraft, and off again after it', async () => {
    const { t } = (await spread()).bremen(true);
    const before = seen(t);
    expect(before.up).toBeGreaterThan(SKY.look.all);
    expect(before.per).toBeGreaterThan(1);
    expect(airDrawn(true)).toBe(SKY.look.full);
    const all = seen(t);
    expect(all.per).toBe(1);
    expect(all.drawn).toBe(all.up);
    expect(airDrawn()).toBe(SKY.look.full);
    expect(airDrawn(false)).toBe(SKY.look.all);
    expect(seen(t)).toEqual(before);
  });

  it('a budget asked for by name stays that: the browser page\'s, a recording\'s', async () => {
    const { t } = (await spread()).bremen(true);
    const page = seen(t, SKY.look.page);
    airDrawn(true);
    expect(seen(t, SKY.look.page)).toEqual(page);
  });

  it('the 3D game says it through the battle bridge, and hears how many', () => {
    const TC = battleCalls({ game: () => null as never, attack: () => null });
    expect(TC.airDrawn()).toEqual({ drawn: SKY.look.all });
    expect(TC.airDrawn(true)).toEqual({ drawn: SKY.look.full });
    expect(TC.airDrawn()).toEqual({ drawn: SKY.look.full });
    expect(TC.airDrawn(false)).toEqual({ drawn: SKY.look.all });
    expect(TC.airRules()).toEqual({ units: false, day: false, aces: false, rejoin: false, crash: false });
  });
});

describe("the 3D game's side (Unreal-only files, read as text: they cannot be built here)", () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
  it('its row on the Battle rules card, off there, and told to the rules before each battle in the air', () => {
    const rows = src('Battle/LandLive.cpp'), ship = src('Release2Ship.cpp'), sky = src('Battle/AirBattle.cpp');
    expect(rows).toMatch(/\{ TEXT\("flyFullRaid"\), TEXT\("Every aircraft drawn"\), TEXT\("[^"]+"\), TEXT\("TheaterAirNoFullRaid"\), false, TEXT\("TheaterAirFullRaid"\) \}/);
    expect(ship).toMatch(/\{ TEXT\("flyFullRaid"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("flyFullRaid"\), (true|false), /);
    const at = sky.indexOf('CallBattle(TEXT("airDrawn")'), start = sky.indexOf('CallBattle(Function, ArgumentsJson');
    expect(at).toBeGreaterThan(0);
    expect(at).toBeLessThan(start);
    // A battle of your own opens with no war running: the call must be among those answered then.
    const own = src('Campaign/CampaignSession.cpp');
    expect(own.slice(own.indexOf('bool IsOwnBattle('), own.indexOf('return Own.Contains(Function);'))).toContain('TEXT("airDrawn")');
  });
});
