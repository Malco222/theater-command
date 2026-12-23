// Japan's war plans (release 2, src/campaign/roads.ts, data/campaign/roads.json; built switched off on 16 December
// 2026 for Brian to choose). Brian that day: "make sure japan attacks east and west and it changes game to game. i
// don't want it to become repetitive", "i want countries to be oppertunistic. if they see your bogged down in one
// thearter they might try and take advantage of it else where". Until now the computer's Japan had one great choice,
// the strike south on America, Britain and the Dutch together, and one cause for it, the oil freeze. With the switch
// on, at a stop of the history dial that keeps no book, on the whole-world map, a Japan the computer runs weighs four
// roads each month from the map and a lean drawn from the war's seed.
//
// Here, on made-up maps (the wars themselves are far-roads-war-r2 and far-roads-same-save-r2): the switch (act
// 'roadsrule:on|off', the picture's field `roads`, the ship list's road); where it reads and where it does not (stops
// 1 and 2, a player's Japan, every other staff); the one reading of "tied down elsewhere"; the lean, drawn once a war
// and the same for the same seed, and the spread of the favoured road on one map; what each road cuts the strike
// south to, and what the road west changes in its fronts; the second blow, which waits for a cause and for its
// forces and falls at once on a country at war with Japan already; the news line; the words; and the C++ rows that
// name it (NOT COMPILED where they were written), with the ship list's row shipping OFF.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import roadsData from '../data/campaign/roads.json';
import { atWar, createGame, declareWar, headline } from '../src/campaign/game';
import { planFronts } from '../src/campaign/planfronts';
import { ROADS, busyElsewhere, leanOf, roadAt, roadTaken, roadTerms, roadWay, roadWeight, roadsMonth, roadsOn, roadsSet, roadsTold, roadsWeighed, secondAt, setRoads, type Terms } from '../src/campaign/roads';
import { loadGame, saveGame } from '../src/campaign/save';
import { asGoes, ops, startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): { roads: boolean };
  act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown;
} }).TC;

/** A grand campaign on the whole world at the free stop, nobody seated, in its first month. */
let base: string;
beforeAll(() => { base = saveGame(startOpen(createGame(17, null))); }, 300000);
const war = (on = true): Game => { const g = loadGame(base)!; if (on) setRoads(g, true); return g; };
const south = () => ops('JAP').find((o) => o.id === 'south')!;
const road = (id: string) => ROADS.roads.find((r) => r.id === id)!;
/** The war as it would stand had Japan taken road `id` this month (its flags, as roads.ts keeps them). */
function taken(id: string, g = war()): Game {
  g.flags['roads:road'] = ROADS.roads.findIndex((r) => r.id === id) + 1;
  g.flags['roads:at'] = g.turn;
  return g;
}
const none: Terms = { oil: 0, britainBusy: 0, americaBusy: 0, orphan: 0, china: 0, patience: 0, axisBritain: 0, axisAmerica: 0, drag: 0 };

describe('the switch', () => {
  it('is off in a new war: nothing is read, and the staff\'s month is the readiness test\'s as before', () => {
    const g = war(false), before = saveGame(g);
    expect(roadsSet(g)).toBe(false);
    expect(roadsOn(g)).toBe(false);
    expect(roadsWeighed(g, 'JAP')).toBeNull();
    expect(roadsMonth(g, 'JAP')).toBe(false);
    expect(roadTaken(g)).toBeNull();
    expect(roadWay(g, 'JAP', south())).toBeNull();
    expect(saveGame(g)).toBe(before);
  });

  it('switched on it reads at the stops that keep no book, on the whole-world map, and at stops 1 and 2 not at all', () => {
    for (const stop of [3, 4, 5]) {
      const g = war(); g.flags.hist = stop;
      expect(roadsOn(g), `stop ${stop}`).toBe(true);
      expect(roadsWeighed(g, 'JAP')?.roads.map((x) => x.road.id), `stop ${stop}`).toEqual(['all', 'south', 'east', 'west']);
      expect(roadsMonth(g, 'JAP'), `stop ${stop}`).toBe(true);
    }
    for (const stop of [1, 2]) {
      const g = war(); g.flags.hist = stop;
      const before = saveGame(g);
      expect(roadsSet(g)).toBe(true);
      expect(roadsOn(g), `stop ${stop}`).toBe(false);
      expect(roadsWeighed(g, 'JAP'), `stop ${stop}`).toBeNull();
      expect(roadsMonth(g, 'JAP'), `stop ${stop}`).toBe(false);
      // (Even with a road's flags in the save, nothing of it is read where the book is kept: the cut is history's.)
      expect(saveGame(g)).toBe(before);
    }
  });

  it('binds no player\'s Japan and no other staff', () => {
    const g = war(); g.human = 'JAP';
    expect(roadsWeighed(g, 'JAP')).toBeNull();
    expect(roadsMonth(g, 'JAP')).toBe(false);
    const was = JSON.stringify(asGoes(g, 'JAP', south()));
    taken('south', g);
    expect(roadTaken(g)).toBeNull();
    expect(roadWay(g, 'JAP', south())).toBeNull();
    expect(JSON.stringify(asGoes(g, 'JAP', south()))).toBe(was);
    const h = war();
    for (const nat of ['GER', 'ITA', 'USA', 'UK', 'SOV']) { expect(roadsMonth(h, nat), nat).toBe(false); expect(roadsWeighed(h, nat), nat).toBeNull(); }
  });

  it('keeps nothing in the campaign but its own flag until a road is ready, and switched off the save is what it was', () => {
    const g = war(false), before = saveGame(g);
    setRoads(g, true);
    roadsWeighed(g, 'JAP'); roadTerms(g, 'JAP'); busyElsewhere(g, 'JAP', 'UK'); roadsMonth(g, 'JAP');
    expect(Object.keys(g.flags).filter((k) => k.startsWith('roads'))).toEqual(['roads']);
    expect(setRoads(g, false)).toBe(false);
    expect(saveGame(g)).toBe(before);
  });
});

describe('tied down elsewhere', () => {
  it('is a figure from 0 to 1 that changes nothing', () => {
    const g = war(), before = saveGame(g);
    for (const t of ['UK', 'USA', 'SOV', 'FRA', 'GER', 'CHN', 'NED']) { const x = busyElsewhere(g, 'JAP', t); expect(x, t).toBeGreaterThanOrEqual(0); expect(x, t).toBeLessThanOrEqual(1); }
    expect(saveGame(g)).toBe(before);
  });

  it('a country at peace is as tied down as the share of its army and ships that stands off the watcher\'s side of the world, no more', () => {
    const g = war();
    const U = g.nations.USA;
    for (const e of [...U.atWar]) { U.atWar.splice(U.atWar.indexOf(e), 1); const o = g.nations[e].atWar; o.splice(o.indexOf('USA'), 1); }
    const x = busyElsewhere(g, 'JAP', 'USA');
    expect(x).toBeGreaterThan(0);
    expect(x).toBeLessThanOrEqual(ROADS.busy.away);
  });

  it('a war with somebody else counts, a war with the watcher does not, and ground lost at home counts more', () => {
    const g = war();
    const quiet = busyElsewhere(g, 'JAP', 'USA');
    declareWar(g, 'JAP', 'USA');
    expect(busyElsewhere(g, 'JAP', 'USA')).toBeLessThanOrEqual(ROADS.busy.away);
    const h = war();
    if (!atWar(h, 'GER', 'USA')) declareWar(h, 'GER', 'USA');
    const fighting = busyElsewhere(h, 'JAP', 'USA');
    expect(fighting).toBeGreaterThanOrEqual(quiet + ROADS.busy.war - 1e-9);
    h.regions[h.nations.USA.capital].ctrl = 'GER';
    expect(busyElsewhere(h, 'JAP', 'USA')).toBeGreaterThan(fighting);
  });

  it('a fallen country is not read', () => {
    const g = war();
    g.nations.NED.alive = false;
    expect(busyElsewhere(g, 'JAP', 'NED')).toBe(0);
    expect(busyElsewhere(g, 'JAP', 'NOBODY')).toBe(0);
  });
});

describe('what the staff reads', () => {
  it('no oil runs down before a freeze, the Indies are orphaned once the Netherlands have fallen, and America\'s patience is read from its own count', () => {
    const g = war();
    const T = roadTerms(g, 'JAP');
    expect(T.oil).toBe(0);
    for (const v of Object.values(T)) { expect(v).toBeGreaterThanOrEqual(0); expect(v).toBeLessThanOrEqual(1); }
    g.nations.NED.alive = false; g.nations.NED.fellOn = { turn: g.turn, week: 0, to: 'GER' };
    expect(roadTerms(g, 'JAP').orphan).toBe(1);
    // (America's patience not read in this war: the data's middle figure. Read: its own count over a hundred.)
    delete g.flags.roused;
    expect(roadTerms(g, 'JAP').patience).toBe(ROADS.terms.patience.unread);
    g.flags.roused = 1; g.flags['roused:USA'] = 40;
    expect(roadTerms(g, 'JAP').patience).toBeCloseTo(0.4, 9);
    g.nations.USA.align = 'allies';
    expect(roadTerms(g, 'JAP').patience).toBe(1);
  });

  it('each reading moves the roads it should', () => {
    const g = war(), w = (id: string, T: Partial<Terms>): number => roadWeight(g, 'JAP', road(id), { ...none, ...T }, road(id).declare).want;
    // Oil running down pulls south and away from an America-first war that brings none.
    expect(w('south', { oil: 1 })).toBeGreaterThan(w('south', {}));
    expect(w('east', { oil: 1 })).toBeLessThan(w('east', {}));
    // Britain tied down opens the south and the west; China near breaking opens the west.
    expect(w('south', { britainBusy: 1 })).toBeGreaterThan(w('south', {}));
    expect(w('west', { britainBusy: 1 })).toBeGreaterThan(w('west', {}));
    expect(w('west', { china: 1 })).toBeGreaterThan(w('west', {}));
    // America busy elsewhere opens the east; America coming in anyway opens a war on all and closes the roads that leave it alone.
    expect(w('east', { americaBusy: 1 })).toBeGreaterThan(w('east', {}));
    expect(w('all', { patience: 1 })).toBeGreaterThan(w('all', {}));
    expect(w('south', { patience: 1 })).toBeLessThan(w('south', {}));
    expect(w('west', { patience: 1 })).toBeLessThan(w('west', {}));
    // A blow on an America still at peace with Japan's friends costs them: it weighs against the roads that strike America.
    expect(w('all', { drag: 1 })).toBeLessThan(w('all', {}));
    expect(w('east', { drag: 1 })).toBeLessThan(w('east', {}));
    expect(w('south', { drag: 1 })).toBe(w('south', {}));
    // Germany or Italy at war with the country the blow would draw away: support for a friend.
    expect(w('south', { axisBritain: 1 })).toBeGreaterThan(w('south', {}));
    expect(w('east', { axisAmerica: 1 })).toBeGreaterThan(w('east', {}));
    // (No weight is ever under zero.)
    for (const r of ROADS.roads) expect(w(r.id, { drag: 1, patience: 1, oil: 1, britainBusy: 1 })).toBeGreaterThanOrEqual(0);
  });

  it('with America and Britain in one alliance a road that leaves one of them out weighs less: the other is at war a month later', () => {
    const g = war();
    const free = roadWeight(g, 'JAP', road('south'), none, ['UK', 'NED']).want, whole = roadWeight(g, 'JAP', road('all'), none, ['USA', 'UK', 'NED']).want;
    g.nations.USA.align = g.nations.UK.align;
    expect(roadWeight(g, 'JAP', road('south'), none, ['UK', 'NED']).want).toBeCloseTo(free * ROADS.apart, 9);
    expect(roadWeight(g, 'JAP', road('all'), none, ['USA', 'UK', 'NED']).want).toBeCloseTo(whole, 9);
  });
});

describe('the lean', () => {
  it('is drawn once a war from the war\'s seed: the same seed the same lean, between the data\'s bounds', () => {
    const a = war(), b = war();
    for (const r of ROADS.roads) {
      const x = leanOf(a, 'JAP', r);
      expect(x).toBe(leanOf(b, 'JAP', r));
      expect(x).toBeGreaterThanOrEqual(ROADS.lean.low);
      expect(x).toBeLessThanOrEqual(ROADS.lean.high);
      a.turn += 7;
      expect(leanOf(a, 'JAP', r), 'the month does not move it').toBe(x);
      a.turn -= 7;
    }
  });

  /** On one map, the share of wars (of seeds) in which each road is the staff's favourite. */
  function spread(g: Game, N = 400): Record<string, number> {
    const count: Record<string, number> = {};
    for (let k = 1; k <= N; k++) {
      g.seed = k * 7919 + 13;
      const fav = roadsWeighed(g, 'JAP')!.roads.reduce((a, b) => (a.want >= b.want ? a : b));
      count[fav.road.id] = (count[fav.road.id] ?? 0) + 1 / N;
    }
    return count;
  }

  it('on one map the favoured road changes from war to war: all four are favoured in some wars, and none in more than three wars in five', () => {
    const count = spread(war());
    expect(Object.keys(count).sort()).toEqual(['all', 'east', 'south', 'west']);
    for (const [id, share] of Object.entries(count)) { expect(share, id).toBeGreaterThan(0.02); expect(share, id).toBeLessThan(0.6); }
  });

  it('and the map moves it: a war on all at once is the rarest favourite while America is patient, and far commoner once America stands in Britain\'s alliance and fights Germany', () => {
    const patient = spread(war());
    const g = war();
    g.nations.USA.align = g.nations.UK.align;
    if (!atWar(g, 'GER', 'USA')) declareWar(g, 'GER', 'USA');
    const bound = spread(g);
    expect(Math.min(...Object.values(patient))).toBe(patient.all);
    expect(bound.all).toBeGreaterThan(patient.all + 0.15);
    // (And the roads that leave America alone are favoured less there: it is at war with Japan a month after Britain is.)
    expect(bound.south + bound.west).toBeLessThan(patient.south + patient.west);
    for (const [id, share] of Object.entries(bound)) { expect(share, id).toBeGreaterThan(0.02); expect(share, id).toBeLessThan(0.6); }
  });

  it('the weighing is the same read twice, and changes nothing', () => {
    const g = war(), before = saveGame(g);
    const a = JSON.stringify(roadsWeighed(g, 'JAP')!.roads.map((x) => [x.road.id, x.want, x.open, x.top, x.test.ready]));
    expect(JSON.stringify(roadsWeighed(loadGame(before)!, 'JAP')!.roads.map((x) => [x.road.id, x.want, x.open, x.top, x.test.ready]))).toBe(a);
    expect(saveGame(g)).toBe(before);
  });

  it('nothing here raises a force: with no landing force on its quays no road is ready, and the staff does not strike', () => {
    const g = war();
    const W = roadsWeighed(g, 'JAP')!;
    for (const x of W.roads) { expect(x.test.ready, x.road.id).toBe(false); expect(x.test.forces, x.road.id).toBeLessThan(x.test.asked); }
    for (let k = 0; k < 6; k++) { expect(roadsMonth(g, 'JAP')).toBe(true); g.turn++; }
    expect(roadTaken(g)).toBeNull();
    expect(g.flags['pac:strike']).toBeUndefined();
    expect(g.nations.JAP.atWar.filter((e) => ['USA', 'UK', 'NED'].includes(e))).toEqual([]);
  });
});

describe('what a road cuts the strike south to', () => {
  const shores = (g: Game): string[] => (asGoes(g, 'JAP', south()).landings ?? []).flatMap((L) => L.to);
  const holders = (g: Game): string[] => [...new Set(shores(g).map((nm) => g.byName[nm].ctrl))].sort();

  it('no road taken, or another choice: the hook answers nothing', () => {
    const g = war();
    expect(roadWay(g, 'JAP', south())).toBeNull();
    taken('south', g);
    expect(roadWay(g, 'JAP', { id: 'ichigo' })).toBeNull();
    expect(roadWay(g, 'GER', south())).toBeNull();
  });

  it('south and east together is history\'s strike: every landing, and the carrier strike on Pearl Harbor', () => {
    const g = taken('all');
    expect(roadWay(g, 'JAP', south())).toEqual(['USA', 'UK', 'NED']);
    const as = asGoes(g, 'JAP', south());
    expect(as.landings).toHaveLength(south().landings!.length);
    expect(as.strikes?.map((s) => s.harbour)).toEqual(['Pearl Harbor']);
  });

  it('south without America: Britain and the Dutch declared on, no landing on American ground, no strike on Pearl Harbor', () => {
    const g = taken('south');
    expect(roadWay(g, 'JAP', south())).toEqual(['UK', 'NED']);
    const as = asGoes(g, 'JAP', south());
    expect(as.declare).toEqual(['UK', 'NED']);
    expect(as.strikes).toBeUndefined();
    expect(as.landings!.length).toBeGreaterThan(0);
    for (const L of as.landings!) expect(L.to.some((nm) => g.byName[nm].ctrl !== 'USA'), L.corps).toBe(true);
    for (const nm of ['Guam', 'Wake', 'Aparri', 'Legaspi', 'Davao', 'Lingayen', 'Jolo']) expect(as.landings!.every((L) => !L.to.every((x) => x === nm)), nm).toBe(true);
    expect(holders(g)).not.toContain('USA');
    expect(shores(g)).toEqual(expect.arrayContaining(['Singora', 'Kota Bharu']));
  });

  it('America first: America alone declared on, its fleet struck at Pearl Harbor, no landing in Malaya or Borneo', () => {
    const g = taken('east');
    expect(roadWay(g, 'JAP', south())).toEqual(['USA']);
    const as = asGoes(g, 'JAP', south());
    expect(as.strikes?.map((s) => s.harbour)).toEqual(['Pearl Harbor']);
    expect(holders(g)).toEqual(['USA']);
    expect(shores(g)).toEqual(expect.arrayContaining(['Guam', 'Wake', 'Lingayen']));
    expect(shores(g)).not.toContain('Kota Bharu');
  });

  it('once at war with a country the road left out, its ground is in the plan again; the road west still passes two of Luzon\'s beaches by', () => {
    const g = taken('south');
    declareWar(g, 'JAP', 'UK');
    expect(roadWay(g, 'JAP', south())).toEqual(g.nations.NED.alive && !atWar(g, 'JAP', 'NED') ? ['NED'] : []);
    expect(holders(g)).not.toContain('USA');
    declareWar(g, 'USA', 'JAP');
    expect(holders(g)).toContain('USA');
    expect(asGoes(g, 'JAP', south()).landings).toHaveLength(south().landings!.length);
    const w = taken('west');
    declareWar(w, 'JAP', 'UK'); declareWar(w, 'USA', 'JAP');
    const lands = asGoes(w, 'JAP', south()).landings!;
    expect(road('west').off).toEqual(['Aparri', 'Legaspi']);
    expect(lands.some((L) => L.to.includes('Lingayen'))).toBe(true);
    expect(lands.some((L) => L.to.every((nm) => road('west').off!.includes(nm)))).toBe(false);
    expect(lands.length).toBe(south().landings!.length - 2);
  });
});

describe('what a road changes in the plan\'s fronts', () => {
  const plan = (id: string) => { const g = taken(id); g.flags['st:done:JAP:south'] = g.turn; return planFronts(g, 'JAP')!; };
  const front = (id: string, f: string) => plan(id).fronts.find((x) => x.id === f)!;

  it('south and east together leaves them as the record has them', () => {
    expect(plan('all').fronts).toBe(south().fronts);
    expect(plan('east').fronts).toBe(south().fronts);
  });

  it('a road that leaves America at peace does not wait for hops on American ground', () => {
    for (const id of ['south', 'west']) {
      const skip = road(id).fronts!.skip!;
      for (const F of plan(id).fronts) for (const t of F.then ?? []) {
        expect((t.after ?? []).filter((nm) => skip.includes(nm)), `${id} ${F.id} ${t.corps}`).toEqual([]);
        expect(t.to.every((nm) => skip.includes(nm)), `${id} ${F.id} ${t.corps}`).toBe(false);
      }
    }
    // (The Indies' eastern landings went by Davao and Jolo in the record: they still stand in the plan.)
    expect(front('south', 'indies').then!.some((t) => t.to.includes('Tarakan'))).toBe(true);
    expect(front('south', 'indies').then!.some((t) => t.to.includes('Menado'))).toBe(true);
    expect(front('south', 'burma').place).toBe(south().fronts!.find((f) => f.id === 'burma')!.place);
  });

  it('the road west moves the Burma front\'s end to India and sends the army held for Luzon there, its rows let go when they arrive', () => {
    const b = front('west', 'burma');
    expect(b.place).toBe('Calcutta');
    const moves = (b.then ?? []).filter((t) => t.stage && t.free);
    expect(moves.map((t) => t.corps)).toEqual(['14th Army (16th Division)', 'Tanaka and Kanno Detachments (2nd Formosa Infantry, of the 48th Division)', '14th Army (65th Brigade)']);
    for (const t of moves) expect(t.to[0]).toBe('Rangoon');
    // (The brigade's own move to Lingayen is struck from the Luzon front: it would wait there for a beach never taken.)
    expect((front('west', 'luzon').then ?? []).some((t) => t.corps === '14th Army (65th Brigade)')).toBe(false);
    // (No row of the record's plan is let go by a move.)
    for (const F of south().fronts!) for (const t of F.then ?? []) expect(t.free).toBeUndefined();
    // (Every place and every corps the road names is on the map or in the plan.)
    const g = war();
    for (const t of moves) for (const nm of t.to) expect(g.byName[nm], nm).toBeTruthy();
    const rows = new Set(south().fronts!.flatMap((f) => f.rows));
    for (const t of moves) for (const nm of [t.corps, ...(t.with ?? [])]) expect(rows.has(nm), nm).toBe(true);
    for (const nm of [...road('west').off!, ...road('west').fronts!.skip!, 'Calcutta']) expect(g.byName[nm], nm).toBeTruthy();
  });

  it('while the road west is Japan\'s its staff presses its fronts harder; off the road, and for every other staff, nothing changes', async () => {
    const { temper } = await import('../src/campaign/staff');
    const g = war(), was = temper(g, 'JAP'), ger = temper(g, 'GER');
    taken('south', g);
    expect(temper(g, 'JAP')).toEqual(was);
    taken('west', g);
    const now = temper(g, 'JAP');
    expect(now.attackAt).toBeLessThan(was.attackAt);
    expect(now.minOdds).toBeLessThan(was.minOdds);
    expect(temper(g, 'GER')).toEqual(ger);
  });
});

describe('the second blow', () => {
  /** Japan a month into a road that left a country out, the landing forces of the plan not yet raised. */
  function second(id: string): Game {
    const g = taken(id);
    g.flags.roused = 1;
    g.flags['st:done:JAP:south'] = g.turn; g.flags['pac:strike'] = g.turn;
    for (const e of road(id).declare) if (g.nations[e]?.alive && !atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
    g.turn++;
    return g;
  }

  it('waits for a cause: America at peace and patient is left alone', () => {
    const g = second('south');
    expect(roadsMonth(g, 'JAP')).toBe(true);
    expect(secondAt(g)).toBe(0);
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
  });

  it('waits for its forces: with America\'s patience nearly gone but no force on the quays, Japan does not declare', () => {
    const g = second('south');
    g.flags['roused:USA'] = 90;
    expect(roadTerms(g, 'JAP').patience).toBeGreaterThanOrEqual(road('south').second!.patience!);
    for (let k = 0; k < 4; k++) { roadsMonth(g, 'JAP'); g.turn++; }
    expect(secondAt(g)).toBe(0);
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
  });

  it('falls at once on a country at war with Japan already, and says so once', () => {
    const g = second('south');
    declareWar(g, 'USA', 'JAP');
    const news = g.headlines.length;
    roadsMonth(g, 'JAP');
    expect(secondAt(g)).toBe(g.turn);
    const said = g.headlines.slice(news).map((h) => h.text).join(' ');
    expect(said).toContain(ROADS.says.met.USA);
    // (No war is declared twice.)
    expect(g.headlines.filter((h) => /^Japan declares war on the United States/.test(h.text))).toHaveLength(0);
    expect(g.nations.JAP.atWar.filter((e) => e === 'USA')).toHaveLength(1);
    const again = g.headlines.length;
    g.turn++;
    roadsMonth(g, 'JAP');
    expect(g.headlines.slice(again).map((h) => h.text).join(' ')).not.toContain(ROADS.says.met.USA);
    expect(secondAt(g)).toBe(g.turn - 1);
  });

  it('America first: Britain is left alone while nothing forces the blow', () => {
    const g = second('east');
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    // (America struck stands outside Britain's alliance on this made-up map: nothing binds the two.)
    g.nations.USA.align = 'neutral' as typeof g.nations.USA.align;
    roadsMonth(g, 'JAP');
    expect(secondAt(g)).toBe(0);
    expect(atWar(g, 'JAP', 'UK')).toBe(false);
  });

  it('south and east together has none', () => {
    expect(road('all').second).toBeUndefined();
    expect(road('south').second!.declare).toEqual(['USA']);
    expect(road('west').second!.declare).toEqual(['USA']);
    expect(road('east').second!.declare).toEqual(['UK', 'NED']);
  });
});

describe('the news', () => {
  it('the month Japan strikes, its declaration of war carries the road and the reason that weighed most, once', () => {
    const g = taken('south');
    g.flags['roads:why'] = 1; // (oil, the first reading)
    headline(g, 'war', 'Japan declares war on the United Kingdom.', 'JAP');
    roadsTold(g, 'JAP');
    const h = g.headlines[g.headlines.length - 1];
    expect(h.text).toBe(`Japan declares war on the United Kingdom. ${ROADS.says.south} ${ROADS.says.why.oil}`);
    const n = g.headlines.length;
    roadsTold(g, 'JAP');
    expect(g.headlines).toHaveLength(n);
    expect(g.headlines[n - 1].text).toBe(h.text);
    expect(roadAt(g)).toBe(g.turn);
  });

  it('with no declaration to carry it, the line stands on its own; no road, no line', () => {
    const g = taken('west');
    const n = g.headlines.length;
    roadsTold(g, 'JAP');
    expect(g.headlines).toHaveLength(n + 1);
    expect(g.headlines[n].text).toBe(ROADS.says.west as string);
    const h = war(), m = h.headlines.length;
    roadsTold(h, 'JAP');
    expect(h.headlines).toHaveLength(m);
  });
});

describe('the words and the numbers', () => {
  const D = roadsData as unknown as { _about: string; says: Record<string, unknown> };
  it('every road has its line, every reading that can weigh most has its reason, and every line is plain', () => {
    expect(ROADS.roads.map((r) => r.id)).toEqual(['all', 'south', 'east', 'west']);
    const lines: string[] = [ROADS.says.on, ROADS.says.off, ROADS.says.nowhere];
    for (const r of ROADS.roads) {
      expect(typeof ROADS.says[r.id], r.id).toBe('string');
      lines.push(ROADS.says[r.id] as string, r.name);
      for (const [k, v] of Object.entries(r.reads)) if ((v ?? 0) > 0) { expect(ROADS.says.why[k as keyof Terms], `${r.id} ${k}`).toBeTruthy(); lines.push(ROADS.says.why[k as keyof Terms]!); }
      for (const e of r.second?.declare ?? []) if (e === 'USA' || e === 'UK') { expect(ROADS.says.second[e], e).toBeTruthy(); expect(ROADS.says.met[e], e).toBeTruthy(); }
    }
    lines.push(...Object.values(ROADS.says.second), ...Object.values(ROADS.says.met));
    for (const s of lines) expect(s, s).not.toMatch(/roads?\.|\bflag|\b(USA|JAP|UK|NED)\b|undefined|NaN|\{|\}/);
    expect(D._about).toContain('\'roadsrule:on\'');
  });

  it('the numbers are in the data: the stops, the two great enemies, the bounds of the lean, and weights that add to one', () => {
    expect(ROADS.stops).toEqual([3, 4, 5]);
    expect([ROADS.america, ROADS.britain]).toEqual(['USA', 'UK']);
    expect(ROADS.lean.low).toBeLessThan(ROADS.lean.high);
    expect(ROADS.busy.war + ROADS.busy.fought + ROADS.busy.home + ROADS.busy.away).toBeCloseTo(1, 9);
    for (const r of ROADS.roads) { expect(r.base).toBeGreaterThan(0); for (const c of ['bold', 'cautious', 'opportunist']) expect(r.character[c], `${r.id} ${c}`).toBeGreaterThan(0); }
    // (Every road's first blow falls on one of history's three, and on nobody else: no strike north.)
    for (const r of ROADS.roads) for (const e of [...r.declare, ...(r.second?.declare ?? [])]) expect(south().declare, `${r.id} ${e}`).toContain(e);
  });
});

describe('the bridge', () => {
  it('act roadsrule:on and :off switch it in any month, and say what it does in plain words', () => {
    TC.load(base);
    const before = TC.save().text;
    expect(TC.view().roads).toBe(false);
    const on = TC.act('roadsrule:on');
    expect(on).toMatchObject({ ok: true, note: ROADS.says.on });
    expect(on.note).toMatch(/^Japan's war plans are on: /);
    expect(TC.view().roads).toBe(true);
    expect(roadsSet(loadGame(TC.save().text)!)).toBe(true);
    const off = TC.act('roadsrule:off');
    expect(off).toMatchObject({ ok: true, note: ROADS.says.off });
    expect(TC.view().roads).toBe(false);
    expect(TC.save().text).toBe(before);
  });

  it('the ship list\'s road switches it on for a new war when its row is turned on, and not otherwise', () => {
    TC.load(base);
    TC.r2Ship(['roadsrule']);
    expect(TC.view().roads).toBe(true);
    TC.load(base);
    TC.r2Ship(['rousedrule']);
    expect(TC.view().roads).toBe(false);
  });
});

describe('the C++ rows', () => {
  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("roads"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("roadsrule"\), true, TEXT\("Japan's war plans differ from war to war [^"]*ON since 23 Dec 2026, Brian's ask of 16 Dec 2026[^)]*\)[^"]*NOT COMPILED[^"]*"\), false \},/);
    expect(pc).toContain('Add(TEXT("roadsrule"), TEXT("Japan\'s war plans differ from war to war")');
    expect(pc).toContain('Now.bRoads ? TEXT("ON") : TEXT("OFF"), Now.bRoads);');
    expect(pc).toContain('Id == TEXT("roadsrule") ? Now.bRoads');
    expect(pc).toContain('|| Id == TEXT("roadsrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("roads"), Out.bRoads)');
    expect(cv).toContain('bool bRoads = false;');
  });
});
