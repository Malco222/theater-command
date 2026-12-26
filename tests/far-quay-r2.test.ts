// Conquerors take to the sea (release 2; the computer opponent thread's find of 26 December 2026: in a World
// Domination war played on with every seat a computer's, a Soviet Union with 494 divisions and every harbour from
// Brest to Shanghai and Douala stood at 60 in a hundred of the world for years with one troopship).
// src/campaign/farquay.ts, staff.ts abroad, one line in arsenal.ts programmeWants, behind g.flags.farquay. The gate:
// off, nothing is named and nothing ordered. On, a computer country whose war by land is done names a harbour it
// conquered on its own landmass and orders the ships its landing force needs; an enemy army still to be fought by
// land, the player's own country, and America and Japan (the Pacific's crossings) keep the old reading.
// The position is that war in March 1949 (tests/far-quay/soviet-union-march-1949.save.gz, nobody playing).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { skyDenies } from '../src/campaign/air';
import { programmeWants } from '../src/campaign/arsenal';
import { FARQUAY, farQuayFor, farQuayHelp, farQuayOn, setFarQuay, wantsTroopship } from '../src/campaign/farquay';
import { addCorps, allied, atWar, createGame } from '../src/campaign/game';
import { NAVY, landingRisk, seaPathTo, seaSearch } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { OPEN, seaBase, seaFoe, startOpen } from '../src/campaign/staff';
import type { Build, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./far-quay/soviet-union-march-1949.save.gz', import.meta.url))).toString();
/** That war in March 1949 with nobody playing; 'on' throws the switch. */
const late = (on: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  if (on) expect(setFarQuay(g, true)).toBe(true);
  return g;
};
const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
/** True where ground the country holds joins this province to soil of its own country. */
const joinsHome = (g: Game, nat: string, from: Region): boolean => {
  const seen = new Set<number>([from.id]), todo = [from];
  for (let r = todo.pop(); r; r = todo.pop()) {
    if (r.owner === nat && !r.overseas) return true;
    for (const j of r.nb) { const n = g.regions[j]; if (n.ctrl === nat && !seen.has(j)) { seen.add(j); todo.push(n); } }
  }
  return false;
};
const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('st:quayTaken:'));

describe('Conquerors take to the sea: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line changes with it', () => {
    const g = startOpen(createGame(3, null));
    expect(farQuayOn(g)).toBe(false);
    const plain = saveGame(g), quiet = farQuayHelp(g);
    expect(setFarQuay(g, true)).toBe(true);
    expect(farQuayOn(g)).toBe(true);
    expect(farQuayHelp(g)).not.toBe(quiet);
    expect(farQuayHelp(g) + quiet).not.toMatch(/—|flag|staff/);
    expect(setFarQuay(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setFarQuay(old, true)).toBe(false);
  });

  it('is in the ship list switched on by the coordinator\'s choice of 26 December (Brian\'s to drop), on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("farquay"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("farquayrule"\), true,/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("farquayrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('farquayrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("farquay"), Out.bFarQuay)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bFarQuay = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().farquay).toBe(false);
    expect(TC().act('farquayrule:on').ok).toBe(true);
    expect(TC().view().farquay).toBe(true);
    expect(TC().act('farquayrule:off').ok).toBe(true);
    expect(TC().view().farquay).toBe(false);
    TC().r2Ship(['farquayrule']);
    expect(TC().view().farquay).toBe(true);
  });
});

describe('Conquerors take to the sea: a Soviet Union that has won its continent', () => {
  it('without it names no crossing for its army abroad and orders no troopship, with one ship for a force of three', () => {
    const g = late(false);
    expect(g.nations.SOV.sealift).toBe(1);
    expect(seaBase(g, 'SOV', 1)).toBeNull();
    expect(marks(g)).toEqual([]);
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    expect(programmeWants(g, 'SOV')).not.toContain('ship:tp');
  });

  it('with it names a harbour it conquered on its own landmass, an enemy across the sea, and orders the ship', () => {
    const g = late(true);
    const quay = seaBase(g, 'SOV', 1)!, sea = seaFoe(g, 'SOV', 1)!;
    expect(quay).toBeTruthy();
    expect([!!quay.port, quay.ctrl, quay.owner === 'SOV']).toEqual([true, 'SOV', false]);
    expect(joinsHome(g, 'SOV', quay)).toBe(true);
    expect(atWar(g, 'SOV', sea.foe)).toBe(true);
    expect(marks(g)).toEqual(['st:quayTaken:SOV']);
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    expect(programmeWants(g, 'SOV')).toContain('ship:tp');
  });

  it('names such a harbour only where a crossing from it could reach a beach of the enemy today at the staff\'s own risk', () => {
    const g = late(true);
    const quay = seaBase(g, 'SOV', 1)!, foe = seaFoe(g, 'SOV', 1)!.foe;
    const from = seaSearch(g, 'SOV', quay, { max: NAVY.landing.range });
    const sails = g.regions.filter((r) => r.ctrl === foe && r.port && !skyDenies(g, 'SOV', r.id)).filter((r) => { const path = seaPathTo(from, r); return !!path && landingRisk(g, 'SOV', path, r) <= OPEN.descent.risk; });
    expect(sails.length).toBeGreaterThan(0);
    // (No crossing passes a risk below nothing: then no conquered harbour is a quay, nobody gathers, no ship is ordered.)
    const risk = OPEN.descent.risk;
    try {
      OPEN.descent.risk = -1;
      const h = late(true);
      expect(seaBase(h, 'SOV', 1)).toBeNull();
      expect(marks(h)).toEqual([]);
      expect(programmeWants(h, 'SOV')).not.toContain('ship:tp');
    } finally { OPEN.descent.risk = risk; }
  });

  it('orders one ship at a time, up to the landing force, then another only when every ship sailed month after month', () => {
    const g = late(true), n = g.nations.SOV;
    seaBase(g, 'SOV', 1);
    n.queue.push({ id: 987654, what: 'ship', item: 'tp' } as Build);
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    n.queue.pop();
    n.sealift = 3;
    for (let k = 1; k <= FARQUAY.busy; k++) delete g.flags[`lift:SOV:${g.turn - k}`];
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    for (let k = 1; k <= FARQUAY.busy; k++) g.flags[`lift:SOV:${g.turn - k}`] = 3;
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    g.flags[`lift:SOV:${g.turn - FARQUAY.busy}`] = 2;
    expect(wantsTroopship(g, 'SOV')).toBe(false);
  });

  it('an enemy army still to be fought by land, on its ground or beside it, keeps the old reading', () => {
    // (A conquered province of its landmass with nobody on it: a corps set down among enemy troops would join a town's garrison.)
    const bare = late(true).regions.find((r) => r.ctrl === 'SOV' && r.owner !== 'SOV' && !r.units.length && r.nb.length > 0 && joinsHome(late(false), 'SOV', r))!.name;
    for (const [nat, place] of [['USA', bare], ['UK', 'Hong Kong']] as const) {
      const g = late(true);
      expect(atWar(g, 'SOV', nat), nat).toBe(true);
      if (place === 'Hong Kong') expect([at(g, place).ctrl === 'SOV', at(g, place).nb.some((j) => g.regions[j].ctrl === 'SOV')], place).toEqual([false, true]);
      const c = addCorps(g, nat, 'far quay test', 'inf', 1, place, {});
      c.hold = false;
      expect([c.reg, c.town], place).toEqual([at(g, place).id, undefined]);
      expect(seaBase(g, 'SOV', 1), place).toBeNull();
      expect(marks(g), place).toEqual([]);
      expect(programmeWants(g, 'SOV'), place).not.toContain('ship:tp');
    }
  });

  it('and so does the army of a great power that is not its ally, at peace beside its ground', () => {
    // (Peace with America, set by hand: its army is no enemy's now, and America is no ally.)
    const settle = (g: Game, a: string, b: string): void => { for (const [x, y] of [[a, b], [b, a]]) if (g.nations[x]) g.nations[x].atWar = g.nations[x].atWar.filter((e) => e !== y); };
    const peace = (): Game => { const g = late(true); settle(g, 'SOV', 'USA'); return g; };
    const calm = peace();
    expect([atWar(calm, 'SOV', 'USA'), allied(calm, 'SOV', 'USA')]).toEqual([false, false]);
    expect(seaBase(calm, 'SOV', 1)).toBeTruthy();
    const g = peace();
    addCorps(g, 'USA', 'far quay test', 'inf', 1, 'Hong Kong', {}).hold = false;
    expect(seaBase(g, 'SOV', 1)).toBeNull();
    expect(marks(g)).toEqual([]);
    // (A small country's army beside it is nobody's rival: Portugal at peace keeps nothing asleep.)
    const h = peace();
    settle(h, 'SOV', 'POR');
    const small = h.regions.find((r) => r.ctrl === 'POR' && !r.units.length && r.nb.some((j) => h.regions[j].ctrl === 'SOV' && joinsHome(h, 'SOV', h.regions[j])));
    if (small) {
      addCorps(h, 'POR', 'far quay test', 'inf', 1, small.id, {}).hold = false;
      expect(seaBase(h, 'SOV', 1)).toBeTruthy();
    }
  });

  it('leaves the player\'s own country alone, and America and Japan, whose crossings are the Pacific\'s', () => {
    expect(FARQUAY.leave).toEqual(['USA', 'JAP']);
    const g = late(true);
    for (const nat of FARQUAY.leave) expect(farQuayFor(g, nat), nat).toBe(false);
    expect(farQuayFor(g, 'SOV')).toBe(true);
    g.human = 'SOV';
    expect(farQuayFor(g, 'SOV')).toBe(false);
    expect(seaBase(g, 'SOV', 1)).toBeNull();
    expect(wantsTroopship(g, 'SOV')).toBe(false);
  });

  it('switched off again, the quay it named goes with it', () => {
    const g = late(true);
    expect(seaBase(g, 'SOV', 1)).toBeTruthy();
    expect(setFarQuay(g, false)).toBe(true);
    expect(marks(g)).toEqual([]);
    expect(g.flags['st:quay:SOV:o']).toBeUndefined();
    expect(seaBase(g, 'SOV', 1)).toBeNull();
    expect(programmeWants(g, 'SOV')).not.toContain('ship:tp');
  });
});
