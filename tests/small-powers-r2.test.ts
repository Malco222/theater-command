// Brian's three ideas of 8 December 2026 23:03Z ("do all 3"), release 2, each behind its own switch
// (data/campaign/smallpowers.json): split the sale (bargains.ts), the border watch (watch.ts), surplus arms
// (surplus.ts). One rule for every seat; off, each leaves the war as it was.
import { describe, expect, it } from 'vitest';
import {
  SPLIT, bargainCost, bargainLanes, bargainSales, bargainsMonth, bargainsView, chooseBuyer, computerSplits, heldOf, patienceOf, rowById,
  setSplitSale, splitBids, startBargains, takersOf,
} from '../src/campaign/bargains';
import { WATCH, keepsWatch, orderWatch, setWatch, watchBill, watchCost, watchMonth, watchOdds, watchOn, whyNoWatch } from '../src/campaign/watch';
import { SURPLUS, orderSurplus, setSurplus, surplusDue, surplusOffers, surplusPrice, surplusSellers } from '../src/campaign/surplus';
import { wouldSurprise } from '../src/campaign/diplomacy';
import { deliver, income, upkeep } from '../src/campaign/economy';
import { atWar, createGame } from '../src/campaign/game';
import { setStop, stopOf } from '../src/campaign/history';
import { menLeft } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A grand campaign with this country at the table (or nobody), at its first month of orders, at this stop. */
function playing(nat: string | null, stop = 3, seed = 1): Game {
  const g = startOpen(createGame(seed, nat));
  if (stop !== stopOf(g)) setStop(g, stop, true);
  if (nat) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
  }
  return g;
}
const war = (g: Game, a: string, b: string): void => { if (!atWar(g, a, b)) { g.nations[a].atWar.push(b); g.nations[b].atWar.push(a); } };

describe('split the sale', () => {
  /** Sweden at the table, the bargains and the switch on, a round open for its ore with a German and a British bid. */
  function round(bids: Record<string, number> = { GER: 3, FRA: 2 }): Game {
    const g = playing('SWE');
    startBargains(g);
    setSplitSale(g, true);
    const h = heldOf(g, 'swe-ore')!;
    h.round = { opened: g.turn - 1, bids };
    return g;
  }

  it('sells half to each side: each pays half its bid, takes half the goods, and neither side loses patience', () => {
    const g = round();
    const row = rowById(g, 'swe-ore')!;
    expect(splitBids(g, row, { GER: 3, FRA: 2 })).toEqual({ axis: 'GER', allies: 'FRA' });
    expect(bargainsView(g, 'SWE').find((v) => v.id === 'swe-ore')!.split).toBeNull();
    expect(chooseBuyer(g, 'SWE', 'swe-ore', 'split')).toBeNull();
    const h = heldOf(g, 'swe-ore')!;
    expect(h.buyer).toBe('GER');
    expect(h.half?.buyer).toBe('FRA');
    expect(h.round).toBeUndefined();
    // (The term starts next month, as a whole sale chosen in the player's month does.)
    g.turn++;
    bargainsMonth(g);
    const hh = heldOf(g, 'swe-ore')!;
    const sales = bargainSales(g, 'SWE');
    expect(sales).toBeCloseTo(3 * hh.share * SPLIT.part + 2 * hh.half!.share * SPLIT.part, 6);
    expect(sales).toBeLessThan(3 * Math.max(hh.share, hh.half!.share) + 1e-9);
    // (Each buyer pays for its own half only; Germany and France buy other bargains this month too.)
    expect(takersOf(hh)).toEqual([
      { nat: 'GER', price: 3, share: hh.share, part: SPLIT.part },
      { nat: 'FRA', price: 2, share: hh.half!.share, part: SPLIT.part },
    ]);
    for (let i = 0; i < 6; i++) { g.turn++; bargainsMonth(g); }
    expect(patienceOf(g, 'FRA', 'SWE')).toBe(100);
    expect(patienceOf(g, 'GER', 'SWE')).toBe(100);
    expect(bargainsView(g, 'FRA').find((v) => v.id === 'swe-ore')!.halfBuyer).toBe('FRA');
    // A save keeps the split.
    expect(heldOf(loadGame(saveGame(g))!, 'swe-ore')!.half?.buyer).toBe('FRA');
  });

  it('a whole sale still costs the other side patience', () => {
    const g = round();
    expect(chooseBuyer(g, 'SWE', 'swe-ore', 'GER')).toBeNull();
    for (let i = 0; i < 7; i++) { g.turn++; bargainsMonth(g); }
    expect(patienceOf(g, 'FRA', 'SWE')).toBeLessThan(100);
  });

  it('needs a bid from each side, a goods row, and the switch', () => {
    expect(chooseBuyer(round({ GER: 3 }), 'SWE', 'swe-ore', 'split')).toMatch(/a bid has to stand from each/);
    const g = round();
    setSplitSale(g, false);
    expect(chooseBuyer(g, 'SWE', 'swe-ore', 'split')).toMatch(/switched off/);
    expect(bargainsView(g, 'SWE').find((v) => v.id === 'swe-ore')!.split).toBeUndefined();
  });

  it('the term ends when either half can no longer be taken', () => {
    const g = round();
    chooseBuyer(g, 'SWE', 'swe-ore', 'split');
    g.turn++;
    bargainsMonth(g);
    war(g, 'FRA', 'SWE');
    g.turn++;
    bargainsMonth(g);
    expect(heldOf(g, 'swe-ore')!.buyer).toBeNull();
    expect(heldOf(g, 'swe-ore')!.half).toBeUndefined();
    expect(g.headlines.map((h) => h.text)).toContain('You no longer sell your Swedish iron ore: you are at war.');
  });

  it('the news says why a buyer stops: it has fallen, or nothing gets through to it', () => {
    // (The playtest of 24 December 2026, the third round's find 8: "Belgium can no longer take Greek exports", and not why.)
    const ended = (change: (g: Game) => void, months = 1): string[] => {
      const g = round();
      chooseBuyer(g, 'SWE', 'swe-ore', 'FRA');
      g.turn++;
      bargainsMonth(g);
      expect(heldOf(g, 'swe-ore')!.buyer).toBe('FRA');
      change(g);
      for (let i = 0; i < months; i++) { g.turn++; bargainsMonth(g); }
      expect(heldOf(g, 'swe-ore')!.buyer).toBeNull();
      return g.headlines.map((h) => h.text).filter((t) => t.includes('at an end'));
    };
    expect(ended((g) => { g.nations.FRA.alive = false; })).toEqual(['France has fallen: its term for your Swedish iron ore is at an end.']);
    // (Every harbour of France in German hands: the ore has nowhere to land.)
    expect(ended((g) => { for (const r of g.regions) if (r.ctrl === 'FRA' && r.id !== g.nations.FRA.capital) r.ctrl = 'GER'; }, 3)).toEqual(['Nothing has got through to France for 2 months: its term for your Swedish iron ore is at an end.']);
  });

  it('a computer-run seller splits only with both sides at its door, and never at stops 1 and 2', () => {
    const g = playing(null, 3);
    startBargains(g);
    setSplitSale(g, true);
    const row = rowById(g, 'swe-ore')!;
    // (No army of either side stands at Sweden's border on the first day.)
    expect(computerSplits(g, row, { GER: 3, FRA: 2 })).toBeNull();
    // Both sides' troops at the border: half to each, the higher bid first.
    const border = g.regions.filter((r) => r.owner !== 'SWE' && r.nb.some((j) => g.regions[j].owner === 'SWE' && !g.regions[j].overseas));
    const fake = (nat: string, at: number) => ({ nat, dead: false, hold: false, kind: 'inf', divs: 3 } as unknown as Game['regions'][number]['units'][number]);
    const swe = g.corps.filter((c) => c.nat === 'SWE');
    for (const c of swe) c.dead = true; // (no army: the seller fears any army at its border)
    border[0].units.push(fake('GER', border[0].id));
    border[border.length - 1].units.push(fake('FRA', border[border.length - 1].id));
    expect(computerSplits(g, row, { GER: 3, FRA: 2 })).toEqual(['GER', 'FRA']);
    setStop(g, 2, true);
    expect(computerSplits(g, row, { GER: 3, FRA: 2 })).toBeNull();
  });
});

describe('the border watch', () => {
  it('is kept by a neutral, costs a fifth of its income on its books, and stops a surprise', () => {
    const g = playing('SWE');
    expect(watchOn(g)).toBe(false);
    expect(orderWatch(g, 'SWE', true)).toMatch(/switched off/);
    setWatch(g, true);
    expect(wouldSurprise(g, 'GER', 'SWE')).toBe(true);
    expect(orderWatch(g, 'SWE', true)).toBeNull();
    expect(keepsWatch(g, 'SWE')).toBe(true);
    expect(wouldSurprise(g, 'GER', 'SWE')).toBe(false);
    expect(watchOdds(g, 'SWE')).toBe(WATCH.odds);
    expect(watchCost(g, 'SWE')).toBeCloseTo(WATCH.share * income(g, 'SWE'), 1);
    expect(upkeep(g, 'SWE').find((l) => l.key === 'watch')?.amount).toBeCloseTo(watchBill(g, 'SWE'), 6);
    expect(orderWatch(g, 'SWE', false)).toBeNull();
    expect(watchBill(g, 'SWE')).toBe(0);
  });

  it('is for the smaller countries at peace outside both alliances only', () => {
    const g = playing('SWE');
    setWatch(g, true);
    expect(whyNoWatch(g, 'GER')).toMatch(/great power/);
    expect(whyNoWatch(g, 'POL')).not.toBeNull(); // at war from the first day
  });

  it('stands down when the country goes to war or into debt, and the switch off puts every watch away', () => {
    const g = playing('SWE');
    setWatch(g, true);
    orderWatch(g, 'SWE', true);
    g.nations.SWE.pp = -1;
    watchMonth(g);
    expect(keepsWatch(g, 'SWE')).toBe(false);
    g.nations.SWE.pp = 50;
    orderWatch(g, 'SWE', true);
    war(g, 'GER', 'SWE');
    watchMonth(g);
    expect(g.flags['watch:SWE']).toBeUndefined();
    const h = playing('SWE');
    setWatch(h, true);
    orderWatch(h, 'SWE', true);
    setWatch(h, false);
    expect(Object.keys(h.flags).some((k) => k.startsWith('watch:'))).toBe(false);
  });

  it('a computer-run neutral keeps one while a claim can be pressed on it or a great power\'s patience is half gone', () => {
    const g = playing('SWE');
    setWatch(g, true);
    g.nations.NOR.pp = 50;
    watchMonth(g, new Set());
    expect(keepsWatch(g, 'NOR')).toBe(false);
    watchMonth(g, new Set(['NOR']));
    expect(keepsWatch(g, 'NOR')).toBe(true);
    watchMonth(g, new Set());
    expect(keepsWatch(g, 'NOR')).toBe(false);
    startBargains(g);
    g.bargains!.patience['GER:NOR'] = 40;
    watchMonth(g, new Set());
    expect(keepsWatch(g, 'NOR')).toBe(true);
  });
});

describe('surplus arms', () => {
  it('a smaller country buys from great powers at war with nobody, at a share of the new price', () => {
    const g = playing('SWE');
    expect(surplusOffers(g, 'SWE')).toEqual([]);
    setSurplus(g, true);
    const sellers = surplusSellers(g, 'SWE');
    expect(sellers.length).toBeGreaterThan(0);
    for (const s of sellers) expect(g.nations[s].atWar.length).toBe(0);
    expect(sellers).not.toContain('GER');
    expect(sellers).not.toContain('UK');
    expect(surplusPrice(g, 'SWE', 'ftr')).toBeCloseTo(SURPLUS.price * 12, 6);
    // A great power buys nothing from old stocks.
    const h = playing('ITA');
    setSurplus(h, true);
    expect(surplusOffers(h, 'ITA')).toEqual([]);
  });

  it('fighters arrive months later, fewer than a new wing, and the seller is paid then', () => {
    const g = playing('SWE');
    setSurplus(g, true);
    g.nations.SWE.pp = 100;
    const seller = surplusSellers(g, 'SWE').find((s) => s === 'ITA') ?? surplusSellers(g, 'SWE')[0];
    expect(orderSurplus(g, 'SWE', seller, 'ftr')).toBeNull();
    expect(g.nations.SWE.pp).toBeCloseTo(100 - surplusPrice(g, 'SWE', 'ftr'), 6);
    expect(orderSurplus(g, 'SWE', seller, 'ftr')).toMatch(/on the way already/);
    const sellerPp = g.nations[seller].pp;
    g.turn += SURPLUS.months.ftr;
    deliver(g, 'SWE');
    expect(g.nations[seller].pp).toBeCloseTo(sellerPp + surplusPrice(g, 'SWE', 'ftr'), 6);
    const ftr = g.airFleets.filter((f) => f.nat === 'SWE').reduce((s, f) => s + f.ftr, 0);
    expect(ftr).toBeGreaterThanOrEqual(Math.round(100 * SURPLUS.worn));
  });

  it('a tank corps comes with no technology, crewed from the reserve, worn', () => {
    const g = playing('SWE');
    setSurplus(g, true);
    g.nations.SWE.pp = 100;
    const men = menLeft(g, 'SWE');
    const seller = surplusSellers(g, 'SWE')[surplusSellers(g, 'SWE').length - 1];
    expect(orderSurplus(g, 'SWE', seller, 'arm')).toBeNull();
    expect(menLeft(g, 'SWE')).toBeLessThan(men + 1e-9);
    g.turn += SURPLUS.months.arm;
    const before = g.corps.length;
    deliver(g, 'SWE');
    const c = g.corps.slice(before).find((x) => x.nat === 'SWE');
    expect(c?.kind).toBe('arm');
    expect(c?.str).toBeCloseTo(SURPLUS.worn, 6);
  });

  it('a seller at war before they arrive keeps them, and the money comes back', () => {
    const g = playing('SWE');
    setSurplus(g, true);
    g.nations.SWE.pp = 100;
    const seller = surplusSellers(g, 'SWE')[0];
    orderSurplus(g, 'SWE', seller, 'ftr');
    war(g, seller, 'FRA');
    surplusDue(g, 'SWE');
    expect(g.nations.SWE.queue.some((b) => b.surplus)).toBe(false);
    expect(g.nations.SWE.pp).toBeCloseTo(100, 6);
  });
});

describe('the 3D game: the ship list turns each on once, Options turns it off, and the page', () => {
  it('ships on, stays off once the player turns it off, and ARMS AND THE BORDER opens for Sweden', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    const v = TC().r2Ship(['bargainsrule', 'splitsalerule', 'borderwatchrule', 'surplusrule']);
    expect([v.splitSale, v.borderWatch, v.surplusArms]).toEqual([true, true, true]);
    expect(v.pages.map((p: { id: string }) => p.id)).toContain('abroad');
    const page = TC().page('abroad', -1);
    expect(page.sections.map((x: { heading: string }) => x.heading)).toEqual(['ARMS FROM ABROAD', 'THE BORDER WATCH']);
    for (const [id, field] of [['splitsalerule', 'splitSale'], ['borderwatchrule', 'borderWatch'], ['surplusrule', 'surplusArms']]) {
      const off = TC().act(`${id}:off`);
      expect(off.ok).toBe(true);
      expect(off.view[field]).toBe(false);
      expect(TC().r2Ship([id])).toBeNull();
    }
    expect(TC().view().pages.map((p: { id: string }) => p.id)).not.toContain('abroad');
  });

  it('the Options rows, the view fields and the ship list name the same switches', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp');
    for (const [row, id, field, flag] of [['splitsale', 'splitsalerule', 'splitSale', 'bSplitSale'], ['borderwatch', 'borderwatchrule', 'borderWatch', 'bBorderWatch'], ['surplus', 'surplusrule', 'surplusArms', 'bSurplusArms']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${id}")`);
      expect(pc).toContain(`Id == TEXT("${id}") ? Now.${flag}`);
      expect(pc).toContain(`|| Id == TEXT("${id}")`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
  });
});
