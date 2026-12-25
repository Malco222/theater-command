// What a war does to a country's friends and its money (src/campaign/warpurse.ts), and the page YOUR GOODS FOR SALE
// (Rules/goods-page.ts). From the campaign playtest of 24 December 2026, third round: find 3, the question asked before
// a declaration never said that Britain would come to Greece's help, that the oil sales end, or that industry goes to
// full war work; find 4, bids for Romania's oil stood eight months unseen and the quiet months ran past them; find 9,
// peace halved Italy's income and no summary said so.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { bargainsMonth, heldOf } from '../src/campaign/bargains';
import { BUDGET, income } from '../src/campaign/economy';
import { declareWar } from '../src/campaign/game';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import { turnedLine, warPurse } from '../src/campaign/warpurse';
import type { Game } from '../src/campaign/types';
import { followersInto, worldMonth } from '../src/campaign/world';
import { bidsFor, bidsSort } from '../unreal/TheaterCommand/Rules/goods-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { ok: boolean; title: string; headline: string; note: string; top: Button[]; sections: { heading: string; text: string; rows: { nat: string; title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const todo = (): Todo[] => (TC().view() as { todo: Todo[] }).todo;
const plan = (on: string): string[] => (TC().warPlan(on) as { lines: string[] }).lines;
const num = (t: string): number => Number(t.replace(/,/g, ''));

const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

function start(human: string, change: (g: Game) => void = () => {}): Game {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship: SHIP });
  TC().r2Ship(SHIP);
  const g = game(); change(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
/** Romania with its two oil contracts run out and bids standing for both, as in September 1940. */
function lapsed(g: Game): void {
  for (const id of ['rom-oil', 'rom-oil-ita']) { const h = heldOf(g, id); if (h) { h.buyer = null; h.price = 0; h.share = 0; h.until = g.turn - 1; delete h.round; } }
  bargainsMonth(g);
}

describe('the question asked before a declaration of war', () => {
  it('says first who comes to its help, and does what it says', () => {
    start('ITA');
    const lines = plan('GRE');
    expect(lines[0]).toMatch(/^(The United Kingdom and France|France and the United Kingdom) declare war on you the same month: each is Greece's guarantor since April 1939\.$/);
    const g = game();
    declareWar(g, 'ITA', 'GRE');
    expect(g.nations.ITA.atWar).toEqual(expect.arrayContaining(['GRE', 'UK', 'FRA']));
  }, 60000);

  // (The small countries' playtest of 25 December 2026, find 8: Turkey's question on Britain named Britain alone, and a
  // month later Canada, South Africa, Nepal, Australia and New Zealand were at war with Turkey too.)
  it('names who follows before the month is out, and they do', () => {
    start('TUR');
    const said = plan('GRE').find((t) => /before the month is out/.test(t))!;
    expect(said).toMatch(/^Canada.* follows? the United Kingdom into it before the month is out, with [\d,]+ divisions?( between them)?\.$/);
    expect(plan('BUL').some((t) => /before the month is out/.test(t))).toBe(false);
    const g = game();
    declareWar(g, 'TUR', 'GRE');
    const next = followersInto(g, 'TUR', ['GRE', 'UK', 'FRA']);
    expect(next.length).toBeGreaterThan(0);
    worldMonth(g);
    for (const x of next) { expect(x.of).toBe('UK'); expect(said).toContain(g.nations[x.nat].name); expect(g.nations[x.nat].atWar).toContain('TUR'); }
    expect(followersInto(g, 'TUR', ['GRE', 'UK', 'FRA'])).toEqual([]);
  }, 60000);

  it('says nothing of guarantors where nobody has given a guarantee, and puts one bound only to talk at the end', () => {
    start('ITA');
    expect(plan('YUG').join(' ')).not.toMatch(/guarantor/);
    start('SOV');
    const lines = plan('ROM');
    expect(lines[0]).toMatch(/declare war on you the same month: each is Romania's guarantor/);
  }, 60000);

  it('puts the countries that take the same step in one line', () => {
    start('ITA');
    const lines = plan('GRE'), lean = lines.filter((l) => /lean toward the Allies/.test(l));
    expect(lean.length).toBeLessThanOrEqual(2);
    expect(lines.length).toBeLessThanOrEqual(12);
  }, 60000);

  it('gives the sales a first war ends and what its industry gains, to the figure the treasury shows', () => {
    const g = start('ROM'), said = plan('BUL');
    const sales = said.find((l) => l.startsWith('Your sales end.'))!, works = said.find((l) => l.startsWith('Your industry goes from half speed'))!;
    expect(sales).toMatch(/your Romanian oil and Romanian oil for Italy bring you [\d,]+ a month today|Romanian oil/);
    const before = income(g, 'ROM') * BUDGET.scale;
    const sold = num(/bring you ([\d,]+)/.exec(sales)![1]), more = num(/about ([\d,]+) a month more/.exec(works)![1]);
    declareWar(g, 'ROM', 'BUL');
    const after = income(g, 'ROM') * BUDGET.scale;
    // (its trade may lose a partner or two the same day; those have their own lines)
    expect(after - before).toBeLessThanOrEqual(more - sold + 60);
    expect(after - before).toBeGreaterThan(more - sold - 260);
  }, 60000);

  it('is silent on both for a country at war already', () => {
    const g = start('GER');
    expect(warPurse(g, 'GER', 'NOR').join(' ')).not.toMatch(/sales end|industry/);
  }, 60000);
});

describe('the month his last war ends', () => {
  it('says that industry goes back to half speed, and by how much, first in the box AT HOME', () => {
    const g = start('ITA', (x) => declareWar(x, 'ITA', 'YUG'));
    expect(turnedLine(g, 'ITA', true)).toBe('');
    const at = income(g, 'ITA') * BUDGET.scale;
    for (const n of Object.values(g.nations)) n.atWar = n.atWar.filter((x) => x !== 'ITA' && n.id !== 'ITA');
    const line = turnedLine(g, 'ITA', true), less = num(/about ([\d,]+) a month less/.exec(line)![1]);
    expect(line).toMatch(/^You are at peace: your industry goes back to half speed, about [\d,]+ a month less\.$/);
    expect(Math.abs(at - income(g, 'ITA') * BUDGET.scale - less)).toBeLessThanOrEqual(2);
    expect(turnedLine(g, 'ITA', false)).toBe('');
  }, 60000);

  it('stands on the month card itself, a war begun too', () => {
    // (Begun at the bridge and never read back from a file, so that the month has its own mark.)
    const door = TC().starts() as { level: string; depth: string };
    TC().start({ human: 'ITA', view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship: SHIP });
    TC().declare('YUG');
    const out = TC().endMonth() as { month: { home: { text: string }[] } };
    expect(out.month.home[0].text).toMatch(/^You are at war: your industry goes from half speed to full war work, about [\d,]+ a month more\.$/);
  }, 60000);
});

describe('YOUR GOODS FOR SALE', () => {
  it('has a row while bids stand and nothing is sold, and one press sells to the best bidder', () => {
    start('ROM', lapsed);
    const row = todo().find((r) => r.k === 'page:goods')!;
    expect(row, todo().map((r) => r.t).join(' | ')).toBeTruthy();
    expect(row.tip).toMatch(/a month/);
    const p = TC().page('goods') as Page;
    expect(p.title).toBe('YOUR GOODS FOR SALE');
    expect(p.headline).toMatch(/wait for a buyer|waits for a buyer/);
    const best = p.sections[0].rows[0];
    expect(best.title).toMatch(/ {2}\u00B7 {2}[\d,]+ a month$/);
    const pays = num(/\u00B7 {2}([\d,]+) a month/.exec(best.title)![1]);
    const was = income(game(), 'ROM') * BUDGET.scale;
    const did = TC().act(best.buttons[0].act, -1) as { ok: boolean; note: string };
    expect(did.ok, did.note).toBe(true);
    expect(did.note).toMatch(/for a year: [\d,]+ a month from next month\.$/);
    expect(income(game(), 'ROM') * BUDGET.scale - was).toBeGreaterThan(pays * 0.5);
    expect((TC().page('goods') as Page).sections).toHaveLength(p.sections.length - 1);
  }, 60000);

  it('sells everything to the best bidders at one press, or to nobody, and then the row is gone', () => {
    start('ROM', lapsed);
    const p = TC().page('goods') as Page;
    if (p.sections.length > 1) {
      expect(p.top[0]).toMatchObject({ label: 'TAKE EVERY BEST BID', act: 'goods:best', ok: true });
      expect((TC().act('goods:best', -1) as { ok: boolean }).ok).toBe(true);
    } else expect((TC().act(p.sections[0].rows[0].buttons[0].act, -1) as { ok: boolean }).ok).toBe(true);
    expect(todo().some((r) => r.k === 'page:goods')).toBe(false);
    // (the page then says what is sold, to whom and until when, and no longer that nobody wants his goods)
    const after = TC().page('goods') as Page;
    expect(after.headline).toMatch(/^Your goods are sold for [\d,]+ a month$/);
    expect(after.note).toMatch(/^Sold: your .* to .* until \w+ 19\d\d.*\. New bids come here as a contract ends\.$/);
    start('ROM', lapsed);
    for (;;) {
      const s = (TC().page('goods') as Page).sections[0];
      if (!s) break;
      const none = s.rows[s.rows.length - 1].buttons[0];
      expect(none.label).toBe('SELL TO NOBODY');
      expect((TC().act(none.act, -1) as { ok: boolean }).ok).toBe(true);
    }
    expect((TC().page('goods') as Page).headline).toBe('Nobody bids for your goods this month');
    expect(todo().some((r) => r.k === 'page:goods')).toBe(false);
  }, 60000);

  it('names the great powers a sale angers', () => {
    const g = start('ROM', lapsed), p = TC().page('goods') as Page;
    const ger = p.sections.flatMap((x) => x.rows).find((r) => r.nat === 'GER');
    if (ger && g.nations.GER.atWar.includes('UK')) expect(ger.lines[1]).toMatch(/United Kingdom.* loses? patience with you month by month while Germany gets the goods\./);
  }, 60000);

  it('is refused politely for a bid that no longer stands', () => {
    start('ROM', lapsed);
    expect(TC().act('goods:sell:rom-oil:XXX', -1)).toMatchObject({ ok: false, note: 'That bid no longer stands.' });
  }, 60000);

  it('stops the quiet months again after 4 months unsold, 10 and 22, and never while an old contract pays', () => {
    expect(quietRowClass({ k: 'page:goods', t: 'BIDS WAIT FOR 2 OF YOUR GOODS', tip: '', sort: 'unsold' })).toMatchObject({ id: 'bids', by: 'there', key: 'offer' });
    for (const sort of ['waits', 'runs']) expect(quietRowClass({ k: 'page:goods', t: 'BIDS WAIT FOR 2 OF YOUR GOODS', tip: '', sort })).toMatchObject({ id: 'bids-wait', key: null });
    const all = bidsFor(start('ROM', lapsed));
    expect(all.length).toBeGreaterThan(0);
    const sorts = Array.from({ length: 24 }, (_, i) => bidsSort(all.map((x) => ({ ...x, runs: false, since: i }))));
    expect(sorts.flatMap((x, i) => (x === 'unsold' ? [i] : []))).toEqual([4, 10, 22]);
    expect(bidsSort(all.map((x) => ({ ...x, runs: true, since: 4 })))).toBe('runs');
  }, 60000);
});
