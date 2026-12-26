// EVERY MONTH on YOUR STAFF: the staff's building plan and the repair of damaged towns, said once (every-month.ts;
// 25 December 2026). In wars of 24 months by a plain player TOWNS ARE WORTH BUILDING IN came back in seven to nine months
// of ten and TOWNS DAMAGED in five, each for the same press.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { damageKey } from '../src/campaign/citydamage';
import { loadGame, saveGame } from '../src/campaign/save';
import { addCorps, capture, removeCorps } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { besieged } from '../src/campaign/siege';
import { setSavesFor, spendOnTowns, spentOf } from '../src/campaign/staffspends';
import { planKeeps, tooClose, townsWorth, worthPlan, type WorthOffer } from '../src/campaign/townworth';
import type { Game } from '../src/campaign/types';
import { keepTowns, nothingNow, planPart, sayOnce, townsMonth } from '../unreal/TheaterCommand/Rules/every-month';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { note: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Reply { ok: boolean; note: string }
interface Todo { k: string; t: string; tip: string }
interface Card { act: string; label: string; cost: number; effect: string }
interface Town { region: number; town: string; size: string; note: string; best: Card | null; more: Card[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const act = (a: string): Reply => TC().act(a) as Reply;
const row = (re: RegExp): Todo | undefined => (TC().view() as { todo: Todo[] }).todo.find((r) => re.test(r.t));
const page = (id: string): Page => TC().page(id) as Page;
const every = (): Page['sections'][number] => page('staff').sections[0];
const planOf = (): Town | undefined => (TC().page('home') as { home: { towns: Town[] } }).home.towns.find((t) => t.region === -1);
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });
/** The Soviet Union in December 1941, as the 3D game opens it: Moscow and Kharkov are damaged. */
function open(change?: (g: Game) => void): void {
  TC().load(read('Tools/map_feel/feel3-sov-dec1941.save.json'));
  TC().r2Ship(SHIP);
  if (change) { const g = game(); change(g); TC().load(saveGame(g)); TC().r2Ship(SHIP); }
}
const rich = (g: Game): void => { g.nations.SOV.pp = 90; };
/** The lines of the last month's report that his staff wrote for the towns. */
const told = (): string[] => { const g = game(); return g.headlines.filter((h) => h.desk === 'towns' && h.nat === 'SOV' && h.turn === g.turn).map((h) => h.text); };
const built = (g: Game, turn = g.turn) => g.nations.SOV.queue.filter((b) => b.what === 'civic' && b.ordered === turn);

describe('EVERY MONTH on YOUR STAFF', () => {
  it('stands first on the page, with every order he can give once', () => {
    open();
    const s = every();
    expect(s.heading).toBe('EVERY MONTH');
    expect(s.rows.map((r) => r.buttons.map((b) => [b.label, b.act]))).toEqual([
      [['BUILD THEM UP EVERY MONTH', 'home:plan:every']], [['REPAIR THEM EVERY MONTH', 'repair:keep:1']], [['SEND THEM UP EVERY MONTH', 'moves:keep:1']], [['HOLD THEM EVERY MONTH', 'moves:hold:1']],
      [['GIVE THEM COMMANDS EVERY MONTH', 'command:keep:1']]]);
    for (const a of ['home:plan:every', 'repair:keep:1', 'moves:keep:1', 'moves:hold:1', 'command:keep:1']) expect(act(a).ok, a).toBe(true);
    expect(every().rows.map((r) => r.buttons.map((b) => b.act))).toEqual([['home:plan:stop'], ['repair:keep:0'], ['moves:keep:0'], ['moves:hold:0'], ['command:keep:0']]);
    // (what he said is in the saved war)
    const g = game();
    expect(['plank:SOV', 'repk:SOV', 'sendk:SOV', 'holdk:SOV', 'genk:SOV'].map((k) => g.flags[k])).toEqual([1, 1, 1, 1, 1]);
  }, 120000);

  it('has neither of the two on towns while his staff runs Towns and trade, which does both', () => {
    open();
    expect(act('desk:towns:staff').ok).toBe(true);
    expect(every().rows.map((r) => r.buttons[0].act)).toEqual(['moves:keep:1', 'moves:hold:1', 'command:keep:1']);
    expect(page('repairs').top.some((b) => b.act.startsWith('repair:keep'))).toBe(false);
  }, 120000);
});

describe('the building plan, said once', () => {
  it('orders its part now and again as the month opens, tells it in one line and takes the row off his list', () => {
    open(rich);
    // (with his reserves on the road and his towns repaired the row stands by itself)
    for (const a of ['moves:send', 'repair:all']) expect(act(a).ok).toBe(true);
    expect(row(/^YOU CAN PAY FOR/)!.tip).toContain('Your staff can see to this every month: say so once on YOUR STAFF.');
    const card = planOf()!.more.at(-1)!, g0 = game(), spare = (g0.nations.SOV.pp - planKeeps(g0, 'SOV')) * 100;
    expect(card.act).toBe('home:plan:every');
    expect(card.label).toMatch(/^\d+ buildings, and so every month$/);
    expect(card.cost).toBeLessThanOrEqual(spare / 2);
    const said = act('home:plan:every');
    expect(said.ok).toBe(true);
    expect(said.note).toMatch(/^From now on your towns are built up as each month opens, with up to half of what you can spare\. \d+ buildings ordered in /);
    const g1 = game(), n = built(g1).length;
    expect(`${n} buildings, and so every month`).toBe(card.label);
    expect(row(/^YOU CAN PAY FOR/)).toBeUndefined();
    expect(planOf()!.more.some((b) => b.act === 'home:plan:every')).toBe(false);
    // (The order that stands has a line of its own with its STOP, and the banner over the towns names it.)
    expect(planOf()!.more.filter((b) => b.act === 'home:plan:stop').map((b) => [b.label, b.effect])).toEqual([['Every month, by your staff', 'With up to half of what you can spare, as each month opens.']]);
    expect(planOf()!.best?.effect ?? '').not.toMatch(/orders it by itself/);
    expect((TC().homeFront() as { staff: { line: string } }).staff.line).toMatch(/Your staff also builds in your towns each month, as you told it\.$/);
    TC().endMonth();
    const g2 = game();
    expect(built(g2).length).toBeGreaterThan(0);
    expect(told()).toHaveLength(1);
    expect(told()[0]).toMatch(/^Your staff spent [\d,]+: .+\. [\d,]+ kept back\.$/);
    // (the lines a run of quiet months leaves him with read the same sentence)
    expect(spentOf(told()[0])!.sum).toBe(Math.round(built(g2).reduce((t, b) => t + b.cost, 0) * 100));
    expect(g2.nations.SOV.pp).toBeGreaterThanOrEqual(planKeeps(g2, 'SOV') - 1e-6);
    expect(row(/^YOU CAN PAY FOR/)).toBeUndefined();
    expect(act('home:plan:stop').ok).toBe(true);
    TC().endMonth();
    expect(built(game())).toEqual([]);
    expect(told()).toEqual([]);
  }, 240000);

  it('orders nothing while a building he queued himself waits for its money, and leaves alone what he saves for', () => {
    open(rich);
    const g = game(), list = [{ region: g.nations.SOV.capital, line: 'market', label: 'Market hall', town: 'Moscow', cost: 10, months: 2, repair: false }];
    keepTowns(g, 'plan', true);
    const asked: number[] = [], plan = (keep: number) => { asked.push(keep); return { list, save: null, near: [], dear: 0 }; };
    expect(townsMonth(g, plan, () => { throw new Error('nothing is to be ordered'); }, () => true)).toBeNull();
    expect(asked).toEqual([]);
    g.flags['spend:on'] = 1;
    setSavesFor(g, 'corps:arm', 44);
    expect(townsMonth(g, plan, () => null, () => false)).toBeNull();
    expect(asked).toEqual([44]);
  }, 120000);

  // (Germany and Britain, 24 months each: 7,000 to 9,000 lay there from the first winter on, kept for the armies, and since
  // his staff always had a building on order the list said nothing of it for a year and a half, or not at all.)
  it('tells him of the half it leaves for his armies once that would pay for a corps, and names no building', () => {
    TC().start({ human: 'GER', seed: 5, view: 'grand' });
    const g = game(); g.nations.GER.pp = 90; TC().load(saveGame(g)); TC().r2Ship(SHIP);
    expect(act('home:plan:every').ok).toBe(true);
    let tip = '';
    for (let k = 1; k <= 8 && !tip; k++) { TC().endMonth(); tip = row(/^MONEY LIES IDLE$/)?.tip ?? ''; }
    // (7,906 in the sixth month; by the count for a player who builds himself, not before about 12,000)
    expect(tip).toMatch(/^[\d,]+ lies idle: it would pay for an? [a-z -]+\. Your staff builds up your towns with half of what you can spare, and the rest waits for your armies: the treasury has grown for \d months, and no corps, aircraft or ship is on order\. Open BUILD to spend it\.$/);
  }, 240000);

  it('takes up to half of what he can spare, the best first, and one building at the least', () => {
    open(rich);
    const g = game(), of = (...cost: number[]) => cost.map((c, i) => ({ region: i, line: 'market', label: 'Market hall', town: 'x', cost: c, months: 2, repair: false }));
    g.nations.SOV.pp = planKeeps(g, 'SOV') + 40;
    expect(planPart(g, of(8, 8, 8, 1)).map((o) => o.cost)).toEqual([8, 8]);
    expect(planPart(g, of(30, 8)).map((o) => o.cost)).toEqual([30]);
    expect(planPart(g, of(8, 8))).toHaveLength(2);
    expect(planPart(g, [])).toEqual([]);
  }, 120000);

  // (The newcomer's playtest of 26 December 2026: America saved for a tank force from December to May, and April's card said
  // "Your towns have every building that pays for itself" with 60 towns on BUILD waiting for one.)
  it('says that the money is put by, and not that every building stands, while it saves for the units he asked for', () => {
    open(rich);
    const g = game(), worth = townsWorth(g, 'SOV', { farms: 0, men: false }).all;
    keepTowns(g, 'plan', true);
    g.flags['spend:on'] = 1;
    setSavesFor(g, 'corps:arm', 4000);
    const said = (): string[] => g.headlines.filter((h) => h.desk === 'towns' && h.nat === 'SOV' && h.turn === g.turn).map((h) => h.text);
    const plan = (keep: number) => worthPlan(g, 'SOV', worth, planKeeps(g, 'SOV') + keep, 40);
    expect(plan(0).list.length).toBeGreaterThan(0);
    expect(plan(4000)).toMatchObject({ list: [], save: null, held: true });
    g.nations.SOV.queue = g.nations.SOV.queue.filter((b) => b.what !== 'civic');
    expect(townsMonth(g, plan, () => { throw new Error('nothing is to be ordered'); }, () => false)).toBeNull();
    expect(said()).toContain('Your towns wait: your money is put by for the units you asked for. Building goes on by itself once they are ordered.');
    expect(said().join(' ')).not.toMatch(/every building/);
    expect(nothingNow(plan(4000), worth)).toBe('There is nothing to spare for it this month.');
  }, 120000);
});

// (A war as Poland, November 1939: Warsaw held out alone in a ring of ten corps, the list said that its money "would pay for
// ... a market hall at Warsaw", and BUILD that "There is no home ground left to raise troops on".)
describe('Warsaw alone, under siege', () => {
  const nothing = (): string => row(/^NOTHING IS ON ORDER$/)?.tip ?? '';
  const refusal = (): string => (TC().homeFront() as { raise: { key: string; why: string }[] }).raise.find((x) => x.key === 'corps:inf')!.why;
  /** The first month of the war over: all of Poland lost but Warsaw, its army gone, and a German one round the town if so asked. */
  function warsaw(ring: boolean): void {
    TC().start({ human: 'POL', seed: 21, view: 'grand' }); TC().r2Ship(SHIP); TC().endMonth();
    const g = game(), seat = g.regions[g.nations.POL.capital];
    for (const r of g.regions) if (r.ctrl === 'POL' && r !== seat) capture(g, r, 'GER');
    for (const u of [...seat.units]) removeCorps(g, u);
    addCorps(g, 'GER', 'Ring', 'inf', 12, ring ? seat.id : seat.nb.find((j) => g.regions[j].ctrl === 'GER')!, {});
    g.nations.POL.pp = 60; g.nations.POL.queue = [];
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
  }

  it('the list names no building there, and BUILD says why no troops can be raised', () => {
    warsaw(true);
    const g = game();
    expect(besieged(g, g.regions[g.nations.POL.capital])).toBe(true);
    expect(nothing()).toMatch(/^Nothing is being raised or built/);
    expect(nothing()).not.toMatch(/ at Warsaw/);
    expect(refusal()).toBe('Warsaw is under siege: no troops can be raised there until the ring is broken.');
  }, 120000);

  it('with a stronger enemy a march away it names no building either, and troops can be raised', () => {
    warsaw(false);
    expect(nothing()).toMatch(/^Nothing is being raised or built/);
    expect(nothing()).not.toMatch(/ at Warsaw/);
    expect(refusal()).not.toMatch(/siege|no home ground/);
  }, 120000);
});

// (The playtest of the monthly orders, 25 December 2026, finds 1, 2 and 4: a market hall at Petsamo in the month it was shut in,
// seven divisions from October to June with the price of a corps in hand, and an order that ran dry without a word.)
describe('Finland, November 1939, the enemy over the border', () => {
  /** Two months in: Petsamo is besieged, and four provinces have more of the enemy beside them than troops. */
  function finland(change: (g: Game) => void = () => {}): Game {
    TC().start({ human: 'FIN', seed: 5, view: 'grand' }); TC().r2Ship(SHIP);
    TC().endMonth(); TC().endMonth();
    const g = game(); g.nations.FIN.pp = 60; change(g); TC().load(saveGame(g)); TC().r2Ship(SHIP);
    return game();
  }
  const close = ['Karelia', 'Kuopio', 'Oulu', 'Lapland', 'Petsamo'];

  it('nothing is begun in a town the enemy is too close to, by the plan or by the staff that runs the towns', () => {
    const g = finland(), seen = sightOf(g, 'FIN');
    expect(besieged(g, g.regions.find((r) => r.name === 'Petsamo')!)).toBe(true);
    expect(g.regions.filter((r) => r.ctrl === 'FIN' && tooClose(g, 'FIN', r.id, seen)).map((r) => r.name).sort()).toEqual([...close].sort());
    const all = townsWorth(g, 'FIN', { farms: 0, men: false }).all, plan = worthPlan(g, 'FIN', all, 0, 1000), names = (ids: number[]): string[] => ids.map((id) => g.regions[id].name);
    expect(plan.list.length).toBeGreaterThan(0);
    expect(names(plan.list.map((o) => o.region)).filter((n) => close.includes(n))).toEqual([]);
    expect(plan.near.length).toBeGreaterThan(0);
    expect(act('desk:towns:staff').ok).toBe(true);
    const h = game(), n = h.nations.FIN, was = n.queue.length;
    spendOnTowns(h, 'FIN', 500, 500, false);
    expect(n.queue.length).toBeGreaterThan(was);
    expect(names(n.queue.slice(was).map((b) => b.region)).filter((x) => close.includes(x))).toEqual([]);
    // (the peace of the map: behind troops that can hold the border the towns go on building)
    const lap = g.regions.find((r) => r.name === 'Lapland')!;
    addCorps(g, 'FIN', 'Reserves', 'inf', 40, lap.id, {});
    expect(tooClose(g, 'FIN', lap.id, seen)).toBe(false);
  }, 120000);

  it('the order given once tells of those towns once', () => {
    finland();
    expect(act('home:plan:every').ok).toBe(true);
    TC().endMonth();
    const lines = (): string[] => { const g = game(); return g.headlines.filter((h) => h.desk === 'towns' && h.nat === 'FIN' && /^Your staff builds nothing at /.test(h.text)).map((h) => h.text); };
    expect(lines()).toHaveLength(1);
    expect(lines()[0]).toMatch(/^Your staff builds nothing at .+ while a stronger enemy stands so close\.$/);
    TC().endMonth();
    expect(lines().length).toBeLessThanOrEqual(1);
  }, 120000);

  it('the list says that the army could be larger while there is money for a corps, and no longer once one is on order', () => {
    // (a building on order: the row NOTHING IS ON ORDER says it otherwise)
    const g = finland((x) => { x.nations.FIN.queue.push({ id: x.nextBuild++, what: 'civic', item: 'market', name: 'Market hall', cost: 8, months: 2, left: 2, region: x.nations.FIN.capital } as unknown as Game['nations'][string]['queue'][number]); });
    expect(g.nations.FIN.queue.map((b) => b.what)).toEqual(['civic']);
    const view = TC().view() as { todo: Todo[] }, tip = view.todo.map((r) => `${r.t}: ${r.tip}`).join('\n');
    expect(tip).toMatch(/YOUR ARMY COULD BE LARGER: The enemy has about \d+ divisions beside your ground, and you have \d+ in all\. The treasury holds 6,000, enough for an infantry corps, and no corps is on order\. Open |your army could be larger \(/);
    const h = finland((x) => { x.nations.FIN.queue.push({ id: x.nextBuild++, what: 'corps', kind: 'inf', divs: 3, name: 'A corps', cost: 48, months: 3, left: 3, region: x.nations.FIN.capital } as unknown as Game['nations'][string]['queue'][number]); });
    expect(h.nations.FIN.queue).toHaveLength(1);
    expect((TC().view() as { todo: Todo[] }).todo.some((r) => /ARMY COULD BE LARGER|army could be larger/.test(`${r.t} ${r.tip}`))).toBe(false);
  }, 120000);

  it('where only a factory is left it says whose that is, and it says once that there is nothing left to build', () => {
    const at = (line: string): WorthOffer => ({ region: 1, line, town: 'Bucharest', cost: 10 } as unknown as WorthOffer), none = { list: [], save: null, near: [] as string[], dear: 0 };
    expect(nothingNow(none, [at('factory')])).toBe('All that is left is the factory at Bucharest, and your staff leaves factories to you.');
    expect(nothingNow(none, [])).toBe('No building is worth its price this month.');
    expect(nothingNow({ ...none, dear: 1 }, [at('market')])).toBe('There is nothing to spare for it this month.');
    expect(nothingNow({ ...none, near: ['Petsamo'] }, [at('market')])).toBe('Your staff builds nothing at Petsamo while a stronger enemy stands so close.');
    open();
    const g = game();
    keepTowns(g, 'plan', true);
    const lines = (): string[] => g.headlines.filter((h) => h.desk === 'towns' && /every building that pays for itself/.test(h.text)).map((h) => h.text);
    for (let k = 0; k < 3; k++) { townsMonth(g, () => none, () => null, () => false); g.turn++; }
    expect(lines()).toEqual(['Your towns have every building that pays for itself. Until there is more to build, all that comes in is yours to spend.']);
    // (told again only after there was something to build in between)
    townsMonth(g, () => ({ ...none, save: { o: at('market'), months: 2 } }), () => null, () => false);
    townsMonth(g, () => none, () => null, () => false);
    expect(lines()).toHaveLength(2);
  }, 120000);
});

describe('repairs, said once', () => {
  it('mends now and as each month opens, says so in the report, and the row stays off his list', () => {
    open();
    expect(row(/TOWNS DAMAGED/)!.tip).toMatch(/ Your staff can see to this every month: REPAIR THEM EVERY MONTH, on the same page\.$/);
    expect(page('repairs').top.slice(0, 2).map((b) => b.act)).toEqual(['repair:all', 'repair:keep:1']);
    expect(act('repair:keep:1').note).toBe('From now on damaged towns are repaired as each month opens. Repaired: Moscow and Kharkov.');
    const g = game(), moscow = g.regions.find((r) => r.name === 'Moscow')!, gorky = g.regions.find((r) => r.name === 'Gorky')!;
    expect(g.flags[damageKey(moscow.id)]).toBeUndefined();
    g.flags[damageKey(moscow.id)] = 20; g.flags[damageKey(gorky.id)] = 0.2; g.flags['dmg:any'] = 1;
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    expect(row(/DAMAGED/)).toBeUndefined();
    expect(page('repairs').note).toMatch(/As each month opens your staff repairs every town whose damage is worth it, as you told it\.$/);
    TC().endMonth();
    const g2 = game();
    expect(g2.flags[damageKey(moscow.id)]).toBeUndefined();
    expect(told()[0]).toMatch(/^Your staff spent [\d,]+: repairs at .*Moscow/);
    // (a scratch is not worth the least price of a repair)
    expect(g2.flags[damageKey(gorky.id)]).toBeGreaterThan(0);
    expect(act('repair:keep:0')).toMatchObject({ ok: true, note: 'From next month damaged towns wait until you repair them.' });
  }, 240000);
});

describe('a chore he gives month after month', () => {
  it('has its answer say, the third time and every six times after that, that he can say it once', () => {
    const says = (turns: number[], press: string, nat = 'GER'): number[] => turns.filter((turn) => sayOnce({ human: nat, turn } as unknown as Game, press) !== '');
    // Once a month counts once, a month let pass in between counts too, and two of them begin it again.
    expect(says([1, 2, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10], 'repair:all')).toEqual([3, 9]);
    expect(says([1, 3, 5], 'moves:send', 'UK')).toEqual([5]);
    expect(says([10, 11, 14, 15], 'moves:send', 'UK')).toEqual([]);
    // Each chore for itself, and only the whole of it: one corps sent is no chore.
    expect(says([20, 21], 'postidle', 'ITA').concat(says([22], 'home:plan:50', 'ITA'))).toEqual([]);
    expect(says([23, 24, 25, 26], 'moves:send:0', 'ITA')).toEqual([]);
    expect(says([1, 2], 'repair:all', 'JAP').concat(says([3], 'repair:all', 'USA'))).toEqual([]);
    // Nothing is said of an order that stands: what he presses then is for those that came free since.
    for (const [key, press] of [['sendk', 'moves:send'], ['holdk', 'postidle'], ['repk', 'repair:all'], ['plank', 'home:plan:50']]) {
      const with_ = (on: number): number[] => [1, 2, 3].filter((turn) => sayOnce({ human: 'SWE', turn, flags: { [`${key}:SWE`]: on } } as unknown as Game, press) !== '');
      expect([with_(1), with_(0)]).toEqual([[], [3]]);
    }
  });

  it('is told of in the notice of the press itself', () => {
    TC().start({ human: 'GER', seed: 5, view: 'grand' });
    const g = game(); g.nations.GER.pp = 200; TC().load(saveGame(g)); TC().r2Ship(SHIP);
    const notes: string[] = [];
    for (let k = 0; k < 4; k++) { const r = act('home:plan:25'); expect(r.ok).toBe(true); notes.push(r.note); TC().endMonth(); }
    expect(notes.map((n) => n.includes('every month'))).toEqual([false, false, true, false]);
    expect(notes[2]).toMatch(/ Any of them can be taken back this month\. You give this order nearly every month\. BUILD THEM UP EVERY MONTH, on YOUR STAFF, has it done by itself until you stop it\.$/);
  }, 120000);
});
