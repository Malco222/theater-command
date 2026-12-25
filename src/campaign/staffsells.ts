// The desk "Towns and trade" sells (release 2; the campaign playtest of 24 December 2026, on round five, find 4: Romania's
// oil contracts ended in September 1940, the bids stood thirteen months at 750 a month, and the ministers who held
// "Towns and trade" let them stand; three years on she earned 930 a month against 1,940 with every bid taken by hand).
//
// Under the rule of a staff that spends (staffspends.ts, its switch 'staffspendsrule'), and only for the player's own
// desk: bids for goods of his that he has left standing for a month are answered by his ministers. They sell half to
// each side of the war where a bid stands from both and a sale can be split, so that no great power loses patience with
// him; otherwise to the bidder a computer's seller would judge the best (bargains.ts bidScore: the price first, and who
// stands at the border). The use of a harbour or an airfield is a matter of friends, not of money, and stays with him.
// He has the month the bids come in to choose for himself, or to sell to nobody.
// (The replay of the same day, find 2: only the Axis had bid for Romania's oil, his ministers sold it to Germany, and two
// months later half of Britain's patience was gone, unasked.) Which great powers lose patience over the sale is said
// with it, and before it, on the row that gives him the month to choose.

import { bargainRules, bidScore, chooseBuyer, heldOf, rowsOf, sells, splitBids, standing, yours, SPLIT, type BargainRow } from './bargains';
import { byHand, depthRules } from './depth';
import { BUDGET } from './economy';
import { majorsOf } from './diplomacy';
import { atWar, theName } from './game';
import type { Game } from './types';

/** Whether his ministers answer the bids for these goods of his, if he does not. */
export const staffSells = (g: Game, row?: BargainRow): boolean => g.flags.open === 1 && g.flags['spend:on'] === 1 && !!g.human && depthRules(g) && bargainRules(g)
  && sells(g, g.human) && !byHand(g, g.human, 'towns') && (!row || (row.seller === g.human && !row.gives.base));

const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');

/** What a sale to this country costs him abroad: the great powers at war with it, whose patience falls each month the goods arrive. */
export const angers = (g: Game, nat: string): string[] => majorsOf(g).filter((p) => p !== g.human && p !== nat && g.nations[p]?.alive && !g.nations[p].dormant && atWar(g, p, nat) && !atWar(g, p, g.human!)).map((p) => theName(g.nations[p]));

/** Whom his ministers would sell to among the bids that stand, the choice they would rather make first: both sides, half to each, or one country. */
function choicesOf(g: Game, row: BargainRow, bids: Record<string, number>): { to: string[]; half: boolean }[] {
  const two = splitBids(g, row, bids), best = Object.keys(bids).sort((x, y) => bidScore(g, row, y, bids[y]) - bidScore(g, row, x, bids[x]) || (x < y ? -1 : 1))[0];
  return [...(two ? [{ to: bids[two.axis] >= bids[two.allies] ? [two.axis, two.allies] : [two.allies, two.axis], half: true }] : []), ...(best ? [{ to: [best], half: false }] : [])];
}

const listAnd = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
/** "your Romanian oil", for the oil that was Italy's too: the contract's old buyer is no part of the goods' name in a sale to another. */
const goodsOf = (row: BargainRow): string => yours(row).replace(/ for [A-Z][a-z]+$/, '');

/** What his ministers' sale of these goods would cost him abroad, before they make it: "Sold to Germany, your Romanian oil will cost you the patience of the United Kingdom, month by month." '' for a sale that angers nobody. */
export function saleCosts(g: Game, rows: BargainRow[]): string {
  const said = new Set<string>();
  for (const row of rows) {
    const h = heldOf(g, row.id), pick = h?.round ? choicesOf(g, row, standing(g, row, h.round.bids))[0] : null;
    const foes = pick && !pick.half ? angers(g, pick.to[0]) : [];
    if (foes.length) said.add(` Sold to ${theName(g.nations[pick!.to[0]])}, ${goodsOf(row)} will cost you the patience of ${listAnd(foes)}, month by month.`);
  }
  return [...said].join('');
}

/** The desk's sales of the month, as phrases for its one line of news: "sold your Romanian oil for a year, half to Germany and half to Britain, for 620 a month". Two contracts for the same goods that go to the same buyer are one sale. */
export function sellGoods(g: Game, nat: string): string[] {
  if (nat !== g.human || !staffSells(g)) return [];
  const sold = new Map<string, { what: string; to: string[]; half: boolean; pp: number }>();
  for (const row of rowsOf(g)) {
    if (!staffSells(g, row)) continue;
    const round = heldOf(g, row.id)?.round;
    if (!round || g.turn - round.opened < 1) continue;
    const bids = standing(g, row, round.bids), pick = choicesOf(g, row, bids).find((x) => chooseBuyer(g, nat, row.id, x.half ? 'split' : x.to[0]) === null);
    if (!pick) continue;
    const what = goodsOf(row), key = [what, ...pick.to].join('|'), one = sold.get(key) ?? { what, ...pick, pp: 0 };
    one.pp += pick.half ? (bids[pick.to[0]] + bids[pick.to[1]]) * SPLIT.part : bids[pick.to[0]];
    sold.set(key, one);
  }
  return [...sold.values()].map((x) => {
    const [a, b] = x.to.map((to) => theName(g.nations[to])), foes = x.half ? [] : angers(g, x.to[0]);
    return x.half ? `sold ${x.what} for a year, half to ${a} and half to ${b}, for ${money(x.pp)} a month`
      : `sold ${x.what} to ${a} for a year, for ${money(x.pp)} a month${foes.length ? ` (${listAnd(foes)} ${foes.length === 1 ? 'loses' : 'lose'} patience with you for it)` : ''}`;
  });
}
