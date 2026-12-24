// The border watch (release 2; Brian, 8 December 2026 23:03Z, "do all 3": "a neutral country pays each month to guard
// its border, which makes it harder for an angry great power to invade"). The numbers and the rule's words are in
// data/campaign/smallpowers.json 'watch'.
//
// A country at peace outside both alliances, and not a great power, may man its frontier for a share of its income a
// month. While it does, a declaration of war on it is no surprise (diplomacy.ts wouldSurprise: the attacker's surprise
// does not apply, as it does not to a country whose codebreakers read its signals), and a claim on its ground needs
// twice the odds and never finds it held by a handful of troops (claims.ts moment, feedMoment). No new coin: the
// surprise, the odds of a claim and the treasury are the game's own. The same rule for every seat: the player keeps
// or stands down his own watch; a computer-run country keeps one while a claim on it can be pressed or a great power's
// patience with it is half gone, and its month's money covers it.
//
// The whole of it is switched by the flag 'borderwatch' (the Options row 'Border watch'). Off, no watch is read and
// none is paid for.

import data from '../../data/campaign/smallpowers.json';
import { bloc, headline, warning } from './game';
import { majorsOf } from './diplomacy';
import { budgeted, income } from './economy';
import { BARGAINS, bargainRules } from './bargains';
import type { Game } from './types';

export const WATCH = (data as unknown as { watch: { share: number; odds: number } }).watch;

/** The switch 'Border watch', as set (any month of a grand campaign). */
export const watchOn = (g: Game): boolean => g.flags.open === 1 && g.flags.borderwatch === 1;

/** The Options switch. Off, every watch is put away unread (and unpaid); on again, none stands until it is kept anew. */
export function setWatch(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.borderwatch = on ? 1 : 0;
  if (!on) for (const k of Object.keys(g.flags)) if (k.startsWith('watch:')) delete g.flags[k];
  return watchOn(g);
}

/** Why a country cannot keep a watch now, or null when it can: alive, at peace, outside both alliances, not a great power. */
export function whyNoWatch(g: Game, nat: string): string | null {
  const n = g.nations[nat];
  if (!watchOn(g) || !budgeted(g)) return 'The border watch is switched off in Options.';
  if (!n || !n.alive || n.dormant || n.capital < 0) return 'There is no country to keep it.';
  if (majorsOf(g).includes(nat)) return 'A great power has its whole army for that: the watch is for the smaller countries.';
  if (n.atWar.length) return 'At war, the whole army is on watch already.';
  const b = bloc(n);
  if (b !== null && b !== 'league') return 'A country in an alliance leans on its allies: the watch is for those outside both.';
  return null;
}

/** True while this country keeps a watch on its frontier. */
export const keepsWatch = (g: Game, nat: string): boolean => watchOn(g) && g.flags[`watch:${nat}`] === 1 && whyNoWatch(g, nat) === null;

/** What the watch costs a country a month, in production points: a share of its income. */
export const watchCost = (g: Game, nat: string): number => Math.round(WATCH.share * Math.max(0, income(g, nat)) * 100) / 100;

/** What the watch draws from a country's treasury this month (economy.ts, its books' line 'The border watch'). */
export const watchBill = (g: Game, nat: string): number => (keepsWatch(g, nat) ? watchCost(g, nat) : 0);

/** The odds a claim on this country's ground needs, as a multiple of the odds claims.ts asks of any claim. */
export const watchOdds = (g: Game, nat: string): number => (keepsWatch(g, nat) ? WATCH.odds : 1);

/** The player keeps a watch, or stands it down. Returns why not, or null. */
export function orderWatch(g: Game, nat: string, on: boolean): string | null {
  if (on) {
    const why = whyNoWatch(g, nat);
    if (why) return why;
    if (g.flags[`watch:${nat}`] === 1) return 'The watch is kept already.';
    g.flags[`watch:${nat}`] = 1;
    return null;
  }
  if (g.flags[`watch:${nat}`] !== 1) return 'No watch is kept.';
  delete g.flags[`watch:${nat}`];
  return null;
}

/**
 * Why a computer-run country wants a watch now, or null: a claim on its ground can be pressed (claims.ts readable,
 * passed in to keep this file free of the claims), or a great power's patience with it is half gone (bargains.ts).
 */
function wantsWatch(g: Game, nat: string, claimed: Set<string>): boolean {
  if (claimed.has(nat)) return true;
  if (!bargainRules(g)) return false;
  return Object.entries(g.bargains!.patience).some(([k, v]) => k.endsWith(`:${nat}`) && v <= BARGAINS.patience.half);
}

/**
 * The month's watches (turn.ts, as the month opens, after the bargains and before the claims): a watch stands down
 * where its country can no longer keep it or its treasury is in debt; a computer-run country takes one up or stands
 * it down by its own reasons. `claimed` holds the countries a claim can be pressed on this month.
 */
export function watchMonth(g: Game, claimed: Set<string> = new Set()): void {
  if (!watchOn(g)) return;
  for (const nat of Object.keys(g.nations).sort()) {
    const n = g.nations[nat], kept = g.flags[`watch:${nat}`] === 1;
    const why = whyNoWatch(g, nat);
    if (kept && why !== null) {
      delete g.flags[`watch:${nat}`];
      if (nat === g.human && n.alive) headline(g, 'info', n.atWar.length ? 'The border watch stands down: the country is at war, and the whole army with it.' : 'The border watch stands down.', nat, n.capital);
      continue;
    }
    if (kept && n.pp < 0) {
      delete g.flags[`watch:${nat}`];
      if (nat === g.human) warning(g, 'The border watch stands down', 'The treasury is in debt and cannot pay the men on the frontier: the watch stands down. Keep it again once the treasury allows.', nat, n.capital);
      continue;
    }
    if (nat === g.human || why !== null) continue;
    // A computer-run country: keeps a watch while it has reason to and its month's money covers the cost.
    const want = wantsWatch(g, nat, claimed) && n.pp >= watchCost(g, nat) && income(g, nat) > 0;
    if (want && !kept) {
      g.flags[`watch:${nat}`] = 1;
      // (known by its words in newsfold.ts, which makes one line of three or more in a month)
      if (g.human && g.nations[g.human]?.alive) headline(g, 'event', `${n.name} mans its frontier: a watch is kept on every road in.`, nat, n.capital);
    } else if (!want && kept) delete g.flags[`watch:${nat}`];
  }
}
