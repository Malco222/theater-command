// Japan's war plans, the muster (release 2, src/campaign/roads.ts, data/campaign/roads.json 'muster'; 22 December
// 2026). Where Japan's war plans read, the landing forces of the strike south and the shipping that carries them are
// gathered by the staff when it prepares, by cause, and no longer given on a date (the rows of November 1941, the
// sea lift of October 1941).
//
// Whole-world wars nobody plays, started as the bridge starts them with the ship list of far-roads-same-save-r2 and
// the switch put on by its act (the ship list writes its own `r2:<id>` flag: the act is the switch). Held here:
//   1. seed 23, whose staff begins to prepare in 1940 on Britain's other war: nothing of the plan forms before it
//      prepares; no row comes twice, on its call or again on its date; the lift ends at the record's figure and never
//      above it, and is not given on the date; nothing of it is free (Japan's men under arms and in reserve together
//      do not rise by more than the classes that came of age); the month it begins, its reserve of men and its
//      treasury fall by what the rows and the ships cost, a Japan with an empty treasury gathers nothing, and a Japan
//      short of men does not begin; and with its cause gone for as long as its patience it stands down: the ships
//      go back to trade and the rows that formed stand;
//   2. a save made in the middle of the preparation, read back in, is the same save, and plays the same months;
//   3. a staff that never has cause: the rows' dates pass and nothing forms, nothing is struck for its half year, and
//      the lift stays where it was; given cause afterwards, each row forms once;
//   4. a player's Japan: with the switch off its rows and its lift come by their dates; with it on they come when he
//      orders the southern army gathered (the room THE SOUTHERN ARMY), at the staff's own pace and price, once each,
//      and never on a date; and nobody else has the room.
// (A tuning pass of roads.json may move seed 23's months: the months named here move with it, the rest must hold.)
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { classNow, menLeft } from '../src/campaign/manpower';
import { PACIFIC } from '../src/campaign/pacific';
import { ROADS, musterList, preparing, roadAt, roadsMonth, roadsOn, seatOrder, seatView } from '../src/campaign/roads';
import { loadGame, saveGame } from '../src/campaign/save';
import { passMonth, runTurnAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
/** The rules that ship ON in Release2Ship.cpp on fdfde960 (its CampaignRule rows with bShips true, in the file's order), copied. */
const SHIP = ['spydroprule', 'spycoverrule', 'spyradiorule', 'dummyrule', 'armsrule', 'swaprule', 'liesrule', 'nicknames', 'marked', 'taskforcerule',
  'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule', 'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule',
  'secondyardrule', 'towntitlesrule', 'bombedbuildingsrule', 'townsgrowrule', 'governorsrule', 'sheltersrule', 'railtownsrule', 'evacworksrule',
  'builderssoldiersrule', 'crewrollrule', 'diaryrule', 'interceptsrule', 'bargainsrule', 'splitsalerule', 'borderwatchrule', 'surplusrule', 'vetcadresrule',
  'rushrule', 'refillrule', 'retrainrule', 'owncorpsrule', 'traitsrule', 'habitsrule', 'handdownrule', 'groupsrule', 'columns', 'logistics:lorryShift',
  'logistics:wagons', 'logistics:dumps', 'seekoncerule', 'rousedrule'];

function start(seed: number, human: string | null, on: boolean): Game {
  const o: Record<string, unknown> = { view: 'grand', human, seed, world: true, ship: SHIP.slice() };
  if (human) {
    const door = TC().starts() as { level?: string; depth?: string };
    if (door.level) o.level = door.level;
    if (door.depth) o.depth = door.depth;
  }
  TC().start(o);
  TC().r2Ship(SHIP);
  if (on) expect((TC().act('roadsrule:on') as { ok: boolean }).ok).toBe(true);
  return loadGame((TC().save() as { text: string }).text)!;
}
const J = 'JAP';
const LIFT = PACIFIC!.lift!.own!.JAP;
const lift0 = LIFT[0][1], lift1 = LIFT[LIFT.length - 1][1], liftDate = LIFT[1][0];
/** Japan's men under arms, on the map and at sea, in divisions' worth. */
const arms = (g: Game): number => g.corps.filter((c) => c.nat === J && !c.dead).reduce((s, c) => s + c.divs * c.str, 0)
  + (g.atSea ?? []).filter((v) => v.nat === J && !g.corps.includes(v.corps)).reduce((s, v) => s + v.corps.divs * v.corps.str, 0);
/** How many living corps of Japan's carry each name. */
const named = (g: Game, names: string[]): Record<string, number> => Object.fromEntries(names.map((nm) => [nm, g.corps.filter((c) => c.nat === J && !c.dead && c.name === nm).length + (g.atSea ?? []).filter((v) => v.nat === J && !g.corps.includes(v.corps) && v.corps.name === nm).length]));

describe('the muster: a staff with cause in 1940 gathers its landing forces and its shipping then, and pays for them', () => {
  it('seed 23: nothing before it prepares, no row twice, the lift whole and never more, nothing free; and a save made mid-preparation is the same war', () => {
    const g = start(23, null, true);
    expect(roadsOn(g)).toBe(true);
    // (One row re-forms a regiment that stands on the map from the first day under the same name, the 4th Tank Regiment: it is not counted by name.)
    const rows = musterList(g), names = rows.map((r) => r.name).filter((nm) => !g.corps.some((c) => c.nat === J && c.name === nm));
    expect(rows.length - names.length).toBeLessThanOrEqual(1);
    // (The plan's ten landing forces are among them, and the rows keep the record's dates: month 27, the Guards' pair 24.)
    expect(rows.length).toBeGreaterThanOrEqual(20);
    expect(rows.every((r) => r.due >= 24 && r.due <= 27)).toBe(true);
    const ids: Record<string, Set<number>> = Object.fromEntries(names.map((nm) => [nm, new Set<number>()]));
    let began = 0, whole = 0, total0 = 0, classes = 0, mid: { text: string; saves: string[] } | null = null, before = '';
    const lifts: number[] = [];
    for (let m = 1; m <= 30; m++) {
      const was = saveGame(g), prepared = preparing(g), liftWas = g.nations[J].sealift;
      if (began && m <= began + 6) classes += classNow(g, J);
      runTurnAI(g);
      lifts[m] = g.nations[J].sealift;
      for (const c of g.corps) if (c.nat === J && ids[c.name]) ids[c.name].add(c.id);
      if (!began && preparing(g)) { began = m; before = was; const b = loadGame(was)!; total0 = arms(b) + menLeft(b, J); classes += classNow(b, J); }
      // (No ship comes but by the muster's hand: never while the staff is not preparing, and not on the record's date.)
      if (!prepared && !preparing(g)) expect(g.nations[J].sealift, `month ${m}`).toBe(liftWas);
      if (!whole && g.nations[J].sealift >= lift1) whole = m;
      if (!began) expect(Object.values(named(g, names)).reduce((a, b) => a + b, 0), `month ${m}`).toBe(0);
      // (Six months on every row called has formed: what Japan has in all is no more than it had and the classes since.)
      if (began && m === began + 6) expect(arms(g) + menLeft(g, J)).toBeLessThan(total0 + classes + 0.05);
      // 2. The save made in the middle: some rows called and not yet formed, the shipping part gathered.
      if (began && !mid && preparing(g) && g.nations[J].sealift < lift1) {
        const text = saveGame(g), copy = loadGame(text)!;
        expect(saveGame(copy)).toBe(text);
        expect(musterList(copy).some((r) => r.called !== null && !r.sent)).toBe(true);
        mid = { text, saves: [] };
        for (let k = 0; k < 3; k++) { runTurnAI(copy); mid.saves.push(saveGame(copy)); }
      } else if (mid && mid.saves.length) expect(saveGame(g) === mid.saves.shift(), `month ${m}, against the save read back`).toBe(true);
    }
    // It began in 1940, long before the dates, and struck before them too.
    expect(began).toBeGreaterThan(5);
    expect(began).toBeLessThan(16);
    expect(roadAt(g)).toBeGreaterThan(began + 1);
    expect(roadAt(g)).toBeLessThan(24);
    expect(mid).not.toBeNull();
    // The lift: the record's figure, reached while it prepared, and the date added nothing on top.
    expect(whole).toBeGreaterThan(began);
    expect(whole).toBeLessThan(liftDate);
    expect(Math.max(...lifts.slice(1))).toBe(lift1);
    expect(lifts[30]).toBe(lift1);
    expect(lifts[began - 1]).toBe(lift0);
    // No row twice: each name was carried by one corps at most in thirty months, through its call and its date.
    for (const nm of names) expect(ids[nm].size, nm).toBeLessThanOrEqual(1);
    const end = musterList(g);
    expect(end.filter((r) => r.sent === 1).length).toBeGreaterThanOrEqual(15);
    // (Every row that formed was called first, and none is left to come by a date now past.)
    for (const r of end) if (r.sent === 1) expect(r.called, r.name).not.toBeNull();

    // The month it began, read on the save of the month before: the staff's own step, alone, its cause made sure of
    // (the step is read here before the month's other countries have moved, so every road's bar is put under any press).
    const bars = ROADS.roads.map((r) => r.gather);
    try {
      for (const r of ROADS.roads) r.gather = 0.01;
      const a = loadGame(before)!, men0 = menLeft(a, J), pp0 = a.nations[J].pp;
      expect(roadsMonth(a, J)).toBe(true);
      expect(preparing(a)).toBe(true);
      const called = musterList(a).filter((r) => r.called !== null);
      expect(called.length).toBeGreaterThan(0);
      const paid = called.reduce((s, r) => s + ((a.flags[`muster:m:${r.i}`] ?? 1) - 1) / 1000, 0);
      expect(paid).toBeGreaterThan(0);
      expect(men0 - menLeft(a, J)).toBeCloseTo(paid, 6);
      const ships = a.nations[J].sealift - lift0;
      expect(ships).toBe(ROADS.muster.lift.month);
      expect(pp0 - a.nations[J].pp).toBeGreaterThanOrEqual(ships * ROADS.muster.lift.pp + paid * ROADS.muster.pp - 1e-6);
      // An empty treasury: it prepares, and gathers nothing.
      const poor = loadGame(before)!;
      poor.nations[J].pp = 0;
      roadsMonth(poor, J);
      expect(preparing(poor)).toBe(true);
      expect(musterList(poor).filter((r) => r.called !== null)).toEqual([]);
      expect(poor.nations[J].sealift).toBe(lift0);
      // Short of men: it does not begin.
      const bled = loadGame(before)!;
      bled.flags[`mp:${J}`] = ROADS.muster.men.begin - 1;
      roadsMonth(bled, J);
      expect(preparing(bled)).toBe(false);
      expect(bled.nations[J].sealift).toBe(lift0);
      expect(menLeft(bled, J)).toBe(ROADS.muster.men.begin - 1);
    } finally { ROADS.roads.forEach((r, k) => { r.gather = bars[k]; }); }

    // Standing down, on the save made mid-preparation: its cause gone (every bar far above its press) for as many
    // months as the staff's patience, the ships go back to trade and what has formed stands; nothing is refunded.
    try {
      for (const r of ROADS.roads) r.gather = 99;
      const d = loadGame(mid!.text)!, had = d.nations[J].sealift, formed = musterList(d).filter((r) => r.sent === 1).length, pp = d.nations[J].pp;
      expect(had).toBeGreaterThan(lift0);
      for (let k = 1; k < ROADS.muster.patience; k++) { roadsMonth(d, J); expect(preparing(d), `month ${k}`).toBe(true); }
      roadsMonth(d, J);
      expect(preparing(d)).toBe(false);
      expect(d.nations[J].sealift).toBe(lift0);
      expect(d.nations[J].pp).toBeLessThanOrEqual(pp);
      expect(musterList(d).filter((r) => r.sent === 1).length).toBe(formed);
      expect(d.headlines.some((h) => h.text === ROADS.says.stood)).toBe(true);
      // (And nothing more is called while it stands down.)
      const calledThen = musterList(d).filter((r) => r.called !== null).length;
      roadsMonth(d, J);
      expect(musterList(d).filter((r) => r.called !== null).length).toBe(calledThen);
      expect(d.nations[J].sealift).toBe(lift0);
    } finally { ROADS.roads.forEach((r, k) => { r.gather = bars[k]; }); }
  }, 900000);
});

describe('the muster: a staff with no cause', () => {
  it('the dates pass and nothing forms, nothing is struck, the lift stays; given cause, each row forms once', () => {
    const U = ROADS.muster, kept = { oil: U.oil, gather: ROADS.roads.map((r) => r.gather), pressed: ROADS.go.pressed };
    try {
      // (No cause can be reached: every road's press, the oil reading and the oil that presses are put out of reach.)
      U.oil = 9; ROADS.go.pressed = 9;
      for (const r of ROADS.roads) r.gather = 99;
      const g = start(5, null, true);
      const names = musterList(g).map((r) => r.name).filter((nm) => !g.corps.some((c) => c.nat === J && c.name === nm));
      for (let m = 1; m <= 29; m++) runTurnAI(g);
      expect(g.turn).toBe(30);
      expect(preparing(g)).toBe(false);
      expect(g.nations[J].sealift).toBe(lift0);
      expect(Object.values(named(g, names)).reduce((a, b) => a + b, 0)).toBe(0);
      expect(musterList(g).every((r) => r.called === null && r.sent === 0)).toBe(true);
      expect(g.flags['st:done:JAP:south']).toBeUndefined();
      // Cause, at last: its oil.
      U.oil = kept.oil; ROADS.go.pressed = kept.pressed;
      ROADS.roads.forEach((r, k) => { r.gather = kept.gather[k]; });
      const seen: Record<string, Set<number>> = Object.fromEntries(names.map((nm) => [nm, new Set<number>()]));
      for (let m = 0; m < 5; m++) { runTurnAI(g); for (const c of g.corps) if (c.nat === J && seen[c.name]) seen[c.name].add(c.id); }
      expect(g.nations[J].sealift).toBe(lift1);
      const end = musterList(g);
      // (Half a year past their dates, none was struck for it: those called have formed.)
      expect(end.filter((r) => r.sent === 2)).toEqual([]);
      expect(end.filter((r) => r.sent === 1).length).toBeGreaterThanOrEqual(10);
      for (const nm of names) expect(seen[nm].size, nm).toBeLessThanOrEqual(1);
    } finally {
      U.oil = kept.oil; ROADS.go.pressed = kept.pressed;
      ROADS.roads.forEach((r, k) => { r.gather = kept.gather[k]; });
    }
  }, 900000);
});

describe('a player\'s Japan: the southern army gathers on his order, never on a date (the room THE SOUTHERN ARMY)', () => {
  interface Btn { label: string; act: string; ok: boolean }
  interface Room { ok?: boolean; id: string; headline: string; note: string; top: Btn[]; sections: { rows: { title: string; lines: string[]; buttons: Btn[] }[] }[] }
  const room = (): Room => TC().page('south') as Room;
  const rooms = (): string[] => ((TC().view() as { pages?: { id: string }[] }).pages ?? []).map((x) => x.id);
  const act = (what: string): { ok: boolean; note: string } => TC().act(what) as { ok: boolean; note: string };

  it('the switch off: no such room, no such order, and his rows and his lift come by their dates, nothing of the muster kept', () => {
    const g = start(17, J, false);
    expect(room().ok).toBe(false);
    expect(act('south:go').ok).toBe(false);
    expect(seatView(g)).toBeNull();
    for (let m = 0; m < 28; m++) passMonth(g);
    expect(g.nations[J].sealift).toBe(lift1);
    expect(g.flags[`lift:own:${J}:1`]).toBe(liftDate);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('muster:'))).toEqual([]);
    expect(g.corps.some((c) => c.nat === J && !c.dead && c.name === '25th Army (5th Division)')).toBe(true);
  }, 900000);

  it('the switch on and never ordered: the dates bring neither a force nor a ship, and none is struck; ordered then, each forms once', () => {
    const g = start(17, J, true), names = musterList(g).map((r) => r.name).filter((nm) => !g.corps.some((c) => c.nat === J && c.name === nm));
    for (let m = 0; m < 28; m++) passMonth(g);
    expect(g.turn).toBeGreaterThan(liftDate + 1);
    expect(g.nations[J].sealift).toBe(lift0);
    expect(Object.values(named(g, names)).reduce((a, b) => a + b, 0)).toBe(0);
    expect(musterList(g).every((r) => r.called === null && r.sent === 0)).toBe(true);
    expect(seatOrder(g, 'go').ok).toBe(true);
    for (let m = 0; m < 6; m++) passMonth(g);
    expect(g.nations[J].sealift).toBe(lift1);
    const end = musterList(g);
    expect(end.filter((r) => r.sent === 2)).toEqual([]);
    // (All but the three whose ground is not his, and two tank regiments whose loan to the campaign is over by then.)
    const left = seatView(g)!;
    expect(end.filter((r) => r.sent === 1).length + left.waits + left.groups.flatMap((x) => x.rows).filter((r) => r.state === 'gone').length).toBe(end.length);
    expect(left.state).toBe('gathered');
    for (const [nm, n] of Object.entries(named(g, names))) expect(n, nm).toBeLessThanOrEqual(1);
  }, 900000);

  it('ordered in October 1939 through the room: it is paid for, gathered by the spring of 1940, and lands on Guam and Wake that March; stopped, the ships go back to trade', () => {
    start(17, J, true);
    expect(rooms()).toContain('south');
    const first = room();
    expect(first.headline).toBe(ROADS.seat.says.idleHead); // (one short line on the 3D page; the whole sentence opens the note)
    expect((TC().page('south') as { note: string }).note).toContain(ROADS.seat.says.idle);
    expect(first.top[0]).toMatchObject({ act: 'south:go', ok: true });
    expect(act('south:go')).toMatchObject({ ok: true, note: ROADS.seat.says.go });
    expect(act('south:go').ok).toBe(false);
    expect(act('south:first:2').ok).toBe(true);
    const now = (): Game => loadGame((TC().save() as { text: string }).text)!;
    TC().endMonth();
    // (Its turn first: the forces for Guam and Wake are of the first month's.)
    let g = now();
    expect(named(g, ['South Seas Detachment'])['South Seas Detachment']).toBe(1);
    for (let m = 0; m < 5; m++) TC().endMonth();
    g = now();
    expect(g.nations[J].sealift).toBe(lift1);
    expect(room().headline).toBe(ROADS.seat.says.gathered);
    expect(g.headlines.filter((h) => h.text === ROADS.seat.says.done).length).toBe(1);
    // (The division the record renames in the same October is waited for, not paid for in new men and lost.)
    for (const r of musterList(g).filter((x) => x.sent === 1)) expect(g.corps.some((c) => c.nat === J && !c.dead && c.name === r.name), r.name).toBe(true);
    const text = (TC().save() as { text: string }).text;
    expect((TC().declare('USA') as { ok: boolean }).ok).toBe(true);
    const id = (nm: string): number => g.byName[nm].id;
    for (const [nm, isle] of [['South Seas Detachment', 'Guam'], ['Naval landing force (Maizuru 2nd, for Wake)', 'Wake']]) {
      const c = g.corps.find((x) => x.nat === J && x.name === nm)!;
      expect((TC().landOn([c.id], id(isle)) as { ok: boolean }).ok, isle).toBe(true);
    }
    // Stopped instead: the ships go, the forces stay, and it may be ordered again.
    TC().load(text);
    expect(room().top[0].act).toBe('south:stop');
    expect(act('south:stop')).toMatchObject({ ok: true, note: ROADS.seat.says.stopShips });
    g = now();
    expect(g.nations[J].sealift).toBe(lift0);
    expect(named(g, ['South Seas Detachment'])['South Seas Detachment']).toBe(1);
    expect(room().top[0]).toMatchObject({ act: 'south:go', ok: true });
  }, 900000);

  it('nobody else has the room: a player\'s Britain, and a Japan that keeps the book', () => {
    start(17, 'UK', true);
    expect(room().ok).toBe(false);
    TC().start({ view: 'grand', human: J, seed: 17, world: true, history: 1, ship: SHIP.slice() });
    act('roadsrule:on');
    expect(room().ok).toBe(false);
  }, 300000);
});
