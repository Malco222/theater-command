// The worst news of a campaign, told where it is seen (the campaign playtest of 26 December 2026, finds 2, 3, 4 and 7):
//   a besieged town of his that can be stormed next month was a white row about hunger;
//   the peace that gives most of his home country back was a white row under NEXT AIM;
//   the fall of his own country stood in one line of news, with no card, and took Syria along.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { STORM_RED, stormAgainst } from '../src/campaign/arrived';
import { addCorps, atWar, capitulate, capture, computeSupply, landApart, removeCorps, setWar } from '../src/campaign/game';
import { homeLost } from '../src/campaign/monthcard';
import { parleyCard } from '../src/campaign/parley';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const doors = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_HOME_FRONT; delete doors.TC_BUILD_DOOR; delete doors.TC_HOLD_ORDER; });
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const file = (name: string) => new URL(`../unreal/TheaterCommand/${name}`, import.meta.url);
const SHIP: string[] = [];
for (const m of (readFileSync(file('Source/TheaterCommand/Release2Ship.cpp'), 'utf8') as string).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const game = (): Game => loadGame(TC().save().text)!;
interface Todo { k: string; t: string; tip: string; tone?: number }
const todo = (): Todo[] => TC().view().todo;
/** Changes the game on the table and lays it out again, as a load does. */
function change(how: (g: Game) => void): Game {
  const g = game(); how(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
const start = (human: string): void => { TC().start({ human, view: 'grand', seed: 5, world: true, level: 'normal', depth: 'full', history: 3, ship: SHIP }); TC().r2Ship(SHIP); };
const clear = (g: Game, r: Region): void => { for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c); };

describe('a besieged town that can be stormed next month', () => {
  /** German corps stand round Jerusalem, with nobody of his inside or near. */
  const round = (corps: number, inside = 0): Game => {
    start('UK');
    return change((g) => {
      if (!atWar(g, 'UK', 'GER')) setWar(g, 'UK', 'GER');
      const r = g.byName.Palestine;
      clear(g, r);
      if (inside) { addCorps(g, 'UK', 'Test garrison', 'inf', inside, 'Palestine', {}); for (const c of r.units) c.town = g.turn; r.garr = r.units; r.units = []; }
      for (let i = 0; i < corps; i++) addCorps(g, 'GER', `Test host ${i}`, 'inf', 3, 'Palestine', {});
    });
  };

  it('is red, says so in its title, and names the chance', () => {
    const g = round(3), r = g.byName.Palestine, chance = stormAgainst(g, r)!;
    expect(chance).toBeGreaterThan(STORM_RED);
    const row = todo().find((x) => x.t === 'JERUSALEM CAN BE STORMED')!;
    expect([row.k, row.tone]).toEqual([`goto:${r.id}`, 2]);
    expect(row.tip).toContain(`The enemy round it can storm next month, at about ${Math.round(chance * 100)} chances in a hundred. Fresh corps inside make that harder.`);
    // (and a run of quiet months stops for it as for any siege)
    expect(quietRowClass(row).id).toBe('besieged');
  });

  it('keeps its old words while a storm would fail', () => {
    const g = round(1, 4), chance = stormAgainst(g, g.byName.Palestine)!;
    expect(chance).toBeLessThan(STORM_RED);
    const row = todo().find((x) => x.t === 'JERUSALEM IS BESIEGED')!;
    expect(row.tip).not.toContain('can storm next month');
  });

  it('nothing is read for a town that is not shut in', () => {
    start('UK');
    const g = game();
    expect(stormAgainst(g, g.byName.Palestine)).toBeNull();
  });
});

describe('the peace that gives his home country back', () => {
  const bolivia = (): void => {
    TC().load(gunzipSync(readFileSync(file('Tools/pacific_run/saves/bol-1940-02-argentina-offers-peace.json.gz'))).toString());
    TC().r2Ship(SHIP);
  };

  it('an offer that only ends the war stays as it was', () => {
    bolivia();
    const row = todo().find((x) => x.t === 'ARGENTINA OFFERS PEACE')!;
    expect(row.tone).toBeUndefined();
    expect(row.tip).not.toContain('would give you back');
    expect(parleyCard(game(), 'ARG')!.back).toBeUndefined();
  });

  it('one that brings provinces home leads the list in red, and counts them', () => {
    bolivia();
    const lost = game().regions.filter((r) => r.owner === 'BOL' && r.ctrl === 'BOL' && !r.cap && !r.overseas).slice(0, 3).map((r) => r.id);
    const g = change((s) => { for (const id of lost) { clear(s, s.regions[id]); capture(s, s.regions[id], 'ARG'); } });
    const card = parleyCard(g, 'ARG')!;
    expect([card.offer, [...card.back!].sort((a, b) => a - b)]).toEqual([true, [...lost].sort((a, b) => a - b)]);
    const first = todo()[0];
    expect([first.t, first.k, first.tone]).toEqual(['ARGENTINA OFFERS PEACE', 'page:peace', 2]);
    expect(first.tip).toMatch(/^Argentina would give you back 3 provinces, .+ and .+ among them, the day you sign\. /);
    // The press keeps the word.
    const deal = TC().page('peace').sections.flatMap((x: any) => x.rows).flatMap((x: any) => x.buttons).find((b: any) => /^parley:accept:ARG/.test(b.act));
    expect(TC().act(deal.act).ok).toBe(true);
    const after = game();
    expect(lost.map((id) => after.regions[id].ctrl)).toEqual(['BOL', 'BOL', 'BOL']);
  });
});

describe('his own country falls and he fights on from the colonies', () => {
  it('France keeps Syria as it keeps Lebanon, and loses Corsica with its home', () => {
    start('FRA');
    const g = game();
    if (!atWar(g, 'FRA', 'GER')) setWar(g, 'FRA', 'GER');
    expect(g.regions.filter((r) => landApart(g, r)).map((r) => r.name).sort()).toEqual(['Albania', 'Spanish Morocco', 'Syria']);
    const h0 = g.headlines.length;
    capitulate(g, 'FRA', 'GER');
    expect(['Syria', 'Lebanon', 'Corsica'].map((n) => g.byName[n].ctrl)).toEqual(['FRA', 'FRA', 'GER']);
    expect(g.byName.Syria.units.some((c) => c.nat === 'FRA')).toBe(true);
    const gone = homeLost(g.headlines.slice(h0), 'FRA')!;
    expect([gone.head, gone.home, gone.region]).toEqual(['France is lost', true, g.nations.FRA.capital]);
    expect(gone.line).toMatch(/^The French government sails for .+ and fights on from there\. The army at home has laid down its arms\./);
    expect(homeLost(g.headlines.slice(h0), 'UK')).toBeNull();
  });

  it('the month it happens has a card that says where he stands, and the newsreel its story', () => {
    start('NED');
    change((g) => {
      if (!atWar(g, 'NED', 'GER')) setWar(g, 'NED', 'GER');
      for (const r of g.regions) if (r.owner === 'NED' && !r.overseas) {
        clear(g, r);
        if (!r.cap) capture(g, r, 'GER');
        for (let i = 0; i < 2; i++) addCorps(g, 'GER', `Test host ${r.id} ${i}`, 'inf', 4, r.name, {});
      }
    });
    let said: any = null;
    for (let i = 0; i < 3 && !said; i++) { const e = TC().endMonth(); expect(e.fallen).toBeFalsy(); said = e.announce.find((a: any) => /IS LOST$|ARE LOST$/.test(a.title)) ? e : null; }
    const g = game(), n = g.nations.NED, card = said.announce[0];
    expect(g.flags['exile:NED']).toBeDefined();
    expect([card.nat, card.good, card.region]).toEqual(['NED', false, n.capital]);
    expect(card.kicker).toMatch(/^Your home country has fallen · /);
    expect(card.more).toMatch(/^You lead the war from .+ now\. Your government goes home in the month .+ is free again, in your hands or an ally's\.$/);
    expect(card.facts.map((f: any) => f.label)).toEqual(['Provinces still yours', 'Divisions left to you', 'In the treasury']);
    expect(card.facts[0].value).toBe(String(g.regions.filter((r) => r.ctrl === 'NED').length));
  });
});
