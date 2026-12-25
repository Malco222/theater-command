// His own cities overseas, threatened by land (the Pacific playtest by hand of 25 December 2026, mend 3;
// src/campaign/troubleabroad.ts cityThreats).
//
// America's chair, Japan ashore at Lingayen since January 1941 with eight corps beside Manila: for two months no row of
// the chief's list said so, in six wars of six, and the list led with an objective in France. The home alarms leave
// out ground overseas (danger.ts homeAlarms) and Manila is no goal's town (troubleabroad.ts goalThreats). Now a city
// of his own overseas that an enemy army he can see besieges, stands beside or can reach in two marches has the row
// the goals' towns have, read the same way; one a goal names is not said twice.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { cityThreats, goalThreats } from '../src/campaign/troubleabroad';
import { addCorps, atWar, createGame, setWar } from '../src/campaign/game';
import { quietRowClass } from '../src/campaign/quiet';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as Record<string, unknown>).TC as { load(text: string): unknown; view(): { todo: Todo[] } };
const at = (g: Game, name: string): Region => g.byName[name];
const clear = (g: Game, r: Region): void => { const gone = new Set([...r.units, ...(r.garr ?? [])]); for (const c of gone) c.dead = true; g.corps = g.corps.filter((c) => !gone.has(c)); r.units = []; r.garr = []; };
function put(g: Game, nat: string, name: string, divs: number, where: Region): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, g.nations[nat].capital, {}), from = g.regions[c.reg];
  from.units.splice(from.units.indexOf(c), 1);
  c.reg = where.id; where.units.push(c); g.supplyDirty = true;
  return c;
}
/** A country's own month on the whole world, at war with these. */
function seat(nat: string, foes: string[]): Game {
  const g = startOpen(createGame(7, nat));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  for (const e of foes) if (!atWar(g, nat, e)) setWar(g, nat, e);
  return g;
}
/** America at war with Japan, a Japanese army standing in a province of Luzon it has taken. */
function luzon(where: string, divs = 4): Game {
  const g = seat('USA', ['JAP']), r = at(g, where);
  clear(g, r); r.ctrl = 'JAP'; r.since = g.turn;
  put(g, 'JAP', '14th Army (test)', divs, r);
  return g;
}
const list = (g: Game): Todo[] => { TC.load(saveGame(g)); return TC.view().todo; };
const row = (rows: Todo[], what: RegExp): Todo | undefined => rows.find((r) => what.test(r.t));
const THREAT = /(IS|ARE) THREATENED$|IS UNDER SIEGE$/;
const all = (g: Game): Uint8Array => new Uint8Array(g.regions.length).fill(2);

describe('the ground: nine cities in the world are a country\'s own overseas', () => {
  it("Britain's seven and America's two, and one of them a goal names already", () => {
    const g = startOpen(createGame(7, null));
    const own = (nat: string): string[] => g.regions.filter((r) => r.owner === nat && r.overseas && r.terrain === 'urban').map((r) => r.name);
    expect(own('USA')).toEqual(['Honolulu', 'Manila']);
    expect(own('UK')).toEqual(['Alexandria', 'Cairo', 'Malta', 'Singapore', 'Delhi', 'Bombay', 'Calcutta']);
    expect(g.regions.filter((r) => r.overseas && r.terrain === 'urban')).toHaveLength(9);
  });
});

describe('Manila with a Japanese army beside it', () => {
  it('amber, named, with who and where, why it matters, who is in it and what help can come', () => {
    const g = luzon('Lingayen'), x = row(list(g), THREAT)!;
    expect(x).toMatchObject({ k: `goto:${at(g, 'Manila').id}`, t: 'MANILA IS THREATENED', tone: 1 });
    expect(x.tip).toMatch(/^A Japanese (army of 4 corps|corps)[^.]* stands? at Lingayen, beside Manila, and can attack it next month\. Manila is one of your own cities overseas\. You have (one corps|\d+ corps|no corps) in it\./);
    expect(x.tip).toMatch(/(Nearest (other )?help: .+|No (other )?army of yours can come by road or rail)\.$/);
    // The quiet months stop for it as for a goal's town.
    expect(quietRowClass(x).id).toBe('goal-town');
  });

  it('only what his own side sees', () => {
    const g = luzon('Lingayen');
    expect(cityThreats(g, 'USA', all(g)).map((t) => [g.regions[t.region].name, t.how, t.by, g.regions[t.from].name, t.goal])).toEqual([['Manila', 'beside', expect.any(String), 'Lingayen', '']]);
    expect(cityThreats(g, 'USA', new Uint8Array(g.regions.length))).toEqual([]);
  });

  it('at peace, or with nobody near, there is no row', () => {
    const peace = seat('USA', []);
    expect(cityThreats(peace, 'USA', all(peace))).toEqual([]);
    const war = seat('USA', ['JAP']);
    expect(cityThreats(war, 'USA', all(war))).toEqual([]);
    expect(row(list(war), THREAT)).toBeUndefined();
  });

  it('besieged under his own flag: the sieges\' own row, red, saying whose city it is, and no second row', () => {
    const g = luzon('Lingayen'), manila = at(g, 'Manila');
    const own = manila.units.filter((c) => c.nat === 'USA');
    expect(own.length).toBeGreaterThan(0);
    for (const c of own) { manila.units.splice(manila.units.indexOf(c), 1); (manila.garr ??= []).push(c); c.town = g.turn; }
    put(g, 'JAP', '16th Division (test)', 3, manila);
    const rows = list(g), x = row(rows, /^MANILA IS BESIEGED$/)!;
    expect(x.tone).toBe(2);
    expect(x.tip).toContain('Manila is one of your own cities overseas.');
    expect(row(rows, THREAT)).toBeUndefined();
    expect(cityThreats(g, 'USA', all(g))[0]).toMatchObject({ how: 'siege', mine: true });
  });
});

describe('what it leaves to the other readings', () => {
  it("a city one of his goals names is the goals' row and is not said twice: Cairo", () => {
    const g = seat('UK', ['GER', 'ITA']), r = at(g, 'El Alamein');
    clear(g, r); r.ctrl = 'ITA'; r.since = g.turn;
    put(g, 'ITA', '10th Army (test)', 4, r);
    expect(goalThreats(g, 'UK', all(g)).map((t) => g.regions[t.region].name)).toContain('Cairo');
    expect(cityThreats(g, 'UK', all(g)).map((t) => g.regions[t.region].name)).not.toContain('Cairo');
    // (Alexandria, beside El Alamein too and no goal's town, is the cities' own.)
    const both = [...goalThreats(g, 'UK', all(g)), ...cityThreats(g, 'UK', all(g))].map((t) => g.regions[t.region].name);
    expect(new Set(both).size).toBe(both.length);
  });

  it('a goal town and a city together share the one row, the goal\'s town first', () => {
    const g = seat('UK', ['GER', 'ITA']), r = at(g, 'El Alamein');
    clear(g, r); r.ctrl = 'ITA'; r.since = g.turn;
    put(g, 'ITA', '10th Army (test)', 4, r);
    const cities = cityThreats(g, 'UK', all(g)).map((t) => g.regions[t.region].name);
    const x = row(list(g), THREAT)!;
    if (cities.length) {
      expect(x.t).toBe(`${1 + cities.length} TOWNS OF YOURS ARE THREATENED`);
      expect(x.tip).toContain('Cairo is a town your short campaign, Alone, asks for.');
      expect(x.tip).toContain(`The enemy threatens ${cities[0]}`);
    } else expect(x.t).toBe('CAIRO IS THREATENED');
  });

  it('ground he has conquered, and his home ground, are not in it', () => {
    const g = luzon('Lingayen');
    // (A Japanese player: Manila taken is America's city still, and Japan owns no city overseas.)
    at(g, 'Manila').ctrl = 'JAP';
    expect(cityThreats(g, 'JAP', all(g))).toEqual([]);
    expect(cityThreats(g, 'USA', all(g))).toEqual([]);
  });
});
