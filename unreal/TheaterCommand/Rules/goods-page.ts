// (Release 2; the campaign playtest of 24 December 2026, third round, find 4: Romania's two oil contracts ran out in
// August 1940, the bids stood eight months with no row on the list, the quiet months ran past them, and the income that
// two presses would have doubled was never seen again.) The page YOUR GOODS FOR SALE: every bid that stands for goods of
// his, what it pays and whom it angers, with a button for each; and the row on the chief's list that opens it. The
// choice is the one the trade card at his capital gives (bargains.ts chooseBuyer), by the same order.

import { BARGAINS, SPLIT, bargainRules, bidWay, heldOf, rowById, rowsOf, sells, splitBids, splitSaleOn, standing, takersOf, titleOf, yourGoods, yours, type BargainRow } from '../../../src/campaign/bargains';
import { theName } from '../../../src/campaign/game';
import { angers, saleCosts, staffSells } from '../../../src/campaign/staffsells';
import { TRADE, type TradeCtx } from '../../../src/campaign/trade';
import { orderSellTo } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { turnToDate } from '../../../src/core/ticket';
import { NOT_UP, cap, listed, money, type PageButton, type PageRow, type RoomPage } from './page-words';

/**
 * Goods of his that countries at war bid for: the bids that can be taken, the one that pays most first, whether an old
 * contract still runs, and the months the bids have stood. `comes`: what a bid pays a month once what is sunk on the way
 * today is taken off (a war as Thailand, 25 December 2026: the best bid for its goods was Germany's, next to nothing
 * got through, and the contract was struck off after two months).
 */
export interface GoodsBids { row: BargainRow; bids: { nat: string; pp: number; comes: number; way: 'land' | 'sea' | 'none' | 'base'; lost: number }[]; runs: boolean; since: number }

/** From so much sunk on the way a trade counts as raided (trade.json); less is not worth a word. */
const RAIDED = TRADE.sea.raided;

/** Every sale of his that waits for a choice. */
export function bidsFor(g: Game): GoodsBids[] {
  const me = g.human;
  if (!me || !g.nations[me]?.alive || !bargainRules(g) || !sells(g, me)) return [];
  const out: GoodsBids[] = [], ctx: TradeCtx = new Map();
  for (const row of rowsOf(g)) {
    const h = row.seller === me ? heldOf(g, row.id) : undefined;
    if (!h?.round) continue;
    const bids = Object.entries(standing(g, row, h.round.bids, ctx)).map(([nat, pp]) => { const r = bidWay(g, row, nat, ctx); return { nat, pp, comes: r.lost < RAIDED ? pp : pp * (1 - r.lost), ...r }; })
      // (The newcomer's night of 26 December 2026: Finland was named Germany's bid as the best and Japan's as the second, for the same money,
      // and Germany's costs it the patience of Britain and France. Of two that pay the same, the one that angers nobody comes first.)
      .sort((a, b) => b.comes - a.comes || b.pp - a.pp || angers(g, a.nat).length - angers(g, b.nat).length || (a.nat < b.nat ? -1 : 1));
    if (bids.length) out.push({ row, bids, runs: !!h.buyer, since: Math.max(0, g.turn - h.round.opened) });
  }
  return out;
}

/** What is sold already: "your Greek exports to Canada until October 1940", with what the buyers pay a month together. */
function soldNow(g: Game): { said: string[]; pp: number } {
  const said: string[] = [];
  let pp = 0;
  for (const row of rowsOf(g)) {
    const h = row.seller === g.human ? heldOf(g, row.id) : undefined;
    if (!h?.buyer || h.until < g.turn) continue;
    const to = takersOf(h);
    said.push(`${row.gives.base ? `the use of ${row.name}` : yours(row)} to ${listed(to.map((t) => theName(g.nations[t.nat])))} until ${turnToDate(h.until).label}`);
    pp += to.reduce((n, t) => n + t.price * t.part, 0);
  }
  return { said, pp };
}

/** "your Romanian oil is", "your exports are": whether goods take a verb in the plural (bargains.ts goodsGo). */
const many = (row: BargainRow): boolean => /s$| and /.test(yours(row));

/** What a bid comes to over its term, and what of it the sea takes today. */
export function termWords(b: GoodsBids['bids'][number]): string {
  const all = `${money(b.pp * BARGAINS.term)} in all over ${term()}`;
  return b.way === 'none' ? `${all}, but no way is open for the goods today, and it pays nothing until one opens.`
    : b.way === 'base' ? `${all}.` : b.way === 'land' ? `${all}. The goods go by land, and nothing is sunk on the way.`
    : b.lost < RAIDED ? `${all}, less what is sunk on the way: next to nothing today.`
    : `${all} if everything arrived. Today ${Math.round(b.lost * 100)}% is sunk on the way, which leaves ${money(b.comes)} a month.`;
}

const term = (): string => (BARGAINS.term === 12 ? 'a year' : `${BARGAINS.term} months`);

/**
 * How his bids stand, for the quiet months. The notice "Bids are waiting" stops a run in their second month
 * (bargains.ts, told once). Left there, they stop it again when they have stood 4 months, 10, 22 and 46: each wait twice
 * the one before, so that money lost each month is not forgotten and a seller who wants no buyer is not nagged.
 */
export function bidsSort(all: GoodsBids[]): 'unsold' | 'waits' | 'runs' {
  const idle = all.filter((x) => !x.runs);
  return !idle.length ? 'runs' : idle.some((x) => [4, 10, 22, 46].includes(x.since)) ? 'unsold' : 'waits';
}

/** What his ministers do with bids he leaves standing (staffsells.ts), for the rows of the list that ask him to choose. */
export const theirsWords = (g: Game, rows: BargainRow[]): string => `Your ministers take the bids next month if you do not, half to each side of the war where both have bid.${saleCosts(g, rows)}`;

/**
 * The row on the chief's list while bids stand: amber while the goods bring nothing, plain while an old contract still
 * pays. `sort` says which to the quiet months (quiet.ts): goods that lie unsold stop a run again
 * while their bids stand ('unsold'); in the months between, the row only stands ('waits').
 */
export function bidsRow(g: Game): { k: string; t: string; tip: string; tone?: number; chore?: 1; sort: 'unsold' | 'waits' | 'runs' } | null {
  const all = bidsFor(g);
  if (!all.length) return null;
  // (Romania, January 1943: "BIDS WAIT FOR 2 OF YOUR GOODS", and both were shares of its oil.)
  const kinds = new Set(all.map((x) => yourGoods(x.row))), one = `BIDS WAIT FOR ${yourGoods(all[0].row).toUpperCase()}`, best = all.reduce((n, x) => n + x.bids[0].comes, 0), unsold = all.some((x) => !x.runs);
  // (Where his ministers answer the bids for him, staffsells.ts, the row tells him so and is no alarm.)
  const theirs = all.filter((x) => staffSells(g, x.row)), desk = theirs.length === all.length;
  const top = all.length === 1 ? `the best is ${theName(g.nations[all[0].bids[0].nat])}'s, ${money(best)} a month` : `the best of them come to ${money(best)} a month together`;
  return {
    k: 'page:goods', t: kinds.size > 1 ? `BIDS WAIT FOR ${kinds.size} OF YOUR GOODS` : one.length <= 34 ? one : 'BIDS WAIT FOR YOUR GOODS',
    tip: `Countries at war bid for ${listed(all.map((x) => yours(x.row)))}: ${top}. ${unsold ? 'Nothing is sold until you choose' : 'The contract that runs now is ending'}. ${desk ? `${theirsWords(g, theirs.map((x) => x.row))} ` : ''}Open YOUR GOODS FOR SALE to choose a buyer with one press, or to sell to nobody this year.`,
    ...(unsold && !desk ? { tone: 1 } : { chore: 1 as const }), sort: desk ? 'runs' : bidsSort(all),
  };
}

export function goodsPage(g: Game, up: boolean): RoomPage | null {
  const me = g.human;
  if (!me || !bargainRules(g)) return null;
  const all = bidsFor(g);
  const button = (label: string, act: string, tip: string): PageButton => ({ label, act, ok: up, tip: up ? tip : NOT_UP });
  const sections: RoomPage['sections'] = all.map(({ row, bids, runs }) => {
    const rows: PageRow[] = bids.map(({ nat, pp }, i) => {
      const foes = angers(g, nat), n = theName(g.nations[nat]);
      return {
        nat, title: `${g.nations[nat].name}  \u00B7  ${money(pp)} a month`,
        lines: [`${bids.length > 1 && i === 0 ? 'The best bid. ' : ''}${termWords(bids[i])}`,
          foes.length ? `${cap(listed(foes))} ${foes.length === 1 ? 'loses' : 'lose'} patience with you month by month while ${n} gets the goods.` : 'It angers no great power.'],
        buttons: [button(`SELL FOR ${money(pp)} A MONTH`, `goods:sell:${row.id}:${nat}`, `Sells ${yours(row)} to ${n} for ${term()}, beginning next month. The other bids fall away.`)],
      };
    });
    const h = splitSaleOn(g) ? splitBids(g, row, Object.fromEntries(bids.map((b) => [b.nat, b.pp]))) : null;
    if (h) {
      const pp = (nat: string): number => (bids.find((b) => b.nat === nat)?.comes ?? 0) * SPLIT.part;
      rows.push({
        nat: me, title: `Half to each side  \u00B7  ${money(pp(h.axis) + pp(h.allies))} a month`, lines: [`Half to ${theName(g.nations[h.axis])} and half to ${theName(g.nations[h.allies])}, each at half its bid. Neither side loses patience with you.`],
        buttons: [button('SELL HALF TO EACH', `goods:sell:${row.id}:split`, `Sells half of ${yours(row)} to each for ${term()}, beginning next month.`)],
      });
    }
    rows.push({
      nat: me, title: 'Nobody', lines: [runs ? 'The contract that runs now ends, and nobody buys for a year.' : 'The bids are sent home, and nobody asks again for a year.'],
      buttons: [button('SELL TO NOBODY', `goods:sell:${row.id}:none`, `${cap(yours(row))} ${many(row) ? 'stay' : 'stays'} at home for ${term()}. It takes the row off your list.`)],
    });
    return { heading: titleOf(row).toUpperCase(), text: runs ? 'An old contract still runs this month; the one you choose follows it.' : 'Nothing is sold today.', rows };
  });
  const sum = all.reduce((n, x) => n + x.bids[0].comes, 0), sold = soldNow(g), running = sold.said.length ? `Sold: ${listed(sold.said)}. ` : '';
  return {
    id: 'goods', title: 'YOUR GOODS FOR SALE',
    headline: all.length ? `${all.length === 1 ? 'One of your goods waits' : `${all.length} of your goods wait`} for a buyer: ${money(sum)} a month at the best bids` : running ? `Your goods are sold for ${money(sold.pp)} a month` : 'Nobody bids for your goods this month',
    note: all.length ? `${running}A contract runs ${term()} and pays every month the goods arrive.` : running ? `${running}New bids come here as a contract ends.` : 'When a contract runs out, or a country at war can reach you again, the bids come here.',
    top: all.length > 1 ? [button('TAKE EVERY BEST BID', 'goods:best', `Sells each of them to its highest bidder for ${term()}: ${money(sum)} a month together.`)] : [],
    sections,
  };
}

/** The page's buttons: `goods:sell:<id>:<country, split or none>`, and `goods:best`, each of them to its highest bidder. */
export function goodsAct(g: Game, part: string[]): { ok: boolean; note: string } {
  const all = bidsFor(g);
  if (part[1] === 'best') {
    const sold = all.filter((x) => orderSellTo(g, x.row.id, x.bids[0].nat) === null);
    return { ok: sold.length > 0, note: sold.length ? `Sold for ${term()}: ${listed(sold.map((x) => `${yours(x.row)} to ${theName(g.nations[x.bids[0].nat])}`))}. ${money(sold.reduce((n, x) => n + x.bids[0].comes, 0))} a month together, from next month.` : 'No bid stands any more.' };
  }
  const row = rowById(g, part[2] ?? ''), to = part[3] ?? '', bid = all.find((x) => x.row.id === row?.id)?.bids.find((b) => b.nat === to);
  if (!row || part[1] !== 'sell' || (to !== 'none' && to !== 'split' && !bid)) return { ok: false, note: 'That bid no longer stands.' };
  const why = orderSellTo(g, row.id, to === 'none' ? null : to);
  if (why) return { ok: false, note: why };
  const what = cap(yours(row)), go = many(row) ? 'go' : 'goes';
  return { ok: true, note: to === 'none' ? `${what} ${go} to nobody for ${term()}.` : to === 'split' ? `${what} ${go} half to each side for ${term()}, from next month.`
    : `${what} ${go} to ${theName(g.nations[to])} for ${term()}: ${money(bid!.pp)} a month from next month${bid!.comes < bid!.pp ? `, about ${money(bid!.comes)} of it after what is sunk on the way` : ''}.` };
}
