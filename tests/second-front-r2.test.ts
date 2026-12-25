// The second front comes when the map says so (release 2; the computer opponent thread's find of 25 December 2026:
// in sixteen whole wars between the computers no western corps stood on French, Italian or German ground before
// Germany fell). src/campaign/secondfront.ts, data/campaign/secondfront.json, staff.ts earlyMonth and homeGuard,
// history.ts shoreOpen, middleeast.ts homeFloor, behind the switch g.flags.secondfront. The gate: off, history's
// months shut the shores of a staff's list and Britain keeps the record's share at home, as before. On, a shore only
// its month shuts is open to a staff while it reads an opening on the enemy who holds it, and Britain keeps at home
// what covers the corps an enemy could really put ashore. The second half, the plan: a reading makes a plan that
// stands a year past its last reading; while it stands the shore stays open, the home army turns to that enemy, the
// quay is filled by rail, and after the months it takes the staff to mount a landing it sails the month every test
// passes. Its whole-world half (America's ships, the allies' forces beside one's own): second-front-plan-r2.test.ts.
import { beforeAll, afterEach, describe, expect, it } from 'vitest';
import { SECONDFRONT, planAge, planFor, planFromKey, planKey, planOn, secondFrontHelp, secondFrontOn, secondFrontWatch, setSecondFront } from '../src/campaign/secondfront';
import { atWar, createGame } from '../src/campaign/game';
import { setStop, shoreOpen, usualAhead } from '../src/campaign/history';
import { MIDDLE_EAST, homeFloor, mayLeave } from '../src/campaign/middleeast';
import { setOpenings, tasteOf } from '../src/campaign/opening';
import { loadGame, saveGame } from '../src/campaign/save';
import { OPEN, decide, earlyDoor, earlyOn, homeGuard, opensOn, planBeside, planGo, seaChance, seaFoe, startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = { turn: number; nat: string; what: 'early' | 'guard' | 'plan'; on?: string; why?: string; tied?: number; guard?: number };

const WEST = ['FRA', 'BEL', 'NED', 'LUX'];
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const field = (c: Corps, nat: string): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !c.hold && c.town === undefined;
/** Moves a corps on the map by hand. */
function put(g: Game, c: Corps, to: Region): void {
  const from = g.regions[c.reg];
  if (from) from.units = from.units.filter((u) => u !== c);
  c.reg = to.id;
  to.units.push(c);
}

let base = '';
/**
 * A war between the computers, a month old, at the dial's usual stop with 'Countries take their chance' on. The test
 * then plays the west by hand: the mainland of France and the Low Countries is Germany's to hold, with nobody else's
 * troops left on it, and Germany's field army stands where the war's first month left it, in the east.
 */
beforeAll(() => {
  const g = startOpen(createGame(3, null));
  setOpenings(g, true);
  runTurnAI(g);
  expect(atWar(g, 'UK', 'GER')).toBe(true);
  for (const r of g.regions) {
    if (!WEST.includes(r.owner) || r.overseas) continue;
    r.ctrl = 'GER';
    for (const u of r.units) if (u.nat !== 'GER') u.dead = true;
    r.units = r.units.filter((u) => !u.dead);
  }
  g.corps = g.corps.filter((c) => !c.dead);
  base = saveGame(g);
}, 240_000);
afterEach(() => { secondFrontWatch.tell = null; });

const world = (on: boolean): Game => { const g = loadGame(base)!; if (on) expect(setSecondFront(g, true)).toBe(true); return g; };
/** The harbours of the French mainland that Germany holds, and one of them within a landing of Britain's ports. */
const frenchShore = (g: Game): Region[] => g.regions.filter((r) => r.owner === 'FRA' && !r.overseas && r.ctrl === 'GER' && r.port && r.seas.length > 0 && r.nb.length > 0);
/** Germany's field army, by hand: all of it on the French harbours (true), or none of it within reach of them (false). */
function germansOnTheCoast(g: Game, there: boolean): void {
  const shore = frenchShore(g);
  const east = g.regions.find((r) => r.owner === 'GER' && r.cap) ?? g.regions.find((r) => r.owner === 'GER' && !r.port)!;
  let k = 0;
  for (const c of g.corps) {
    if (!field(c, 'GER')) continue;
    const r = g.regions[c.reg];
    if (there) put(g, c, shore[k++ % shore.length]);
    else if (r && WEST.includes(r.owner)) put(g, c, east);
  }
}
/** Britain's staff decides its month, and what the rule told of it. */
function month(g: Game, nat = 'UK'): Told[] {
  const told: Told[] = [];
  secondFrontWatch.tell = (e) => { if (e.nat === nat) told.push(e); };
  decide(g, nat);
  secondFrontWatch.tell = null;
  return told;
}

describe('The second front by the map: the switch', () => {
  it('off as a campaign starts, only in the grand campaign, and off again leaves no mark', () => {
    const plain = createGame(3, 'UK');
    expect(setSecondFront(plain, true)).toBe(false);
    const g = world(false);
    expect(secondFrontOn(g)).toBe(false);
    expect(secondFrontHelp(g)).toMatch(/keeps history's order/);
    expect(setSecondFront(g, true)).toBe(true);
    expect(secondFrontHelp(g)).toMatch(/^The second front comes when the map says so/);
    germansOnTheCoast(g, false);
    month(g);
    expect(Object.keys(g.flags).some((k) => k.startsWith('st:early:'))).toBe(true);
    expect(setSecondFront(g, false)).toBe(true);
    expect(g.flags.secondfront).toBeUndefined();
    expect(Object.keys(g.flags).filter((k) => k.startsWith('st:early:') || k.startsWith('st:guard:') || k.startsWith('st:plan'))).toEqual([]);
  });

  it('off, history\'s month shuts the French mainland to Britain\'s staff and nothing is read or written', () => {
    const g = world(false);
    germansOnTheCoast(g, false);
    const mine = (k: string): boolean => k.startsWith('st:early:') || k.startsWith('st:guard:') || k.startsWith('st:plan');
    const before = Object.keys(g.flags).filter(mine);
    const told = month(g);
    expect(told).toEqual([]);
    expect(Object.keys(g.flags).filter(mine)).toEqual(before);
    expect(before).toEqual([]);
    expect(planOn(g, 'UK', 'GER')).toBe(false);
    expect(planGo(g, 'UK', 'GER')).toBe(false);
    expect(planBeside(g, 'UK', 'GER')).toBeNull();
    const shore = frenchShore(g);
    expect(shore.length).toBeGreaterThan(0);
    expect(g.turn).toBeLessThan(OPEN.descent.planned!.UK.from!.FRA);
    for (const r of shore) { expect(opensOn(g, 'UK', r)).toBe(false); expect(earlyOn(g, 'UK', r)).toBe(false); }
  });
});

describe('The second front by the map: the shore opens on a reading', () => {
  it('his army away in the east: Britain\'s staff reads the opening and the French mainland is open to it', () => {
    const g = world(true);
    germansOnTheCoast(g, false);
    const told = month(g).filter((e) => e.what === 'early');
    expect(told.map((e) => e.on)).toContain('FRA:GER');
    const e = told.find((x) => x.on === 'FRA:GER')!;
    expect(e.tied!).toBeGreaterThan(tasteOf(g, 'UK').eye);
    const shore = frenchShore(g);
    for (const r of shore) { expect(earlyOn(g, 'UK', r)).toBe(true); expect(opensOn(g, 'UK', r)).toBe(true); }
    // (And the staff sees its chance at sea on him: the mainland was no shore to read an opening from before.)
    expect(seaChance(g, 'UK', 'GER')).not.toBeNull();
    // (Another staff's reading opens nothing for this one, and this one's nothing on another holder's shore.)
    for (const r of shore) expect(earlyOn(g, 'USA', r)).toBe(false);
  });

  it('his army on that coast: no opening, and history\'s month stands', () => {
    const g = world(true);
    germansOnTheCoast(g, true);
    // (No friend of Britain's is pressed by him either: this is the reading of his army alone.)
    for (const n of Object.values(g.nations)) if (n.id !== 'UK' && n.id !== 'GER') { n.atWar = n.atWar.filter((e) => e !== 'GER'); }
    g.nations.GER.atWar = g.nations.GER.atWar.filter((e) => e === 'UK');
    const told = month(g).filter((e) => e.what === 'early' && e.on === 'FRA:GER');
    expect(told).toEqual([]);
    for (const r of frenchShore(g)) { expect(earlyOn(g, 'UK', r)).toBe(false); expect(opensOn(g, 'UK', r)).toBe(false); }
  });

  it('a reading holds a season, the plan made with it a year past its last reading, and both are kept in a save', () => {
    const g = world(true);
    germansOnTheCoast(g, false);
    month(g);
    const r = frenchShore(g)[0];
    expect(SECONDFRONT.hold).toBe(3);
    // (The reading alone, its plan taken away: the month it is made and the two after.)
    const h = clone(g);
    delete h.flags[planKey('UK', 'GER')];
    for (let k = 0; k < 3; k++) { expect(earlyOn(h, 'UK', r)).toBe(true); h.turn++; }
    expect(earlyOn(h, 'UK', r)).toBe(false);
    expect(opensOn(h, 'UK', r)).toBe(false);
    // (With its plan: a shore once read open stays open while the plan against its holder stands.)
    const p = clone(g);
    expect(SECONDFRONT.plan.stand).toBe(12);
    for (let k = 0; k < SECONDFRONT.plan.stand; k++) { expect(planOn(p, 'UK', 'GER')).toBe(true); expect(earlyOn(p, 'UK', r)).toBe(true); expect(opensOn(p, 'UK', r)).toBe(true); p.turn++; }
    expect(planOn(p, 'UK', 'GER')).toBe(false);
    expect(earlyOn(p, 'UK', r)).toBe(false);
    expect(opensOn(p, 'UK', r)).toBe(false);
  });

  it('a staff that means to cross against the enemy it holds a fresh reading on fills its quay by rail; nobody else does', () => {
    const g = world(true);
    germansOnTheCoast(g, false);
    const ids = Object.keys(g.nations);
    // (No reading yet.)
    g.flags['st:foe:UK'] = ids.indexOf('GER') + 1;
    expect(earlyDoor(g, 'UK')).toBe(false);
    month(g);
    expect(earlyDoor(g, 'UK')).toBe(true);
    // (Its home army means to cross against another enemy, or against nobody: the reading on Germany brings no trains.)
    g.flags['st:foe:UK'] = ids.indexOf('ITA') + 1;
    expect(earlyDoor(g, 'UK')).toBe(false);
    delete g.flags['st:foe:UK'];
    expect(earlyDoor(g, 'UK')).toBe(false);
    // (A reading gone stale: the trains run on while the plan made with it stands, and no longer. The player's own country, the rule off.)
    g.flags['st:foe:UK'] = ids.indexOf('GER') + 1;
    const h = clone(g);
    h.turn += SECONDFRONT.hold;
    expect(earlyDoor(h, 'UK')).toBe(true);
    delete h.flags[planKey('UK', 'GER')];
    expect(earlyDoor(h, 'UK')).toBe(false);
    const y = clone(g);
    y.turn += SECONDFRONT.plan.stand;
    expect(earlyDoor(y, 'UK')).toBe(false);
    const p = clone(g);
    p.human = 'UK';
    expect(earlyDoor(p, 'UK')).toBe(false);
    setSecondFront(g, false);
    expect(earlyDoor(g, 'UK')).toBe(false);
  });

  it('a shore that is no part of the staff\'s list stays shut, reading or no reading', () => {
    const g = world(true);
    germansOnTheCoast(g, false);
    month(g);
    const home = g.regions.find((r) => r.owner === 'GER' && !r.overseas && r.ctrl === 'GER' && r.port && r.seas.length > 0 && r.nb.length > 0)!;
    expect(opensOn(g, 'UK', home)).toBe(false);
    g.flags[`st:early:UK:GER:GER`] = g.turn + 1;
    // (Germany's own coast is not on Britain's list at all: the flag opens nothing there.)
    expect(opensOn(g, 'UK', home)).toBe(false);
    const albania = g.byName.Albania;
    if (albania) { g.flags[`st:early:UK:${albania.owner}:${albania.ctrl}`] = g.turn + 1; expect(opensOn(g, 'UK', albania)).toBe(OPEN.descent.planned!.UK.open.includes(albania.owner) && !OPEN.descent.planned!.UK.not!.includes('Albania')); }
  });

  it('while history\'s book stands nobody reads an opening, and the book\'s months hold', () => {
    const g = world(true);
    setStop(g, 1, true);
    germansOnTheCoast(g, false);
    expect(month(g).filter((e) => e.what === 'early')).toEqual([]);
    for (const r of frenchShore(g)) expect(opensOn(g, 'UK', r)).toBe(false);
    expect(shoreOpen(g, 'ITA', false, 'Sicily', false, true)).toBe(false);
  });

  it('from history\'s month on the shore is open as it always was, on or off', () => {
    for (const on of [false, true]) {
      const g = world(on);
      germansOnTheCoast(g, true);
      g.turn = OPEN.descent.planned!.UK.from!.FRA;
      for (const r of frenchShore(g)) expect(opensOn(g, 'UK', r)).toBe(true);
    }
  });
});

describe('The second front by the map: the plan', () => {
  it('a reading makes the plan: told, dated from the first month of its run of readings, and renewed by the next', () => {
    const g = world(true);
    germansOnTheCoast(g, false);
    const told = month(g).filter((e) => e.what === 'plan');
    expect(told.map((e) => e.on)).toEqual(['GER']);
    expect(g.flags[planKey('UK', 'GER')]).toBe(g.turn + 1);
    expect(g.flags[planFromKey('UK', 'GER')]).toBe(g.turn + 1);
    expect(planAge(g, 'UK', 'GER')).toBe(1);
    const first = g.turn;
    g.turn += 2;
    expect(planAge(g, 'UK', 'GER')).toBe(3);
    month(g);
    expect(g.flags[planKey('UK', 'GER')]).toBe(g.turn + 1);
    expect(g.flags[planFromKey('UK', 'GER')]).toBe(first + 1);
    // (A plan that lapsed begins again from its new first reading.)
    g.turn += SECONDFRONT.plan.stand;
    expect(planOn(g, 'UK', 'GER')).toBe(false);
    expect(planAge(g, 'UK', 'GER')).toBe(0);
    month(g);
    expect(g.flags[planFromKey('UK', 'GER')]).toBe(g.turn + 1);
    expect(planAge(g, 'UK', 'GER')).toBe(1);
  });

  it('no reading, no plan; and nobody else\'s plan is this staff\'s', () => {
    const g = world(true);
    germansOnTheCoast(g, true);
    for (const n of Object.values(g.nations)) if (n.id !== 'UK' && n.id !== 'GER') { n.atWar = n.atWar.filter((e) => e !== 'GER'); }
    g.nations.GER.atWar = g.nations.GER.atWar.filter((e) => e === 'UK');
    expect(month(g).filter((e) => e.what === 'plan')).toEqual([]);
    expect(planOn(g, 'UK', 'GER')).toBe(false);
    expect(planBeside(g, 'UK', 'GER')).toBeNull();
    const h = world(true);
    germansOnTheCoast(h, false);
    month(h);
    expect(planOn(h, 'UK', 'GER')).toBe(true);
    expect(planOn(h, 'CAN', 'GER')).toBe(false);
    expect(planOn(h, 'UK', 'ITA')).toBe(false);
  });

  it('the staff sails without the monthly dice once its plan has stood the months this war dealt it to mount a landing', () => {
    const g = world(true);
    germansOnTheCoast(g, false);
    month(g);
    const prep = tasteOf(g, 'UK').prep;
    expect(prep).toBeGreaterThanOrEqual(1);
    expect(planGo(g, 'UK', 'GER')).toBe(prep <= 1);
    const h = clone(g);
    h.turn += Math.ceil(prep) - 1;
    expect(planGo(h, 'UK', 'GER')).toBe(true);
    // (Never for the player's own country, never past the plan, never with the rule off.)
    const p = clone(h);
    p.human = 'UK';
    expect(planGo(p, 'UK', 'GER')).toBe(false);
    const late = clone(g);
    late.turn += SECONDFRONT.plan.stand;
    expect(planGo(late, 'UK', 'GER')).toBe(false);
    setSecondFront(h, false);
    expect(planGo(h, 'UK', 'GER')).toBe(false);
  });

  it('a plan made by a promise stands as one made by a reading does; never for the player, an enemy at peace, or with the rule off', () => {
    const g = world(true);
    // (Germany's army on that coast: the staff reads no opening, and holds no plan of its own.)
    germansOnTheCoast(g, true);
    expect(planOn(g, 'UK', 'GER')).toBe(false);
    expect(planFor(g, 'UK', 'GER')).toBe(true);
    expect(planOn(g, 'UK', 'GER')).toBe(true);
    expect(planAge(g, 'UK', 'GER')).toBe(1);
    g.turn += 3;
    expect(planFor(g, 'UK', 'GER')).toBe(true);
    expect(planAge(g, 'UK', 'GER')).toBe(4);
    expect(g.flags[planKey('UK', 'GER')]).toBe(g.turn + 1);
    g.turn += SECONDFRONT.plan.stand - 1;
    expect(planOn(g, 'UK', 'GER')).toBe(true);
    g.turn++;
    expect(planOn(g, 'UK', 'GER')).toBe(false);
    // (Nothing is written where it is refused.)
    const mine = (h: Game): string[] => Object.keys(h.flags).filter((k) => k.startsWith('st:plan'));
    const h = world(true);
    expect(atWar(h, 'UK', 'ITA')).toBe(false);
    expect(planFor(h, 'UK', 'ITA')).toBe(false);
    h.human = 'UK';
    expect(planFor(h, 'UK', 'GER')).toBe(false);
    expect(mine(h)).toEqual([]);
    const off = world(false);
    expect(planFor(off, 'UK', 'GER')).toBe(false);
    expect(mine(off)).toEqual([]);
  });

  it('the home army turns to the enemy its staff holds a plan against, and stays on him while the plan stands', () => {
    const ids = (g: Game): string[] => Object.keys(g.nations);
    const atItaly = (on: boolean): Game => {
      const g = world(on);
      germansOnTheCoast(g, false);
      g.nations.ITA.atWar.push('UK');
      g.nations.UK.atWar.push('ITA');
      month(g);
      // (History's order had the home army facing Italy this month.)
      g.flags['st:foe:UK'] = ids(g).indexOf('ITA') + 1;
      g.flags['st:foeAt:UK'] = g.turn;
      delete g.flags['st:foeCh:UK'];
      return g;
    };
    const off = atItaly(false);
    expect(seaFoe(off, 'UK')?.foe).toBe('ITA');
    const on = atItaly(true);
    expect(planOn(on, 'UK', 'GER')).toBe(true);
    expect(seaFoe(on, 'UK')?.foe).toBe('GER');
    expect(on.flags['st:foe:UK']).toBe(ids(on).indexOf('GER') + 1);
    // (Asked again in the same month, and the months after: the same answer, while the plan stands.)
    expect(seaFoe(on, 'UK')?.foe).toBe('GER');
    on.turn += SECONDFRONT.plan.stand - 1;
    expect(seaFoe(on, 'UK')?.foe).toBe('GER');
  });
});

describe('The second front by the map: Italy\'s usual month', () => {
  it('the usual month is what shuts Italy\'s home shore, and a reading passes it', () => {
    const g = world(true);
    expect(usualAhead(g, 'ITA', false)).toBe(true);
    expect(usualAhead(g, 'ITA', true)).toBe(false);
    expect(usualAhead(g, 'FRA', false)).toBe(false);
    expect(shoreOpen(g, 'ITA', false, 'Sicily')).toBe(false);
    expect(shoreOpen(g, 'ITA', false, 'Sicily', false, true)).toBe(true);
  });

  it('the far shore facing Italy still bars it: no landing while the Axis holds Tunis', () => {
    const g = world(true);
    const tunis = g.byName.Tunis;
    expect(tunis).toBeTruthy();
    g.nations.ITA.atWar.push('UK');
    g.nations.UK.atWar.push('ITA');
    tunis.ctrl = 'ITA';
    expect(shoreOpen(g, 'ITA', false, 'Sicily', false, true)).toBe(false);
  });
});

describe('The second front by the map: the guard at home', () => {
  const S = SECONDFRONT.guard;
  /**
   * Germany's field corps moved away from every harbour within reach of Britain, then `k` of them put into one French
   * Channel harbour. Unless `held`, with nobody's warships or aircraft but Germany's left to bar the crossing.
   */
  function channel(g: Game, k: number, held = false): Region {
    if (!held) {
      g.fleets = g.fleets.filter((f) => f.nat === 'GER');
      for (const n of Object.values(g.nations)) if (n.id !== 'GER') n.air = 0;
    }
    germansOnTheCoast(g, false);
    const east = g.regions.find((r) => r.owner === 'GER' && r.cap)!;
    // (Away from Germany's own North Sea coast too: the guard counts every harbour of his within a landing of Britain.)
    for (const c of g.corps) if (field(c, 'GER')) put(g, c, east);
    const calais = frenchShore(g).find((r) => r.seas.some((z) => g.regions.some((b) => b.owner === 'UK' && !b.overseas && b.port && b.seas.includes(z)))) ?? frenchShore(g)[0];
    let n = 0;
    for (const c of g.corps) if (n < k && field(c, 'GER')) { put(g, c, calais); n++; }
    expect(n).toBe(k);
    return calais;
  }

  it('nobody gathered on his quays across the water: the least guard, and one corps in a harbour is only its guard', () => {
    const g = world(true);
    channel(g, 0);
    expect(homeGuard(g, 'UK')).toBe(S.least);
    const h = world(true);
    channel(h, 1);
    expect(homeGuard(h, 'UK')).toBe(S.least);
  });

  it('an army gathered in a Channel harbour: cover for what his ships carry in the waves, and no more', () => {
    const g = world(true);
    const lift = g.nations.GER.sealift;
    expect(lift).toBeGreaterThan(1);
    channel(g, 3);
    expect(homeGuard(g, 'UK')).toBe(Math.max(S.least, Math.ceil(S.cover * 3 - 1e-6)));
    const h = world(true);
    channel(h, 4 * lift);
    expect(homeGuard(h, 'UK')).toBe(Math.max(S.least, Math.ceil(S.cover * S.waves * lift - 1e-6)));
    // (No ships, no threat.)
    h.nations.GER.sealift = 0;
    expect(homeGuard(h, 'UK')).toBe(S.least);
  });

  it('a gathering whose troopships have no safe way across is no threat: the navy that holds the crossing is the guard', () => {
    const g = world(true);
    channel(g, 4, true);
    // (September 1939: the Royal Navy and the French fleet hold the Channel and the North Sea.)
    expect(homeGuard(g, 'UK')).toBe(S.least);
  });

  it('a guard once set is kept for its months after the gathering has left the quays', () => {
    const first = MIDDLE_EAST.floor.UK[0];
    const g = world(true);
    g.turn = first.from + 2;
    const quay = channel(g, 4);
    const set = month(g).find((e) => e.what === 'guard')!.guard!;
    expect(set).toBe(Math.ceil(S.cover * 4 - 1e-6));
    const east = g.regions.find((r) => r.owner === 'GER' && r.cap)!;
    for (const c of [...quay.units]) if (field(c, 'GER')) put(g, c, east);
    expect(homeGuard(g, 'UK')).toBe(S.least);
    for (let k = 1; k < S.keep; k++) { g.turn++; expect(month(g).find((e) => e.what === 'guard')!.guard).toBe(set); }
    g.turn++;
    expect(month(g).find((e) => e.what === 'guard')!.guard).toBe(S.least);
  });

  it('in the months the record\'s share is set, the staff keeps its guard in the share\'s place, and never more than the share', () => {
    const first = MIDDLE_EAST.floor.UK[0];
    const off = world(false), on = world(true);
    // (Britain's field army of the war's first month is a handful of corps: for this test its commands overseas count as field corps too, as they do by 1941.)
    for (const g of [off, on]) { g.turn = first.from + 2; channel(g, 0); for (const c of g.corps) if (c.nat === 'UK' && c.kind !== 'fort') c.hold = false; }
    const share = homeFloor(off, 'UK');
    expect(share).toBeGreaterThan(S.least);
    // (Before the staff's first reckoning the share stands.)
    expect(homeFloor(on, 'UK')).toBe(share);
    const told = month(on).filter((e) => e.what === 'guard');
    expect(told.length).toBe(1);
    expect(told[0].guard).toBe(S.least);
    expect(on.flags['st:guard:UK']).toBe(S.least);
    expect(homeFloor(on, 'UK')).toBe(S.least);
    expect(mayLeave(on, 'UK')).toBeGreaterThan(mayLeave(off, 'UK'));
    month(off);
    expect(homeFloor(off, 'UK')).toBe(share);
    // (A guard above the share pins nobody the share did not: the rule frees corps and holds none.)
    on.flags['st:guard:UK'] = share + 5;
    expect(homeFloor(on, 'UK')).toBe(share);
    expect(mayLeave(on, 'UK')).toBe(mayLeave(off, 'UK'));
  });

  it('outside those months nothing is held at home, on or off', () => {
    const last = MIDDLE_EAST.floor.UK[MIDDLE_EAST.floor.UK.length - 1];
    for (const on of [false, true]) {
      const g = world(on);
      g.turn = last.to + 1;
      g.flags['st:guard:UK'] = 9;
      expect(homeFloor(g, 'UK')).toBe(0);
      expect(mayLeave(g, 'UK')).toBe(Infinity);
    }
  });
});

describe('The second front by the map: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(tc.view().secondfront).toBe(false);
    const on = tc.act('secondfrontrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^The second front comes when the map says so/);
    expect(tc.view().secondfront).toBe(true);
    const off = tc.act('secondfrontrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/keeps history's order/);
    expect(tc.view().secondfront).toBe(false);
  });

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("secondfront"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("secondfrontrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("secondfrontrule"), TEXT("The second front comes when the map says so")');
    expect(pc).toContain('else if (Id == TEXT("secondfrontrule"))');
    expect(pc).toContain('Now.bSecondFront ? TEXT("ON") : TEXT("OFF"), Now.bSecondFront');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bSecondFront = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("secondfront"), Out.bSecondFront)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("secondfrontrule"), TEXT("rivals") }');
  });
});
