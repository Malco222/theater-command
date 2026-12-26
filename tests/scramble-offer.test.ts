// The month that stops for an enemy raid (Rules/scramble-offer.ts, the 3D game's row `flyDefend`), and the great raid by
// day it stops for (src/campaign/dayraid.ts). Left to the staff the month is the month the dice made; fought by hand, his
// result stands in for the dice once and is booked to the aircraft; no second stop comes for three months; and with
// TC.scrambleMode at 'never', as the rules open, no such raid comes and nothing of it runs.
import { afterEach, describe, expect, it } from 'vitest';
import { DAY_RAID, GREAT, dayRaid, planGreatRaid } from '../src/campaign/dayraid';
import { fly, raidField } from '../src/campaign/air';
import { fleetsOf, sail, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { scrambleOffers, staffOnRaid, type MonthScramble } from '../unreal/TheaterCommand/Rules/scramble-offer';
import { raidWords } from '../unreal/TheaterCommand/Rules/scramble-demo';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const text = (): string => TC().save().text as string;
const game = (): Game => loadGame(text())!;
type Answer = { steps: unknown[]; month: unknown; view?: unknown; sea?: { key: string }; scramble?: MonthScramble };

afterEach(() => { TC().scrambleMode('never'); TC().seaMode('never'); });

/** Germany in May 1940: the French air force can reach the Rhine with escort, and comes as the month closes. */
function may(seed = 1): string { TC().start({ view: 'grand', human: 'GER', from: 9, seed }); return laid(text()); }
/** The war on the table by itself: what the text says, read back once. */
function laid(w: string): string { TC().load(w); return text(); }
/** The raid flown to its end with nobody's hand on it. */
function flown(id: string) {
  const start = TC().scrambleStart(id);
  expect(start.sky.def.human).toBe(true);
  expect(start.sky.att.human).toBe(false);
  TC().battleSpeed(4);
  let v = start.view;
  for (let k = 0; k < 4000 && !v.over; k++) v = TC().battleTick(4);
  expect(v.over).toBeTruthy();
  return TC().battleEnd();
}
/** What each side lost in the raid as the campaign has it on its books. */
function booked(g: Game, o: MonthScramble) {
  const list = g.airReports.filter((r) => r.turn === Number(o.id.split(':')[1]) && r.mission === o.kind && r.region === o.target && r.attNat === o.nat && r.defNat === g.human);
  expect(list.length).toBe(1);
  const [r] = list, sum = (rows: { lostFtr: number; lostBmr: number }[], k: 'lostFtr' | 'lostBmr') => rows.reduce((s, x) => s + x[k], 0);
  return { ftr: sum(r.att, 'lostFtr'), bmr: sum(r.att, 'lostBmr'), his: sum(r.def, 'lostFtr') };
}

describe('the month that stops for an enemy raid', () => {
  it('starts at never: no month stops, no great raid is planned, and nothing is left in the war', () => {
    const w = may();
    const out = TC().endMonth() as Answer, plain = text();
    expect(out.scramble).toBeUndefined();
    expect(out.view).toBeTruthy();
    expect(dayRaid.on).toBe(false);
    expect(raidField.fought).toBeUndefined();
    expect(plain).not.toContain('"gr:');
    // (and told 'never' over again, it is the same month to the byte)
    TC().load(w);
    TC().scrambleMode('never');
    TC().endMonth();
    expect(text()).toBe(plain);
  }, 60_000);

  it('big: it stops with the card, the table stands as he left it, and left to the staff the month is played once', () => {
    const w = may();
    TC().scrambleMode('big');
    const out = TC().endMonth() as Answer, o = out.scramble!;
    expect(out.steps).toEqual([]);
    expect(out.month).toBeNull();
    expect('view' in out).toBe(false);
    expect(o).toMatchObject({ kind: 'bomb', nat: 'FRA', adj: 'French', ticket: true });
    expect(o.bombers).toBeGreaterThanOrEqual(DAY_RAID.bombers);
    expect(o.escorts).toBeGreaterThanOrEqual(DAY_RAID.escorts);
    expect(o.fighters).toBeGreaterThanOrEqual(DAY_RAID.risers);
    expect(o.words).toMatch(/^A French raid is heading for .*: about \d+ bombers, with \d+ fighters as escort\. About \d+ of your fighters can rise to meet it/);
    expect(text()).toBe(w);
    const left = TC().scrambleLeave(o.id) as Answer;
    expect(left.scramble).toBeUndefined();
    expect(left.view).toBeTruthy();
    const g = game();
    expect(g.turn).toBe(loadGame(w)!.turn + 1);
    booked(g, o); // (the raid came, and the staff met it)
    expect(TC().scrambleLeave(o.id)).toBeNull();
    expect(TC().scrambleStart(o.id)).toBeNull();
    // (the same month again, left again: the same war)
    const after = text();
    TC().load(w);
    TC().scrambleLeave((TC().endMonth() as Answer).scramble!.id);
    expect(text()).toBe(after);
  }, 60_000);

  it('fought: the month is played from the same moment with his result, booked to the aircraft, and does not stop again', () => {
    const w = may();
    TC().scrambleMode('big');
    const o = (TC().endMonth() as Answer).scramble!;
    const end = flown(o.id);
    expect(end).toMatchObject({ ok: true, again: true });
    expect(text()).toBe(w); // (nothing is booked until the month is ended)
    const out = TC().endMonth() as Answer;
    expect(out.scramble).toBeUndefined();
    expect(out.view).toBeTruthy();
    const g = game();
    expect(g.turn).toBe(loadGame(w)!.turn + 1);
    expect(booked(g, o)).toEqual({ ftr: end.after.lost.att.ftr, bmr: end.after.lost.att.bmr, his: end.after.lost.def.ftr });
  }, 90_000);

  it('a battle begun and never handed back is left to the staff', () => {
    const w = may();
    TC().scrambleMode('big');
    TC().scrambleLeave((TC().endMonth() as Answer).scramble!.id);
    const plain = text();
    TC().load(w);
    const { id } = (TC().endMonth() as Answer).scramble!;
    TC().scrambleStart(id);
    TC().battleTick(4);
    expect((TC().scrambleLeave(id) as Answer).view).toBeTruthy();
    expect(text()).toBe(plain);
  }, 60_000);

  it('no month stops for three months after one that did', () => {
    may();
    TC().scrambleMode('big');
    const stops: number[] = [];
    for (let k = 0; k < 7; k++) {
      const turn = game().turn;
      let out = TC().endMonth() as Answer, n = 0;
      while (out.scramble) { stops.push(turn); n++; out = TC().scrambleLeave(out.scramble.id); }
      expect(n).toBeLessThanOrEqual(1);
      if (game().turn !== turn + 1) break;
    }
    expect(stops.length).toBeGreaterThan(0);
    for (let k = 1; k < stops.length; k++) expect(stops[k] - stops[k - 1]).toBeGreaterThanOrEqual(DAY_RAID.apart);
  }, 90_000);

  it('a battle at sea fought in the same month stands, and is not asked for again after the raid', () => {
    may();
    const g = game(), [mine] = fleetsOf(g, 'GER').filter((f) => f.name === 'Battle Fleet'), [theirs] = fleetsOf(g, 'UK').filter((f) => f.name === 'Home Fleet');
    expect(sail(g, mine, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
    expect(sail(g, theirs, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
    const w = laid(saveGame(g));
    TC().scrambleMode('big');
    TC().seaMode('ask');
    let out = TC().endMonth() as Answer;
    expect(out.sea).toBeTruthy(); // (the sea's card comes first)
    const { key } = out.sea!;
    TC().seaStart(key);
    TC().battleSpeed(4);
    for (let k = 0; k < 600 && !TC().battleTick(4).over; k++);
    const sea = TC().battleEnd();
    expect(sea.key).toBe(key);
    out = TC().endMonth() as Answer;
    while (out.sea) { expect(out.sea.key).not.toBe(key); out = TC().seaLeave(out.sea.key); }
    const o = out.scramble!;
    expect(o).toBeTruthy();
    const end = flown(o.id);
    out = TC().endMonth() as Answer;
    expect(out.sea).toBeUndefined();
    expect(out.scramble).toBeUndefined();
    expect(out.view).toBeTruthy();
    const done = game();
    expect(done.turn).toBe(loadGame(w)!.turn + 1);
    const here = done.seaReports.filter((r) => r.turn === done.turn - 1 && r.att.concat(r.def).some((x) => x.fleet === 'Battle Fleet'));
    expect(here.map((r) => r.odds)).toContainEqual(expect.closeTo(sea.R, 9));
    expect(booked(done, o)).toEqual({ ftr: end.after.lost.att.ftr, bmr: end.after.lost.att.bmr, his: end.after.lost.def.ftr });
  }, 120_000);
});

describe('a big raid by day that is no great one', () => {
  /** The offers on a war of its own, whose month is only the raids given: the French fleets of the great raid they would fly, half of them or all, and the raid's salt. */
  function month(raids: { salt: string; half?: boolean }[]) {
    may();
    let g = game();
    const raid = planGreatRaid(g, 'FRA', g.airFleets.filter((f) => f.nat === 'FRA'), (f) => f.ready >= 0).raid!;
    const ids = raid.fleets.map((f) => f.id), bombers = raid.fleets.filter((f) => f.bmr > 0).map((f) => f.id);
    const table = scrambleOffers({
      game: () => g,
      endMonth: () => {
        for (const r of raids) fly(g, 'FRA', 'bomb', raid.t, (r.half ? ids.filter((i) => i !== bombers[0]) : ids).map((i) => g.airFleets.find((f) => f.id === i)!), r.salt);
        g.turn++;
        return { view: true };
      },
      seaLeave: () => null,
      seaDesk: { fought: () => new Map(), opened: () => {} },
      before: () => { const w = saveGame(g); return () => { g = loadGame(w)!; return true; }; },
      after: () => { const held = g; return () => { g = held; }; },
      airStartOn: () => null,
    });
    table.scrambleMode('big');
    return { table, ids, bombers, war: () => g };
  }

  it('stops the month under big, and then none does for three months', () => {
    const { table, ids, war } = month([{ salt: 'lone' }]);
    const turn = war().turn, { scramble } = table.endMonth() as Answer;
    expect(scramble).toMatchObject({ kind: 'bomb', nat: 'FRA' });
    expect(scramble!.id.split(':').pop()).toBe(ids.join('.'));
    expect(scramble!.bombers).toBeGreaterThanOrEqual(40);
    expect(war().turn).toBe(turn); // (the war has gone back)
    expect(table.scrambleLeave(scramble!.id)).toEqual({ view: true });
    for (let k = 1; k < DAY_RAID.apart; k++) expect((table.endMonth() as Answer).scramble).toBeUndefined();
  }, 60_000);

  it('makes way for a great one that comes after it in the same month, and does not take its place', () => {
    for (const raids of [[{ salt: 'lone', half: true }, { salt: GREAT }], [{ salt: GREAT }, { salt: 'lone', half: true }]]) {
      const { table, ids, bombers } = month(raids);
      expect(bombers.length).toBeGreaterThan(1);
      expect((table.endMonth() as Answer).scramble!.id.split(':').pop()).toBe(ids.join('.'));
    }
  }, 60_000);

  it('is left to the staff where few rise to meet it', () => {
    const { table, war } = month([{ salt: 'lone' }]);
    for (const f of war().airFleets) if (f.nat === 'GER') f.ftr = Math.min(f.ftr, 2);
    expect((table.endMonth() as Answer).scramble).toBeUndefined();
  }, 60_000);
});

describe('the great raid by day', () => {
  it('takes only what its country has and can fly, on fields in reach, and only where the fight is open', () => {
    may();
    const g = game(), mine = g.airFleets.filter((f) => f.nat === 'FRA');
    const { raid } = planGreatRaid(g, 'FRA', mine, (f) => f.ready >= 0);
    expect(raid).toBeTruthy();
    expect(new Set(raid!.fleets.map((f) => f.id)).size).toBe(raid!.fleets.length);
    for (const f of raid!.fleets) expect(mine).toContain(f);
    expect(raid!.fleets.reduce((s, f) => s + f.bmr, 0)).toBeLessThanOrEqual(DAY_RAID.stream);
    expect(g.regions[raid!.t].ctrl).toBe('GER');
    // (and with no fighter fit to fly it does not come)
    expect(planGreatRaid(g, 'FRA', mine.filter((f) => f.bmr > 0), () => true).raid).toBeNull();
  }, 60_000);

  it('tells the staff\'s view in plain words', () => {
    expect(staffOnRaid(0.35)).toBe('Your staff expects to turn it back: about 65 times in 100.');
    expect(staffOnRaid(0.5)).toBe('It could go either way: your staff would turn it back about 50 times in 100.');
    expect(staffOnRaid(0.8)).toBe('Your staff fears it gets through: it would turn it back only about 20 times in 100.');
  });

  it('says about how many, not to the last aircraft', () => {
    const words = raidWords({ adj: 'German', name: 'Kent', bombers: 500, escorts: 422, fighters: 1599, groups: ['No. 11 Group'] });
    expect(words).toBe('A German raid is heading for Kent: about 500 bombers, with 420 fighters as escort. About 1,600 of your fighters can rise to meet it (No. 11 Group).');
    expect(raidWords({ adj: 'Italian', name: 'the Somme', bombers: 44, escorts: 0, fighters: 91, groups: [] }))
      .toBe('An Italian raid is heading for the Somme: about 44 bombers, with no escort. About 90 of your fighters can rise to meet it.');
  });
});
