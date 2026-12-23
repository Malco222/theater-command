// Where nobody can inherit, nothing is signed (the campaign playtest's find, 22 December 2026).
//
// An event that shares a country out (diplomacy.ts `fire`, partition) struck off that country's army, fleets and
// aircraft before it asked whether anybody inherits. In the grand campaign terms go to whoever stands on the
// country's home ground, so with the Allies in Casablanca and nobody in France the terms fell through, month after
// month: Vichy France lived on without a soldier and without a word of news. The question is now asked first.
import { describe, expect, it } from 'vitest';
import type { Game } from '../src/campaign/types';
import { monthlyDiplomacy } from '../src/campaign/diplomacy';
import { addCorps, capitulate, createGame } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';

const APRIL_41 = 20;

/**
 * France has fallen on the first day of a grand campaign; it is April 1941 and the Allies hold Casablanca. `home`
 * also gives Vichy a corps at Marseille (as the Armistice Army rule does, which this test must not need).
 */
function vichy(home: boolean): Game {
  const g = startOpen(createGame(7, 'SWE'));
  capitulate(g, 'FRA', 'GER');
  if (home) addCorps(g, 'VIC', 'Marseille Division', 'inf', 2, 'Marseille', {});
  g.turn = APRIL_41;
  g.byName['Casablanca'].ctrl = 'UK';
  return g;
}

const army = (g: Game): string[] => g.corps.filter((c) => c.nat === 'VIC' && !c.dead).map((c) => `${c.name}, ${c.divs} at ${g.regions[c.reg].name}`);
const wings = (g: Game): number => g.airFleets.filter((f) => f.nat === 'VIC').length;
const ships = (g: Game): number => g.fleets.filter((f) => f.nat === 'VIC').length;
const news = (g: Game, from: number): string[] => g.headlines.slice(from).map((h) => h.text);

describe('a country shared out by an event is asked first whether anybody inherits', () => {
  for (const home of [false, true]) {
    it(`with the Allies in Casablanca and no foreign army on its home ground Vichy France keeps its army (${home ? 'at home and overseas' : 'overseas'})`, () => {
      const g = vichy(home);
      const before = { army: army(g), wings: wings(g), ships: ships(g) };
      expect(before.army.length).toBeGreaterThan(0);
      for (let month = 0; month < 3; month++) {
        const told = g.headlines.length;
        monthlyDiplomacy(g);
        expect(g.nations.VIC.alive).toBe(true);
        expect(g.flags['event:darlan']).toBeUndefined();
        expect({ army: army(g), wings: wings(g), ships: ships(g) }).toEqual(before);
        expect(g.byName['Algiers'].ctrl).toBe('VIC');
        expect(news(g, told).filter((t) => /Vichy|Darlan|French fleet/.test(t))).toEqual([]);
        g.turn++;
      }
    });
  }

  it('the terms still run, and are told, once somebody stands on its home ground', () => {
    const g = vichy(true);
    addCorps(g, 'GER', 'Test Corps', 'inf', 2, 'Lyon', {});
    const told = g.headlines.length;
    monthlyDiplomacy(g);
    expect(g.flags['event:darlan']).toBe(APRIL_41);
    expect(g.nations.VIC).toMatchObject({ alive: false, atWar: [] });
    expect(g.nations.VIC.fellOn).toMatchObject({ turn: APRIL_41, to: 'GER', how: 'terms' });
    expect(army(g)).toEqual([]);
    expect(g.byName['Lyon'].ctrl).toBe('GER');
    expect(g.regions.filter((r) => r.ctrl === 'VIC')).toEqual([]);
    expect(news(g, told).some((t) => /Vichy France has signed an armistice and is out of the war/.test(t))).toBe(true);
  });

  it('the terms run on the month an army comes, with the army Vichy had kept until then', () => {
    const g = vichy(true);
    const kept = army(g);
    monthlyDiplomacy(g);
    g.turn++;
    expect(army(g)).toEqual(kept);
    addCorps(g, 'GER', 'Test Corps', 'inf', 2, 'Toulouse', {});
    monthlyDiplomacy(g);
    expect(g.nations.VIC.alive).toBe(false);
    expect(g.nations.VIC.fellOn).toMatchObject({ turn: APRIL_41 + 1, to: 'GER' });
    expect(army(g)).toEqual([]);
  });
});
