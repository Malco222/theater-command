// An army for two oceans (release 2; the Pacific playtest's find of 24 December 2026, note J69: computer America
// hardly lands on Japan's shores). src/campaign/twooceans.ts, data/campaign/twooceans.json, behind the switch
// g.flags.twooceans; read by world.ts armyIdle, staff.ts oceanBase and ai.ts hop and ferry. The gate: off, a beaten
// garrison's remnant that came home counts as a corps of the army at home, a base may stand on an atoll, and a shore
// behind a closed sea keeps its place in the plan. On, the remnant is a guard at home and no more, the base stands
// where there is room for an army, and a sea closed three months running sends the plan to the next shore.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { endStaffMonth, ferry, hop, hopWatch } from '../src/campaign/ai';
import { addCorps, atWar, computeSupply, createGame, declareWar } from '../src/campaign/game';
import { islandOf, roomLeft } from '../src/campaign/islands';
import { NAVY, closedTo, seaPath } from '../src/campaign/navy';
import { doorQuay, oceanRuns, seaFoe, startOpen } from '../src/campaign/staff';
import { TWO, remnant, setTwoOceans, twoOceansHelp, twoOceansOn } from '../src/campaign/twooceans';
import type { Corps, Game, Region } from '../src/campaign/types';
import { armyIdle, overseasOf, sailings } from '../src/campaign/world';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** The whole world in the month after Japan's strike, with America, Britain, the Dutch and the dominions at war with it; nobody plays. */
const pacificWar = (turn = 32, seed = 3): Game => {
  const g = startOpen(createGame(seed, null));
  g.turn = turn;
  for (const e of ['USA', 'UK', 'NED', 'AUS', 'NZL']) if (!atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
  if (!atWar(g, 'USA', 'GER')) declareWar(g, 'GER', 'USA');
  g.turn = turn;
  return g;
};
/** Takes every field corps of a country off the ground it calls home. */
const emptyHome = (g: Game, nat: string): void => {
  for (const r of g.regions) {
    if (r.owner !== nat || r.overseas) continue;
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat === nat && c.kind !== 'fort') c.dead = true;
    r.units = r.units.filter((c) => !c.dead);
    if (r.garr) r.garr = r.garr.filter((c) => !c.dead);
  }
  g.corps = g.corps.filter((c) => !c.dead);
  g.nations[nat].queue = [];
};
let made = 0;
const put = (g: Game, nat: string, at: string, full = 1, str = full): Corps => {
  const c = addCorps(g, nat, `test corps ${++made}`, 'inf', 1, at, {});
  c.str = str;
  if (full < 1) c.full = full;
  c.hold = false;
  return c;
};
const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k === 'twooceans' || k.startsWith('st:hopShut'));

afterEach(() => { hopWatch.tell = null; });

describe('an army for two oceans: the switch', () => {
  it('is off in a new war, goes on and off by its act in any month, and off takes its marks with it', () => {
    TC().start({ human: 'UK', view: 'grand', seed: 7, world: true, ship: [] });
    const text = TC().save().text as string;
    expect(TC().view().twooceans).toBe(false);
    const on = TC().act('twooceansrule:on');
    expect([on.ok, on.view.twooceans]).toEqual([true, true]);
    expect(on.note).toContain('is on');
    const off = TC().act('twooceansrule:off');
    expect([off.ok, off.view.twooceans]).toEqual([true, false]);
    expect(off.note).toContain('is off');
    expect(TC().save().text).toBe(text);
    TC().r2Ship(['twooceansrule']);
    expect(TC().view().twooceans).toBe(true);
    const g = pacificWar();
    expect(twoOceansOn(g)).toBe(false);
    expect(setTwoOceans(g, true)).toBe(true);
    g.flags['st:hopShut:USA:5'] = 2;
    g.flags['st:hopShutAt:USA:5'] = 31;
    expect(setTwoOceans(g, false)).toBe(true);
    expect(marks(g)).toEqual([]);
  });

  it('is a grand campaign\'s own, and says plainly what it does', () => {
    const g = createGame(3, 'UK');
    expect(setTwoOceans(g, true)).toBe(false);
    expect(marks(g)).toEqual([]);
    const h = pacificWar();
    for (const on of [false, true]) { setTwoOceans(h, on); expect(twoOceansHelp(h)).not.toMatch(/—|flag|staff/); }
  });

  it('has its row in the ship list, ON since Brian picked "Let America build its army" on 24 December, and its switch under OPTIONS', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("twooceans"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("twooceansrule"\), true,/);
    expect(src('Campaign/CampaignPlayerController.cpp').split('twooceansrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("twooceansrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("twooceans"), Out.bTwoOceans)');
  });
});

describe('the army a country ships across an ocean', () => {
  /** America's home emptied, then so many remnants of a beaten garrison and so many whole corps on its West Coast. */
  const home = (left: number, whole: number, on: boolean): boolean => {
    const g = pacificWar();
    emptyHome(g, 'USA');
    for (let i = 0; i < left; i++) put(g, 'USA', ['San Francisco', 'Los Angeles', 'San Diego'][i % 3], 0.45);
    for (let i = 0; i < whole; i++) put(g, 'USA', ['San Francisco', 'Los Angeles', 'San Diego'][i % 3]);
    if (on) setTwoOceans(g, true);
    return armyIdle(g, 'USA');
  };
  const cap = (): number => { const g = pacificWar(), O = overseasOf(g, 'USA')!; return O.guard + Math.ceil(O.ahead * sailings(g, 'USA', O)); };

  it('off, a home full of beaten garrisons counts as an army and nothing more is raised', () => {
    const n = cap();
    expect(n).toBeGreaterThan(overseasOf(pacificWar(), 'USA')!.guard);
    expect([home(n, 0, false), home(n - 1, 0, false), home(n - 3, 3, false)]).toEqual([true, false, true]);
  });

  it('on, they are its guard and no more: corps are raised until the sailings ahead have theirs', () => {
    const n = cap(), guard = overseasOf(pacificWar(), 'USA')!.guard;
    expect(home(n + 5, 0, true)).toBe(false);
    // The guard is theirs, so whole corps are wanted for the sailings alone; without them, for the guard too.
    expect([home(guard + 5, n - guard, true), home(guard + 5, n - guard - 1, true)]).toEqual([true, false]);
    expect([home(0, n, true), home(0, n - 1, true)]).toEqual([true, false]);
  });

  it('a corps that has crossed the Pacific is no part of the army at home: off it is counted there, on it is not', () => {
    const full = (on: boolean, far: number): boolean => {
      const g = pacificWar();
      emptyHome(g, 'USA');
      if (on) setTwoOceans(g, true);
      for (let i = 0; i < far; i++) put(g, 'USA', ['Nikolayevsk', 'Petropavlovsk', 'Darwin'][i % 3]);
      return armyIdle(g, 'USA');
    };
    expect([full(false, cap()), full(true, cap())]).toEqual([true, false]);
  });

  it('a corps that is only worn down is no remnant: it fills up again', () => {
    const g = pacificWar();
    setTwoOceans(g, true);
    const worn = put(g, 'USA', 'San Francisco', 1, 0.3), beaten = put(g, 'USA', 'San Francisco', 0.45);
    expect([remnant(g, worn), remnant(g, beaten)]).toEqual([false, true]);
    setTwoOceans(g, false);
    expect(remnant(g, beaten)).toBe(false);
  });

  it('a country with no ocean to cross counts its remnants as it did', () => {
    const count = (on: boolean, n: number): boolean => {
      const g = pacificWar();
      emptyHome(g, 'BRA');
      for (let i = 0; i < n; i++) put(g, 'BRA', 'Rio de Janeiro', 0.4);
      if (on) setTwoOceans(g, true);
      return armyIdle(g, 'BRA');
    };
    for (const n of [0, 2, 8]) expect(count(true, n), String(n)).toBe(count(false, n));
  });

  it('the ferry brings a whole corps down to a quay where only remnants wait', () => {
    const month = (on: boolean): string => {
      const g = startOpen(createGame(3, null));
      declareWar(g, 'GER', 'USA');
      if (on) setTwoOceans(g, true);
      emptyHome(g, 'USA');
      computeSupply(g);
      const [run] = oceanRuns(g, 'USA');
      expect(run.ocean).toBe('atlantic');
      for (let i = 0; i < 3; i++) put(g, 'USA', run.from.name, 0.4);
      const c = put(g, 'USA', 'Kansas City');
      for (let i = 0; i < 8; i++) put(g, 'USA', 'Kansas City').hold = true;
      computeSupply(g);
      ferry(g, 'USA');
      endStaffMonth();
      return g.regions[c.reg].name === run.from.name ? 'on the quay' : g.regions[c.reg].name;
    };
    expect([month(false), month(true)]).toEqual(['Kansas City', 'on the quay']);
  });
});

describe('one corps formed, two quays that want it', () => {
  /** America at war on both oceans, nothing at home but one whole corps inland: the quay it is brought down to, with so many sailings unused on each ocean. */
  const goesTo = (on: boolean, atlantic: number, pacific: number): string => {
    const g = pacificWar();
    if (on) setTwoOceans(g, true);
    emptyHome(g, 'USA');
    const runs = oceanRuns(g, 'USA'), far = runs.find((x) => x.ocean !== 'atlantic')!, near = runs.find((x) => x.ocean === 'atlantic')!;
    g.flags['fy:USA:atlantic'] = atlantic;
    g.flags[`fy:USA:${far.ocean}`] = pacific;
    // (The door's own force and the guard stand elsewhere at home: corps on hold, that the staff does not move.)
    const door = doorQuay(g, 'USA');
    if (door) for (let i = 0; i < seaFoe(g, 'USA')!.L.force; i++) put(g, 'USA', door.name);
    for (let i = 0; i < 6; i++) put(g, 'USA', 'Kansas City').hold = true;
    const c = put(g, 'USA', 'Kansas City');
    computeSupply(g);
    ferry(g, 'USA');
    endStaffMonth();
    const at = g.regions[c.reg].name;
    return at === near.from.name ? 'Atlantic' : at === far.from.name ? 'Pacific' : at;
  };

  it('off, the Atlantic is always served first; on, the ocean whose ships have waited longest', () => {
    expect([goesTo(false, 0, 2), goesTo(false, 2, 0)]).toEqual(['Atlantic', 'Atlantic']);
    expect([goesTo(true, 0, 2), goesTo(true, 2, 0)]).toEqual(['Pacific', 'Atlantic']);
    // Both with two corps' sailings unused, as many as are ever kept: the Pacific's smaller share took longer to fill.
    expect([goesTo(false, 2, 2), goesTo(true, 2, 2)]).toEqual(['Atlantic', 'Pacific']);
  });
});

describe('the harbour the Pacific\'s army is built up in', () => {
  it('is no atoll that takes one corps more: the ships go on to a harbour with room', () => {
    const base = (on: boolean): { at: Region; room: boolean } => {
      const g = pacificWar();
      if (on) setTwoOceans(g, true);
      const [at] = oceanRuns(g, 'USA').find((x) => x.ocean !== 'atlantic')!.to;
      return { at, room: roomLeft(g, at, 'USA') >= (islandOf(g, at) ? 2 : 1) * TWO.room };
    };
    const off = base(false), on = base(true);
    expect([off.at.name, off.room]).toEqual(['Espiritu Santo', false]);
    expect(on.at.name).not.toBe(off.at.name);
    expect(on.room).toBe(true);
  });
});

describe('a shore whose sea stays closed', () => {
  /** Nine months of America's landing plan with Japan's battle fleets lying across the way from Manila to Formosa: what it aims at each month, and what it sets aside. */
  const plan = (on: boolean): string[] => {
    const g = pacificWar(40);
    if (on) setTwoOceans(g, true);
    const way = seaPath(g, 'USA', g.byName['Manila'], g.byName['Formosa'], { max: NAVY.landing.range, surprise: true })!;
    const fleets = g.fleets.filter((f) => f.nat === 'JAP');
    way.forEach((z, k) => { const f = fleets[k]; f.zone = z; f.stance = 'patrol'; f.ships = { ...f.ships, bb: f.ships.bb + 12, ca: f.ships.ca + 12, dd: f.ships.dd + 30 }; });
    expect(way.map((z) => closedTo(g, z, 'USA'))).toEqual(way.map(() => true));
    const told: string[] = [];
    for (let m = 0; m < 9; m++) {
      hopWatch.tell = (e) => { if (e.kind === 'aim' || e.kind === 'aside') told.push(`${m} ${e.kind} ${e.to.name}`); };
      hop(g, 'USA', null);
      hopWatch.tell = null;
      g.turn++;
    }
    if (on) expect(marks(g)).not.toEqual(['twooceans']); else expect(marks(g)).toEqual([]);
    setTwoOceans(g, false);
    expect(marks(g)).toEqual([]);
    return told;
  };

  it('on, no corps is brought up to a far harbour for it; off, one is', () => {
    /** What is brought up in one month with every sea round Japan's shores closed: the shores with no way open from the new harbour. */
    const brought = (on: boolean): [number, number] => {
      const g = pacificWar(40);
      if (on) setTwoOceans(g, true);
      const fleets = g.fleets.filter((f) => f.nat === 'JAP');
      const near = [...new Set(g.regions.filter((r) => r.port && r.ctrl === 'JAP').flatMap((r) => r.seas))];
      near.forEach((z, k) => { const f = fleets[k % fleets.length]; if (k < fleets.length) { f.zone = z; f.stance = 'patrol'; f.ships = { ...f.ships, bb: f.ships.bb + 12, ca: f.ships.ca + 12, dd: f.ships.dd + 30 }; } });
      for (const at of ['Pearl Harbor', 'Honolulu']) for (let i = 0; i < 2; i++) put(g, 'USA', at);
      computeSupply(g);
      let all = 0, shut = 0;
      hopWatch.tell = (e) => { if (e.kind === 'bring') { all++; if (!seaPath(g, 'USA', g.regions[e.force[0].reg], e.to, { max: NAVY.landing.range })) shut++; } };
      hop(g, 'USA', null);
      hopWatch.tell = null;
      return [all, shut];
    };
    const off = brought(false), on = brought(true);
    expect(off[1]).toBeGreaterThan(0);
    expect(on[1]).toBe(0);
  });

  it('off, keeps its place in the plan and the corps kept for it, month after month', () => {
    expect(plan(false)).toEqual([0, 1, 2, 3, 4, 5, 6, 7, 8].map((m) => `${m} aim Formosa`));
  });

  it('on, gives its place to the next after three months, and has it back three months later', () => {
    expect(plan(true)).toEqual([
      '0 aim Formosa', '1 aim Formosa', '2 aim Formosa', '3 aside Formosa', '3 aim Okinawa', '4 aim Okinawa', '5 aim Okinawa',
      '6 aim Formosa', '7 aim Formosa', '8 aim Formosa',
    ]);
  });
});
