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

import { bargainRules, bidScore, chooseBuyer, heldOf, rowsOf, sells, splitBids, standing, yours, SPLIT, type BargainRow } from './bargains';
import { byHand, depthRules } from './depth';
import { BUDGET } from './economy';
import { theName } from './game';
import type { Game } from './types';

/** Whether his ministers answer the bids for these goods of his, if he does not. */
export const staffSells = (g: Game, row?: BargainRow): boolean => g.flags.open === 1 && g.flags['spend:on'] === 1 && !!g.human && depthRules(g) && bargainRules(g)
  && sells(g, g.human) && !byHand(g, g.human, 'towns') && (!row || (row.seller === g.human && !row.gives.base));

const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');

/** The desk's sales of the month, as phrases for its one line of news: "sold your Romanian oil for a year, half to Germany and half to Britain, for 620 a month". */
export function sellGoods(g: Game, nat: string): string[] {
  const did: string[] = [];
  if (nat !== g.human || !staffSells(g)) return did;
  for (const row of rowsOf(g)) {
    if (!staffSells(g, row)) continue;
    const round = heldOf(g, row.id)?.round;
    if (!round || g.turn - round.opened < 1) continue;
    const bids = standing(g, row, round.bids), two = splitBids(g, row, bids), what = yours(row);
    if (two && chooseBuyer(g, nat, row.id, 'split') === null) {
      const [a, b] = bids[two.axis] >= bids[two.allies] ? [two.axis, two.allies] : [two.allies, two.axis];
      did.push(`sold ${what} for a year, half to ${theName(g.nations[a])} and half to ${theName(g.nations[b])}, for ${money((bids[a] + bids[b]) * SPLIT.part)} a month`);
      continue;
    }
    const best = Object.keys(bids).sort((x, y) => bidScore(g, row, y, bids[y]) - bidScore(g, row, x, bids[x]) || (x < y ? -1 : 1))[0];
    if (best && chooseBuyer(g, nat, row.id, best) === null) did.push(`sold ${what} to ${theName(g.nations[best])} for a year, for ${money(bids[best])} a month`);
  }
  return did;
}
