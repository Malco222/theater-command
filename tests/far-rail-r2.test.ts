// Conquerors bring up their armies (release 2; the computer opponent thread's find of 26 December 2026: with
// "Conquerors keep sailing" a giant sails on, and stands a third time at 62 to 66 in a hundred of the world. In two
// late wars 98 free corps stood a train ride from harbours that faced twenty empty harbours of Japan and none
// within eight marches of them, so those quays were never named; and where a quay was named the staff built up
// half a year, at one harbour after another, for beaches its biggest wave could never have held).
// src/campaign/farquay.ts (its third switch, g.flags.farrail), staff.ts abroad and the staging of the quay, ai.ts
// callToQuay and crossSea. The gate: off, or on without the two switches before it, nothing is read and nothing
// noted. With all three on, while a country's war by land is done: a harbour taken at home is named for corps the
// trains can bring the whole way (weighed only when no harbour with a force near it has a beach), they are sent
// for by rail, the quay gathers the biggest wave the ships carry, and a beach where even that wave would be
// hopeless is left alone by every quay for a year. A beach refused by less is waited for as before.
// The position is the first late war in March 1949 (tests/far-quay/soviet-union-march-1949.save.gz, nobody playing).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { crossWatch, runAI } from '../src/campaign/ai';
import { STRENGTH } from '../src/campaign/ashore';
import { FARQUAY, farRailFor, farRailHelp, farRailSet, farSailFor, setFarQuay, setFarRail, setFarSail } from '../src/campaign/farquay';
import { addCorps, allied, atWar, createGame, fights } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { abroadWatch, sailsNow, seaBase, startOpen } from '../src/campaign/staff';
import { KIND, type Corps, type Game, type Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./far-quay/soviet-union-march-1949.save.gz', import.meta.url))).toString();
/** That war in March 1949 with nobody playing and the two rules before this one on; 'rail' throws the third switch. */
const late = (rail: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  expect(setFarQuay(g, true)).toBe(true);
  expect(setFarSail(g, true)).toBe(true);
  if (rail) expect(setFarRail(g, true)).toBe(true);
  return g;
};
const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
const notes = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('st:strong:'));
/** The Soviet corps on a province that could make a landing force: fighting foot in the field, not on hold. */
const force = (r: Region): Corps[] => r.units.filter((u) => u.nat === 'SOV' && !u.dead && u.kind !== 'fort' && u.kind !== 'eng' && !KIND[u.kind].mobile && !u.hold && u.town === undefined && fights(u));
/** Names this harbour the quay of the Soviet army abroad this month, for its landings on that enemy, as its staff would. */
const name = (g: Game, quay: string, foe: string): Region => {
  const q = at(g, quay);
  g.flags['st:quay:SOV:o'] = q.id + 1;
  g.flags['st:foe:SOV:o'] = Object.keys(g.nations).indexOf(foe) + 1;
  g.flags['st:quayAt:SOV:o'] = g.turn;
  g.flags['st:quayTaken:SOV'] = 1;
  expect(seaBase(g, 'SOV', 1)?.name).toBe(quay);
  return q;
};
/**
 * Leaves the Soviet army abroad no harbour with a beach but Dairen, which only the trains could fill: every other
 * harbour its side holds is passed over, and the staff chooses afresh. Answers the quay it names.
 */
const onlyDairen = (g: Game): Region | null => {
  for (const r of g.regions) if (r.port && allied(g, 'SOV', r.ctrl) && r.name !== 'Dairen') g.flags[`st:barren:SOV:${r.id}`] = g.turn;
  for (const k of ['st:quay:SOV:o', 'st:foe:SOV:o', 'st:quayAt:SOV:o', 'st:far:SOV', 'st:quayRail:SOV']) delete g.flags[k];
  return seaBase(g, 'SOV', 1);
};
/** What the staff of the army abroad says of each harbour it passes over, this month. */
const passed = (g: Game): string[] => {
  const said: string[] = [];
  abroadWatch.tell = (e) => { if (e.nat === 'SOV') said.push(e.why); };
  try { seaBase(g, 'SOV', 1); } finally { abroadWatch.tell = null; }
  return said;
};

describe('Conquerors bring up their armies: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line says when it waits for the switches before it', () => {
    const g = startOpen(createGame(3, null));
    expect(farRailSet(g)).toBe(false);
    const plain = saveGame(g), quiet = farRailHelp(g);
    expect(setFarRail(g, true)).toBe(true);
    expect(farRailSet(g)).toBe(true);
    const alone = farRailHelp(g);
    expect(alone).toMatch(/does nothing until "Conquerors take to the sea" and "Conquerors keep sailing" are switched on too/);
    expect(setFarQuay(g, true)).toBe(true);
    expect(farRailHelp(g)).toBe(alone);
    expect(setFarSail(g, true)).toBe(true);
    const all = farRailHelp(g);
    expect(new Set([quiet, alone, all]).size).toBe(3);
    expect(quiet + alone + all).not.toMatch(/—|flag|staff/);
    expect(setFarSail(g, false)).toBe(true);
    expect(setFarQuay(g, false)).toBe(true);
    expect(setFarRail(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setFarRail(old, true)).toBe(false);
  });

  it('is in the ship list, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("farrail"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("farrailrule"\), (true|false),/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("farrailrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('farrailrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("farrail"), Out.bFarRail)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bFarRail = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().farrail).toBe(false);
    expect(TC().act('farrailrule:on').ok).toBe(true);
    expect(TC().view().farrail).toBe(true);
    expect(TC().act('farrailrule:off').ok).toBe(true);
    expect(TC().view().farrail).toBe(false);
    TC().r2Ship(['farrailrule']);
    expect(TC().view().farrail).toBe(true);
  });

  it('on without the two switches before it, it serves nobody: the same quay is named and nothing is noted', () => {
    const plain = late(false);
    expect([farSailFor(plain, 'SOV'), farRailFor(plain, 'SOV')]).toEqual([true, false]);
    const quay = seaBase(plain, 'SOV', 1)?.name;
    expect(quay).toBeTruthy();
    // (Without "Conquerors keep sailing".)
    const g = loadGame(SAVE)!;
    g.human = null;
    expect(setFarQuay(g, true)).toBe(true);
    expect(setFarRail(g, true)).toBe(true);
    expect(farRailFor(g, 'SOV')).toBe(false);
    const first = loadGame(SAVE)!;
    first.human = null;
    expect(setFarQuay(first, true)).toBe(true);
    expect(seaBase(g, 'SOV', 1)?.name).toBe(seaBase(first, 'SOV', 1)?.name);
    expect(notes(g)).toEqual([]);
    // (Without "Conquerors take to the sea".)
    const h = loadGame(SAVE)!;
    h.human = null;
    expect(setFarSail(h, true)).toBe(true);
    expect(setFarRail(h, true)).toBe(true);
    expect(farRailFor(h, 'SOV')).toBe(false);
    expect(seaBase(h, 'SOV', 1)).toBeNull();
    expect(notes(h)).toEqual([]);
  });

  it('switched off again, its notes go with it and the rules before it read as before', () => {
    const g = late(true), plain = late(false);
    g.flags['st:strong:SOV:7'] = g.turn;
    g.flags['st:quayRail:SOV'] = 1;
    expect(notes(g)).toEqual(['st:strong:SOV:7']);
    expect(setFarRail(g, false)).toBe(true);
    expect(notes(g)).toEqual([]);
    expect(g.flags['st:quayRail:SOV']).toBeUndefined();
    expect(seaBase(g, 'SOV', 1)?.name).toBe(seaBase(plain, 'SOV', 1)?.name);
    expect(g.flags).toEqual(plain.flags);
  });

  it('leaves the player\'s own country alone, and America and Japan, whose crossings are the Pacific\'s', () => {
    const g = late(true);
    for (const nat of FARQUAY.leave) expect(farRailFor(g, nat), nat).toBe(false);
    expect(farRailFor(g, 'SOV')).toBe(true);
    const h = late(true);
    h.human = 'SOV';
    expect(farRailFor(h, 'SOV')).toBe(false);
  });
});

describe('Conquerors bring up their armies: a Soviet Union that has won its continent', () => {
  it('a harbour it has taken with nobody near is weighed for the corps the trains can bring; one with no railway is passed over as before', () => {
    const old = passed(late(false)), now = passed(late(true));
    const none = (said: string[], quay: string): boolean => said.includes(`${quay}: 0 corps within three marches`);
    // (Hamburg and Dairen: on the railway, nobody within eight marches. Karafuto and Bombay: no train comes.)
    expect(['Hamburg', 'Dairen', 'Karafuto', 'Bombay'].map((q) => none(old, q))).toEqual([true, true, true, true]);
    expect(['Hamburg', 'Dairen', 'Karafuto', 'Bombay'].map((q) => none(now, q))).toEqual([false, false, true, true]);
    expect(now.some((s) => s.startsWith('Hamburg:') || s.startsWith('Dairen:'))).toBe(false);
    expect(now.length).toBeLessThan(old.length);
  });

  it('such a harbour is named only when no harbour with a force near it has a beach', () => {
    // Every harbour the Soviet side holds is passed over, but for those named here.
    const names = (rail: boolean, keep: string[]): string | undefined => {
      const g = late(rail);
      for (const r of g.regions) if (r.port && allied(g, 'SOV', r.ctrl) && !keep.includes(r.name)) g.flags[`st:barren:SOV:${r.id}`] = g.turn;
      for (const k of ['st:quay:SOV:o', 'st:foe:SOV:o', 'st:quayAt:SOV:o', 'st:far:SOV']) delete g.flags[k];
      return seaBase(g, 'SOV', 1)?.name;
    };
    // Dairen, which only the trains could fill, is a quay with the switch and none without it.
    expect([names(false, ['Dairen']), names(true, ['Dairen'])]).toEqual([undefined, 'Dairen']);
    // Beside Saint-Louis, where a force stands near, Dairen waits: the same quay as without the switch.
    expect([names(false, ['Dairen', 'Saint-Louis']), names(true, ['Dairen', 'Saint-Louis'])]).toEqual(['Saint-Louis', 'Saint-Louis']);
    // And only a quay the trains named carries their mark.
    const g = late(true);
    expect(onlyDairen(g)?.name).toBe('Dairen');
    expect(g.flags['st:quayRail:SOV']).toBe(1);
    const near = late(true);
    expect(seaBase(near, 'SOV', 1)).toBeDefined();
    expect(near.flags['st:quayRail:SOV']).toBeUndefined();
  });

  it('while a harbour with a force near it is the quay, a month is played corps for corps as with the switch off', () => {
    const where = (g: Game): string => g.corps.filter((c) => !c.dead).map((c) => `${c.id}:${c.reg}:${c.ap}:${c.str.toFixed(3)}`).join(' ');
    const old = late(false), g = late(true);
    g.nations.SOV.sealift = old.nations.SOV.sealift = 5;
    expect(seaBase(g, 'SOV', 1)?.name).toBe(seaBase(old, 'SOV', 1)?.name);
    runAI(old, 'SOV');
    runAI(g, 'SOV');
    expect(where(g)).toBe(where(old));
    const { farrail: _on, ...rest } = g.flags;
    expect(rest).toEqual(old.flags);
  });

  it('its force comes to such a quay by train the whole way, in the month it is named; without the switch nobody comes', () => {
    const old = late(false);
    const empty = name(old, 'Dairen', 'USA');
    expect(force(empty).length).toBe(0);
    runAI(old, 'SOV');
    expect(force(empty).length).toBe(0);
    const g = late(true);
    expect(sailsNow(g, 'SOV')).toBe(true);
    const q = onlyDairen(g)!;
    expect(q.name).toBe('Dairen');
    expect(force(q).length).toBe(0);
    const from = new Map<number, number>();
    for (const c of g.corps) if (c.nat === 'SOV' && !c.dead) from.set(c.id, c.reg);
    runAI(g, 'SOV');
    // (One troopship in that war: the landing force of three and no more.)
    const came = force(q);
    expect(came.length).toBe(3);
    for (const c of came) {
      expect(c.ap, c.name).toBe(0);
      // Not from within the marches a quay calls its force from on foot.
      const seen = new Set<number>([q.id]);
      let ring = [q.id];
      for (let k = 0; k < FARQUAY.sail.marches; k++) { const next: number[] = []; for (const id of ring) for (const j of g.regions[id].nb) if (!seen.has(j)) { seen.add(j); next.push(j); } ring = next; }
      expect(seen.has(from.get(c.id)!), c.name).toBe(false);
      // Nor did it leave the place it came from empty.
      expect(force(g.regions[from.get(c.id)!]).length, c.name).toBeGreaterThan(0);
    }
  });

  it('gathers there the biggest wave its ships carry, for one test of strength on all it could send', () => {
    expect(STRENGTH?.wave).toBe(5);
    const g = late(true);
    g.nations.SOV.sealift = 5;
    const q = onlyDairen(g)!;
    expect(q.name).toBe('Dairen');
    runAI(g, 'SOV');
    expect(force(q).length).toBe(5);
    // A harbour named for a force near it gathers the force of a landing, as before: three.
    const near = late(true);
    near.nations.SOV.sealift = 5;
    const plain = seaBase(near, 'SOV', 1)!;
    const stood = force(plain).length;
    runAI(near, 'SOV');
    expect(near.flags['st:quayRail:SOV']).toBeUndefined();
    expect(force(plain).length).toBeLessThanOrEqual(Math.max(stood, 3));
  });

  it('a beach where even its biggest wave would be hopeless is noted, the quay is given up that month, and without the switch nothing is noted', () => {
    // Saint-Louis in Senegal faces Brazil. Sixty Brazilian corps deep in Brazil come down by rail on any landing
    // there; every other enemy harbour is marked too strong already, so only Brazil's own coast is weighed.
    const set = (rail: boolean, foes = 60): { g: Game; q: Region; pre: number } => {
      const g = late(rail);
      g.nations.SOV.sealift = 5;
      const q = name(g, 'Saint-Louis', 'BRA');
      for (let k = 0; k < 5; k++) addCorps(g, 'SOV', `far rail test ${k}`, 'inf', 2, 'Saint-Louis', {}).hold = false;
      for (let k = 0; k < foes; k++) addCorps(g, 'BRA', `far rail foe ${k}`, 'inf', 3, 'Minas Gerais', {}).hold = false;
      for (const r of g.regions) if (r.port && r.ctrl && atWar(g, 'SOV', r.ctrl) && !(r.ctrl === 'BRA' && r.owner === 'BRA')) g.flags[`st:strong:SOV:${r.id}`] = g.turn;
      return { g, q, pre: notes(g).length };
    };
    const { g, q, pre } = set(true);
    expect(pre).toBeGreaterThan(100);
    const said: string[] = [];
    crossWatch.tell = (e) => { if (e.nat === 'SOV' && e.slot === 1) said.push(e.why); };
    try { runAI(g, 'SOV'); } finally { crossWatch.tell = null; }
    expect(said.join(' / ')).toMatch(/no beach from Saint-Louis: .*too strong \d+ .*strength 4 \(Ceara, Para, Sao Luis, Belem\)/);
    for (const beach of ['Ceara', 'Para', 'Sao Luis', 'Belem']) expect(g.flags[`st:strong:SOV:${at(g, beach).id}`], beach).toBe(g.turn);
    expect(notes(g).length).toBe(pre + 4);
    expect(g.flags[`st:barren:SOV:${q.id}`]).toBe(g.turn);
    // (The five corps are still on the quay: nobody sailed.)
    expect(force(q).length).toBeGreaterThanOrEqual(5);
    // Without the switch the marks are not read (the staff lands where it would have), and none is written.
    const off = set(false);
    runAI(off.g, 'SOV');
    expect(notes(off.g).length).toBe(off.pre);
    // Six Brazilian corps: the same beaches are refused for strength by a little (a chance of about a half, where
    // the staff asks six in ten). Nothing is noted, the quay is kept, and the staff builds up for them as before.
    const near = set(true, 6);
    const heard: string[] = [];
    crossWatch.tell = (e) => { if (e.nat === 'SOV' && e.slot === 1) heard.push(e.why); };
    try { runAI(near.g, 'SOV'); } finally { crossWatch.tell = null; }
    expect(heard.join(' / ')).toMatch(/no beach from Saint-Louis: .*strength \d+ \(Ceara, Para, Sao Luis, Belem\)/);
    expect(notes(near.g).length).toBe(near.pre);
    expect(near.g.flags[`st:barren:SOV:${near.q.id}`]).toBeUndefined();
    expect(near.g.flags['st:more:SOV:o']).toBe(near.g.turn);
    expect(seaBase(near.g, 'SOV', 1)?.name).toBe('Saint-Louis');
  });

  it('with every beach in reach noted, no quay is named; a year on the notes have lapsed and the staff looks again', () => {
    const plain = late(false), g = late(true);
    const quay = seaBase(plain, 'SOV', 1)?.name;
    expect(quay).toBeTruthy();
    for (const h of [plain, g]) { delete h.flags['st:quay:SOV:o']; delete h.flags['st:foe:SOV:o']; for (const r of h.regions) if (r.port && r.ctrl && atWar(h, 'SOV', r.ctrl)) h.flags[`st:strong:SOV:${r.id}`] = h.turn; }
    // (Without the switch the notes are nobody's: the same quay.)
    expect(seaBase(plain, 'SOV', 1)?.name).toBe(quay);
    expect(seaBase(g, 'SOV', 1)).toBeNull();
    for (const k of notes(g)) g.flags[k] = g.turn - FARQUAY.sail.barren;
    delete g.flags['st:far:SOV'];
    expect(seaBase(g, 'SOV', 1)?.name).toBe(quay);
  });
});
