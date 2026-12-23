// The far side's weather comes from where the ground lies, never from who holds it (the Japan playtest of 15 December
// 2026, finding 2: it snowed at Manila, Bataan, Guam and Davao, because American ground took North America's winter,
// British Asia read as the Caribbean, and Canton and Rabaul had no weather at all). On the far side each province's
// zone is chosen by its latitude and longitude (data/campaign/weather.json, the 'far' clauses), so a province keeps its
// climate whoever takes it, and no ground between the tropics ever reads snow or a northern winter.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { latLonOf } from '../src/battle/air/sky';
import { createGame, groundWeather } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { WEATHER, setWeather, skyView, zoneOfRegion } from '../src/campaign/weather';
import { beyondEurope, farOn, shoreOf } from '../src/campaign/world';
import type { Game } from '../src/campaign/types';

const wide = (seed = 5, human: string | null = null): Game => startOpen(createGame(seed, human));
const at = (g: Game, name: string): number => g.regions.find((r) => r.name === name)!.id;
const key = (g: Game, name: string): string => WEATHER.zones[zoneOfRegion(g, at(g, name))]?.key ?? '';
const TROPIC = 23.44;

describe('the far side: the weather zone is where the ground lies', () => {
  it('every province of the far side has a zone, and every far zone has ground', () => {
    const g = wide();
    expect(farOn(g)).toBe(true);
    const far = g.regions.filter((r) => shoreOf(r) === 2);
    expect(far.length).toBeGreaterThan(500);
    expect(far.filter((r) => zoneOfRegion(g, r.id) < 0).map((r) => r.name)).toEqual([]);
    for (let i = 0; i < WEATHER.zones.length; i++) if (WEATHER.zones[i].far) expect(far.filter((r) => zoneOfRegion(g, r.id) === i).length, WEATHER.zones[i].key).toBeGreaterThanOrEqual(2);
  });

  it('no province between the tropics ever gets snow, in any month, with the skies off or on', () => {
    const g = wide();
    const tropics = g.regions.filter((r) => shoreOf(r) === 2 && Math.abs(latLonOf(r.x, r.y)[0]) <= TROPIC);
    expect(tropics.length).toBeGreaterThan(300);
    for (const r of tropics) expect(WEATHER.zones[zoneOfRegion(g, r.id)].snow, r.name).toEqual([]);
    const snowed: string[] = [];
    for (const on of [false, true]) {
      setWeather(g, on);
      for (let turn = 1; turn <= 12; turn++) {
        g.turn = turn;
        for (const r of tropics) if (groundWeather(g, r) === 'snow') snowed.push(`${r.name} ${turn}`);
      }
    }
    expect(snowed).toEqual([]);
  });

  it('puts the Pacific war under its own skies: the playtest\'s places first', () => {
    const g = wide();
    expect(key(g, 'Manila')).toBe('seasia');
    expect(key(g, 'Bataan')).toBe('seasia');
    expect(key(g, 'Davao')).toBe('seasia');
    expect(key(g, 'Guam')).toBe('pacific');
    expect(key(g, 'Rabaul')).toBe('pacific');
    expect(key(g, 'Pearl Harbor')).toBe('pacific');
    expect(key(g, 'Canton')).toBe('schina');
    expect(key(g, 'Hong Kong')).toBe('schina');
    expect(key(g, 'Singapore')).toBe('seasia');
    expect(key(g, 'Batavia')).toBe('seasia');
    expect(key(g, 'Calcutta')).toBe('india');
    expect(key(g, 'Rangoon')).toBe('india');
    expect(key(g, 'Tokyo')).toBe('sjapan');
    expect(key(g, 'Sapporo')).toBe('njapan');
    expect(key(g, 'Harbin')).toBe('manchuria');
    expect(key(g, 'Peiping')).toBe('nchina');
    expect(key(g, 'Darwin')).toBe('australasia');
    expect(key(g, 'Anchorage')).toBe('npacific');
    // Nothing on the far side reads as the Caribbean or North America.
    const far = g.regions.filter((r) => shoreOf(r) === 2).map((r) => WEATHER.zones[zoneOfRegion(g, r.id)].key);
    expect(far.filter((k) => k === 'caribbean' || k === 'namerica' || k === 'samerica' || k === 'atlantic')).toEqual([]);
  });

  it('the north still has its winter: Harbin and Sapporo snow in January, Manila and Guam never', () => {
    const g = wide();
    g.turn = 5; // January 1940
    expect(groundWeather(g, g.regions[at(g, 'Harbin')])).toBe('snow');
    expect(groundWeather(g, g.regions[at(g, 'Sapporo')])).toBe('snow');
    expect(groundWeather(g, g.regions[at(g, 'Manila')])).not.toBe('snow');
    expect(groundWeather(g, g.regions[at(g, 'Guam')])).not.toBe('snow');
  });

  it('a province keeps its zone whoever takes it', () => {
    const g = wide();
    // The same map with every far province in Japan's hands since the first day (a new regions list is read afresh).
    const taken = { ...g, regions: g.regions.map((r) => (shoreOf(r) === 2 ? { ...r, owner: 'JAP', ctrl: 'JAP', first: 'JAP' } : r)) } as Game;
    const moved = g.regions.filter((r) => shoreOf(r) === 2 && zoneOfRegion(taken, r.id) !== zoneOfRegion(g, r.id));
    expect(moved.map((r) => r.name)).toEqual([]);
  });

  it('Europe and the Americas keep their zones on the whole-world map', () => {
    const g = wide();
    const old = (r: Game['regions'][number]): number => {
      const who = r.first ?? r.owner, world = beyondEurope(r);
      const within = (v: number, b?: [number | null, number | null]): boolean => !b || ((b[0] === null || v >= b[0]) && (b[1] === null || v <= b[1]));
      const c = WEATHER.lands.find((l) => !l.far && l.world === world && l.nats!.includes(who) && within(r.x, l.x) && within(r.y, l.y));
      return c ? WEATHER.zones.findIndex((z) => z.key === c.zone) : -1;
    };
    const near = g.regions.filter((r) => shoreOf(r) < 2);
    expect(near.filter((r) => zoneOfRegion(g, r.id) !== old(r)).map((r) => r.name)).toEqual([]);
  });

  it("the sky's rows name the far side's zones on this map", () => {
    const g = wide(5, 'JAP');
    setWeather(g, true);
    expect(skyView(g, 'JAP')!.rows.map((r) => WEATHER.zones[r.zone].key)).toContain('sjapan');
  });
});
