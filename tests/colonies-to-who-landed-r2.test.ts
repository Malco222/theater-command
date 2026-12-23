// A treaty's colonies go to whoever has landed in them, and a colony gives no claim on the mother country
// (the campaign playtest's find, 22 December 2026; diplomacy.ts `fire`, partition; the grand campaign).
//
// Terms go to whoever is on the ground, and only a power on the country's HOME ground could inherit. So the player's
// own landing in French North Africa, once two German divisions had entered the Auvergne, handed Germany Casablanca,
// Oran, Algiers and Syria without a German soldier there: the treaty read a claim from the mother country alone. Now
// a share's colonies go to the taker the treaty names who has landed in the colonies; he inherits nothing at home.
//
// The other side of the same rule (the campaign revamp, the same day): Syria is a mandate the map leaves unmarked
// where Lebanon beside it is marked overseas, so a British corps in Syria counted as an army on French home ground,
// and with a hold on Casablanca Britain inherited all Vichy France, Lyon and Marseille with it. Ground of the
// country's own beside its colonies is now read with them: on the whole map that is Syria.
import { describe, expect, it } from 'vitest';
import type { Game } from '../src/campaign/types';
import { monthlyDiplomacy } from '../src/campaign/diplomacy';
import { addCorps, capitulate, createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';

const APRIL_41 = 20;
const MOROCCO = ['Casablanca', 'Fez', 'Marrakech', 'Colomb-Bechar', 'Oran'];
const ALGERIA_AND_LEVANT = ['Algiers', 'Constantine', 'Laghouat', 'Biskra', 'Ouargla', 'Syria', 'Lebanon', 'Damascus', 'Palmyra', 'Deir ez-Zor'];
const SOUTH = ['Lyon', 'Auvergne', 'Limousin', 'Toulouse', 'Languedoc', 'Marseille'];
const TUNISIA = ['Tunis', 'Sfax', 'Mareth'];
const SOUTH_EAST = ['Riviera', 'Savoy', 'Corsica'];

/** France has fallen on the first day; it is April 1941 and Vichy France stands, at war with nobody. */
function vichy(open = true): Game {
  const g = open ? startOpen(createGame(7, 'SWE')) : createGame(7, 'SWE');
  capitulate(g, 'FRA', 'GER');
  g.turn = APRIL_41;
  return g;
}
const land = (g: Game, nat: string, where: string): void => { addCorps(g, nat, 'Test Corps', 'inf', 2, where, {}); g.byName[where].ctrl = nat; };
const hands = (g: Game, names: string[]): string[] => [...new Set(names.map((nm) => g.byName[nm].ctrl))].sort();
const count = (g: Game, nat: string): number => [...MOROCCO, ...ALGERIA_AND_LEVANT, ...SOUTH, ...TUNISIA, ...SOUTH_EAST].filter((nm) => g.byName[nm].ctrl === nat).length;
const army = (g: Game): number => g.corps.filter((c) => c.nat === 'VIC' && !c.dead).length;

describe('the colonies of a country shared out go to the named taker who has landed in them', () => {
  it('a landing in Morocco keeps North Africa and the Levant from a Germany that has only entered France', () => {
    const g = vichy();
    land(g, 'UK', 'Marrakech');
    land(g, 'GER', 'Auvergne');
    const told = g.headlines.length;
    monthlyDiplomacy(g);
    expect(g.flags['event:darlan']).toBe(APRIL_41);
    expect(g.nations.VIC).toMatchObject({ alive: false, atWar: [] });
    // Germany stood on the home ground: it is the heir, and the mother country and Tunisia are its own.
    expect(g.nations.VIC.fellOn).toMatchObject({ to: 'GER', how: 'terms' });
    expect(hands(g, [...SOUTH, ...SOUTH_EAST, ...TUNISIA])).toEqual(['GER']);
    // Britain stood in the colonies: the shares that name it are its own, Syria with them, and nothing at home.
    expect(hands(g, [...MOROCCO, ...ALGERIA_AND_LEVANT])).toEqual(['UK']);
    expect([count(g, 'UK'), count(g, 'GER')]).toEqual([15, 12]);
    const news = g.headlines.slice(told).map((h) => h.text).join(' ');
    expect(news).toContain('Germany takes over what is left of the country.');
    // (The news counts what changed hands by the terms: Marrakech was Britain's already.)
    expect(news).toContain('The United Kingdom takes 14 of its provinces.');
  });

  it('of two who have landed, each share goes to the one it names first', () => {
    const g = vichy();
    setWar(g, 'USA', 'GER');
    land(g, 'USA', 'Marrakech');
    land(g, 'UK', 'Constantine');
    land(g, 'GER', 'Auvergne');
    monthlyDiplomacy(g);
    expect(g.nations.VIC.alive).toBe(false);
    expect(hands(g, MOROCCO)).toEqual(['USA']);
    expect(hands(g, ALGERIA_AND_LEVANT)).toEqual(['UK']);
    expect(hands(g, SOUTH)).toEqual(['GER']);
  });

  it('a landing gives nothing at home: Germans in Tunis, the British in Marseille', () => {
    const g = vichy();
    land(g, 'GER', 'Tunis');
    land(g, 'UK', 'Marseille');
    g.byName['Casablanca'].ctrl = 'UK';
    monthlyDiplomacy(g);
    expect(g.nations.VIC.fellOn).toMatchObject({ to: 'UK', how: 'terms' });
    // The shares that name Germany: their colonies are its own, the home ground in them is the heir's.
    expect(hands(g, TUNISIA)).toEqual(['GER']);
    expect(hands(g, [...SOUTH, ...SOUTH_EAST])).toEqual(['UK']);
    expect(hands(g, [...MOROCCO, ...ALGERIA_AND_LEVANT])).toEqual(['UK']);
  });

  it('a taker the treaty does not name inherits no colony by landing', () => {
    const g = vichy();
    setWar(g, 'CAN', 'GER');
    land(g, 'CAN', 'Casablanca');
    land(g, 'GER', 'Auvergne');
    monthlyDiplomacy(g);
    expect(g.nations.VIC.alive).toBe(false);
    // (Canada keeps the ground its army stands on, as any army does; the rest goes with the heir, as it did.)
    expect(g.byName['Casablanca'].ctrl).toBe('CAN');
    expect(hands(g, ['Fez', 'Oran', 'Algiers', 'Syria'])).toEqual(['GER']);
  });
});

describe('a colony gives no claim on the mother country, Syria with the rest', () => {
  it('the British in Syria and in Casablanca, and nobody in France: nothing is signed', () => {
    const g = vichy();
    land(g, 'UK', 'Syria');
    g.byName['Casablanca'].ctrl = 'UK';
    const before = army(g);
    expect(before).toBeGreaterThan(0);
    for (let month = 0; month < 3; month++) {
      monthlyDiplomacy(g);
      expect(g.nations.VIC.alive).toBe(true);
      expect(g.flags['event:darlan']).toBeUndefined();
      expect(army(g)).toBe(before);
      expect(hands(g, [...SOUTH, ...SOUTH_EAST, 'Algiers', 'Damascus'])).toEqual(['VIC']);
      g.turn++;
    }
  });

  it('a landing in Syria is a landing in the colonies once somebody stands in France', () => {
    const g = vichy();
    land(g, 'UK', 'Syria');
    g.byName['Casablanca'].ctrl = 'UK';
    land(g, 'GER', 'Lyon');
    monthlyDiplomacy(g);
    expect(g.nations.VIC.fellOn).toMatchObject({ to: 'GER', how: 'terms' });
    expect(hands(g, [...MOROCCO, ...ALGERIA_AND_LEVANT])).toEqual(['UK']);
    expect(hands(g, [...SOUTH, ...SOUTH_EAST, ...TUNISIA])).toEqual(['GER']);
  });

  it('on the whole map only Syria is ground of a country beside its own colonies that the map leaves unmarked', () => {
    const g = vichy();
    const found = g.regions.filter((r) => !r.overseas && r.nb.some((j) => g.regions[j].owner === r.owner && !!g.regions[j].overseas)).map((r) => `${r.owner}:${r.name}`);
    expect(found).toEqual(['VIC:Syria']);
  });
});

describe('the scripted campaigns are as they were', () => {
  it('terms go as history wrote them, to the first of each share that is in the war, landed or not', () => {
    const g = vichy(false);
    expect(g.flags.open).not.toBe(1);
    expect(g.nations.VIC.alive).toBe(true);
    g.byName['Casablanca'].ctrl = 'UK';
    monthlyDiplomacy(g);
    expect(g.nations.VIC.alive).toBe(false);
    expect(hands(g, [...MOROCCO, ...ALGERIA_AND_LEVANT])).toEqual(['UK']);
    expect(hands(g, [...SOUTH, 'Tunis'])).toEqual(['GER']);
  });
});
