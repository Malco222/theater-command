// Campaign goals: what winning means for the nation a person plays. Each nation has a short campaign and a
// long one, written as data in data/campaign/goals.json. Goals judge the war and never change it: nothing here
// is read by a computer nation, and a war with nobody at the controls has no goals at all.
//
// What has been decided is kept in g.flags as goal:short and goal:long (1 won, 2 lost, 3 not in play), so it is
// saved with the campaign.
//
// (Release 2; Brian's pick of 22 December 2026, "Write goals for all 21", on the campaign playtest's find that 44 of the
// 51 seats on his map had nothing to win.) Every other country that can be led has goals too: three each for the 24
// middle-sized ones and Luxembourg, and one shared set for the 19 smallest ('shared' in the data, with {Name} and
// {Capital} filled in and its numbers counted from what the country has on the day its seat is taken). Their third
// goal is the bold campaign, goal:bold: an offer to a player who starts something, never a duty. They ask for things
// the seven great powers' goals never needed: a city under the country's own flag ('own'), every province it began
// with ('all'), divisions in the field ('div'), a league with a named neighbour ('league'), not standing alone
// ('pact'), and a trade contract with a buyer ('trade'). The numbers are the playtest's, from wars it played, not
// history's; see /mnt/project-files/playtest/campaign-dec22/goals-draft.md.
import data from '../../data/campaign/goals.json';
import { allied, bloc, headline, theName } from './game';
import { bargainRules, heldOf, rowById } from './bargains';
import type { Game, Region } from './types';
import { noScript } from './noscript';
import { sandGoal } from './sandgoals';

export interface Goal {
  title: string;
  text: string;
  /** Cities that must be in the nation's own hands or an ally's. */
  hold?: string[];
  /** Nations that must have capitulated. */
  beaten?: string[];
  /** An army of the nation's own on the ground: a field corps on the mainland of one of these countries. */
  ashore?: { in: string[]; label: string };
  /** The last month in which the goal can be reached. */
  by?: number;
  /** A goal of endurance: decided when the month after this one opens. */
  until?: number;
  /**
   * An endurance goal against one enemy: its clock is history's war with that enemy, begun in month `from`. A war that
   * comes later moves the day it is decided by as many months, and with no war yet nothing is decided (the third
   * playtester's finding 5 on 84.3.1: "Not one step back" was won at peace when Germany came in 1943).
   */
  war?: { with: string; from: number };
  /**
   * An endurance goal whose ground only this enemy could take back: once he is beaten it is won the month it holds. (The
   * second playtest of late wars, 26 December 2026: "A second front" was won in December 1944, 17 months after Germany
   * had fallen to the army that landed, and a month after the whole war was.)
   */
  over?: string;
  /** A goal of holding out: the nation is still in the war after this many weeks of it, four to a month. */
  outlast?: number;
  /** Cities that must be under the nation's own flag: one an ally keeps for it does not count. */
  own?: string[];
  /** Every province the nation had on the day its seat was taken is under its own flag. */
  all?: boolean;
  /** Divisions in its field corps, forts not counted. */
  div?: number;
  /** Provinces under its own flag, its own and any it has taken. */
  land?: number;
  /** The shared set's counts: so many divisions, or provinces, more than on the day the seat was taken. goalOf turns them into 'div' and 'land'. */
  divUp?: number;
  landUp?: number;
  /** Countries that must be members of the League beside it. */
  league?: string[];
  /** It does not stand alone: a member of the League, the Axis or the Allies. */
  pact?: boolean;
  /**
   * A trade contract of its own (bargains.ts, one of these rows) has a buyer. A term ends and the next round of bids
   * takes a month, so a year's worth of months sold by then counts as well (the playtest's note 3).
   */
  trade?: string[];
}

export type GoalKey = 'short' | 'long' | 'bold';
export type GoalState = 'open' | 'won' | 'lost' | 'out';

export const GOAL_KEYS: GoalKey[] = ['short', 'long', 'bold'];
export const GOALS = data.nations as unknown as Record<string, Partial<Record<GoalKey, Goal>>>;
/** How the screens name each goal: "the short campaign", "THE BOLD CAMPAIGN". */
export const GOAL_NAME: Record<GoalKey, string> = { short: 'short campaign', long: 'long campaign', bold: 'bold campaign' };

/**
 * The set the smallest countries share: who takes it, and each goal with {Name} and {Capital} still to fill in.
 * 'apart' gives one of them a row of its own in place of the shared one (the playtest of 22 December 2026: Estonia
 * never took two provinces in five wars, its only ways out being Leningrad and Latvia, so its bold campaign is its own).
 */
export const SHARED = (data as unknown as { shared: { nations: string[]; apart?: Record<string, Partial<Record<GoalKey, Goal>>> } & Partial<Record<GoalKey, Goal>> }).shared;

/** Months of a trade contract sold that stand for one running on the day (Goal.trade). */
export const TRADE_YEAR = 12;

/** Divisions in a nation's field corps, forts left out; those at sea on a long passage are still its army. */
export function fieldDivisions(g: Game, nat: string): number {
  let s = 0;
  for (const c of g.corps) if (c.nat === nat && !c.dead && c.kind !== 'fort') s += c.divs;
  for (const v of g.atSea ?? []) if (v.nat === nat && v.corps.kind !== 'fort') s += v.corps.divs;
  return s;
}

/** Provinces under a nation's own flag today. */
export const landOf = (g: Game, nat: string): number => g.regions.reduce((n, r) => n + (r.ctrl === nat ? 1 : 0), 0);

/** The provinces a nation began with: its own on the first day, less any already in other hands when the seat was taken. */
export const beganWith = (g: Game, nat: string): Region[] => g.regions.filter((r) => (r.first ?? r.owner) === nat && g.flags[`goal:gone:${r.id}`] !== 1);

/**
 * A nation's goal as this campaign reads it: its own row of the data, or for one of the smallest the shared row (or
 * the one the set keeps apart for it) with the country's name and capital filled in and its counts made numbers.
 */
export function goalOf(g: Game, nat: string, key: GoalKey): Goal | undefined {
  // (Anything goes has no script, noscript.ts: nobody plays there for what the real war was about.)
  if (noScript(g)) return sandGoal(g, nat, key);
  const own = GOALS[nat]?.[key];
  if (own || GOALS[nat] || !SHARED.nations.includes(nat)) return own;
  const row = SHARED.apart?.[nat]?.[key] ?? SHARED[key], n = g.nations[nat];
  if (!row || !n) return undefined;
  const cap = g.regions[n.capital]?.name ?? n.name;
  const fill = (t: string): string => t.replace(/\{Name\}/g, theName(n)).replace(/\{Capital\}/g, cap);
  const goal: Goal = { ...row, text: fill(row.text) };
  if (row.own) goal.own = row.own.map(fill);
  if (row.divUp !== undefined) goal.div = (g.flags['goal:div0'] ?? fieldDivisions(g, nat)) + row.divUp;
  if (row.landUp !== undefined) goal.land = (g.flags['goal:land0'] ?? landOf(g, nat)) + row.landUp;
  delete goal.divUp; delete goal.landUp;
  return goal;
}

/** True for a country whose goals came with release 2's set: the shared one, or rows that offer a bold campaign. */
const newSet = (nat: string): boolean => SHARED.nations.includes(nat) || !!GOALS[nat]?.bold;

const CODE: Record<number, GoalState> = { 1: 'won', 2: 'lost', 3: 'out' };

/** The last month that counts toward a goal, as the book sets it. */
export const goalEnds = (goal: Goal): number => goal.by ?? goal.until ?? (goal.outlast !== undefined ? Math.ceil(goal.outlast / 4) : 0);

/** The month a war between two nations began, either side declaring, or undefined if it has not. */
const warSince = (g: Game, a: string, b: string): number | undefined => g.flags[`war:${a}:${b}`] ?? g.flags[`war:${b}:${a}`];

/** True when the war a goal's clock runs from has come and gone: the foe has fallen, or made peace. */
const warOver = (g: Game, nat: string, goal: Goal): boolean =>
  !!goal.war && warSince(g, nat, goal.war.with) !== undefined && !g.nations[nat].atWar.includes(goal.war.with);

/** Two enemies to beat, an ocean apart: the army that was ashore against the first may be on its way to the second when he falls. */
const twoFoes = (goal: Goal): boolean => (goal.beaten?.length ?? 0) > 1;
/** True once the one enemy who could take back what a goal asks for is beaten (Goal.over). */
const foeGone = (g: Game, goal: Goal): boolean => { const x = goal.over ? g.nations[goal.over] : undefined; return !!x && !x.alive && !x.dormant; };

/**
 * The last month that counts toward a goal in this campaign: the book's, unless its clock is a war (see Goal.war) that
 * came later than history's, or has not come at all (Infinity: nothing is decided yet).
 */
export function goalEndsIn(g: Game, nat: string, goal: Goal): number {
  if (!goal.war || goal.until === undefined) return goalEnds(goal);
  const since = warSince(g, nat, goal.war.with);
  return since === undefined ? Infinity : goal.until + Math.max(0, since - goal.war.from);
}

/**
 * Weeks of war a nation has come through: every nation that moves before it has had its month when its own comes round.
 * The month it is giving orders for is not over, though: three weeks of it count, and the fourth when the next one opens.
 * (Breaking the game on purpose, 26 December 2026: Poland's first press of END THE MONTH brought "VICTORY: THROUGH
 * SEPTEMBER ... still in the war when October 1939 opens", with September's orders still to give.)
 */
function weeksThrough(g: Game, nat: string): number {
  // On the eve of war nobody has moved yet, whatever the order of play says.
  const moved = g.flags.eve !== 1 && g.phase >= g.order.indexOf(nat);
  return (g.turn - 1) * 4 + (moved ? 3 : 0);
}

/** The week of the war in which a beaten nation fell, counting four to a month. */
export function weeksLasted(g: Game, nat: string): number | null {
  const f = g.nations[nat]?.fellOn;
  return f ? (f.turn - 1) * 4 + f.week : null;
}

export function goalState(g: Game, key: GoalKey): GoalState {
  return CODE[g.flags[`goal:${key}`]] ?? 'open';
}

/** One thing a goal asks for, and whether it holds today. */
export interface GoalCheck {
  label: string;
  done: boolean;
  /** What kind of thing it is, for the screens' own words. */
  kind: 'hold' | 'own' | 'all' | 'land' | 'div' | 'league' | 'pact' | 'trade' | 'beaten' | 'ashore' | 'outlast' | 'alive';
  /** The province asked for, or the first one that is missing. */
  place?: number;
  /** The other country: the league partner, or the nation to beat. */
  who?: string;
  /** For a count: how many there are today, and how many are asked for. */
  have?: number;
  need?: number;
  /** Every province of its own that is in other hands ('all'), or the contract's name ('trade'). */
  names?: string[];
}

/** Months in which one of the trade contracts the player's goals name had a buyer, as judgeGoals has counted them. */
export const monthsSold = (g: Game): number => g.flags['goal:sold'] ?? 0;

/** True while one of these contracts, the nation's own to sell, has a buyer. */
const sells = (g: Game, nat: string, ids: string[]): boolean => ids.some((id) => rowById(g, id)?.seller === nat && !!heldOf(g, id)?.buyer);

/** The separate things a goal asks for, and whether each one holds today. */
export function goalChecks(g: Game, nat: string, goal: Goal): GoalCheck[] {
  const out: GoalCheck[] = [];
  const me = g.nations[nat];
  for (const name of goal.hold ?? []) {
    const r = g.byName[name];
    out.push({ label: name, done: !!r && allied(g, nat, r.ctrl), kind: 'hold', place: r?.id });
  }
  for (const name of goal.own ?? []) {
    const r = g.byName[name];
    out.push({ label: name, done: !!r && r.ctrl === nat, kind: 'own', place: r?.id });
  }
  if (goal.all) {
    const lost = beganWith(g, nat).filter((r) => r.ctrl !== nat);
    out.push({ label: `Every province of ${me ? theName(me) : nat}`, done: lost.length === 0, kind: 'all', place: lost[0]?.id, names: lost.map((r) => r.name) });
  }
  if (goal.land !== undefined) {
    const have = landOf(g, nat);
    out.push({ label: `${goal.land} provinces under your flag`, done: have >= goal.land, kind: 'land', have, need: goal.land });
  }
  if (goal.div !== undefined) {
    const have = fieldDivisions(g, nat);
    out.push({ label: `${goal.div} division${goal.div === 1 ? '' : 's'} under arms`, done: have >= goal.div - 1e-9, kind: 'div', have, need: goal.div });
  }
  for (const id of goal.league ?? []) {
    const n = g.nations[id];
    out.push({ label: `In one league with ${n ? theName(n) : id}`, done: !!me?.league && !!n?.league && n.alive, kind: 'league', who: id });
  }
  if (goal.pact) out.push({ label: `${me ? theName(me, true) : nat} does not stand alone`, done: !!me && bloc(me) !== null, kind: 'pact' });
  if (goal.trade?.length) {
    const row = goal.trade.map((id) => rowById(g, id)).find(Boolean);
    const name = row?.name ?? 'its goods';
    out.push({ label: `A contract for ${name}`, done: sells(g, nat, goal.trade) || monthsSold(g) >= TRADE_YEAR, kind: 'trade', have: monthsSold(g), need: TRADE_YEAR, names: [name] });
  }
  for (const id of goal.beaten ?? []) {
    const n = g.nations[id];
    out.push({ label: `${n?.name ?? id} beaten`, done: !!n && !n.alive && !n.dormant, kind: 'beaten', who: id });
  }
  if (goal.ashore) {
    const where = new Set(goal.ashore.in);
    const stands = (reg: number): boolean => { const r = g.regions[reg]; return where.has(r.owner) && !r.overseas && r.nb.length > 0; };
    out.push({ label: goal.ashore.label, done: (twoFoes(goal) && g.flags['goal:was'] === 1) || g.corps.some((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && stands(c.reg)), kind: 'ashore' });
  }
  if (goal.outlast !== undefined) {
    const fell = weeksLasted(g, nat);
    out.push({ label: `More than ${goal.outlast} weeks in the war`, done: fell !== null ? fell > goal.outlast : weeksThrough(g, nat) >= goal.outlast, kind: 'outlast' });
  }
  if (!out.length) out.push({ label: `${g.nations[nat].name} still in the war`, done: g.nations[nat].alive, kind: 'alive' });
  return out;
}

const met = (g: Game, nat: string, goal: Goal): boolean => g.nations[nat].alive && goalChecks(g, nat, goal).every((c) => c.done);

/**
 * How long a goal gives, in words for the goals panel: `end` is this campaign's last month (goalEndsIn), and `foe` the
 * name of the enemy whose war starts the clock, for a goal still waiting on it.
 */
export function goalWhen(goal: Goal, date: (turn: number) => string, end = goalEnds(goal), foe = ''): string {
  if (goal.outlast !== undefined) return `decided by how long you hold out`;
  if (goal.until !== undefined && goal.war && end === Infinity) return `decided after ${goal.until - goal.war.from + 1} months of war with ${foe || goal.war.with}`;
  return goal.until !== undefined ? `decided when ${date(end + 1)} opens` : `by the end of ${date(end)}`;
}

/**
 * A goal this war cannot offer as it stands: it asks for a trade contract while none is sold (the neutrals' war sales
 * are a switch, and the 3D game turns its switches on after the campaign has opened), or for a league where the
 * country's path is not its own to choose. It stays open, since the switch can be set in any month, and is shown as
 * not in play; one still barred on the day it would be lost goes out of play without a word.
 */
export const goalBarred = (g: Game, nat: string, goal: Goal): boolean =>
  (!!goal.trade?.length && !(bargainRules(g) && goal.trade.some((id) => rowById(g, id)?.seller === nat)))
  || (!!goal.league?.length && !(g.flags.open === 1 && goal.league.every((id) => !!g.nations[id])));

/** What the country has on the day its seat is taken: the shared set counts from it, and 'all' asks for no province already gone. */
function markStart(g: Game, nat: string): void {
  for (const k of Object.keys(g.flags)) if (k.startsWith('goal:gone:')) delete g.flags[k];
  delete g.flags['goal:was'];
  g.flags['goal:div0'] = fieldDivisions(g, nat);
  g.flags['goal:land0'] = landOf(g, nat);
  for (const r of g.regions) if ((r.first ?? r.owner) === nat && r.ctrl !== nat) g.flags[`goal:gone:${r.id}`] = 1;
  delete g.flags['goal:sold']; delete g.flags['goal:soldT'];
}

/** A goal that is not in play from month `from`: its time has gone by, or a later start hands it over already won. */
const notInPlay = (g: Game, nat: string, goal: Goal, from: number): boolean =>
  goalEndsIn(g, nat, goal) < from || (from > 1 && (goal.by !== undefined || foeGone(g, goal)) && met(g, nat, goal));

/**
 * Called once when a campaign opens in month `from`. A goal whose time has already gone by is not in play, and
 * neither is a goal that a later start hands the player already won.
 */
export function openGoals(g: Game, nat: string, from: number): void {
  // (The month the seat is taken names the campaign: an event that may end the player's country asks for it. Ruling 103.)
  g.flags.seat = from;
  markStart(g, nat);
  for (const key of GOAL_KEYS) {
    delete g.flags[`goal:${key}`];
    const goal = goalOf(g, nat, key);
    if (!goal) continue;
    if (notInPlay(g, nat, goal, from)) g.flags[`goal:${key}`] = 3;
  }
}

/**
 * A war saved before the smaller countries had goals takes them up where it stands, the first time it is opened: the
 * day counts as the day the seat was taken, and a goal whose time has gone by is not in play. A war that has them,
 * and the seven great powers' goals, are left exactly as they are.
 */
export function adoptGoals(g: Game, nat: string): void {
  if (g.flags['goal:div0'] !== undefined || !newSet(nat) || !g.nations[nat]?.alive) return;
  markStart(g, nat);
  for (const key of GOAL_KEYS) {
    const goal = goalOf(g, nat, key);
    if (!goal || g.flags[`goal:${key}`] !== undefined) continue;
    if (notInPlay(g, nat, goal, g.turn)) g.flags[`goal:${key}`] = 3;
  }
}

/** A month in which one of the contracts the player's goals name has a buyer is counted, once (Goal.trade). */
function countSold(g: Game, nat: string): void {
  if (g.flags['goal:soldT'] === g.turn || !bargainRules(g)) return;
  const ids = GOAL_KEYS.flatMap((key) => goalOf(g, nat, key)?.trade ?? []);
  if (!ids.length || !sells(g, nat, ids)) return;
  g.flags['goal:sold'] = monthsSold(g) + 1;
  g.flags['goal:soldT'] = g.turn;
}

/** (The same playtest.) Of two enemies to beat, the first is down and the army stands ashore: it has done its part there, and may sail for the other ocean. */
function standAshore(g: Game, nat: string): void {
  for (const key of GOAL_KEYS) {
    const goal = goalOf(g, nat, key), down = (id: string): boolean => { const x = g.nations[id]; return !!x && !x.alive && !x.dormant; };
    if (!goal?.ashore || !twoFoes(goal) || goalState(g, key) !== 'open' || !goal.beaten!.some(down)) continue;
    if (goalChecks(g, nat, goal).find((c) => c.kind === 'ashore')?.done) g.flags['goal:was'] = 1;
  }
}

/**
 * Looks at the player's goals and returns those decided just now. Safe to call as often as the interface likes.
 * `early`: the last month is over and the others are still at their moves, so a goal with a last month is not lost yet.
 * (The playtest of late wars, 26 December 2026: America besieged Tokyo from October 1945, Japan gave up as December was
 * played out, and the card that told of it read "VICTORY ON TWO OCEANS: THE CHANCE IS GONE".)
 */
export function judgeGoals(g: Game, nat: string, early = false): { key: GoalKey; goal: Goal; won: boolean }[] {
  const out: { key: GoalKey; goal: Goal; won: boolean }[] = [];
  countSold(g, nat);
  standAshore(g, nat);
  for (const key of GOAL_KEYS) {
    const goal = goalOf(g, nat, key);
    if (!goal || goalState(g, key) !== 'open') continue;
    const ok = met(g, nat, goal);
    let won: boolean | null = null;
    if (goal.outlast !== undefined) {
      // A nation that goes down fighting can still have held out long enough: what counts is the week it fell.
      const fell = weeksLasted(g, nat);
      if (fell !== null) won = fell > goal.outlast && (goal.hold ?? []).length === 0;
      else if (g.nations[nat].alive && weeksThrough(g, nat) >= goal.outlast) won = ok;
    }
    else if (!g.nations[nat].alive) won = false;
    // (A goal whose clock runs from a war is judged the month that war ends, if it ends first: b434.)
    // (Nor does one that asks for ground only an enemy now beaten could take back wait for its date: Goal.over.)
    else if (goal.until !== undefined) { if (g.turn > goalEndsIn(g, nat, goal) || warOver(g, nat, goal)) won = ok; else if (ok && foeGone(g, goal)) won = true; }
    // A goal that asks for an army ashore when the enemy falls is settled the day he falls: arriving afterwards is no victory.
    else if (goal.ashore && goal.beaten?.length && goal.beaten.every((id) => { const x = g.nations[id]; return !!x && !x.alive && !x.dormant; })) won = ok && g.turn <= goalEnds(goal) + 1;
    // What stands when the month after the last one opens still counts: an ally may have finished the job.
    else if (ok && g.turn <= goalEnds(goal) + 1) won = true;
    else if (g.turn > goalEnds(goal) + (early ? 1 : 0)) won = false;
    if (won === null) continue;
    // (A goal the war could not offer was never the player's to lose.)
    if (!won && goalBarred(g, nat, goal)) { g.flags[`goal:${key}`] = 3; continue; }
    g.flags[`goal:${key}`] = won ? 1 : 2;
    // (The bold campaign is an offer: one that runs out while the country still stands was not taken up, and is no defeat.)
    headline(g, 'goal', `${g.nations[nat].name}'s ${key} campaign ${won ? 'is won' : key === 'bold' && g.nations[nat].alive ? 'was not taken up' : 'is lost'}: ${goal.title}.`, nat);
    // A goal settled by a nation's fall is dated to the week it fell.
    const fell = g.nations[nat].fellOn;
    if (fell && !g.nations[nat].alive) Object.assign(g.headlines[g.headlines.length - 1], { turn: fell.turn, week: fell.week });
    // A goal won by lasting is dated to the end of the month it had to last through.
    else if (goal.outlast !== undefined) Object.assign(g.headlines[g.headlines.length - 1], { turn: Math.max(1, goalEnds(goal)), week: 4 });
    out.push({ key, goal, won });
  }
  return out;
}
