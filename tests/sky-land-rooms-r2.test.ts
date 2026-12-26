// The two rooms of Brian's "go" of 22 December 2026 in the 3D game's bridge (Rules/sky-land-pages.ts): THE WEATHER and
// THE OCCUPIED LAND, their orders, their three Options rows, the sky sent to the map, and the province's own card.
import { describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import { previewRaid } from '../src/campaign/turn';
import { skyOf, zoneOfRegion, zoneOfSea } from '../src/campaign/weather';
import { WXS, comesFrom } from '../src/campaign/wxstations';
import type { Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const RULES = ['weatherrule', 'wxstationsrule', 'squeezerule'];
const labels = (v: any): string[] => v.pages.map((p: any) => p.id);
const now = (): Game => { const s = TC.save(); return loadGame(typeof s === 'string' ? s : s.text ?? JSON.stringify(s))!; };
const presses = (page: any): any[] => [...page.top, ...page.sections.flatMap((s: any) => s.rows.flatMap((r: any) => r.buttons))];
/** Germany at the table with Poland in its hands. */
function occupier(): void {
  TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
  TC.r2Ship(RULES);
  const g = now();
  for (const r of g.regions) if (r.owner === 'POL') { for (const c of r.units) c.dead = true; r.units = []; r.ctrl = 'GER'; r.since = 0; }
  g.corps = g.corps.filter((c) => !c.dead);
  TC.load(saveGame(g));
}

describe('the switches', () => {
  it('ship on, each once, and each has its row in Options and in the ship list', () => {
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    const v = TC.r2Ship(RULES);
    expect([v.weatherOver, v.wxStations, v.squeezeLand]).toEqual([true, true, true]);
    expect(TC.r2Ship(RULES)).toBeNull();
    const ship = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
    const options = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', 'utf8');
    for (const id of RULES) {
      expect(ship).toContain(`TEXT("${id}"), true,`);
      expect(options).toContain(`Add(TEXT("${id}")`);
      expect(options).toContain(`Id == TEXT("${id}") ? Now.`);
      const off = TC.act(`${id}:off`);
      expect(off.ok).toBe(true);
      expect(off.note).toMatch(/ (is|are) off/);
    }
    // The stations need the weather, so its row comes first in the list.
    expect(ship.indexOf('TEXT("weatherrule")')).toBeLessThan(ship.indexOf('TEXT("wxstationsrule")'));
  });
  it('off, there are no rooms, no sky on the map and nothing on a province\'s card', () => {
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    const v = TC.view ? TC.view() : TC.act('weatherrule:off').view;
    expect(v.skies).toEqual([]);
    expect(labels(v)).not.toContain('weather');
    expect(labels(v)).not.toContain('occupied');
    const berlin = now().nations.GER.capital;
    expect(TC.province(berlin).jobs.filter((j: any) => /squeeze|ease|wxpost/.test(j.key))).toEqual([]);
  });
  it('the map\'s layer is told the sky in both places a war is laid out', () => {
    const at = (f: string, w: string): boolean => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/Campaign/${f}`, 'utf8').includes(w);
    expect(at('CampaignPlayerController.cpp', 'Map->ShowSkies(View.Skies)')).toBe(true);
    expect(at('CampaignGameMode.cpp', 'Table->ShowSkies(Now.Skies)')).toBe(true);
    // (The zones' plates come up with the pages a raid is planned on, by the ids the bridge gives those pages.)
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    for (const [page, word] of [['raids', '== TEXT("raids")'], ['plan:bomb:100', 'StartsWith(TEXT("plan:"))'], ['weather', '== TEXT("weather")']]) {
      if (page !== 'weather') expect(TC.page(page).id.startsWith(page)).toBe(true);
      expect(at('CampaignPlayerController.cpp', `Page.Id${word.startsWith('=') ? ' ' : '.'}${word}`)).toBe(true);
    }
  });
});

describe('THE WEATHER', () => {
  it('shows the sky, sets up a station where it helps, and its forecast betters', () => {
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    const v = TC.r2Ship(RULES);
    expect(labels(v)).toContain('weather');
    // Every province lies under one sky and one only.
    const under = v.skies.flatMap((z: any) => z.regions);
    expect(new Set(under).size).toBe(under.length);
    expect(v.skies.every((z: any) => z.sky >= 0 && z.sky <= 2 && z.name)).toBe(true);
    const before = TC.page('weather', -1);
    expect(before.sections[0].heading).toBe('THE SKY THIS MONTH');
    expect(before.sections[0].rows[0].meter).toBe(0);
    for (let k = 0; k < WXS.good; k++) {
      const press = presses(TC.page('weather', -1)).find((b) => b.act.startsWith('wx:build:') && b.ok);
      expect(press, 'a place for a station').toBeTruthy();
      expect(TC.act(press.act).ok).toBe(true);
    }
    TC.endMonth(); TC.endMonth();
    const after = TC.page('weather', -1);
    expect(after.sections[0].rows[0].meter).toBeGreaterThan(0);
    const mine = after.sections.find((s: any) => s.heading === 'YOUR WEATHER STATIONS');
    expect(mine.rows.length).toBeGreaterThan(0);
    const close = mine.rows[0].buttons[0].act;
    expect(TC.act(close).note).toBe('The station is packed up.');
    expect(TC.act(close).ok).toBe(false);
  });
});

describe('the raid card', () => {
  it('says what the sky over the target does to a raid, and what a forecast saves', () => {
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    TC.r2Ship(RULES);
    const g = now();
    // (London, under cloud: the month is moved on to the first one with cloud over it.)
    const london = g.regions.find((r) => r.id === g.nations.UK.capital)!;
    const zone = zoneOfRegion(g, london.id);
    while (skyOf(g, zone) !== 'cloud') g.turn++;
    g.nations.GER.atWar = [...new Set([...g.nations.GER.atWar, 'UK'])];
    TC.load(saveGame(g));
    const going = previewRaid(now(), 'bomb', london.id).picked;
    expect(going.length).toBeGreaterThan(0);
    const card = (): any => TC.page(`plan:bomb:${london.id}:${going.join('.')}`).card;
    const guess = card();
    expect(guess.why).toBe('');
    expect(guess.effect).toMatch(/^Cloud over .+: fewer bombs hit, and fewer bombers are found\.$/);
    expect(guess.effects.startsWith(guess.effect)).toBe(true);
    // Two weather ships of his in the seas that zone's weather comes from.
    const h = now();
    h.wx = h.seas.filter((x) => comesFrom(zone).includes(zoneOfSea(h, x.id))).slice(0, WXS.good).map((x) => ({ nat: 'GER', kind: 'ship', at: x.id, since: 0 }));
    TC.load(saveGame(h));
    const good = card();
    expect(good.effect).toMatch(/^Your good forecast picks the clearest days: \d+% of the bombs cloud would waste find the target\.$/);
    expect(good.effects).toContain('Cloud over');
  });
});

describe('THE OCCUPIED LAND', () => {
  it('lists each country, squeezes and eases all of it or one province, and says what it gives both ways', () => {
    occupier();
    const page = TC.page('occupied', -1);
    expect(page.sections[0].heading).toBe('POLAND');
    const all = presses(page).find((b) => b.act === 'land:take:all:POL');
    expect(all.ok).toBe(true);
    const row = page.sections[0].rows[1], first = row.buttons[0].act;
    const [gives, squeezed] = [...row.lines[0].matchAll(/([\d,]+) for the treasury/g)].map((m: any) => Number(m[1].replace(/,/g, '')));
    expect(squeezed).toBeGreaterThan(gives);
    expect(TC.act(first).ok).toBe(true);
    const taken = TC.page('occupied', -1);
    expect(taken.headline).toMatch(/You are squeezing 1 of/);
    expect(taken.sections[0].rows[1].lines[0]).toContain(`gives ${squeezed.toLocaleString('en-US')} for the treasury`);
    expect(TC.act('land:take:all:POL').note).toMatch(/More is taken from \d+ provinces of Poland/);
    expect(TC.act('land:ease:all:POL').note).toMatch(/You ease off \d+ provinces of Poland/);
    expect(TC.page('occupied', -1).headline).toMatch(/occupied provinces give you/);
  });
  it('lists every province of a small country, and says how many it leaves out of a large one', () => {
    occupier();
    const large = TC.page('occupied', -1).sections[0].rows, count = Number(large[0].title.match(/(\d+) PROVINCES/)[1]);
    expect(count).toBeGreaterThan(6);
    expect(large[0].lines[1]).toContain(`${count - (large.length - 1)} more are not listed here`);
    const g = now();
    g.regions.filter((r) => r.owner === 'POL').slice(6).forEach((r) => { r.ctrl = 'POL'; });
    TC.load(saveGame(g));
    const small = TC.page('occupied', -1).sections[0].rows;
    expect(small[0].title).toContain('6 PROVINCES');
    expect(small.length).toBe(7); // the country's own row, then all six
    expect(small[0].lines).toHaveLength(1);
  });
  it('is on a province\'s own card too', () => {
    occupier();
    const warsaw = now().byName['Warsaw'].id;
    const job = TC.province(warsaw).jobs.find((j: any) => j.key === 'squeeze');
    expect(job.ok).toBe(true);
    expect(TC.work('squeeze', warsaw).ok).toBe(true);
    expect(TC.province(warsaw).jobs.map((j: any) => j.key)).toContain('ease');
    expect(TC.work('ease', warsaw).ok).toBe(true);
  });
  it('refuses what is not his to order', () => {
    occupier();
    expect(TC.act('land:take:all:FRA').ok).toBe(false);
    expect(TC.act(`land:take:${now().nations.UK.capital}`).ok).toBe(false);
    expect(TC.act('land:take:nowhere').ok).toBe(false);
    expect(TC.act('wx:raid:ship:0:UK').ok).toBe(false);
    expect(TC.act('wx:build:blimp:3').ok).toBe(false);
  });
});
