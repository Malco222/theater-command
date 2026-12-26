// Brian, 8 December 2026, 22:03Z, playing Sweden: "i didnt see any options to further build new buildings in stockholm
// to increase the monthly income"; 22:23Z he picked "Build the three boards" (TROOPS, BUILD, MONEY). The BUILD board lays
// out a town's buildings and works with what each earns a month and the month the savings reach its price; the MONEY
// board ranks the quickest ways to earn more and walks the savings forward. Display only: what a card earns is the books
// read with it built and undone at once, so asking changes nothing.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Card { key: string; shelf: string; gain: number; cost: number; when: string; ok: boolean; poor: boolean; best: boolean; why: string; act: string }

describe('the BUILD and MONEY boards (release 2)', () => {
  it('lays out Stockholm with what each building earns, and leaves the books as they were', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    const before = TC().ledger();
    const save = TC().save();
    const b = TC().buildBoard(-1);
    expect(b.town).toBe('Stockholm');
    expect(b.free).toBe(4);
    const card = (key: string): Card => (b.cards as Card[]).find((c) => c.key === key)!;
    // Sweden at peace in September 1939: 553 in hand, 554 a month. A market hall is the quickest to pay for itself.
    const market = card('civic:market');
    expect(market.shelf).toBe('money');
    expect(market.best).toBe(true);
    expect(market.gain).toBeGreaterThanOrEqual(40);
    expect(market.gain).toBeLessThanOrEqual(48);
    expect(market.poor).toBe(true);
    expect(market.when).toBe('OCT');
    expect(market.why).toMatch(/you can order it in October 1939\.$/);
    expect(card('civic:farm').gain).toBeGreaterThan(10);
    expect(card('civic:hall').gain).toBeGreaterThan(5);
    const factory = card('work:factory');
    expect(factory.shelf).toBe('money');
    expect(factory.gain).toBeGreaterThan(40);
    expect(factory.when).toBe('FEB 1940');
    expect(card('civic:school').shelf).toBe('forces');
    expect(card('work:yard').shelf).toBe('not'); // Stockholm has no harbour
    // Asking changed nothing: the same books, the same saved war.
    const after = TC().ledger();
    expect(after.net).toBe(before.net);
    expect(after.gross).toBe(before.gross);
    expect(TC().save()).toStrictEqual(save);
    // The MONEY board: the quickest ways to earn more, and what the savings buy month by month.
    expect(after.ways[0].name).toBe('Market hall');
    expect(after.ways.some((w: { line: string; war: boolean }) => w.line === 'factory' && w.war)).toBe(true);
    expect(after.track).toHaveLength(9);
    expect(after.track[0]).toMatchObject({ date: 'Sep 1939', money: 553, buy: '' });
    // Each month names what its savings reach for the first time, the dearest of it, so the prices climb and none is out of reach.
    const buys = after.track.filter((t: { buy: string }) => t.buy);
    expect(buys.length).toBeGreaterThan(2);
    buys.forEach((t: { cost: number; money: number }, i: number) => {
      expect(t.cost).toBeLessThanOrEqual(t.money);
      if (i) expect(t.cost).toBeGreaterThan(buys[i - 1].cost);
    });
    expect(after.track[1].buy).not.toBe('');
    // Another of his towns, and a province that is not his.
    expect(TC().buildBoard(127).town).toBe('Gothenburg');
    expect(TC().buildBoard(5)).toBeNull();
  });

  it('builds from a card: the press is the town plan\'s own order', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    TC().endMonth();
    const b = TC().buildBoard(-1);
    const market = (b.cards as Card[]).find((c) => c.key === 'civic:market')!;
    expect(market.ok).toBe(true);
    expect(market.when).toBe('NOW');
    expect(TC().act(market.act, b.region).ok).toBe(true);
    const again = TC().buildBoard(-1);
    expect(again.going.length).toBe(1);
    expect(again.plots.filter((p: { s: string }) => p.s === 'going')).toHaveLength(1);
  });

  it('answers for a great power too', () => {
    TC().start({ human: 'GER', view: 'grand', world: true, from: 1 });
    const b = TC().buildBoard(-1);
    expect(b.town).toBe('Berlin');
    expect(b.cards.length).toBeGreaterThan(5);
    expect(TC().ledger().ways.length).toBeGreaterThan(2);
  });
});
