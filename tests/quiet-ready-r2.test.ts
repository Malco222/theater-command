// Release 2, tc.UI.QuietMonths: which deliveries stop a run (src/campaign/quietready.ts).
//
// The campaign playtest of 24 December 2026, third round, and the shorter building times of the same day: a run stopped
// for every corps, building and gun he had ordered, so a country that raises a corps a month had no quiet months left.
// It stops now for the first unit of a kind, and when nothing of his own is left on order. The rest is counted, and told
// on the card the run ends on.
import { beforeAll, describe, expect, it } from 'vitest';
import { orderCorps } from '../src/campaign/economy';
import { cityOrders } from '../src/campaign/orders';
import { ownOrders, readyLine, readyNow, type OnOrder } from '../src/campaign/quietready';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
const mine = (): boolean => false, staff = (): boolean => true;
let text = '';
/** Germany's first month, with two orders of its own in hand. */
function game(): Game {
  const g = loadGame(text)! as Game;
  g.nations.GER.pp = 1e5;
  const at = g.nations.GER.capital;
  if (!orderCorps(g, 'GER', 'inf', at) || !orderCorps(g, 'GER', 'inf', at)) throw new Error('no corps could be ordered');
  return g;
}
const order = (id: number, what: string, sign: string, label: string, plural: string, holds = 1): OnOrder => ({ id, what, sign, label, plural, holds } as OnOrder);

beforeAll(() => {
  const door = TC.starts() as { level: string; depth: string };
  TC.start({ human: 'GER', view: 'grand', seed: 3, world: true, level: door.level, depth: door.depth });
  text = (TC.save() as { text: string }).text;
}, 120_000);

describe('which deliveries stop a run', () => {
  it('what he has on order is a line an order', () => {
    const g = game(), own = ownOrders(g, 'GER', mine);
    expect(own.length).toBe(cityOrders(g, 'GER').filter((c) => !c.spied).flatMap((c) => c.lines).length);
    expect(own.length).toBeGreaterThan(1);
  });

  it('one more infantry corps does not stop it while something else is on order, and is told', () => {
    const g = game(), come = order(990001, 'corps', 'inf', 'infantry corps', 'infantry corps');
    const r = readyNow(g, 'GER', [...ownOrders(g, 'GER', mine), come], mine);
    expect(r.stops).toEqual([]);
    expect(r.told).toEqual([come]);
  });

  it('the first of its kind stops it, and the second of the same kind does not', () => {
    const g = game(), wing = order(990002, 'corps', 'para', 'airborne corps', 'airborne corps');
    for (const c of g.corps) if (c.nat === 'GER' && c.airborne) c.dead = true;
    const c = g.corps.find((x) => x.nat === 'GER' && !x.dead)!;
    c.airborne = true;
    expect(readyNow(g, 'GER', [...ownOrders(g, 'GER', mine), wing], mine).stops).toEqual([wing]);
    g.corps.filter((x) => x.nat === 'GER' && !x.dead && x !== c)[0].airborne = true;
    expect(readyNow(g, 'GER', [...ownOrders(g, 'GER', mine), wing], mine)).toEqual({ stops: [], told: [wing] });
  });

  it('forts, guns and town buildings are never a first', () => {
    const g = game(), all = [order(1e6, 'fort', 'fort', 'fortifications', 'fortifications'), order(1e6 + 1, 'civic', 'market', 'market hall', 'market halls')];
    expect(readyNow(g, 'GER', [...ownOrders(g, 'GER', mine), ...all], mine)).toEqual({ stops: [], told: all });
  });

  it('anything stops it when nothing of his is left on order', () => {
    const g = game(), come = order(990003, 'corps', 'inf', 'infantry corps', 'infantry corps');
    g.nations.GER.queue = [];
    expect(readyNow(g, 'GER', [come], mine)).toEqual({ stops: [come], told: [] });
  });

  it('a desk his staff runs stops nothing and tells nothing', () => {
    const g = game(), come = order(990004, 'corps', 'inf', 'infantry corps', 'infantry corps');
    expect(ownOrders(g, 'GER', staff)).toEqual([]);
    expect(readyNow(g, 'GER', [come], staff)).toEqual({ stops: [], told: [] });
    // (recruitment alone with the staff: the halls in his towns are still his)
    const hall = order(990005, 'civic', 'market', 'market hall', 'market halls');
    g.nations.GER.queue = [];
    expect(readyNow(g, 'GER', [come, hall], (d) => d === 'build')).toEqual({ stops: [hall], told: [] });
  });
});

describe('the line that counts what a run passed', () => {
  it('counts a kind, the most first, and folds a long list', () => {
    expect(readyLine([])).toBe('');
    const inf = order(1, 'corps', 'inf', 'infantry corps', 'infantry corps'), hall = order(2, 'civic', 'market', 'market hall', 'market halls');
    expect(readyLine([hall, inf, inf, inf])).toBe('Ready in those months: 3 infantry corps and one market hall.');
    expect(readyLine([hall, hall])).toBe('Ready in those months: 2 market halls.');
    const many = ['a', 'b', 'c', 'd', 'e'].map((x, i) => order(10 + i, 'civic', x, `${x} hall`, `${x} halls`));
    expect(readyLine(many)).toBe('Ready in those months: one a hall, one b hall, one c hall, one d hall and more.');
  });
});
