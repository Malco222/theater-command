// Conquerors keep sailing (release 2; the computer opponent thread's find of 26 December 2026: with "Conquerors
// take to the sea" a giant sails, and then stands again. A Soviet Union with 508 divisions and 59 in a hundred of
// the world had 106 enemy harbours a crossing away at the staff's own risk, nearly all of them empty, and landed on
// none for two and a half years: two British garrisons beside its landmass kept that rule asleep, its free army
// stood nowhere near the harbours that faced Japan and Australia, and it built one troopship at a time).
// src/campaign/farquay.ts (its second switch, g.flags.farsail), staff.ts sailsNow and abroad, ai.ts crossSea and
// callToQuay. The gate: off, or on without the first switch, nothing is read and nothing noted. With both on, a
// country that rule serves reads its war by land as done while the enemy's corps on or beside its landmass are few,
// builds two troopships at once, and its army abroad's staff lands the month a force stands ready. An enemy army,
// a rival great power's army at peace, the player's own country, and America and Japan keep the old reading.
// The position is that first war in March 1949 (tests/far-quay/soviet-union-march-1949.save.gz, nobody playing).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { programmeWants } from '../src/campaign/arsenal';
import { FARQUAY, farQuayFor, farSailFor, farSailHelp, farSailSet, foesAbroad, setFarQuay, setFarSail, wantsTroopship } from '../src/campaign/farquay';
import { addCorps, allied, atWar, createGame, ensureSupply, pastStores } from '../src/campaign/game';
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
const SAVE: string = gunzipSync(readFileSync(new URL('./far-quay/soviet-union-march-1949.save.gz', import.meta.url))).toString();
/** That war in March 1949 with nobody playing and "Conquerors take to the sea" on; 'sail' throws the second switch. */
const late = (sail: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  expect(setFarQuay(g, true)).toBe(true);
  if (sail) expect(setFarSail(g, true)).toBe(true);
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
/** The ground the country holds that is joined to soil of its own country. */
const homeOf = (g: Game, nat: string): { on: Uint8Array } => {
  const on = new Uint8Array(g.regions.length);
  for (const r of g.regions) if (r.ctrl === nat && joinsHome(g, nat, r)) on[r.id] = 1;
  return { on };
};
/** Sets enemy corps down in the field on a province with nobody on it. */
const land = (g: Game, nat: string, place: string, corps: number): void => {
  for (let k = 0; k < corps; k++) {
    const c = addCorps(g, nat, `far sail test ${k}`, 'inf', 1, place, {});
    c.hold = false;
    expect([c.reg, c.town], place).toEqual([at(g, place).id, undefined]);
  }
};
const notes = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('st:sails:') || k.startsWith('st:barren:'));
const field = (g: Game, nat: string): number => g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.town === undefined).length;

describe('Conquerors keep sailing: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line says when it waits for the first switch', () => {
    const g = startOpen(createGame(3, null));
    expect(farSailSet(g)).toBe(false);
    const plain = saveGame(g), quiet = farSailHelp(g);
    expect(setFarSail(g, true)).toBe(true);
    expect(farSailSet(g)).toBe(true);
    const alone = farSailHelp(g);
    expect(alone).toMatch(/does nothing until "Conquerors take to the sea" is switched on too/);
    expect(setFarQuay(g, true)).toBe(true);
    const both = farSailHelp(g);
    expect(new Set([quiet, alone, both]).size).toBe(3);
    expect(quiet + alone + both).not.toMatch(/—|flag|staff/);
    expect(setFarQuay(g, false)).toBe(true);
    expect(setFarSail(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setFarSail(old, true)).toBe(false);
  });

  it('is in the ship list switched on for the update after Saturday 26 December\'s, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("farsail"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("farsailrule"\), true,/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("farsailrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('farsailrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("farsail"), Out.bFarSail)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bFarSail = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().farsail).toBe(false);
    expect(TC().act('farsailrule:on').ok).toBe(true);
    expect(TC().view().farsail).toBe(true);
    expect(TC().act('farsailrule:off').ok).toBe(true);
    expect(TC().view().farsail).toBe(false);
    TC().r2Ship(['farsailrule']);
    expect(TC().view().farsail).toBe(true);
  });

  it('off, or on without the first switch, reads nothing and notes nothing', () => {
    const off = late(false);
    expect(farSailFor(off, 'SOV')).toBe(false);
    expect(sailsNow(off, 'SOV')).toBe(false);
    seaBase(off, 'SOV', 1);
    expect(notes(off)).toEqual([]);
    const alone = loadGame(SAVE)!;
    alone.human = null;
    expect(setFarSail(alone, true)).toBe(true);
    expect(farSailFor(alone, 'SOV')).toBe(false);
    expect(sailsNow(alone, 'SOV')).toBe(false);
    expect(seaBase(alone, 'SOV', 1)).toBeNull();
    expect(wantsTroopship(alone, 'SOV')).toBe(false);
    expect(notes(alone)).toEqual([]);
  });

  it('switched off again, its notes go with it and the first rule reads as before', () => {
    const g = late(true), plain = late(false);
    expect(sailsNow(g, 'SOV')).toBe(true);
    g.flags['st:barren:SOV:7'] = g.turn;
    expect(notes(g).sort()).toEqual(['st:barren:SOV:7', 'st:sails:SOV']);
    expect(setFarSail(g, false)).toBe(true);
    expect(notes(g)).toEqual([]);
    expect(seaBase(g, 'SOV', 1)?.name).toBe(seaBase(plain, 'SOV', 1)?.name);
    expect(g.flags).toEqual(plain.flags);
  });
});

describe('Conquerors keep sailing: a Soviet Union that has won its continent', () => {
  it('a few enemy garrisons beside its landmass no longer keep its army at home; an enemy army does', () => {
    // (Hong Kong is British still, beside Soviet ground and within reach of its stores.)
    const few = Math.floor(FARQUAY.sail.few * field(late(true), 'SOV'));
    expect(few).toBeGreaterThanOrEqual(2);
    const old = late(false);
    expect([at(old, 'Hong Kong').ctrl === 'SOV', at(old, 'Hong Kong').nb.some((j) => old.regions[j].ctrl === 'SOV'), atWar(old, 'SOV', 'UK')]).toEqual([false, true, true]);
    land(old, 'UK', 'Hong Kong', 1);
    expect(seaBase(old, 'SOV', 1)).toBeNull();
    const g = late(true);
    land(g, 'UK', 'Hong Kong', 1);
    expect(sailsNow(g, 'SOV')).toBe(true);
    expect(seaBase(g, 'SOV', 1)).toBeTruthy();
    expect(programmeWants(g, 'SOV')).toContain('ship:tp');
    const army = late(true);
    land(army, 'UK', 'Hong Kong', few + 1);
    expect(sailsNow(army, 'SOV')).toBe(false);
    expect(seaBase(army, 'SOV', 1)).toBeNull();
    expect(programmeWants(army, 'SOV')).not.toContain('ship:tp');
  });

  it('enemy corps on a province beside it that its stores would not reach are not counted at all', () => {
    const g = late(true);
    ensureSupply(g);
    const far = g.regions.find((r) => !!r.ctrl && r.ctrl !== 'SOV' && atWar(g, 'SOV', r.ctrl) && !r.units.length && pastStores(g, 'SOV', r) && r.nb.some((j) => g.regions[j].ctrl === 'SOV' && joinsHome(g, 'SOV', g.regions[j])));
    expect(far).toBeTruthy();
    const many = Math.floor(FARQUAY.sail.few * field(g, 'SOV')) + 3;
    land(g, far!.ctrl!, far!.name, many);
    expect(sailsNow(g, 'SOV')).toBe(true);
    expect(seaBase(g, 'SOV', 1)).toBeTruthy();
    // (With the first switch alone one such corps keeps the old reading.)
    const old = late(false);
    land(old, far!.ctrl!, far!.name, 1);
    expect(seaBase(old, 'SOV', 1)).toBeNull();
  });

  it('a war by land across the sea keeps the old reading: the quay of the first rule stays, the new pace does not come', () => {
    // (Sardinia is Soviet in that war, across the sea from its landmass, with nobody on it.)
    const few = Math.floor(FARQUAY.sail.few * field(late(true), 'SOV'));
    const far = at(late(true), 'Sardinia');
    expect([far.ctrl, joinsHome(late(true), 'SOV', far), far.units.length]).toEqual(['SOV', false, 0]);
    const calm = late(true);
    expect(foesAbroad(calm, 'SOV', homeOf(calm, 'SOV'))).toBe(0);
    const g = late(true);
    land(g, 'UK', 'Sardinia', few);
    expect(foesAbroad(g, 'SOV', homeOf(g, 'SOV'))).toBe(few);
    expect(sailsNow(g, 'SOV')).toBe(true);
    const war = late(true);
    land(war, 'UK', 'Sardinia', few + 1);
    expect(sailsNow(war, 'SOV')).toBe(false);
    // (The first rule reads its own landmass only, as it did: its quay is named, and its one ship at a time ordered.)
    const old = late(false);
    land(old, 'UK', 'Sardinia', few + 1);
    expect(seaBase(war, 'SOV', 1)?.name).toBe(seaBase(old, 'SOV', 1)?.name);
    expect(seaBase(war, 'SOV', 1)).toBeTruthy();
    war.nations.SOV.queue.push({ id: 987654, what: 'ship', item: 'tp' } as Build);
    expect(wantsTroopship(war, 'SOV')).toBe(false);
  });

  it('the army of a great power that is not its ally, at peace beside its ground, still keeps it at home', () => {
    const settle = (g: Game, a: string, b: string): void => { for (const [x, y] of [[a, b], [b, a]]) if (g.nations[x]) g.nations[x].atWar = g.nations[x].atWar.filter((e) => e !== y); };
    const g = late(true);
    settle(g, 'SOV', 'USA');
    expect([atWar(g, 'SOV', 'USA'), allied(g, 'SOV', 'USA')]).toEqual([false, false]);
    expect(sailsNow(g, 'SOV')).toBe(true);
    const h = late(true);
    settle(h, 'SOV', 'USA');
    land(h, 'USA', 'Hong Kong', 1);
    expect(sailsNow(h, 'SOV')).toBe(false);
    expect(seaBase(h, 'SOV', 1)).toBeNull();
  });

  it('builds two troopships at once until its ships lift six corps, where the first rule builds one at a time up to three', () => {
    expect([FARQUAY.sail.slips, FARQUAY.sail.lift]).toEqual([2, 6]);
    const tp = (id: number): Build => ({ id, what: 'ship', item: 'tp' } as Build);
    const old = late(false), on = late(true);
    for (const g of [old, on]) { seaBase(g, 'SOV', 1); expect(g.nations.SOV.sealift).toBe(1); }
    // (The staff notes each month whether the war by land is done; the programme orders by that note.)
    expect([sailsNow(old, 'SOV'), sailsNow(on, 'SOV')]).toEqual([false, true]);
    expect([wantsTroopship(old, 'SOV'), wantsTroopship(on, 'SOV')]).toEqual([true, true]);
    old.nations.SOV.queue.push(tp(987654));
    on.nations.SOV.queue.push(tp(987654));
    expect([wantsTroopship(old, 'SOV'), wantsTroopship(on, 'SOV')]).toEqual([false, true]);
    on.nations.SOV.queue.push(tp(987655));
    expect(wantsTroopship(on, 'SOV')).toBe(false);
    on.nations.SOV.queue.pop();
    on.nations.SOV.sealift = FARQUAY.sail.lift - 1;
    expect(wantsTroopship(on, 'SOV')).toBe(false);
    on.nations.SOV.queue.pop();
    expect(wantsTroopship(on, 'SOV')).toBe(true);
    on.nations.SOV.sealift = FARQUAY.sail.lift;
    for (let k = 1; k <= FARQUAY.busy; k++) delete on.flags[`lift:SOV:${on.turn - k}`];
    expect(wantsTroopship(on, 'SOV')).toBe(false);
  });

  it('builds so only for an army big enough to use the ships: a small one keeps one ship at a time for a force of three', () => {
    expect(FARQUAY.sail.share).toBe(0.05);
    const g = late(true);
    seaBase(g, 'SOV', 1);
    expect(sailsNow(g, 'SOV')).toBe(true);
    // (Sixty corps in the field: a twentieth is three, no more than the landing force.)
    let kept = 0;
    for (const c of g.corps) if (c.nat === 'SOV' && !c.dead && c.kind !== 'fort' && c.town === undefined && ++kept > 60) c.dead = true;
    expect(field(g, 'SOV')).toBe(60);
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    g.nations.SOV.queue.push({ id: 987654, what: 'ship', item: 'tp' } as Build);
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    g.nations.SOV.queue.pop();
    g.nations.SOV.sealift = 3;
    for (let k = 1; k <= FARQUAY.busy; k++) delete g.flags[`lift:SOV:${g.turn - k}`];
    expect(wantsTroopship(g, 'SOV')).toBe(false);
  });

  it('orders by the staff\'s note of this month or the last, and not by an older one', () => {
    const g = late(true);
    seaBase(g, 'SOV', 1);
    expect(sailsNow(g, 'SOV')).toBe(true);
    expect(g.flags['st:sails:SOV']).toBe(g.turn * 2 + 1);
    g.nations.SOV.queue.push({ id: 987654, what: 'ship', item: 'tp' } as Build);
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    g.flags['st:sails:SOV'] = (g.turn - 1) * 2 + 1;
    expect(wantsTroopship(g, 'SOV')).toBe(true);
    g.flags['st:sails:SOV'] = (g.turn - 2) * 2 + 1;
    expect(wantsTroopship(g, 'SOV')).toBe(false);
    g.flags['st:sails:SOV'] = g.turn * 2;
    expect(wantsTroopship(g, 'SOV')).toBe(false);
  });

  it('leaves the player\'s own country alone, and America and Japan, whose crossings are the Pacific\'s', () => {
    const g = late(true);
    for (const nat of FARQUAY.leave) { expect(farQuayFor(g, nat), nat).toBe(false); expect(farSailFor(g, nat), nat).toBe(false); expect(sailsNow(g, nat), nat).toBe(false); }
    expect(farSailFor(g, 'SOV')).toBe(true);
    const h = late(true);
    h.human = 'SOV';
    expect(farSailFor(h, 'SOV')).toBe(false);
    expect(sailsNow(h, 'SOV')).toBe(false);
    expect(seaBase(h, 'SOV', 1)).toBeNull();
    expect(wantsTroopship(h, 'SOV')).toBe(false);
    expect(notes(h)).toEqual([]);
  });
});
