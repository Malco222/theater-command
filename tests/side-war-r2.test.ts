// Every front has a commander (release 2; the computer opponent thread's find of 25 December 2026: in four whole wars
// of eight, computer Germany left seven to nine corps in Norway from 1940 to its fall beside a brigade or two, once
// beside an empty town, because a staff runs one offensive a month and Norway's front was weighed as a stretch of the
// Russian one). src/campaign/sidewar.ts, ai.ts campaignMoves, sideMonth, armyApart and comeHome, staff.ts lodgment,
// behind g.flags.sidewar. The gate: off, nothing is read and nothing written. On, an army that stands apart from home
// on Europe's chart fights its own front whatever the main army does, and is fetched home, and fed no more, once its
// own war is won. It must not fire for an army a road joins to home, a pocket close to home, a small force beside a
// great ally's army, ground overseas that has a staff already, nor for the player's country. The states are set by
// hand on the first day's chart, on the whole world; a month or two is played, no war.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { aside, attackWatch } from '../src/campaign/ai';
import { addCorps, atWar, createGame, declareWar } from '../src/campaign/game';
import { sailReach, sailWay, seaPath } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { SIDEWAR, SIDE_FIRST, homeFaces, setSideWar, sideArmies, sideWarHelp, sideWarOn, sideWarWatch, spareIn, type SideArmy } from '../src/campaign/sidewar';
import { fronts, lodgment, startOpen } from '../src/campaign/staff';
import { current, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = { turn: number; nat: string; army: SideArmy; posture: string; name: string; home: number };

const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
let made = 0;
/** Fresh infantry corps of a country set down in a province, free to move. */
const put = (g: Game, nat: string, where: string, corps = 1, divs = 3): Corps[] => Array.from({ length: corps }, () => {
  const c = addCorps(g, nat, `side war test ${++made}`, 'inf', divs, where, {});
  c.hold = false;
  return c;
});
const war = (g: Game, a: string, b: string): void => { const t = g.turn; if (!atWar(g, a, b)) declareWar(g, a, b); g.turn = t; };
const give = (g: Game, nat: string, names: string[]): void => { for (const x of names) { const r = at(g, x); r.ctrl = nat; r.cap = false; } };
const clear = (g: Game, nat: string, on: (r: Region) => boolean): void => { for (const c of g.corps) if (c.nat === nat && !c.dead && on(g.regions[c.reg])) c.dead = true; for (const r of g.regions) r.units = r.units.filter((u) => !u.dead); g.corps = g.corps.filter((c) => !c.dead); };
const SOUTH = ['Oslo', 'Sorlandet', 'Bergen', 'Oppland'], NORTH = ['Trondheim', 'Nordland', 'Narvik', 'Finnmark'];
const armies = (g: Game, nat: string): SideArmy[] => sideArmies(g, nat, (r) => aside(g, r, nat));

/**
 * The first day's chart, nobody playing, Germany at war with Poland, Britain and France. Germany has landed in Norway
 * and holds the south with 'corps' corps of three divisions; one weak Norwegian division is left, at Trondheim.
 */
const norway = (on: boolean, corps = 4, seat: string | null = null): Game => {
  made = 0;
  const g = startOpen(createGame(3, seat));
  war(g, 'GER', 'NOR');
  clear(g, 'NOR', () => true);
  give(g, 'GER', SOUTH);
  for (let k = 0; k < corps; k++) put(g, 'GER', SOUTH[k % SOUTH.length]);
  put(g, 'NOR', 'Trondheim', 1, 1);
  if (on) expect(setSideWar(g, true)).toBe(true);
  return g;
};
/** The same with Norway beaten and the Red Army, at war with Germany, in Finland; 'x' the strength left to the German army at home. */
const beaten = (on: boolean, x: number, corps = 7): Game => {
  const g = norway(on, corps);
  clear(g, 'NOR', () => true);
  give(g, 'GER', NORTH);
  war(g, 'GER', 'SOV');
  // (Poland is beaten as well: the army at home stands on the Soviet border.)
  clear(g, 'FIN', () => true); clear(g, 'POL', () => true);
  for (const r of g.regions) if (r.owner === 'FIN') r.ctrl = 'SOV'; else if (r.owner === 'POL') r.ctrl = 'GER';
  for (const c of g.corps) if (c.nat === 'GER' && !c.dead && !c.name.startsWith('side war')) c.str *= x;
  return g;
};
/** One country's month, and what was told in it. */
const month = (g: Game, nat: string): { told: Told[]; hit: string[] } => {
  const told: Told[] = [], hit: string[] = [];
  sideWarWatch.tell = (e) => { if (e.nat === nat) told.push(e); };
  attackWatch.tell = (e) => { if (e.nat === nat && e.target && e.sent) hit.push(e.target.name); };
  for (let k = 0; k < 400 && current(g) !== nat; k++) stepAI(g);
  expect(current(g)).toBe(nat);
  stepAI(g);
  sideWarWatch.tell = null; attackWatch.tell = null;
  return { told, hit };
};
const memory = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('sidewar:') || /:t9\d$/.test(k));

afterEach(() => { sideWarWatch.tell = null; attackWatch.tell = null; });

describe('Every front has a commander: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and the Options line changes with it', () => {
    const g = startOpen(createGame(3, null));
    expect(sideWarOn(g)).toBe(false);
    const quiet = sideWarHelp(g);
    expect(setSideWar(g, true)).toBe(true);
    expect(sideWarOn(g)).toBe(true);
    expect(sideWarHelp(g)).not.toBe(quiet);
    expect(setSideWar(g, false)).toBe(true);
    expect(g.flags.sidewar).toBeUndefined();
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setSideWar(old, true)).toBe(false);
  });

  it('off, it finds no army and writes nothing', () => {
    const g = norway(false);
    const before = saveGame(g);
    expect(armies(g, 'GER')).toEqual([]);
    expect(saveGame(g)).toBe(before);
    month(g, 'GER');
    expect(memory(g)).toEqual([]);
  });

  it('switched off again, the save is the one of a campaign that never had it', () => {
    const plain = norway(false), g = norway(true);
    expect(armies(g, 'GER')).toHaveLength(1);
    expect(memory(g).length).toBeGreaterThan(0);
    expect(setSideWar(g, false)).toBe(true);
    expect(memory(g)).toEqual([]);
    expect(saveGame(g)).toBe(saveGame(plain));
  });

  it('is in the ship list switched on (Brian\'s pick of 25 December 2026), on the Options shelf of the rivals, and answers its act', () => {
    const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8') as string;
    expect(cpp).toMatch(/\{ TEXT\("sidewar"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("sidewarrule"\), true,/);
    const shelf = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignOptionShelves.h', 'utf8') as string;
    expect(shelf).toContain('{ TEXT("sidewarrule"), TEXT("rivals") }');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().sidewar).toBe(false);
    expect(TC().act('sidewarrule:on').ok).toBe(true);
    expect(TC().view().sidewar).toBe(true);
    expect(TC().act('sidewarrule:off').ok).toBe(true);
    expect(TC().view().sidewar).toBe(false);
  });
});

describe('Every front has a commander: which army stands apart', () => {
  it('an army across the water that touches an enemy, with its own ground and the enemy\'s before it', () => {
    const g = norway(true), [a, ...more] = armies(g, 'GER');
    expect(more).toEqual([]);
    expect(a.slot).toBe(0);
    expect(a.idle).toBe(false);
    expect(a.done).toBe(false);
    expect([...a.ground].map((id) => g.regions[id].name).sort()).toEqual([...SOUTH, ...NORTH].sort());
  });

  it('it keeps its number from month to month, and the place it is known by', () => {
    const g = norway(true);
    armies(g, 'GER');
    const known = g.flags['sidewar:GER:0'];
    expect(SOUTH).toContain(g.regions[known - 1].name);
    const again = loadGame(saveGame(g))!;
    expect(armies(again, 'GER')[0].slot).toBe(0);
    expect(again.flags['sidewar:GER:0']).toBe(known);
  });

  it('not one with fewer divisions than the rule asks', () => {
    const g = norway(true, 1);
    expect(SIDEWAR.least).toBeGreaterThan(3);
    expect(armies(g, 'GER')).toEqual([]);
  });

  it('not one that friendly ground joins to home', () => {
    const g = norway(true);
    war(g, 'GER', 'SWE'); war(g, 'GER', 'DEN');
    for (const nat of ['SWE', 'DEN']) clear(g, nat, () => true);
    give(g, 'GER', ['Jutland', 'Zealand', 'Scania', 'Gothenburg']);
    expect(armies(g, 'GER')).toEqual([]);
  });

  it('nor a pocket a few marches from home over the ground the war is fought on, while a neutral\'s ground is no way', () => {
    const g = norway(true);
    expect(armies(g, 'GER')).toHaveLength(1); // (Sweden and Denmark lie between, at peace.)
    war(g, 'GER', 'SWE'); war(g, 'GER', 'DEN');
    expect(SIDEWAR.near).toBe(3); // (Schleswig, Jutland, Gothenburg, Oslo.)
    expect(armies(g, 'GER')).toEqual([]);
  });

  it('nor a small force beside a great ally\'s army, until most of that army is gone', () => {
    const g = startOpen(createGame(3, null));
    setSideWar(g, true);
    put(g, 'UK', 'Lille', 2);
    expect(armies(g, 'UK')).toEqual([]);
    for (const nat of ['FRA', 'BEL', 'NED']) clear(g, nat, () => true);
    const [a] = armies(g, 'UK');
    expect(a.ground.has(at(g, 'Lille').id)).toBe(true);
  });

  it('nor one on ground that has a staff already, nor on the far side of the world', () => {
    const g = startOpen(createGame(3, null));
    setSideWar(g, true);
    war(g, 'ITA', 'UK');
    for (const nat of ['ITA', 'UK', 'JAP', 'USA', 'CHN']) for (const a of sideArmies(g, nat, (r) => aside(g, r, nat))) for (const id of a.ground) {
      expect(aside(g, g.regions[id], nat)).toBe(false);
    }
    expect(armies(g, 'JAP')).toEqual([]);
  });

  it('nor the player\'s', () => {
    const g = norway(true, 4, 'GER');
    expect(armies(g, 'GER')).toEqual([]);
  });

  it('the front it stands on is no longer weighed with the main army\'s, however the enemy\'s ground hangs together', () => {
    // The Red Army in Finland touches Norway's north: one enemy ground from Oslo to the Black Sea.
    const joined = (on: boolean): Game => {
      const g = norway(on);
      war(g, 'GER', 'SOV');
      clear(g, 'FIN', () => true);
      for (const r of g.regions) if (r.owner === 'FIN') r.ctrl = 'SOV';
      return g;
    };
    const old = joined(false), oslo = at(old, 'Oppland').id;
    const f = fronts(old, 'GER', {}).find((x) => x.ours.includes(oslo))!;
    expect(f.enemies).toContain('SOV');
    const g = joined(true), [a] = armies(g, 'GER');
    const own = fronts(g, 'GER', { scope: a.ground }).filter((x) => x.ours.includes(oslo));
    expect(own).toHaveLength(1);
    expect(own[0].ratio).toBeGreaterThan(f.ratio * 2);
  });
});

describe('Every front has a commander: its month', () => {
  it('off, the army in Norway stands still while the war in Poland is on', () => {
    const g = norway(false), { hit } = month(g, 'GER');
    expect(hit.length).toBeGreaterThan(0); // (Poland)
    expect(hit).not.toContain('Trondheim');
    expect(at(g, 'Trondheim').ctrl).toBe('NOR');
  });

  it('on, it attacks its own enemy in the same month, and Poland is attacked as well', () => {
    const g = norway(true), { told, hit } = month(g, 'GER');
    expect(told.map((e) => e.army.slot)).toEqual([0]);
    expect(told[0].posture).toBe('attack');
    expect(hit).toContain('Trondheim');
    expect(hit.some((x) => at(g, x).owner === 'POL')).toBe(true);
  });

  it('the side staff keeps its own memory, apart from the main staff\'s', () => {
    const g = norway(true);
    month(g, 'GER');
    const mine = Object.keys(g.flags).filter((k) => k.endsWith(`:t${SIDE_FIRST}`));
    expect(mine.length).toBeGreaterThan(0);
    for (const k of mine) expect(k.split(':')[2]).toBe('GER');
  });

  it('no corps is left on hold by it', () => {
    const count = (g: Game): number => g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.hold).length;
    const off = norway(false), on = norway(true);
    month(off, 'GER'); month(on, 'GER');
    expect(count(on)).toBe(count(off));
  });

  it('a won war\'s army takes the empty provinces before it too', () => {
    const g = norway(true);
    clear(g, 'NOR', () => true);
    for (let m = 0; m < 3; m++) month(g, 'GER');
    expect(NORTH.filter((x) => at(g, x).ctrl === 'GER' || at(g, x).owner !== 'NOR').length).toBeGreaterThanOrEqual(2);
  });
});

describe('Every front has a commander: home when its war is won', () => {
  const landed = (g: Game): Corps[] => g.corps.filter((c) => c.name.startsWith('side war') && c.nat === 'GER' && !c.dead);
  const away = (g: Game): Corps[] => landed(g).filter((c) => g.regions[c.reg].owner !== 'NOR');

  it('its war is won when it touches no enemy but those the army at home fights by land', () => {
    expect(armies(norway(true), 'GER')[0].done).toBe(false);
    const g = beaten(true, 1);
    expect(homeFaces(g, 'GER').has('SOV')).toBe(true);
    expect(armies(g, 'GER')[0].done).toBe(true);
  });

  it('while the army at home is the weaker, ships bring back what the staff overseas can spare', () => {
    const g = beaten(true, 0.25), { told } = month(g, 'GER');
    const home = told.filter((e) => e.posture === 'home');
    expect(home).toHaveLength(1);
    expect(home[0].home).toBeGreaterThan(0);
    expect(away(g)).toHaveLength(home[0].home);
    for (const c of away(g)) expect(g.regions[c.reg].owner).toBe('GER');
    expect(landed(g).reduce((s, c) => s + (away(g).includes(c) ? 0 : c.divs), 0)).toBeGreaterThanOrEqual(SIDEWAR.stay);
  });

  it('off, nobody fetches them, nor on while the army at home is the stronger', () => {
    const off = beaten(false, 0.25);
    month(off, 'GER');
    expect(away(off)).toEqual([]);
    const strong = beaten(true, 1);
    for (const c of strong.corps) if (atWar(strong, c.nat, 'GER')) c.str *= 0.05; // (on every border, the French one too)
    expect(fronts(strong, 'GER', { skip: (r) => r.owner === 'NOR' || r.owner === 'FIN' }).every((f) => f.ratio >= SIDEWAR.need)).toBe(true);
    expect(month(strong, 'GER').told.filter((e) => e.posture === 'home')).toEqual([]);
  });

  it('nor while its own war goes on, however badly the army at home needs it', () => {
    const g = norway(true, 7);
    war(g, 'GER', 'SOV');
    for (const c of g.corps) if (c.nat === 'GER' && !c.dead && !c.name.startsWith('side war')) c.str *= 0.25;
    expect(month(g, 'GER').told.filter((e) => e.posture === 'home')).toEqual([]);
  });

  it('nor for a front across the sea: America\'s army in Cornwall is not shipped home because Japan is the stronger in Luzon', () => {
    // (26 December 2026: one whole war sent six American tank corps from Cornwall to Norfolk within four months while
    // others sailed from Philadelphia to Cornwall. Nobody's ground touches America's own.)
    const g = startOpen(createGame(3, null));
    made = 0;
    for (const e of ['GER', 'JAP']) for (const a of ['USA', 'UK']) war(g, e, a);
    g.nations.USA.align = 'allies';
    // (Shipped there by the ocean run, as its mark says: ai.ts ferry.)
    for (const c of put(g, 'USA', 'Cornwall', 4)) g.flags[`sf:${c.id}`] = 1;
    give(g, 'JAP', ['Aparri']);
    put(g, 'JAP', 'Aparri', 4);
    setSideWar(g, true);
    const mine = armies(g, 'USA').find((a) => a.ground.has(at(g, 'Cornwall').id))!;
    expect(mine.done).toBe(true);
    expect(homeFaces(g, 'USA').size).toBe(0);
    expect(fronts(g, 'USA', { skip: (r) => aside(g, r, 'USA') }).some((f) => f.ratio < SIDEWAR.need && f.enemies.includes('JAP'))).toBe(true);
    const { told } = month(g, 'USA');
    expect(told.filter((e) => e.posture === 'home')).toEqual([]);
    const sent = g.corps.filter((c) => c.name.startsWith('side war') && c.nat === 'USA' && !c.dead).map((c) => g.regions[c.reg]);
    expect(sent).toHaveLength(4);
    expect(sent.filter((r) => r.owner === 'USA' && !r.overseas).map((r) => r.name)).toEqual([]);
  });

  it('nor by a way round the world: with Gibraltar shut and the canal open, an army on Crete stays on Crete', () => {
    // (26 December 2026: with Gibraltar the enemy's and the canal the Axis's, one whole war carried a German mountain
    // corps "home" from Crete to New Caledonia, the first leg of a way round the world to Hamburg, where the island
    // staff landed it on Guadalcanal; another went from Malta to Medan. Home is a harbour a month's sailing reaches.)
    const g = startOpen(createGame(3, null));
    made = 0;
    expect(setSideWar(g, true)).toBe(true);
    war(g, 'GER', 'GRE'); war(g, 'GER', 'SOV');
    clear(g, 'GRE', () => true); clear(g, 'POL', () => true);
    for (const r of g.regions) if (r.owner === 'POL') r.ctrl = 'GER';
    give(g, 'GER', ['Crete']);
    const mine = put(g, 'GER', 'Crete', 5);
    for (const c of g.corps) if (c.nat === 'GER' && !c.dead && !c.name.startsWith('side war')) c.str *= 0.25;
    expect(armies(g, 'GER').map((a) => a.done)).toEqual([true]);
    // The canal is an ally's and the enemy's fleets are gone: the only way home is round Africa, longer than a month's sailing.
    at(g, 'Suez').ctrl = 'ITA';
    g.fleets = g.fleets.filter((f) => f.nat !== 'UK' && f.nat !== 'FRA');
    const crete = at(g, 'Crete'), hamburg = at(g, 'Hamburg');
    expect(seaPath(g, 'GER', crete, hamburg)!.length).toBeGreaterThan(sailReach(g, 'GER'));
    expect(sailWay(g, 'GER', crete, hamburg)).toBeNull();
    // (On the first day's chart British aircraft over Egypt and the North Sea still make that way too dangerous for
    // the rule; in the war that showed the fault they were gone. The rule's limit is lifted for the month.)
    const risk = SIDEWAR.risk;
    SIDEWAR.risk = 1;
    try { expect(month(g, 'GER').told.filter((e) => e.posture === 'home')).toEqual([]); } finally { SIDEWAR.risk = risk; }
    for (const c of mine) { expect(g.regions[c.reg].name).toBe('Crete'); expect(c.sail).toBeUndefined(); }
  });

  it('what it can spare is what stands above the enemy it knows of beside it, and above the least it keeps', () => {
    const g = beaten(true, 1), [a] = armies(g, 'GER');
    const free = spareIn(g, 'GER', null, a.ground);
    put(g, 'SOV', 'Petsamo', 2, 3);
    const watched = spareIn(g, 'GER', null, a.ground);
    expect(watched).toBeLessThan(free);
    expect(free).toBeLessThanOrEqual(21 - SIDEWAR.stay + 1e-9);
  });

  it('and it is fed no more as if it were a beachhead, though a beachhead whose war goes on still is', () => {
    const ask = (g: Game): boolean => { g.flags['st:lodged:GER'] = at(g, 'Oslo').id + 1; return lodgment(g, 'GER') !== null; };
    expect(ask(beaten(false, 1))).toBe(true);
    expect(ask(beaten(true, 1))).toBe(false);
    expect(ask(norway(true))).toBe(true);
  });
});
