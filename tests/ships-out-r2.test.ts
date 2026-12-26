// Armies overseas set out (release 2; the computer opponent thread's find of 26 December 2026: in whole wars between
// the computers America keeps 15 to 39 divisions at home for years, once because Spain's empty Canary Islands counted
// as an enemy at its door, elsewhere because the one harbour its ships fill, Gibraltar, was full).
// src/campaign/shipsout.ts, world.ts enemyAtTheDoor, staff.ts oceanBase, behind g.flags.shipsout. The gate: off,
// nothing is read and nothing written. On, a far island is no door, and everything that is one still is: homeland
// taken, a neighbour over friendly ground, an island on America's own coast; and a full harbour gives its place to
// another while one with room keeps it. The states are set by hand on the first day's chart, on the whole world.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { addCorps, atWar, capture, createGame, declareWar } from '../src/campaign/game';
import { roomLeft } from '../src/campaign/islands';
import { saveGame } from '../src/campaign/save';
import { SHIPSOUT, roomAround, setShipsOut, shipsOutHelp, shipsOutOn } from '../src/campaign/shipsout';
import { oceanRuns, startOpen } from '../src/campaign/staff';
import type { Game, Region } from '../src/campaign/types';
import { enemyAtTheDoor, overseasOf, shoreOf } from '../src/campaign/world';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
let made = 0;
const put = (g: Game, nat: string, where: string, corps: number): void => { for (let k = 0; k < corps; k++) addCorps(g, nat, `ships out test ${++made}`, 'inf', 2, where, {}).hold = false; };

/** The whole world with nobody playing, Britain and America at war with Germany and Italy; 'also' joins the enemy. */
const war = (on: boolean, also: string[] = [], turn = 34): Game => {
  made = 0;
  const g = startOpen(createGame(3, null));
  for (const e of ['GER', 'ITA', ...also]) for (const a of ['UK', 'USA', 'CAN']) { g.turn = turn; if (!atWar(g, a, e)) declareWar(g, e, a); }
  g.turn = turn;
  if (on) expect(setShipsOut(g, true)).toBe(true);
  return g;
};
const run = (g: Game, nat = 'USA') => oceanRuns(g, nat).find((r) => r.ocean === 'atlantic');
/** The harbours its army is built up in: those after the harbours of a front its side is fighting on. */
const base = (g: Game): string[] => { const r = run(g)!; return r.to.slice(r.ahead).map((x) => x.name); };

describe('Armies overseas set out: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line changes with it', () => {
    const g = startOpen(createGame(3, null));
    expect(shipsOutOn(g)).toBe(false);
    const plain = saveGame(g), quiet = shipsOutHelp(g);
    expect(setShipsOut(g, true)).toBe(true);
    expect(shipsOutOn(g)).toBe(true);
    expect(shipsOutHelp(g)).not.toBe(quiet);
    expect(shipsOutHelp(g) + quiet).not.toMatch(/—|flag|staff/);
    expect(setShipsOut(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setShipsOut(old, true)).toBe(false);
  });

  it('is in the ship list switched on by Brian\'s pick of 26 December, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("shipsout"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("shipsoutrule"\), true,/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("shipsoutrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('shipsoutrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("shipsout"), Out.bShipsOut)');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().shipsout).toBe(false);
    expect(TC().act('shipsoutrule:on').ok).toBe(true);
    expect(TC().view().shipsout).toBe(true);
    expect(TC().act('shipsoutrule:off').ok).toBe(true);
    expect(TC().view().shipsout).toBe(false);
    TC().r2Ship(['shipsoutrule']);
    expect(TC().view().shipsout).toBe(true);
  });
});

describe('Armies overseas set out: an enemy at the door', () => {
  it('Spain\'s Canary Islands, empty and off Africa, hold America\'s and Canada\'s whole army at home without it and nobody with it', () => {
    for (const on of [false, true]) {
      const g = war(on, ['ESP']), isle = at(g, 'Canary Islands');
      // (The islands of the Atlantic are drawn on the Americas' side of the chart: that is how they came to be a door.)
      expect([shoreOf(isle), isle.ctrl, isle.nb.length]).toEqual([1, 'ESP', 0]);
      for (const nat of ['USA', 'CAN']) {
        expect(enemyAtTheDoor(g, nat), nat).toBe(!on);
        expect(!!overseasOf(g, nat), nat).toBe(on);
      }
      expect(!!run(g)).toBe(on);
    }
  });

  it('an invader on its own soil, in Canada beside it or in Cuba off its coast is still the army\'s first business', () => {
    for (const where of ['Norfolk', 'Nova Scotia', 'Havana']) for (const on of [false, true]) {
      const g = war(on);
      expect(enemyAtTheDoor(g, 'USA'), where).toBe(false);
      capture(g, at(g, where), 'GER');
      expect(at(g, where).ctrl).toBe('GER');
      expect(enemyAtTheDoor(g, 'USA'), `${where} ${on}`).toBe(true);
      expect(overseasOf(g, 'USA')).toBeNull();
    }
  });

  it('one in Brazil, with neutral countries between, keeps nobody at home; Mexico across the Rio Grande does, on or off', () => {
    for (const on of [false, true]) {
      const g = war(on);
      capture(g, at(g, 'Natal'), 'GER');
      expect(enemyAtTheDoor(g, 'USA')).toBe(!on);
      const m = war(on);
      declareWar(m, 'MEX', 'USA');
      expect(enemyAtTheDoor(m, 'USA')).toBe(true);
    }
  });
});

describe('Armies overseas set out: the harbour that is full', () => {
  /** America's staff has picked Gibraltar to build its army up in, this month; so many American corps stand there. */
  const rock = (on: boolean, corps: number): Game => {
    const g = war(on), r = at(g, 'Gibraltar');
    g.flags['st:base:USA:atlantic'] = r.id + 1;
    g.flags['st:baseAt:USA:atlantic'] = g.turn;
    for (const u of r.units) if (u.kind !== 'fort') u.dead = true;
    r.units = r.units.filter((u) => !u.dead);
    g.corps = g.corps.filter((c) => !c.dead);
    if (corps) put(g, 'USA', 'Gibraltar', corps);
    return g;
  };

  it('off, the ships go on calling at a full Gibraltar; on, the next corps go elsewhere', () => {
    const off = rock(false, 5), on = rock(true, 5);
    expect(roomLeft(off, at(off, 'Gibraltar'), 'USA')).toBeLessThanOrEqual(0);
    expect(base(off)).toEqual(['Gibraltar']);
    const to = base(on);
    expect(to.length).toBeGreaterThan(0);
    expect(to).not.toContain('Gibraltar');
    // The new harbour can take the next corps, and is kept as any base is.
    expect(roomAround(on, 'USA', at(on, to[0]))).toBe(true);
    expect(on.flags['st:base:USA:atlantic']).toBe(at(on, to[0]).id + 1);
  });

  it('with room for the next two corps it stays where it was', () => {
    const free = 5 - at(war(true), 'Gibraltar').units.filter((u) => u.kind === 'fort').length;
    const g = rock(true, free - SHIPSOUT.room);
    expect(roomLeft(g, at(g, 'Gibraltar'), 'USA')).toBe(SHIPSOUT.room);
    expect(base(g)).toEqual(['Gibraltar']);
    const h = rock(true, free - SHIPSOUT.room + 1);
    expect(base(h)).not.toContain('Gibraltar');
  });

  it('counts the harbours within three marches together: a full quay in England has others beside it', () => {
    const g = war(true), c = at(g, 'Cornwall');
    put(g, 'USA', 'Cornwall', 6);
    expect(roomLeft(g, c, 'USA')).toBeLessThanOrEqual(0);
    expect(roomAround(g, 'USA', c)).toBe(true);
  });
});
