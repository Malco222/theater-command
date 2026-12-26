// Grounded aircraft burn less (release 2, src/campaign/grounded.ts and groundstaff.ts; built 25 December 2026, off
// until the owner answers). The fault, found by playing Japan through a whole Pacific war by hand: its aircraft burned
// more oil than all that came in, and the game's own page said "resting them saves nothing", because an air group
// burned the same flying or idle. Here: what a resting group burns and where the books show it, what it is left out
// of, which groups count as quiet, the player's two orders and their words, the OIL page and the chief's row, what a
// computer's air staff does when its oil is short, what the switch leaves alone when off, and the C++ rows (NOT
// COMPILED where they were written).
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { airOverBattle, airUpkeep, kmTo, kmToSea, airRange } from '../src/campaign/air';
import { groupJobs } from '../src/campaign/airwar';
import { airOver } from '../src/campaign/columns';
import { createGame } from '../src/campaign/game';
import { GROUNDED, groundedOn, groundedSays, groundedSet, restBurn, restIsNew, restOrdered, restRipens, setGrounded, standsDown } from '../src/campaign/grounded';
import { backOnPatrol, groundRow, lately, quietGroups, restingGroups, restingMissed, staffGrounds, standDownQuiet } from '../src/campaign/groundstaff';
import { RES, resourcesTick, stores } from '../src/campaign/resources';
import { KEEP_REPORTS, loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, orderAir, passMonth, stepAI } from '../src/campaign/turn';
import type { AirFleet, AirReport, BattleReport, Game, SeaReport } from '../src/campaign/types';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Section { heading: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string; tip?: string }[] }[] }
const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; view(): { grounded: boolean; todo: Row[] }; save(): { text: string }; endMonth(): unknown;
  act(a: string): { ok: boolean; note: string; open?: string }; r2Ship(acts: string[]): unknown;
  page(id: string): { title: string; headline: string; sections: Section[] };
} }).TC;

const S = GROUNDED.says, AIR = RES.oil.need.air;

/** A war as the 3D game opens it on the map of Europe, with this country in the player's hands. */
function seated(nat: string): Game {
  const g = startOpen(createGame(5, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
let base = '';
beforeAll(() => { base = saveGame(seated('GER')); }, 300000);

/** Germany's war in its first month, as it opens. */
const first = (on: boolean): Game => { const g = loadGame(base)!; if (on) setGrounded(g, true); return g; };
/** The same war said to be in its tenth month, with nothing in its record: no battle, no raid, no sea fight since last month. */
const later = (on = true): Game => { const g = first(on); g.turn = 10; return g; };
const grp = (g: Game, name: string): AirFleet => { const f = g.airFleets.find((x) => x.nat === 'GER' && x.name === name); if (!f) throw new Error(`no group ${name}`); return f; };
const names = (fs: AirFleet[]): string[] => fs.map((f) => f.name).sort();
const german = (g: Game): AirFleet[] => g.airFleets.filter((f) => f.nat === 'GER');
const oil = (g: Game) => stores(g, 'GER')!.oil;
const line = (g: Game, key: string) => oil(g).spend.find((l) => (l as { key?: string }).key === key) as { amount: number; count?: number; label: string } | undefined;

let ids = 90000;
const battle = (g: Game, turn: number, region: number, att: string, def: string): void => {
  g.reports.push({ id: ids++, turn, week: 1, region, regionName: g.regions[region].name, attNat: att, defNat: def, attackers: [], defenders: [], lines: [], aPower: 1, dPower: 1, odds: 1, level: 'marginal', taken: false, attLost: 0, defLost: 0, prisoners: 0 } as unknown as BattleReport);
};
const raid = (g: Game, turn: number, region: number, att: string, def: string): void => {
  g.airReports.push({ id: ids++, turn, mission: 'bomb', region, zone: -1, place: g.regions[region].name, attNat: att, defNat: def, att: [], def: [], lines: [], odds: 1, level: 'marginal', won: false, sky: false, hold: 0, result: '' } as unknown as AirReport);
};
const seaFight = (g: Game, turn: number, zone: number, att: string, def: string): void => {
  g.seaReports.push({ id: ids++, turn, zone, zoneName: g.seas[zone].name, attNat: att, defNat: def, att: [], def: [], lines: [], aPower: 1, dPower: 1, odds: 1 } as unknown as SeaReport);
};
/** Every German group but these has flown a raid this month: only these can be quiet. */
const onlyThese = (g: Game, ...keep: string[]): void => { for (const f of german(g)) if (!keep.includes(f.name)) f.flew = g.turn; };
/** Germany whose lorried army burns more oil than comes in, with depots that last this many months. */
function short(g: Game, months: number): void {
  for (const c of g.corps) if (c.nat === 'GER' && c.kind === 'inf') c.kind = 'mot';
  const b = oil(g);
  expect(b.net, 'more goes out than comes in').toBeLessThan(-1);
  g.nations.GER.res!.oil = -b.net * (months + 0.5);
}

describe('what a resting group burns', () => {
  it('the table: a quarter, and the record is read this month and last', () => {
    expect(GROUNDED.burn).toBe(0.25);
    expect(GROUNDED.burn).toBe(RES.oil.need.port);
    expect(GROUNDED.quiet.months).toBe(2);
    expect(GROUNDED.staff).toEqual({ left: 3, back: 6 });
  });

  it('with the rule off it burns in full, and the books have one line for all aircraft', () => {
    const g = first(false), was = oil(g).need;
    grp(g, '1. Fliegerdivision').mission = 'rest';
    expect(oil(g).need).toBeCloseTo(was, 9);
    expect(line(g, 'air')).toMatchObject({ count: 2500 });
    expect(line(g, 'air')!.amount).toBeCloseTo(2500 * AIR, 9);
    expect(line(g, 'rest')?.amount ?? 0).toBe(0);
    expect(restBurn(g, grp(g, '1. Fliegerdivision'))).toBe(1);
    expect(standsDown(g, grp(g, '1. Fliegerdivision'))).toBe(false);
  });

  it('with it on it burns a quarter, on a line of its own', () => {
    const g = first(true), was = oil(g).need, f = grp(g, '1. Fliegerdivision');
    expect(f.bmr).toBe(250);
    f.mission = 'rest';
    expect(standsDown(g, f)).toBe(true);
    expect(restBurn(g, f)).toBe(0.25);
    expect(was - oil(g).need).toBeCloseTo(250 * AIR * 0.75, 9);
    expect(line(g, 'air')).toMatchObject({ count: 2250 });
    expect(line(g, 'air')!.amount).toBeCloseTo(2250 * AIR, 9);
    expect(line(g, 'rest')).toMatchObject({ count: 250, label: 'Aircraft stood down' });
    expect(line(g, 'rest')!.amount).toBeCloseTo(250 * AIR * 0.25, 9);
  });

  it("the month's own books take a quarter from the depots, and the depots' size is counted with every group flying", () => {
    const take = (on: boolean): { left: number; cap: number } => {
      const g = first(on);
      grp(g, '1. Fliegerdivision').mission = 'rest'; grp(g, '2. Fliegerdivision').mission = 'rest';
      g.nations.GER.res!.oil = 5;
      const cap = oil(g).cap;
      resourcesTick(g, 'GER');
      return { left: g.nations.GER.res!.oil, cap };
    };
    const off = take(false), on = take(true);
    expect(on.left - off.left).toBeCloseTo(500 * AIR * 0.75, 6);
    expect(on.cap).toBeCloseTo(off.cap, 9);
  });
});

// (The find of the thread that tries to break the game, 26 December 2026: every group up through his own turn, with all
// they add over his attacks, all put to rest as his last act, and a quarter's bill for a month they flew. The Soviet
// Union of December 1941 made +31.9 oil a month that way in place of +8.5.)
describe('the rest counts from the month after the order', () => {
  const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('grounded:new:'));

  it("a player's group ordered to rest flies nothing at once, and burns in full until his next month has opened", () => {
    const g = first(true), f = grp(g, '1. Fliegerdivision'), was = oil(g).need;
    expect(orderAir(g, f.id, 'rest')).toBe(true);
    expect(standsDown(g, f)).toBe(true);
    expect(restIsNew(g, f)).toBe(true);
    expect(restBurn(g, f)).toBe(1);
    expect(oil(g).need).toBeCloseTo(was, 9);
    expect(line(g, 'rest')).toBeUndefined();
    restRipens(g, 'GER');
    expect(marks(g)).toEqual([]);
    expect(restIsNew(g, f)).toBe(false);
    expect(restBurn(g, f)).toBe(0.25);
    expect(was - oil(g).need).toBeCloseTo(250 * AIR * 0.75, 9);
  });

  it('put back up and stood down again in the same month, it pays that month in full again', () => {
    const g = first(true), f = grp(g, 'Jagdgeschwader 1'), had = f.mission, at = f.target;
    expect(orderAir(g, f.id, 'rest')).toBe(true); restRipens(g, 'GER');
    expect(restBurn(g, f)).toBe(0.25);
    // an order to rest for a group that rests already changes nothing
    orderAir(g, f.id, 'rest');
    expect(restBurn(g, f)).toBe(0.25);
    expect(orderAir(g, f.id, had, at)).toBe(true);
    expect(restBurn(g, f)).toBe(1);
    expect(orderAir(g, f.id, 'rest')).toBe(true);
    expect(restIsNew(g, f)).toBe(true);
    expect(restBurn(g, f)).toBe(1);
  });

  it('the order STAND DOWN THE QUIET GROUPS marks its groups the same way', () => {
    const g = later();
    onlyThese(g, 'Jagdgeschwader 1', 'Jagdgeschwader 2');
    const was = oil(g).need;
    standDownQuiet(g, 'GER');
    expect(marks(g)).toHaveLength(2);
    expect(oil(g).need).toBeCloseTo(was, 9);
    restRipens(g, 'GER');
    expect(was - oil(g).need).toBeCloseTo(300 * AIR * 0.75, 9);
  });

  it("the cheat is closed: up through his turn and rested for the bill, the month's oil is taken in full, and a quarter the month after", () => {
    // Two wars alike to the last order: in one the mark is taken off by hand, as the rule read before the mend.
    const played = (cheat: boolean): { left: number; saved: number } => {
      const g = first(true), f = grp(g, '1. Fliegerdivision'), two = grp(g, '2. Fliegerdivision');
      orderAir(g, f.id, 'rest'); orderAir(g, two.id, 'rest');
      if (cheat) for (const k of marks(g)) delete g.flags[k];
      g.nations.GER.res!.oil = 40;
      expect(passMonth(g)).toBe(true);
      const left = g.nations.GER.res!.oil;
      expect(marks(g)).toEqual([]);
      expect(restBurn(g, f)).toBe(0.25);
      g.nations.GER.res!.oil = 40;
      const before = saveGame(g);
      resourcesTick(g, 'GER');
      const rested = g.nations.GER.res!.oil;
      // and the same count with both groups flying, on the same war
      const up = loadGame(before)!;
      for (const x of german(up)) if (x.mission === 'rest') x.mission = 'support';
      resourcesTick(up, 'GER');
      return { left, saved: rested - up.nations.GER.res!.oil };
    };
    const mended = played(false), old = played(true);
    expect(old.left - mended.left).toBeCloseTo(500 * AIR * 0.75, 6);
    expect(mended.saved).toBeCloseTo(500 * AIR * 0.75, 6);
  }, 300000);

  it("a computer country's groups are not marked: its staff stands them down once, as its own month opens", () => {
    const g = first(true), f = g.airFleets.find((x) => x.nat === 'FRA')!;
    restOrdered(g, f); f.mission = 'rest';
    expect(marks(g)).toEqual([]);
    expect(restBurn(g, f)).toBe(0.25);
  });

  it('with the switch off nothing is marked, and switching it off takes the marks with it', () => {
    const off = first(false), f = grp(off, '1. Fliegerdivision');
    orderAir(off, f.id, 'rest');
    expect(marks(off)).toEqual([]);
    expect(restBurn(off, f)).toBe(1);
    const on = first(true);
    orderAir(on, grp(on, '1. Fliegerdivision').id, 'rest');
    expect(marks(on)).toHaveLength(1);
    setGrounded(on, false);
    expect(marks(on)).toEqual([]);
  });
});

describe('what a resting group is left out of', () => {
  it('the aircraft counted over a land battle', () => {
    const over = (on: boolean, rest: boolean): number => {
      const g = first(on);
      if (rest) grp(g, 'Jagdgeschwader 1').mission = 'rest';
      return airOverBattle(g, new Set(['GER']), new Set(['POL']), g.byName.Berlin.id);
    };
    expect(over(false, false)).toBe(over(true, false));
    expect(over(false, true)).toBe(over(false, false));
    expect(over(true, false) - over(true, true)).toBe(150);
  });

  it('a supply column it never guarded, rule on or off: that count is left as it was', () => {
    const hunted = (on: boolean, rest: boolean): number => {
      const g = first(on);
      // British bombers over Berlin, and Berlin's own fighters against them
      const uk = g.airFleets.find((f) => f.nat === 'UK' && f.bmr > 0 && f.ship === undefined)!;
      uk.base = g.byName.Berlin.id;
      if (rest) for (const f of german(g)) if (f.ftr > 0) f.mission = 'rest';
      return airOver(g, 'GER', g.byName.Berlin.id).air;
    };
    expect(hunted(false, true)).toBeGreaterThan(hunted(false, false));
    expect(hunted(true, false)).toBe(hunted(false, false));
    expect(hunted(true, true)).toBe(hunted(false, true));
  });

  it('and the order REST AND REFIT says what it now saves', () => {
    const says = (on: boolean): string => { const g = first(on); return groupJobs(g, grp(g, 'Jagdgeschwader 1').id).find((j) => j.key === 'rest')!.forecast; };
    expect(says(false)).not.toContain('quarter');
    expect(says(true)).toBe(says(false) + ' Stood down it is not counted over a battle, and from the month after the order it burns a quarter of its oil.');
  });
});

describe('a quiet group: nothing to fly at since last month', () => {
  it("in a campaign's first months the map is asked too, and every German group has the enemy in reach", () => {
    const g = first(true), L = lately(g, 'GER');
    expect(g.turn).toBe(1);
    expect(L.hot).not.toBeNull();
    expect(quietGroups(g, 'GER')).toEqual([]);
  });

  it('with the record empty in the tenth month, all thirteen are quiet', () => {
    const g = later(), L = lately(g, 'GER');
    expect(L).toMatchObject({ from: 9, battles: [], seas: [], raids: [], hot: null });
    expect(quietGroups(g, 'GER').length).toBe(13);
    expect(german(g).length).toBe(13);
  });

  it('a war that began since last month puts the map back in', () => {
    const g = later();
    g.flags['war:GER:POL'] = 9;
    expect(lately(g, 'GER').hot).not.toBeNull();
    g.flags['war:GER:POL'] = 8;
    expect(lately(g, 'GER').hot).toBeNull();
    g.flags['war:POL:GER'] = 10;
    expect(lately(g, 'GER').hot).not.toBeNull();
  });

  it('a raid flown, a reconnaissance or a change of field since last month keeps a group up', () => {
    const g = later();
    grp(g, 'Jagdgeschwader 1').flew = 9; grp(g, 'Jagdgeschwader 2').scouted = 10; grp(g, 'Jagdgeschwader 3').moved = 9;
    grp(g, '1. Jagddivision').flew = 8; grp(g, '2. Jagddivision').moved = 8;
    const q = names(quietGroups(g, 'GER'));
    expect(q).not.toContain('Jagdgeschwader 1');
    expect(q).not.toContain('Jagdgeschwader 2');
    expect(q).not.toContain('Jagdgeschwader 3');
    expect(q).toContain('1. Jagddivision');
    expect(q).toContain('2. Jagddivision');
    expect(q.length).toBe(10);
  });

  it('a group on a raid, an escort or ground support, or on its way to another field, is never quiet', () => {
    const g = later();
    grp(g, '1. Fliegerdivision').mission = 'bomb';
    grp(g, 'Jagdgeschwader 1').escorts = grp(g, '2. Fliegerdivision').id;
    grp(g, 'Jagdgeschwader 2').close = true;
    (grp(g, 'Jagdgeschwader 3') as { way?: unknown }).way = { from: 0, to: 1 };
    grp(g, '3. Fliegerdivision').mission = 'rest';
    expect(names(german(g)).filter((n) => !names(quietGroups(g, 'GER')).includes(n))).toEqual(['1. Fliegerdivision', '3. Fliegerdivision', 'Jagdgeschwader 1', 'Jagdgeschwader 2', 'Jagdgeschwader 3']);
  });

  it("a battle of its side's within the reach of what it flies keeps it up: Berlin's bombers for Warsaw, not Berlin's fighters", () => {
    const g = later(), warsaw = g.byName.Warsaw.id;
    battle(g, 9, warsaw, 'GER', 'POL');
    const fd = grp(g, '1. Fliegerdivision'), jg = grp(g, 'Jagdgeschwader 1');
    expect(kmTo(g, fd, warsaw)).toBeLessThan(airRange(fd, g).bmr);
    expect(kmTo(g, jg, warsaw)).toBeGreaterThan(airRange(jg, g).ftr);
    const q = names(quietGroups(g, 'GER'));
    expect(q).not.toContain('1. Fliegerdivision');
    expect(q).not.toContain('2. Fliegerdivision');
    expect(q).toContain('Jagdgeschwader 1');
    // where it was the defender it is the same, and where the battle is older it is forgotten
    const h = later(); battle(h, 10, warsaw, 'POL', 'GER');
    expect(names(quietGroups(h, 'GER'))).not.toContain('1. Fliegerdivision');
    const old = later(); battle(old, 8, warsaw, 'GER', 'POL');
    expect(quietGroups(old, 'GER').length).toBe(13);
  });

  it("another war's battle is nobody's business here", () => {
    const g = later();
    battle(g, 9, g.byName.Warsaw.id, 'SOV', 'POL');
    battle(g, 9, g.byName.Warsaw.id, 'ITA', 'GRE');
    expect(lately(g, 'GER').battles).toEqual([]);
    expect(quietGroups(g, 'GER').length).toBe(13);
  });

  it("an enemy raid within its fighters' reach keeps a fighter group up, and no bomber group", () => {
    const g = later(), berlin = g.byName.Berlin.id;
    raid(g, 9, berlin, 'UK', 'GER');
    const q = names(quietGroups(g, 'GER'));
    expect(q).not.toContain('Jagdgeschwader 1');
    expect(q).not.toContain('Jagdgeschwader 2');
    expect(q).toContain('1. Fliegerdivision');
    expect(q).toContain('Jagdgeschwader 3');
    // its own raid on the enemy is not a raid to meet
    const h = later(); raid(h, 9, berlin, 'GER', 'UK');
    expect(lately(h, 'GER').raids).toEqual([]);
  });

  it("a sea fight of its side's within reach keeps it up", () => {
    const g = later();
    const fd = grp(g, '3. Fliegerdivision');
    const z = g.seas.map((_, i) => i).sort((a, b) => kmToSea(g, fd, a) - kmToSea(g, fd, b))[0];
    expect(kmToSea(g, fd, z)).toBeLessThan(airRange(fd, g).bmr);
    seaFight(g, 9, z, 'UK', 'GER');
    expect(lately(g, 'GER').seas).toEqual([z]);
    const q = names(quietGroups(g, 'GER'));
    expect(q).not.toContain('3. Fliegerdivision');
    for (const f of german(g)) expect(q.includes(f.name), f.name).toBe(!(kmToSea(g, f, z) <= Math.max(f.ftr > 0 ? airRange(f, g).ftr : 0, f.bmr > 0 ? airRange(f, g).bmr : 0)));
  });

  it('only as many reports are read as a saved game keeps, so a war played on from a save judges the same; a full record puts the map back in', () => {
    const g = later();
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    for (let i = 0; i < KEEP_REPORTS; i++) battle(g, 10, g.byName.Warsaw.id, 'SOV', 'FIN');
    const L = lately(g, 'GER');
    expect(L.battles).toEqual([]);
    expect(L.hot).not.toBeNull();
    const again = loadGame(saveGame(g))!;
    expect(again.reports.length).toBe(KEEP_REPORTS);
    expect(names(quietGroups(again, 'GER'))).toEqual(names(quietGroups(g, 'GER')));
    // one short of full, and reaching back past last month, the record is trusted again
    const h = later();
    battle(h, 8, g.byName.Warsaw.id, 'SOV', 'FIN');
    for (let i = 0; i < KEEP_REPORTS - 1; i++) battle(h, 10, g.byName.Warsaw.id, 'SOV', 'FIN');
    expect(lately(h, 'GER').hot).toBeNull();
  });

  it('none at peace, none with the rule off, none where the rules of free play do not read', () => {
    expect(quietGroups(later(false), 'GER')).toEqual([]);
    const g = later();
    expect(quietGroups(g, 'ITA')).toEqual([]);
    expect(g.nations.ITA.atWar).toEqual([]);
    delete g.flags.open;
    expect(groundedSet(g)).toBe(true);
    expect(groundedOn(g)).toBe(false);
    expect(quietGroups(g, 'GER')).toEqual([]);
  });
});

describe("the player's two orders", () => {
  it('STAND DOWN THE QUIET GROUPS rests them, and says who and what it saves', () => {
    const g = later();
    onlyThese(g, 'Jagdgeschwader 1', 'Jagdgeschwader 2');
    const did = standDownQuiet(g, 'GER');
    expect(names(did.groups)).toEqual(['Jagdgeschwader 1', 'Jagdgeschwader 2']);
    expect(did.note).toBe('Two air groups stand down: Jagdgeschwader 1 and Jagdgeschwader 2. They fly nothing until they are put back on patrol, and from next month burn 0.9 a month less.');
    expect(grp(g, 'Jagdgeschwader 1').mission).toBe('rest');
    expect(grp(g, '1. Fliegerdivision').mission).toBe('support');
    expect(names(restingGroups(g, 'GER'))).toEqual(['Jagdgeschwader 1', 'Jagdgeschwader 2']);
  });

  it('one group is said in the singular, and more than four are counted', () => {
    const one = later(); onlyThese(one, '2. Jagddivision');
    expect(standDownQuiet(one, 'GER').note).toBe('One air group stands down: 2. Jagddivision. It flies nothing until it is put back on patrol, and from next month burns 0.6 a month less.');
    const all = later();
    expect(standDownQuiet(all, 'GER').note).toBe('13 air groups stand down: Jagdgeschwader 1, Jagdgeschwader 2, 1. Fliegerdivision and 10 more. They fly nothing until they are put back on patrol, and from next month burn 7.5 a month less.');
  });

  it('with every group busy it stands nobody down and says why', () => {
    const g = later(); onlyThese(g);
    const did = standDownQuiet(g, 'GER');
    expect(did.groups).toEqual([]);
    expect(did.note).toBe('Every air group on patrol has flown, moved or had fighting within its reach since last month: nothing was stood down.');
    expect(german(g).every((f) => f.mission === 'support')).toBe(true);
  });

  it('ALL BACK ON PATROL puts every resting group back', () => {
    const g = later(); onlyThese(g, 'Jagdgeschwader 1', 'Jagdgeschwader 2');
    standDownQuiet(g, 'GER');
    expect(backOnPatrol(g, 'GER').note).toBe('Two air groups are back on patrol.');
    expect(german(g).every((f) => f.mission === 'support')).toBe(true);
    expect(backOnPatrol(g, 'GER')).toEqual({ groups: [], note: 'No air group was standing down.' });
    grp(g, 'Jagdgeschwader 3').mission = 'rest';
    expect(backOnPatrol(g, 'GER').note).toBe('One air group is back on patrol.');
  });
});

describe('the stood-down group that missed a fight', () => {
  it('nothing is said while nothing was fought within its reach', () => {
    const g = later();
    grp(g, 'Jagdgeschwader 1').mission = 'rest';
    expect(restingMissed(g, 'GER')).toEqual([]);
    expect(groundRow(g, 'GER')).toBeNull();
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    expect(groundRow(g, 'GER'), "Warsaw is beyond Berlin's fighters").toBeNull();
  });

  it('a battle within its reach is an amber row that names the group and the place', () => {
    const g = later();
    grp(g, '1. Fliegerdivision').mission = 'rest';
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    expect(groundRow(g, 'GER')).toEqual({
      k: 'page:oil', t: 'A STOOD-DOWN AIR GROUP MISSED A FIGHT', tone: 1,
      tip: '1. Fliegerdivision stands down to save oil, and since last month there was fighting within its reach: a battle at Warsaw. Stood down it flies nothing and meets no raid. Put it back on patrol with ALL BACK ON PATROL on the OIL page, or one at a time on the air group\'s own page. Click to open OIL.',
    });
  });

  it('several groups and several kinds of fight are counted, the latest place named', () => {
    const g = later(), berlin = g.byName.Berlin.id;
    grp(g, '1. Fliegerdivision').mission = 'rest'; grp(g, 'Jagdgeschwader 1').mission = 'rest';
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    raid(g, 9, g.byName.Hamburg.id, 'UK', 'GER'); raid(g, 10, berlin, 'UK', 'GER');
    const row = groundRow(g, 'GER')!;
    expect(row.t).toBe('2 STOOD-DOWN AIR GROUPS MISSED A FIGHT');
    expect(kmTo(g, grp(g, 'Jagdgeschwader 1'), g.byName.Hamburg.id)).toBeGreaterThan(airRange(grp(g, 'Jagdgeschwader 1'), g).ftr);
    expect(row.tip).toBe('Jagdgeschwader 1 and 1. Fliegerdivision stand down to save oil, and since last month there was fighting within their reach: a battle at Warsaw and a raid on Berlin. Stood down they fly nothing and meet no raid. Put them back on patrol with ALL BACK ON PATROL on the OIL page, or one at a time on the air group\'s own page. Click to open OIL.');
  });

  it('with the rule off there is no such row', () => {
    const g = later(false);
    grp(g, '1. Fliegerdivision').mission = 'rest';
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    expect(groundRow(g, 'GER')).toBeNull();
  });
});

describe("a computer's air staff when its oil is short", () => {
  /** Germany in the computer's hands, in the tenth month, its books short by its lorried army. */
  const theirs = (months: number, on = true): Game => { const g = later(on); g.human = 'FRA'; short(g, months); return g; };

  it('with three months of oil or fewer it stands its quiet groups down, and remembers that it has begun', () => {
    const g = theirs(2);
    onlyThese(g, 'Jagdgeschwader 1', 'Jagdgeschwader 2', '1. Fliegerdivision');
    expect(names(staffGrounds(g, 'GER'))).toEqual(['1. Fliegerdivision', 'Jagdgeschwader 1', 'Jagdgeschwader 2']);
    expect(grp(g, 'Jagdgeschwader 1').mission).toBe('rest');
    expect(g.flags['grounded:staff:GER']).toBe(1);
  });

  it('with five months it does not begin, but having begun it goes on until the oil lasts more than six', () => {
    const g = theirs(5);
    expect(oil(g).months).toBeGreaterThan(3);
    expect(oil(g).months).toBeLessThan(6);
    expect(staffGrounds(g, 'GER')).toEqual([]);
    expect(g.flags['grounded:staff:GER']).toBeUndefined();
    g.flags['grounded:staff:GER'] = 1;
    expect(staffGrounds(g, 'GER').length).toBe(13);
    const h = theirs(9);
    h.flags['grounded:staff:GER'] = 1;
    expect(staffGrounds(h, 'GER')).toEqual([]);
    expect(h.flags['grounded:staff:GER']).toBeUndefined();
  });

  it('a need that went unmet is short whatever the depots say', () => {
    const g = later(); g.human = 'FRA';
    expect(oil(g).months).toBe(Infinity);
    expect(staffGrounds(g, 'GER')).toEqual([]);
    g.nations.GER.res!.oilMet = 0.8;
    expect(staffGrounds(g, 'GER').length).toBe(13);
  });

  it("a group with a battle or a raid in its reach stays up, and the player's groups are never touched", () => {
    const g = theirs(2);
    raid(g, 9, g.byName.Berlin.id, 'UK', 'GER');
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    const down = names(staffGrounds(g, 'GER'));
    expect(down).not.toContain('Jagdgeschwader 1');
    expect(down).not.toContain('1. Fliegerdivision');
    expect(down).toContain('Jagdgeschwader 3');
    const mine = theirs(2); mine.human = 'GER';
    expect(staffGrounds(mine, 'GER')).toEqual([]);
    expect(staffGrounds(theirs(2, false), 'GER')).toEqual([]);
  });

  it('it is asked once the staff has based its groups and flown its raids', () => {
    const src = readFileSync('src/campaign/ai.ts', 'utf8') as string;
    expect(src).toMatch(/airAI\(g, nat, ph, planSkies\(g, nat, ph, FR\)\);\s*(\/\/[^\n]*\n\s*)*staffGrounds\(g, nat\);/);
  });
});

describe('the OIL page and the bridge', () => {
  const page = (): Section[] => TC.page('oil').sections;
  const can = (): Section['rows'] => page().find((s) => s.heading === 'WHAT YOU CAN DO')?.rows ?? [];
  const out = (): string[] => (page().find((s) => s.heading.startsWith('GOES OUT'))?.rows ?? []).map((r) => r.title);
  const said = (): string => can().map((r) => r.lines.join(' ')).join(' | ');
  const buttons = (): { label: string; act: string }[] => can().flatMap((r) => r.buttons).map((b) => ({ label: b.label, act: b.act }));

  it('with the rule off the page says what it always said, and offers no order', () => {
    const g = later(false); short(g, 2);
    TC.load(saveGame(g));
    expect(TC.view().grounded).toBe(false);
    expect(said()).toContain('Aircraft burn 10 a month whether they fly or not, so resting them saves nothing.');
    expect(buttons().filter((b) => b.act.startsWith('ground:'))).toEqual([]);
    expect(TC.act('ground:down')).toMatchObject({ ok: false, note: '' });
    expect(german(loadGame(TC.save().text)!).every((f) => f.mission === 'support')).toBe(true);
  });

  it('with it on the page names the quiet groups and what standing them down saves, with the order beside it', () => {
    const g = later(false); short(g, 2);
    TC.load(saveGame(g));
    expect(TC.act('groundedrule:on')).toMatchObject({ ok: true, note: S.on });
    expect(TC.view().grounded).toBe(true);
    expect(said()).not.toContain('saves nothing');
    expect(said()).toContain('Aircraft burn 10 a month. 13 air groups on patrol (2,500 aircraft) have had nothing to fly at since last month: no battle and no raid within their reach, and no raid of their own. Stood down they would fly nothing until you put them back on patrol, and from next month burn a quarter, 7.5 a month less.');
    expect(buttons()).toContainEqual({ label: 'STAND DOWN THE QUIET GROUPS', act: 'ground:down' });
    // it ranks with the page's other gains, by what it would save
    expect(can().find((r) => r.buttons.some((x) => x.act === 'ground:down'))!.title).toBe('Quiet air groups  \u00B7  up to 7.5 a month');
    expect(out().some((t) => t.startsWith('Aircraft stood down'))).toBe(false);
  });

  it('a press stands them down, the books show the quarter from the month after, and the second order puts them back', () => {
    const g = later(true); short(g, 2);
    onlyThese(g, 'Jagdgeschwader 1', 'Jagdgeschwader 2');
    TC.load(saveGame(g));
    const did = TC.act('ground:down');
    expect(did).toMatchObject({ ok: true, open: 'oil', note: 'Two air groups stand down: Jagdgeschwader 1 and Jagdgeschwader 2. They fly nothing until they are put back on patrol, and from next month burn 0.9 a month less.' });
    // this month's bill is still theirs in full: the books are as they were, and the page says when that ends
    expect(said()).toContain("Two air groups (300 aircraft) stand down by this month's order: 1.2 a month until next month, then 0.3.");
    expect(said()).not.toContain('in place of');
    expect(buttons()).toContainEqual({ label: 'ALL BACK ON PATROL', act: 'ground:up' });
    expect(can().find((r) => r.buttons.some((x) => x.act === 'ground:up'))!.title).toBe('Where it goes');
    expect(buttons().filter((b) => b.act === 'ground:down')).toEqual([]);
    expect(out()).toContain('Aircraft  ·  10');
    expect(out().some((t) => t.startsWith('Aircraft stood down'))).toBe(false);
    expect(TC.act('ground:down')).toMatchObject({ ok: false, note: S.didNone });
    // the same war once his next month has opened and its oil is counted
    const next = loadGame(TC.save().text)!;
    restRipens(next, 'GER');
    TC.load(saveGame(next));
    expect(said()).toContain('Two air groups (300 aircraft) stand down and burn 0.3 a month in place of 1.2.');
    expect(said()).not.toContain("this month's order");
    expect(out()).toContain('Aircraft  ·  8.8');
    expect(out()).toContain('Aircraft stood down  ·  0.3');
    expect(TC.act('ground:up')).toMatchObject({ ok: true, note: 'Two air groups are back on patrol.' });
    expect(out()).toContain('Aircraft  ·  10');
    expect(TC.act('ground:up')).toMatchObject({ ok: false, note: 'No air group was standing down.' });
  });

  it('with every group busy the page says so, points at REST AND REFIT, and offers no order', () => {
    const g = later(true); short(g, 2); onlyThese(g);
    TC.load(saveGame(g));
    expect(said()).toContain('Aircraft burn 10 a month, and every group on patrol has flown, moved or had fighting within its reach since last month. A group you order to REST AND REFIT, on its own page, flies nothing, and from the month after burns a quarter of its oil.');
    expect(buttons().filter((b) => b.act.startsWith('ground:'))).toEqual([]);
  });

  it("the chief's list carries the amber row, and the page names the group beside what it burns", () => {
    const g = later(true); short(g, 2);
    grp(g, '1. Fliegerdivision').mission = 'rest';
    battle(g, 9, g.byName.Warsaw.id, 'GER', 'POL');
    TC.load(saveGame(g));
    const row = TC.view().todo.find((r) => r.t === 'A STOOD-DOWN AIR GROUP MISSED A FIGHT');
    expect(row).toMatchObject({ k: 'page:oil', tone: 1 });
    expect(row!.tip).toContain('a battle at Warsaw');
    expect(said()).toContain('One air group (250 aircraft) stands down and burns 0.3 a month in place of 1. Since last month there was fighting within reach of 1. Fliegerdivision.');
    TC.act('groundedrule:off');
    expect(TC.view().todo.find((r) => /STOOD-DOWN/.test(r.t))).toBeUndefined();
  });

  it("the player's own air staff leaves a group he stood down as it is", () => {
    const month = (on: boolean): string => {
      const g = first(on);
      grp(g, '1. Fliegerdivision').mission = 'rest';
      TC.load(saveGame(g));
      expect(TC.act('desk:air:staff').ok).toBe(true);
      TC.endMonth();
      return grp(loadGame(TC.save().text)!, '1. Fliegerdivision').mission;
    };
    expect(month(true)).toBe('rest');
    // (with the rule off his staff orders every group afresh each month, as it always did)
    expect(month(false)).not.toBe('rest');
  }, 600000);
});

// (Played on 26 December 2026, whole wars of Germany and Britain: a command that grows forms its new groups resting, so
// that the month's aircraft go to them first. With this rule on, a player's staff takes a resting group for one he has
// stood down: three German fighter groups, some 600 aircraft, stayed on the ground from the month they formed.)
describe('a new group of a command that grows', () => {
  /** Britain as September 1940 opens: No. 11 Group passes what one group may hold, and No. 9 Group forms beside it. */
  const grown = (on: boolean, human: string | null): Game => {
    const g = startOpen(createGame(1, 'UK'));
    g.human = human;
    if (on) setGrounded(g, true);
    g.turn = 8; airUpkeep(g, 'UK');
    g.turn = 9; airUpkeep(g, 'UK');
    return g;
  };
  const formed = (g: Game): AirFleet => g.airFleets.find((f) => f.nat === 'UK' && f.name === 'No. 9 Group')!;

  it("the player's goes on patrol the month it forms, with the aircraft it was given first, and counts as stood down nowhere", () => {
    const g = grown(true, 'UK'), f = formed(g);
    expect(f.mission).toBe('support');
    expect(f.ftr, 'as many as with the rule off').toBe(formed(grown(false, 'UK')).ftr);
    expect(f.ftr).toBeGreaterThan(0);
    expect(restingGroups(g, 'UK')).toEqual([]);
    expect(restBurn(g, f)).toBe(1);
  });

  it('one the player has stood down himself stays down while another forms', () => {
    const g = startOpen(createGame(1, 'UK'));
    setGrounded(g, true);
    g.turn = 8; airUpkeep(g, 'UK');
    const own = g.airFleets.find((f) => f.nat === 'UK' && f.name === 'No. 11 Group')!;
    own.mission = 'rest';
    g.turn = 9; airUpkeep(g, 'UK');
    expect([own.mission, formed(g).mission]).toEqual(['rest', 'support']);
  });

  it("a computer's, and the player's with the rule off, form resting as they always did", () => {
    expect(formed(grown(true, 'GER')).mission).toBe('rest');
    expect(formed(grown(false, 'UK')).mission).toBe('rest');
  });
});

describe('the switch and the C++ rows', () => {
  it('keeps nothing in a save but its own flag, and nothing at all when off', () => {
    const g = first(false), was = saveGame(g);
    setGrounded(g, true);
    const on = loadGame(saveGame(g))!;
    expect(groundedSet(on)).toBe(true);
    g.flags['grounded:staff:ITA'] = 1;
    setGrounded(g, false);
    expect(saveGame(g)).toBe(was);
    expect(groundedSays(true)).toBe(S.on);
    expect(groundedSays(false)).toBe('Grounded aircraft burn less is off. An air group burns the same oil whether it flies or rests.');
  });

  it('the ship list can turn it on, and a save that carries it keeps it', () => {
    TC.load(base);
    expect(TC.view().grounded).toBe(false);
    TC.r2Ship(['groundedrule']);
    expect(TC.view().grounded).toBe(true);
    const kept = TC.save().text;
    TC.load(base); TC.load(kept);
    expect(TC.view().grounded).toBe(true);
  });

  it('ships on by the coordinator\'s choice of 26 December 2026, with its row in Options on the shelf THE AIR', () => {
    const read = (p: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${p}`, 'utf8') as string;
    const ship = read('Release2Ship.cpp');
    const row = ship.split('\n').find((l) => l.includes('TEXT("grounded"), EKind::CampaignRule'))!;
    expect(row).toContain('TEXT("groundedrule"), true,');
    expect(row).toContain('by the coordinator\'s choice of 26 December 2026, which is not the owner\'s own pick');
    expect(row.trimEnd().endsWith('false },')).toBe(true);
    const pc = read('Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('Add(TEXT("groundedrule"), TEXT("Grounded aircraft burn less"),');
    expect(pc).toContain('Now.bGrounded ? TEXT("ON") : TEXT("OFF"), Now.bGrounded);');
    expect(pc).toContain('Id == TEXT("groundedrule") ||');
    expect(pc).toContain('Id == TEXT("groundedrule") ? Now.bGrounded :');
    expect(read('Campaign/CampaignView.h')).toContain('bool bGrounded = false;');
    expect(read('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("grounded"), Out.bGrounded);');
    expect(read('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("groundedrule"), TEXT("air") }');
  });
});
