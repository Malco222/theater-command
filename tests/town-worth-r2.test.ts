// TOWNS WORTH BUILDING IN (release 2; the campaign playtest of 24 December 2026, find 5: "110 TOWNS CAN BUILD" on Germany's
// list, 74 of them conquered towns that pay next to nothing, only 17 with a building that pays for itself in two years,
// a school first on the board; "The staff's plan row keeps 3,000 back, so a small country never sees it.")
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { CIVIC, civicOffers, civicPrice, whyNotCivic } from '../src/campaign/buildings';
import { BUDGET, ledger } from '../src/campaign/economy';
import { loadGame, saveGame } from '../src/campaign/save';
import { backIn, backSaid, factoryGain, townBooks, townGain } from '../src/campaign/townworth';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Build { line: string; label: string; cost: number; months: number; effect: string; ok: boolean; why: string; act: string }
interface Town { region: number; town: string; size: string; own: boolean; state: string; best: Build | null; more: Build[]; note: string }
interface Board { money: number; net: number; towns: Town[]; raise: { ok: boolean }[]; counts: { ready: number; going: number; all: number }; tiles: { k: string; sub: string }[]; staff: { line: string } | null }
interface Row { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip: string }[] }
interface Page { headline: string; sections: { heading: string; text: string; rows: Row[] }[]; home: Board }
interface Todo { k: string; t: string; tip: string }
const flags = globalThis as { TC_HOME_FRONT?: unknown };
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('home') as Page;
const todo = (): Todo[] => (TC().view() as { todo: Todo[] }).todo;
/** The country's opening month in September 1939, with this much in the treasury where a sum is given (in the player's money), and what `change` makes of it. */
const start = (human: string, money?: number, change?: (g: Game) => void): Game => {
  TC().start({ human, seed: 7, view: 'grand' });
  if (money === undefined && !change) return war();
  const g = war();
  if (money !== undefined) g.nations[human].pp = money / 100;
  change?.(g);
  TC().load(saveGame(g));
  return war();
};
/** What the income ledger itself gains by one more level: the level laid on, the books read, and it is taken off again. */
const ledgerGain = (g: Game, nat: string, region: number, line: string): number => {
  const key = `cv:${line}:${region}`, was = g.flags[key], any = g.flags['cv:any'], before = ledger(g, nat).net;
  g.flags['cv:any'] = 1;
  g.flags[key] = ((was as number | undefined) ?? 0) + 1;
  const after = ledger(g, nat).net;
  if (was === undefined) delete g.flags[key]; else g.flags[key] = was;
  if (any === undefined) delete g.flags['cv:any']; else g.flags['cv:any'] = any;
  return after - before;
};
const EARNS = ['market', 'farm', 'hall'];
/** The months a card's words name, Infinity where they name none within three years. */
const monthsIn = (effect: string): number => { const m = /Pays back in (a month|(\d+) months)/.exec(effect); return !m ? Infinity : m[2] ? Number(m[2]) : 1; };

beforeEach(() => { flags.TC_HOME_FRONT = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; });

describe('what a building brings', () => {
  it.each(['ITA', 'ROM', 'GER'])('is reckoned as the income ledger itself would show it, for every building of %s', (nat) => {
    // A home town, and a neighbour's town taken: the taken town pays its conquered share, and a prefecture lifts what its province pays.
    const g = start(nat);
    const taken = g.regions.find((r) => r.ctrl !== nat && r.nb.some((id) => g.regions[id].owner === nat && g.regions[id].ctrl === nat))!;
    taken.ctrl = nat;
    const books = townBooks(g, nat);
    let checked = 0;
    for (const r of g.regions) {
      if (r.ctrl !== nat) continue;
      for (const l of CIVIC.lines) {
        if (whyNotCivic(g, nat, r, l.id) !== null) continue;
        expect(townGain(g, nat, books, r, l.id), `${r.name}, ${l.id}`).toBeCloseTo(ledgerGain(g, nat, r.id, l.id), 9);
        checked++;
      }
    }
    expect(checked).toBeGreaterThan(30);
    const cap = g.regions[g.nations[nat].capital], before = ledger(g, nat).net, gain = factoryGain(g, nat, books, cap);
    cap.fac += 1;
    expect(gain).toBeCloseTo(ledger(g, nat).net - before, 9);
  });

  it('stands on every card that offers it, before what it does: the board, the town plan, the town on the map and the BUILD board', () => {
    const g = start('ITA'), at = g.nations.ITA.capital;
    const market = civicOffers(g, 'ITA', at).find((o) => o.line === 'market')!;
    const gain = Math.round(ledgerGain(g, 'ITA', at, 'market') * BUDGET.scale), back = Math.round(market.cost * BUDGET.scale / gain);
    const own = Number(/^(\d+) more a month/.exec(market.effect)![1]);
    expect([gain > own, back <= 36]).toEqual([true, true]);
    const said = `Pays back in ${back} months, at ${gain} a month in all. ${market.effect}`;
    const home = page().home.towns.find((t) => t.region === at)!;
    expect([home.best!, ...home.more].find((b) => b.line === 'market')!.effect).toBe(said);
    expect((TC().page(`town:${at}`) as Page).sections.flatMap((x) => x.rows).some((r) => r.lines.includes(said))).toBe(true);
    const map = TC().province(at) as { plots: { offers: { line: string; effect: string }[] } };
    expect(map.plots.offers.find((o) => o.line === 'market')!.effect).toBe(said);
    const board = TC().buildBoard(at) as { cards: { key: string; tip: string }[] };
    expect(board.cards.find((c) => c.key === 'civic:market')!.tip).toContain(` In all it adds about ${gain} a month to what is left. It pays back in ${back} months.`);
    // One that earns nothing says what it does, as before.
    const school = civicOffers(g, 'ITA', at).find((o) => o.line === 'school')!;
    expect([home.best!, ...home.more].find((b) => b.line === 'school')!.effect).toBe(school.effect);
  });

  it('says a slow one is slow', () => {
    expect([backSaid(backIn(7.2, 0.45)), backSaid(backIn(7.2, 7.2)), backSaid(backIn(7.2, 0.12)), backSaid(backIn(7.2, 0.01)), backSaid(backIn(7.2, 0))])
      .toEqual(['Pays back in 16 months.', 'Pays back in a month.', 'Pays back only in about 5 years.', 'Hardly earns its price back.', '']);
    expect(civicPrice(start('ITA'), CIVIC.lines[0], 0, 1).cost).toBeGreaterThan(0);
  });
});
