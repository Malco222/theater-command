// Conquerors build their ships in time (release 2; the computer opponent thread's find of 26 December 2026: in
// sixteen whole wars from 1939 to August 1945 Japan still stood at the end of seven, and the Soviet Union, which
// by the end of 1944 held all Korea with four hundred divisions, owned no troopship until its research reached
// landing craft in 1945. A country with no ship has no landing staff, and the programme of "Conquerors keep
// sailing" orders ships by that staff's note).
// src/campaign/farquay.ts (its fourth switch, g.flags.farships): `shipsAhead` and one line of `wantsTroopship`.
// The gate: off, or on without the two first switches, nothing is read and no ship is ordered; it keeps no notes.
// With the three on, a country big enough for the second rule's programme lays its troopships down, two at a time,
// while it is at war with a country it cannot march to, the enemies it can march to are all but gone from its
// landmass, those it cannot march to stand there with no more than a fifth of its own corps, and no great power
// that is not its ally stands there at peace.
// The position is a whole war from 1939 with nobody playing, in January 1944 (tests/far-quay/
// soviet-union-january-1944.save.gz): Germany and Italy beaten, the Soviet Union at war with Japan and Manchukuo,
// 132 corps in the field, seven Japanese corps beside its ground, not one troopship.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { programmeWants } from '../src/campaign/arsenal';
import { majorsOf } from '../src/campaign/diplomacy';
import { FARQUAY, farShipsFor, farShipsHelp, farShipsSet, setFarQuay, setFarSail, setFarShips, shipsAhead, wantsTroopship } from '../src/campaign/farquay';
import { addCorps, allied, atWar, createGame, setWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { sailsNow, seaBase, startOpen } from '../src/campaign/staff';
import type { Build, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./far-quay/soviet-union-january-1944.save.gz', import.meta.url))).toString();
/** That war in January 1944 with nobody playing and the two first rules on; 'ships' throws the fourth switch. */
const war = (ships: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  expect(setFarQuay(g, true)).toBe(true);
  expect(setFarSail(g, true)).toBe(true);
  if (ships) expect(setFarShips(g, true)).toBe(true);
  return g;
};
const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
const inField = (u: { dead?: boolean; kind: string; town?: number }): boolean => !u.dead && u.kind !== 'fort' && u.town === undefined;
const field = (g: Game, nat: string): number => g.corps.filter((c) => c.nat === nat && inField(c)).length;
/** Sets corps down in the field on a province. */
const land = (g: Game, nat: string, place: string, corps: number): void => {
  for (let k = 0; k < corps; k++) {
    const c = addCorps(g, nat, `far ships test ${k}`, 'inf', 1, place, {});
    c.hold = false;
    expect([c.reg, c.town], place).toEqual([at(g, place).id, undefined]);
  }
};
/** The ground in one piece with the country's capital. */
const homeOf = (g: Game, nat: string): { list: number[]; on: Uint8Array } => {
  const on = new Uint8Array(g.regions.length), list = [g.nations[nat].capital];
  on[list[0]] = 1;
  for (let i = 0; i < list.length; i++) for (const j of g.regions[list[i]].nb) if (!on[j] && g.regions[j].ctrl === nat) { on[j] = 1; list.push(j); }
  return { list, on };
};
/** The provinces on or beside the ground in one piece with that country's capital. */
const around = (g: Game, home: string): Region[] => {
  const { list, on } = homeOf(g, home), seen = new Set<number>(list);
  for (const id of list) for (const j of g.regions[id].nb) if (!on[j]) seen.add(j);
  return [...seen].map((id) => g.regions[id]);
};
/** The corps in the field of that country on or beside the ground in one piece with the capital of 'home'. */
const beside = (g: Game, nat: string, home = 'SOV'): number => around(g, home).reduce((n, r) => n + r.units.filter((u) => u.nat === nat && inField(u)).length, 0);
const tp = (id: number): Build => ({ id, what: 'ship', item: 'tp' } as Build);
const settle = (g: Game, a: string, b: string): void => { for (const [x, y] of [[a, b], [b, a]]) if (g.nations[x]) g.nations[x].atWar = g.nations[x].atWar.filter((e) => e !== y); };

describe('Conquerors build their ships in time: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line says when it waits for the switches before it', () => {
    const g = startOpen(createGame(3, null));
    expect(farShipsSet(g)).toBe(false);
    const plain = saveGame(g), quiet = farShipsHelp(g);
    expect(setFarShips(g, true)).toBe(true);
    expect(farShipsSet(g)).toBe(true);
    const alone = farShipsHelp(g);
    expect(alone).toMatch(/does nothing until "Conquerors take to the sea" and "Conquerors keep sailing" are switched on too/);
    expect(setFarQuay(g, true)).toBe(true);
    expect(farShipsHelp(g)).toBe(alone);
    expect(setFarSail(g, true)).toBe(true);
    const all = farShipsHelp(g);
    expect(new Set([quiet, alone, all]).size).toBe(3);
    expect(quiet + alone + all).not.toMatch(/—|flag|staff/);
    expect(setFarSail(g, false)).toBe(true);
    expect(setFarQuay(g, false)).toBe(true);
    expect(setFarShips(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setFarShips(old, true)).toBe(false);
  });

  it('is in the ship list, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("farships"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("farshipsrule"\), (true|false),/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("farshipsrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('farshipsrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("farships"), Out.bFarShips)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bFarShips = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().farships).toBe(false);
    const on = TC().act('farshipsrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Conquerors build their ships in time/);
    expect(TC().view().farships).toBe(true);
    expect(TC().act('farshipsrule:off').ok).toBe(true);
    expect(TC().view().farships).toBe(false);
    TC().r2Ship(['farshipsrule']);
    expect(TC().view().farships).toBe(true);
  });

  it('off, or on without the two switches before it, it orders no ship and reads nothing', () => {
    const off = war(false);
    expect([farShipsFor(off, 'SOV'), shipsAhead(off, 'SOV'), wantsTroopship(off, 'SOV')]).toEqual([false, false, false]);
    expect(programmeWants(off, 'SOV')).not.toContain('ship:tp');
    for (const [quay, sail] of [[false, false], [true, false], [false, true]]) {
      const g = loadGame(SAVE)!;
      g.human = null;
      expect(setFarQuay(g, quay)).toBe(true);
      expect(setFarSail(g, sail)).toBe(true);
      expect(setFarShips(g, true)).toBe(true);
      expect([farShipsFor(g, 'SOV'), shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')], `${quay} ${sail}`).toEqual([false, false, false]);
      expect(programmeWants(g, 'SOV'), `${quay} ${sail}`).not.toContain('ship:tp');
    }
  });

  it('keeps no notes: asked and switched off again, the campaign is to the last word what it was', () => {
    const g = war(false), plain = saveGame(g);
    expect(setFarShips(g, true)).toBe(true);
    expect(shipsAhead(g, 'SOV')).toBe(true);
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    expect(programmeWants(g, 'SOV')).toContain('ship:tp');
    expect(setFarShips(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
  });

  it('leaves the player\'s own country alone, and America and Japan, whose crossings are the Pacific\'s', () => {
    const g = war(true);
    for (const nat of FARQUAY.leave) { expect(farShipsFor(g, nat), nat).toBe(false); expect(shipsAhead(g, nat), nat).toBe(false); expect(wantsTroopship(g, nat), nat).toBe(false); }
    expect(farShipsFor(g, 'SOV')).toBe(true);
    const h = war(true);
    h.human = 'SOV';
    expect([farShipsFor(h, 'SOV'), shipsAhead(h, 'SOV'), wantsTroopship(h, 'SOV')]).toEqual([false, false, false]);
  });
});

describe('Conquerors build their ships in time: a Soviet Union with Japan alone left to beat, January 1944', () => {
  it('the position: Germany and Italy beaten, Tokyo beyond any march, seven Japanese corps beside 132, not one troopship and so no landing staff', () => {
    const g = war(false);
    expect(g.turn).toBe(53);
    expect([g.nations.GER.alive, g.nations.ITA.alive, g.nations.JAP.alive]).toEqual([false, false, true]);
    expect(g.nations.SOV.atWar.filter((e) => g.nations[e]?.alive).sort()).toEqual(['JAP', 'MAN']);
    expect([field(g, 'SOV'), beside(g, 'JAP'), beside(g, 'MAN')]).toEqual([132, 7, 0]);
    expect(g.nations.SOV.sealift).toBe(0);
    expect(g.nations.SOV.queue.some((b) => b.what === 'ship' && b.item === 'tp')).toBe(false);
    // (No ship, so its army abroad's staff names no quay, and nobody has read a month of this war as "its war by
    // land is done": the war was played with the two first rules on, and no note of theirs is in it.)
    expect([g.flags.farquay, g.flags.farsail, g.flags.farships]).toEqual([1, 1, undefined]);
    expect(g.flags['st:sails:SOV']).toBeUndefined();
    expect(g.flags['st:quayTaken:SOV']).toBeUndefined();
    expect(seaBase(g, 'SOV', 1)).toBeNull();
    // (Asked, the second rule's own reading says no this month: seven corps are more than a twentieth of 132.)
    expect(sailsNow(g, 'SOV')).toBe(false);
  });

  it('with the two first rules alone its programme orders no troopship; with this one it does', () => {
    const old = war(false), g = war(true);
    expect([wantsTroopship(old, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([false, true]);
    expect(programmeWants(old, 'SOV')).not.toContain('ship:tp');
    expect(programmeWants(g, 'SOV')).toContain('ship:tp');
    // (Everything else its programme wants is as it was.)
    expect(programmeWants(g, 'SOV').filter((k) => k !== 'ship:tp')).toEqual(programmeWants(old, 'SOV'));
  });

  it('lays them down two at a time until its ships lift six corps', () => {
    const g = war(true), n = g.nations.SOV;
    expect([FARQUAY.sail.slips, FARQUAY.sail.lift]).toEqual([2, 6]);
    n.queue.push(tp(987654));
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    n.queue.push(tp(987655));
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    n.queue.length -= 2;
    n.sealift = FARQUAY.sail.lift - 1;
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    n.queue.push(tp(987654));
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    n.queue.pop();
    n.sealift = FARQUAY.sail.lift;
    expect(wantsTroopship(g, 'SOV')).toBe(false);
  });

  it('only for an army big enough to use the ships: under eighty corps in the field it orders none', () => {
    const g = war(true);
    const mine = g.corps.filter((c) => c.nat === 'SOV' && inField(c));
    // (A lift greater than a landing's force of three, at a twentieth of its corps in the field, is eighty corps.)
    for (const c of mine.slice(80)) c.dead = true;
    expect(field(g, 'SOV')).toBe(80);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([true, true]);
    mine[79].dead = true;
    expect(field(g, 'SOV')).toBe(79);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([true, false]);
  });

  it('not while an army of an enemy it can march to stands beside its ground; a few garrisons do not count', () => {
    // (Manchukuo's capital is a march away: its corps are a war by land. Peian is Manchukuo's, beside Soviet ground and empty.)
    const few = Math.floor(FARQUAY.sail.few * field(war(true), 'SOV'));
    expect(few).toBe(6);
    const g = war(true);
    expect([at(g, 'Peian').ctrl, at(g, 'Peian').nb.some((j) => g.regions[j].ctrl === 'SOV'), atWar(g, 'SOV', 'MAN')]).toEqual(['MAN', true, true]);
    land(g, 'MAN', 'Peian', few);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([true, true]);
    land(g, 'MAN', 'Peian', 1);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([false, false]);
    expect(programmeWants(g, 'SOV')).not.toContain('ship:tp');
  });

  it('the army of the enemy across the sea may stand beside it with a fifth of its own corps and no more', () => {
    const g = war(true);
    const most = Math.floor(FARQUAY.ships.ahead * field(g, 'SOV'));
    expect([FARQUAY.ships.ahead, most]).toEqual([0.2, 26]);
    expect(at(g, 'Kirin').nb.some((j) => g.regions[j].ctrl === 'SOV')).toBe(true);
    land(g, 'JAP', 'Kirin', most - beside(g, 'JAP'));
    expect(beside(g, 'JAP')).toBe(most);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([true, true]);
    land(g, 'JAP', 'Kirin', 1);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([false, false]);
  });

  it('China, with Japan\'s army standing in China, has a war by land: no time for ships, whatever its size', () => {
    const g = war(true);
    expect([farShipsFor(g, 'CHN'), atWar(g, 'CHN', 'JAP')]).toEqual([true, true]);
    // (Twenty-four Japanese corps on or beside the ground in one piece with Chungking, before fifty of China's:
    // near half, where a fifth is the most that ships would outlast.)
    expect([field(g, 'CHN'), beside(g, 'JAP', 'CHN')]).toEqual([50, 24]);
    expect(beside(g, 'JAP', 'CHN')).toBeGreaterThan(FARQUAY.ships.ahead * field(g, 'CHN'));
    expect(shipsAhead(g, 'CHN')).toBe(false);
    // (And so at any size: with three times the corps it is still no time for ships, and nothing is ordered.)
    for (const c of g.corps.filter((u) => u.nat === 'CHN' && inField(u)).slice(0, 40)) land(g, 'CHN', g.regions[c.reg].name, 1);
    expect(field(g, 'CHN')).toBe(90);
    expect([shipsAhead(g, 'CHN'), wantsTroopship(g, 'CHN')]).toEqual([false, false]);
  });

  it('the army of a great power that is not its ally, at peace beside its ground, bars it as it bars the first rule', () => {
    // (Peace with Japan, whose corps stay where they stood, and a war with Ireland, which no march reaches.)
    const stage = (): Game => {
      const g = war(true);
      settle(g, 'SOV', 'JAP');
      setWar(g, 'SOV', 'IRL');
      expect([atWar(g, 'SOV', 'JAP'), allied(g, 'SOV', 'JAP'), majorsOf(g).includes('JAP'), atWar(g, 'SOV', 'IRL'), g.nations.IRL.alive]).toEqual([false, false, true, true, true]);
      return g;
    };
    const g = stage();
    expect(beside(g, 'JAP')).toBe(7);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([false, false]);
    const h = stage();
    for (const r of around(h, 'SOV')) for (const u of r.units) if (u.nat === 'JAP') u.dead = true;
    expect(beside(h, 'JAP')).toBe(0);
    expect([shipsAhead(h, 'SOV'), wantsTroopship(h, 'SOV')]).toEqual([true, true]);
  });

  it('with no enemy across the sea it orders none: a war it can march to is no reason for ships', () => {
    const g = war(true);
    settle(g, 'SOV', 'JAP');
    for (const u of g.corps) if (u.nat === 'JAP') u.dead = true;
    expect(g.nations.SOV.atWar.filter((e) => g.nations[e]?.alive)).toEqual(['MAN']);
    expect([shipsAhead(g, 'SOV'), wantsTroopship(g, 'SOV')]).toEqual([false, false]);
  });
});
