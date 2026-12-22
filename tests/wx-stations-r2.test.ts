// Weather stations (release 2, wxstations.ts; Brian, 22 December 2026 02:54Z, "go"): posts and weather ships tell a
// country the weather that is coming, its raids, landings and battles pick their day, and the enemy hunts them. The
// same for every country. Behind its own switch, and only with the monthly weather on.
import { describe, expect, it } from 'vitest';
import { assessAir } from '../src/campaign/air';
import { createGame } from '../src/campaign/game';
import { upkeep } from '../src/campaign/economy';
import { fleetReach } from '../src/campaign/navy';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { setFog } from '../src/campaign/intel';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { WEATHER, forecastLine, setWeather, skyOf, zoneOfRegion, zoneOfSea } from '../src/campaign/weather';
import {
  WXS, aiStations, calmLanding, closeStation, forecastOf, forecastTold, heardStations, orderStation, pickedAim, pickedDay, raidStation, setStations, skyTold, stationRaidChance, stationRaidOdds,
  stationSites, stationsMonth, stationsOf, stationsOn, timesGale, whyNoStation, whyNoStationRaid, wxBill,
} from '../src/campaign/wxstations';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const zone = (key: string): number => WEATHER.zones.findIndex((z) => (z as unknown as { key: string }).key === key);
function seat(weather = true, stations = true): Game {
  const g = startOpen(createGame(4, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  if (weather) setWeather(g, true);
  if (stations) setStations(g, true);
  setFog(g, false);
  beginHuman(g);
  g.nations.UK.pp = 200;
  return g;
}
/** A sea of one weather zone that Britain's ships can keep a station in. */
const seaIn = (g: Game, key: string): number => g.seas.find((s) => zoneOfSea(g, s.id) === zone(key) && whyNoStation(g, 'UK', 'ship', s.id) === null)!.id;
/** Two reporting stations, one in the Atlantic and one in the Arctic: a good forecast for the Channel. */
function good(g: Game): Game {
  for (const key of ['atlantic', 'arctic']) (g.wx ??= []).push({ nat: 'UK', kind: 'ship', at: g.seas.find((s) => zoneOfSea(g, s.id) === zone(key))!.id, since: g.turn });
  return g;
}

describe('the switch', () => {
  it('off, no station stands, and a war of computers is the war without it, to the byte', () => {
    const run = (touch: boolean): string => {
      const g = startOpen(createGame(7, null));
      setWeather(g, true);
      if (touch) { setStations(g, true); good(g); setStations(g, false); }
      while (g.turn < 5) runTurnAI(g);
      return saveGame(g);
    };
    expect(run(true)).toBe(run(false));
  });
  it('needs the weather: with it off nothing is read, paid or set up', () => {
    const g = good(seat(false, true));
    expect(stationsOn(g)).toBe(false);
    expect(forecastOf(g, 'UK', zone('nwe'))).toBe(0);
    expect(wxBill(g, 'UK')).toBe(0);
    expect(whyNoStation(g, 'UK', 'ship', 0)).toMatch(/weather is switched off/);
  });
  it('is kept in a saved war', () => {
    const g = good(seat());
    expect(loadGame(saveGame(g))!.wx).toEqual(g.wx);
  });
});

describe('the forecast', () => {
  it('is a guess with none, fair with one, good with two, and an ally\'s station counts', () => {
    const g = seat(), z = zone('nwe');
    expect(forecastOf(g, 'UK', z)).toBe(0);
    expect(orderStation(g, 'UK', 'ship', seaIn(g, 'atlantic'))).toBeNull();
    expect(forecastOf(g, 'UK', z)).toBe(0); // not on station yet
    g.turn += WXS.ship.months;
    expect(forecastOf(g, 'UK', z)).toBe(0.5);
    g.wx!.push({ nat: 'FRA', kind: 'ship', at: g.seas.find((s) => zoneOfSea(g, s.id) === zone('arctic'))!.id, since: g.turn });
    expect(forecastOf(g, 'UK', z)).toBe(1);
    expect(forecastOf(g, 'GER', z)).toBe(0);
  });
  it('tells next month\'s sky as it will be', () => {
    const g = seat(), z = zone('nwe');
    expect(forecastTold(g, 'UK', z)).toBe(forecastLine(g, z));
    expect(skyTold(g, 'UK', z)).toBeNull();
    good(g);
    const told = skyTold(g, 'UK', z);
    expect(forecastTold(g, 'UK', z)).toMatch(/by your stations' reports/);
    g.turn++;
    expect(told).toBe(skyOf(g, z));
  });
  it('picks the clearest days for a raid and the calmest for a landing, half as well when it is fair', () => {
    const g = seat(), z = zone('nwe');
    expect(pickedAim(g, 'UK', z, 0.5)).toBe(0.5);
    good(g);
    expect(pickedAim(g, 'UK', z, 0.5)).toBeCloseTo(0.5 + 0.5 * WXS.raids);
    expect(pickedAim(g, 'UK', z, 1)).toBe(1);
    const kent = g.byName['Kent'].id;
    expect(calmLanding(g, 'UK', kent)).toBeCloseTo(1 + WXS.landing);
    g.wx!.pop();
    expect(pickedAim(g, 'UK', z, 0.5)).toBeCloseTo(0.5 + 0.25 * WXS.raids);
    expect(calmLanding(g, 'UK', kent)).toBeCloseTo(1 + WXS.landing / 2);
  });
  it('picks a clear day for the side strong in the air, and a grey one against it', () => {
    const g = good(seat()), z = zone('nwe');
    expect(pickedDay(g, 'UK', z, 0.5, 0.4)).toBeGreaterThan(0.5);
    expect(pickedDay(g, 'UK', z, 0.5, -0.4)).toBeLessThan(0.5);
    // Nobody flies under a closed sky, whatever he was told, and a clear one needs no picking.
    expect(pickedDay(g, 'UK', z, 0, 0.4)).toBe(0);
    expect(pickedDay(g, 'UK', z, 1, 0.4)).toBe(1);
  });
  it('is in the raid\'s own reckoning', () => {
    const g = seat();
    const ruhr = g.regions.find((r) => r.ctrl === 'GER' && r.fac > 0 && zoneOfRegion(g, r.id) === zone('central') )!;
    while (skyOf(g, zone('central')) !== 'cloud') g.turn++;
    const bombers = g.airFleets.filter((f) => f.nat === 'UK' && f.bmr > 0).slice(0, 1);
    const plain = assessAir(g, bombers, 'factory' as never, ruhr.id).aim;
    good(g);
    expect(assessAir(g, bombers, 'factory' as never, ruhr.id).aim).toBeGreaterThan(plain!);
  });
  it('lets a fleet time its passage through a gale', () => {
    const g = seat();
    setHeavySeas(g, true);
    g.turn = 14;
    const home = g.fleets.find((f) => f.nat === 'UK' && f.name === 'Home Fleet')!;
    const irish = g.seas.find((s) => s.name === 'North Sea')!.id;
    const before = fleetReach(g, home);
    good(g);
    expect(timesGale(g, 'UK', irish)).toBe(true);
    expect(fleetReach(g, home).length).toBeGreaterThan(before.length);
  });
});

describe('the stations', () => {
  it('cost money once and a little each month, and only so many can be kept', () => {
    const g = seat();
    const sites = stationSites(g, 'UK', 20);
    expect(sites.length).toBeGreaterThan(WXS.most);
    const pp = g.nations.UK.pp;
    for (const s of sites.slice(0, WXS.most)) expect(orderStation(g, 'UK', s.kind, s.at)).toBeNull();
    expect(g.nations.UK.pp).toBeCloseTo(pp - stationsOf(g, 'UK').reduce((t, s) => t + WXS[s.kind].cost, 0));
    expect(upkeep(g, 'UK').find((l) => l.key === 'wx')?.amount).toBeCloseTo(wxBill(g, 'UK'));
    expect(orderStation(g, 'UK', sites[WXS.most].kind, sites[WXS.most].at)).toMatch(/no more trained observers/);
    expect(closeStation(g, 'UK', sites[0].kind, sites[0].at)).toBeNull();
    expect(stationsOf(g, 'UK')).toHaveLength(WXS.most - 1);
  });
  it('are lost with their province, and a weather ship to the enemy\'s fleets', () => {
    const g = seat();
    const post = g.regions.find((r) => r.seas.length && r.ctrl === 'UK' && whyNoStation(g, 'UK', 'post', r.id) === null)!;
    orderStation(g, 'UK', 'post', post.id);
    stationsMonth(g);
    expect(stationsOf(g, 'UK')).toHaveLength(1);
    post.ctrl = 'GER';
    stationsMonth(g);
    expect(stationsOf(g, 'UK')).toHaveLength(0);
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/weather post .* is lost with the province/);
    // Three German fleets at sea on top of a ship: half the months it is sunk, over many months some are and some are not.
    const at = g.seas.find((s) => zoneOfSea(g, s.id) === zone('atlantic'))!.id;
    const foes = g.fleets.filter((f) => f.nat === 'GER' && Object.values(f.ships).some((n) => n > 0)).slice(0, 3);
    for (const f of foes) { f.zone = at; f.stance = 'patrol' as never; }
    let sunk = 0;
    for (let k = 0; k < 40; k++) { g.turn++; g.wx = [{ nat: 'UK', kind: 'ship', at, since: 1 }]; stationsMonth(g); if (!g.wx?.length) sunk++; }
    expect(sunk).toBeGreaterThan(8);
    expect(sunk).toBeLessThan(36);
  });
  it('can be raided once they have been heard, and not before', () => {
    const g = seat();
    const at = g.seas.find((s) => zoneOfSea(g, s.id) === zone('atlantic') && whyNoStation(g, 'UK', 'ship', s.id) === null)!.id;
    const s = { nat: 'GER', kind: 'ship' as const, at, since: g.turn };
    g.wx = [s];
    expect(heardStations(g, 'UK')).toHaveLength(0);
    expect(whyNoStationRaid(g, 'UK', s)).not.toBeNull();
    g.turn += WXS.heard;
    expect(heardStations(g, 'UK')).toEqual([s]);
    expect(whyNoStationRaid(g, 'UK', s)).toBeNull();
    expect(stationRaidChance(g, 'UK', s)).toBeGreaterThanOrEqual(WXS.raid.least);
    const pp = g.nations.UK.pp;
    const gone = raidStation(g, 'UK', s);
    expect(g.wx?.length ?? 0).toBe(gone ? 0 : 1);
    expect(g.nations.UK.pp).toBeCloseTo(pp - WXS.raid.cost);
    // One raid a month.
    g.wx = [s];
    expect(whyNoStationRaid(g, 'UK', s)).not.toBeNull();
  });
  it('a guard on a post makes the raid harder, and the raiders are not told of it', () => {
    const g = seat();
    const c = g.corps.find((x) => x.nat === 'GER' && !x.dead && g.regions[x.reg].seas.length)!;
    const s = { nat: 'GER', kind: 'post' as const, at: c.reg, since: 1 };
    g.wx = [s];
    const odds = stationRaidOdds(g, 'UK', s);
    expect(stationRaidChance(g, 'UK', s)).toBeLessThan(odds);
    const men = g.regions[c.reg].units;
    g.regions[c.reg].units = [];
    expect(stationRaidOdds(g, 'UK', s)).toBe(odds);
    g.regions[c.reg].units = men;
  });
});

describe('the computer countries', () => {
  it('set up stations of their own by the same rules, differently from war to war', () => {
    const wars = [3, 9].map((seed) => {
      const g = startOpen(createGame(seed, null));
      setWeather(g, true); setStations(g, true);
      while (g.turn < 9) runTurnAI(g);
      return g;
    });
    for (const g of wars) {
      expect(g.wx?.length ?? 0).toBeGreaterThan(0);
      for (const n of new Set(g.wx!.map((s) => s.nat))) expect(stationsOf(g, n).length).toBeLessThanOrEqual(WXS.ai.most);
    }
    expect(JSON.stringify(wars[0].wx)).not.toBe(JSON.stringify(wars[1].wx));
  });
  it('send no lone ship far out: only off their side\'s own coasts, or where it has a fleet at sea', () => {
    const g = seat();
    g.nations.GER.pp = 1000;
    let ships = 0, kept = 0;
    for (let k = 0; k < 60; k++) {
      const before = new Set(stationsOf(g, 'GER').map((s) => `${s.kind}:${s.at}`));
      const sites = new Map(stationSites(g, 'GER', Infinity).map((s) => [`${s.kind}:${s.at}`, s]));
      aiStations(g, 'GER');
      for (const s of stationsOf(g, 'GER')) {
        if (before.has(`${s.kind}:${s.at}`)) continue;
        kept++;
        if (s.kind !== 'ship') continue;
        ships++;
        const fleet = g.fleets.some((f) => f.stance !== 'port' && f.zone === s.at && ['GER', 'ITA'].includes(f.nat));
        expect(sites.get(`ship:${s.at}`)!.out <= 1 || fleet).toBe(true);
      }
      delete g.wx;
      g.turn++;
    }
    expect(kept).toBeGreaterThan(5);
    expect(ships).toBeGreaterThan(0);
  });
  it('never touch the player\'s own', () => {
    const g = seat();
    aiStations(g, 'UK');
    expect(g.wx).toBeUndefined();
  });
});
