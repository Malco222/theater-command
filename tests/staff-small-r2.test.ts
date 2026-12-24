// A small country's staff (release 2; the campaign playtest of 24 December 2026, on round five, finds 3 to 6), behind the
// rule of a staff that spends ('staffspendsrule').
//
// What is pinned here, through the doorway the 3D game uses:
// 1. What the staff keeps back is two months of a small country's income, never more than the sum every staff keeps; and
//    nothing with an enemy on his own ground.
// 2. While a goal of his asks for divisions it saves up to a year for a corps before it builds in the towns, and after
//    one the towns have their turn: Greece has its first corps within the first fourteen months (month 29 before).
// 3. Bids he leaves standing for a month are taken by his ministers where "Towns and trade" is theirs, half to each side
//    where both bid, and nowhere else; his list and the staff's page tell him beforehand, the month's news afterwards.
// 4. A run of quiet months says what the staff spent, on what, and what it saves for.
// 5. "N DIVISIONS SHORT OF YOUR GOAL" stands on his list only once the time left is about what raising them takes.
// 6. With money in hand and no men left his list says so though the staff raises his army, in the months he can call up
//    more of his people, and names what they cost him; in the others the row is left to the staff.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { chooseBuyer, heldOf } from '../src/campaign/bargains';
import { PRODUCTION, income, specOf } from '../src/campaign/economy';
import { capture } from '../src/campaign/game';
import { goalOf } from '../src/campaign/goals';
import { loadGame, saveGame } from '../src/campaign/save';
import { spentOf, staffReserve } from '../src/campaign/staffspends';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Row { k: string; t: string; tip: string; tone?: number }
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const act = (a: string): { ok: boolean; note: string } => TC().act(a) as { ok: boolean; note: string };
const load = (g: Game): void => { expect((TC().load(saveGame(g)) as { ok?: boolean } | null)?.ok).not.toBe(false); };
const todo = (): Row[] => (TC().view() as { todo: Row[] }).todo;
const words = (id: string): string => JSON.stringify(TC().page(id));
const news = (g: Game, turn: number): string[] => g.headlines.filter((h) => h.turn === turn && (h.desk === 'build' || h.desk === 'towns')).map((h) => h.text);

const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

function start(human: string, towns = 'staff', build = 'staff'): void {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
  TC().r2Ship(SHIP);
  act(`desk:build:${build}`); act(`desk:towns:${towns}`);
}

describe('what a small country keeps back', () => {
  it('two months of its income, a great one the sum every staff keeps, and nothing with the enemy in the country', () => {
    start('BUL');
    const g = game();
    expect(staffReserve(g, 'BUL')).toBeCloseTo(Math.min(PRODUCTION.aiReserve, income(g, 'BUL') * 2), 6);
    start('GER');
    expect(staffReserve(game(), 'GER')).toBeGreaterThanOrEqual(PRODUCTION.aiReserve);
    // (An enemy army in Bulgaria: the war is on the map, not on the calendar.)
    const foe = g.regions.find((r) => r.owner === 'BUL' && r.id !== g.nations.BUL.capital)!;
    g.nations.BUL.atWar.push('YUG'); g.nations.YUG.atWar.push('BUL');
    expect(staffReserve(g, 'BUL')).toBeGreaterThan(1);
    capture(g, foe, 'YUG');
    expect(staffReserve(g, 'BUL')).toBeLessThan(1.5);
  }, 60_000);
});

describe('the corps before the towns, while a goal asks for divisions', () => {
  it('Greece has a corps under way within fourteen months, says beforehand that it is saving, and the towns have their turn after it', () => {
    start('GRE');
    let ordered = 0, built = 0, saving = 0;
    for (let i = 1; i <= 16; i++) {
      const g = game();
      if (g.nations.GRE.queue.some((b) => b.what === 'corps' && b.ordered === g.turn)) ordered ||= i;
      if (ordered && g.nations.GRE.queue.some((b) => b.what === 'civic' && b.ordered === g.turn)) built ||= i;
      if (/Your staff is saving for the next corps, about [a-z]+ months? away\./.test(words('staff'))) saving++;
      TC().endMonth();
    }
    expect(ordered).toBeGreaterThan(0);
    expect(ordered).toBeLessThanOrEqual(12);
    expect(saving).toBeGreaterThan(1);
    expect(built).toBeGreaterThan(ordered);
  }, 240_000);
});

describe('"Towns and trade" sells', () => {
  /** Romania with bids of both sides on its oil that came in this month. */
  const bidden = (): Game => {
    const g = game(), h = heldOf(g, 'rom-oil')!;
    h.buyer = null; h.until = g.turn; // (Italy's own term for the other half of it runs on)
    h.round = { opened: g.turn, bids: { GER: 2, FRA: 1.5 } };
    return g;
  };
  it('takes what he left standing for a month, half to each side of the war where both have bid, and says so before and after', () => {
    start('ROM');
    load(bidden());
    const row = todo().find((r) => r.k === 'page:goods');
    expect(row?.tip).toContain('Your ministers take the bids next month if you do not, half to each side of the war where both have bid.');
    expect(row?.tone).toBeUndefined();
    expect(words('staff')).toContain('Bids for goods of yours that you leave standing for a month they take, half to each side of the war where both have bid.');
    const was = game().turn;
    expect(heldOf(game(), 'rom-oil')!.buyer ?? null).toBeNull();
    TC().endMonth();
    const g = game(), h = heldOf(g, 'rom-oil')!;
    expect([h.buyer, h.half?.buyer].sort()).toEqual(['FRA', 'GER']);
    expect(news(g, was + 1).join(' ')).toMatch(/sold .+ for a year, half to Germany and half to France, for [\d,]+ a month/);
    expect(todo().some((r) => r.k === 'page:goods')).toBe(false);
  }, 120_000);

  it('leaves them to him where the towns are his own, and where he has sold to nobody', () => {
    start('ROM', 'own');
    load(bidden());
    expect(todo().find((r) => r.k === 'page:goods')?.tip).not.toContain('Your ministers');
    TC().endMonth();
    expect(heldOf(game(), 'rom-oil')!.buyer ?? null).toBeNull();
    start('ROM');
    const g = bidden();
    expect(chooseBuyer(g, 'ROM', 'rom-oil', null)).toBeNull();
    load(g);
    TC().endMonth();
    expect(heldOf(game(), 'rom-oil')!.buyer ?? null).toBeNull();
  }, 120_000);
});

describe('a run of quiet months', () => {
  it('says what the staff spent, on what, and what it is saving for', () => {
    expect(spentOf('Recruitment (your staff) spent 4,200: an infantry corps at Bucharest and two market halls. 3,100 kept back.')).toEqual({ sum: 4200, on: 'an infantry corps at Bucharest and two market halls' });
    expect(spentOf('Recruitment (your staff) spent 300 in your towns. 3,100 kept back.')).toEqual({ sum: 300, on: '' });
    expect(spentOf('Towns and trade (your staff) repaired the port at Constanta.')).toBeNull();
    start('ROM');
    const lines: string[] = [];
    let sums = 0;
    for (let done = 0; done < 14;) {
      const from = game().headlines.length;
      TC().quietBegin();
      let n = 0;
      for (;;) { const e = TC().endMonth() as { fallen?: string }; n++; const need = TC().needsYou() as { stop: boolean; full: boolean }; if (need.stop || need.full || e.fallen) break; }
      const end = TC().quietEnd('need') as { list: string[] };
      done += n;
      const said = end.list.filter((l) => /^Your staff (spent|is saving)|^Your ministers sold/.test(l));
      expect(said.length).toBeLessThanOrEqual(1);
      // The sum is the sum of the news lines of the months whose cards he did not see.
      const g = game(), unseen = g.headlines.slice(from).filter((h) => (h.desk === 'build' || h.desk === 'towns') && h.turn < g.turn).map((h) => spentOf(h.text)).filter(Boolean).reduce((t, x) => t + x!.sum, 0);
      const m = /^Your staff spent ([\d,]+)/.exec(said[0] ?? '');
      if (m) { sums++; expect(Number(m[1].replace(/,/g, ''))).toBe(unseen); lines.push(said[0]); }
    }
    expect(sums).toBeGreaterThan(0);
    expect(lines.some((l) => /^Your staff spent [\d,]+: .+ at .+\./.test(l))).toBe(true);
  }, 300_000);
});

describe('"divisions short of your goal"', () => {
  it('is no chore while the staff raises the army and there is time to spare, and is one where he raises it himself', () => {
    start('HUN');
    const short = (): boolean => todo().some((r) => r.t === '2 DIVISIONS SHORT OF YOUR GOAL');
    expect(short()).toBe(false);
    act('desk:build:own');
    expect(short()).toBe(true);
    // (The page of his goals counts them either way.)
    const says = words('goals');
    act('desk:build:staff');
    expect(short()).toBe(false);
    expect(words('goals')).toBe(says);
    // With no more time left than an infantry corps takes to raise he is told, staff or no staff.
    const g = game();
    g.turn = goalOf(g, 'HUN', 'short')!.until! + 1 - specOf(g, 'inf')!.months;
    load(g);
    expect(short()).toBe(true);
  }, 60_000);
});

describe('money in hand and no men for a corps, with the staff raising the army', () => {
  const NO_MEN = 'NO MEN LEFT FOR A NEW CORPS';
  const spent = (pc: number, build = 'staff'): Row | undefined => {
    start('BUL', 'staff', build);
    const g = game();
    g.nations.BUL.pp = 120; g.nations.BUL.pc = pc; g.nations.BUL.queue = []; g.flags['mp:BUL'] = 0.2;
    load(g);
    return todo().find((r) => r.t === NO_MEN);
  };
  it('the list tells him while a call-up is his to order, and what it brings; ordered, the men are there and the row goes', () => {
    const r = spent(30);
    expect(r, todo().map((x) => x.t).join(' | ')).toBeDefined();
    expect(r!.k).toBe('page:men');
    expect(r!.tone).toBeUndefined();
    expect(r!.tip).toMatch(/^The treasury holds 12,000, but money buys no men and the reserve is spent, so your staff can raise no new corps\. /);
    expect(r!.tip).toMatch(/ You can call up more of your people: 30,000 men for \d+ political capital, of the 30 you hold\. /);
    // (Asked twice, as the page's own button does.)
    act('men:wider');
    expect(act('men:wider').ok).toBe(true);
    expect(todo().some((x) => x.t === NO_MEN)).toBe(false);
  }, 60_000);
  it('with nothing he can order the row is the staff\'s business, and his own where he raises the army himself', () => {
    expect(spent(0)).toBeUndefined();
    const own = spent(0, 'own');
    expect(own, todo().map((x) => x.t).join(' | ')).toBeDefined();
    expect(own!.tip).not.toMatch(/your staff|call up more/);
  }, 60_000);
});
