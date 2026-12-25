// EVERY MONTH on YOUR STAFF: the staff's building plan and the repair of damaged towns, said once (every-month.ts;
// 25 December 2026). In wars of 24 months by a plain player TOWNS ARE WORTH BUILDING IN came back in seven to nine months
// of ten and TOWNS DAMAGED in five, each for the same press.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { damageKey } from '../src/campaign/citydamage';
import { loadGame, saveGame } from '../src/campaign/save';
import { setSavesFor, spentOf } from '../src/campaign/staffspends';
import { planKeeps } from '../src/campaign/townworth';
import type { Game } from '../src/campaign/types';
import { keepTowns, planPart, sayOnce, townsMonth } from '../unreal/TheaterCommand/Rules/every-month';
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
      [['BUILD THEM UP EVERY MONTH', 'home:plan:every']], [['REPAIR THEM EVERY MONTH', 'repair:keep:1']], [['SEND THEM UP EVERY MONTH', 'moves:keep:1']], [['HOLD THEM EVERY MONTH', 'moves:hold:1']]]);
    for (const a of ['home:plan:every', 'repair:keep:1', 'moves:keep:1', 'moves:hold:1']) expect(act(a).ok, a).toBe(true);
    expect(every().rows.map((r) => r.buttons.map((b) => b.act))).toEqual([['home:plan:stop'], ['repair:keep:0'], ['moves:keep:0'], ['moves:hold:0']]);
    // (what he said is in the saved war)
    const g = game();
    expect(['plank:SOV', 'repk:SOV', 'sendk:SOV', 'holdk:SOV'].map((k) => g.flags[k])).toEqual([1, 1, 1, 1]);
  }, 120000);

  it('has neither of the two on towns while his staff runs Towns and trade, which does both', () => {
    open();
    expect(act('desk:towns:staff').ok).toBe(true);
    expect(every().rows.map((r) => r.buttons[0].act)).toEqual(['moves:keep:1', 'moves:hold:1']);
    expect(page('repairs').top.some((b) => b.act.startsWith('repair:keep'))).toBe(false);
  }, 120000);
});

describe('the building plan, said once', () => {
  it('orders its part now and again as the month opens, tells it in one line and takes the row off his list', () => {
    open(rich);
    // (with his reserves on the road and his towns repaired the row stands by itself)
    for (const a of ['moves:send', 'repair:all']) expect(act(a).ok).toBe(true);
    expect(row(/WORTH BUILDING IN/)!.tip).toContain('Your staff can see to this every month: say so once on YOUR STAFF.');
    const card = planOf()!.more.at(-1)!, g0 = game(), spare = (g0.nations.SOV.pp - planKeeps(g0, 'SOV')) * 100;
    expect(card.act).toBe('home:plan:every');
    expect(card.label).toMatch(/^\d+ buildings, and so every month$/);
    expect(card.cost).toBeLessThanOrEqual(spare / 2);
    const said = act('home:plan:every');
    expect(said.ok).toBe(true);
    expect(said.note).toMatch(/^From now on your towns are built up as each month opens, with up to half of what you can spare\. \d+ buildings ordered in /);
    const g1 = game(), n = built(g1).length;
    expect(`${n} buildings, and so every month`).toBe(card.label);
    expect(row(/WORTH BUILDING IN/)).toBeUndefined();
    expect(planOf()!.more.some((b) => b.act === 'home:plan:every')).toBe(false);
    TC().endMonth();
    const g2 = game();
    expect(built(g2).length).toBeGreaterThan(0);
    expect(told()).toHaveLength(1);
    expect(told()[0]).toMatch(/^Your staff spent [\d,]+: .+\. [\d,]+ kept back\.$/);
    // (the lines a run of quiet months leaves him with read the same sentence)
    expect(spentOf(told()[0])!.sum).toBe(Math.round(built(g2).reduce((t, b) => t + b.cost, 0) * 100));
    expect(g2.nations.SOV.pp).toBeGreaterThanOrEqual(planKeeps(g2, 'SOV') - 1e-6);
    expect(row(/WORTH BUILDING IN/)).toBeUndefined();
    expect(act('home:plan:stop').ok).toBe(true);
    TC().endMonth();
    expect(built(game())).toEqual([]);
    expect(told()).toEqual([]);
  }, 240000);

  it('orders nothing while a building he queued himself waits for its money, and leaves alone what he saves for', () => {
    open(rich);
    const g = game(), list = [{ region: g.nations.SOV.capital, line: 'market', label: 'Market hall', town: 'Moscow', cost: 10, months: 2, repair: false }];
    keepTowns(g, 'plan', true);
    const asked: number[] = [], plan = (keep: number) => { asked.push(keep); return list; };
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
