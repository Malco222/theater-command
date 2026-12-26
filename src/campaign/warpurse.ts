/**
 * What a war, or the end of one, does to a country's money, in plain words. (The campaign playtest of 24 December 2026,
 * third round, finds 3 and 9: the question asked before a declaration was silent on the oil sales it ends and on the
 * factories it sets to work, 1,513 a month down to 996 for Romania, 606 up to 1,079 for Italy; and when France fell Italy
 * went from 1,310 to 780 a month and the month's summary never said why.) It reads the ledger's own terms (economy.ts) and
 * changes nothing. Money is given as the screens give it.
 */
import { heldOf, rowsOf, sells, takersOf, yours, type BargainRow } from './bargains';
import { BUDGET, PRODUCTION, ledger } from './economy';
import { footShare } from './footing';
import { theName } from './game';
import type { Game } from './types';
import { peaceFooting, warFooting } from './world';

/** The ledger's lines that grow and shrink with the share of industry on war work; the rest pay the same in peace and war. */
const WORKED = new Set(['capital', 'factories', 'occupied', 'homeland', 'land', 'ports', 'oil', 'prizes']);
const shown = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const listed = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
/** A share of industry, for the end of "goes from ... to ...". */
const share = (x: number): string => (Math.abs(x - 0.5) < 0.005 ? 'half speed' : x >= 1 ? 'full war work' : `${Math.round(x * 100)} in 100`);

const atPeaceShare = (g: Game, nat: string): number => footShare(g, nat, peaceFooting(g, nat) ?? PRODUCTION.peaceIncome);

/** What a month brings more (or less) with this share of industry on war work in place of the share the month is counted with. */
function moreAt(g: Game, nat: string, now: number, then: number): number {
  const L = ledger(g, nat);
  let worked = 0, rest = 0;
  for (const l of L.income) if (WORKED.has(l.key)) worked += l.amount; else rest += l.amount;
  const month = worked * now + rest;
  return month > 0 ? worked * (then - now) * (L.gross / month) : 0;
}

/** The goods a country sells this month, each with what it brings: every contract ends the month it goes to war. */
export function salesNow(g: Game, nat: string): { row: BargainRow; pays: number }[] {
  if (!sells(g, nat)) return [];
  return rowsOf(g).filter((row) => row.seller === nat).map((row) => ({ row, pays: takersOf(heldOf(g, row.id)).reduce((n, t) => n + t.price * t.share * t.part, 0) })).filter((x) => x.pays > 0);
}

/** What his first war does to his money, for the question asked before he declares it: nothing where he is at war already. */
export function warPurse(g: Game, nat: string, on: string): string[] {
  const n = g.nations[nat], out: string[] = [];
  if (!n || g.flags.open !== 1) return out;
  // Goods he buys from the very country: it sells nothing to anybody once it is at war.
  const bought = rowsOf(g).filter((row) => row.seller === on && takersOf(heldOf(g, row.id)).some((t) => t.nat === nat)).map((row) => row.name);
  if (bought.length) out.push(`You lose the goods it sells you: ${listed(bought)}.`);
  if (n.atWar.length) return out;
  const sales = salesNow(g, nat);
  if (sales.length) {
    out.push(`Your sales end. A country at war has no buyers: ${listed(sales.map((x) => yours(x.row)))} ${sales.length > 1 ? 'bring' : 'brings'} you ${shown(sales.reduce((s, x) => s + x.pays, 0))} a month today, and nothing from the day you declare.`);
  }
  const now = atPeaceShare(g, nat), full = warFooting(g, nat);
  if (now < 1) {
    // (America's industry, and any other's that climbs, begins its climb where peace left it.)
    if (full !== null && full < 1) out.push(`Your industry begins its climb from ${share(now)} to full war work, a step each month.`);
    else out.push(`Your industry goes from ${share(now)} to full war work, about ${shown(moreAt(g, nat, now, 1))} a month more.`);
  }
  return out;
}

/** The line AT HOME in the month his last war has ended, or his first begun: `was`, whether he was at war as the month before opened. '' where neither. */
export function turnedLine(g: Game, nat: string, was: boolean): string {
  const n = g.nations[nat], is = !!n && n.atWar.length > 0;
  if (!n?.alive || g.flags.open !== 1 || is === was) return '';
  if (is) {
    const now = footShare(g, nat, warFooting(g, nat) ?? 1), old = peaceFooting(g, nat) ?? PRODUCTION.peaceIncome;
    if (now <= old) return '';
    return now < 1 ? `You are at war: your industry climbs to full war work, ${share(now)} so far.`
      : `You are at war: your industry goes from ${share(old)} to full war work, about ${shown(-moreAt(g, nat, now, old))} a month more.`;
  }
  const now = atPeaceShare(g, nat), old = Math.min(1, warFooting(g, nat) ?? 1);
  if (now >= old) return '';
  return `You are at peace: your industry goes back to ${share(now)}, about ${shown(moreAt(g, nat, now, old))} a month less.`;
}

/** Who stands by a country he would attack, for the head of the same question: see guarantees.ts. */
export function helpersSaid(g: Game, who: string[], tie: string): string {
  const names = who.map((id) => theName(g.nations[id])), one = names.length === 1;
  const said = listed(names);
  return `${said.charAt(0).toUpperCase()}${said.slice(1)} ${one ? 'declares' : 'declare'} war on you the same month: ${one ? 'it is' : 'each is'} ${tie}.`;
}

/**
 * What a peace does to his money, for PEACE TALKS before he signs. (The Pacific playtest played by hand as America,
 * August 1945: 9,833 a month before ACCEPT and 2,829 the instant after, and neither the offer nor the button had said
 * so; the month's summary says it a month later, turnedLine.) `ends`: the countries his war with would end. '' unless
 * those are all the wars he has and his industry then goes back to a lower share. Reads the ledger and changes nothing.
 */
export function peacePurse(g: Game, nat: string, ends: string[]): string {
  const n = g.nations[nat];
  if (!n?.alive || g.flags.open !== 1 || !n.atWar.length || n.atWar.some((y) => !ends.includes(y))) return '';
  const full = warFooting(g, nat), now = footShare(g, nat, full ?? 1), then = atPeaceShare(g, nat);
  if (then >= now) return '';
  // (America's industry, and any other's that climbs: a new war begins its climb where the peace leaves it.)
  return `It would end your last war: your industry goes back to ${share(then)}, about ${shown(-moreAt(g, nat, now, then))} a month less.${full !== null ? ' A new war climbs back from there a step each month.' : ''}`;
}
