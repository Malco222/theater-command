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
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { cityThreats, goalThreatWords, goalThreats, seaHelpWords } from '../src/campaign/troubleabroad';
import { addCorps, allied, atWar, createGame, setWar } from '../src/campaign/game';
import { closedTo, fleetReach, liftLeft, surfaceShips, useLift, whyNotShip } from '../src/campaign/navy';
import { seaWhat } from '../src/campaign/sea-words';
import { quietRowClass } from '../src/campaign/quiet';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as Record<string, unknown>).TC as { load(text: string): unknown; view(): { todo: Todo[] } };
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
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
  // (Red and first since the newcomer's night of 26 December 2026, where the enemy has an even chance or better to take it next month.)
  it('red where it would probably fall, named, with who and where, why it matters, who is in it and what help can come', () => {
    const g = luzon('Lingayen'), x = row(list(g), THREAT)!;
    expect(x).toMatchObject({ k: `goto:${at(g, 'Manila').id}`, t: 'MANILA IS THREATENED', tone: 2 });
    expect(x.tip).toMatch(/^A Japanese (army of 4 corps|corps)[^.]* stands? at Lingayen, beside Manila, and can attack it next month\. Manila is one of your own cities overseas\. You have (one corps|\d+ corps|no corps) in it\./);
    // (and, since 25 December 2026, where none can come by road or rail within the month, what the sea allows)
    expect(x.tip).toMatch(/(Nearest (other )?help: .+|No (other )?army of yours can come by road or rail\. (By sea, your ships can bring (one corps|\d+ corps) more this month, from [^.]+|All your shipping is in use this month, so no more comes by sea|No corps of yours stands ready at a harbour[^.]*|The enemy holds [^.]+\. [^.]+))\.$/);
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
    const rows = list(g), x = row(rows, /^MANILA (IS BESIEGED|CAN BE STORMED)$/)!;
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

  it('a goal town and a city with a stronger enemy beside it: the goal\'s town here, the city in that reading\'s own row', () => {
    const g = seat('UK', ['GER', 'ITA']), r = at(g, 'El Alamein');
    clear(g, r); r.ctrl = 'ITA'; r.since = g.turn;
    // (An army with a real chance of taking them: at a few chances in a hundred the list keeps quiet, army-abroad-r2.)
    put(g, 'ITA', '10th Army (test)', 16, r);
    const cities = cityThreats(g, 'UK', all(g)).map((t) => g.regions[t.region].name);
    expect(cities).toEqual(['Alexandria']);
    const rows = list(g), x = row(rows, THREAT)!;
    // (26 December 2026, the two lines joined: with a stronger enemy beside it the city has that reading's own row, which
    // says how strong and what help can come. The goal's row then names the goal's town alone: each town is said once.)
    expect(x.t).toBe('CAIRO IS THREATENED');
    expect(x.tip).toContain('Cairo is a town your short campaign, Alone, asks for.');
    expect(x.tip).not.toContain('Alexandria');
    expect(rows.filter((r) => /ALEXANDRIA/.test(r.t)).map((r) => r.t)).toEqual(['A STRONGER ENEMY BESIDE ALEXANDRIA']);
  });

  it('ground he has conquered, and his home ground, are not in it', () => {
    const g = luzon('Lingayen');
    // (A Japanese player: Manila taken is America's city still, and Japan owns no city overseas.)
    at(g, 'Manila').ctrl = 'JAP';
    expect(cityThreats(g, 'JAP', all(g))).toEqual([]);
    expect(cityThreats(g, 'USA', all(g))).toEqual([]);
  });
});

// (The Pacific playtest of 25 December 2026, on this row: "right alarm, half the advice".)
describe('Manila, every army beside it and the way by sea', () => {
  /** Japan at Lingayen with four corps and at Bataan with two. */
  function both(): Game {
    const g = luzon('Lingayen', 3), lingayen = at(g, 'Lingayen'), bataan = at(g, 'Bataan');
    for (let i = 0; i < 3; i++) put(g, 'JAP', `16th Division ${i} (test)`, 2, lingayen);
    clear(g, bataan); bataan.ctrl = 'JAP'; bataan.since = g.turn;
    put(g, 'JAP', '48th Division (test)', 2, bataan); put(g, 'JAP', '65th Brigade (test)', 1, bataan);
    return g;
  }

  it('counts every army beside the city, the heaviest first', () => {
    const g = both(), manila = at(g, 'Manila');
    const t = cityThreats(g, 'USA', all(g))[0];
    expect([t.how, g.regions[t.from].name, t.also?.map((a) => [a.by, g.regions[a.from].name])]).toEqual(['beside', 'Lingayen', [['JAP', 'Bataan']]]);
    const words = goalThreatWords(g, 'USA', t, all(g));
    expect(words.startsWith('Beside Manila stand a Japanese army of 4 corps at Lingayen and 2 Japanese corps at Bataan: 6 corps in all. They can attack it next month. Manila is one of your own cities overseas. You have ')).toBe(true);
    // the list's row says the same
    const x = row(list(g), THREAT)!;
    expect(x.t).toBe('MANILA IS THREATENED');
    expect(x.tip.startsWith('Beside Manila stand ')).toBe(true);
    expect(x.tip).toMatch(/Japanese (army of \d+ corps|corps[^.]*) at Lingayen and (2|a) Japanese corps[^.]* (at|in) Bataan/);
    // one army beside it reads as it always did
    const one = luzon('Lingayen');
    expect(cityThreats(one, 'USA', all(one))[0].also).toBeUndefined();
    expect(goalThreatWords(one, 'USA', cityThreats(one, 'USA', all(one))[0], all(one))).toMatch(/^A Japanese corps[^.]* stands at Lingayen, beside Manila, and can attack it next month\./);
    expect(manila.ctrl).toBe('USA');
  });

  it('an army whose size is not seen is said so, and no total is given', () => {
    const g = both(), seen = all(g);
    // (Bataan only glimpsed: its army is seen, its count is not)
    seen[at(g, 'Bataan').id] = 1;
    const t = cityThreats(g, 'USA', seen)[0], words = goalThreatWords(g, 'USA', t, seen);
    if (/a Japanese army at Bataan/.test(words)) expect(words).not.toContain('corps in all');
    else expect(words).toContain('6 corps in all');
  });

  it('says how many corps his ships can still bring this month, and from where', () => {
    const g = luzon('Lingayen'), manila = at(g, 'Manila');
    const said = seaHelpWords(g, 'USA', manila);
    expect(said).toMatch(/^By sea, your ships can bring (one corps|\d+ corps) more this month, from [A-Z][^.]*\.$/);
    // it is the ship move's own answer: that many corps of his can be shipped there now
    const n = Number(/bring (\d+) corps/.exec(said)?.[1] ?? 1);
    const can = g.corps.filter((c) => !c.dead && c.nat === 'USA' && c.reg !== manila.id && whyNotShip(g, c, manila) === null);
    expect(can.length).toBeGreaterThanOrEqual(n);
    expect(n).toBeLessThanOrEqual(liftLeft(g, 'USA'));
    // and the row carries it where no army of his can come by road or rail within the month
    const x = row(list(g), THREAT)!;
    if (/No (other )?army of yours can come by road or rail\./.test(x.tip)) expect(x.tip.endsWith(said)).toBe(true);
    // with all the shipping in use
    useLift(g, 'USA', liftLeft(g, 'USA'));
    expect(seaHelpWords(g, 'USA', manila)).toBe('All your shipping is in use this month, so no more comes by sea.');
    // a country with no shipping at all is told nothing of the sea, and a town with no port neither
    g.nations.USA.sealift = 0;
    expect(seaHelpWords(g, 'USA', manila)).toBe('');
  });

  it('offers the strongest help first, and never an island harbour\'s last corps', () => {
    // (Played on 25 December 2026: the row named Guam, whose only corps stood at 5% of its strength, before San
    // Francisco's armour at 88%: "by strength, and never a harbour's last corps on an island, would be right".)
    const g = luzon('Lingayen'), manila = at(g, 'Manila');
    const ready = (name: string): Corps[] => at(g, name).units.filter((c) => !c.dead && c.nat === 'USA' && whyNotShip(g, c, manila) === null);
    // Guam's garrison and the Hawaiian Division could each be shipped, and each is its island's only corps: neither is offered.
    expect([ready('Guam').length, ready('Pearl Harbor').length, ready('San Francisco').length]).toEqual([1, 1, 1]);
    expect(seaHelpWords(g, 'USA', manila)).toBe('By sea, your ships can bring one corps more this month, from San Francisco.');
    // A second corps on Oahu frees the stronger of the two, and Oahu's is then the strongest help there is.
    const second = put(g, 'USA', 'Schofield Brigade (test)', 1, at(g, 'Pearl Harbor'));
    second.str = 0.2;
    expect(seaHelpWords(g, 'USA', manila)).toBe('By sea, your ships can bring 2 corps more this month, from Pearl Harbor or San Francisco.');
    // The order goes by the men of the strongest corps a harbour can send, not by the shortest way.
    const fourth = at(g, 'San Francisco').units.find((c) => c.nat === 'USA')!;
    fourth.divs = 4; fourth.str = 1;
    expect(seaHelpWords(g, 'USA', manila)).toBe('By sea, your ships can bring 2 corps more this month, from San Francisco or Pearl Harbor.');
    // With a second corps on Guam one of the two may go, and Guam is named last: its corps is the weakest help.
    put(g, 'USA', 'Guam Battalion (test)', 1, at(g, 'Guam')).str = 0.05;
    expect(seaHelpWords(g, 'USA', manila)).toBe('By sea, your ships can bring 2 corps more this month, from San Francisco or Pearl Harbor among others.');
  });

  it('with the enemy holding the sea off the city, says which sea and what opens it', () => {
    const g = luzon('Lingayen'), manila = at(g, 'Manila'), z = manila.seas[0];
    const f = g.fleets.find((x) => x.nat === 'JAP' && x.ships.bb > 0)!;
    f.zone = z; f.stance = 'patrol'; f.ships.bb = 12; f.ships.ca = 12; f.ships.dd = 40; f.ready = 1;
    for (const x of g.fleets) if (x.nat !== 'JAP' && x.zone === z) x.stance = 'port';
    for (const a of g.airFleets) if (a.nat === 'USA') { a.ftr = 0; a.bmr = 0; }
    expect(closedTo(g, z, 'USA')).toBe(true);
    const said = seaHelpWords(g, 'USA', manila);
    expect(said.startsWith(`The enemy holds ${seaWhat(g.seas[z].name)}, off Manila: no troops reach it by ship until that sea is opened. `)).toBe(true);
    expect(said).toMatch(/(It opens when the enemy there is less than twice as strong as your ships and aircraft over it: a fleet on patrol in it counts, and will have to fight for it|is strong enough to open it on patrol there)\.$/);
    expect(said).not.toMatch(/undefined|NaN/);
    // (Played on 25 December 2026: "a fleet on patrol in it counts" is true, and no fleet of America's reached that
    // sea from its base. Where none does, the row says what would: a fleet based at the city itself.)
    for (const x of g.fleets) if (x.nat === 'USA' && fleetReach(g, x).includes(z)) { x.ships.bb = 0; x.ships.cv = 0; x.ships.ca = 0; x.ships.dd = 0; }
    expect(g.fleets.some((x) => x.nat === 'USA' && surfaceShips(x) > 0 && fleetReach(g, x).includes(z))).toBe(false);
    expect(seaHelpWords(g, 'USA', manila)).toBe(`The enemy holds ${seaWhat(g.seas[z].name)}, off Manila: no troops reach it by ship until that sea is opened. It opens when the enemy there is less than twice as strong as your ships and aircraft over it: none of your fleets reaches it from its base, and one based at Manila would.`);
  });

  it('names an ally\'s corps next door', () => {
    const g = luzon('Lingayen'), legaspi = at(g, 'Legaspi');
    // (America in the alliance, as it is once at war beside New Zealand)
    g.nations.USA.align = 'allies'; g.nations.NZL.align = 'allies';
    expect(allied(g, 'USA', 'NZL')).toBe(true);
    put(g, 'NZL', '2nd New Zealand Division (test)', 2, legaspi);
    const t = cityThreats(g, 'USA', all(g))[0];
    expect(goalThreatWords(g, 'USA', t, all(g))).toContain(' On your side next door: a New Zealand corps at Legaspi. ');
  });
});

describe('a cut-off detachment named for its island', () => {
  it('is not said to be "on Maui on Maui"', () => {
    const src = read('../src/campaign/forgotten.ts');
    expect(src).toContain("names(x.corps).endsWith(where(r)) ? '' : ` ${where(r)}`");
  });
});
