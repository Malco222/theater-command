// Who holds the sky over a province against a foe: the air rules' own reading (release 2; the air rules thread, 26
// November 2026 17:27Z, for the shore guns' eyes in the air outside a battle, the design director's ruling A of 17:19Z).
// skyHeld reads only what the air rules already read, skyOver and skyDenies, and writes nothing:
//   a won sky      an invader who has won the sky over a province holds it for his side alone, whatever fighters the
//                  holder has brought over it since;
//   no winner      the holder's side (the holder and its allies) holds it while the fighters that guard that ground
//                  still come up against the foe, at least AIR.sky.least of them; fewer, and nobody holds it;
//   closed sky     with weather on, nothing comes up under a closed sky, so where nobody has won it nobody holds it;
//   third power    a power at no war with the foe puts up no fighters against it, so it adds nothing.
// One rule for every side: the same reading over a British coast and a German one. The shore guns read it for their eyes
// in the air outside a battle (fleets.ts shoreSpot), and the sea scene's record for its sky (fleets.ts skyLook).
import { afterEach, describe, expect, it } from 'vitest';
import { AIR, fightersOver, skyHeld, skyOver } from '../src/campaign/air';
import { allied, atWar, createGame, setWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { WEATHER, setWeather, skyAt } from '../src/campaign/weather';
import type { AirFleet, Game } from '../src/campaign/types';

/** A grand campaign nobody plays, as it opens (seed 3: Britain, France and Canada at war with Germany; Italy at war with nobody). */
const war = (): Game => startOpen(createGame(3, null));
const at = (g: Game, name: string): number => g.regions.find((r) => r.name === name)!.id;
const group = (g: Game, name: string): AirFleet => g.airFleets.find((f) => f.name === name)!;

// A weather zone's sky set for certain in every month, for a test, and put back after (as the weather's own tests do).
const kept: [number, [number, number, number][]][] = [];
function force(key: string, sky: 'clear' | 'closed'): void {
  const i = WEATHER.zones.findIndex((z) => z.key === key);
  kept.push([i, WEATHER.zones[i].odds]);
  const row: [number, number, number] = sky === 'clear' ? [10, 0, 0] : [0, 0, 10];
  WEATHER.zones[i].odds = Array.from({ length: 12 }, () => [...row] as [number, number, number]);
}
afterEach(() => { while (kept.length) { const [i, o] = kept.pop()!; WEATHER.zones[i].odds = o; } });
/** The same war with weather on and the zone's sky forced (forced before the first look, which deals the month). */
function weathered(key: string, sky: 'clear' | 'closed'): Game {
  force(key, sky);
  const g = war();
  setWeather(g, true);
  return g;
}

describe('the air rules\' reading of who holds the sky against a foe (skyHeld)', () => {
  it('gives a sky an invader has won to his side alone, whatever fighters the holder has over it since', () => {
    const g = war();
    const kent = at(g, 'Kent'), hamburg = at(g, 'Hamburg');
    expect(g.regions[kent].ctrl).toBe('UK');
    expect(g.regions[hamburg].ctrl).toBe('GER');
    // Germany has won the sky over Kent this month; Fighter Command has since put more than enough over it again.
    g.sky[kent] = { nat: 'GER', turn: g.turn };
    group(g, 'No. 11 Group').ftr += 300;
    expect(skyOver(g, kent)).toBe('GER');
    expect(fightersOver(g, kent, 'GER')).toBeGreaterThanOrEqual(AIR.sky.least);
    // The invader's side holds it (Italy stands with Germany, at war with nobody yet); the holder's side does not.
    expect(skyHeld(g, 'GER', kent, 'UK')).toBe(true);
    expect(skyHeld(g, 'GER', kent, 'FRA')).toBe(true);
    expect(allied(g, 'ITA', 'GER')).toBe(true);
    expect(skyHeld(g, 'ITA', kent, 'UK')).toBe(true);
    for (const nat of ['UK', 'FRA', 'CAN', 'USA']) expect(skyHeld(g, nat, kent, 'GER')).toBe(false);
    // One rule for every side: a sky Britain has won over Germany's coast is Britain's side's, Germany's fighters or not.
    g.sky[hamburg] = { nat: 'UK', turn: g.turn };
    group(g, 'Jagdgeschwader 1').base = hamburg;
    expect(skyOver(g, hamburg)).toBe('UK');
    expect(fightersOver(g, hamburg, 'UK')).toBeGreaterThanOrEqual(AIR.sky.least);
    for (const nat of ['UK', 'FRA', 'CAN']) expect(skyHeld(g, nat, hamburg, 'GER')).toBe(true);
    for (const nat of ['GER', 'ITA', 'USA']) expect(skyHeld(g, nat, hamburg, 'UK')).toBe(false);
  });

  it('gives the sky to nobody where nobody has won it and fewer than the least fighters come up', () => {
    const g = war();
    const kent = at(g, 'Kent');
    // Every fighter at war with Germany kept down but forty of No. 11 Group's, based in Kent itself.
    for (const f of g.airFleets) if (atWar(g, f.nat, 'GER')) f.ftr = 0;
    group(g, 'No. 11 Group').ftr = 40;
    expect(skyOver(g, kent)).toBeNull();
    const up = fightersOver(g, kent, 'GER');
    expect(up).toBeGreaterThan(0);
    expect(up).toBeLessThan(AIR.sky.least);
    for (const nat of ['UK', 'FRA', 'CAN']) expect(skyHeld(g, nat, kent, 'GER')).toBe(false);
    for (const nat of ['GER', 'ITA']) expect(skyHeld(g, nat, kent, 'UK')).toBe(false);
  });

  it('gives the sky to the holder\'s side where nobody has won it and enough of its fighters come up against the foe', () => {
    const g = war();
    const kent = at(g, 'Kent');
    expect(skyOver(g, kent)).toBeNull();
    expect(fightersOver(g, kent, 'GER')).toBeGreaterThanOrEqual(AIR.sky.least);
    // Britain holds it, and so do her allies; Germany, the foe, does not, nor does her side, nor a power of neither side.
    for (const nat of ['UK', 'FRA', 'CAN', 'POL']) expect(skyHeld(g, nat, kent, 'GER')).toBe(true);
    for (const nat of ['GER', 'ITA']) expect(skyHeld(g, nat, kent, 'UK')).toBe(false);
    expect(skyHeld(g, 'USA', kent, 'GER')).toBe(false);
  });

  it('gives the sky to nobody under a closed sky (weather on) where nobody has won it', () => {
    // (The pin is the narrower one, as the air rules thread wrote it, 26 November 2026 17:27Z: "under a closed sky nobody
    // holds it (fightersOver is 0, weather on)", read where nobody has won the sky. skyHeld, to the letter, reads skyOver
    // first, so a sky an invader has won stays his side's under a closed sky too; this test does not pin that either way.
    // The shore guns keep their eyes in the air down under a closed sky by their own test, fleets.ts shoreSpot's `closed`.
    // Whether a won sky is anybody's under a closed sky is the air rules thread's to rule.)
    const shut = weathered('nwe', 'closed');
    const kent = at(shut, 'Kent');
    expect(skyAt(shut, kent)).toBe('closed');
    expect(skyOver(shut, kent)).toBeNull();
    expect(fightersOver(shut, kent, 'GER')).toBe(0);
    for (const nat of ['UK', 'FRA']) expect(skyHeld(shut, nat, kent, 'GER')).toBe(false);
    for (const nat of ['GER', 'ITA']) expect(skyHeld(shut, nat, kent, 'UK')).toBe(false);
    // The same war under a clear sky: Britain's side holds it.
    const open = weathered('nwe', 'clear');
    expect(skyAt(open, kent)).toBe('clear');
    expect(skyHeld(open, 'UK', kent, 'GER')).toBe(true);
    expect(skyHeld(open, 'GER', kent, 'UK')).toBe(false);
  });

  it('counts nothing from a third power at no war with the foe', () => {
    const g = war();
    const hamburg = at(g, 'Hamburg');
    // Germany holds Hamburg with none of her own fighters up there; Italy, her ally at no war with Britain, bases her
    // strongest group in Hamburg itself, ground Germany holds, where it would guard the sky if it were at war.
    for (const f of g.airFleets) if (atWar(g, f.nat, 'UK')) f.ftr = 0;
    group(g, '1ª Divisione Aerea').base = hamburg;
    expect(atWar(g, 'ITA', 'UK')).toBe(false);
    expect(fightersOver(g, hamburg, 'UK')).toBe(0);
    for (const nat of ['GER', 'ITA']) expect(skyHeld(g, nat, hamburg, 'UK')).toBe(false);
    // At war with Britain, the same group comes up, and the holder's side holds the sky against her.
    setWar(g, 'ITA', 'UK');
    expect(fightersOver(g, hamburg, 'UK')).toBeGreaterThanOrEqual(AIR.sky.least);
    for (const nat of ['GER', 'ITA']) expect(skyHeld(g, nat, hamburg, 'UK')).toBe(true);
    expect(skyHeld(g, 'UK', hamburg, 'GER')).toBe(false);
  });

  it('writes nothing: the saved game is the same before and after it is read', () => {
    const read = (g: Game): void => {
      const coasts = g.regions.filter((r) => r.seas.length > 0);
      for (const [nat, foe] of [['UK', 'GER'], ['GER', 'UK'], ['FRA', 'GER'], ['ITA', 'UK'], ['USA', 'GER']]) for (const r of coasts) skyHeld(g, nat, r.id, foe);
    };
    // A war as it opens, then with a won sky in it, then with weather on and the read the first look at this month's sky.
    const g = war();
    let before = saveGame(g);
    read(g);
    expect(saveGame(g)).toBe(before);
    g.sky[at(g, 'Kent')] = { nat: 'GER', turn: g.turn };
    before = saveGame(g);
    read(g);
    expect(saveGame(g)).toBe(before);
    const shut = weathered('nwe', 'closed');
    before = saveGame(shut);
    read(shut);
    expect(saveGame(shut)).toBe(before);
  });
});
