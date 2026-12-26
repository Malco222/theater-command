// An offensive needs an army of its own (release 2; the allied meetings thread's find of 25 December 2026, traced by
// the computer opponent thread: in a played war the computer's Soviet staff opened a general offensive against four
// empty Italian oases in Libya, on ground only Britain held, and the Red Army sent no attack for seven months).
// src/campaign/ownarmy.ts, staff.ts armyOn and a few lines of build, turn.ts rivalStaff, behind g.flags.ownarmy. The gate:
// off, a staff plans its offensive on any front it finds, whoever's corps stand there, as before. On, everything the
// staff decides and remembers is the same (its word by enemy on the old chart, its marks beyond it, its clocks: the
// two are held side by side here, month after month), and the month's orders differ only where no front under the
// staff's word has troops of its own: that month is a quiet month's. Where a front its army stands on is under the
// word too, the orders are what they were and only the plan's name may differ. The plan's word and a declaration are
// untouched; the ally whose army is there decides and plans as before; and the player is told of no offensive under
// which no front is led. The states are set by hand on the first day's chart; no war is played here.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, declareWar, removeCorps } from '../src/campaign/game';
import { ownArmyHelp, ownArmyOn, ownArmyWatch, setOwnArmy, wordIdle } from '../src/campaign/ownarmy';
import { armyOn, decide, fronts, offensiveWatch, ownFront, staffPhase, startOpen, temper, type Front } from '../src/campaign/staff';
import { rivalStaff } from '../src/campaign/turn';
import { shoreOf } from '../src/campaign/world';
import type { Corps, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = { nat: string; front: Front; own: boolean; was: number; now: number; how: string; part?: number };
type Ruled = { turn: number; nat: string; what: string; key: string; enemies: string[]; edge: number[] };

let made = 0;
/** A fresh corps of a country set down in a province, free to move. */
const put = (g: Game, nat: string, at: string): Corps => {
  const c = addCorps(g, nat, `own army test ${++made}`, 'inf', 2, at, {});
  c.hold = false;
  return c;
};
/** What a staff decides this month, front by front, and what the rule kept it from. */
const month = (g: Game, nat: string): { told: Told[]; ruled: Ruled[] } => {
  const told: Told[] = [], ruled: Ruled[] = [];
  offensiveWatch.tell = (e) => { if (e.nat === nat) told.push(e); };
  ownArmyWatch.tell = (e) => { if (e.nat === nat) ruled.push(e); };
  decide(g, nat);
  offensiveWatch.tell = null; ownArmyWatch.tell = null;
  return { told, ruled };
};
/** The front a named province stands on, among those told. */
const at = (g: Game, told: Told[], place: string): Told => told.find((e) => e.front.depth[g.byName[place].id] >= 1)!;
const flags = (g: Game, head: string): string[] => Object.keys(g.flags).filter((k) => k.startsWith(head));
/** Everything a staff remembers: its words, marks and clocks (every `st:` flag), with what each holds. */
const st = (g: Game): [string, number][] => flags(g, 'st:').sort().map((k) => [k, g.flags[k]]);

/**
 * The first day's chart, nobody playing, Italy at war with Britain and France, and a British army of four corps at
 * Kassala in the Sudan. Italian East Africa stands empty that day, so the front before it reads far over every
 * staff's mark to open. France's army is in France, Tunisia and the Levant: no corps of France's counts there.
 */
const africa = (on: boolean): Game => {
  const g = startOpen(createGame(3, null));
  const t = g.turn;
  for (const e of ['UK', 'FRA']) if (!atWar(g, 'ITA', e)) declareWar(g, 'ITA', e);
  g.turn = t;
  for (let k = 0; k < 4; k++) put(g, 'UK', 'Kassala');
  if (on) expect(setOwnArmy(g, true)).toBe(true);
  return g;
};

/**
 * The first day's chart, nobody playing: Britain and France at war with Germany, Germany's army at a twentieth of its
 * strength, and one British corps in France, at Brittany (far behind France's line) or at Lorraine (on it).
 */
const west = (on: boolean, where: 'Brittany' | 'Lorraine'): Game => {
  const g = startOpen(createGame(3, null));
  expect(atWar(g, 'UK', 'GER')).toBe(true);
  expect(g.corps.some((c) => c.nat === 'UK' && !c.dead && g.regions[c.reg].owner === 'FRA')).toBe(false);
  put(g, 'UK', where);
  for (const c of g.corps) if (c.nat === 'GER' && !c.dead) c.str *= 0.05;
  if (on) expect(setOwnArmy(g, true)).toBe(true);
  return g;
};

afterEach(() => { offensiveWatch.tell = null; ownArmyWatch.tell = null; });

describe('An offensive needs an army of its own: the switch', () => {
  it('is off in a new campaign, and its line says what a staff does without it', () => {
    const g = startOpen(createGame(3, null));
    expect(ownArmyOn(g)).toBe(false);
    expect(g.flags.ownarmy).toBeUndefined();
    expect(ownArmyHelp(g)).toMatch(/where only its allies' troops stand/);
  });

  it('goes on and off, keeps nothing of its own, and is refused outside the grand campaign\'s rules', () => {
    const g = startOpen(createGame(3, null));
    const before = Object.keys(g.flags).length;
    expect(setOwnArmy(g, true)).toBe(true);
    expect(ownArmyOn(g)).toBe(true);
    expect(ownArmyHelp(g)).toMatch(/^An offensive needs an army of its own/);
    expect(setOwnArmy(g, false)).toBe(true);
    expect(g.flags.ownarmy).toBeUndefined();
    expect(Object.keys(g.flags).length).toBe(before);
    const plain = createGame(3, null);
    expect(setOwnArmy(plain, true)).toBe(false);
    expect(ownArmyOn(plain)).toBe(false);
  });
});

describe('An offensive needs an army of its own: beyond the old chart', () => {
  it('off, France\'s staff opens a general offensive in East Africa on Britain\'s corps, and its plan is that offensive', () => {
    const g = africa(false);
    const T = temper(g, 'FRA');
    const { told, ruled } = month(g, 'FRA');
    const ea = at(g, told, 'Asmara');
    expect(ownFront(g, ea.front)).toBe(true);
    // Not one French corps is counted there, and the front reads Britain's four corps over a defence of nothing.
    expect(armyOn(g, 'FRA', ea.front)).toBe(false);
    expect(ea.front.ratio).toBeGreaterThan(T.attackAt);
    expect(ea.how).toBe('opened');
    expect(flags(g, 'st:fo:FRA:').length).toBeGreaterThan(0);
    expect(g.flags['st:on:FRA:ITA:far']).toBe(g.turn);
    // (France's own fronts, in the Alps and before Tripoli, are under their marks and stay quiet.)
    for (const e of told) if (e !== ea) expect(e.how).toBe('quiet');
    const ph = staffPhase(g, 'FRA')!;
    expect(ph.posture).toBe('attack');
    expect(ph.targets!.length).toBeGreaterThan(0);
    for (const name of ph.targets!) expect(ea.front.depth[g.byName[name].id]).toBeGreaterThanOrEqual(1);
    // Nothing of the rule is told with the switch off.
    expect(ruled).toEqual([]);
  });

  it('on, the staff decides and remembers the same, but its orders name no ground there: the plan is a quiet month\'s', () => {
    const off = africa(false), g = africa(true);
    month(off, 'FRA');
    const { told, ruled } = month(g, 'FRA');
    const ea = at(g, told, 'Asmara');
    expect(armyOn(g, 'FRA', ea.front)).toBe(false);
    expect(ea.how).toBe('opened');
    // (Every mark, word and clock of the staff's month is the one written with the switch off.)
    expect(st(g)).toEqual(st(off));
    expect(ruled).toEqual([]);
    const left: Ruled[] = [];
    ownArmyWatch.tell = (e) => { left.push(e); };
    const ph = staffPhase(g, 'FRA')!;
    expect(ph.posture).toBe('defend');
    expect(ph.targets ?? []).toEqual([]);
    expect(left.map((e) => [e.nat, e.what, e.edge])).toEqual([['FRA', 'orders', ea.front.edge]]);
  });

  it('on, month after month the staff\'s memory is the one it keeps with the switch off', () => {
    const off = africa(false), on = africa(true);
    for (let k = 0; k < 4; k++) {
      const a = month(off, 'FRA'), b = month(on, 'FRA');
      expect(b.told.map((e) => [e.how, e.was, e.now])).toEqual(a.told.map((e) => [e.how, e.was, e.now]));
      expect(st(on)).toEqual(st(off));
      expect(staffPhase(off, 'FRA')!.posture).toBe('attack');
      expect(staffPhase(on, 'FRA')!.posture).toBe('defend');
      off.turn += 1; on.turn += 1;
    }
  });

  it('on, the ally whose army stands there decides and plans as before', () => {
    const off = africa(false), on = africa(true);
    const a = month(off, 'UK'), b = month(on, 'UK');
    const ea = at(on, b.told, 'Asmara');
    expect(armyOn(on, 'UK', ea.front)).toBe(true);
    expect(ea.how).toBe('opened');
    expect(b.ruled).toEqual([]);
    expect(b.told.map((e) => [e.how, e.now])).toEqual(a.told.map((e) => [e.how, e.now]));
    expect(st(on)).toEqual(st(off));
    expect(staffPhase(on, 'UK')).toEqual(staffPhase(off, 'UK'));
  });

  it('on, a French corps in the Sudan makes the front France\'s too, and its orders go out', () => {
    const g = africa(true);
    put(g, 'FRA', 'Kassala');
    const { told } = month(g, 'FRA');
    const ea = at(g, told, 'Asmara');
    expect(armyOn(g, 'FRA', ea.front)).toBe(true);
    expect(ea.how).toBe('opened');
    const left: Ruled[] = [];
    ownArmyWatch.tell = (e) => { left.push(e); };
    const ph = staffPhase(g, 'FRA')!;
    expect(ph.posture).toBe('attack');
    expect(ph.targets!.some((name) => ea.front.depth[g.byName[name].id] >= 1)).toBe(true);
    expect(left).toEqual([]);
  });

  it('on, the orders name no ground there from the month the switch is thrown', () => {
    const g = africa(false);
    month(g, 'FRA');
    expect(staffPhase(g, 'FRA')!.posture).toBe('attack');
    // (The switch is thrown in the player's month: the staff's marks stand, as they always will.)
    expect(setOwnArmy(g, true)).toBe(true);
    g.turn += 1;
    expect(flags(g, 'st:fo:FRA:').length).toBeGreaterThan(0);
    const ph = staffPhase(g, 'FRA')!;
    expect(ph.posture).toBe('defend');
    expect(ph.targets ?? []).toEqual([]);
  });

  /** France's own front before Tripoli, with Italy's army in Libya at a twentieth of its strength, and Britain's in the Sudan; `bare`: France's field army gone from the Alps and one march behind them. */
  const libya = (on: boolean, bare = false): Game => {
    const g = africa(false);
    for (const c of g.corps) if (c.nat === 'ITA' && !c.dead && shoreOf(c.reg) === shoreOf(g.byName.Tripoli.id) && g.regions[c.reg].owner !== 'FRA') c.str *= 0.05;
    if (bare) {
      const alps = fronts(g, 'FRA').find((f) => f.depth[g.byName.Piedmont.id] >= 1)!;
      const near = new Set(alps.ours);
      for (const id of alps.ours) for (const j of g.regions[id].nb) near.add(j);
      for (const c of [...g.corps]) if (c.nat === 'FRA' && !c.dead && c.kind !== 'fort' && near.has(c.reg)) removeCorps(g, c);
    }
    if (on) expect(setOwnArmy(g, true)).toBe(true);
    return g;
  };

  it('on, with a front the army stands on under the word as well, the orders are what they were: the front without it rides along', () => {
    const off = libya(false), on = libya(true);
    const a = month(off, 'FRA'), b = month(on, 'FRA');
    expect(b.told.map((e) => [e.how, e.now])).toEqual(a.told.map((e) => [e.how, e.now]));
    const ea = at(on, b.told, 'Asmara'), tri = at(on, b.told, 'Tripoli');
    expect(armyOn(on, 'FRA', tri.front)).toBe(true);
    expect(armyOn(on, 'FRA', ea.front)).toBe(false);
    expect(tri.now).toBeGreaterThan(0);
    const left: Ruled[] = [];
    ownArmyWatch.tell = (e) => { left.push(e); };
    const p0 = staffPhase(off, 'FRA')!, p1 = staffPhase(on, 'FRA')!;
    expect(p0.posture).toBe('attack');
    // (Why no more is taken out, measured in whole wars and month by month: ownarmy.ts.)
    expect(p1).toEqual(p0);
    expect(p1.targets!.some((name) => ea.front.depth[on.byName[name].id] >= 1)).toBe(true);
    expect(left.map((e) => [e.what, e.edge])).toEqual([['rides', ea.front.edge]]);
    // (France attacks Italy before Tripoli: the player is told of that offensive as before.)
    expect(wordIdle(on, 'FRA', 'ITA')).toBe(false);
    expect(st(on)).toEqual(st(off));
  });

  it('on, a plan whose first front the army is not on is named for one it stands on, and its orders are the same', () => {
    const off = libya(false, true), on = libya(true, true);
    month(off, 'FRA');
    const b = month(on, 'FRA');
    const alps = at(on, b.told, 'Piedmont'), tri = at(on, b.told, 'Tripoli');
    expect(armyOn(on, 'FRA', alps.front)).toBe(false);
    expect(armyOn(on, 'FRA', tri.front)).toBe(true);
    const p0 = staffPhase(off, 'FRA')!, p1 = staffPhase(on, 'FRA')!;
    expect(p0.posture).toBe('attack');
    expect(p0.name).toBe('The offensive against Germany');
    expect(p1.name).toBe('The offensive against Italy');
    expect({ ...p1, name: '' }).toEqual({ ...p0, name: '' });
  });

  it('on, the word of a great choice stands: an army is on its way', () => {
    const g = africa(true);
    // A march of the staff's own against Italy, pressed for three months (staff.ts planSince).
    g.flags['st:push:FRA'] = g.turn + 2;
    g.flags['st:pushed:FRA:ITA'] = 1;
    g.flags['st:on:FRA:ITA'] = g.turn;
    const { told } = month(g, 'FRA');
    const ea = at(g, told, 'Asmara');
    expect(armyOn(g, 'FRA', ea.front)).toBe(false);
    expect(ea.how).toBe('pushed');
    expect(flags(g, 'st:fo:FRA:').length).toBeGreaterThan(0);
    const ph = staffPhase(g, 'FRA')!;
    expect(ph.posture).toBe('attack');
    expect(ph.targets!.some((name) => shoreOf(g.byName[name].id) === 2 && ea.front.depth[g.byName[name].id] >= 1)).toBe(true);
  });
});

describe('An offensive needs an army of its own: what the player is told of a staff', () => {
  /** The month decided and its orders made, as the staff's turn does both. */
  const moved = (g: Game, nat: string): void => { month(g, nat); staffPhase(g, nat); };

  it('off, an ally\'s staff is said to have a general offensive under way where it has not one soldier', () => {
    const g = africa(false);
    moved(g, 'FRA');
    const v = rivalStaff(g, 'FRA')!;
    expect(v.source).toBe('ally');
    expect(v.offensives.map((o) => o.enemy)).toEqual(['ITA']);
    expect(v.line).toContain('A general offensive against Italy');
    expect(flags(g, 'oa:')).toEqual([]);
  });

  it('on, a word that gave its army no orders is none the player is told of, and the ally whose army is there is still said to attack', () => {
    const g = africa(true);
    moved(g, 'FRA');
    expect(wordIdle(g, 'FRA', 'ITA')).toBe(true);
    const v = rivalStaff(g, 'FRA')!;
    expect(v.offensives).toEqual([]);
    expect(v.line).not.toContain('general offensive');
    // (The next month's view, before the staff moves again, still goes by its last move.)
    g.turn += 1;
    expect(rivalStaff(g, 'FRA')!.offensives).toEqual([]);
    g.turn -= 1;
    moved(g, 'UK');
    expect(wordIdle(g, 'UK', 'ITA')).toBe(false);
    expect(rivalStaff(g, 'UK')!.offensives.map((o) => o.enemy)).toContain('ITA');
  });

  it('on, the word is told again the month its army is given orders under it', () => {
    const g = africa(true);
    moved(g, 'FRA');
    expect(rivalStaff(g, 'FRA')!.offensives).toEqual([]);
    put(g, 'FRA', 'Kassala');
    g.turn += 1;
    moved(g, 'FRA');
    expect(wordIdle(g, 'FRA', 'ITA')).toBe(false);
    expect(flags(g, 'oa:FRA:')).toEqual([]);
    expect(rivalStaff(g, 'FRA')!.offensives.map((o) => o.enemy)).toEqual(['ITA']);
  });

  it('the rule\'s notes are outside the staff\'s memory, and go when the switch is thrown off', () => {
    const off = africa(false), g = africa(true);
    moved(off, 'FRA'); moved(g, 'FRA');
    expect(flags(g, 'oa:')).toEqual(['oa:FRA:ITA']);
    expect(st(g)).toEqual(st(off));
    expect(setOwnArmy(g, false)).toBe(true);
    expect(flags(g, 'oa:')).toEqual([]);
    expect(rivalStaff(g, 'FRA')!.offensives.map((o) => o.enemy)).toEqual(['ITA']);
  });
});

describe('An offensive needs an army of its own: on the old chart', () => {
  it('off, Britain\'s staff opens the offensive against Germany on France\'s army, with its one corps in Brittany', () => {
    const g = west(false, 'Brittany');
    const T = temper(g, 'UK');
    const { told, ruled } = month(g, 'UK');
    expect(told.length).toBe(1);
    const f = told[0];
    expect(ownFront(g, f.front)).toBe(false);
    expect(f.front.ours.every((id) => g.regions[id].ctrl === 'FRA')).toBe(true);
    expect(armyOn(g, 'UK', f.front)).toBe(false);
    expect(f.front.ratio).toBeGreaterThan(T.attackAt);
    expect(f.how).toBe('opened');
    expect(g.flags['st:on:UK:GER']).toBe(g.turn);
    expect(staffPhase(g, 'UK')!.posture).toBe('attack');
    expect(ruled).toEqual([]);
  });

  it('on, the word opens as before, but the orders name no ground there: the plan is a quiet month\'s', () => {
    const g = west(true, 'Brittany');
    const { told, ruled } = month(g, 'UK');
    expect(told[0].how).toBe('opened');
    expect(g.flags['st:on:UK:GER']).toBe(g.turn);
    expect(ruled).toEqual([]);
    const left: Ruled[] = [];
    ownArmyWatch.tell = (e) => { left.push(e); };
    const ph = staffPhase(g, 'UK')!;
    expect(ph.posture).toBe('defend');
    expect(ph.targets ?? []).toEqual([]);
    expect(left.map((e) => [e.nat, e.what, e.key])).toEqual([['UK', 'orders', told[0].front.key]]);
  });

  it('on, the staff\'s word on the old chart is decided exactly as with the switch off, month after month', () => {
    // (Every front against an enemy shares the word there, and a side front opens it for the main one: the rule leaves it be.)
    const off = west(false, 'Brittany'), on = west(true, 'Brittany');
    for (let k = 0; k < 4; k++) {
      const a = month(off, 'UK'), b = month(on, 'UK');
      expect(b.told.map((e) => [e.how, e.was, e.now])).toEqual(a.told.map((e) => [e.how, e.was, e.now]));
      expect(b.ruled).toEqual([]);
      expect(st(on)).toEqual(st(off));
      off.turn += 1; on.turn += 1;
    }
  });

  it('on, with the corps on France\'s line the staff opens it as before, and the orders are the same', () => {
    const off = west(false, 'Lorraine'), on = west(true, 'Lorraine');
    const a = month(off, 'UK'), b = month(on, 'UK');
    expect(armyOn(on, 'UK', b.told[0].front)).toBe(true);
    expect(b.told[0].how).toBe('opened');
    expect(b.ruled).toEqual([]);
    expect(b.told.map((e) => [e.how, e.now])).toEqual(a.told.map((e) => [e.how, e.now]));
    expect(staffPhase(on, 'UK')).toEqual(staffPhase(off, 'UK'));
  });

  it('on, one march behind the line counts as on it', () => {
    const g = west(true, 'Lorraine');
    const line = fronts(g, 'UK')[0];
    const behind = g.regions.find((r) => r.ctrl === 'FRA' && !line.ours.includes(r.id) && r.nb.some((j) => line.ours.includes(j)) && !r.nb.some((j) => g.regions[j].ctrl === 'GER'))!;
    for (const c of g.corps) if (c.nat === 'UK' && g.regions[c.reg].owner === 'FRA') { g.regions[c.reg].units = g.regions[c.reg].units.filter((u) => u !== c); c.reg = behind.id; behind.units.push(c); }
    const f = fronts(g, 'UK')[0];
    expect(f.ours.includes(behind.id)).toBe(false);
    expect(armyOn(g, 'UK', f)).toBe(true);
    expect(month(g, 'UK').told[0].how).toBe('opened');
    expect(staffPhase(g, 'UK')!.posture).toBe('attack');
  });

  it('on, a word a plan of the staff\'s own is pressing stands, and its orders go out', () => {
    const g = west(true, 'Brittany');
    g.turn = 6;
    g.flags['st:on:UK:GER'] = 5;
    g.flags['st:push:UK'] = 7;
    g.flags['st:pushed:UK:GER'] = 1;
    const { told, ruled } = month(g, 'UK');
    expect(told[0].how).toBe('pushed');
    expect(g.flags['st:on:UK:GER']).toBe(5);
    expect(ruled).toEqual([]);
    const ph = staffPhase(g, 'UK')!;
    expect(ph.posture).toBe('attack');
    expect(ph.targets!.length).toBeGreaterThan(0);
  });

  it('on, the orders name no ground on a front the army is not on, whatever the word says', () => {
    const g = west(false, 'Brittany');
    month(g, 'UK');
    expect(staffPhase(g, 'UK')!.posture).toBe('attack');
    expect(setOwnArmy(g, true)).toBe(true);
    g.turn += 1;
    expect(g.flags['st:on:UK:GER']).toBe(g.turn - 1);
    const ph = staffPhase(g, 'UK')!;
    expect(ph.posture).toBe('defend');
    expect(ph.targets ?? []).toEqual([]);
  });
});

describe('An offensive needs an army of its own: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(tc.view().ownarmy).toBe(false);
    const on = tc.act('ownarmyrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^An offensive needs an army of its own/);
    expect(tc.view().ownarmy).toBe(true);
    const off = tc.act('ownarmyrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/where only its allies' troops stand/);
    expect(tc.view().ownarmy).toBe(false);
  });

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("ownarmy"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("ownarmyrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("ownarmyrule"), TEXT("An offensive needs an army of its own")');
    expect(pc).toContain('else if (Id == TEXT("ownarmyrule"))');
    expect(pc).toContain('Now.bOwnArmy ? TEXT("ON") : TEXT("OFF"), Now.bOwnArmy');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bOwnArmy = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("ownarmy"), Out.bOwnArmy)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("ownarmyrule"), TEXT("rivals") }');
    expect(readFileSync('unreal/TheaterCommand/Rules/campaign-bridge.ts', 'utf8')).toContain('ownarmyrule: (s) => setOwnArmy(s, true),');
  });
});
