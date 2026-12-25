// Small things two whole wars of small countries showed (the campaign playtest of 25 December 2026: the Netherlands from
// Java, Belgium, Hungary, Thailand). A campaign that is won or lost gave orders on the objectives page years later; the
// page MOVE THE ARMY spoke of "a country your campaign asks you to fight" without its name; every bid for his goods was
// said to pay "less what is sunk on the way", those nothing reaches too; and "Taken off by sea" came back every month.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { heldOf, bargainsMonth, bidWay, rowById } from '../src/campaign/bargains';
import { EVACUATED, addCorps } from '../src/campaign/game';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { TRADE } from '../src/campaign/trade';
import type { Game } from '../src/campaign/types';
import { bidsFor, termWords } from '../unreal/TheaterCommand/Rules/goods-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Page { headline: string; sections: { heading: string; text: string; rows: { nat: string; title: string; lines: string[]; buttons: { label: string }[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const page = (id: string): Page => TC().page(id) as Page;

const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

function start(human: string, change: (g: Game) => void = () => {}): Game {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship: SHIP });
  TC().r2Ship(SHIP);
  const g = game(); change(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}

describe('the objectives page, once a campaign is decided', () => {
  const orders = /\binvite\b|DIPLOMACY|to raise|to take|must be|Take (it|them) back|choose a buyer|yours to start/;

  it('gives no more orders under one that was won, and says what was and was not done under one that was lost', () => {
    start('BEL');
    const before = page('goals').sections[0];
    expect(before.rows.some((r) => r.title.startsWith('\u25CB') && orders.test(r.lines[0])), JSON.stringify(before.rows)).toBe(true);
    start('BEL', (g) => { g.flags['goal:short'] = 1; g.flags['goal:long'] = 2; });
    const [won, lost] = page('goals').sections;
    expect(won.text.split('\n').at(-1)).toBe('Won.');
    expect(won.rows).toHaveLength(before.rows.length);
    for (const r of won.rows) expect([r.title[0], r.lines[0], r.buttons.length]).toEqual(['\u2713', 'Done.', 0]);
    expect(lost.text.split('\n').at(-1)).toMatch(/^Lost: /);
    expect(lost.rows.length).toBeGreaterThan(0);
    for (const r of lost.rows) { expect(r.lines[0]).not.toMatch(orders); expect(r.buttons).toEqual([]); if (r.title.startsWith('\u25CB')) expect(r.lines[0]).toBe('Not done in time.'); }
  }, 60000);
});

describe('MOVE THE ARMY at peace, with places on a border his campaign looks across', () => {
  it('names the country, or the countries', () => {
    const text = (nat: string, change?: (g: Game) => void): string => { start(nat, change); return page('moves').sections.find((x) => x.heading === 'BRING THE RESERVES UP')!.text; };
    expect(text('SOV')).toContain('These places lie on the border with Germany. Your campaign asks you to fight it, and you are at peace with it.');
    // (Six corps more in the middle of Romania: the first of them stay, as the watch on borders where nobody stands.)
    expect(text('ROM', (g) => { for (let k = 0; k < 6; k++) addCorps(g, 'ROM', `Rear Corps ${k}`, 'inf', 3, 'Ploiesti', {}); })).toContain('These places lie on the borders with Bulgaria, Hungary and Yugoslavia. Your campaign asks you to fight them, and you are at peace with them.');
  }, 60000);
});

describe('the bids on YOUR GOODS FOR SALE', () => {
  const bid = { nat: 'GER', pp: 100, comes: 100, way: 'sea' as const, lost: 0 };

  it('say what the way takes: nothing by land, next to nothing on a safe sea, a share on a raided one, all where none is open', () => {
    expect(termWords({ ...bid, way: 'land' })).toMatch(/ in all over a year\. The goods go by land, and nothing is sunk on the way\.$/);
    expect(termWords({ ...bid, way: 'base' })).toMatch(/ in all over a year\.$/);
    expect(termWords({ ...bid, lost: 0.01 })).toMatch(/ in all over a year, less what is sunk on the way: next to nothing today\.$/);
    expect(termWords({ ...bid, lost: 0.4, comes: 60 })).toMatch(/ in all over a year if everything arrived\. Today 40% is sunk on the way, which leaves [\d,]+ a month\.$/);
    expect(termWords({ ...bid, way: 'none', lost: 1, comes: 0 })).toMatch(/, but no way is open for the goods today, and it pays nothing until one opens\.$/);
  });

  it('stand in the order of what arrives, by the way each one takes', () => {
    const g = start('ROM', (x) => {
      for (const id of ['rom-oil', 'rom-oil-ita']) { const h = heldOf(x, id); if (h) { h.buyer = null; h.price = 0; h.share = 0; h.until = x.turn - 1; delete h.round; } }
      bargainsMonth(x);
    });
    const all = bidsFor(g);
    expect(all.length).toBeGreaterThan(0);
    for (const { row, bids } of all) {
      expect(bids.map((b) => b.comes)).toEqual(bids.map((b) => b.comes).sort((a, b) => b - a));
      for (const b of bids) {
        const w = bidWay(g, rowById(g, row.id)!, b.nat);
        expect([b.way, b.lost]).toEqual([w.way, w.lost]);
        expect(b.comes).toBeCloseTo(w.lost < TRADE.sea.raided ? b.pp : b.pp * (1 - w.lost), 6);
      }
    }
    const rows = page('goods').sections[0].rows.filter((r) => r.nat !== 'ROM');
    rows.forEach((r, i) => expect(r.lines[0]).toBe(`${rows.length > 1 && i === 0 ? 'The best bid. ' : ''}${termWords(all[0].bids[i])}`));
  }, 60000);
});

describe("'Taken off by sea' on the month card", () => {
  const news = (g: Game, nat: string, turn: number): void => { g.headlines.push({ turn, week: 2, text: `${g.nations[nat].adj} troops are lifted off the beaches at Ceram.`, kind: 'event', nat, head: EVACUATED }); };
  /** How many such bands Britain's card of this month has, with the same news of `nat` told in these months before. */
  const bands = (nat: string, before: number[]): number => {
    const g = start('UK', (x) => { x.turn = 20; });
    for (const t of before) news(g, nat, g.turn - t);
    const mark = monthMark(g, 'UK');
    news(g, nat, g.turn);
    return monthCard(g, mark, 'UK').bands.filter((b) => b.head === EVACUATED).length;
  };

  it("is told once in half a year of an ally's troops, and every month of his own", () => {
    expect(bands('FRA', [])).toBe(1);
    expect(bands('FRA', [1])).toBe(0);
    expect(bands('FRA', [6, 3])).toBe(0);
    expect(bands('FRA', [7])).toBe(1);
    expect(bands('UK', [])).toBe(1);
    expect(bands('UK', [1, 2, 3])).toBe(1);
  }, 120000);
});
