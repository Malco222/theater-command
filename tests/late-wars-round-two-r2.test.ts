// The late wars' playtest of 26 December 2026, second round: what the game told a player at a war's end that was not so,
// and what it left out. A peace he signs once the great war is over read as a front that gives way; a country that fell
// to his own storm had no card; an ally's colonies, home again with its freed government, "fell" to it; and a reserve
// without men had no word on what money can still do for the army. Played through the 3D game's own doorway.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { atWar, capitulate, capture, removeCorps, setWar } from '../src/campaign/game';
import { liberate, standsFreed, wentHome } from '../src/campaign/liberation';
import { cededNotLost, parleyAskAll, setAfterWar } from '../src/campaign/parley';
import { poolAtStart } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import { orderRetrain } from '../src/campaign/unitcards';
import { armourHalf, armourPicks, armourWords } from '../unreal/TheaterCommand/Rules/moves-armour';

interface Card { title: string; text: string }
interface Month { announce: Card[] }
type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const load = (g: Game): void => { TC().load(saveGame(g)); };
const month = (): Month => TC().endMonth() as Month;

/** Britain's war after a month, on the chart of the whole world. */
const opened = ((): string => {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human: 'UK', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: [] });
  TC().endMonth();
  return (TC().save() as { text: string }).text;
})();
const war = (): Game => loadGame(opened) as Game;
function take(g: Game, r: Region, by: string): void {
  for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
  capture(g, r, by);
  r.since = g.turn;
}

describe('a country that falls to his own storm', () => {
  it('has its card at that month\'s end, and once', () => {
    const g = war();
    load(g);
    const h = loadGame((TC().save() as { text: string }).text) as Game;
    capitulate(h, 'GER', 'UK'); // (as his storm of Berlin does, in the middle of his month)
    load(h);
    expect(month().announce.filter((c) => c.title === 'GERMANY HAS FALLEN')).toHaveLength(1);
    expect(month().announce.filter((c) => c.title === 'GERMANY HAS FALLEN')).toHaveLength(0);
  }, 120000);
});

describe('ground given back for a peace once the great war is over', () => {
  it('is given, not lost: the province says so for the month\'s card, which counts no defeat', () => {
    const g = war();
    setWar(g, 'UK', 'TUR');
    g.turn += 5; // (a war begun after the great one ended would wait half a year)
    const from = g.regions.filter((r) => r.owner === 'TUR' && r.ctrl === 'TUR' && g.nations.TUR.capital !== r.id).slice(0, 4);
    for (const r of from) take(g, r, 'UK');
    capitulate(g, 'GER', 'UK');
    setAfterWar(g, true);
    g.turn++;
    const signed = parleyAskAll(g);
    expect(signed.ok).toBe(true);
    expect(atWar(g, 'UK', 'TUR')).toBe(false);
    const home = from.filter((r) => r.ctrl === 'TUR');
    expect(home.length).toBeGreaterThan(2);
    for (const r of home) expect(cededNotLost(g, r)).toBe(true);
    // (and ground that nobody gave is as it was)
    expect(cededNotLost(g, g.regions.find((r) => r.owner === 'FRA' && r.ctrl === 'FRA')!)).toBe(false);
  }, 60000);
});

describe('an ally freed', () => {
  it('its ground that he kept for it goes home: it did not fall', () => {
    const g = war();
    capitulate(g, 'FRA', 'GER');
    const kept = g.regions.filter((r) => r.owner === 'FRA' && r.overseas).slice(0, 3), paris = g.regions[g.nations.FRA.capital];
    for (const r of [...kept, paris]) take(g, r, 'UK');
    for (const r of kept) expect(wentHome(g, 'UK', r)).toBe(false);
    g.turn += 2; // (never in the month it fell)
    expect(liberate(g, 'FRA', 'UK')).toBe(true);
    expect(standsFreed(g, g.nations.FRA)).toBe(true);
    for (const r of kept) expect([r.ctrl, wentHome(g, 'UK', r)]).toEqual(['FRA', true]);
    // (a province an enemy takes has fallen all the same)
    take(g, kept[0], 'GER');
    expect(wentHome(g, 'UK', kept[0])).toBe(false);
  }, 60000);
});

describe('no men left, and money', () => {
  it('names the infantry that could retrain as tanks, by the rule and at the price of each corps\'s own card', () => {
    const s = war();
    s.flags.retrain = 1;
    s.nations.UK.pp = 100;
    for (const c of s.corps) if (c.nat === 'UK') { c.ap = c.apMax; c.fought = undefined as never; c.hold = undefined as never; }
    expect(armourPicks(s, false)).toEqual([]); // (with men for a new corps the page says nothing)
    const all = armourPicks(s, true);
    expect(all.length).toBeGreaterThan(0);
    expect(all.every((x) => x.c.kind === 'inf')).toBe(true);
    expect(armourWords(s)).toMatch(/^ Money can still turn infantry into tanks, which takes no men: .* could begin this month, from [\d,]+ \(MOVE THE ARMY\)\.$/);
    const [half] = armourHalf(s, true, true);
    expect(half.heading).toBe('TANKS WITHOUT NEW MEN');
    expect(half.rows[0].buttons.map((b) => [b.label, b.act])).toEqual([['RETRAIN AS TANKS', `retrain:${all[0].c.id}:arm`], ['GO THERE', `goto:region:${all[0].c.reg}`]]);
    expect(orderRetrain(s, all[0].c.id, 'arm')).toBeNull();
    s.flags.retrain = 0;
    expect(armourHalf(s, true, true)).toEqual([]);
  }, 60000);

  it('names them on the page of the reserve too, which the list\'s row opens', () => {
    const s = war();
    s.flags.retrain = 1;
    s.nations.UK.pp = 1000;
    s.flags['mps:UK'] = poolAtStart(s, 'UK'); s.flags['mp:UK'] = 0; // (the reserve is spent)
    for (const c of s.corps) if (c.nat === 'UK') { c.ap = c.apMax; c.fought = undefined as never; c.hold = undefined as never; }
    const heads = (): string[] => { TC().load(saveGame(s)); return (TC().page('men') as { sections: { heading: string }[] }).sections.map((x) => x.heading); };
    expect(armourPicks(s, true).length).toBeGreaterThan(0);
    expect(heads()).toContain('TANKS WITHOUT NEW MEN');
    s.flags.retrain = 0;
    expect(heads()).not.toContain('TANKS WITHOUT NEW MEN');
  }, 60000);
});
