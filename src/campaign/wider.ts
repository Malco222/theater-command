// A wider call-up (release 2; built switched off on 22 December 2026). Brian's rule for the whole game: it is about
// the units, and you build and attack with no historical handcuffs.
//
// The reserve of men (manpower.ts) opens at a size taken from the army a country really had and never refills past it.
// That holds a great power to what it could bear, but it told a player's Manchukuo, with 50 million people and a full
// treasury, that the men for one new division were fifty months away, and Mongolia five hundred.
//
// So the player of a smaller country may call up more of his people than the yearly classes bring. The men join the
// reserve at once. What it costs is what it cost then: political capital to ask it, and the work those men did, a
// share of the month's income by the share of the people called, which others take over bit by bit. How far it goes is
// settled by how many people the country has and how much of it he still holds.
//
// The player's own country only: the computer's countries raise what they raised. Both maps. Everything is in
// data/campaign/wider.json. Flags, so it is saved with the campaign:
//   wider        the switch
//   wide:<nat>   men called so far, all told
//   widet:<nat>  the month of the last call
//   widew:<nat>  men missed from their work as that month closed (what is missed since is reckoned from the two)
//   widek:<nat>  1 while his ministers call again by themselves (keepWider)
// With the switch off no order is offered. The price of men already called is still paid: they are still away.

import data from '../../data/campaign/wider.json';
import { turnToDate } from '../core/ticket';
import { headline } from './game';
import { homeShare, levyMen, menLeft, menLevel, menPer, menRules, menWords } from './manpower';
import { MEN_PER_DIV, type Game } from './types';

interface Rules {
  share: number; most: number; gap: number; all: number;
  capital: { war: number; peace: number };
  work: number; back: number;
  people: Record<string, number>;
  says: { on: string; off: string };
}
export const WIDER = data as unknown as Rules;

/** The switch as set (the options row). */
export const widerSet = (g: Game): boolean => g.flags.wider === 1;
/** Switches it on or off in a campaign under way. */
export function setWider(g: Game, on: boolean): boolean {
  if (on) g.flags.wider = 1;
  else delete g.flags.wider;
  return widerSet(g);
}

/** The country's people, or 0 for one that has no row: a great power. */
const peopleOf = (nat: string): number => (WIDER.people[nat] ?? 0) * 1e6;

/** True where the player may be offered it: the switch on, the reserve counted, and a country with a row. */
export const widerOn = (g: Game): boolean => widerSet(g) && menRules(g) && !!g.human && peopleOf(g.human) > 0;

/** Men missed from their work today: those of the last calls, less the jobs others have taken over since. */
function missed(g: Game, nat: string): number {
  const then = g.flags[`widew:${nat}`];
  return then === undefined ? 0 : then * WIDER.back ** Math.max(0, g.turn - (g.flags[`widet:${nat}`] ?? g.turn));
}

/** What is left of a month's income with those men away: 1 for a country that has called nobody. */
export function widerMul(g: Game, nat: string): number {
  const away = missed(g, nat), people = away > 0 ? peopleOf(nat) : 0;
  return people > 0 ? Math.max(0, 1 - (WIDER.work * away) / people) : 1;
}

export interface WiderView {
  /** Men this call would bring, and what they are of the country's people, in a hundred. */
  men: number;
  /** The political capital it takes. */
  cost: number;
  /** What it takes from the month's income, in a hundred, on top of what earlier calls still take. */
  loses: number;
  /** Men called so far, and the most such calls can bring in all. */
  called: number;
  all: number;
  /** Why it cannot be done today, or null. `wants`: what alone is wanting, the months since the last call or the political capital; null where it can be done, or cannot be mended by waiting. */
  why: string | null;
  wants: 'months' | 'capital' | null;
}

/** What a wider call-up would bring and cost the player today; null where it is not offered. */
export function widerView(g: Game): WiderView | null {
  if (!widerOn(g)) return null;
  const nat = g.human!, n = g.nations[nat], people = peopleOf(nat);
  const called = g.flags[`wide:${nat}`] ?? 0, all = people * WIDER.all, last = g.flags[`widet:${nat}`];
  const home = homeShare(g, nat);
  const men = Math.floor(Math.max(0, Math.min(people * WIDER.share * home, WIDER.most * menPer(nat), all - called)) / 100) * 100;
  const cost = n?.atWar.length ? WIDER.capital.war : WIDER.capital.peace;
  const next = last === undefined ? 0 : last + WIDER.gap;
  let why: string | null = null, wants: WiderView['wants'] = null;
  if (!n?.alive) why = 'There is no government left to call anyone up.';
  else if (all - called < 1000) why = 'You have called up as many of your people as the country can spare.';
  else if (men < 1000) why = 'Too little of your homeland is in your hands to call anyone up from it.';
  else if (g.turn < next) { why = `The last call is still being gathered in. The next can go out in ${turnToDate(next).label}.`; wants = 'months'; }
  else if (n.pc < cost) { why = `It takes ${cost} political capital and you hold ${Math.floor(n.pc)}.`; wants = 'capital'; }
  return { men, cost, loses: (100 * WIDER.work * men) / people, called, all, why, wants };
}

/** Calls them up: the men join the reserve now, the political capital is spent, and their work is missed from this month on. Returns the men, or 0. */
export function callWider(g: Game): number {
  const v = widerView(g);
  if (!v || v.why) return 0;
  const nat = g.human!, away = missed(g, nat);
  g.nations[nat].pc -= v.cost;
  levyMen(g, nat, v.men / menPer(nat));
  g.flags[`wide:${nat}`] = v.called + v.men;
  g.flags[`widew:${nat}`] = away + v.men;
  g.flags[`widet:${nat}`] = g.turn;
  headline(g, 'info', `The call-up is widened: ${menWords(v.men)} men leave their work and join the reserve.`, nat);
  return v.men;
}

/**
 * (The campaign playtest of 25 December 2026, small countries' whole wars.) The same order given again every three
 * months, nineteen times in one war of the Netherlands, each time by two presses on a page of its own. So he may give it
 * once: his ministers then call again as each month opens, whenever a call can go out, while the reserve is short or
 * spent (manpower.ts menLevel) and he holds twice the political capital it takes, so that they never spend his last. It
 * ends when he takes it back, or when the country can spare nobody more.
 */
export const widerKept = (g: Game): boolean => widerOn(g) && g.flags[`widek:${g.human}`] === 1;
/** Gives that order or takes it back. */
export function keepWider(g: Game, on: boolean): boolean {
  if (on && widerOn(g)) g.flags[`widek:${g.human}`] = 1;
  else delete g.flags[`widek:${g.human}`];
  return widerKept(g);
}
/** What his ministers do by that order as his month opens: the men who came, or 0. */
export function widerMonth(g: Game): number {
  const v = widerKept(g) ? widerView(g) : null, nat = g.human!;
  if (!v) return 0;
  if (v.all - v.called < 1000) {
    keepWider(g, false);
    headline(g, 'info', 'The country can spare nobody more: your ministers call up no more of your people.', nat);
    return 0;
  }
  const came = v.why || menLevel(g, nat) < 2 || g.nations[nat].pc < 2 * v.cost ? 0 : callWider(g);
  // (The campaign playtest of 25 December 2026, find 34.) The month's news of a reserve running low was written before
  // they came: it says so, or it names fewer men than the page of the reserve does.
  if (came > 0) {
    const said = g.headlines.filter((h) => h.turn >= g.turn - 1 && /^The reserve of men is (thinning|running short|spent)/.test(h.text)).pop();
    if (said) said.text += ` Since then your ministers have called up ${menWords(came)} more, as you told them to: the reserve holds ${menWords(menLeft(g, nat) * MEN_PER_DIV)} now.`;
  }
  return came;
}

/** A hundredth part in words for the page: "0.2", "3", never "0". */
const part = (x: number): string => (x >= 1 ? String(Math.round(x)) : Math.max(0.1, Math.round(x * 10) / 10).toFixed(1));

/** The order in sentences, for the page of the reserve: what it brings and costs, and how far it has gone. */
export function widerWords(v: WiderView): { brings: string; costs: string; gone: string | null } {
  return {
    brings: `Call up more of your people than the yearly classes bring: ${menWords(v.men)} men join the reserve at once.`,
    costs: `It takes ${v.cost} political capital, and their work is missed: about ${part(v.loses)}% of your income at first, less each month as others take their jobs.`,
    gone: v.called > 0 ? `Called up this way so far: ${menWords(v.called)} men. The country can spare ${menWords(v.all)} in all.` : null,
  };
}

/** What a refusal for want of men adds where a wider call-up could mend it: the refusal as it stood everywhere else. */
export function widerHint(g: Game, nat: string, why: string | null): string | null {
  if (!why || nat !== g.human || !widerOn(g) || !/^(There are not enough men in the reserve|The reserve (of men cannot fill|is \S+ m[ae]n short))/.test(why)) return why;
  const v = widerView(g);
  if (!v || (v.why && !v.wants)) return why;
  return `${why} To call up more of your people, click MEN at the top of the screen.${v.why ? ` ${v.why}` : ''}`;
}
