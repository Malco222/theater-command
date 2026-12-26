// Armies under attack hit back (release 2; the computer opponent thread's find of 25 December 2026: the computer's Red
// Army sent 0.04 attacks a month over 189 months of four whole wars unless some small side front happened to open its
// general offensive for it). src/campaign/hitback.ts, staff.ts probing, thinPlaces and thinLine, one watch line in
// ai.ts localAttacks, behind g.flags.hitback. The gate: off, nothing is read and nothing written. On, two things
// only. A staff on the defensive makes its local attacks at once against an enemy who has attacked its country in the
// field in the war they are fighting now. And it opens a general offensive on a front whose reading would keep one
// going, where its own corps as they stand would go in at the plan's odds in three places at once. It must not fire
// where the enemy has not begun to fight, where the reading is too low to keep an offensive going, where fewer than
// three places are weak, in the rest after an offensive, for a staff that opens none by its own odds, nor for the
// player's country. The states are set by hand on the first day's chart; one month is played, no war.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, declareWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { HITBACK, attackedBy, hitBackHelp, hitBackOn, hitBackWatch, setHitBack } from '../src/campaign/hitback';
import { OPEN, decide, fronts, offensiveWatch, ownFront, probing, quietWith, startOpen, temper, thinPlaces, type Front } from '../src/campaign/staff';
import { stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = { nat: string; front: Front; own: boolean; was: number; now: number; how: string; part?: number };
type Ruled = { turn: number; nat: string; what: 'local' | 'opened'; enemy: string; ratio?: number; places?: number };

let made = 0;
/** A fresh infantry corps of a country set down in a province, free to move. */
const put = (g: Game, nat: string, at: string, divs = 2): Corps => {
  const c = addCorps(g, nat, `hit back test ${++made}`, 'inf', divs, at, {});
  c.hold = false;
  return c;
};
/** What a staff decides this month, front by front, and what the rule did in it. */
const month = (g: Game, nat: string): { told: Told[]; ruled: Ruled[] } => {
  const told: Told[] = [], ruled: Ruled[] = [];
  offensiveWatch.tell = (e) => { if (e.nat === nat) told.push(e); };
  hitBackWatch.tell = (e) => { ruled.push(e); };
  decide(g, nat);
  offensiveWatch.tell = null; hitBackWatch.tell = null;
  return { told, ruled };
};
const st = (g: Game): [string, number][] => Object.keys(g.flags).filter((k) => k.startsWith('st:')).sort().map((k) => [k, g.flags[k]]);
const against = (g: Game, nat: string, foe: string): Front => fronts(g, nat, {}).find((f) => f.enemies.includes(foe))!;

/**
 * The first day's chart, nobody playing, the Soviet Union at war with Poland: the old chart, where a staff keeps its
 * word by enemy. Every Soviet corps stands at 'x' of its strength, 'corps' fresh ones beside the Polish line at
 * Gomel, and one weak Polish division at Polesie before them. At 0.6 the front reads between the staff's mark to
 * keep an offensive going (0.79) and its mark to open one (1.40), and three places are weak.
 */
const poland = (on: boolean, x = 0.6, corps = 2, seat: string | null = null): Game => {
  made = 0; // (the fresh corps of two such games carry the same names)
  const g = startOpen(createGame(3, seat));
  const t = g.turn;
  if (!atWar(g, 'SOV', 'POL')) declareWar(g, 'SOV', 'POL');
  g.turn = t;
  for (const c of g.corps) if (c.nat === 'SOV' && !c.dead) c.str *= x;
  for (let k = 0; k < corps; k++) put(g, 'SOV', 'Gomel');
  put(g, 'POL', 'Polesie', 1);
  if (on) expect(setHitBack(g, true)).toBe(true);
  return g;
};

/** The first day's chart, nobody playing: Japan's front in China, on the far side, where an offensive is kept province by province. Japan's corps stand at 'x' of their strength, China's at 'y'. */
const china = (on: boolean, x = 0.75, y = 1): Game => {
  const g = startOpen(createGame(3, null));
  expect(atWar(g, 'JAP', 'CHN')).toBe(true);
  for (const c of g.corps) if (!c.dead) { if (c.nat === 'JAP') c.str *= x; if (c.nat === 'CHN') c.str *= y; }
  if (on) expect(setHitBack(g, true)).toBe(true);
  return g;
};
/** The widest front a country has against another. */
const widest = (g: Game, nat: string, foe: string): Front => fronts(g, nat, {}).filter((f) => f.enemies.includes(foe)).sort((a, b) => b.edge.length - a.edge.length)[0];

afterEach(() => { offensiveWatch.tell = null; hitBackWatch.tell = null; });

describe('Armies under attack hit back: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line changes with it', () => {
    const g = startOpen(createGame(3, null));
    expect(hitBackOn(g)).toBe(false);
    const quiet = hitBackHelp(g);
    expect(setHitBack(g, true)).toBe(true);
    expect(hitBackOn(g)).toBe(true);
    expect(hitBackHelp(g)).not.toBe(quiet);
    expect(setHitBack(g, false)).toBe(true);
    expect(g.flags.hitback).toBeUndefined();
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setHitBack(old, true)).toBe(false);
  });
});

describe('Armies under attack hit back: widen what works', () => {
  it('off, a front that reads under the mark to open stays quiet, however many places are weak', () => {
    const g = poland(false);
    const f = against(g, 'SOV', 'POL'), T = temper(g, 'SOV');
    expect(ownFront(g, f)).toBe(false);
    expect(f.ratio).toBeGreaterThan(T.persist);
    expect(f.ratio).toBeLessThan(T.attackAt);
    expect(thinPlaces(g, 'SOV', f, T.minOdds)).toBeGreaterThanOrEqual(HITBACK.places);
    const { told, ruled } = month(g, 'SOV');
    expect(told.find((e) => e.front.key === f.key)!.how).toBe('quiet');
    expect(ruled).toEqual([]);
    expect(g.flags['st:on:SOV:POL']).toBeUndefined();
  });

  it('on, the same staff opens its general offensive there, and keeps it as any other', () => {
    const g = poland(true);
    const f = against(g, 'SOV', 'POL');
    const { told, ruled } = month(g, 'SOV');
    expect(told.find((e) => e.front.key === f.key)!.how).toBe('thin');
    expect(ruled.map((e) => [e.nat, e.what, e.enemy])).toEqual([['SOV', 'opened', f.key]]);
    expect(ruled[0].places).toBeGreaterThanOrEqual(HITBACK.places);
    expect(ruled[0].ratio).toBeCloseTo(f.ratio, 6);
    expect(g.flags['st:on:SOV:POL']).toBe(g.turn);
    // (The next month it is an offensive already on: the rule has no more to say.)
    g.turn += 1;
    const next = month(g, 'SOV');
    expect(next.told.find((e) => e.front.key === f.key)!.how).toBe('fresh');
    expect(next.ruled).toEqual([]);
  });

  it('on, an offensive that could not be kept going is not opened: the reading under the mark to persist', () => {
    // The same three weak places, and four Polish corps in reserve behind them.
    const g = poland(true), T = temper(g, 'SOV');
    for (const at of ['Lublin', 'Lwow', 'Brest', 'Bialystok']) put(g, 'POL', at, 3);
    const f = against(g, 'SOV', 'POL');
    expect(thinPlaces(g, 'SOV', f, T.minOdds)).toBeGreaterThanOrEqual(HITBACK.places);
    expect(f.ratio).toBeLessThan(T.persist);
    const { told, ruled } = month(g, 'SOV');
    expect(told.every((e) => e.how === 'quiet')).toBe(true);
    expect(ruled).toEqual([]);
  });

  it('on, fewer than three weak places open nothing, though the reading would do', () => {
    // Every Soviet corps told to hold where it stands, all but those at Gomel.
    const g = poland(true), T = temper(g, 'SOV');
    for (const c of g.corps) if (c.nat === 'SOV' && !c.dead && g.regions[c.reg].name !== 'Gomel') c.hold = true;
    const f = against(g, 'SOV', 'POL');
    const seen = thinPlaces(g, 'SOV', f, T.minOdds);
    expect(seen).toBeGreaterThan(0);
    expect(seen).toBeLessThan(HITBACK.places);
    expect(f.ratio).toBeGreaterThan(T.persist);
    const { told, ruled } = month(g, 'SOV');
    expect(told.every((e) => e.how === 'quiet')).toBe(true);
    expect(ruled).toEqual([]);
  });

  it('on, a front in its rest after an offensive called off waits its rest out', () => {
    const g = poland(true);
    g.flags['st:rest:SOV:POL'] = g.turn + OPEN.rest;
    const { told, ruled } = month(g, 'SOV');
    expect(told.every((e) => e.how === 'quiet')).toBe(true);
    expect(ruled).toEqual([]);
    g.turn += OPEN.rest;
    expect(month(g, 'SOV').ruled.map((e) => e.what)).toEqual(['opened']);
  });

  it('each corps is counted at one place, and a place takes no more than it needs', () => {
    const g = poland(false);
    const f = against(g, 'SOV', 'POL'), T = temper(g, 'SOV');
    const many = thinPlaces(g, 'SOV', f, T.minOdds);
    expect(thinPlaces(g, 'SOV', f, T.minOdds, 2)).toBe(2);
    expect(thinPlaces(g, 'SOV', f, 99)).toBe(0);
    // One corps less at Gomel never makes more places, and nobody fit makes none.
    expect(thinPlaces(poland(false, 0.6, 1), 'SOV', against(poland(false, 0.6, 1), 'SOV', 'POL'), T.minOdds)).toBeLessThanOrEqual(many);
    for (const c of g.corps) if (c.nat === 'SOV') c.hold = true;
    expect(thinPlaces(g, 'SOV', f, T.minOdds)).toBe(0);
  });

  it('one corps that stands beside two weak places makes one of them, not both', () => {
    // At Zhitomir, beside Polesie and Volhynia; the rest of the Soviet line holds, and Poland's army is a shadow.
    const g = poland(false, 1, 0), T = temper(g, 'SOV');
    for (const c of g.corps) { if (c.nat === 'SOV') c.hold = true; if (c.nat === 'POL') c.str *= 0.05; }
    const f = against(g, 'SOV', 'POL');
    put(g, 'SOV', 'Zhitomir', 3);
    expect(thinPlaces(g, 'SOV', f, T.minOdds)).toBe(1);
    put(g, 'SOV', 'Zhitomir', 3);
    expect(thinPlaces(g, 'SOV', f, T.minOdds)).toBe(2);
  });

  it('on the far side the same, province by province: Japan in China', () => {
    const off = china(false), g = china(true);
    const f = widest(g, 'JAP', 'CHN'), T = temper(g, 'JAP');
    expect(ownFront(g, f)).toBe(true);
    expect(f.ratio).toBeGreaterThan(T.persist);
    expect(f.ratio).toBeLessThan(T.attackAt);
    const a = month(off, 'JAP'), b = month(g, 'JAP');
    expect(a.told.some((e) => e.how === 'thin')).toBe(false);
    expect(a.ruled).toEqual([]);
    const thin = b.told.filter((e) => e.how === 'thin');
    expect(thin.length).toBe(1);
    expect(thin[0].front.edge.length).toBe(f.edge.length);
    expect(b.ruled.map((e) => [e.nat, e.what])).toEqual([['JAP', 'opened']]);
  });

  it('on, a staff that opens no general offensive by its own odds opens none on the places it sees', () => {
    // China's staff has no mark of its own to open. Japan's army at a tenth: weak places all along the line.
    const g = china(true, 0.1);
    const f = widest(g, 'CHN', 'JAP'), T = temper(g, 'CHN');
    expect(T.attackAt).toBeGreaterThanOrEqual(50);
    expect(f.ratio).toBeGreaterThan(T.persist);
    expect(thinPlaces(g, 'CHN', f, T.minOdds)).toBeGreaterThanOrEqual(HITBACK.places);
    const { told, ruled } = month(g, 'CHN');
    expect(told.every((e) => e.how !== 'thin')).toBe(true);
    expect(ruled).toEqual([]);
  });

  it('on, where nothing qualifies a staff\'s month is the same month', () => {
    const off = poland(false, 0.3, 0), on = poland(true, 0.3, 0);
    for (let k = 0; k < 3; k++) {
      const a = month(off, 'SOV'), b = month(on, 'SOV');
      expect(b.told.map((e) => [e.how, e.was, e.now])).toEqual(a.told.map((e) => [e.how, e.was, e.now]));
      expect(b.ruled).toEqual([]);
      expect(st(on)).toEqual(st(off));
      off.turn += 1; on.turn += 1;
    }
  });
});

describe('Armies under attack hit back: local attacks', () => {
  /** Notes that one country attacked another in the field this month, as a battle does. */
  const struck = (g: Game, by: string, whom: string, turn = g.turn): void => { g.nations[by].lastFight[whom] = turn; };

  it('off, a staff that has just been attacked waits for the front to go quiet', () => {
    const g = poland(false, 0.3, 0);
    struck(g, 'POL', 'SOV');
    expect(quietWith(g, 'SOV', 'POL')).toBe(0);
    expect(probing(g, 'SOV')).toBeNull();
  });

  it('on, it strikes back at once, at a quiet front\'s first odds and number, and only at who attacked it', () => {
    const g = poland(true, 0.3, 0);
    struck(g, 'POL', 'SOV');
    const t = g.turn;
    declareWar(g, 'SOV', 'ROM');
    g.turn = t;
    const P = probing(g, 'SOV')!;
    expect([...P.enemies]).toEqual(['POL']);
    expect([...P.hit!]).toEqual(['POL']);
    expect(P.odds).toBe(OPEN.impatience!.local![0]);
    expect(P.most).toBe(OPEN.impatience!.locals);
    expect(P.step).toBe(1);
  });

  it('on, a war nobody has begun to fight waits as before, and so does one this side opened', () => {
    const g = poland(true, 0.3, 0);
    expect(attackedBy(g, 'SOV', 'POL')).toBe(false);
    expect(probing(g, 'SOV')).toBeNull();
    // (The Soviet Union attacked Poland, not the other way round: Poland's staff hits back, the Soviet staff does not.)
    struck(g, 'SOV', 'POL');
    expect(probing(g, 'SOV')).toBeNull();
    expect([...probing(g, 'POL')!.hit!]).toContain('SOV');
  });

  it('on, a battle of an earlier war, before a peace, does not count', () => {
    const g = poland(true, 0.3, 0);
    g.turn = 30;
    struck(g, 'POL', 'SOV', 12);
    g.flags['war:SOV:POL'] = 28;
    expect(attackedBy(g, 'SOV', 'POL')).toBe(false);
    expect(probing(g, 'SOV')).toBeNull();
    struck(g, 'POL', 'SOV', 28);
    expect(attackedBy(g, 'SOV', 'POL')).toBe(true);
    expect(probing(g, 'SOV')).not.toBeNull();
  });

  it('on, the player\'s own country is never made to attack', () => {
    const g = poland(true, 0.3, 0, 'SOV');
    struck(g, 'POL', 'SOV');
    expect(attackedBy(g, 'SOV', 'POL')).toBe(true);
    expect(probing(g, 'SOV')).toBeNull();
  });

  it('a quiet front\'s own local attacks are not put down to the rule', () => {
    const g = poland(true, 0.3, 0);
    struck(g, 'POL', 'SOV');
    g.turn += OPEN.impatience!.after[0];
    const P = probing(g, 'SOV')!;
    expect([...P.enemies]).toEqual(['POL']);
    expect(P.hit).toBeUndefined();
  });

  it('on, the attack goes in the month the country is struck; off, none does', () => {
    const play = (on: boolean): { local: Ruled[]; fought: number | undefined } => {
      const g = poland(on, 0.3, 2);
      struck(g, 'POL', 'SOV');
      g.phase = g.order.indexOf('SOV');
      const local: Ruled[] = [];
      hitBackWatch.tell = (e) => { local.push(e); };
      stepAI(g);
      hitBackWatch.tell = null;
      return { local, fought: g.nations.SOV.lastFight.POL };
    };
    const off = play(false), on = play(true);
    expect(off.local).toEqual([]);
    expect(off.fought).toBeUndefined();
    expect(on.local.length).toBeGreaterThan(0);
    expect(on.local.length).toBeLessThanOrEqual(OPEN.impatience!.locals);
    expect(on.local.every((e) => e.nat === 'SOV' && e.what === 'local' && e.enemy === 'POL')).toBe(true);
    expect(on.fought).toBe(1);
  });

  it('the rule writes nothing of its own: a save differs by the switch alone until it acts', () => {
    const off = poland(false, 0.3, 0), on = poland(true, 0.3, 0);
    month(off, 'SOV'); month(on, 'SOV');
    probing(on, 'SOV');
    expect(saveGame(on)).not.toBe(saveGame(off));
    delete on.flags.hitback;
    expect(saveGame(on)).toBe(saveGame(off));
  });
});

describe('Armies under attack hit back: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(tc.view().hitback).toBe(false);
    const on = tc.act('hitbackrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Armies under attack hit back/);
    expect(tc.view().hitback).toBe(true);
    const off = tc.act('hitbackrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/waits nine quiet months/);
    expect(tc.view().hitback).toBe(false);
  });

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("hitback"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("hitbackrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("hitbackrule"), TEXT("Armies under attack hit back")');
    expect(pc).toContain('else if (Id == TEXT("hitbackrule"))');
    expect(pc).toContain('Now.bHitBack ? TEXT("ON") : TEXT("OFF"), Now.bHitBack');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bHitBack = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("hitback"), Out.bHitBack)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("hitbackrule"), TEXT("rivals") }');
    expect(readFileSync('unreal/TheaterCommand/Rules/campaign-bridge.ts', 'utf8')).toContain('hitbackrule: (s) => setHitBack(s, true),');
  });
});
