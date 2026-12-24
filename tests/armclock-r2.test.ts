// America arms as the war comes closer (release 2, src/campaign/armclock.ts; built 24 December 2026, switched on by
// Brian's pick that day). The fault, from a war played as America that day: its new formations came "by the army's own
// schedule", its factories turned to war work in June 1940 and March 1941, and Yorktown and three battleships went to
// the Atlantic in May 1941 and back in January 1942, all by the calendar whatever stood on the map. With the switch on
// and America's patience reading, the three follow that meter and the wars America is in. Here: the switch and what it
// leaves alone when off; the army's clock on the usual course of the meter, in an early war, in a long peace and in a
// calm world; the dated expeditions; the words; the switch turned off in mid course; the player's America and the
// computer's alike; industry by the meter's marks; the fleets; the bridge; and the C++ rows (NOT COMPILED).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import armData from '../data/campaign/armclock.json';
import far from '../data/campaign/far-world.json';
import setup from '../data/campaign/setup-1939.json';
import { ARMCLOCK, armArrives, armClock, armMonth, armclockOn, armclockSet, setArmclock } from '../src/campaign/armclock';
import { armHooks } from '../src/campaign/armhooks';
import { createGame, declareWar, startPhase } from '../src/campaign/game';
import { navalUpkeep } from '../src/campaign/navy';
import { rousedView, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { peaceFooting, warFooting } from '../src/campaign/world';
import { peaceStepNews } from '../src/campaign/footing';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): { armclock: boolean };
  act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown;
} }).TC;

/** America's sixteen dated rows of the whole world's formations list, and its dated expeditions. */
const ROWS = ((far as any)['setup-1939'].formations as any[]).filter((r) => r[1] === 'USA');
const EXP = (setup as any).expeditions as any[];
/** America's patience month by month in a measured computer war (seed 17, a Swedish seat, stop 3), from September 1939. */
const USUAL = [0, 0, 0, 0, 0, 0, 0, 0, 0.45, 1.35, 5.06, 7.39, 10.17, 13.32, 17.37, 21.42, 25.48, 29.52, 35.57, 39.63, 44.05, 48.47, 52.97, 59.47, 66.22, 71.42, 78.17, 85.91, 91.82];
const usual = (turn: number): number => USUAL[Math.min(turn, USUAL.length) - 1];

let world: string, seated: string;
beforeAll(() => {
  const g = startOpen(createGame(17, null)); g.flags.hist = 3; setRoused(g, true); world = saveGame(g);
  const h = startOpen(createGame(17, 'USA')); h.flags.hist = 3; setRoused(h, true); seated = saveGame(h);
}, 600000);

const fresh = (on = true, text = world): Game => { const g = loadGame(text)!; setArmclock(g, on); return g; };
/** The next month for America alone: its patience as given, the rule's month, then America's own start of the month. */
function month(g: Game, patience: number, form = true): void {
  g.turn++;
  g.flags['roused:USA'] = patience;
  armMonth(g);
  if (form) startPhase(g, 'USA');
}
const stands = (g: Game, row: any[]): boolean => g.corps.some((c) => c.nat === 'USA' && c.name === row[2]);
/** Plays America's months to `until` and gives the month each dated row came (0: not come). */
function course(g: Game, until: number, patience: (turn: number) => number, each?: (g: Game) => void): number[] {
  const came = ROWS.map(() => 0);
  while (g.turn < until) {
    month(g, patience(g.turn + 1));
    ROWS.forEach((row, k) => { if (!came[k] && stands(g, row)) came[k] = g.turn; });
    each?.(g);
  }
  return came;
}
const fleet = (g: Game, name: string) => g.fleets.find((f) => f.nat === 'USA' && f.name === name)!;
const big = (g: Game): number[] => [fleet(g, 'Pacific Fleet').ships.bb, fleet(g, 'Pacific Carrier Fleet').ships.cv, fleet(g, 'Atlantic Fleet').ships.bb, fleet(g, 'Atlantic Fleet').ships.cv];
/** America's months at sea alone: its patience as given, then the navy's month. */
function seaMonth(g: Game, patience: number): void { g.turn++; g.flags['roused:USA'] = patience; armMonth(g); navalUpkeep(g, 'USA'); }

describe('the switch', () => {
  it('is off in a new war, reads only where America\'s patience reads, and writes nothing while off', () => {
    const g = fresh(false);
    expect(armclockSet(g)).toBe(false);
    expect(armclockOn(g)).toBe(false);
    for (let k = 0; k < 4; k++) month(g, 50);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('armclock'))).toEqual([]);
    // every question the game asks is answered "the date stands"
    expect(armHooks.span!(g, 'USA')).toBeNull();
    expect(armHooks.when!(g, 'USA', 0, [3, 'USA'])).toBeNull();
    expect(armHooks.peace!(g, 'USA', [[1, 0.1], [10, 0.2]])).toBeNull();
    expect(armHooks.ships!(g, 'USA', 21, 'Pacific Fleet')).toBeNull();
    expect(armHooks.words!(g, 'USA')).toBeNull();
    expect(armHooks.card!(g, true, false)).toBeNull();
    expect(setArmclock(g, true)).toBe(true);
    expect(armclockOn(g)).toBe(true);
    // not with America's patience off, and not at the stops that keep the book
    setRoused(g, false); expect(armclockOn(g)).toBe(false); setRoused(g, true);
    for (const stop of [1, 2]) { g.flags.hist = stop; expect(armclockOn(g), `stop ${stop}`).toBe(false); }
    g.flags.hist = 3;
    expect(setArmclock(g, false)).toBe(false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('armclock'))).toEqual([]);
  });
});

describe('the army\'s clock', () => {
  it('on the usual course of the meter every dated row comes within four months of its date, in history\'s order, all by December 1941', () => {
    const g = fresh();
    const came = course(g, 29, usual);
    ROWS.forEach((row, k) => {
      expect(came[k], row[2]).toBeGreaterThanOrEqual(row[0]);
      expect(came[k] - row[0], row[2]).toBeLessThanOrEqual(4);
      expect(came[k], row[2]).toBeLessThanOrEqual(ARMCLOCK.war.entry);
      if (k) expect(came[k], row[2]).toBeGreaterThanOrEqual(came[k - 1]);
    });
    // each row once
    for (const row of ROWS) expect(g.corps.filter((c) => c.nat === 'USA' && c.name === row[2]).length, row[2]).toBe(1);
  }, 600000);

  it('an America at war from January 1941 gets its rows sooner, and never faster than the catch-up pace', () => {
    const base = course(fresh(), 29, usual);
    const g = fresh();
    course(g, 16, usual);
    declareWar(g, 'JAP', 'USA');
    let last = armClock(g);
    const steps: number[] = [];
    const came = course(g, 29, usual, (x) => { steps.push(armClock(x) - last); last = armClock(x); });
    for (const s of steps) expect(s).toBeLessThanOrEqual(ARMCLOCK.war.catch + 1e-9);
    for (const s of steps) expect(s).toBeGreaterThanOrEqual(ARMCLOCK.war.pace - 1e-9);
    ROWS.forEach((row, k) => { if (row[0] > 13) { expect(came[k], row[2]).toBeGreaterThan(0); expect(came[k], row[2]).toBeLessThanOrEqual(base[k]); } });
    // the Philippine Army's call-up and the 4th Marines: months sooner than a peace that lasts to December 1941
    expect(base[ROWS.length - 1] - came[ROWS.length - 1]).toBeGreaterThanOrEqual(3);
    // and once the clock has caught up with a country so long at war it runs a month every month
    while (g.turn < 36) month(g, 100, false);
    const was = armClock(g);
    month(g, 100, false);
    expect(armClock(g) - was).toBeCloseTo(ARMCLOCK.war.pace, 6);
    expect(armClock(g)).toBe(ARMCLOCK.war.entry + (g.turn - 16));
  }, 600000);

  it('an America at peace gets nothing dated after December 1941, however long the peace and however worn its patience', () => {
    const g = fresh();
    while (g.turn < 45) month(g, 99, false);
    expect(armClock(g)).toBe(ARMCLOCK.war.entry);
    armHooks.span!(g, 'USA');
    expect(armHooks.span!(g, 'USA')).toEqual([ARMCLOCK.war.entry, ARMCLOCK.war.entry]);
    const later = EXP.map((row, i) => [row, i] as const).filter(([row]) => row[1] === 'USA');
    expect(later.length).toBeGreaterThan(20);
    for (const [row, i] of later) expect(armHooks.when!(g, 'USA', i, row), row[2]).toEqual({ hold: true });
    // another country's rows are never the clock's
    expect(armHooks.when!(g, 'JAP', 0, [50, 'JAP'])).toBeNull();
    expect(armHooks.span!(g, 'JAP')).toBeNull();
  });

  it('in a world at peace the clock runs slow: by December 1941 the Philippine Army has not been called up', () => {
    const g = fresh();
    const came = course(g, 28, () => 0);
    expect(armClock(g)).toBeCloseTo(1 + 27 * ARMCLOCK.peace.base, 1);
    ROWS.forEach((row, k) => { if (row[0] >= 24) expect(came[k], row[2]).toBe(0); });
    expect(came[0]).toBeGreaterThan(ROWS[0][0]);
  }, 600000);

  it('the expeditions wait for the clock too: Torch comes eleven months after America enters, whenever that is', () => {
    const i = EXP.findIndex((row) => row[1] === 'USA' && row[0] > ARMCLOCK.war.entry), row = EXP[i];
    expect(row[0] - ARMCLOCK.war.entry).toBe(11);
    const g = fresh();
    while (g.turn < 40) month(g, 60, false);
    declareWar(g, 'JAP', 'USA');
    while (g.turn < 50) { month(g, 100, false); expect(armHooks.when!(g, 'USA', i, row), `month ${g.turn}`).toEqual({ hold: true }); }
    // (the player's town card: the row is within half a year, and its month is the clock's, not the calendar's)
    expect(armArrives(g, 'USA', row[0])).toEqual({ soon: true, months: 1 });
    month(g, 100, false);
    expect(g.turn - 40).toBe(11);
    expect(armHooks.when!(g, 'USA', i, row)).toEqual({ at: row[0] });
    // an early war: the same eleven months, long before the row's own date
    const e = fresh();
    while (e.turn < 13) month(e, usual(e.turn + 1), false);
    declareWar(e, 'JAP', 'USA');
    let n = 0;
    while ('hold' in (armHooks.when!(e, 'USA', i, row) ?? { hold: true }) && n < 40) { month(e, 100, false); n++; }
    expect(e.turn).toBeLessThan(row[0]);
    expect(armHooks.when!(e, 'USA', i, row)).toEqual({ at: e.turn });
    // (never sooner than the months of war history's America needed, and at most the catch-up's share longer)
    expect(n).toBeGreaterThanOrEqual(11);
    expect(n).toBeLessThanOrEqual(26);
  });

  it('the player\'s America is told "as the country arms", and its patience card says what follows the meter', () => {
    const g = fresh(true, seated);
    const came = course(g, 15, usual);
    expect(came[0]).toBe(14);
    const told = g.headlines.filter((h) => /new formations? joins? your army/.test(h.text));
    expect(told.length).toBeGreaterThan(0);
    for (const h of told) { expect(h.text).toContain(`this month ${ARMCLOCK.says.schedule}, at no cost to you`); expect(h.text).not.toContain('schedule'); }
    expect(rousedView(g)!.lines).toContain(ARMCLOCK.says.you);
    const c = fresh(); month(c, 10);
    expect(rousedView(c)!.lines).toContain(ARMCLOCK.says.them);
    // off: the old words, and no sentence on the card
    const off = fresh(false, seated);
    const by = course(off, 11, usual);
    expect(by[0]).toBe(10);
    expect(off.headlines.some((h) => /this month by the army's own schedule/.test(h.text))).toBe(true);
    expect(rousedView(off)!.lines.join(' ')).not.toContain('follow this meter');
  }, 600000);

  it('the player\'s America and the computer\'s get the same rows in the same months', () => {
    const a = course(fresh(), 27, usual), b = course(fresh(true, seated), 27, usual);
    expect(b).toEqual(a);
  }, 600000);

  it('switched off in mid course, the rows the clock held come at once, none comes twice, and nothing of the clock is kept', () => {
    // behind the calendar: a calm world to March 1941 (the clock stands near month 13)
    const g = fresh();
    course(g, 19, () => 0);
    expect(armClock(g)).toBeLessThan(14);
    expect(stands(g, ROWS[2])).toBe(false);
    setArmclock(g, false);
    g.turn++; startPhase(g, 'USA');
    for (const row of ROWS) expect(stands(g, row), row[2]).toBe(row[0] <= g.turn);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('armclock'))).toEqual([]);
    while (g.turn < 29) { g.turn++; startPhase(g, 'USA'); }
    for (const row of ROWS) expect(g.corps.filter((c) => c.nat === 'USA' && c.name === row[2]).length, row[2]).toBe(1);
    // ahead of the calendar: an early war, switched off while the clock is past the month
    const e = fresh();
    course(e, 16, usual);
    declareWar(e, 'JAP', 'USA');
    course(e, 22, usual);
    expect(armClock(e)).toBeGreaterThan(e.turn);
    setArmclock(e, false);
    while (e.turn < 29) { e.turn++; startPhase(e, 'USA'); }
    for (const row of ROWS) expect(e.corps.filter((c) => c.nat === 'USA' && c.name === row[2]).length, row[2]).toBe(1);
    expect(Object.keys(e.flags).filter((k) => k.startsWith('armclock:at') || k.startsWith('armclock:was') || k.startsWith('armclock:mw'))).toEqual([]);
  }, 600000);
});

describe('industry', () => {
  it('the factories turn to war work when patience reaches the marks, not in June 1940 and March 1941', () => {
    const [first, second] = ARMCLOCK.industry.at;
    const g = fresh();
    // a calm world: June 1940 passes and the table stands
    while (g.turn < 12) month(g, 0, false);
    expect(peaceFooting(g, 'USA')).toBe(0.1);
    month(g, first - 0.5, false); expect(peaceFooting(g, 'USA')).toBe(0.1);
    month(g, first, false); expect(peaceFooting(g, 'USA')).toBe(0.2);
    // never back down when patience mends
    month(g, 0, false); expect(peaceFooting(g, 'USA')).toBe(0.2);
    month(g, second - 0.5, false); expect(peaceFooting(g, 'USA')).toBe(0.2);
    month(g, second, false); expect(peaceFooting(g, 'USA')).toBe(0.35);
    while (g.turn < 30) month(g, 0, false);
    expect(peaceFooting(g, 'USA')).toBe(0.35);
    // a world that wears America's patience early: both steps long before their dates
    const e = fresh(); month(e, second + 5, false);
    expect(e.turn).toBe(2);
    expect(peaceFooting(e, 'USA')).toBe(0.35);
    // off: the calendar's table, whatever the meter reads
    const off = fresh(false);
    while (off.turn < 9) month(off, 90, false);
    expect(peaceFooting(off, 'USA')).toBe(0.1);
    month(off, 0, false); expect(peaceFooting(off, 'USA')).toBe(0.2);
    while (off.turn < 19) month(off, 0, false);
    expect(peaceFooting(off, 'USA')).toBe(0.35);
  });

  it('the player\'s America is told once in the month of each step, and at war the climb starts from where the table stood', () => {
    const told = (x: Game): number => x.headlines.filter((h) => /industry turns more of its work to arms: \d+ in 100/.test(h.text)).length;
    const g = fresh(true, seated);
    while (g.turn < 5) month(g, 0, false);
    expect(told(g)).toBe(0);
    month(g, ARMCLOCK.industry.at[0] + 1, false);
    expect(told(g)).toBe(1);
    expect(g.headlines.filter((h) => /industry turns more of its work to arms/.test(h.text))[0].turn).toBe(g.turn);
    // the calendar's own line stays silent where the rule reads: not next month, and not in June 1940
    for (; g.turn < 11; ) { month(g, 10, false); peaceStepNews(g); }
    expect(told(g)).toBe(1);
    // struck in the summer of 1940: the climb of war starts from the 20 in 100 the meter had reached, and the
    // table does not jump to its last row because the patience of a country at war is spent
    declareWar(g, 'JAP', 'USA');
    month(g, 100, false);
    expect(peaceFooting(g, 'USA')).toBe(0.2);
    expect(warFooting(g, 'USA')).toBeGreaterThanOrEqual(0.2);
    expect(warFooting(g, 'USA')).toBeLessThan(0.35);
    expect(told(g)).toBe(1);
  });
});

describe('the fleets', () => {
  const diff = (a: Game, b: Game): number[] => big(a).map((x, i) => x - big(b)[i]);
  const AWAY = [-3, -1, 3, 1], HOME = [0, 0, 0, 0];

  it('the rule stands for exactly the eight dated rows that send Yorktown and three battleships to the Atlantic and back', () => {
    const rows = ((far as any).navy.arrivals as any[]).filter((r) => r[1] === 'USA');
    const R = ARMCLOCK.fleet.rows, all = [...R.out, ...R.back, ...R.after];
    expect(all.length).toBe(8);
    for (const [turn, name] of all) expect(rows.filter((r) => r[0] === turn && r[2] === name).length, `${turn} ${name}`).toBe(1);
    const sum = (list: [number, string][], c: string): number => list.reduce((n, [turn, name]) => n + (rows.find((r) => r[0] === turn && r[2] === name)![3][c] ?? 0), 0);
    for (const c of ['bb', 'cv']) { expect(sum(R.out, c)).toBe(0); expect(sum([...R.back, ...R.after], c)).toBe(0); }
  });

  it('the ships leave when patience reaches the mark, not in May 1941, and come back the month Japan is at war with America', () => {
    // (the twin: the same months with a patience that never reaches the mark, so only the transfer differs)
    const g = fresh(), twin = fresh();
    const both = (p: number): void => { seaMonth(g, p); seaMonth(twin, Math.min(p, 10)); };
    while (g.turn < 22) { both(ARMCLOCK.fleet.out - 1); expect(diff(g, twin), `month ${g.turn}`).toEqual(HOME); }
    both(ARMCLOCK.fleet.out);
    expect(diff(g, twin)).toEqual(AWAY);
    const told = g.headlines.filter((h) => h.turn === g.turn && /Yorktown/.test(h.text));
    expect(told.length).toBe(1);
    expect(told[0].text).toMatch(/from the Pacific, join the Atlantic Fleet\.$/);
    // January 1942 passes at peace: they stay where they are
    while (g.turn < 32) { both(60); expect(diff(g, twin), `month ${g.turn}`).toEqual(AWAY); }
    declareWar(g, 'JAP', 'USA'); declareWar(twin, 'JAP', 'USA');
    both(100);
    expect(diff(g, twin)).toEqual([-1, 0, 1, 0]);
    expect(g.headlines.filter((h) => h.turn === g.turn && /Yorktown, back from the Atlantic/.test(h.text)).length).toBe(1);
    both(100);
    expect(diff(g, twin)).toEqual(HOME);
    for (let k = 0; k < 3; k++) { both(100); expect(diff(g, twin)).toEqual(HOME); }
  }, 600000);

  it('if Japan strikes first they never leave, whatever the calendar says', () => {
    const g = fresh(), cal = fresh(false);
    const both = (p: number): void => { seaMonth(g, p); seaMonth(cal, p); };
    while (g.turn < 15) both(20);
    declareWar(g, 'JAP', 'USA'); declareWar(cal, 'JAP', 'USA');
    while (g.turn < 20) { both(100); expect(diff(g, cal), `month ${g.turn}`).toEqual(HOME); }
    // May 1941: the calendar sends them away from a Pacific at war; the rule keeps them
    both(100);
    expect(diff(cal, g)).toEqual(AWAY);
    expect(g.flags['armclock:out']).toBe(-1);
    while (g.turn < 28) { both(100); expect(diff(cal, g), `month ${g.turn}`).toEqual(AWAY); }
    while (g.turn < 31) both(100);
    expect(diff(g, cal)).toEqual(HOME);
    expect(g.flags['armclock:back']).toBeUndefined();
  }, 600000);

  it('the player\'s America alike; and switched off while they are away, the calendar neither sends them twice nor calls them home unsent', () => {
    const g = fresh(true, seated), twin = fresh(true, seated);
    const both = (p: number): void => { seaMonth(g, p); seaMonth(twin, Math.min(p, 10)); };
    // a world that wears patience early: they leave in the autumn of 1940
    while (g.turn < 14) both(ARMCLOCK.fleet.out + 5);
    expect(g.flags['armclock:out']).toBe(2);
    expect(diff(g, twin)).toEqual(AWAY);
    const e = fresh(true, seated), eTwin = fresh(true, seated);
    const pair = (p: number): void => { seaMonth(e, p); seaMonth(eTwin, Math.min(p, 10)); };
    while (e.turn < 13) pair(30);
    pair(ARMCLOCK.fleet.out);
    expect(e.turn).toBe(14);
    expect(diff(e, eTwin)).toEqual(AWAY);
    setArmclock(e, false);
    while (e.turn < 33) { pair(50); expect(diff(e, eTwin), `month ${e.turn}`).toEqual(AWAY); }
    declareWar(e, 'JAP', 'USA'); declareWar(eTwin, 'JAP', 'USA');
    pair(100); pair(100);
    expect(diff(e, eTwin)).toEqual(HOME);
    // held past their date and then switched off: nothing is called home that never left
    const h = fresh(), hTwin = fresh();
    while (h.turn < 24) { seaMonth(h, 10); seaMonth(hTwin, 10); }
    expect(h.flags['armclock:out']).toBe(0);
    setArmclock(h, false);
    while (h.turn < 32) { seaMonth(h, 10); seaMonth(hTwin, 10); expect(diff(h, hTwin), `month ${h.turn}`).toEqual(HOME); }
  }, 600000);
});

describe('the bridge', () => {
  it('switches it on and off in any month, says so in plain words, and off again is the same save', () => {
    TC.load(world);
    const before = TC.save().text;
    expect(TC.view().armclock).toBe(false);
    const on = TC.act('armclockrule:on');
    expect(on).toMatchObject({ ok: true, note: ARMCLOCK.says.on });
    expect(TC.view().armclock).toBe(true);
    expect(armclockSet(loadGame(TC.save().text)!)).toBe(true);
    const off = TC.act('armclockrule:off');
    expect(off).toMatchObject({ ok: true, note: ARMCLOCK.says.off });
    expect(TC.view().armclock).toBe(false);
    expect(TC.save().text).toBe(before);
    for (const note of [on.note, off.note]) expect(note).not.toMatch(/armclock|\bflag|\b(USA|JAP)\b|undefined|NaN|\u2014/);
  });

  it('the ship list\'s road switches it on for a new war only when its row is turned on', () => {
    TC.load(world);
    TC.r2Ship(['armclockrule']);
    expect(TC.view().armclock).toBe(true);
    TC.load(world);
    TC.r2Ship(['rousedrule']);
    expect(TC.view().armclock).toBe(false);
  });
});

describe('the words and the C++ rows', () => {
  it('every sentence the player reads is in the data file, with no jargon and no dash', () => {
    const D = armData as unknown as { _about: Record<string, string>; says: Record<string, string> };
    expect(ARMCLOCK.says.on).toMatch(/^America arms as the war comes closer: /);
    expect(ARMCLOCK.says.off).toMatch(/^America arms by the calendar again: /);
    expect(D._about.what).toContain('\'armclockrule:on\'');
    expect(JSON.stringify(D.says)).not.toMatch(/\u2014|\u2013|armclock|\bflag\b|\bturn \d|\bUSA\b|\bJAP\b/);
    for (const s of Object.values(D.says)) expect(s.trim().length).toBeGreaterThan(10);
  });

  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON by Brian\'s pick', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h'), sh = src('Campaign/CampaignOptionShelves.h');
    expect(ship).toMatch(/\{ TEXT\("armclock"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("armclockrule"\), true, TEXT\("America arms as the war comes closer \(armclock\.ts, built 24 Dec 2026\): ON since 24 Dec 2026, Brian's pick on a card.*the C\+\+ rows NOT COMPILED[^"]*"\), false \},/);
    expect(ship.match(/TEXT\("armclockrule"\)/g)!.length).toBe(1);
    expect(pc).toContain('Add(TEXT("armclockrule"), TEXT("America arms as the war comes closer")');
    expect(pc).toContain('Now.bArmClock ? TEXT("ON") : TEXT("OFF"), Now.bArmClock);');
    expect(pc).toContain('Id == TEXT("armclockrule") ? Now.bArmClock');
    expect(pc).toContain('|| Id == TEXT("armclockrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("armclock"), Out.bArmClock)');
    expect(cv).toContain('bool bArmClock = false;');
    expect(sh).toContain('{ TEXT("armclockrule"), TEXT("rivals") }');
  });
});
