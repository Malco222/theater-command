// Ships in harbour (release 2, src/campaign/berths.ts and berthsea.ts; built switched off on 22 December 2026 for
// Brian to choose). The fault: the computer's Japan opening its war on Pearl Harbor sank half of everything in the
// harbour, and the same half every war (3 or 4 battleships, every carrier there, 9 or 10 cruisers, 18 to 20
// destroyers). With the switch on a raid on a harbour goes for the big ships, each class has its own limit, each raid
// its own luck, and a computer's fleet waiting at a forward base in a tense peace spends some months at sea. Here: the
// switch and what it leaves alone when off; the law on made-up harbours over many draws (Pearl Harbor as the record
// had it, as the game has it, with the carriers in; a warned raid; a raid of Taranto's size); the luck (the war's
// seed, never the battle dice; a forecast at even luck); the fleets' month at sea (which fleets, how often, never a
// player's); the telling after a raid; the bridge; and the C++ rows that name it (NOT COMPILED where they were written).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import berthsData from '../data/campaign/berths.json';
import { CARRIERS, assessAir, forecastAir, shipHits, shipHitsBy, shipLaw, shipsInPort, type ShipLaw } from '../src/campaign/air';
import { ShipBook, shipPlace } from '../src/battle/air/ships';
import { BERTHS, berthsLaw, berthsOn, berthsSet, setBerths } from '../src/campaign/berths';
import { berthChance, berthCruise, berthWatched, berthsNews, berthsTold } from '../src/campaign/berthsea';
import { createGame, declareWar, headline } from '../src/campaign/game';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { atSea, navalUpkeep, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { Rng } from '../src/core/rng';
import type { AirReport, Fleet, Game, Ships } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): { berths: boolean };
  act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown;
} }).TC;

let world: string;
beforeAll(() => { const g = startOpen(createGame(17, null)); g.flags.hist = 3; world = saveGame(g); }, 300000);

/** The whole world in its first month, nobody seated, with America's two Pacific fleets lying at Pearl Harbor. */
function forward(): { g: Game; battle: Fleet; decks: Fleet; pearl: number } {
  const g = loadGame(world)!;
  const pearl = g.byName['Pearl Harbor'].id, sea = zoneOf(g, 'hawaii');
  const at = (name: string): Fleet => {
    const f = g.fleets.find((x) => x.nat === 'USA' && x.name === name)!;
    f.base = pearl; f.port = 'Pearl Harbor'; f.home = sea; f.zone = sea; f.station = sea; f.stance = 'port';
    return f;
  };
  return { g, battle: at('Pacific Fleet'), decks: at('Pacific Carrier Fleet'), pearl };
}

/** Japan at war with America, its carrier fleet at sea off Hawaii: the strike wing that can raid Pearl Harbor. */
function strikers(g: Game): Game['airFleets'][number] {
  declareWar(g, 'JAP', 'USA');
  const mobile = g.fleets.filter((f) => f.nat === 'JAP').sort((a, b) => b.ships.cv - a.ships.cv)[0];
  mobile.zone = zoneOf(g, 'hawaii'); mobile.stance = 'patrol';
  return g.airFleets.find((f) => f.ship === mobile.id && f.kind === 'bmr')!;
}

const CLS = ['bb', 'cv', 'ca', 'dd'] as const;
const ships = (bb: number, cv: number, ca: number, dd: number): Ships => ({ bb, cv, ca, dd, ss: 0 });
/** A raid's law on a made-up harbour, as shipLaw makes it. */
const lawOf = (have: Ships, surprise: boolean, spoil = 0): ShipLaw =>
  ({ harbour: true, naval: 1, spoil, again: 1, found: 1, surprise, have, fleets: [{ id: 1, nat: 'X', name: 'Fleet', ships: have }] });
/** A war that is nothing but a seed and the switch: all the luck asks of it. */
const war = (seed: number, on = true): Game => ({ seed, turn: 27, flags: { open: 1, ...(on ? { berths: 1 } : {}) } }) as unknown as Game;
/** The ships sunk in each of `n` wars: the law with that war's luck, booked as fly() books it (whole ships, the odd fraction on a throw). */
function draws(have: Ships, through: number, surprise: boolean, spoil = 0, n = 200): Record<(typeof CLS)[number], number[]> {
  const out = { bb: [] as number[], cv: [] as number[], ca: [] as number[], dd: [] as number[] };
  for (let i = 0; i < n; i++) {
    const e = shipHitsBy({ ...lawOf(have, surprise, spoil), berths: berthsLaw(war(5000 + i), 'JAP', 915, [7, 8])! }, through), rng = new Rng(i * 7919 + 13);
    for (const c of CLS) out[c].push(Math.min(have[c], Math.floor(e.sunk[c]) + (rng.next() < e.sunk[c] % 1 ? 1 : 0)));
  }
  return out;
}
const at = (a: number[], p: number): number => [...a].sort((x, y) => x - y)[Math.min(a.length - 1, Math.floor(p * a.length))];
const mean = (a: number[]): number => a.reduce((s, x) => s + x, 0) / a.length;

describe('the switch', () => {
  it('is off in a new war: no raid carries the harbour\'s law, and the law of hits is the old one to the bit', () => {
    const { g } = forward();
    expect(berthsSet(g)).toBe(false);
    expect(berthsOn(g)).toBe(false);
    expect(berthsLaw(g, 'JAP', 915, [1])).toBeNull();
    const L = lawOf(ships(9, 3, 21, 54), true);
    expect('berths' in L).toBe(false);
    // The old law, written out: hit 0.04, the harbour's 1.5 and the surprise's 3, shared by aim x head count, capped at half.
    const S = CARRIERS.strike, H = CARRIERS.harbour;
    const old = (have: Ships, through: number, surprise: boolean): { sunk: Record<string, number>; count: number } => {
      const hits = through * S.hit * H.hit * (surprise ? H.surprise : 1);
      const weight = CLS.reduce((w, c) => w + have[c] * S.aim[c], 0), sunk: Record<string, number> = {};
      let count = 0;
      for (const c of CLS) { sunk[c] = Math.min(have[c], ((hits * have[c] * S.aim[c]) / weight) / S.takes[c]); count += sunk[c]; }
      const most = H.most * CLS.reduce((n, c) => n + have[c], 0);
      if (count > most) { for (const c of CLS) sunk[c] *= most / count; count = most; }
      return { sunk, count };
    };
    for (const [have, through, surprise] of [[ships(9, 3, 21, 54), 252, true], [ships(9, 0, 15, 40), 252, true], [ships(9, 3, 21, 54), 200, false], [ships(6, 0, 9, 20), 20, false]] as [Ships, number, boolean][]) {
      const e = shipHitsBy(lawOf(have, surprise), through), o = old(have, through, surprise);
      for (const c of CLS) expect(e.sunk[c]).toBe(o.sunk[c]);
      expect(e.count).toBe(o.count);
    }
    // (the fault itself: half of everything, cruisers and destroyers most of it, the same every war)
    const e = shipHitsBy(L, 252);
    expect(e.count).toBeGreaterThan(43);
    expect(e.count).toBeLessThanOrEqual(43.5);
    expect(e.sunk.ca + e.sunk.dd).toBeGreaterThan(30);
  });

  it('reads only in the grand campaign, and keeps nothing in the campaign but its own flag until a fleet sails or a raid is told', () => {
    const { g } = forward();
    const before = saveGame(g);
    expect(setBerths(g, true)).toBe(true);
    expect(berthsOn(g)).toBe(true);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('berths'))).toEqual(['berths']);
    const book = loadGame(saveGame(g))!; delete book.flags.open; expect(berthsOn(book)).toBe(false); expect(berthsLaw(book, 'JAP', 915, [1])).toBeNull();
    expect(setBerths(g, false)).toBe(false);
    expect(saveGame(g)).toBe(before);
  });

  it('a raid on a harbour carries the law only with the switch on, and never a strike on a fleet at sea', () => {
    const { g, pearl } = forward();
    const wing = strikers(g);
    const off = assessAir(g, [wing], 'harbour', pearl);
    expect(off.why).toBeNull();
    expect(off.surprise).toBe(true);
    expect(off.berths).toBeUndefined();
    expect('berths' in shipLaw(off, 'harbour')).toBe(false);
    setBerths(g, true);
    const on = assessAir(g, [wing], 'harbour', pearl);
    expect(on.berths).toEqual(berthsLaw(g, 'JAP', pearl, [wing.id]));
    expect(shipLaw(on, 'harbour').berths).toEqual(on.berths);
    // (asked twice, the same raid: the forecast's assessment, the battle's and the booking's agree)
    expect(assessAir(g, [wing], 'harbour', pearl).berths).toEqual(on.berths);
    expect('berths' in shipLaw(on, 'fleet')).toBe(false);
  });
});

describe('the law: crews go for the big ships', () => {
  it('Pearl Harbor as the record had it (8 battleships, 8 cruisers, 30 destroyers, 250 bombers through, no warning): 3 to 5 battleships as a rule, few cruisers and destroyers', () => {
    const d = draws(ships(8, 0, 8, 30), 250, true);
    expect(at(d.bb, 0.5)).toBe(4);
    expect(at(d.bb, 0.1)).toBeGreaterThanOrEqual(3);
    expect(at(d.bb, 0.9)).toBeLessThanOrEqual(5);
    // a real spread from war to war, and never the whole line
    expect(new Set(d.bb).size).toBeGreaterThanOrEqual(4);
    expect(Math.max(...d.bb)).toBeLessThanOrEqual(6);
    expect(Math.min(...d.bb)).toBeGreaterThanOrEqual(1);
    expect(mean(d.ca)).toBeLessThan(1.6);
    expect(at(d.ca, 0.9)).toBeLessThanOrEqual(2);
    expect(mean(d.dd)).toBeGreaterThan(1.5);
    expect(mean(d.dd)).toBeLessThan(4);
    expect(at(d.dd, 0.9)).toBeLessThanOrEqual(5);
  });

  it('Pearl Harbor as the game has it, the carriers in (9 battleships, 3 carriers, 21 cruisers, 54 destroyers): carriers go down where carriers lie, and the count is no longer half of everything', () => {
    const have = ships(9, 3, 21, 54), d = draws(have, 240, true);
    expect(at(d.bb, 0.5)).toBeGreaterThanOrEqual(3);
    expect(at(d.bb, 0.5)).toBeLessThanOrEqual(5);
    expect(mean(d.cv)).toBeGreaterThan(1.2);
    expect(Math.max(...d.cv)).toBe(3);
    expect(Math.min(...d.cv)).toBeLessThan(3);
    expect(at(d.ca, 0.9)).toBeLessThanOrEqual(4);
    expect(at(d.dd, 0.9)).toBeLessThanOrEqual(6);
    const all = d.bb.map((x, i) => x + d.cv[i] + d.ca[i] + d.dd[i]);
    expect(Math.max(...all)).toBeLessThan(22);
    // (before: 43.5 of the 87, every war)
    expect(shipHitsBy(lawOf(have, true), 240).count).toBeGreaterThan(40);
  });

  it('a warned raid stays about where it was: a battleship or two, a cruiser at most as a rule, a destroyer or two', () => {
    const have = ships(9, 0, 15, 40), d = draws(have, 200, false, 0.3);
    expect(mean(d.bb)).toBeGreaterThan(1);
    expect(mean(d.bb)).toBeLessThan(2.6);
    expect(at(d.bb, 0.9)).toBeLessThanOrEqual(3);
    expect(mean(d.ca)).toBeLessThan(1.2);
    expect(mean(d.dd)).toBeLessThan(2.2);
  });

  it('a raid of Taranto\'s size (20 bombers on 6 battleships, 9 cruisers, 20 destroyers) can sink a battleship, seldom two, and does not spend itself on destroyers', () => {
    const have = ships(6, 0, 9, 20);
    const warned = draws(have, 20, false), sudden = draws(have, 20, true);
    expect(mean(warned.bb)).toBeGreaterThan(0.3);
    expect(mean(warned.bb)).toBeLessThan(0.9);
    expect(Math.max(...warned.bb)).toBeLessThanOrEqual(2);
    expect(mean(sudden.bb)).toBeGreaterThan(0.7);
    expect(mean(sudden.bb)).toBeLessThan(1.6);
    expect(Math.max(...sudden.bb)).toBeLessThanOrEqual(3);
    expect(mean(warned.bb)).toBeGreaterThan(mean(warned.dd));
    // (before: 0.2 of a battleship and three times as many destroyers)
    const old = shipHitsBy(lawOf(have, false), 20);
    expect(old.sunk.bb).toBeLessThan(0.25);
    expect(old.sunk.dd).toBeGreaterThan(2 * old.sunk.bb);
  });

  it('more bombers never sink fewer ships, no class loses more than its limit, and submarines are not aimed at', () => {
    const have: Ships = { bb: 4, cv: 2, ca: 6, dd: 12, ss: 9 }, B = berthsLaw(war(1), 'UK', 3, [1], true)!;
    let last = 0;
    for (const through of [5, 20, 80, 320, 1280, 5000, 50000]) {
      const e = shipHitsBy({ ...lawOf(have, true), berths: B }, through);
      expect(e.count).toBeGreaterThanOrEqual(last);
      last = e.count;
      for (const c of CLS) expect(e.sunk[c]).toBeLessThanOrEqual(have[c] * BERTHS.harbour.most[c] + 1e-9);
      expect(e.sunk.ss).toBe(0);
    }
    expect(last).toBeCloseTo(4 * 0.75 + 2 * 0.9 + 6 * 0.5 + 12 * 0.4, 3);
  });
});

describe('the 3D air battle reads the same law', () => {
  it('the battle\'s own book of ships carries the harbour\'s law with the raid\'s luck, and sinks what the campaign will book', () => {
    const { g, pearl } = forward();
    const wing = strikers(g);
    expect('berths' in shipPlace(g, assessAir(g, [wing], 'harbour', pearl), 'harbour', pearl, 'JAP', { year: 1941, month: 11 }, { x: 0, y: 0 }, 0)!.law).toBe(false);
    setBerths(g, true);
    const a = assessAir(g, [wing], 'harbour', pearl);
    const P = shipPlace(g, a, 'harbour', pearl, 'JAP', { year: 1941, month: 11 }, { x: 0, y: 0 }, 0)!;
    expect(P.law.berths).toEqual(a.berths);
    const B = new ShipBook(P, new Rng(5), new Rng(6), 200);
    const dropped = 250, exp = shipHitsBy(P.law, dropped * P.mul);
    const down: Record<string, number> = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 };
    for (const n of B.drop(dropped, 'torpedo', 60)) if (n.what === 'air:ship-sunk') down[n.piece.cls]++;
    // each fleet's class goes down by the law's expectation against the battle's one throw: within a ship of it for each fleet
    for (const c of CLS) { expect(down[c]).toBeGreaterThanOrEqual(Math.floor(exp.sunk[c]) - 1); expect(down[c]).toBeLessThanOrEqual(Math.ceil(exp.sunk[c]) + P.law.fleets.length); }
    expect(down.bb).toBeGreaterThanOrEqual(1);
    expect(down.ca + down.dd).toBeLessThan(15);
  });
});

describe('the luck', () => {
  it('comes from the war\'s seed, the month, the harbour and the groups that fly: the same raid is the same, another war\'s is another', () => {
    const a = berthsLaw(war(3), 'JAP', 915, [8, 7])!, b = berthsLaw(war(3), 'JAP', 915, [7, 8])!;
    expect(a).toEqual(b);
    expect(berthsLaw(war(4), 'JAP', 915, [7, 8])!.luck).not.toEqual(a.luck);
    expect(berthsLaw(war(3), 'JAP', 914, [7, 8])!.luck).not.toEqual(a.luck);
    expect(berthsLaw(war(3), 'JAP', 915, [7])!.luck).not.toEqual(a.luck);
    const later = war(3); later.turn = 28;
    expect(berthsLaw(later, 'JAP', 915, [7, 8])!.luck).not.toEqual(a.luck);
    const L = BERTHS.harbour.luck;
    for (let s = 0; s < 300; s++) for (const c of CLS) { const x = berthsLaw(war(s), 'JAP', 915, [1])!.luck[c]; expect(x).toBeGreaterThanOrEqual(L.least); expect(x).toBeLessThanOrEqual(L.most); }
    expect(berthsLaw(war(3), 'JAP', 915, [7, 8], true)!.luck).toEqual({ bb: 1, cv: 1, ca: 1, dd: 1, ss: 1 });
  });

  it('never touches the battle dice, and a forecast is made at even luck', () => {
    const { g, pearl } = forward();
    const wing = strikers(g);
    setBerths(g, true);
    const dice = JSON.stringify(g.rng), flags = JSON.stringify(g.flags);
    const a = assessAir(g, [wing], 'harbour', pearl);
    expect(a.why).toBeNull();
    expect(JSON.stringify(g.rng)).toBe(dice);
    expect(JSON.stringify(g.flags)).toBe(flags);
    const fc = forecastAir(g, a, 'harbour', pearl);
    const even = shipHits({ ...a, berths: berthsLaw(g, 'JAP', pearl, [wing.id], true)! }, 'harbour', fc.hits! / (CARRIERS.strike.hit * CARRIERS.harbour.hit * (a.surprise ? CARRIERS.harbour.surprise : 1) * (1 - a.spoil) * a.naval * a.again));
    for (const c of CLS) expect(fc.ships![c]).toBeCloseTo(even.sunk[c], 9);
    // (and the luck it is flown with is another matter)
    expect(a.berths!.luck).not.toEqual({ bb: 1, cv: 1, ca: 1, dd: 1, ss: 1 });
  });
});

describe('a fleet\'s month at sea in a tense peace', () => {
  it('reads America\'s Pacific fleets at Pearl Harbor against Japan, by what is on the map: carriers one month in two, the battle fleet one in five', () => {
    const { g, battle, decks } = forward();
    expect(berthChance(g, decks)).toBeNull();
    setBerths(g, true);
    expect(berthWatched(g, decks).map((n) => n.id)).toEqual(['JAP']);
    expect(berthChance(g, decks)).toMatchObject({ chance: BERTHS.sea.chance.cv, oil: false, seen: false });
    expect(berthChance(g, battle)).toMatchObject({ chance: BERTHS.sea.chance.bb, oil: false, seen: false });
    let cv = 0, bb = 0, both = 0;
    const seas = new Set<number>(), posts = new Set<string>();
    for (let t = 1; t <= 400; t++) {
      g.turn = t;
      const a = berthCruise(g, decks)!, b = berthCruise(g, battle)!;
      if (a.z >= 0) { cv++; seas.add(a.z); expect(g.flags[`berths:out:${decks.id}`]).toBe(t); const to = g.flags[`berths:why:${decks.id}`]; if (to >= 0) posts.add(g.regions[to].name); }
      else expect(g.flags[`berths:out:${decks.id}`]).toBeUndefined();
      // (a battle fleet ferries nothing)
      if (b.z >= 0) expect(g.flags[`berths:why:${battle.id}`]).toBe(-1);
      if (b.z >= 0) bb++;
      if (a.z >= 0 && b.z >= 0) both++;
    }
    expect(cv / 400).toBeGreaterThan(0.42); expect(cv / 400).toBeLessThan(0.58);
    expect(bb / 400).toBeGreaterThan(0.14); expect(bb / 400).toBeLessThan(0.26);
    expect(both).toBeGreaterThan(0);
    // off no shore of Japan's, and never far: its own waters and the seas next to them
    for (const z of seas) expect(g.seas[z].coast.some((id) => g.regions[id].ctrl === 'JAP')).toBe(false);
    expect(seas.size).toBeGreaterThanOrEqual(2);
    // the carriers ferry aircraft to America's own island outposts, some months
    expect(posts.size).toBeGreaterThanOrEqual(1);
    expect([...posts]).toContain('Midway');
    for (const name of posts) { const r = g.byName[name]; expect(r.ctrl).toBe('USA'); expect(r.nb.length === 0 || r.overseas).toBe(true); expect(name).not.toBe('Pearl Harbor'); }
  });

  it('does not read a fleet far from any such power, a navy with nothing to watch, a player\'s country, or a fleet without battleships or carriers', () => {
    const g = loadGame(world)!;
    setBerths(g, true);
    const decks = g.fleets.find((x) => x.nat === 'USA' && x.name === 'Pacific Carrier Fleet')!;
    // (at San Diego, as the war opens: no harbour of Japan's within three seas)
    expect(decks.port).toBe('San Diego');
    expect(berthWatched(g, decks)).toEqual([]);
    expect(berthCruise(g, decks)).toBeNull();
    const f = forward(); setBerths(f.g, true);
    // Japan watches nobody here: America has taken no ground. And a navy whose staff has a war of its own still to
    // open is preparing, not waiting: none of Japan's fleets is read while its strike south is unopened.
    for (const x of f.g.fleets.filter((y) => y.nat === 'JAP')) { expect(berthWatched(f.g, x).map((n) => n.id)).not.toContain('USA'); expect(berthChance(f.g, x)).toBeNull(); }
    const boats = f.g.fleets.find((x) => x.nat === 'USA' && x.ships.bb + x.ships.cv === 0 && x.ships.ss > 0);
    if (boats) expect(berthChance(f.g, boats)).toBeNull();
    f.g.human = 'USA';
    expect(berthChance(f.g, f.decks)).toBeNull();
    expect(berthCruise(f.g, f.battle)).toBeNull();
    f.g.human = 'JAP';
    expect(berthChance(f.g, f.decks)).not.toBeNull();
    // at war with the power it watched, it is its admiral's
    declareWar(f.g, 'JAP', 'USA');
    expect(berthChance(f.g, f.decks)).toBeNull();
  });

  it('is a real change of place: the month it is out the fleet is at sea, not in the harbour for a raid, and back the month after it stays in', () => {
    const { g, battle, decks, pearl } = forward();
    setBerths(g, true);
    let out = 0, home = 0;
    for (let t = 2; t <= 60 && (!out || !home); t++) {
      g.turn = t;
      const goes = berthCruise(loadGame(saveGame(g))!, g.fleets.find((x) => x.id === decks.id)!)!.z >= 0;
      navalUpkeep(g, 'USA');
      expect(atSea(decks)).toBe(goes);
      expect(decks.cruised).toBe(goes ? t : undefined);
      expect(shipsInPort(g, pearl, 'USA').length).toBe(0);
      const inPort = g.fleets.filter((x) => x.base === pearl && !atSea(x) && x.ships.bb + x.ships.cv > 0).map((x) => x.name);
      expect(inPort.includes(decks.name)).toBe(!goes);
      if (goes) out = t; else home = t;
    }
    expect(out).toBeGreaterThan(0);
    expect(home).toBeGreaterThan(0);
    expect(battle.base).toBe(pearl);
  });

  it('with the switch off the row\'s own month at sea is drawn as ever, and nothing of this is written', () => {
    const a = forward(), b = forward();
    for (let t = 2; t <= 12; t++) { a.g.turn = t; b.g.turn = t; navalUpkeep(a.g, 'USA'); setBerths(b.g, true); setBerths(b.g, false); navalUpkeep(b.g, 'USA'); }
    expect(saveGame(b.g)).toBe(saveGame(a.g));
    expect(Object.keys(a.g.flags).filter((k) => k.startsWith('berths'))).toEqual([]);
  });
});

describe('the telling', () => {
  const raid = (g: Game, pearl: number, id: number, found: Ships[]): AirReport => ({
    id, turn: g.turn, mission: 'harbour', region: pearl, zone: -1, place: 'Pearl Harbor', attNat: 'JAP', defNat: 'USA', att: [], def: [], lines: [], odds: 9,
    level: 'Decisive victory', won: true, sky: false, hold: 0, result: '', ships: found.map((s) => ({ nat: 'USA', fleet: 'Pacific Fleet', admiral: null, ships: s, sunk: ships(0, 0, 0, 0) })),
  }) as unknown as AirReport;

  it('a raid that missed the carriers says so once, in plain words, to their country and to the raider', () => {
    const { g, battle, decks, pearl } = forward();
    setBerths(g, true);
    g.turn = 5;
    while (berthCruise(g, decks)!.z < 0) g.turn++;
    const z = berthCruise(g, decks)!.z;
    decks.zone = z; decks.stance = 'patrol'; decks.cruised = g.turn;
    declareWar(g, 'JAP', 'USA');
    g.airReports.push(raid(g, pearl, 9001, [{ ...battle.ships }]));
    const n = g.headlines.length;
    berthsTold(g);
    const told = g.headlines.slice(n).map((h) => [h.nat, h.text]);
    expect(told).toHaveLength(2);
    expect(told[0][0]).toBe('USA');
    expect(told[0][1]).toMatch(/^The Pacific Carrier Fleet was at sea when Pearl Harbor was raided, (ferrying aircraft to [A-Z][A-Za-z' -]+|on exercises (in|off) [A-Za-z' -]+)\. The raid did not find it\.$/);
    expect(told[1]).toEqual(['JAP', 'The raid on Pearl Harbor found no carriers there. The American carriers had put to sea.']);
    for (const [, text] of told) expect(text).not.toMatch(/berths|\bflag|\b(USA|JAP)\b|undefined|NaN|\{|\u2014/);
    berthsTold(g);
    expect(g.headlines.length).toBe(n + 2);
    expect(g.flags['berths:seen']).toBe(9001);
  });

  it('the month card says it under the raid\'s own story, to the fleet\'s country and to the raider, and not a second time at its foot', () => {
    // (The Mac's pictures of 24 December 2026: "Six battleships, 2 cruisers and 5 destroyers of the Pacific Fleet are
    // sunk at anchor." stood alone on America's card. The carriers' line was written, but as one of a dozen lines of
    // small news in a month whose card has room for three.)
    const { g, battle, decks, pearl } = forward();
    setBerths(g, true);
    g.turn = 5;
    while (berthCruise(g, decks)!.z < 0) g.turn++;
    decks.zone = berthCruise(g, decks)!.z; decks.stance = 'patrol'; decks.cruised = g.turn;
    declareWar(g, 'JAP', 'USA');
    const markUs = monthMark(g, 'USA'), markThem = monthMark(g, 'JAP');
    const rep = raid(g, pearl, 9001, [{ ...battle.ships }]);
    (rep as { result: string }).result = 'Six battleships of the Pacific Fleet are sunk at anchor.';
    g.airReports.push(rep);
    // (small news of the same month, as a great raid's month has: the foot has room for three)
    for (let k = 0; k < 6; k++) headline(g, 'info', `A new formation, number ${k + 1}, joins your army at no cost to you.`, 'USA', pearl);
    berthsTold(g);
    const own = berthsNews(g.headlines, 'USA', pearl), theirs = berthsNews(g.headlines, 'JAP', pearl);
    expect(own).toHaveLength(1);
    expect(theirs).toHaveLength(1);
    expect(berthsNews(g.headlines, 'USA', pearl + 1)).toHaveLength(0);
    const us = monthCard(g, markUs, 'USA');
    expect(us.lead?.head).toBe('Pearl Harbor is bombed');
    expect(us.lead?.follows).toBe(`Six battleships of the Pacific Fleet are sunk at anchor. ${own[0].text}`);
    expect(JSON.stringify({ ...us, lead: null }).includes('was at sea when')).toBe(false);
    const them = monthCard(g, markThem, 'JAP');
    expect(them.lead?.follows).toBe('Six battleships of the Pacific Fleet are sunk at anchor. The raid on Pearl Harbor found no carriers there. The American carriers had put to sea.');
    // (with the switch off nothing was told, and the story is the raid's own sentence)
    const off = forward();
    declareWar(off.g, 'JAP', 'USA');
    const mark = monthMark(off.g, 'USA');
    const plain = raid(off.g, off.pearl, 9001, [{ ...off.battle.ships }]);
    (plain as { result: string }).result = 'Six battleships of the Pacific Fleet are sunk at anchor.';
    off.g.airReports.push(plain);
    berthsTold(off.g);
    expect(monthCard(off.g, mark, 'USA').lead?.follows).toBe('Six battleships of the Pacific Fleet are sunk at anchor.');
  });

  it('says nothing where every fleet lay in harbour, and nothing at all with the switch off', () => {
    const { g, battle, decks, pearl } = forward();
    declareWar(g, 'JAP', 'USA');
    g.airReports.push(raid(g, pearl, 9001, [{ ...battle.ships }, { ...decks.ships }]));
    const n = g.headlines.length, flags = JSON.stringify(g.flags);
    berthsTold(g);
    expect(g.headlines.length).toBe(n);
    expect(JSON.stringify(g.flags)).toBe(flags);
    setBerths(g, true);
    berthsTold(g);
    expect(g.headlines.length).toBe(n);
  });
});

describe('the bridge', () => {
  it('act berthsrule:on and :off switch it in any month, and say what it does in plain words', () => {
    TC.load(world);
    const before = TC.save().text;
    expect(TC.view().berths).toBe(false);
    const on = TC.act('berthsrule:on');
    expect(on).toMatchObject({ ok: true, note: BERTHS.says.on });
    expect(TC.view().berths).toBe(true);
    expect(berthsSet(loadGame(TC.save().text)!)).toBe(true);
    const off = TC.act('berthsrule:off');
    expect(off).toMatchObject({ ok: true, note: BERTHS.says.off });
    expect(TC.view().berths).toBe(false);
    expect(TC.save().text).toBe(before);
    for (const note of [on.note, off.note]) expect(note).not.toMatch(/berths|\bflag|\b(USA|JAP)\b|undefined|NaN|\u2014/);
  });

  it('the ship list\'s road switches it on for a new war when its row is turned on', () => {
    TC.load(world);
    TC.r2Ship(['berthsrule']);
    expect(TC.view().berths).toBe(true);
    TC.load(world);
    TC.r2Ship(['rousedrule']);
    expect(TC.view().berths).toBe(false);
  });
});

describe('the words and the C++ rows', () => {
  it('every sentence the player reads is in the data file, with no jargon and no dash', () => {
    const D = berthsData as unknown as { _about: Record<string, string>; says: Record<string, unknown> };
    expect(BERTHS.says.on).toMatch(/^Ships in harbour is on\. /);
    expect(BERTHS.says.off).toMatch(/^Ships in harbour is off: /);
    expect(D._about.what).toContain('\'berthsrule:on\'');
    const all = JSON.stringify(D.says);
    expect(all).not.toMatch(/\u2014|\u2013|shipHits|ShipLaw|\bflag\b/);
  });

  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("berths"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("berthsrule"\), true, TEXT\("Ships in harbour [^"]*ON since 23 Dec 2026, Brian's pick of 23 Dec 2026 on a card[^)]*\)[^"]*NOT COMPILED[^"]*"\), false \},/);
    expect(pc).toMatch(/Add\(TEXT\("berthsrule"\), TEXT\("Ships in harbou?r"\)/); // (American on the screen: Tools/american)
    expect(pc).toContain('Now.bBerths ? TEXT("ON") : TEXT("OFF"), Now.bBerths);');
    expect(pc).toContain('Id == TEXT("berthsrule") ? Now.bBerths');
    expect(pc).toContain('|| Id == TEXT("berthsrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("berths"), Out.bBerths)');
    expect(cv).toContain('bool bBerths = false;');
  });
});
