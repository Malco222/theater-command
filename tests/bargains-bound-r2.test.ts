// What a computer country binds itself to for neutrals' goods, all of them together (bargains.ts computerBid, bargains.json bid.all).
// Trying to break the game, 26 December 2026: with some fifty sellers in the whole world and a tenth of its income a sale, Italy
// signed for 22 a month out of 16 as it entered the war, and owed three months' income until the year was out.
import { vi } from 'vitest';
// (the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import { BARGAINS, bargainsMonth, heldOf, rowsOf, startBargains } from '../src/campaign/bargains';
import { income } from '../src/campaign/economy';
import { atWar, createGame } from '../src/campaign/game';
import { keepsStores } from '../src/campaign/resources';
import { startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';

const war = (g: Game, a: string, b: string): void => { if (!atWar(g, a, b)) { g.nations[a].atWar.push(b); g.nations[b].atWar.push(a); } };
/** The whole world of September 1939 with Italy just come in, and every seller's year run out. */
function entered(): Game {
  const g = startOpen(createGame(3, 'GER'));
  startBargains(g);
  for (const x of ['UK', 'FRA']) war(g, 'ITA', x);
  for (const row of rowsOf(g)) { const h = heldOf(g, row.id); if (h) { h.buyer = null; h.price = 0; h.until = g.turn - 1; delete h.half; delete h.round; } }
  return g;
}
const bids = (g: Game, who: string): number[] => rowsOf(g).map((r) => heldOf(g, r.id)?.round?.bids[who] ?? 0).filter((x) => x > 0);
/** What a country pays a month for all the terms that run. */
const signed = (g: Game, who: string): number => sum(rowsOf(g).map((r) => { const h = heldOf(g, r.id); return !h ? 0 : h.buyer === who ? h.price * (h.half ? 0.5 : 1) : h.half?.buyer === who ? h.half.price * 0.5 : 0; }));
const sum = (xs: number[]): number => xs.reduce((s, x) => s + x, 0);

describe('all the goods a country buys', () => {
  it('cost a power that pays out of its treasury no more than its share of what it earns, once every round is closed', () => {
    const g = entered();
    bargainsMonth(g);
    for (const who of ['ITA', 'UK', 'FRA']) {
      expect(keepsStores(g, who), who).toBe(true);
      expect(Math.max(...bids(g, who)), who).toBeLessThanOrEqual(BARGAINS.bid.most * income(g, who) + 0.01);
    }
    // (It bids for more than it could pay for, since it wins few of them.)
    expect(sum(bids(g, 'ITA'))).toBeGreaterThan(BARGAINS.bid.all * income(g, 'ITA'));
    // (Nobody bids against it: it would win them all.)
    for (const r of rowsOf(g)) { const b = heldOf(g, r.id)?.round?.bids; if (b?.ITA) for (const k of Object.keys(b)) if (k !== 'ITA') delete b[k]; }
    g.turn++;
    bargainsMonth(g);
    for (const who of ['ITA', 'UK', 'FRA']) expect(signed(g, who), who).toBeLessThanOrEqual(BARGAINS.bid.all * income(g, who) + 0.02);
    expect(signed(g, 'ITA')).toBeGreaterThan(BARGAINS.bid.all * income(g, 'ITA') * 0.6);
  });
  it('count the terms that run: bound already, it bids for nothing more until one ends', () => {
    const g = entered(), rows = rowsOf(g).filter((r) => heldOf(g, r.id)), most = BARGAINS.bid.most * income(g, 'ITA');
    // (As many sellers sell to it already, at the most a sale can cost, as fill the share of all of them.)
    for (const r of rows.slice(0, Math.ceil(BARGAINS.bid.all / BARGAINS.bid.most))) Object.assign(heldOf(g, r.id)!, { buyer: 'ITA', price: most, since: g.turn, until: g.turn + 11, way: 'land', share: 1 });
    bargainsMonth(g);
    expect(bids(g, 'ITA')).toEqual([]);
    expect(bids(g, 'UK').length).toBeGreaterThan(0);
  });
});
