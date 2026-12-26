// City defences (release 2; Brian 24 Nov 2026 22:08Z; city defences, the design director's ruling of 25 Nov 2026
// 02:23Z). One switch, 'cityDefences'. Slice 1: the switch, the data and the searchlights work: offered straight after
// the guns, by the guns' own rule, at 2 / 3 / 5, in a month, billed 0.015 a level, to level 3; and with the switch off
// nothing of it is offered, billed, written or read.
import { afterEach, describe, expect, it, vi } from 'vitest';
import optionsRows from '../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp?raw';
import cd from '../data/campaign/citydefences.json';
import { assessAir, fly, standingGuns, type AirAssess, type KnownDefence } from '../src/campaign/air';
import { setRaidFog, weighKnown } from '../src/campaign/airfog';
import { AC } from '../src/campaign/aircampaigns';
import { setAirPiece } from '../src/campaign/airversion';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { cityNight, cityNightShare, flakCut, flakCutMost, flakGround, flakLostWithTown, isFlakLine, lightsFloor, setFlakGround, townFlak, townFlakCut, townWorksAt, townWorksMonth, townWorksWorth } from '../src/campaign/citydefences';
import { SIEGE, besieged, fieldWalls, garrison, ringClosed, siegeMonth, siegeView, storesOf, townBonus } from '../src/campaign/siege';
import { townName, townSize } from '../src/campaign/towns';
import { atSea } from '../src/campaign/navy';
import { beginHuman, humanUp, orderMove, orderStorm, runTurnAI, stepAI, stormOutlook } from '../src/campaign/turn';
import { techOf } from '../src/campaign/tech';
import { WEATHER, setWeather, zoneOfRegion } from '../src/campaign/weather';
import stage from '../data/campaign/stage.json';
import places from '../data/campaign/places.json';
import { ARSENAL, aiArsenal, offers, workLevel, worksUpkeep, type Offer } from '../src/campaign/arsenal';
import { loadGame, saveGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { CITYDEF, LIGHTS_TOP, START_LAID, WORKS_TOP, cityDefences, cityDefencesOn, layStartGunsFromRecord, lightsAt, openCityDefences, setCityDefences } from '../src/campaign/citydefences';
import { cancelBuild, deliver, ledger, upkeepTotal } from '../src/campaign/economy';
import { assess, capture, createGame, endPhase, placeName, relocate, theWords } from '../src/campaign/game';
import { cityOrders } from '../src/campaign/orders';
import { GUARD_TOP } from '../src/campaign/guard';
import { startOpen } from '../src/campaign/staff';
import { arsenalOffers, orderArsenal } from '../src/campaign/turn';
import type { AirFleet, Build, Corps, Game, Region } from '../src/campaign/types';

/**
 * The switch turned on (or off) in a campaign under way on the bare ground of release 1: its record's start is marked as
 * laid first, so the lights and guns of the history start (slice 6) do not stand where these tests build their own.
 */
const switchBare = (g: Game, on: boolean): void => { if (on) g.flags[START_LAID] = 1; setCityDefences(g, on); };
const grand = (on: boolean): Game => { const g = startOpen(createGame(3, 'GER')); switchBare(g, on); g.nations.GER.pp = 500; return g; };
const offer = (g: Game, key: string, sel: number): Offer | undefined => offers(g, 'GER', sel).find((o) => o.key === key);
/** Lets a month go by for the order book and hands over what is due. */
const nextMonth = (g: Game): void => { g.turn += 1; deliver(g, 'GER'); };
const lightsFlags = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('wk:lights:'));
/** The offer keys release 1 lists at Hamburg (tests/arsenal.test.ts pins the same list). */
const OFF_KEYS = ['elite', 'corps:mtn', 'corps:inf', 'corps:mot', 'corps:art', 'corps:arm', 'corps:eng', 'para', 'air:ftr', 'air:bmr', 'ship:dd', 'ship:ss', 'ship:tp', 'ship:ca', 'ship:cv', 'ship:bb', 'work:factory', 'work:yard', 'work:aa', 'work:field', 'work:fort'];

describe('city defences: the switch and the data', () => {
  it('is off in stage.json, and one flag carries it', () => {
    expect((stage as Record<string, unknown>).cityDefences).toBe(false);
    expect(typeof (stage as Record<string, unknown>)._cityDefences).toBe('string');
    const g = startOpen(createGame(3, 'GER'));
    expect(g.flags.cityDefences).toBeUndefined();
    expect(cityDefences(g)).toBe(false);
    setCityDefences(g, true);
    expect(g.flags.cityDefences).toBe(1);
    expect(cityDefences(g) && cityDefencesOn(g)).toBe(true);
    setCityDefences(g, false);
    expect('cityDefences' in g.flags).toBe(false);
  });

  it('keeps every figure in the data file, each with its note', () => {
    expect(cd.night).toEqual({ dark: 0.2, radar: 0.45, lit: 0.2, both: 0.75 });
    expect(cd.saturation).toBe(100);
    expect(cd.fighters).toEqual([0, 0.002, 0.003, 0.004]);
    expect(cd.works).toEqual({ most: 3, worth: 0.3 });
    expect(cd.ground).toEqual({ armour: 0.07, most: 0.25, lost: 1 });
    expect(cd.ai).toEqual({ months: 2 });
    expect(cd.start.length).toBeGreaterThan(0);
    for (const k of ['night', 'saturation', 'fighters', 'works', 'ground', 'ai', 'start']) expect(typeof (cd as Record<string, unknown>)[`_${k}`], k).toBe('string');
    const w = ARSENAL.works.lights;
    expect(w.label).toBe('Searchlights');
    expect(w.cost).toEqual([0, 2, 3, 5]);
    expect(w.months).toBe(1);
    expect(w.upkeep).toBe(0.015);
    expect(w.blurb).toBe("Searchlights to hold the night bombers in their beams, by night and under a clear sky only. They help the night fighters a little, and where Fighter control's radar lays the guns, each level lights one level of anti-aircraft guns.");
  });
});

describe('city defences off: nothing of the searchlights', () => {
  it('offers the same list as release 1, bills nothing and writes no mark', () => {
    const g = grand(false);
    const r = g.byName['Hamburg'];
    expect(arsenalOffers(g, r.id).map((o) => o.key)).toEqual(OFF_KEYS);
    expect(offer(g, 'work:lights', r.id)).toBeUndefined();
    expect(orderArsenal(g, 'work:lights', r.id)).toBeNull();
    expect(g.nations.GER.queue).toHaveLength(0);
    for (let m = 0; m < 2; m++) nextMonth(g);
    expect(lightsFlags(g)).toEqual([]);
    // The start table is not laid with the switch off, even with a row in it.
    openCityDefences(g, [{ region: 'Hamburg', turns: [1], level: 2, mark: 'L', lay: true, why: 'a test row' }]);
    expect(lightsFlags(g)).toEqual([]);
  });

  it('reads no mark the ground keeps: no level, no upkeep, no ledger line', () => {
    const g = grand(false);
    const r = g.byName['Hamburg'];
    const before = upkeepTotal(g, 'GER');
    const lines = worksUpkeep(g, 'GER');
    g.flags[`wk:lights:${r.id}`] = 3;
    expect(lightsAt(g, r.id)).toBe(0);
    expect(worksUpkeep(g, 'GER')).toEqual(lines);
    expect(upkeepTotal(g, 'GER')).toBe(before);
    expect(ledger(g, 'GER').upkeep.some((l) => l.key === 'works:lights')).toBe(false);
    expect(offer(g, 'work:lights', r.id)).toBeUndefined();
  });
});

describe('city defences on: the searchlights work', () => {
  it('is offered straight after the guns, on any ground the nation holds', () => {
    const g = grand(true);
    const r = g.byName['Hamburg'];
    const keys = arsenalOffers(g, r.id).map((o) => o.key);
    expect(keys.filter((k) => k !== 'work:lights')).toEqual(OFF_KEYS);
    expect(keys.indexOf('work:lights')).toBe(keys.indexOf('work:aa') + 1);
    const o = offer(g, 'work:lights', r.id)!;
    expect(o.group).toBe('works');
    expect(o.label).toBe('Searchlights');
    expect(o.note).toBe(`${r.name} has no searchlights.`);
    expect(o.why).toBeNull();
    expect(offer(g, 'work:lights', g.byName['Paris'].id)!.why).toMatch(/not in your hands/);
    expect(offer(g, 'work:lights', -1)!.why).toMatch(/Pick one of your own provinces/);
  });

  it('costs 2, 3 and 5, is delivered in a month, bills 0.015 a level and stops at level 3', () => {
    const g = grand(true);
    const r = g.byName['Hamburg'];
    const before = upkeepTotal(g, 'GER');
    for (let lv = 1; lv <= LIGHTS_TOP; lv++) {
      const o = offer(g, 'work:lights', r.id)!;
      expect(o.size).toBe(`level ${lv}`);
      expect(o.cost).toBe([0, 2, 3, 5][lv]);
      expect(o.months).toBe(1);
      expect(o.upkeep).toBe(0.015);
      const pp = g.nations.GER.pp;
      const b = orderArsenal(g, 'work:lights', r.id)!;
      expect(b.item).toBe('lights');
      expect(b.eta).toBe(g.turn + 1);
      expect(b.name).toBe(`Searchlights, level ${lv}, at ${r.name}`);
      expect(g.nations.GER.pp).toBeCloseTo(pp - o.cost, 9);
      expect(lightsAt(g, r.id)).toBe(lv - 1);
      nextMonth(g);
      expect(lightsAt(g, r.id)).toBe(lv);
      expect(g.headlines.some((h) => h.text === `The searchlights at ${r.name} are in place: level ${lv}.`)).toBe(true);
    }
    expect(offer(g, 'work:lights', r.id)!.why).toBe(`The searchlights at ${r.name} are as many as they can be.`);
    expect(orderArsenal(g, 'work:lights', r.id)).toBeNull();
    expect(upkeepTotal(g, 'GER') - before).toBeCloseTo(3 * 0.015, 9);
    const line = ledger(g, 'GER').upkeep.find((l) => l.key === 'works:lights')!;
    expect(line).toMatchObject({ label: 'Searchlights', count: 3 });
    expect(line.amount).toBeCloseTo(0.045, 9);
    // The guns' own line is untouched by them.
    expect(ledger(g, 'GER').upkeep.find((l) => l.key === 'works:aa')?.count ?? 0).toBe(Object.keys(g.flags).filter((k) => k.startsWith('wk:aa:') && g.regions[+k.slice(6)].ctrl === 'GER').reduce((n, k) => n + g.flags[k], 0));
  });

  it('counts the levels on order, and gives the money back in the month it was ordered', () => {
    const g = grand(true);
    const r = g.byName['Hamburg'];
    const pp = g.nations.GER.pp;
    const a = orderArsenal(g, 'work:lights', r.id)!;
    const o = offer(g, 'work:lights', r.id)!;
    expect(o.size).toBe('level 2');
    expect(o.cost).toBe(3);
    expect(o.note).toBe(`${r.name} has no searchlights, level 1 building.`);
    expect(cancelBuild(g, 'GER', a.id)).toBe(true);
    expect(g.nations.GER.pp).toBeCloseTo(pp, 9);
    expect(g.nations.GER.queue).toHaveLength(0);
    // Lost with the ground before it was finished: not built.
    const b = orderArsenal(g, 'work:lights', r.id)!;
    r.ctrl = 'UK';
    nextMonth(g);
    expect(workLevel(g, 'lights', r.id)).toBe(0);
    expect(b.item).toBe('lights');
  });

  it('reads as searchlights in the order book', () => {
    const g = grand(true);
    const r = g.byName['Hamburg'];
    orderArsenal(g, 'work:lights', r.id);
    const line = cityOrders(g, 'GER').find((c) => c.region === r.id)!.lines.find((l) => l.sign === 'lights')!;
    expect(line.label).toBe('searchlight battery');
    expect(line.plural).toBe('searchlight batteries');
    expect(line.mark).toBe('');
  });
});

describe('city defences turned off in a campaign under way', () => {
  it('stops the offer, the upkeep and every read, and leaves the mark on the ground', () => {
    const g = grand(true);
    const r = g.byName['Hamburg'];
    orderArsenal(g, 'work:lights', r.id);
    nextMonth(g);
    expect(lightsAt(g, r.id)).toBe(1);
    const pending = orderArsenal(g, 'work:lights', r.id)!;
    setCityDefences(g, false);
    expect(offer(g, 'work:lights', r.id)).toBeUndefined();
    expect(lightsAt(g, r.id)).toBe(0);
    expect(worksUpkeep(g, 'GER').some((l) => l.key === 'works:lights')).toBe(false);
    expect(g.flags[`wk:lights:${r.id}`]).toBe(1);
    // The order paid for waits in the book with the switch off: no mark is written.
    nextMonth(g);
    expect(g.flags[`wk:lights:${r.id}`]).toBe(1);
    expect(g.nations.GER.queue.some((b: Build) => b.id === pending.id)).toBe(true);
    // On again: the level stands, and the order waiting is delivered.
    setCityDefences(g, true);
    expect(lightsAt(g, r.id)).toBe(1);
    nextMonth(g);
    expect(lightsAt(g, r.id)).toBe(2);
    expect(g.nations.GER.queue.some((b: Build) => b.id === pending.id)).toBe(false);
  });
});

describe('city defences: the history start', () => {
  it('lays a table only with the switch on, by province, keeping the higher level', () => {
    const g = grand(true);
    const ham = g.byName['Hamburg'], ber = g.byName['Berlin'];
    g.flags[`wk:lights:${ber.id}`] = 3;
    const row = (region: string, level: number, why: string) => ({ region, turns: [1], level, mark: 'L' as const, lay: true, why });
    openCityDefences(g, [
      row('Hamburg', 2, 'a test row'),
      row('Berlin', 1, 'a test row: the higher level stays'),
      row('Nowhere at all', 3, 'a test row: no such province'),
      row('Bremen', 9, 'a test row: clamped to the top'),
    ]);
    expect(lightsAt(g, ham.id)).toBe(2);
    expect(lightsAt(g, ber.id)).toBe(3);
    expect(lightsAt(g, g.byName['Bremen'].id)).toBe(LIGHTS_TOP);
  });

  it('opens a campaign with the switch set where stage.json sets it: off, nothing laid', () => {
    const g = startOpen(createGame(3, 'GER'));
    expect(lightsFlags(g)).toEqual([]);
  });
});

// ---- Slice 2: the guns by night, the night fighters' floor, the raid card ----------------------------------------

// A zone's sky forced for every month, for a test, and put back after (as tests/weather-127.test.ts does).
const keptSky: [number, [number, number, number][]][] = [];
afterEach(() => { while (keptSky.length) { const [i, o] = keptSky.pop()!; WEATHER.zones[i].odds = o; } });

interface Night { on?: boolean; guns?: number; lights?: number; radar?: boolean; bombers?: number; fighters?: boolean; cloud?: boolean; ac?: boolean; turn?: number }
/**
 * The RAF's bombers by night over the Ruhr in August 1940 (turn 12): one group of `bombers`, and the German fighters
 * kept only when asked for. `radar`: Germany holds Fighter control. `cloud`: weather on, cloud over the Ruhr.
 */
function ruhrByNight(o: Night = {}): { g: Game; t: number; f: AirFleet; a: () => AirAssess } {
  const g = startOpen(createGame(7, null));
  const t = g.byName.Ruhr.id;
  if (o.cloud) {
    const i = zoneOfRegion(g, t);
    keptSky.push([i, WEATHER.zones[i].odds]);
    WEATHER.zones[i].odds = Array.from({ length: 12 }, () => [0, 10, 0] as [number, number, number]);
    setWeather(g, true);
  }
  g.turn = o.turn ?? 12;
  switchBare(g, o.on ?? true);
  if (o.ac) g.flags.ac = 1;
  const f = g.airFleets.find((x) => x.nat === 'UK' && x.bmr > 0 && x.ship === undefined)!;
  f.bmr = o.bombers ?? 300;
  f.ftr = 0;
  if (!o.fighters) for (const x of g.airFleets) if (x.nat === 'GER') x.ftr = 0;
  // (The Ruhr opens with level 1 guns: the test sets its own, or none.)
  if (o.guns) g.flags[`wk:aa:${t}`] = o.guns; else delete g.flags[`wk:aa:${t}`];
  if (o.lights) g.flags[`wk:lights:${t}`] = o.lights;
  if (o.radar) techOf(g, 'GER')!.done.push(AC.radar.control);
  return { g, t, f, a: () => assessAir(g, [f], 'night', t) };
}
/** The built guns' own term in a night raid with no fighters: the bombers lost less the standing flak's (0.01 x 0.7). */
const gunsTerm = (a: AirAssess, cloud = 1): number => a.gunLoss - 0.01 * cloud * 0.7;
const line = (a: AirAssess, label: string) => a.lines.find((l) => l.label === label);
/**
 * An assessment over the Ruhr as the switch-off game prints it. With the switch on the guns line names its place as
 * the news does, "the factories of the Ruhr" (the UI director, 26 Nov 2026 04:10Z): words only, so everything else of
 * a switch-on assessment must still equal the switch-off one.
 * (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026. Release 1.5.2 on the Play
 * line gives a place its article wherever the game prints it, the switch off too (the UI director's final read of 25
 * Nov 2026, 15:42Z), so the switch-off game now prints "the factories of the Ruhr" as well and there is nothing left
 * to read bare: a switch-on assessment equals the switch-off one whole. The name is kept so the tests below read as
 * they did.)
 */
const bareRuhr = (a: AirAssess): AirAssess => a;

describe('city defences: the guns by night (slice 2)', () => {
  it('gives the worked figures of the ruling: 300 bombers, level 3 guns, a clear sky', () => {
    expect(gunsTerm(ruhrByNight({ guns: 3 }).a())).toBeCloseTo(0.00504, 9);
    expect(gunsTerm(ruhrByNight({ guns: 3, lights: 3 }).a())).toBeCloseTo(0.00504, 9);
    expect(gunsTerm(ruhrByNight({ guns: 3, radar: true }).a())).toBeCloseTo(0.01134, 9);
    expect(gunsTerm(ruhrByNight({ guns: 3, lights: 3, radar: true }).a())).toBeCloseTo(0.0189, 9);
    expect(gunsTerm(ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 900 }).a())).toBeCloseTo(0.01386, 9);
    const r = ruhrByNight({ guns: 3, lights: 1, radar: true });
    expect(cityNightShare(r.g, r.t, 100, 'clear')).toBeCloseTo((2 * 0.45 + 0.75) / 3, 12);
    expect(cityNightShare(r.g, r.t, 100, 'clear')).toBeCloseTo(0.55, 12);
    // The bombers' loss is the guns' and the standing flak's alone here, so the card's two figures agree with it.
    const a = ruhrByNight({ guns: 3, lights: 3, radar: true }).a();
    expect(a.bomberLoss).toBeCloseTo(a.gunLoss, 12);
  });

  it('a blind radar lays no gun: the guns fire as in a town with none, by the dark alone (the last parameter, off unless asked)', () => {
    const r = ruhrByNight({ guns: 3, lights: 2, radar: true });
    const seen = cityNight(r.g, r.t, 200, 'clear'), blind = cityNight(r.g, r.t, 200, 'clear', true);
    expect(seen.radar).toBe(true);
    expect(seen.litShare).toBeGreaterThan(0);
    expect(blind.radar).toBe(false);
    expect(blind.litShare).toBe(0);
    // No radar: the dark cell and the lit cell with no radar are both 0.20, so the lights add nothing to the guns.
    expect(blind.share).toBeCloseTo(0.2, 12);
    expect(blind.share).toBeLessThan(seen.share);
    expect(cityNightShare(r.g, r.t, 200, 'clear', true)).toBe(blind.share);
    // The very figures of the same town with no radar built.
    const none = ruhrByNight({ guns: 3, lights: 2 });
    expect(blind).toEqual(cityNight(none.g, none.t, 200, 'clear'));
    // The guns, the lights and the sky are read as they stand, and nothing changes for a caller who does not ask.
    expect([blind.guns, blind.lights, blind.lit, blind.sat]).toEqual([seen.guns, seen.lights, seen.lit, seen.sat]);
    expect(cityNight(r.g, r.t, 200, 'clear', false)).toEqual(seen);
    expect(cityNightShare(r.g, r.t, 200, 'clear')).toBe(seen.share);
    expect(cityNightShare(r.g, r.t, 200, 'cloud', true)).toBeCloseTo(0.2, 12);
  });

  it('lets the lights do less of their work against more bombers than they can hold', () => {
    const r = ruhrByNight({ guns: 3, lights: 2, radar: true });
    expect(cityNight(r.g, r.t, 200, 'clear').sat).toBe(1);
    expect(cityNight(r.g, r.t, 400, 'clear').sat).toBeCloseTo(0.5, 12);
    expect(cityNight(r.g, r.t, 400, 'clear').share).toBeCloseTo((1 * 0.45 + 2 * (0.45 + 0.3 * 0.5)) / 3, 12);
    expect(cityNight(r.g, r.t, 400, 'clear').litShare).toBeCloseTo((2 * 0.5) / 3, 12);
    const a = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 900 }).a();
    expect(line(a, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'More bombers than the lights can hold', effect: 'About 900 bombers over the Ruhr, and a beam holds one at a time: the lights do about 33% of their work.' });
    expect(a.lights).toEqual({ level: 3, cloud: false, lit: 1 / 3 });
    expect(line(a, 'Anti-aircraft guns')!.effect).toBe('They stop 45% of the bombing. By night they fire by radar and searchlight, and bring down about 55% as many bombers as they would by day.');
  });

  it('under cloud: the lights are dark, the floor is off, and the radar share stays', () => {
    const a = ruhrByNight({ guns: 3, lights: 3, radar: true, cloud: true }).a();
    expect(a.sky).toBe('cloud');
    expect(a.lights).toEqual({ level: 3, cloud: true, lit: 0 });
    // Cloud keeps its own price beside the table (weather, ruling 127: 0.5 by night).
    expect(gunsTerm(a, 0.5)).toBeCloseTo(3 * 0.012 * 0.7 * 0.5 * 0.45, 12);
    expect(line(a, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'Cloud over the Ruhr', effect: 'The searchlights cannot see the bombers through it.' });
    expect(line(a, 'Anti-aircraft guns')!.effect).toBe('They stop 45% of the bombing. By night they fire by radar, and bring down about 45% as many bombers as they would by day.');
    // No floor for the night fighters under cloud: the same fighters meet the raid, lights or none.
    const lit = ruhrByNight({ lights: 3, cloud: true, fighters: true, ac: true }).a(), dark = ruhrByNight({ cloud: true, fighters: true, ac: true }).a();
    expect(dark.D).toBeGreaterThan(0);
    expect(lit.D).toBe(dark.D);
  });

  it('gives the night fighters a floor, never a multiplier, with lights and neither guns nor radar', () => {
    // Air campaigns on, no Fighter control: Germany's dated row is its first, 0.001, under the level 3 floor 0.004.
    const dark = ruhrByNight({ fighters: true, ac: true }).a();
    const lit = ruhrByNight({ lights: 3, fighters: true, ac: true }).a();
    expect(dark.D).toBeGreaterThan(0);
    expect(lit.D).toBeCloseTo(dark.D * (0.004 / 0.001), 9);
    expect(ruhrByNight({ lights: 1, fighters: true, ac: true }).a().D).toBeCloseTo(dark.D * (0.002 / 0.001), 9);
    // Fighter control in 1943: the dated row (0.022 from turn 41) is above every floor, and the lights add nothing.
    const row = ruhrByNight({ fighters: true, ac: true, radar: true, turn: 41 }).a();
    expect(ruhrByNight({ lights: 3, fighters: true, ac: true, radar: true, turn: 41 }).a().D).toBe(row.D);
    // Release 1's flat 0.03 likewise.
    expect(ruhrByNight({ lights: 3, fighters: true }).a().D).toBe(ruhrByNight({ fighters: true }).a().D);
    // And with no guns the card says what they do.
    expect(line(lit, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'Level 3 searchlights over the Ruhr', effect: 'There are no guns built here for them to light. They help the night fighters a little.' });
    expect(line(lit, 'Anti-aircraft guns')).toBeUndefined();
    expect(lit.lights).toEqual({ level: 3, cloud: false, lit: 0 });
  });

  it('replaces the night guns of ruling 107(b) rather than halving them again', () => {
    const r = ruhrByNight({ guns: 3 });
    setAirPiece(r.g, 'night', true);
    expect(gunsTerm(r.a())).toBeCloseTo(0.00504, 9);
    const both = ruhrByNight({ guns: 3, lights: 3, radar: true });
    setAirPiece(both.g, 'night', true);
    expect(gunsTerm(both.a())).toBeCloseTo(0.0189, 9);
    // By day the switch moves nothing: the guns are worth their day figure.
    const day = ruhrByNight({ guns: 3, lights: 3, radar: true }), off = ruhrByNight({ guns: 3, lights: 3, radar: true, on: false });
    // (Its one difference is the guns line's place, named with its article: the UI director, 26 Nov 2026 04:10Z.)
    const byDay = assessAir(day.g, [day.f], 'bomb', day.t), byDayOff = assessAir(off.g, [off.f], 'bomb', off.t);
    // (Rewritten at the join, 15 December 2026: release 1.5.2 gives the place its article with the switch off too.)
    expect(line(byDay, 'Anti-aircraft guns')!.value).toBe('Level 3 guns ring the factories of the Ruhr');
    expect(line(byDayOff, 'Anti-aircraft guns')!.value).toBe('Level 3 guns ring the factories of the Ruhr');
    expect(bareRuhr(byDay)).toEqual(byDayOff);
  });

  it('words the searchlights line in each of its forms, and the guns by night in theirs', () => {
    const some = ruhrByNight({ guns: 3, lights: 2, radar: true, bombers: 200 }).a();
    expect(line(some, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'Level 2 searchlights over the Ruhr', effect: 'With radar laying the guns, they light two of the three levels of guns built here, and they help the night fighters a little.' });
    expect(line(some, 'Anti-aircraft guns')).toEqual({ label: 'Anti-aircraft guns', value: 'Level 3 guns ring the factories of the Ruhr', effect: `They stop 45% of the bombing. By night they fire by radar and searchlight, and bring down about ${Math.round(((1 * 0.45 + 2 * 0.75) / 3) * 100)}% as many bombers as they would by day.` });
    expect(some.lights).toEqual({ level: 2, cloud: false, lit: 2 / 3 });
    const all = ruhrByNight({ guns: 2, lights: 3, radar: true }).a();
    expect(line(all, 'Searchlights')!.effect).toBe('With radar laying the guns, they light every level of the guns built here, and they help the night fighters a little.');
    expect(all.lights!.lit).toBe(1);
    const blind = ruhrByNight({ guns: 3, lights: 3 }).a();
    expect(line(blind, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'Level 3 searchlights over the Ruhr', effect: "Without Fighter control's radar to lay the guns, they help only the night fighters, a little." });
    expect(line(blind, 'Anti-aircraft guns')!.effect).toBe('They stop 45% of the bombing. By night they fire blind, and bring down about 20% as many bombers as they would by day.');
    expect(blind.lights).toEqual({ level: 3, cloud: false, lit: 0 });
    // No lights: no searchlights line, the guns' night clause, and the reading at level 0.
    const none = ruhrByNight({ guns: 1 }).a();
    expect(line(none, 'Searchlights')).toBeUndefined();
    expect(line(none, 'Anti-aircraft guns')!.effect).toBe('They stop 15% of the bombing. By night they fire blind, and bring down about 20% as many bombers as they would by day.');
    expect(none.lights).toEqual({ level: 0, cloud: false, lit: 0 });
    // By day nothing of it.
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true });
    const day = assessAir(r.g, [r.f], 'bomb', r.t);
    expect(line(day, 'Searchlights')).toBeUndefined();
    expect(line(day, 'Anti-aircraft guns')!.effect).toBe('They stop 45% of the bombing and bring down more of the bombers');
    expect('lights' in day).toBe(false);
  });

  it('names the searchlights after the guns on the bomb and night targets, only with the switch on', () => {
    for (const on of [true, false]) {
      const { g, t } = ruhrByNight({ on, guns: 3, lights: 2 });
      for (const kind of ['night', 'bomb'] as const) {
        const what = raidTargets(g, kind, 'UK').find((x) => x.id === t)!.what;
        expect(what).toMatch(on ? /1,080 guns built \(360 heavy\) and 60 light, level 2 searchlights$/ : /1,080 guns built \(360 heavy\) and 60 light$/);
      }
    }
  });

  it('flies as the card says: the report keeps the card and the searchlights\' reading', () => {
    const r = ruhrByNight({ guns: 3, lights: 2, radar: true, fighters: true, ac: true, bombers: 200 });
    const a = r.a();
    const rep = fly(r.g, 'UK', 'night', r.t, [r.f], ':cd2')!;
    expect(rep.lights).toEqual(a.lights);
    expect(rep.lights).toEqual({ level: 2, cloud: false, lit: 2 / 3 });
    expect(rep.lines).toEqual(a.lines);
    // The card's guns figure is the result's: the guns' term and the line's share are one figure.
    const share = cityNightShare(r.g, r.t, a.B, a.sky);
    expect(line(a, 'Anti-aircraft guns')!.effect).toContain(`about ${Math.round(share * 100)}% as many bombers`);
    expect(a.gunLoss).toBeCloseTo((0.01 + 3 * 0.012 * share) * 0.7, 12);
    expect(line(a, 'Flak')!.effect).toContain(`about ${Math.round(a.gunLoss * 100)}%`);
  });

  // (The air rules thread, 26 Nov 2026: a town raid's guns line names the town, and the Searchlights line names the
  // province. The two never meet on one card: only the mission 'night' flies by night, so only its forecast reads the
  // night's defences. If a town raid ever flies by night, this fails, and the Searchlights line should then name the
  // town as the guns line does.)
  it('prints the Searchlights line on a night raid only: a raid on the town or on the factories by day carries none', () => {
    const r = ruhrByNight({ guns: 2, lights: 2, radar: true });
    const night = r.a();
    expect(line(night, 'Searchlights')).toBeDefined();
    expect(night.lights).toBeDefined();
    for (const m of ['town', 'bomb'] as const) {
      const day = assessAir(r.g, [r.f], m, r.t);
      expect(day.lines.some((l) => l.label === 'Searchlights' || /searchlight/i.test(`${l.value} ${l.effect ?? ''}`)), m).toBe(false);
      expect(day.lights, m).toBeUndefined();
    }
  });
});

describe('city defences off: the night raid is as it was (slice 2)', () => {
  it('reads no searchlights the ground keeps, no Fighter control, no floor: the assessment and the report are unchanged', () => {
    for (const o of [{ guns: 3 }, { guns: 3, radar: true }, { guns: 2, fighters: true, ac: true }, { guns: 3, radar: true, fighters: true, ac: true, turn: 41 }, { guns: 3, cloud: true }]) {
      const plain = ruhrByNight({ ...o, on: false });
      const marked = ruhrByNight({ ...o, on: false, lights: 3 });
      const a = marked.a();
      expect(a).toEqual(plain.a());
      expect('lights' in a).toBe(false);
      expect(line(a, 'Searchlights')).toBeUndefined();
      expect(line(a, 'Anti-aircraft guns')!.effect).toMatch(/and bring down more of the bombers$/);
      const p = fly(plain.g, 'UK', 'night', plain.t, [plain.f], ':off')!, m = fly(marked.g, 'UK', 'night', marked.t, [marked.f], ':off')!;
      expect('lights' in m).toBe(false);
      expect(m).toEqual(p);
    }
    // Today's figure, as shipped: the guns by night as by day, times the night's 0.7.
    expect(ruhrByNight({ on: false, guns: 3, lights: 3 }).a().gunLoss).toBeCloseTo((0.01 + 3 * 0.012) * 0.7, 12);
  });
});

// ---- Slice 3: a garrison fortifies its town -------------------------------------------------------------------------

/** A grand campaign with the player's first month open, as the game's own screen would have it (tests/siege.test.ts). */
function playingGer(on: boolean): Game {
  const g = startOpen(createGame(3, 'GER'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  setCityDefences(g, on);
  return g;
}
/**
 * Germany in September 1939 with Lodz (a town) held against her: one Polish corps inside the town, nobody in the
 * field, no forts. `inside: false` leaves the town to its guard alone.
 */
function lodzTown(on: boolean, o: { inside?: boolean } = {}): { g: Game; town: Region; inside: Corps | null; ger: Corps[] } {
  const g = playingGer(on);
  const town = g.byName['Lodz'];
  town.fort = null;
  let inside: Corps | null = null;
  if (o.inside !== false) {
    inside = town.units.find((u) => u.nat === 'POL' && u.kind === 'inf')!;
    expect(garrison(g, inside)).toBe(true);
  }
  for (const u of [...town.units]) relocate(g, u, g.byName['Warsaw']);
  const ger = town.nb.flatMap((j) => g.regions[j].units.filter((u) => u.nat === 'GER' && u.kind !== 'fort' && u.kind !== 'eng' && u.ap > 0));
  return { g, town, inside, ger };
}
const natIdx = (g: Game, nat: string): number => Object.keys(g.nations).indexOf(nat);
/** Lays town works by hand, as a garrison would have put them up for `nat`. */
const layWorks = (g: Game, r: Region, months: number, nat = r.ctrl): void => { g.flags[`tw:${r.id}`] = months; g.flags[`twn:${r.id}`] = natIdx(g, nat); };
/** The town works' marks of one province. */
const worksFlags = (g: Game, r: Region): string[] => Object.keys(g.flags).filter((k) => k === `tw:${r.id}` || k === `twn:${r.id}` || k === `tws:${r.id}`);

describe('city defences: a garrison fortifies its town (slice 3)', () => {
  it('a garrison puts up a month of works at each of its month ends, to three, besieged or not', () => {
    const { g, town } = lodzTown(true);
    expect(townWorksAt(g, town)).toBe(0);
    const bare = townBonus(g, town);
    for (const m of [1, 2, 3, 3]) {
      townWorksMonth(g, 'POL');
      expect(townWorksAt(g, town)).toBe(m);
      expect(g.flags[`twn:${town.id}`]).toBe(natIdx(g, 'POL'));
    }
    expect(townBonus(g, town)).toBeCloseTo(bare + 0.3, 9);
    // Another nation's month end does nothing for Poland's town.
    const other = lodzTown(true);
    townWorksMonth(other.g, 'GER');
    expect(townWorksAt(other.g, other.town)).toBe(0);
    // Under siege it still grows (ruling choice 7).
    const s = lodzTown(true);
    s.ger[0].str = 0.2;
    orderMove(s.g, s.ger[0], s.town.id);
    expect(besieged(s.g, s.town)).toBe(true);
    townWorksMonth(s.g, 'POL');
    townWorksMonth(s.g, 'POL');
    expect(townWorksAt(s.g, s.town)).toBe(2);
  });

  it('grows only for the holder\'s own corps: a garrison of an ally\'s corps alone puts up nothing, and the works fade', () => {
    const { g, town, inside } = lodzTown(true);
    // Lodz held by Poland with only another nation's living corps inside.
    inside!.nat = 'GBR';
    expect(town.ctrl).toBe('POL');
    expect(town.garr!.some((c) => !c.dead)).toBe(true);
    townWorksMonth(g, 'POL');
    expect(townWorksAt(g, town)).toBe(0);
    expect(worksFlags(g, town)).toEqual([]);
    layWorks(g, town, 2);
    townWorksMonth(g, 'POL');
    expect(townWorksAt(g, town)).toBe(1);
    // One of his own corps inside, and it grows again.
    inside!.nat = 'POL';
    townWorksMonth(g, 'POL');
    expect(townWorksAt(g, town)).toBe(2);
  });

  it('gains nothing at the month end after a storm, won or lost, and grows again the month after', () => {
    const { g, town, inside, ger } = lodzTown(true);
    layWorks(g, town, 1);
    inside!.str = 1; inside!.org = 1;
    const a = ger[0];
    a.str = 0.25;
    orderMove(g, a, town.id);
    const rep = orderStorm(g, town.id)!;
    expect(rep.taken).toBe(false);
    expect(g.flags[`tws:${town.id}`]).toBe(g.turn);
    townWorksMonth(g, 'POL');
    expect(townWorksAt(g, town)).toBe(1);
    expect(g.flags[`tws:${town.id}`]).toBeUndefined();
    townWorksMonth(g, 'POL');
    expect(townWorksAt(g, town)).toBe(2);
  });

  it('fades a month a month with no garrison inside, and is gone at nought', () => {
    const { g, town } = lodzTown(true, { inside: false });
    layWorks(g, town, 3);
    for (const m of [2, 1]) { townWorksMonth(g, 'POL'); expect(townWorksAt(g, town)).toBe(m); }
    townWorksMonth(g, 'POL');
    expect(townWorksAt(g, town)).toBe(0);
    expect(worksFlags(g, town)).toEqual([]);
  });

  it('is cleared when the town falls by storm, opens its gates or starves, and counts for nobody else', () => {
    // By storm.
    const st = lodzTown(true);
    layWorks(st.g, st.town, 3);
    st.inside!.str = 0.3; st.inside!.org = 0.3;
    for (const c of st.ger.slice(0, 4)) orderMove(st.g, c, st.town.id);
    expect(orderStorm(st.g, st.town.id)!.taken).toBe(true);
    expect(st.town.ctrl).toBe('GER');
    expect(st.g.flags[`tw:${st.town.id}`]).toBeUndefined();
    expect(st.g.flags[`twn:${st.town.id}`]).toBeUndefined();
    // The stormers' own month end puts up nothing in the month they stormed it.
    townWorksMonth(st.g, 'GER');
    expect(townWorksAt(st.g, st.town)).toBe(0);
    // Opening its gates to a summons.
    const gt = lodzTown(true, { inside: false });
    layWorks(gt.g, gt.town, 2);
    for (const c of gt.ger.slice(0, 4)) if (gt.town.ctrl !== 'GER') orderMove(gt.g, c, gt.town.id);
    expect(gt.town.ctrl).toBe('GER');
    expect(worksFlags(gt.g, gt.town)).toEqual([]);
    // Starved out.
    const hu = lodzTown(true, { inside: false });
    hu.ger[0].str = 0.2;
    orderMove(hu.g, hu.ger[0], hu.town.id);
    expect(ringClosed(hu.g, hu.town)).toBe(true);
    layWorks(hu.g, hu.town, 2);
    for (let k = 0; k <= storesOf(hu.g, hu.town) && hu.town.ctrl === 'POL'; k++) siegeMonth(hu.g, 'POL');
    expect(hu.town.ctrl).toBe('GER');
    expect(worksFlags(hu.g, hu.town)).toEqual([]);
    // Any other change of holder (here set by hand): the works count for nobody, and the next month end clears them.
    const ho = lodzTown(true);
    layWorks(ho.g, ho.town, 3);
    const before = townBonus(ho.g, ho.town);
    ho.town.ctrl = 'GER';
    expect(townWorksAt(ho.g, ho.town)).toBe(0);
    expect(townWorksWorth(ho.g, ho.town)).toBe(0);
    expect(townBonus(ho.g, ho.town)).toBeCloseTo(before - 0.3, 9);
    townWorksMonth(ho.g, 'ITA');
    expect(worksFlags(ho.g, ho.town)).toEqual([]);
  });

  it('counts the larger of the works and the forts, never both', () => {
    const { g, town } = lodzTown(true);
    const size = SIEGE.bonus[townSize(g, town)] - 1;
    for (const m of [0, 1, 2, 3]) {
      if (m) layWorks(g, town, m); else delete g.flags[`tw:${town.id}`];
      const works = m ? 0.3 * [0.5, 0.75, 1][m - 1] : 0;
      expect(townWorksWorth(g, town)).toBeCloseTo(works, 9);
      town.fort = null;
      expect(townBonus(g, town)).toBeCloseTo(1 + size + works, 9);
      for (const lv of [1, 2, 3]) {
        town.fort = { lv, vs: ['GER'] };
        expect(townBonus(g, town), `${m} months, fort ${lv}`).toBeCloseTo(1 + size + Math.max(SIEGE.fortBonus[lv], works), 9);
      }
    }
    // The guard fighting in the field gets the same larger-of, scaled by the share the forts do not already slow.
    town.fort = { lv: 1, vs: ['GER'] };
    layWorks(g, town, 3);
    expect(fieldWalls(g, town, 0, 0.5)).toBeCloseTo(1 + size + 0.3 * 0.5, 9);
    town.fort = null;
    expect(fieldWalls(g, town, 0, 1)).toBeCloseTo(1 + size + 0.3, 9);
  });

  it('is worn with the walls: a city at three months is 1 + (0.7 + 0.3) x (1 - breach)', () => {
    const { g, town } = lodzTown(true);
    // (Lodz is a town on the map: two victory points make it a city, towns.ts townSize.)
    town.vp = Math.max(town.vp, 2);
    expect(townSize(g, town)).toBe('city');
    layWorks(g, town, 3);
    for (const b of [0, 20, 45, 70]) {
      g.flags[`breach:${town.id}`] = b;
      expect(townBonus(g, town)).toBeCloseTo(1 + (0.7 + 0.3) * (1 - b / 100), 9);
    }
  });

  it('says the months in the town line: the siege panel, the storm card, the raid card and the targets', () => {
    const { g, town, ger } = lodzTown(true);
    layWorks(g, town, 3);
    expect(siegeView(g, town.id)!.lines[0]).toMatch(/^Troops inside Lodz fight 70% stronger, behind 3 months of barricades and strongpoints\. /);
    layWorks(g, town, 1);
    expect(siegeView(g, town.id)!.lines[0]).toMatch(/fight 55% stronger, behind 1 month of barricades and strongpoints\. /);
    town.fort = { lv: 2, vs: ['GER'] };
    expect(siegeView(g, town.id)!.lines[0]).toMatch(/fight 70% stronger, with 1 month of barricades and strongpoints, though its forts count for more\. /);
    town.fort = null;
    layWorks(g, town, 2);
    g.flags[`breach:${town.id}`] = 10;
    for (const c of ger.slice(0, 2)) orderMove(g, c, town.id);
    const look = stormOutlook(g, town.id)!;
    expect(look.lines.find((l) => l.label === 'The town')!.effect).toMatch(/stronger in the streets, behind 2 months of barricades and strongpoints: bombardment has already broken down 10% of its works$/);
    const a = assessAir(g, [g.airFleets.find((x) => x.nat === 'GER' && x.bmr > 0 && x.ship === undefined)!], 'town', town.id);
    expect(a.lines.find((l) => l.label === 'The town')!.value).toMatch(/stronger, behind 2 months of barricades and strongpoints, with 10% of its works already broken down$/);
    g.flags[`wk:aa:${town.id}`] = 2;
    g.flags[`wk:lights:${town.id}`] = 2;
    const t = raidTargets(g, 'town', 'GER').find((x) => x.id === town.id);
    expect(t).toBeDefined();
    expect(t!.what).toMatch(/fight \d+% stronger, behind 2 months of barricades and strongpoints, 10% of its works broken, under siege, 720 guns built \(240 heavy\) and 60 light, level 2 searchlights$/);
  });

  it('runs at the month end, after the month\'s storms', () => {
    const { g, town } = lodzTown(true);
    endPhase(g, 'POL');
    expect(townWorksAt(g, town)).toBe(1);
  });
});

describe('city defences off: a town is as strong as its walls and forts (slice 3)', () => {
  it('reads no town works the ground keeps, writes none, clears none', () => {
    const on = lodzTown(false);
    const { g, town, ger } = on;
    const bonus = townBonus(g, town), field = fieldWalls(g, town, 0, 1), panel = siegeView(g, town.id)!.lines;
    layWorks(g, town, 3);
    g.flags[`tws:${town.id}`] = g.turn;
    expect(townWorksAt(g, town)).toBe(0);
    expect(townBonus(g, town)).toBe(bonus);
    expect(fieldWalls(g, town, 0, 1)).toBe(field);
    expect(siegeView(g, town.id)!.lines).toEqual(panel);
    townWorksMonth(g, 'POL');
    endPhase(g, 'POL');
    expect(g.flags[`tw:${town.id}`]).toBe(3);
    expect(g.flags[`tws:${town.id}`]).toBe(g.turn);
    const fresh = lodzTown(false);
    endPhase(fresh.g, 'POL');
    fresh.inside!.str = 0.3; fresh.inside!.org = 0.3;
    for (const c of fresh.ger.slice(0, 4)) orderMove(fresh.g, c, fresh.town.id);
    orderStorm(fresh.g, fresh.town.id);
    expect(worksFlags(fresh.g, fresh.town)).toEqual([]);
    // A capture with the switch off leaves the marks where they lie, and nothing reads them.
    for (const c of ger.slice(0, 4)) orderMove(g, c, town.id);
    capture(g, town, 'GER');
    expect(g.flags[`tw:${town.id}`]).toBe(3);
  });
});

// ---- Slice 4: the town's guns against the tanks that storm it -------------------------------------------------------

/**
 * Lodz held by one Polish corps, with the German army besieging it: one tank corps and one infantry corps inside the
 * province, ready to storm. `guns` the built gun levels in the town; `inside: false` leaves it to its guard alone.
 * `flak` sets the sub-switch for the town's guns against tanks (flakGround): on wherever city defences is, unless asked.
 */
function lodzStorm(on: boolean, o: { guns?: number; inside?: boolean; flak?: boolean } = {}): { g: Game; town: Region; inside: Corps | null; tank: Corps; foot: Corps } {
  const { g, town, inside, ger } = lodzTown(on, { inside: o.inside });
  setFlakGround(g, o.flak ?? on);
  const foot = ger.find((c) => c.kind === 'inf')!;
  const tank = g.corps.find((c) => c.nat === 'GER' && c.kind === 'arm' && !c.dead)!;
  relocate(g, tank, g.regions[foot.reg]);
  tank.ap = Math.max(tank.ap, 3); foot.ap = Math.max(foot.ap, 3);
  orderMove(g, foot, town.id);
  orderMove(g, tank, town.id);
  expect(tank.reg).toBe(town.id);
  expect(foot.reg).toBe(town.id);
  if (o.guns) g.flags[`wk:aa:${town.id}`] = o.guns;
  return { g, town, inside, tank, foot };
}
const stormA = (g: Game, cs: Corps[], town: Region): number => assess(g, cs, town, { town: true }).A;
const armorLines = (lines: { label: string; value: string; effect?: string }[]) => lines.filter((l) => l.label === 'Armor');

describe('city defences: the town\'s guns against the tanks (slice 4)', () => {
  it('cuts the tanks\' storm by 7% a level on top of the streets\' 75%: x0.93, 0.86, 0.79', () => {
    const { g, town, tank } = lodzStorm(true);
    const bare = stormA(g, [tank], town);
    expect(armorLines(assess(g, [tank], town, { town: true }).lines).map((l) => l.value)).toEqual(['Tanks in the streets of the town']);
    for (const [lv, mul] of [[1, 0.93], [2, 0.86], [3, 0.79]]) {
      g.flags[`wk:aa:${town.id}`] = lv;
      expect(townFlak(g, town)).toBe(lv);
      expect(townFlakCut(g, town)).toBeCloseTo(1 - mul, 9);
      expect(stormA(g, [tank], town) / bare, `level ${lv}`).toBeCloseTo(mul, 9);
      const lines = armorLines(assess(g, [tank], town, { town: true }).lines);
      expect(lines).toEqual([
        { label: 'Armor', value: 'Tanks in the streets of the town', effect: 'Tank attack cut to 75%' },
        { label: 'Armor', value: 'Heavy anti-aircraft guns dug in with the garrison', effect: `Tank attack cut by a further ${Math.round((1 - mul) * 100)}%` },
      ]);
    }
  });

  it('cuts by 25% at most', () => {
    const { g, town, tank } = lodzStorm(true);
    const bare = stormA(g, [tank], town);
    g.flags[`wk:aa:${town.id}`] = 5;
    expect(townFlakCut(g, town)).toBe(CITYDEF.ground.most);
    expect(stormA(g, [tank], town) / bare).toBeCloseTo(0.75, 9);
    expect(flakCut(4)).toBe(0.25);
    expect(flakCutMost()).toBeCloseTo(0.21, 9);
    // The fog's figure is the guns' own top level's cut: the works' top, which the guns' row shares (guard.ts).
    expect(WORKS_TOP).toBe(GUARD_TOP);
    expect(flakCutMost()).toBe(flakCut(GUARD_TOP));
  });

  it('does nothing against infantry, with no garrison, or with no guns', () => {
    const s = lodzStorm(true);
    const foot0 = stormA(s.g, [s.foot], s.town);
    s.g.flags[`wk:aa:${s.town.id}`] = 3;
    expect(stormA(s.g, [s.foot], s.town)).toBe(foot0);
    expect(armorLines(assess(s.g, [s.foot], s.town, { town: true }).lines)).toEqual([]);
    // No living garrison: the guns are there, but nobody has dug them in.
    const n = lodzStorm(true);
    const tank0 = stormA(n.g, [n.tank], n.town);
    n.g.flags[`wk:aa:${n.town.id}`] = 3;
    n.inside!.dead = true;
    expect(townFlak(n.g, n.town)).toBe(0);
    expect(townFlakCut(n.g, n.town)).toBe(0);
    n.inside!.dead = false;
    expect(townFlak(n.g, n.town)).toBe(3);
    delete n.g.flags[`wk:aa:${n.town.id}`];
    expect(townFlak(n.g, n.town)).toBe(0);
    expect(stormA(n.g, [n.tank], n.town)).toBe(tank0);
    expect(armorLines(assess(n.g, [n.tank], n.town, { town: true }).lines)).toHaveLength(1);
  });

  it('the card says the figure the dice use, and the staff\'s forecast and the battle agree', () => {
    const { g, town, tank, foot } = lodzStorm(true, { guns: 2 });
    const a = assess(g, [tank, foot], town, { town: true });
    const line = armorLines(a.lines)[1];
    expect(line.effect).toBe(`Tank attack cut by a further ${Math.round(townFlakCut(g, town) * 100)}%`);
    expect(line.effect).toBe('Tank attack cut by a further 14%');
    // Identified: the outlook shows the line as the assessment has it.
    for (const c of town.garr!) (g.intel.known ??= {})[c.id] = g.turn;
    const look = stormOutlook(g, town.id)!;
    expect(armorLines(look.lines)).toContainEqual(line);
    // The battle is fought at the assessment's figures.
    const rep = orderStorm(g, town.id)!;
    expect(rep.aPower).toBeCloseTo(a.A, 9);
    expect(armorLines(rep.lines)).toContainEqual(line);
  });

  it('says only what the guns could take where the garrison is not identified', () => {
    const { g, town } = lodzStorm(true, { guns: 1 });
    for (const c of town.garr!) delete g.intel.known?.[c.id];
    const look = stormOutlook(g, town.id)!;
    expect(look.exact).toBe(false);
    expect(armorLines(look.lines)).toContainEqual({ label: 'Armor', value: 'The garrison may have heavy anti-aircraft guns dug in', effect: 'Tank attack cut by as much as 21% if it has' });
    expect(armorLines(look.lines).some((l) => /dug in with the garrison/.test(l.value))).toBe(false);
  });

  it('loses a level of the guns when the town falls by storm, and says so on the report', () => {
    const { g, town, inside } = lodzStorm(true, { guns: 2 });
    inside!.str = 0.2; inside!.org = 0.2;
    const rep = orderStorm(g, town.id)!;
    expect(rep.taken).toBe(true);
    expect(g.flags[`wk:aa:${town.id}`]).toBe(1);
    expect(g.flags[`aal:${town.id}`]).toBe(g.turn);
    expect(rep.lines).toContainEqual({ label: 'Anti-aircraft guns', value: 'The anti-aircraft guns of Lodz fought the tanks over open sights, and one level of them was lost with the town.' });
    // At level 1 the guns are gone with it.
    const one = lodzStorm(true, { guns: 1 });
    one.inside!.str = 0.2; one.inside!.org = 0.2;
    expect(orderStorm(one.g, one.town.id)!.taken).toBe(true);
    expect(`wk:aa:${one.town.id}` in one.g.flags).toBe(false);
  });

  // (The assembler's review of 26 Nov 2026, item 5: a report's lines are printed as they stand, so the line names the
  // town as running text does. The Valdai, the Ohio Valley, the Dakotas, the Canary Islands, the Azores, the Pampas
  // and Mosquitia take the article and have no town's name of their own.)
  it('names the lost guns\' town with its article where the place takes one: "of the Valdai"', () => {
    const { g } = lodzStorm(true);
    expect(townName(g.byName['Valdai'])).toBe('Valdai');
    expect(placeName(townName(g.byName['Valdai']))).toBe('the Valdai');
    expect(placeName(townName(g.byName['Lodz']))).toBe('Lodz');
    // No place that takes the article stands within a storm of Germany in September 1939, so for one storm Lodz is
    // put on the article list, and taken off it again whatever happens.
    const the = (places as { the: string[] }).the;
    expect(the).not.toContain('Lodz');
    the.push('Lodz');
    try {
      const t = lodzStorm(true, { guns: 2 });
      t.inside!.str = 0.2; t.inside!.org = 0.2;
      const rep = orderStorm(t.g, t.town.id)!;
      expect(rep.taken).toBe(true);
      expect(rep.lines).toContainEqual({ label: 'Anti-aircraft guns', value: 'The anti-aircraft guns of the Lodz fought the tanks over open sights, and one level of them was lost with the town.' });
    } finally {
      the.splice(the.indexOf('Lodz'), 1);
    }
    expect(the).not.toContain('Lodz');
  });

  // (The design director, 25 Nov 2026 12:18Z: the gun level is lost only where the flak line was on the card.)
  it('keeps the guns of a town stormed by infantry alone: they played no part, so nothing is charged and no line printed', () => {
    const { g, town, inside, foot } = lodzStorm(true, { guns: 2 });
    inside!.str = 0.2; inside!.org = 0.2;
    expect(townFlak(g, town)).toBe(2);
    expect(assess(g, [foot], town, { town: true }).lines.some(isFlakLine)).toBe(false);
    const rep = orderStorm(g, town.id, [foot])!;
    expect(rep.taken).toBe(true);
    expect(town.ctrl).toBe('GER');
    expect(g.flags[`wk:aa:${town.id}`]).toBe(2);
    expect(`aal:${town.id}` in g.flags).toBe(false);
    expect(rep.lines.some((l) => l.label === 'Anti-aircraft guns' || /anti-aircraft/.test(l.value))).toBe(false);
    // The same town stormed with tanks: the card carries the guns' line, and a level is lost, with the line and the mark.
    const t = lodzStorm(true, { guns: 2 });
    t.inside!.str = 0.2; t.inside!.org = 0.2;
    expect(assess(t.g, [t.tank, t.foot], t.town, { town: true }).lines.some(isFlakLine)).toBe(true);
    const tr = orderStorm(t.g, t.town.id, [t.tank, t.foot])!;
    expect(tr.taken).toBe(true);
    expect(tr.lines.some(isFlakLine)).toBe(true);
    expect(t.g.flags[`wk:aa:${t.town.id}`]).toBe(1);
    expect(t.g.flags[`aal:${t.town.id}`]).toBe(t.g.turn);
    expect(tr.lines).toContainEqual({ label: 'Anti-aircraft guns', value: 'The anti-aircraft guns of Lodz fought the tanks over open sights, and one level of them was lost with the town.' });
  });

  it('keeps the guns when the storm is thrown back, when the town had no garrison, or when it falls otherwise', () => {
    // Thrown back.
    const b = lodzStorm(true, { guns: 2 });
    b.inside!.str = 1; b.inside!.org = 1;
    const rep = orderStorm(b.g, b.town.id, [b.tank])!;
    expect(rep.taken).toBe(false);
    expect(b.g.flags[`wk:aa:${b.town.id}`]).toBe(2);
    expect(`aal:${b.town.id}` in b.g.flags).toBe(false);
    expect(rep.lines.some((l) => l.label === 'Anti-aircraft guns')).toBe(false);
    // A town with no garrison or no guns as the storm began pays nothing.
    const n = lodzStorm(true, { guns: 2 });
    expect(flakLostWithTown(n.g, n.town, 0, 'Lodz')).toBeNull();
    expect(n.g.flags[`wk:aa:${n.town.id}`]).toBe(2);
    expect(`aal:${n.town.id}` in n.g.flags).toBe(false);
    // Starved out.
    const hu = lodzTown(true, { inside: false });
    setFlakGround(hu.g, true);
    hu.g.flags[`wk:aa:${hu.town.id}`] = 2;
    hu.ger[0].str = 0.2;
    orderMove(hu.g, hu.ger[0], hu.town.id);
    for (let k = 0; k <= storesOf(hu.g, hu.town) && hu.town.ctrl === 'POL'; k++) siegeMonth(hu.g, 'POL');
    expect(hu.town.ctrl).toBe('GER');
    expect(hu.g.flags[`wk:aa:${hu.town.id}`]).toBe(2);
    expect(`aal:${hu.town.id}` in hu.g.flags).toBe(false);
  });
});

describe('city defences off: the town\'s guns do not fight tanks (slice 4)', () => {
  it('reads no guns in a storm, cuts nothing, loses nothing, writes nothing', () => {
    const { g, town, tank, foot, inside } = lodzStorm(false);
    const a0 = assess(g, [tank, foot], town, { town: true });
    g.flags[`wk:aa:${town.id}`] = 3;
    expect(townFlak(g, town)).toBe(0);
    const a1 = assess(g, [tank, foot], town, { town: true });
    expect(a1.A).toBe(a0.A);
    expect(a1.lines).toEqual(a0.lines);
    inside!.str = 0.2; inside!.org = 0.2;
    const rep = orderStorm(g, town.id)!;
    expect(rep.taken).toBe(true);
    expect(g.flags[`wk:aa:${town.id}`]).toBe(3);
    expect(`aal:${town.id}` in g.flags).toBe(false);
    expect(rep.lines.some((l) => l.label === 'Anti-aircraft guns' || /anti-aircraft/.test(l.value))).toBe(false);
  });
});

// ---- Slice 5: the computer, the bridge, the Options row, the history start's rows ---------------------------------

/** A September 1939 grand campaign with the switch on, its start laid as startOpen lays it under the switch. */
function opened(on: boolean, from?: number): Game {
  const g = startOpen(createGame(3, null));
  if (from !== undefined) g.flags.openFrom = from;
  setCityDefences(g, on);
  openCityDefences(g);
  return g;
}
const lightsIn = (g: Game, name: string): number => lightsAt(g, g.byName[name].id);

describe('city defences: the history start\'s rows (slice 5)', () => {
  it('names only provinces on the map, every row laid, levels 1 to 3, a mark and a source each', () => {
    const g = startOpen(createGame(3, null));
    expect(CITYDEF.start.length).toBeGreaterThan(0);
    for (const row of CITYDEF.start) {
      expect(g.byName[row.region], row.region).toBeDefined();
      expect(row.lay, row.region).toBe(true);
      expect(['F', 'L', 'D', 'U']).toContain(row.mark);
      expect(row.level).toBeGreaterThanOrEqual(1);
      expect(row.level).toBeLessThanOrEqual(LIGHTS_TOP);
      expect(row.turns.length).toBeGreaterThan(0);
      expect(row.why.length).toBeGreaterThan(0);
    }
    // One reading for each province and start month.
    const seen = new Set<string>();
    for (const row of CITYDEF.start) for (const t of row.turns) { const k = `${row.region}:${t}`; expect(seen.has(k), k).toBe(false); seen.add(k); }
  });

  it('a September 1939 campaign with the switch on opens with London at 2, Berlin at 1, and no lights in Paris, Rome or Washington', () => {
    const g = opened(true);
    expect(lightsIn(g, 'London')).toBe(2);
    expect(lightsIn(g, 'Berlin')).toBe(1);
    expect(lightsIn(g, 'Ruhr')).toBe(1);
    expect(lightsIn(g, 'Kent')).toBe(2);
    expect(lightsIn(g, 'Ulster')).toBe(1);
    // Hamburg gains guns by the record, so its lights follow by the same ratio (the design director, 25 Nov 13:06Z).
    expect(lightsIn(g, 'Hamburg')).toBe(1);
    for (const none of ['Paris', 'Rome', 'Washington', 'Moscow', 'Bohemia', 'Cornwall', 'Liege']) expect(lightsIn(g, none), none).toBe(0);
  });

  it('with the switch off no searchlights mark exists at the start', () => {
    const g = opened(false);
    expect(lightsFlags(g)).toEqual([]);
    expect(lightsFlags(startOpen(createGame(3, null)))).toEqual([]);
  });

  it('a later start lays the reading of its month; the last laid level holds over a U row; a month between two takes the earlier', () => {
    const j42 = opened(true, 29);
    expect(lightsIn(j42, 'London')).toBe(3);
    expect(lightsIn(j42, 'Kent')).toBe(3);
    expect(lightsIn(j42, 'Moscow')).toBe(3);
    expect(lightsIn(j42, 'Leningrad')).toBe(3);
    expect(lightsIn(j42, 'Liege')).toBe(1);
    expect(lightsIn(j42, 'Berlin')).toBe(2);
    expect(lightsIn(j42, 'Hamburg')).toBe(2);
    const between = opened(true, 31);
    expect(lightsFlags(between).sort()).toEqual(lightsFlags(j42).sort());
    const m44 = opened(true, 57);
    expect(lightsIn(m44, 'London')).toBe(3);
    expect(lightsIn(m44, 'Northumbria')).toBe(1);
    expect(lightsIn(m44, 'Ruhr')).toBe(3);
    expect(lightsIn(m44, 'Hamburg')).toBe(2);
    expect(lightsIn(m44, 'Liege')).toBe(0);
  });

  it('a row marked not to be laid is not laid', () => {
    const g = grand(true);
    openCityDefences(g, [
      { region: 'Hamburg', turns: [1], level: 2, mark: 'U', lay: false, why: 'a test row: a U alone' },
      { region: 'Bremen', turns: [1], level: 1, mark: 'D', lay: true, why: 'a test row' },
    ]);
    expect(lightsIn(g, 'Hamburg')).toBe(0);
    expect(lightsIn(g, 'Bremen')).toBe(1);
  });
});

/** Germany's staff with money in hand, its fighters kept or not, Fighter control or not, and Berlin and the Ruhr's guns set. */
function staffOf(on: boolean, o: { fighters?: boolean; radar?: boolean; night?: string[]; raided?: boolean } = {}): Game {
  const g = startOpen(createGame(3, null));
  switchBare(g, on);
  g.nations.GER.pp = 500;
  g.flags[`wk:aa:${g.byName.Berlin.id}`] = 2;
  g.flags[`wk:aa:${g.byName.Ruhr.id}`] = 1;
  if (o.fighters === false) for (const f of g.airFleets) if (f.nat === 'GER' && f.kind === 'ftr') f.ftr = 0;
  if (o.radar) techOf(g, 'GER')!.done.push(AC.radar.control);
  for (const name of o.night ?? []) g.flags[`nr:${g.byName[name].id}`] = g.turn;
  if (o.raided) g.raids.GER = { turn: g.turn, share: 0.05 };
  return g;
}
const works = (g: Game): string[] => g.nations.GER.queue.filter((b) => b.what === 'work').map((b) => `${b.item}:${g.regions[b.region].name}`);

describe('city defences: the computer orders searchlights where they count (slice 5)', () => {
  // (The design director, 25 Nov 2026 12:18Z: the computer asks for lights first where they count, and its guns order
  // then goes ahead in the same month wherever its own guns logic would order it, for a player may order both.)
  it('after a night raid, with fighters in reach, at the province with the most guns, one order at a time, asked before the guns', () => {
    const off = staffOf(false, { night: ['Berlin', 'Ruhr'], raided: true });
    aiArsenal(off, 'GER');
    const guns = works(off);
    expect(guns).toEqual(['aa:Ruhr']);
    const g = staffOf(true, { night: ['Berlin', 'Ruhr'], raided: true });
    aiArsenal(g, 'GER');
    expect(works(g)).toEqual(['lights:Berlin', ...guns]);
    aiArsenal(g, 'GER');
    expect(works(g)).toEqual(['lights:Berlin', ...guns]);
  });

  it('with Fighter control and no fighters, the lights still count for the guns', () => {
    const g = staffOf(true, { fighters: false, radar: true, night: ['Ruhr'], raided: true });
    aiArsenal(g, 'GER');
    expect(works(g)).toEqual(['lights:Ruhr', 'aa:Ruhr']);
  });

  it('a player may order searchlights and guns in one town in one month, money allowing: so may the computer', () => {
    const g = grand(true);
    const r = g.byName.Hamburg;
    expect(orderArsenal(g, 'work:lights', r.id)).not.toBeNull();
    expect(orderArsenal(g, 'work:aa', r.id)).not.toBeNull();
    expect(orderArsenal(g, 'work:aa', r.id)).not.toBeNull();
    expect(g.nations.GER.queue.filter((b) => b.region === r.id).map((b) => b.item)).toEqual(['lights', 'aa', 'aa']);
    // What stops him is money: a treasury short of the price.
    g.nations.GER.pp = 0;
    expect(offer(g, 'work:lights', r.id)!.why).not.toBeNull();
    expect(orderArsenal(g, 'work:lights', r.id)).toBeNull();
    // And the computer, held to the same reserve as its guns: with no money above it, it orders neither.
    const poor = staffOf(true, { night: ['Berlin', 'Ruhr'], raided: true });
    poor.nations.GER.pp = 0;
    aiArsenal(poor, 'GER');
    expect(works(poor)).toEqual([]);
  });

  it('with neither radar nor fighters in reach, or with no night raid, or with the lights as many as the guns, it orders guns as today', () => {
    const off = staffOf(false, { night: ['Berlin'], raided: true });
    aiArsenal(off, 'GER');
    const today = works(off);
    expect(today.length).toBe(1);
    expect(today[0]).toMatch(/^aa:/);
    for (const g of [
      staffOf(true, { fighters: false, night: ['Berlin'], raided: true }),
      staffOf(true, { raided: true }),
    ]) { aiArsenal(g, 'GER'); expect(works(g)).toEqual(today); }
    const lit = staffOf(true, { night: ['Berlin'], raided: true });
    lit.flags[`wk:lights:${lit.byName.Berlin.id}`] = 2;
    aiArsenal(lit, 'GER');
    expect(works(lit)).toEqual(today);
  });

  it('a night raid writes its own mark where its bombs fall, only with the switch on', () => {
    for (const on of [true, false]) {
      const { g, t, f } = ruhrByNight({ on, guns: 1 });
      fly(g, 'UK', 'night', t, [f]);
      expect(g.flags[`nr:${t}`], String(on)).toBe(on ? g.turn : undefined);
    }
    const { g, t, f } = ruhrByNight({ on: true, guns: 1 });
    g.raids = {};
    fly(g, 'UK', 'bomb', t, [f]);
    expect(`nr:${t}` in g.flags).toBe(false);
  });
});

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface ViewRegion { id: number; lt?: number; tw?: number; gl?: number; w?: number[] }
interface BridgeView { cityDefences: boolean; regions: ViewRegion[] }
function britain(on: boolean): Game {
  const g = startOpen(createGame(3, 'UK'));
  setCityDefences(g, on);
  if (on) openCityDefences(g);
  let guard = 0;
  while (!humanUp(g) && guard++ < 200) stepAI(g);
  beginHuman(g);
  return g;
}

describe('city defences in the bridge (slice 5)', () => {
  it('the view carries the switch, and per region the lights, the town works and the guns lost, only with it on', () => {
    const g = britain(true);
    // (The guns lost are the ground role's: they need its sub-switch as well.)
    setFlakGround(g, true);
    const lon = g.byName.London.id, ber = g.byName.Berlin.id;
    g.flags[`tw:${lon}`] = 2; g.flags[`twn:${lon}`] = Object.keys(g.nations).indexOf('UK');
    g.flags[`aal:${ber}`] = g.turn;
    TC().load(saveGame(g));
    const v = TC().view() as BridgeView;
    expect(v.cityDefences).toBe(true);
    const at = (id: number) => v.regions.find((r) => r.id === id)!;
    expect(at(lon).lt).toBe(2);
    expect(at(lon).tw).toBe(2);
    expect(at(ber).lt).toBe(1);
    expect(at(ber).gl).toBe(1);
    expect(at(ber).w?.length).toBe(4);
    const paris = at(g.byName.Paris.id);
    expect('lt' in paris || 'tw' in paris || 'gl' in paris).toBe(false);
    // Off: the same marks on the ground, and not a field of them in the view.
    expect((TC().act('citydefencesrule:off') as { ok: boolean; note: string }).note).toMatch(/^Off, the guns are as good by night as by day/);
    const w = TC().view() as BridgeView;
    expect(w.cityDefences).toBe(false);
    expect(w.regions.some((r) => 'lt' in r || 'tw' in r || 'gl' in r)).toBe(false);
  });

  it('act and TC turn it on and off', () => {
    const g = britain(false);
    TC().load(saveGame(g));
    expect((TC().view() as BridgeView).cityDefences).toBe(false);
    const on = TC().act('citydefencesrule:on') as { ok: boolean; note: string };
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Searchlights to build beside the anti-aircraft guns\./);
    expect((TC().view() as BridgeView).cityDefences).toBe(true);
    expect((TC().cityDefences(false) as { on: boolean }).on).toBe(false);
    expect((TC().view() as BridgeView).cityDefences).toBe(false);
    expect((TC().cityDefences(true) as { on: boolean }).on).toBe(true);
  });

  it('the 3D ship list can turn it on, once: a war takes it as it opens, and a switch the player turns off afterwards stays off', () => {
    const g = britain(false);
    TC().load(saveGame(g));
    expect((TC().view() as BridgeView).cityDefences).toBe(false);
    // A list that does not name it switches nothing and marks nothing.
    expect(TC().r2Ship(['nosuchrule'])).toBe(null);
    expect((TC().view() as BridgeView).cityDefences).toBe(false);
    const took = TC().r2Ship(['citydefencesrule']) as BridgeView | null;
    expect(took?.cityDefences).toBe(true);
    const kept = loadGame((TC().save() as { text: string }).text)!;
    expect(kept.flags['r2:citydefencesrule']).toBe(1);
    expect(cityDefences(kept)).toBe(true);
    // The start lay came with it, as with the Options row: the record's lights stand.
    expect(START_LAID in kept.flags).toBe(true);
    // Turned off by the player, the list leaves it off, in this session and after a save and a load.
    TC().act('citydefencesrule:off');
    expect(TC().r2Ship(['citydefencesrule'])).toBe(null);
    expect((TC().view() as BridgeView).cityDefences).toBe(false);
    TC().load((TC().save() as { text: string }).text);
    expect(TC().r2Ship(['citydefencesrule'])).toBe(null);
    expect((TC().view() as BridgeView).cityDefences).toBe(false);
  });

  it('the AIR DEFENCE shelf shows the searchlights beside the guns only with the switch on', () => {
    for (const on of [true, false]) {
      const g = britain(on);
      g.flags[`wk:aa:${g.byName.London.id}`] = 3;
      TC().load(saveGame(g));
      const glance = (TC().province(g.byName.London.id) as { glance: { air: Record<string, unknown> | null; can: { key: string }[] } }).glance;
      const air = glance.air!;
      expect(air.add && (air.add as { key: string }).key).toBe('work:aa');
      if (!on) { expect('lights' in air).toBe(false); expect(glance.can.some((c) => c.key === 'work:lights')).toBe(false); continue; }
      const l = air.lights as Record<string, unknown>;
      expect(l.level).toBe(2);
      expect(l.lit).toBe(2);
      expect(l.guns).toBe(3);
      // The counts in words, the level a digit (the UI director, 25 Nov 2026 20:36Z).
      expect(l.line).toBe('level 2: two of the three levels of guns are lit by night, under a clear sky');
      // The next level's offer lives in one place, `work:lights` in `glance.can`, and not on the air shelf (the UI director).
      expect('add' in l).toBe(false);
      expect(glance.can.filter((c) => c.key === 'work:lights')).toHaveLength(1);
    }
  });

  it('the AIR DEFENCE shelf\'s searchlights line, with lights and no guns, uses the raid card\'s no-guns words', () => {
    const g = britain(true);
    const id = g.byName.London.id;
    delete g.flags[`wk:aa:${id}`];
    g.flags[`wk:lights:${id}`] = 2;
    TC().load(saveGame(g));
    const air = (TC().province(id) as { glance: { air: Record<string, unknown> | null } }).glance.air!;
    const l = air.lights as { level: number; lit: number; guns: number; line: string };
    expect(l.level).toBe(2);
    expect(l.guns).toBe(0);
    expect(l.lit).toBe(0);
    expect(l.line).toBe('level 2: there are no guns built here for them to light. They help the night fighters a little.');
    expect(l.line).not.toMatch(/0 of the 0/);
    // The 3D shelf's row (the UI director, 26 Nov 2026, 03:34Z): the same line with its capital, and one full stop.
    expect((l as unknown as { shelf: string }).shelf).toBe('Searchlights level 2: there are no guns built here for them to light. They help the night fighters a little.');
  });

  it('the AIR DEFENCE shelf\'s searchlights line has a twin for one level of guns, for every level lit, and for one of several', () => {
    // The UI director, 25 Nov 2026 21:16Z. {L} is the lights' level and {G} the guns'.
    const lineAt = (guns: number, lights: number): string => {
      const g = britain(true);
      const id = g.byName.London.id;
      g.flags[`wk:aa:${id}`] = guns;
      g.flags[`wk:lights:${id}`] = lights;
      TC().load(saveGame(g));
      const l = (TC().province(id) as { glance: { air: Record<string, unknown> | null } }).glance.air!.lights as { level: number; lit: number; guns: number; line: string; shelf: string };
      expect([l.level, l.guns, l.lit]).toEqual([lights, guns, Math.min(lights, guns)]);
      // The 3D shelf's row is the glance's own line, with a capital and a full stop (the UI director, 26 Nov 2026, 03:34Z).
      expect(l.shelf).toBe(`Searchlights ${l.line}.`);
      return l.line;
    };
    // One level of guns: there is nothing to count, whatever the lights' level.
    expect(lineAt(1, 1)).toBe('level 1: the guns are lit by night, under a clear sky');
    expect(lineAt(1, 3)).toBe('level 3: the guns are lit by night, under a clear sky');
    // Every level lit, of two or of three, and with lights to spare.
    expect(lineAt(2, 2)).toBe('level 2: every level of guns is lit by night, under a clear sky');
    expect(lineAt(3, 3)).toBe('level 3: every level of guns is lit by night, under a clear sky');
    expect(lineAt(2, 3)).toBe('level 3: every level of guns is lit by night, under a clear sky');
    // One of several takes the singular verb.
    expect(lineAt(2, 1)).toBe('level 1: one of the two levels of guns is lit by night, under a clear sky');
    expect(lineAt(3, 1)).toBe('level 1: one of the three levels of guns is lit by night, under a clear sky');
    // Two of three, as before.
    expect(lineAt(3, 2)).toBe('level 2: two of the three levels of guns are lit by night, under a clear sky');
  });

  it('a night raid\'s flight row carries the searchlights from its report, only with the switch on', () => {
    for (const on of [true, false]) {
      const g = britain(on);
      const t = g.byName.Ruhr.id;
      g.flags[`wk:aa:${t}`] = 3;
      if (on) g.flags[`wk:lights:${t}`] = 2;
      techOf(g, 'GER')!.done.push(AC.radar.control);
      const f = g.airFleets.find((x) => x.nat === 'UK' && x.bmr > 0 && x.ship === undefined)!;
      f.bmr = 100;
      TC().load(saveGame(g));
      const out = TC().act(`raid:night:${t}:${f.id}`) as { ok: boolean; flies: Record<string, unknown>[]; note: string };
      expect(out.ok, out.note).toBe(true);
      const first = out.flies[0];
      expect(first).toBeDefined();
      if (!on) { expect('sl' in first || 'lit' in first || 'cloud' in first).toBe(false); continue; }
      expect(first.sl).toBe(2);
      expect(first.lit as number).toBeGreaterThan(0);
      expect('light' in first).toBe(false);
    }
  });
});

// ---- Slice 6: start guns from the record, and the start lay wherever the switch comes on --------------------------
// (City defences, the design director's ruling of 25 Nov 2026 04:10Z, "Start guns from the record"; the historian's
// rows, historian/start-guns-1125.md, in citydefences.json startGuns.)

/** History played by the computer up to a month, kept as saved text so that it is played once (the bridge's historyTo). */
const histories = new Map<number, string>();
function historyAt(from: number): Game {
  let text = histories.get(from);
  if (!text) {
    const h = createGame(3, null);
    while (h.turn < from) runTurnAI(h);
    text = saveGame(h);
    histories.set(from, text);
  }
  return loadGame(text)!;
}
/** A grand campaign begun at a start month, as the bench runners begin it: the switch set as it opens (stage.json's path), or not. */
function begun(from: number, on: boolean): Game {
  const g = from <= 1 ? createGame(3, null) : historyAt(from);
  if (on) g.flags.cityDefences = 1;
  return startOpen(g);
}
const gunsIn = (g: Game, name: string): number => g.flags[`wk:aa:${g.byName[name].id}`] ?? 0;
const levels = (g: Game, prefix: string): Record<string, number> =>
  Object.fromEntries(Object.keys(g.flags).filter((k) => k.startsWith(prefix)).sort().map((k) => [g.regions[+k.slice(prefix.length)].name, g.flags[k]]));
/** The places of ruling 124 that the record does not read: they keep 124's level under the switch. */
const STAND_INS = ['Paris', 'Lille', 'Lyon', 'Gorky', 'Kharkov'];

describe('city defences: start guns from the record (slice 6)', () => {
  it('keeps a row for every place read, none included, and a stand-in row not laid for each place of 124 not read', () => {
    expect(typeof (cd as Record<string, unknown>)._startGuns).toBe('string');
    for (const row of CITYDEF.startGuns) {
      expect(row.why.length, row.region).toBeGreaterThan(10);
      if (row.lay) expect(row.level! >= 0 && row.level! <= WORKS_TOP, row.region).toBe(true);
      else { expect(row.mark).toBe('G'); expect(row.level).toBeUndefined(); }
    }
    const g = startOpen(createGame(3, null));
    // Every name is the map's own, but Tokyo, which stands on the wider world beyond this one.
    const missing = [...new Set(CITYDEF.startGuns.map((r) => r.region))].filter((n) => !g.byName[n]);
    expect(missing).toEqual(['Tokyo']);
    for (const n of ['Saxony', 'Frankfurt', 'Hanover', 'Rhineland']) expect(CITYDEF.start.some((r) => r.region === n && r.lay && r.level === 1 && r.mark === 'D'), n).toBe(true);
  });

  it('September 1939 with the switch on: the record decides, and 124 stands where nothing is read', () => {
    const off = begun(1, false), g = begun(1, true);
    for (const n of ['Berlin', 'Hamburg', 'Ruhr', 'Saxony', 'Frankfurt', 'Hanover']) expect(gunsIn(g, n), n).toBe(1);
    expect(gunsIn(g, 'Rhineland')).toBe(0);
    expect(gunsIn(off, 'Bohemia')).toBe(1);
    expect(`wk:aa:${g.byName.Bohemia.id}` in g.flags).toBe(false);
    expect(gunsIn(g, 'London')).toBe(1);
    for (const n of ['Midlands', 'Lancashire', 'Washington', 'New York', 'Detroit', 'Philadelphia']) expect(`wk:aa:${g.byName[n].id}` in g.flags, n).toBe(false);
    expect(gunsIn(g, 'Moscow')).toBe(3);
    for (const n of ['Rome', 'Lombardy', 'Piedmont']) expect(gunsIn(g, n), n).toBe(1);
    for (const n of STAND_INS) { expect(gunsIn(off, n), n).toBe(1); expect(gunsIn(g, n), n).toBe(gunsIn(off, n)); }
    // New York is read with Washington and Philadelphia (the design director, 25 Nov 13:06Z): 124 laid it, the record bares it.
    expect(gunsIn(off, 'New York')).toBe(1);
    expect(gunsIn(g, 'New York')).toBe(0);
    // The new lights rows are laid; London's and Berlin's stand as slice 5 laid them; none in Paris, Rome or Washington.
    for (const n of ['Saxony', 'Frankfurt', 'Hanover', 'Hamburg']) expect(lightsIn(g, n), n).toBe(1);
    expect(lightsIn(g, 'Rhineland')).toBe(0);
    expect(lightsIn(g, 'London')).toBe(2);
    expect(lightsIn(g, 'Berlin')).toBe(1);
    for (const n of ['Paris', 'Rome', 'Washington']) expect(lightsIn(g, n), n).toBe(0);
  });

  it('with the switch off, ruling 124 exactly: no lights, no mark of the lay', () => {
    const g = begun(1, false);
    expect(lightsFlags(g)).toEqual([]);
    expect(START_LAID in g.flags).toBe(false);
    expect(levels(g, 'wk:aa:')).toEqual({ Berlin: 1, Ruhr: 1, Bohemia: 1, Rome: 1, Lombardy: 1, Piedmont: 1, London: 1, Midlands: 1, Lancashire: 1, Paris: 1, Lille: 1, Lyon: 1, Moscow: 1, Gorky: 1, Kharkov: 1, Washington: 1, Philadelphia: 1, 'New York': 1 });
  });

  it('the same 1939 start when the switch comes on in the opening month of a war begun with it off', () => {
    const on = begun(1, true), later = begun(1, false);
    setCityDefences(later, true);
    expect(levels(later, 'wk:aa:')).toEqual(levels(on, 'wk:aa:'));
    expect(levels(later, 'wk:lights:')).toEqual(levels(on, 'wk:lights:'));
  });

  it('June 1941 (turn 22): Berlin, Hamburg and the Ruhr at 2, Cologne\'s region at 1, London 2, the Midlands and Lancashire 1', () => {
    const g = begun(22, true);
    expect(g.flags.openFrom).toBe(22);
    for (const n of ['Berlin', 'Hamburg', 'Ruhr']) expect(gunsIn(g, n), n).toBe(2);
    expect(gunsIn(g, 'Rhineland')).toBe(1);
    expect(gunsIn(g, 'London')).toBe(2);
    expect(gunsIn(g, 'Midlands')).toBe(1);
    expect(gunsIn(g, 'Lancashire')).toBe(1);
    expect(lightsIn(g, 'Rhineland')).toBe(1);
    // Hamburg's lights follow its guns, and the American three stand bare in a June 1941 start (the design director, 25 Nov 13:06Z).
    expect(lightsIn(g, 'Hamburg')).toBe(2);
    for (const n of ['Washington', 'New York', 'Philadelphia']) expect(`wk:aa:${g.byName[n].id}` in g.flags, n).toBe(false);
  }, 240_000);

  it('the turn 29 start (December 1941): Leningrad 3, and the American three at ruling 124\'s level', () => {
    const off = begun(29, false), g = begun(29, true);
    expect(gunsIn(g, 'Leningrad')).toBe(3);
    for (const n of ['Washington', 'New York', 'Detroit', 'Philadelphia']) expect(gunsIn(g, n), n).toBe(gunsIn(off, n));
    expect(gunsIn(off, 'Washington')).toBe(2);
    expect(gunsIn(off, 'New York')).toBeGreaterThan(0);
  }, 240_000);

  it('turned on in a later month: only raised, and once', () => {
    const g = begun(1, false);
    for (let k = 0; k < 2; k++) runTurnAI(g);
    expect(g.turn).toBeGreaterThan(1);
    const bohemia = gunsIn(g, 'Bohemia');
    expect(bohemia).toBe(1);
    const before = levels(g, 'wk:aa:');
    setCityDefences(g, true);
    expect(gunsIn(g, 'Bohemia')).toBe(bohemia);
    expect(gunsIn(g, 'Moscow')).toBe(3);
    expect(gunsIn(g, 'Midlands')).toBe(before.Midlands);
    for (const [name, lv] of Object.entries(before)) expect(gunsIn(g, name), name).toBeGreaterThanOrEqual(lv);
    expect(gunsIn(g, 'Hamburg')).toBe(1);
    expect(lightsIn(g, 'London')).toBe(2);
    // A second turning on changes nothing, even where the ground has changed since.
    const laid = { aa: levels(g, 'wk:aa:'), lights: levels(g, 'wk:lights:') };
    delete g.flags[`wk:aa:${g.byName.Moscow.id}`];
    setCityDefences(g, false);
    setCityDefences(g, true);
    expect(gunsIn(g, 'Moscow')).toBe(0);
    g.flags[`wk:aa:${g.byName.Moscow.id}`] = 3;
    expect({ aa: levels(g, 'wk:aa:'), lights: levels(g, 'wk:lights:') }).toEqual(laid);
  });

  it('lays nothing outside a grand campaign, and passes over a row whose region the game does not have', () => {
    const h = createGame(3, null);
    setCityDefences(h, true);
    expect(START_LAID in h.flags).toBe(false);
    expect(Object.keys(h.flags).filter((k) => k.startsWith('wk:'))).toEqual([]);
    const g = begun(1, false);
    g.flags.cityDefences = 1;
    const before = levels(g, 'wk:aa:');
    expect(() => layStartGunsFromRecord(g, true, [
      { region: 'Nowhere at all', turns: [1], level: 3, mark: 'L', lay: true, why: 'a test row: no such province' },
      { region: 'Bohemia', turns: [1], level: 2, mark: 'G', lay: false, why: 'a test row: not laid' },
    ])).not.toThrow();
    expect(levels(g, 'wk:aa:')).toEqual(before);
  });
});

// ---- Joined to the release 2 head (r2-head-1125o): fog on raids and the ferry leg -----------------------------------

/**
 * A forecast made on one side's knowledge (air.ts KnownDefence), every fighter in reach known for sure, the guns at `aa`.
 * With no `seen` the place reads as never scouted (the card's words test `seen` as the guns' line does); with `seen` and
 * `ago` it reads as last seen with that level of guns, that many months ago.
 */
const knownAs = (aa: number, seen?: number, ago?: number): KnownDefence => ({ sure: () => true, extra: 0, extraNat: 'GER', aa, ruined: 0, ...(seen === undefined ? {} : { seen, ago }) });

// The design director, 25 Nov 2026 19:44Z: under fog on raids a forecast reads the guns the side counts, and Fighter
// control's radar and the searchlights as they truly are, for both are known truth reads for the joint sight form
// (audit 28): never one true and one none. A raid flown is priced as it always was.
describe('city defences under fog on raids (the design director, 19:44Z: radar and searchlights read as they truly are)', () => {
  it('a forecast under fog lights the guns the side counts with the searchlights as they are, by Fighter control\'s radar as it is', () => {
    // Level 3 guns stand at the Ruhr, the side counts level 1, and level 1 searchlights light that one level.
    const r = ruhrByNight({ guns: 3, lights: 1, radar: true, bombers: 100 });
    const fog = assessAir(r.g, [r.f], 'night', r.t, knownAs(1));
    expect(fog.lights).toEqual({ level: 1, cloud: false, lit: 1 });
    expect(line(fog, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'Level 1 searchlights over the Ruhr', effect: 'Not scouted, so reckoned at the worst: with radar laying the guns, they light every level of guns that can be built here, and they help the night fighters a little.' });
    // The guns keep their fog hedge, for the guns are what the side counts.
    expect(line(fog, 'Anti-aircraft guns')).toEqual({ label: 'Anti-aircraft guns', value: 'Not scouted, so reckoned at the worst: level 1 guns round the factories of the Ruhr', effect: 'They stop 15% of the bombing. By night they fire by radar and searchlight, and bring down about 75% as many bombers as they would by day.' });
    expect(gunsTerm(fog)).toBeCloseTo(1 * 0.012 * 0.7 * 0.75, 12);
    // The truth, and the raid flown, count the three levels built: the one level of lights lights one of them.
    const truth = r.a();
    expect(truth.lights).toEqual({ level: 1, cloud: false, lit: 1 / 3 });
    expect(line(truth, 'Searchlights')!.effect).toBe('With radar laying the guns, they light one of the three levels of guns built here, and they help the night fighters a little.');
    expect(gunsTerm(truth)).toBeCloseTo(3 * 0.012 * 0.7 * ((2 * 0.45 + 0.75) / 3), 12);
    const rep = fly(r.g, 'UK', 'night', r.t, [r.f], ':fog')!;
    expect(rep.lights).toEqual(truth.lights);
  });

  it('a forecast under fog gives the night fighters the floor of the searchlights as they are', () => {
    const lit = ruhrByNight({ lights: 3, fighters: true, ac: true }), none = ruhrByNight({ fighters: true, ac: true });
    const dark = assessAir(none.g, [none.f], 'night', none.t, knownAs(0));
    expect(dark.D).toBeGreaterThan(0);
    const fog = assessAir(lit.g, [lit.f], 'night', lit.t, knownAs(0));
    expect(fog.D).toBeCloseTo(dark.D * (0.004 / 0.001), 9);
    // The forecast meets the floor the raid flown meets.
    expect(fog.D).toBeCloseTo(lit.a().D, 9);
  });

  it('the fog\'s own forecast, both ends of its band, names the searchlights, and so does its targets list', () => {
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 200 });
    setRaidFog(r.g, true);
    const w = weighKnown(r.g, 'UK', [r.f], 'night', r.t);
    expect(w.live).toBe(false);
    for (const end of [w.lo, w.hi]) {
      expect(end.a.known).toBeDefined();
      expect(end.a.lights!.level).toBe(3);
      expect(line(end.a, 'Searchlights')!.value).toBe('Level 3 searchlights over the Ruhr');
    }
    // The low end counts no guns where none were seen: the lights have none of its guns to light, and none are reckoned.
    expect(line(w.lo.a, 'Searchlights')!.effect).toBe('No guns are reckoned built here for them to light. They help the night fighters a little.');
    // The targets list hedges the guns under fog and names the lights as they are; with the fog off it names both.
    expect(raidTargets(r.g, 'night', 'UK').find((x) => x.id === r.t)!.what).toMatch(/60 light guns, heavy guns not known, level 3 searchlights/);
    setRaidFog(r.g, false);
    expect(raidTargets(r.g, 'night', 'UK').find((x) => x.id === r.t)!.what).toMatch(/1,080 guns built \(360 heavy\) and 60 light, level 3 searchlights$/);
  });

  it('a forecast under fog reads no radar the enemy lacks and the cloud as it is; with the switch off it names no lights', () => {
    // Without Fighter control the counted guns fire blind, and the lights help only the night fighters.
    const dark = ruhrByNight({ guns: 3, lights: 3, bombers: 100 });
    const blind = assessAir(dark.g, [dark.f], 'night', dark.t, knownAs(3));
    expect(blind.lights).toEqual({ level: 3, cloud: false, lit: 0 });
    expect(line(blind, 'Searchlights')!.effect).toBe("Without Fighter control's radar to lay the guns, they help only the night fighters, a little.");
    expect(line(blind, 'Anti-aircraft guns')!.effect).toBe('They stop 45% of the bombing. By night they fire blind, and bring down about 20% as many bombers as they would by day.');
    // Under cloud the forecast's lights cannot see the bombers.
    const cloud = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 100, cloud: true });
    const fog = assessAir(cloud.g, [cloud.f], 'night', cloud.t, knownAs(3));
    expect(fog.lights).toEqual({ level: 3, cloud: true, lit: 0 });
    expect(line(fog, 'Searchlights')).toEqual({ label: 'Searchlights', value: 'Cloud over the Ruhr', effect: 'The searchlights cannot see the bombers through it.' });
    // With the switch off a forecast under fog names no lights and prices the guns as it always did.
    const off = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 100, on: false });
    const offFog = assessAir(off.g, [off.f], 'night', off.t, knownAs(3));
    expect('lights' in offFog).toBe(false);
    expect(line(offFog, 'Searchlights')).toBeUndefined();
    expect(line(offFog, 'Anti-aircraft guns')!.effect).toBe('They stop 45% of the bombing and bring down more of the bombers');
  });

  it('a forecast under fog lights no more of the guns than the side counts, however many lights and guns truly stand', () => {
    // Level 3 guns stand at the Ruhr, the side counts level 1, and level 3 searchlights light that one level and no more.
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 100 });
    const fog = assessAir(r.g, [r.f], 'night', r.t, knownAs(1));
    expect(fog.lights).toEqual({ level: 3, cloud: false, lit: 1 });
    expect(gunsTerm(fog)).toBeCloseTo(1 * 0.012 * 0.7 * 0.75, 12);
    expect(line(fog, 'Searchlights')!.effect).toBe('Not scouted, so reckoned at the worst: with radar laying the guns, they light every level of guns that can be built here, and they help the night fighters a little.');
  });

  it('a night raid flown under fog on raids is priced on the truth, exactly as with the fog off', () => {
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 100, fighters: true, ac: true });
    setRaidFog(r.g, true);
    const truth = r.a();
    expect(truth.lights).toEqual({ level: 3, cloud: false, lit: 1 });
    // The fog's low end counts no guns where none were seen, so its lights light none: the raid flown is not priced so.
    const w = weighKnown(r.g, 'UK', [r.f], 'night', r.t);
    expect(w.lo.a.lights).toEqual({ level: 3, cloud: false, lit: 0 });
    const twin = structuredClone(r.g);
    setRaidFog(twin, false);
    const rep = fly(r.g, 'UK', 'night', r.t, [r.f], ':fog')!;
    const rep0 = fly(twin, 'UK', 'night', r.t, [twin.airFleets.find((x) => x.id === r.f.id)!], ':fog')!;
    expect(rep).not.toBeNull();
    expect(rep.lights).toEqual(truth.lights);
    expect(JSON.stringify(rep)).toBe(JSON.stringify(rep0));
    expect(JSON.stringify(r.g.airFleets)).toBe(JSON.stringify(twin.airFleets));
  });

  // The design director, 25 Nov 2026 20:32Z: one footing on one card. The clauses that rest on the guns' count carry the
  // guns' hedge under fog on raids, in the UI director's words of 20:33Z (counts in words, the guns "built here"). The
  // every-level forms, known and under fog, were confirmed by the UI director at 20:36Z ("Yes to all three, as you
  // wrote them"). Since the design director's 22:24Z ruling (one hedge, both lines) the hedge under fog is the guns'
  // line's own, in the UI director's words of 22:27Z and 22:30Z: here the side saw the place two months ago.
  it('words the searchlights\' guns clauses with the guns\' hedge under fog, and plainly on the truth and on a raid flown', () => {
    const say = {
      none: 'There are no guns built here for them to light. They help the night fighters a little.',
      noneFog: 'There were no guns built here for them to light when seen two months ago. They help the night fighters a little.',
      some: 'With radar laying the guns, they light one of the three levels of guns built here, and they help the night fighters a little.',
      someFog: 'With radar laying the guns, they light one of the two levels of guns built here when seen two months ago, and they help the night fighters a little.',
      every: 'With radar laying the guns, they light every level of the guns built here, and they help the night fighters a little.',
      everyFog: 'With radar laying the guns, they light every level of the guns built here when seen two months ago, and they help the night fighters a little.',
    };
    // No guns counted: level 3 lights and level 3 guns truly stand, the side saw none built.
    const none = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 100 });
    expect(line(assessAir(none.g, [none.f], 'night', none.t, knownAs(0, 0, 2)), 'Searchlights')!.effect).toBe(say.noneFog);
    expect(line(none.a(), 'Searchlights')!.effect).toBe(say.every);
    // And with truly no guns, on the truth.
    expect(line(ruhrByNight({ lights: 3, radar: true, bombers: 100 }).a(), 'Searchlights')!.effect).toBe(say.none);
    // Some levels lit: level 1 lights, level 3 guns truly, the side saw two.
    const some = ruhrByNight({ guns: 3, lights: 1, radar: true, bombers: 100 });
    expect(line(assessAir(some.g, [some.f], 'night', some.t, knownAs(2, 2, 2)), 'Searchlights')!.effect).toBe(say.someFog);
    expect(line(some.a(), 'Searchlights')!.effect).toBe(say.some);
    // Every level lit: level 3 lights, level 3 guns truly, the side saw two.
    const every = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 100 });
    expect(line(assessAir(every.g, [every.f], 'night', every.t, knownAs(2, 2, 2)), 'Searchlights')!.effect).toBe(say.everyFog);
    expect(line(every.a(), 'Searchlights')!.effect).toBe(say.every);
    // A raid flown under fog on raids is assessed with no side's count (fly passes none), so it reads the known forms.
    for (const [o, want] of [
      [{ lights: 3, radar: true, bombers: 100 }, say.none],
      [{ guns: 3, lights: 1, radar: true, bombers: 100 }, say.some],
      [{ guns: 3, lights: 3, radar: true, bombers: 100 }, say.every],
    ] as const) {
      const r = ruhrByNight(o);
      setRaidFog(r.g, true);
      expect(line(r.a(), 'Searchlights')!.effect).toBe(want);
      expect(fly(r.g, 'UK', 'night', r.t, [r.f], ':fog')).not.toBeNull();
    }
  });
});

// The design director, 25 Nov 2026 22:24Z: one hedge, both lines. Under fog on raids the searchlights' guns clause takes
// the Anti-aircraft guns line's hedge, read from the same knowledge: a place seen says the month, a place never scouted
// is reckoned at the worst, and the low end of the band, which counts no guns there, reckons none. The words are the UI
// director's, 22:27Z and 22:30Z, character for character. In sight every form is as before, and no number moves.
describe('city defences under fog on raids: the searchlights take the guns\' hedge (the design director, 22:24Z)', () => {
  const lights = (a: AirAssess): string => line(a, 'Searchlights')!.effect!;
  const under = (o: Night, k: KnownDefence): string => { const r = ruhrByNight(o); return lights(assessAir(r.g, [r.f], 'night', r.t, k)); };
  const night = { guns: 3, radar: true, bombers: 100 } as const;

  it('words each of the six forms under fog whole, as the UI director wrote them', () => {
    expect(under({ ...night, lights: 3 }, knownAs(0, 0, 2))).toBe('There were no guns built here for them to light when seen two months ago. They help the night fighters a little.');
    expect(under({ ...night, lights: 2 }, knownAs(3, 3, 2))).toBe('With radar laying the guns, they light two of the three levels of guns built here when seen two months ago, and they help the night fighters a little.');
    expect(under({ ...night, lights: 3 }, knownAs(2, 2, 2))).toBe('With radar laying the guns, they light every level of the guns built here when seen two months ago, and they help the night fighters a little.');
    expect(under({ ...night, lights: 1 }, knownAs(3))).toBe('Not scouted, so reckoned at the worst: with radar laying the guns, they light one of the three levels of guns that can be built here, and they help the night fighters a little.');
    expect(under({ ...night, lights: 3 }, knownAs(3))).toBe('Not scouted, so reckoned at the worst: with radar laying the guns, they light every level of guns that can be built here, and they help the night fighters a little.');
    expect(under({ ...night, lights: 3 }, knownAs(0))).toBe('No guns are reckoned built here for them to light. They help the night fighters a little.');
    // A sighting of -1 is never scouted, as no sighting is.
    expect(under({ ...night, lights: 3 }, knownAs(3, -1, 0))).toBe(under({ ...night, lights: 3 }, knownAs(3)));
  });

  it('says the month of the sighting on each seen form: this month, a month ago, two months ago, 11 months ago', () => {
    for (const [ago, when] of [[0, 'seen this month'], [1, 'seen a month ago'], [2, 'seen two months ago'], [11, 'seen 11 months ago']] as const) {
      expect(under({ ...night, lights: 3 }, knownAs(0, 0, ago))).toBe(`There were no guns built here for them to light when ${when}. They help the night fighters a little.`);
      expect(under({ ...night, lights: 1 }, knownAs(3, 3, ago))).toBe(`With radar laying the guns, they light one of the three levels of guns built here when ${when}, and they help the night fighters a little.`);
      expect(under({ ...night, lights: 3 }, knownAs(1, 1, ago))).toBe(`With radar laying the guns, they light every level of the guns built here when ${when}, and they help the night fighters a little.`);
    }
  });

  it('never says "may": in sight no clause is hedged, and under fog each guns clause carries exactly one hedge', () => {
    const HEDGES = ['when seen', 'Not scouted, so reckoned at the worst:', 'No guns are reckoned'];
    let n = 0;
    for (const guns of [0, 1, 2, 3]) {
      for (const lv of [1, 2, 3]) {
        const r = ruhrByNight({ guns, lights: lv, radar: true, bombers: 100 });
        const sight = lights(r.a());
        expect(sight).not.toMatch(/\bmay\b/);
        expect(sight).not.toMatch(/seen|reckoned/);
        for (const seen of [-1, 0, guns]) {
          for (const ago of [0, 1, 2, 11]) {
            const fx = lights(assessAir(r.g, [r.f], 'night', r.t, knownAs(guns, seen, ago)));
            expect(fx, `${guns} ${lv} ${seen} ${ago}`).not.toMatch(/\bmay\b/);
            expect(HEDGES.filter((h) => fx.includes(h)), `${guns} ${lv} ${seen} ${ago}: ${fx}`).toHaveLength(1);
            n++;
          }
        }
      }
    }
    expect(n).toBe(144);
  });

  it('one hedge, both lines: the guns\' line and the searchlights\' line hedge alike on the fog\'s own card', () => {
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true, bombers: 200 });
    setRaidFog(r.g, true);
    // Never scouted: the high end, the card's own, reckons at the worst on both lines; the low end reckons no guns.
    const w = weighKnown(r.g, 'UK', [r.f], 'night', r.t);
    expect(w.live).toBe(false);
    expect(line(w.hi.a, 'Anti-aircraft guns')!.value).toMatch(/^Not scouted, so reckoned at the worst:/);
    expect(lights(w.hi.a)).toMatch(/^Not scouted, so reckoned at the worst:/);
    expect(lights(w.hi.a)).toBe('Not scouted, so reckoned at the worst: with radar laying the guns, they light every level of guns that can be built here, and they help the night fighters a little.');
    expect(lights(w.lo.a)).toBe('No guns are reckoned built here for them to light. They help the night fighters a little.');
    // Seen at level 2 two months ago: both lines say so, with the same month.
    ((r.g.intel.airSeen ??= {}).UK ??= {})[r.t] = [r.g.turn - 2, 0, 0, 2, 0];
    const s = weighKnown(r.g, 'UK', [r.f], 'night', r.t);
    expect(s.live).toBe(false);
    for (const end of [s.lo, s.hi]) {
      const guns = line(end.a, 'Anti-aircraft guns')!.value;
      const month = (x: string): string | undefined => /when (seen [a-z0-9 ]+? ago)\b/.exec(x)?.[1];
      expect(guns).toBe('Level 2 guns ringed the factories of the Ruhr when seen two months ago');
      expect(month(lights(end.a))).toBe('seen two months ago');
      expect(month(lights(end.a))).toBe(month(guns));
    }
    expect(lights(s.hi.a)).toBe('With radar laying the guns, they light every level of the guns built here when seen two months ago, and they help the night fighters a little.');
  });
});

// The UI director, 26 Nov 2026, 03:34Z and 03:36Z: no still can read a tip, so the 3D raid card says the target's
// searchlights on the guns figure's small tail, and the town card's shelf gives built searchlights a row of their own.
describe('city defences on the 3D cards: the searchlights where a still can see them', () => {
  const S = standingGuns().toLocaleString('en-US');
  /** Britain's card for a raid on the Ruhr, with the guns and searchlights set there; `seen` the guns' level as last seen, the given months ago. */
  const tail = (o: { on?: boolean; kind?: 'night' | 'bomb'; guns?: number; lights?: number; fog?: boolean; seen?: [number, number] }): string => {
    const g = britain(o.on ?? true);
    const t = g.byName.Ruhr.id;
    if (o.guns) g.flags[`wk:aa:${t}`] = o.guns; else delete g.flags[`wk:aa:${t}`];
    if (o.lights) g.flags[`wk:lights:${t}`] = o.lights; else delete g.flags[`wk:lights:${t}`];
    if (o.fog) setRaidFog(g, true);
    if (o.seen) ((g.intel.airSeen ??= {}).UK ??= {})[t] = [g.turn - o.seen[1], 0, 0, o.seen[0], 0];
    const f = g.airFleets.find((x) => x.nat === 'UK' && x.bmr > 0 && x.ship === undefined)!;
    TC().load(saveGame(g));
    const page = TC().page(`plan:${o.kind ?? 'night'}:${t}:${f.id}`) as { card: { ways: { gunsTail: string; gunsFigure: string } } };
    return page.card.ways.gunsTail;
  };

  it('a raid planned by night on a target in sight with searchlights: the guns\' tail says their level, in place of the standing guns\' words', () => {
    // (The UI director, 26 Nov 2026 03:53Z: the tip already says the standing guns, and the tail is short.)
    expect(tail({ guns: 3, lights: 2 })).toBe('\u00B7 searchlights level 2');
    expect(tail({ guns: 1, lights: 3 })).toBe('\u00B7 searchlights level 3');
    // Searchlights and no guns built, a bare target: the same.
    expect(tail({ lights: 1 })).toBe('\u00B7 searchlights level 1');
    // It fits the 25 characters the tail holds.
    expect(tail({ guns: 3, lights: 3 }).length).toBeLessThanOrEqual(25);
  });

  it('by day, with no searchlights, and with the switch off, the tail is as it was', () => {
    expect(tail({ guns: 3, lights: 2, kind: 'bomb' })).toBe(`\u00B7 and ${S} light`);
    expect(tail({ guns: 3 })).toBe(`\u00B7 and ${S} light`);
    expect(tail({})).toBe(`\u00B7 only ${S} light`);
    // The switch off: the mark of a level left in the save reads as none, by night too.
    expect(tail({ on: false, guns: 3, lights: 2 })).toBe(`\u00B7 and ${S} light`);
    expect(tail({ on: false, guns: 3, lights: 2, fog: true })).toBe('\u00B7 not scouted');
  });

  it('under fog on raids the lights follow the guns\' own words, unhedged: seen some months ago, and not scouted', () => {
    // (The lights are read as they truly are in every state of the fog: the design director, 25 Nov 2026 19:44Z.)
    expect(tail({ guns: 3, lights: 2, fog: true, seen: [2, 2] })).toBe('\u00B7 seen two months ago \u00B7 searchlights level 2');
    expect(tail({ guns: 3, lights: 2, fog: true })).toBe('\u00B7 not scouted \u00B7 searchlights level 2');
    // By day under the same fog, no tail of theirs.
    expect(tail({ guns: 3, lights: 2, fog: true, seen: [2, 2], kind: 'bomb' })).toBe('\u00B7 seen two months ago');
    expect(tail({ guns: 3, lights: 2, fog: true, kind: 'bomb' })).toBe('\u00B7 not scouted');
  });
});

// The UI director, 26 Nov 2026 04:10Z: "with your row's switch on, the raid card's guns line and weather line take the
// news's article too ... with it off, both print as shipped, so the switch-off game does not change. One guarded call
// each, words only." So the card's three lines name the place alike: the guns, the searchlights, the sky.
describe('city defences: the raid card names its place as the news does, the switch on', () => {
  it('the guns line takes the article in each of its forms, and prints as shipped with the switch off', () => {
    const on = ruhrByNight({ guns: 2, lights: 2, radar: true }), off = ruhrByNight({ guns: 2, lights: 2, radar: true, on: false });
    // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026. "As shipped" is now the
    // place with its article: release 1.5.2 on the Play line gives it wherever the game prints a place, the switch off
    // too, so each form of the guns line reads the same on and off.)
    expect(line(on.a(), 'Anti-aircraft guns')!.value).toBe('Level 2 guns ring the factories of the Ruhr');
    expect(line(off.a(), 'Anti-aircraft guns')!.value).toBe('Level 2 guns ring the factories of the Ruhr');
    // A raid on the town itself is not this row's to name (the air rules' line names the town there): the switch leaves
    // its guns line as it finds it, and that line never speaks of factories.
    const town = (r: { g: Game; f: AirFleet; t: number }): string => line(assessAir(r.g, [r.f], 'town', r.t), 'Anti-aircraft guns')!.value;
    expect(town(on)).toBe(town(off));
    expect(town(on)).toMatch(/^Level 2 guns ring (?!the factories of )/);
    // Under fog on raids: seen at a level some months ago, and never scouted.
    const known = (aa: number, seen: number, ago?: number): KnownDefence => ({ sure: () => true, extra: 0, extraNat: 'GER', aa, ruined: 0, seen, ago });
    const seen = known(2, 2, 2), never = known(3, -1);
    const fog = (r: { g: Game; f: AirFleet; t: number }, k: KnownDefence): string => line(assessAir(r.g, [r.f], 'night', r.t, k), 'Anti-aircraft guns')!.value;
    expect(fog(on, seen)).toBe('Level 2 guns ringed the factories of the Ruhr when seen two months ago');
    expect(fog(off, seen)).toBe('Level 2 guns ringed the factories of the Ruhr when seen two months ago');
    expect(fog(on, never)).toBe('Not scouted, so reckoned at the worst: level 3 guns round the factories of the Ruhr');
    expect(fog(off, never)).toBe('Not scouted, so reckoned at the worst: level 3 guns round the factories of the Ruhr');
  });

  it('the weather line takes it too, and prints as shipped with the switch off', () => {
    const on = ruhrByNight({ guns: 2, lights: 2, cloud: true }), off = ruhrByNight({ guns: 2, lights: 2, cloud: true, on: false });
    for (const kind of ['night', 'bomb'] as const) {
      expect(planRaid(on.g, kind, on.t, undefined, 'UK').sky).toBe('Cloud over the Ruhr: fewer bombs hit, and fewer bombers are found.');
      expect(planRaid(off.g, kind, off.t, undefined, 'UK').sky).toBe('Cloud over Ruhr: fewer bombs hit, and fewer bombers are found.');
    }
    // The card's three lines then agree on the name.
    const a = on.a();
    expect(line(a, 'Searchlights')!.value).toBe('Cloud over the Ruhr');
    expect(line(a, 'Anti-aircraft guns')!.value).toBe('Level 2 guns ring the factories of the Ruhr');
  });

  it('a place the news names bare reads the same on and off, the whole assessment', () => {
    const on = ruhrByNight({ radar: true }), off = ruhrByNight({ radar: true, on: false });
    const bare = (g: Game): number => g.regions.find((r) => r.ctrl === 'GER' && !(places as { the: string[] }).the.includes(r.name) && (g.flags[`wk:aa:${r.id}`] ?? 0) > 0)!.id;
    const t = bare(on.g);
    expect(bare(off.g)).toBe(t);
    expect(placeName(on.g.regions[t].name)).toBe(on.g.regions[t].name);
    const a = assessAir(on.g, [on.f], 'bomb', t), b = assessAir(off.g, [off.f], 'bomb', t);
    expect(line(a, 'Anti-aircraft guns')!.value).toBe(`Level ${on.g.flags[`wk:aa:${t}`]} guns ring the factories of ${on.g.regions[t].name}`);
    expect(a).toEqual(b);
  });

  it('the weather line reads a place inside a phrase as the news does: an airfield raid and a harbour raid (the independent read of 26 Nov 2026)', () => {
    const lines: Record<string, string | undefined> = {};
    for (const on of [true, false]) {
      const r = ruhrByNight({ guns: 2, lights: 2, cloud: true, on });
      // An airfield raid on the Ruhr, under the Ruhr's cloud.
      // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026. Release 1.5.2 on the
      // Play line names a raid's place with its article, the switch off too: "the airfield at the Ruhr", 24 characters,
      // still inside the line's room of 24, so it prints on and off alike.)
      expect([on, planRaid(r.g, 'airfield', r.t, undefined, 'UK').sky]).toEqual([on, 'Cloud over the airfield at the Ruhr: fewer bombs hit, and fewer bombers are found.']);
      // A harbour raid on the Cotentin, under whatever sky it has this month.
      lines[`${on}`] = planRaid(r.g, 'harbour', r.g.byName.Cotentin.id, undefined, 'UK').sky;
    }
    // (Rewritten at the join, 15 December 2026. With the switch on the room is judged on the phrase before the article,
    // "the harbour of Cotentin", 23, and the article is then read in: the rule of 26 Nov 2026 05:01Z, kept. With the
    // switch off the game prints as the Play line ships it today: release 1.5.2's article makes the phrase 27, past the
    // line's room, and weather.ts says "the target". Whether the room should be judged before the article with the
    // switch off too is with the UI director: the join's notes, "Needs a ruling".)
    expect(lines.true).toMatch(/ over the harbour of the Cotentin[.:]/);
    expect(lines.false).toBe(lines.true!.replace('the harbour of the Cotentin', 'the target'));
    // The news's own reading of the same words.
    expect(theWords('British bombers raid the harbour of Cotentin.')).toBe('British bombers raid the harbour of the Cotentin.');
  });

  it('the longest form, a closed sky over a harbour whose place takes the article, prints whole with the switch on and as shipped with it off (the UI director, 26 Nov 2026 05:01Z)', () => {
    // ("Judge the room on the phrase as shipped, before the article ... A switch should never make the card say less.")
    for (const on of [true, false]) {
      const r = ruhrByNight({ on });
      const c = r.g.byName.Cotentin.id, i = zoneOfRegion(r.g, c);
      keptSky.push([i, WEATHER.zones[i].odds]);
      WEATHER.zones[i].odds = Array.from({ length: 12 }, () => [0, 0, 10] as [number, number, number]);
      setWeather(r.g, true);
      const plan = planRaid(r.g, 'harbour', c, undefined, 'UK');
      // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026: with the switch off the
      // line is as the Play line ships it today, where release 1.5.2's article takes "the harbour of the Cotentin" past
      // the line's room and it reads "the target". With the switch on it prints whole, as ruled. The join's notes ask
      // the UI director whether the switch-off line should print whole too.)
      expect([on, plan.sky]).toEqual([on, on ? 'Closed sky over the harbour of the Cotentin: nothing flies there this month.' : 'Closed sky over the target: nothing flies there this month.']);
      // The reason the card cannot open names the zone, on and off alike.
      expect([on, plan.why]).toEqual([on, planRaid(r.g, 'bomb', c, undefined, 'UK').why]);
      expect(plan.why).toMatch(/^Closed sky this month: nothing flies over /);
    }
  });

  it('the line\'s room is judged on the shipped place, so the switch never turns a named place into "the target"', () => {
    // (weather.ts prints "the target" for a place over 24 characters. A bare province never comes near it: the longest
    // articled name is 18, 22 with "the ". A phrase can: "the harbour of Cotentin" is 23 and prints its name, and with
    // the switch on it still does, as "the harbour of the Cotentin", 27. A place over 24 as shipped reads "the target"
    // on and off alike.)
    const the = (places as { the: string[] }).the;
    for (const name of the) expect(placeName(name).length).toBeLessThanOrEqual(24);
    const on = ruhrByNight({ cloud: true }), off = ruhrByNight({ cloud: true, on: false });
    let named = 0, grown = 0, target = 0, own = 0, ownless = 0;
    for (const name of the) {
      const r = on.g.byName[name];
      if (!r) continue;
      // Every kind of raid the planner offers on a province. A raid on the town names "the defences of" the town, and
      // the town's name is the province's own where the town has none (the Azores, the Dakotas, the Pampas, the Valdai).
      const whole = new RegExp(`(?<![\\p{L}])${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}(?![\\p{L}])`, 'u');
      for (const kind of ['bomb', 'night', 'ground', 'line', 'superiority', 'recon', 'town', 'airfield', 'harbour'] as const) {
        const a = planRaid(on.g, kind, r.id, undefined, 'UK').sky, b = planRaid(off.g, kind, r.id, undefined, 'UK').sky;
        expect([name, kind, a === undefined, b === undefined]).toEqual([name, kind, false, false]);
        // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026. With the switch on
        // the rule stands as written: the room is judged on the phrase before the article. With the switch off the
        // line is as the Play line ships it today. A raid on the province itself names it bare, as before. A raid on
        // its town, its airfield or its harbour names the place with its article, release 1.5.2, and there the room is
        // judged with the article in, so a phrase the article takes past 24 reads "the target" with the switch off and
        // whole with it on. The join's notes ask the UI director about that last case.)
        const said = / over (.+?)[.:]/.exec(a!)![1];
        // A place too long before its article: "the target", on and off alike.
        if (said === 'the target') { expect([name, kind, b]).toEqual([name, kind, a]); target++; continue; }
        if (kind !== 'town' && kind !== 'airfield' && kind !== 'harbour') {
          // The province itself: bare with the switch off, with the news's article with it on.
          expect([name, kind, a]).toEqual([name, kind, b!.replace(whole, `the ${name}`)]);
          expect([name, kind, whole.test(b!)]).toEqual([name, kind, true]);
          named++;
          continue;
        }
        // A phrase: the same words on and off, but for the room.
        expect([name, kind, b]).toEqual([name, kind, said.length > 24 ? a!.replace(said, 'the target') : a]);
        if (said.length > 24) grown++;
        if (!whole.test(a!)) {
          // A town with a name of its own that the news gives no article.
          expect([name, kind, kind]).toEqual([name, kind, 'town']);
          own++;
          continue;
        }
        expect([name, kind, said.includes(`the ${name}`)]).toEqual([name, kind, true]);
        named++;
        if (kind === 'town') ownless++;
      }
    }
    // Each case is met on this map: places named with their article, some of them past 24 with it, places too long as
    // shipped, towns with a name of their own, and towns that carry their province's.
    expect([named > 0, grown > 0, target > 0, own > 0, ownless > 0]).toEqual([true, true, true, true, true]);
  });

  it('a raid on a town that carries its province\'s name: the weather line gives it the article with the switch on, as the storm report does', () => {
    // (The Azores have no town named in the data, so the town is "Azores" and the raid's place "the defences of
    // Azores". The news says "the Azores", and so does this row's storm report, which reads placeName(townName).)
    const lines: Record<string, string | undefined> = {};
    for (const on of [true, false]) {
      const r = ruhrByNight({ on });
      setWeather(r.g, true);
      const az = r.g.byName.Azores;
      expect(townName(az)).toBe('Azores');
      lines[`${on}`] = planRaid(r.g, 'town', az.id, undefined, 'UK').sky;
    }
    // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026. With the switch on the
    // room is judged on "the defences of Azores", 22, and the article is read in, as ruled. With the switch off the
    // line is as the Play line ships it today: release 1.5.2 names the town with its article, "the defences of the
    // Azores", 26, past the line's room, so weather.ts says "the target". The join's notes ask the UI director
    // whether the switch-off line should print whole too.)
    expect(lines.true).toMatch(/ over the defences of the Azores[.:]/);
    expect(lines.false).toBe(lines.true!.replace('the defences of the Azores', 'the target'));
    expect(placeName(townName(ruhrByNight().g.byName.Azores))).toBe('the Azores');
  });
});

// The air rules' present card (round eight and its part 8b, merged into this row's branch 26 Nov 2026) beside this
// row's own lines. The UI director's rule of 26 Nov 2026 04:32Z: "the raid card's place names ... take the news's
// article wherever they print. Where the line is new in release 2 (the gun count's Flak forms ...), always, with no
// guard ... Where the line is shipped (the harbour's \"Level 2 guns ring the harbour of ...\", like the factories'
// form), under your row's switch, off as shipped." The Flak forms and the harbour's line are the air rules' own; these
// tests pin the seam, so that neither side can drift from the other unseen.
describe('city defences on the air rules\' present card: one card names its place one way, the switch on', () => {
  const card = (a: AirAssess, label: string): string[] => a.lines.filter((l) => l.label === label).map((l) => l.value);
  /** The same lines whole: what each says and what it does, as the card prints the pair. */
  const whole = (a: AirAssess, label: string): string[] => a.lines.filter((l) => l.label === label).map((l) => `${l.value} | ${l.effect ?? ''}`);
  /** The name with no article before it. */
  const bareName = (name: string): RegExp => new RegExp(`(?<!the )${name}`);
  const fogs: [string, KnownDefence | undefined][] = [['in sight', undefined], ['seen', knownAs(2, 2, 2)], ['never scouted', knownAs(3, -1)]];

  it('a factories card, by night and by day, in sight and under fog: the guns, the Flak and the searchlights name the Ruhr alike', () => {
    for (const [fog, k] of fogs) {
      for (const kind of ['night', 'bomb'] as const) {
        const on = ruhrByNight({ guns: 2, lights: 2, radar: true }), off = ruhrByNight({ guns: 2, lights: 2, radar: true, on: false });
        const a = assessAir(on.g, [on.f], kind, on.t, k), b = assessAir(off.g, [off.f], kind, off.t, k);
        const guns = card(a, 'Anti-aircraft guns'), flak = card(a, 'Flak'), lights = whole(a, 'Searchlights');
        expect([fog, kind, guns.length, flak.length, lights.length]).toEqual([fog, kind, 1, 1, kind === 'night' ? 1 : 0]);
        // What each line says and what it does: no bare name in either half.
        for (const l of [...whole(a, 'Anti-aircraft guns'), ...whole(a, 'Flak'), ...lights]) expect([fog, kind, l, bareName('Ruhr').test(l)]).toEqual([fog, kind, l, false]);
        expect(guns[0]).toContain('the factories of the Ruhr');
        // Three hundred bombers are more than two levels of lights can hold, and that form names the place in its
        // second half ("About 300 bombers over the Ruhr, ..."); the level form names it in its first (below).
        if (kind === 'night') expect(lights[0]).toContain(' over the Ruhr');
        // The Flak line names the place only under fog ("built here" in sight), and then as the guns line does.
        expect([fog, kind, /guns built round the Ruhr,/.test(flak[0])]).toEqual([fog, kind, k !== undefined]);
        // The switch off: the guns line prints as shipped; the Flak line, new in release 2, always takes the article
        // (her rule), so it reads the same on and off.
        // (Rewritten at the join, 15 December 2026: as shipped is now with the article, release 1.5.2 on the Play line.)
        expect(card(b, 'Anti-aircraft guns')[0]).toContain('the factories of the Ruhr');
        expect(card(b, 'Flak')).toEqual(flak);
        expect(card(b, 'Searchlights')).toEqual([]);
      }
    }
    // The three forms whole, the switch on, by night.
    const r = ruhrByNight({ guns: 2, lights: 2, radar: true });
    expect(card(assessAir(r.g, [r.f], 'night', r.t, knownAs(2, 2, 2)), 'Anti-aircraft guns')).toEqual(['Level 2 guns ringed the factories of the Ruhr when seen two months ago']);
    expect(card(assessAir(r.g, [r.f], 'night', r.t, knownAs(3, -1)), 'Anti-aircraft guns')).toEqual(['Not scouted, so reckoned at the worst: level 3 guns round the factories of the Ruhr']);
    expect(card(assessAir(r.g, [r.f], 'night', r.t), 'Anti-aircraft guns')).toEqual(['Level 2 guns ring the factories of the Ruhr']);
    // The searchlights' level form, with a raid the lights can hold, and their words under cloud.
    for (const [fog, k] of fogs) {
      const few = ruhrByNight({ guns: 2, lights: 2, radar: true, bombers: 100 }), dull = ruhrByNight({ guns: 2, lights: 2, radar: true, cloud: true });
      expect([fog, card(assessAir(few.g, [few.f], 'night', few.t, k), 'Searchlights')]).toEqual([fog, ['Level 2 searchlights over the Ruhr']]);
      expect([fog, card(assessAir(dull.g, [dull.f], 'night', dull.t, k), 'Searchlights')]).toEqual([fog, ['Cloud over the Ruhr']]);
    }
  });

  it('a harbour card in a place that takes the article: every guns line, the Flak line and the sky name it alike', () => {
    const harbour = (on: boolean): { g: Game; f: AirFleet; t: number } => {
      const r = ruhrByNight({ on });
      const cot = r.g.byName.Cotentin;
      r.g.fleets.find((x) => x.nat === 'GER' && !atSea(x))!.base = cot.id;
      r.g.flags[`wk:aa:${cot.id}`] = 2;
      setWeather(r.g, true);
      return { g: r.g, f: r.f, t: cot.id };
    };
    for (const [fog, k] of fogs) {
      const on = harbour(true), off = harbour(false);
      const a = assessAir(on.g, [on.f], 'harbour', on.t, k), b = assessAir(off.g, [off.f], 'harbour', off.t, k);
      const guns = card(a, 'Anti-aircraft guns'), flak = card(a, 'Flak');
      // Every guns line on the card, however many the air rules print there (two today, the harbour's and the
      // factories'; the UI director has asked for the factories' to come off a harbour card).
      expect([fog, guns.length >= 1, flak.length]).toEqual([fog, true, 1]);
      for (const l of [...guns, ...flak]) expect([fog, l, bareName('Cotentin').test(l)]).toEqual([fog, l, false]);
      expect(guns.some((l) => l.includes('the harbour of the Cotentin'))).toBe(true);
      expect([fog, /guns built round the harbour of the Cotentin,/.test(flak[0])]).toEqual([fog, k !== undefined]);
      // The switch off: the shipped guns lines, the new Flak line as with it on.
      // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026: the shipped guns lines
      // name the place with its article, release 1.5.2 on the Play line, where the rules line printed them bare.)
      for (const l of card(b, 'Anti-aircraft guns')) expect([fog, l, /the (harbour|factories) of the Cotentin/.test(l)]).toEqual([fog, l, true]);
      // The harbour's own line is there once, with the switch off as shipped and with it on. (The count of guns lines
      // is not compared on and off: the factories' line is to come off a harbour card under the switch.)
      expect([fog, card(b, 'Anti-aircraft guns').filter((l) => l.includes('the harbour of the Cotentin')).length]).toEqual([fog, 1]);
      expect([fog, guns.filter((l) => l.includes('the harbour of the Cotentin')).length]).toEqual([fog, 1]);
      expect(card(b, 'Flak')).toEqual(flak);
    }
    // And the card's sky line, this row's own: the same name.
    const on = harbour(true), off = harbour(false);
    expect(planRaid(on.g, 'harbour', on.t, undefined, 'UK').sky).toMatch(/ over the harbour of the Cotentin[.:]/);
    // (Rewritten at the join, 15 December 2026: with the switch off the Play line's article, release 1.5.2, takes the
    // phrase past the sky line's room, and it reads "the target" as the game ships today. See the join's notes.)
    expect(planRaid(off.g, 'harbour', off.t, undefined, 'UK').sky).toMatch(/ over the target[.:]/);
  });

  it('a raid on the town names the town on the guns line and the Flak line, the same with the switch on and off', () => {
    for (const [fog, k] of fogs) {
      const on = ruhrByNight({ guns: 2, lights: 2, radar: true }), off = ruhrByNight({ guns: 2, lights: 2, radar: true, on: false });
      const a = assessAir(on.g, [on.f], 'town', on.t, k), b = assessAir(off.g, [off.f], 'town', off.t, k);
      const town = townName(on.g.regions[on.t]);
      expect(town).not.toBe('Ruhr');
      expect([fog, card(a, 'Anti-aircraft guns')]).toEqual([fog, card(b, 'Anti-aircraft guns')]);
      expect([fog, card(a, 'Flak')]).toEqual([fog, card(b, 'Flak')]);
      expect(card(a, 'Anti-aircraft guns')).toHaveLength(1);
      expect(card(a, 'Anti-aircraft guns')[0]).toContain(town);
      for (const l of [...card(a, 'Anti-aircraft guns'), ...card(a, 'Flak')]) expect([fog, l, /Ruhr/.test(l)]).toEqual([fog, l, false]);
      if (k !== undefined) expect(card(a, 'Flak')[0]).toContain(`guns built round ${town},`);
    }
  });
});

// The ferry leg stays as it was, in the design director's terms of 19:44Z: a group met on its ferry leg meets no city
// defences, "provided a ferry leg never crosses an enemy city's guns. Where it can, those guns reach it." In these
// rules it cannot: ferry.ts meets the group as a fight for the sky by day, and no built guns count on that mission.
describe('city defences and the ferry leg (ferry.ts): no raid on a town', () => {
  it('a group met on its way between fields is priced as with the switch off: no lights, no floor, no night share', () => {
    for (const radar of [true, false]) {
      const on = ruhrByNight({ guns: 3, lights: 3, radar, fighters: true, ac: true });
      const off = ruhrByNight({ guns: 3, lights: 3, radar, fighters: true, ac: true, on: false });
      const leg = { from: on.f.base, to: on.t };
      const a = assessAir(on.g, [on.f], 'night', on.t, undefined, leg);
      expect('lights' in a).toBe(false);
      expect(line(a, 'Searchlights')).toBeUndefined();
      // (Priced as with the switch off: the guns line's place alone reads with its article, words only.)
      expect(bareRuhr(a)).toEqual(assessAir(off.g, [off.f], 'night', off.t, undefined, leg));
    }
    // The ferry's own leg (a 'superiority' flight with its transit) reports no searchlights.
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true, fighters: true, ac: true });
    const rep = fly(r.g, 'UK', 'superiority', r.t, [r.f], ':ferry', undefined, { from: r.f.base, to: r.t });
    expect(rep).not.toBeNull();
    expect('lights' in rep!).toBe(false);
  });
});

// ---- The sub-switch: guns against tanks held back (the design director, 25 Nov 2026 22:10Z) -----------------------

describe('city defences on, guns against tanks held back: the sub-switch off', () => {
  it('a town with guns and a living garrison stormed by tanks is stormed as with no guns: no cut, no line, no fog form', () => {
    const { g, town, tank, foot } = lodzStorm(true, { flak: false });
    expect(cityDefences(g)).toBe(true);
    expect(flakGround(g)).toBe(false);
    const bare = assess(g, [tank, foot], town, { town: true });
    g.flags[`wk:aa:${town.id}`] = 3;
    expect(townFlak(g, town)).toBe(0);
    expect(townFlakCut(g, town)).toBe(0);
    const a = assess(g, [tank, foot], town, { town: true });
    expect(a.A).toBe(bare.A);
    expect(a.lines).toEqual(bare.lines);
    expect(a.lines.some(isFlakLine)).toBe(false);
    expect(armorLines(a.lines).map((l) => l.value)).toEqual(['Tanks in the streets of the town']);
    // The stormer has not identified the defence: no fog form either.
    for (const c of town.garr!) delete g.intel.known?.[c.id];
    const look = stormOutlook(g, town.id)!;
    expect(look.exact).toBe(false);
    expect(look.lines.some((l) => /anti-aircraft/.test(l.value))).toBe(false);
    // Identified, the forecast is the assessment's own.
    for (const c of town.garr!) (g.intel.known ??= {})[c.id] = g.turn;
    expect(stormOutlook(g, town.id)!.lines.some((l) => /anti-aircraft/.test(l.value))).toBe(false);
  });

  it('a town that falls to that storm keeps its guns, gets no mark and no result line', () => {
    const { g, town, inside, tank, foot } = lodzStorm(true, { guns: 2, flak: false });
    inside!.str = 0.2; inside!.org = 0.2;
    const rep = orderStorm(g, town.id, [tank, foot])!;
    expect(rep.taken).toBe(true);
    expect(town.ctrl).toBe('GER');
    expect(g.flags[`wk:aa:${town.id}`]).toBe(2);
    expect(`aal:${town.id}` in g.flags).toBe(false);
    expect(rep.lines.some((l) => l.label === 'Anti-aircraft guns' || /anti-aircraft/.test(l.value))).toBe(false);
    // Asked for the price by hand, as a storm with the guns' line would ask, it still charges nothing.
    const h = lodzStorm(true, { guns: 2, flak: false });
    expect(flakLostWithTown(h.g, h.town, 2, 'Lodz')).toBeNull();
    expect(h.g.flags[`wk:aa:${h.town.id}`]).toBe(2);
    expect(`aal:${h.town.id}` in h.g.flags).toBe(false);
  });

  it('the same ground with the sub-switch on: the cut, the line, the fog form and the loss, as before', () => {
    const results: { cut: boolean; line: boolean; fog: boolean; kept: number | undefined; mark: boolean; said: boolean }[] = [];
    for (const flak of [false, true]) {
      const { g, town, inside, tank, foot } = lodzStorm(true, { flak });
      const bare = stormA(g, [tank], town);
      g.flags[`wk:aa:${town.id}`] = 2;
      const cut = stormA(g, [tank], town) / bare;
      const a = assess(g, [tank, foot], town, { town: true });
      for (const c of town.garr!) delete g.intel.known?.[c.id];
      const fog = stormOutlook(g, town.id)!.lines.some((l) => l.value === 'The garrison may have heavy anti-aircraft guns dug in');
      inside!.str = 0.2; inside!.org = 0.2;
      const rep = orderStorm(g, town.id, [tank, foot])!;
      expect(rep.taken).toBe(true);
      if (flak) expect(cut).toBeCloseTo(0.86, 9); else expect(cut).toBe(1);
      results.push({ cut: cut < 1, line: a.lines.some(isFlakLine), fog, kept: g.flags[`wk:aa:${town.id}`], mark: `aal:${town.id}` in g.flags, said: rep.lines.some((l) => l.label === 'Anti-aircraft guns') });
    }
    expect(results).toEqual([
      { cut: false, line: false, fog: false, kept: 2, mark: false, said: false },
      { cut: true, line: true, fog: true, kept: 1, mark: true, said: true },
    ]);
  });

  it('the setter writes the flag on and deletes it off, and neither switch alone fights the tanks', () => {
    const { g, town, tank } = lodzStorm(true, { guns: 3, flak: false });
    expect('flakGround' in g.flags).toBe(false);
    setFlakGround(g, true);
    expect(g.flags.flakGround).toBe(1);
    expect(townFlak(g, town)).toBe(3);
    // City defences off with the sub-switch on: nothing.
    setCityDefences(g, false);
    expect(townFlak(g, town)).toBe(0);
    expect(assess(g, [tank], town, { town: true }).lines.some(isFlakLine)).toBe(false);
    setCityDefences(g, true);
    setFlakGround(g, false);
    expect('flakGround' in g.flags).toBe(false);
    expect(townFlak(g, town)).toBe(0);
  });

  it('a grand campaign opens with the sub-switch only where both stages are true', async () => {
    // The stage constants are read as the modules load: each case loads the campaign's modules afresh under its own
    // forced stages (stage.ts reads TC_CITYDEFENCES and TC_FLAKGROUND from globalThis first).
    const G = globalThis as Record<string, unknown>;
    const names = ['TC_CITYDEFENCES', 'TC_FLAKGROUND'];
    const kept = names.map((k) => [k, G[k]] as const);
    const openUnder = async (cd: string, fg: string): Promise<[unknown, unknown]> => {
      G.TC_CITYDEFENCES = cd; G.TC_FLAKGROUND = fg;
      vi.resetModules();
      const { createGame: create } = await import('../src/campaign/game');
      const { startOpen: open } = await import('../src/campaign/staff');
      const g = open(create(3, 'GER'));
      return [g.flags.cityDefences, g.flags.flakGround];
    };
    try {
      expect(await openUnder('1', '0')).toEqual([1, undefined]);
      expect(await openUnder('1', '1')).toEqual([1, 1]);
      expect(await openUnder('0', '1')).toEqual([undefined, undefined]);
      expect(await openUnder('0', '0')).toEqual([undefined, undefined]);
    } finally {
      for (const [k, v] of kept) { if (v === undefined) delete G[k]; else G[k] = v; }
      vi.resetModules();
    }
  });

  it('is off in stage.json, with its note', () => {
    expect((stage as Record<string, unknown>).flakGround).toBe(false);
    expect(typeof (stage as Record<string, unknown>)._flakGround).toBe('string');
    const g = startOpen(createGame(3, 'GER'));
    expect('flakGround' in g.flags).toBe(false);
  });

  it('leaves the rest of city defences as it is: the searchlights line, the guns by night, the floor, the town works, the start lay', () => {
    // The searchlights line and the guns by night, on the same raid card, the sub-switch off and on.
    const r = ruhrByNight({ guns: 3, lights: 3, radar: true });
    const off = r.a();
    expect(gunsTerm(off)).toBeCloseTo(0.0189, 9);
    expect(line(off, 'Searchlights')!.effect).toBe('With radar laying the guns, they light every level of the guns built here, and they help the night fighters a little.');
    setFlakGround(r.g, true);
    expect(r.a()).toEqual(off);
    // The night fighters' floor.
    setFlakGround(r.g, false);
    const floorOff = lightsFloor(r.g, r.t, 'clear');
    expect(floorOff).toBe(CITYDEF.fighters[3]);
    setFlakGround(r.g, true);
    expect(lightsFloor(r.g, r.t, 'clear')).toBe(floorOff);
    const lit = ruhrByNight({ lights: 3, fighters: true, ac: true });
    const dOff = lit.a().D;
    setFlakGround(lit.g, true);
    expect(lit.a().D).toBe(dOff);
    // The town works: a garrison's month and what the works are worth.
    const w = lodzTown(true);
    setFlakGround(w.g, false);
    townWorksMonth(w.g, 'POL');
    expect(townWorksAt(w.g, w.town)).toBe(1);
    layWorks(w.g, w.town, 3);
    const bonusOff = townBonus(w.g, w.town);
    setFlakGround(w.g, true);
    expect(townWorksAt(w.g, w.town)).toBe(3);
    expect(townBonus(w.g, w.town)).toBe(bonusOff);
    // The start lay: the record's guns and lights, the same with the sub-switch as without.
    const plain = begun(1, true);
    const both = (() => { const h = createGame(3, null); h.flags.cityDefences = 1; h.flags.flakGround = 1; return startOpen(h); })();
    expect(levels(both, 'wk:aa:')).toEqual(levels(plain, 'wk:aa:'));
    expect(levels(both, 'wk:lights:')).toEqual(levels(plain, 'wk:lights:'));
    expect(lightsIn(plain, 'London')).toBe(2);
  });
});

describe('city defences in the bridge, the sub-switch off', () => {
  it('shows no guns lost on the map and says nothing of tanks when city defences comes on; with it on, both as before', () => {
    const g = britain(true);
    const ber = g.byName.Berlin.id;
    g.flags[`aal:${ber}`] = g.turn;
    TC().load(saveGame(g));
    const v = TC().view() as BridgeView;
    expect(v.cityDefences).toBe(true);
    expect('gl' in v.regions.find((r) => r.id === ber)!).toBe(false);
    expect(v.regions.some((r) => 'gl' in r)).toBe(false);
    TC().act('citydefencesrule:off');
    const on = TC().act('citydefencesrule:on') as { ok: boolean; note: string };
    expect(on.note).toMatch(/^Searchlights to build beside the anti-aircraft guns\./);
    expect(on.note).toMatch(/a month at a time for up to three months\.$/);
    expect(on.note).not.toMatch(/tank/);
    // The sub-switch on: the scorched pits and the words, as they were.
    setFlakGround(g, true);
    TC().load(saveGame(g));
    expect((TC().view() as BridgeView).regions.find((r) => r.id === ber)!.gl).toBe(1);
    TC().act('citydefencesrule:off');
    expect((TC().act('citydefencesrule:on') as { note: string }).note).toMatch(/up to three months, and the town's heavy guns fire on attacking tanks: if the town is stormed, one level of them is lost with it\.$/);
  });
});

// The 3D game's Options row for this switch is a sentence in C++, and the note printed when the row is pressed is the
// bridge's. The joiner's read of 26 Nov 2026 found the row still promising the guns against tanks, which are held
// back under the sub-switch flakGround (off, no row), while the note left them out. One switch, one account of it.
describe('city defences in the 3D Options: the row says what its own notes say', () => {
  it('the row is the note with the switch on, then the note with it off, and no word of tanks', () => {
    const row = /Add\(TEXT\("citydefencesrule"\), TEXT\("City defen[cs]es"\), TEXT\("([^"]*)"\)/.exec(optionsRows);
    expect(row).not.toBeNull();
    TC().load(saveGame(britain(true)));
    const off = (TC().act('citydefencesrule:off') as { note: string }).note;
    const on = (TC().act('citydefencesrule:on') as { note: string }).note;
    expect(row![1]).toBe(`${on} ${off} It can be switched in any month.`);
    expect(row![1]).not.toMatch(/tank/);
  });
});
