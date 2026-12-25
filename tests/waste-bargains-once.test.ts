// Waste, 25 December 2026 (thread "Make the whole game run faster"): one picture of the bargains asks nothing twice.
//
// The 3D game asks TC.bargainsLook() after nearly every order (the trade lanes on the map), and the rules' picture
// (bargains.ts `bargainsView`) worked three things out again for every bargain it showed:
//   - the viewer's bid steps, and with them the viewer's whole income, once for every round open (36 times in the
//     month a war's neutrals all open their bidding);
//   - whether the viewer can bid, each time with an empty record of the seas, so each sea's closing and risk for the
//     viewer were counted again for every round;
//   - a buyer's income, once for every bargain it holds.
// And the look (Rules/bargains-look.ts) kept a second record of the seas for its lanes beside the picture's own.
// Now each is asked once a picture. The answers are the same because each comes from the same call on the same game:
// this file holds that (every figure against the same question asked alone), and that the saving stays.
import { vi } from 'vitest';
const asked = vi.hoisted(() => ({ incomes: [] as string[] }));
vi.mock('../src/campaign/economy', async (orig) => {
  const m = await orig<typeof import('../src/campaign/economy')>();
  return { ...m, income: (...a: Parameters<typeof m.income>) => { asked.incomes.push(a[1]); return m.income(...a); } };
});

// @ts-ignore (node's own module: the test reads the look's source from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { bargainsView, bidSteps, rowById, startBargains, whyNoBargain, type BargainView } from '../src/campaign/bargains';
import { income } from '../src/campaign/economy';
import { createGame } from '../src/campaign/game';
import { knowsBooks } from '../src/campaign/intel';
import { startLegions } from '../src/campaign/legions';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { tradeRoute, type TradeCtx } from '../src/campaign/trade';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const r2 = (x: number): number => Math.round(x * 100) / 100;

/** A grand campaign with this country at the table and the bargains on, one month in: the month the neutrals open their bidding. */
const WARS = new Map<string, string>();
function biddingMonth(nat: string): Game {
  let text = WARS.get(nat);
  if (!text) {
    const g = startOpen(createGame(1, nat));
    startBargains(g);
    startLegions(g);
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    TC().load(saveGame(g));
    TC().endMonth();
    WARS.set(nat, (text = (TC().save() as { text: string }).text));
  }
  return loadGame(text)!;
}
const openNow = (g: Game, v: BargainView): boolean => !!v.round && g.bargains!.rows[v.id].round!.opened === g.turn;

/** A record of the seas that notes whom it is asked about. */
class Noting extends Map<string, never> {
  gets: string[] = [];
  override get(k: string): never | undefined { this.gets.push(k); return super.get(k); }
}

describe('one picture of the bargains asks nothing twice', () => {
  it('a country\'s income is asked at most twice a picture, however many rounds are open (it was once a round)', () => {
    for (const nat of ['UK', 'GER', 'SWE']) {
      const g = biddingMonth(nat);
      asked.incomes.length = 0;
      const v = bargainsView(g, nat);
      const rounds = v.filter((r) => r.round).length;
      expect(rounds).toBeGreaterThanOrEqual(10); // (or the test proves nothing)
      const times = new Map<string, number>();
      for (const k of asked.incomes) times.set(k, (times.get(k) ?? 0) + 1);
      // (Once for the viewer's steps, once for the cargo of the bargains a country holds.)
      for (const [who, n] of times) expect(`${who} ${n <= 2}`).toBe(`${who} true`);
      expect(asked.incomes.length).toBeLessThanOrEqual(1 + new Set(v.map((r) => r.buyer).filter(Boolean)).size);
    }
  });

  it('whether the viewer can bid is asked with the picture\'s own record of the seas', () => {
    const g = biddingMonth('UK');
    const record = new Noting();
    const v = bargainsView(g, 'UK', record as unknown as TradeCtx);
    const reached = v.filter((r) => openNow(g, r) && r.seller !== 'UK' && (r.round!.canBid === null || /^No way is open/.test(r.round!.canBid))).length;
    expect(reached).toBeGreaterThanOrEqual(10);
    // (A round's answer that reaches the route looks the viewer up in the record, unless the two share a border.)
    expect(record.gets.filter((k) => k === 'UK').length).toBeGreaterThanOrEqual(10);
    // And the viewer's seas were filled into it once: a second picture on the same record fills nothing.
    const size = record.size;
    expect(size).toBeGreaterThan(0);
    expect(bargainsView(g, 'UK', record as unknown as TradeCtx)).toEqual(v);
    expect(record.size).toBe(size);
  });

  it('the look gives its one record of the seas to the rules\' picture and to its lanes', () => {
    const src = readFileSync('unreal/TheaterCommand/Rules/bargains-look.ts', 'utf8');
    const body = src.slice(src.indexOf('export function bargainsLookOf'));
    expect(body.length).toBeGreaterThan(100);
    expect(body.match(/new Map\(\)/g)?.length).toBe(1);
    expect(body).toMatch(/const ctx: TradeCtx = new Map\(\);/);
    expect(body).toMatch(/bargainsView\(g, viewer, ctx\)/);
    expect(body).toMatch(/laneOf\(g, v, ctx\)/);
  });
});

describe('and every figure is the one the same question gives asked alone', () => {
  for (const nat of ['UK', 'GER', 'SWE']) it(`${nat}: can bid, steps, cargo`, () => {
    const g = biddingMonth(nat);
    const before = saveGame(g);
    const v = bargainsView(g, nat);
    expect(saveGame(g)).toBe(before); // (a picture changes nothing of the war)
    const steps = bidSteps(g, nat);
    let open = 0, shipped = 0;
    const seen = new Set<number[]>();
    for (const r of v) {
      const row = rowById(g, r.id)!;
      if (r.round) {
        if (r.seller === nat) {
          expect(r.round.canBid).toBe('It is yours to sell.');
          expect(r.round.steps).toEqual([]);
        } else {
          expect(r.round.steps).toEqual(steps);
          // (Each row its own list: a reader that sorts or trims one row's steps changes no other's.)
          expect(seen.has(r.round.steps)).toBe(false);
          seen.add(r.round.steps);
          if (openNow(g, r)) { open++; expect(r.round.canBid).toBe(whyNoBargain(g, row, nat)); }
          else expect(r.round.canBid).toBe('The bids are in: the seller is choosing.');
        }
      }
      const out = r.buyer ? row.output?.[r.buyer] ?? 0 : 0;
      if (r.buyer && out > 0 && g.bargains!.rows[r.id].share > 0 && !row.gives.base) {
        shipped++;
        expect(r.cargo.pp).toBe(knowsBooks(g, r.buyer, nat) ? r2(out * Math.max(0, income(g, r.buyer))) : null);
      }
    }
    if (nat !== 'SWE') expect(open).toBeGreaterThanOrEqual(10);
    expect(shipped).toBeGreaterThan(0);
  });

  it('a way worked out on a record already filled is the way worked out on an empty one', () => {
    // (What sharing one record rests on: it only remembers, for a country, what the game alone decides.)
    const g = biddingMonth('UK');
    const filled: TradeCtx = new Map();
    const v = bargainsView(g, 'UK', filled);
    expect(filled.size).toBeGreaterThan(0);
    const ends = new Set<string>(['UK', 'GER', 'FRA', 'ITA', 'USA', 'SOV', 'JAP']);
    for (const r of v) if (r.buyer) ends.add(r.buyer);
    let ways = 0, bySea = 0;
    for (const r of v) for (const b of ends) {
      if (b === r.seller || !g.nations[b]) continue;
      const one = tradeRoute(g, r.seller, b, filled), alone = tradeRoute(g, r.seller, b);
      expect(one).toEqual(alone);
      ways++;
      if (alone.way === 'sea') bySea++;
    }
    expect(ways).toBeGreaterThan(100);
    expect(bySea).toBeGreaterThan(10);
  });
});
