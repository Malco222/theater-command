// A march keeps its goal (release 2; the campaign playtest of 24 December 2026, finding 2, "Marches jam and forget").
//
// One order sent 33 German corps from France to Warsaw, "about 3 months". Five months on 7 stood there and 26 stood
// in a line across Germany: each had halted behind a province that was full, and each halt dropped the order. In
// August 1941 31 of 60 corps stood in Germany and Bohemia, and nothing on the screen said so. What is asked of the
// rules now, each through the game's own functions:
//
// 1. A province on the way that is full is a wait, never the end of the order: the corps marches up to it, keeps its
//    goal and goes on when there is room, and where another road with room is not much longer it goes round.
// 2. A wait for anything else is given three months, and then the march halts as it always did.
// 3. Several corps sent to a place that cannot hold them all: the plan and the order say how many it has room for,
//    and the others end their march beside it, told as arrived.
// 4. The month's news of the marches is one line for a goal's arrivals, one for an army's halt, one for all that wait.
// 5. The chief's list has a row where a third of the field army stands far behind a front that is fighting. (Since find 1
//    of the third playtest of 24 December 2026 the row is N CORPS WAIT IN THE REAR and opens MOVE THE ARMY, which sends
//    them; the older row stands where the front has no room for them.)
// 6. It is the player's order only, a saved game from before loads and marches, and nothing new is left written down.
import { describe, expect, it } from 'vitest';
import { addCorps, createGame, hasRoom, placeName, relocate } from '../src/campaign/game';
import { RESERVE_BEHIND, reservesOf } from '../src/campaign/reserves';
import { advanceMarches, forgetMarch, marchOf, orderMarch, roomAtGoal, settleMarches, WAIT_MONTHS } from '../src/campaign/marches';
import { holdArmy } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Bridge {
  load(text: string): unknown;
  view(): { todo: Row[]; corps: { id: number; reg: number; marchTo: number }[] };
  marchPlan(ids: number[], to: number): { ok: boolean; months: number; line: string };
  move(ids: number[], to: number): { moved: { id: number }[]; note: string };
  endMonth(): { headlines: { text: string; nat: string }[] };
  save(): { text: string };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;
const flags = globalThis as Record<string, unknown>;

const ME = 'FRA';
const others = (g: Game): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };
/** September 1939 on the wider world, France's player up with his first month in front of him. */
const START = ((): string => {
  const g = startOpen(createGame(25, ME));
  others(g);
  beginHuman(g);
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const corps = (g: Game, name: string): Corps => g.corps.find((c) => c.nat === ME && !c.dead && c.name === name)!;
const place = (g: Game, name: string): Region => g.byName[name];
const at = (g: Game, name: string): number => place(g, name).id;
const where = (g: Game, c: Corps): string => g.regions[c.reg].name;
/** The player hands his month over as the page does, the others play, and his next month opens with its marches. */
function nextMonth(g: Game, before?: () => void): ReturnType<typeof advanceMarches> {
  settleMarches(g);
  endHuman(g);
  others(g);
  beginHuman(g);
  before?.();
  return advanceMarches(g);
}
const kept = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('march') || k.startsWith('hot:'));
/** Fill a province with small corps of his until it has no room for one more like `c`. They are returned. */
function fill(g: Game, r: Region, c: Corps, leave = 0, divs = 1): Corps[] {
  const put: Corps[] = [];
  for (let k = 0; hasRoom(g, r, c) && k < 12; k++) put.push(addCorps(g, ME, `Filler ${r.name} ${k}`, 'inf', divs, r.id, {}));
  for (let k = 0; k < leave && put.length; k++) relocate(g, put.pop()!, place(g, 'Nantes'));
  return put;
}
const marchNews = (g: Game, from: number): string[] => g.headlines.slice(from).filter((h) => h.nat === ME && h.kind === 'info' && /arrived| halted | waits? /.test(h.text)).map((h) => h.text);

describe('a province on the way that is full is a wait, never the end of the order', () => {
  // Brittany has one road in, through Rennes. Paris > Maine > Rennes > Brittany.
  it('the corps march up to the full province, keep their goal month after month, and go on when there is room', () => {
    const g = game();
    const a = corps(g, 'Paris garrison'), b = addCorps(g, ME, 'Test Corps', 'inf', 3, at(g, 'Paris'), {});
    a.ap = 0; b.ap = 0;
    expect(orderMarch(g, a, at(g, 'Brittany'))).toMatchObject({ kept: true, moved: 0 });
    expect(orderMarch(g, b, at(g, 'Brittany'))).toMatchObject({ kept: true, moved: 0 });
    let block: Corps[] = [];
    // Their first month: Rennes is full, and no other road leads to Brittany. They go as far as Maine.
    let news = nextMonth(g, () => { block = fill(g, place(g, 'Rennes'), a); });
    expect([where(g, a), where(g, b)]).toEqual(['Maine', 'Maine']);
    expect(news).toMatchObject({ ended: [], waiting: [], told: [] });
    // Month after month they wait there, longer than any other wait is given, and it is one line for both, told in the first
    // month and every third month after it (25 December 2026: a war as Thailand had the same line 23 months out of 66).
    for (let m = 1; m <= WAIT_MONTHS + 2; m++) {
      const from = g.headlines.length;
      news = nextMonth(g);
      expect(news.ended).toEqual([]);
      expect(news.waiting).toEqual([{ corps: a.id, at: at(g, 'Maine'), to: at(g, 'Brittany'), behind: at(g, 'Rennes') }, { corps: b.id, at: at(g, 'Maine'), to: at(g, 'Brittany'), behind: at(g, 'Rennes') }]);
      const line = '2 of your corps wait at Maine on their marches: Rennes, next on their road, is full. They keep their orders and go on when there is room.';
      const told = m % 3 === 1;
      expect(news.told).toEqual(told ? [{ note: line, region: at(g, 'Maine'), corps: [a.id, b.id] }] : []);
      expect(marchNews(g, from)).toEqual(told ? [line] : []);
      expect([marchOf(g, a), marchOf(g, b)]).toEqual([at(g, 'Brittany'), at(g, 'Brittany')]);
      expect(g.flags[`marchWait:${a.id}`]).toBe(m);
    }
    // One of them is given another order: the line is the other's own.
    forgetMarch(g, [b.id]);
    news = nextMonth(g);
    expect(news.told.map((x) => x.note)).toEqual(['Paris garrison waits at Maine on its march to Brittany: Rennes, next on its road, is full. It keeps its orders and goes on when there is room.']);
    // Room is made at Rennes: it goes on, arrives, and nothing is left written down.
    for (const x of block.slice(0, 2)) relocate(g, x, place(g, 'Nantes'));
    for (let m = 0; m < 3 && marchOf(g, a) >= 0; m++) news = nextMonth(g);
    expect(where(g, a)).toBe('Brittany');
    expect(news.ended).toEqual([{ note: 'Paris garrison has arrived at Brittany.', region: at(g, 'Brittany'), corps: a.id, arrived: true, why: 'arrived' }]);
    expect(news.told.map((x) => x.note)).toEqual(['Paris garrison has arrived at Brittany.']);
    expect(kept(g)).toEqual([]);
  });

  // Paris > Aube > Burgundy > Auvergne > Toulouse > Gascony is the cheapest road; France has others.
  it('where another road with room is not much longer it goes round, and still arrives', () => {
    const g = game();
    const c = corps(g, 'Paris garrison');
    c.ap = 0;
    expect(orderMarch(g, c, at(g, 'Gascony')).kept).toBe(true);
    let news = nextMonth(g, () => { fill(g, place(g, 'Aube'), c); });
    expect(hasRoom(g, place(g, 'Aube'), c)).toBe(false);
    expect(news).toMatchObject({ ended: [], waiting: [] });
    expect(where(g, c)).not.toBe('Paris');
    expect(where(g, c)).not.toBe('Aube');
    expect(marchOf(g, c)).toBe(at(g, 'Gascony'));
    for (let m = 0; m < 4 && marchOf(g, c) >= 0; m++) news = nextMonth(g);
    expect(where(g, c)).toBe('Gascony');
    expect(news.ended.map((e) => e.why)).toEqual(['arrived']);
    expect(kept(g)).toEqual([]);
  });

  it('a wait for anything else is given three months, said each month, and then the march halts', () => {
    const g = game();
    const c = corps(g, 'Paris garrison');
    c.ap = 0;
    orderMarch(g, c, at(g, 'Gascony'));
    // (Each month opens with the corps unable to move at all, and its road open.)
    const spent = (): void => { c.ap = 0; };
    for (let m = 1; m <= WAIT_MONTHS; m++) {
      const news = nextMonth(g, spent);
      expect(news.ended).toEqual([]);
      expect(news.waiting).toEqual([{ corps: c.id, at: at(g, 'Paris'), to: at(g, 'Gascony'), behind: -1 }]);
      expect(news.told.map((x) => x.note)).toEqual(['Paris garrison waits at Paris on its march to Gascony: it cannot move on this month. It keeps its orders and goes on when it can.']);
    }
    const news = nextMonth(g, spent);
    expect(news.ended.map((e) => [e.why, e.note])).toEqual([['closed', 'Paris garrison has halted at Paris on its march to Gascony: the way is closed. It waits for orders.']]);
    expect(kept(g)).toEqual([]);
  });
});

describe('several corps sent to a place that cannot hold them all', () => {
  /** Three corps at Paris, and Gascony with room for one of them. */
  function crowd(): { g: Game; three: Corps[] } {
    const g = game();
    const three = [corps(g, 'Paris garrison'), addCorps(g, ME, 'Test Corps A', 'inf', 3, at(g, 'Paris'), {}), addCorps(g, ME, 'Test Corps B', 'inf', 3, at(g, 'Paris'), {})];
    fill(g, place(g, 'Gascony'), three[0], 1);
    return { g, three };
  }

  it('the room is counted before the order, and those that do not fit end their march beside it, told as arrived', () => {
    const { g, three } = crowd();
    expect(roomAtGoal(g, at(g, 'Gascony'), three)).toBe(1);
    expect(roomAtGoal(g, at(g, 'Toulouse'), three)).toBe(3);
    for (const c of three) expect(orderMarch(g, c, at(g, 'Gascony')).kept).toBe(true);
    let news = nextMonth(g);
    for (let m = 0; m < 3 && three.some((c) => marchOf(g, c) >= 0); m++) news = nextMonth(g);
    // One is at Gascony. The others stand beside it, on his own ground, and no march is left.
    expect(three.filter((c) => where(g, c) === 'Gascony').length).toBe(1);
    const beside = three.filter((c) => where(g, c) !== 'Gascony');
    for (const c of beside) expect(place(g, 'Gascony').nb).toContain(c.reg);
    for (const c of beside) expect(g.regions[c.reg].ctrl).toBe(ME);
    expect(kept(g)).toEqual([]);
    // Each of them arrived: none halted, none waits for orders.
    const ended = g.headlines.filter((h) => h.nat === ME && / halted /.test(h.text));
    expect(ended).toEqual([]);
    expect(news.ended.every((e) => e.arrived && e.why === 'arrived')).toBe(true);
  });

  it('the month they end is two lines: one for the goal, one for those beside it', () => {
    const { g, three } = crowd();
    // (All three stand at Toulouse, beside Gascony, with their march kept: the month opens.)
    for (const c of three) { relocate(g, c, place(g, 'Toulouse')); c.ap = 0; expect(orderMarch(g, c, at(g, 'Gascony'))).toMatchObject({ kept: true, moved: 0 }); }
    const from = g.headlines.length;
    const news = nextMonth(g);
    expect(news.ended).toEqual([
      { note: 'Paris garrison has arrived at Gascony.', region: at(g, 'Gascony'), corps: three[0].id, arrived: true, why: 'arrived' },
      { note: 'Test Corps A has arrived at Toulouse, beside Gascony: Gascony has no room for it.', region: at(g, 'Toulouse'), corps: three[1].id, arrived: true, why: 'arrived', beside: at(g, 'Gascony') },
      { note: 'Test Corps B has arrived at Toulouse, beside Gascony: Gascony has no room for it.', region: at(g, 'Toulouse'), corps: three[2].id, arrived: true, why: 'arrived', beside: at(g, 'Gascony') },
    ]);
    expect(news.told).toEqual([
      { note: '2 corps have arrived beside Gascony, which has no room for them: 2 at Toulouse.', region: at(g, 'Toulouse'), corps: [three[1].id, three[2].id] },
      { note: 'Paris garrison has arrived at Gascony.', region: at(g, 'Gascony'), corps: [three[0].id] },
    ]);
    expect(marchNews(g, from)).toEqual(news.told.map((x) => x.note));
    expect(kept(g)).toEqual([]);
  });

  it('the pointer and the order say how many the place has room for (the rules\' doorway of the 3D game)', () => {
    const { g, three } = crowd();
    const ids = three.map((c) => c.id), gascony = placeName(place(g, 'Gascony').name, true);
    const some = `${gascony} has room for 1 of these 3 corps as things stand: the others will end their march as near to it as there is room.`;
    TC.load(saveGame(g));
    expect(TC.marchPlan(ids, at(g, 'Gascony')).line.endsWith(` ${some}`)).toBe(true);
    // Asking is not ordering: nobody has moved and nothing is kept.
    expect(TC.view().corps.filter((c) => ids.includes(c.id)).map((c) => [c.reg, c.marchTo])).toEqual(ids.map(() => [at(g, 'Paris'), -1]));
    const order = TC.move(ids, at(g, 'Gascony'));
    expect(order.note).toMatch(/march to /);
    expect(order.note.endsWith(some)).toBe(true);
    // The months go by at the desk: the news is of arrivals only, and all three end at Gascony or beside it.
    const said: string[] = [];
    for (let m = 0; m < 4 && TC.view().corps.some((c) => ids.includes(c.id) && c.marchTo >= 0); m++) said.push(...TC.endMonth().headlines.filter((h) => h.nat === ME && /arrived| halted | waits? /.test(h.text)).map((h) => h.text));
    expect(said.some((t) => / halted /.test(t))).toBe(false);
    expect(said.some((t) => /has arrived at Gascony\.$/.test(t))).toBe(true);
    expect(said.some((t) => /beside Gascony/.test(t))).toBe(true);
    const ends = TC.view().corps.filter((c) => ids.includes(c.id)).map((c) => c.reg);
    expect(ends.filter((r) => r === at(g, 'Gascony')).length).toBe(1);
    for (const r of ends) expect([at(g, 'Gascony'), ...place(g, 'Gascony').nb]).toContain(r);

    // A place that is full for them all, and for one corps alone, says so in its own words; one with room says nothing.
    const full = crowd();
    fill(full.g, place(full.g, 'Gascony'), full.three[0]);
    TC.load(saveGame(full.g));
    expect(TC.marchPlan(ids, at(g, 'Gascony')).line.endsWith(` ${gascony} is full as things stand: unless corps there move on, they will end their march as near to it as there is room.`)).toBe(true);
    expect(TC.marchPlan([ids[0]], at(g, 'Gascony')).line.endsWith(` ${gascony} is full as things stand: unless a corps there moves on, the march will end as near to it as there is room.`)).toBe(true);
    expect(TC.marchPlan(ids, at(g, 'Toulouse')).line).not.toMatch(/as things stand/);
  });
});

describe('an army that halts together is one line', () => {
  it('two corps whose road is cut: each march ends with its own reason, and the news says it once', () => {
    const g = game();
    const a = corps(g, 'General reserve'), b = addCorps(g, ME, 'Test Corps', 'inf', 3, a.reg, {});
    a.ap = 0; b.ap = 0;
    orderMarch(g, a, at(g, 'Lorraine'));
    orderMarch(g, b, at(g, 'Lorraine'));
    nextMonth(g, () => { a.ap = 1; b.ap = 1; });
    expect([where(g, a), where(g, b)]).toEqual(['Verdun', 'Verdun']);
    const from = g.headlines.length;
    // (Lorraine is lost in the month between.)
    const news = nextMonth(g, () => { place(g, 'Lorraine').ctrl = 'GER'; });
    expect(news.ended.map((e) => [e.corps, e.why, e.note])).toEqual([
      [a.id, 'closed', 'General reserve has halted at Verdun on its march to Lorraine: the way is closed. It waits for orders.'],
      [b.id, 'closed', 'Test Corps has halted at Verdun on its march to Lorraine: the way is closed. It waits for orders.'],
    ]);
    const line = 'General reserve and 1 more corps have halted at Verdun on their march to Lorraine: the way is closed. They wait for orders.';
    expect(news.told).toEqual([{ note: line, region: at(g, 'Verdun'), corps: [a.id, b.id] }]);
    expect(marchNews(g, from)).toEqual([line]);
    expect(kept(g)).toEqual([]);
  });
});

describe('the chief\'s list: many corps far behind a front that is fighting', () => {
  const rear = (): Row | undefined => TC.view().todo.find((r) => / CORPS STAND FAR FROM THE FRONT$/.test(r.t));
  const waits = (): Row | undefined => TC.view().todo.find((r) => r.k === 'page:moves');
  const count = (r: Row): number => Number(r.t.split(' ')[0]);
  const REAR = ['Limousin', 'Poitou', 'Berry', 'Auvergne'];
  /** France at war with Germany along the Saar, with four more corps (or `each`) standing in each of four provinces of the south-west. */
  function idle(each = 4): { g: Game; put: Corps[] } {
    const g = game();
    const put: Corps[] = [];
    for (const name of REAR) for (let k = 0; k < each; k++) put.push(addCorps(g, ME, `Rear Corps ${name} ${k}`, 'inf', 3, at(g, name), {}));
    return { g, put };
  }

  it('is not there for an army on its frontiers, the garrisons a country keeps at home, or corps beyond the sea', () => {
    // (France as the war opens: armies on the Belgian border and the Alps, garrisons at Paris, Bordeaux and Marseille,
    // and commands in Africa and the Levant.)
    TC.load(START);
    expect(rear()).toBeUndefined();
  });

  it('while the front has room, one row opens the page that sends them, and counts no corps told to march or to hold', () => {
    flags.TC_HOLD_ORDER = true;
    const { g, put } = idle();
    TC.load(saveGame(g));
    // (Find 1 of the third playtest of 24 December 2026: one row for the rear, never two.)
    expect(rear()).toBeUndefined();
    const row = waits()!, n = count(row);
    expect(n).toBeGreaterThanOrEqual(16);
    expect(row.t).toBe(`${n} CORPS WAIT IN THE REAR`);
    expect(row.tone).toBeUndefined();
    expect(row.tip).toContain(' Open MOVE THE ARMY to see who would go where and send them at one press. A corps you keep back on purpose stops counting once it is told HOLD THIS LINE.');
    put[0].ap = 0; put[1].ap = 0;
    expect(orderMarch(g, put[0], at(g, 'Verdun')).kept).toBe(true);
    expect(orderMarch(g, put[1], at(g, 'Verdun')).kept).toBe(true);
    expect(holdArmy(g, at(g, 'Poitou'), true)).toBe(4);
    TC.load(saveGame(g));
    expect(count(waits()!)).toBe(n - 6);
  });

  it('where the front is full, it stands once a third of the field army is idle four provinces back, takes the largest group in hand, and counts no corps told to march or to hold', () => {
    flags.TC_HOLD_ORDER = true;
    const each = 9, { g, put } = idle(each);
    // (Corps of the usual size: small ones the page would join into bigger ones, small-corps-r2.test.ts.)
    for (const name of ['Alsace', 'Lorraine']) expect(fill(g, place(g, name), put[0], 0, 3).length).toBeGreaterThan(0);
    TC.load(saveGame(g));
    // (With room left just behind the front MOVE THE ARMY brings them up to there, and that is the one row.)
    expect(waits()!.tip).toContain('The front is full, but there is room just behind it, a month from the next battle.');
    expect(rear()).toBeUndefined();
    for (const f of reservesOf(g)!.behind) for (let k = 0; k < RESERVE_BEHIND; k++) addCorps(g, ME, `Close Corps ${f.region} ${k}`, 'inf', 3, f.region, {});
    TC.load(saveGame(g));
    expect(waits()).toBeUndefined();
    const row = rear()!;
    expect(row).toBeDefined();
    const n = count(row);
    expect(n).toBeGreaterThanOrEqual(4 * each);
    expect(row.t).toBe(`${n} CORPS STAND FAR FROM THE FRONT`);
    expect(row.t.length).toBeLessThanOrEqual(34);
    // (A tip, not an alarm: it has no tone.)
    expect(row.tone).toBeUndefined();
    expect(row.k).toBe(`siege:${Math.min(...REAR.map((name) => at(g, name)))}`);
    expect(row.tip).toMatch(new RegExp(`^${n} of your \\d+ fighting corps in the field stand four provinces or more from the enemy and on no frontier, with no march ordered and no line to hold: ${each} (in|at) `));
    expect(row.tip).toContain('A press takes the largest group in hand. Right-click ground near the front and it marches there, going on by itself as each month opens.');
    expect(row.tip.endsWith('A corps you keep back on purpose stops counting once it is told HOLD THIS LINE.')).toBe(true);
    // Two are ordered to the front, and all at Poitou are told to hold where they stand: so many fewer are counted.
    put[0].ap = 0; put[1].ap = 0;
    expect(orderMarch(g, put[0], at(g, 'Verdun')).kept).toBe(true);
    expect(orderMarch(g, put[1], at(g, 'Verdun')).kept).toBe(true);
    expect(holdArmy(g, at(g, 'Poitou'), true)).toBe(each);
    TC.load(saveGame(g));
    // Asking is not ordering: the list reads the game and leaves it as it was.
    const before = TC.save().text;
    expect(count(rear()!)).toBe(n - 2 - each);
    expect(TC.save().text).toBe(before);
  });

  it('is not there while no corps of his touches the enemy by land', () => {
    const { g } = idle();
    // (The war with Germany is over: nobody is left to march against.)
    g.nations[ME].atWar = [];
    g.nations.GER.atWar = g.nations.GER.atWar.filter((x) => x !== ME);
    TC.load(saveGame(g));
    expect(rear()).toBeUndefined();
    expect(waits()).toBeUndefined();
  });
});

describe('it is the player\'s own order, and saved games load both ways', () => {
  it('a war nobody plays keeps no march and has none to advance', () => {
    const g = startOpen(createGame(25, null));
    for (let i = 0; i < 3; i++) runTurnAI(g);
    expect(advanceMarches(g)).toEqual({ ended: [], went: [], told: [], waiting: [] });
    expect(kept(g)).toEqual([]);
  });

  it('a march saved while it waited, as a game from before 24 December 2026 has it, loads and marches on', () => {
    const g = game();
    const c = corps(g, 'Paris garrison');
    c.ap = 0;
    orderMarch(g, c, at(g, 'Gascony'));
    g.flags[`marchWait:${c.id}`] = 1;
    const back = loadGame(saveGame(g))!;
    const d = corps(back, 'Paris garrison');
    expect(marchOf(back, d)).toBe(at(back, 'Gascony'));
    const news = nextMonth(back);
    expect(news.waiting).toEqual([]);
    expect(where(back, d)).not.toBe('Paris');
    expect(back.flags[`marchWait:${d.id}`]).toBeUndefined();
    // No flag the game before did not know is written for a march.
    const known = /^(march|marchRep|marchWait|marchLegs|marchAt|marchAs):\d+$|^hot:\d+(:\d+)?$/;
    expect(kept(back).filter((k) => !known.test(k))).toEqual([]);
  });
});
