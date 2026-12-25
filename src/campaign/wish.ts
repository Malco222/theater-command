// One press to a unit he cannot build yet (release 2; Brian, 24 December 2026, 13:04Z: "I want the player to be able to
// build what they want based on how they want to attack or defend", "I want to put a big emphasis on this part of the game,
// so it's fun and easy to know what is required to build these more advanced units").
//
// The BUILD screen (raiseboard.ts) says what a unit needs and has a press for each step. Played by hand, Germany's heavy
// tanks were three visits to that screen over twelve turns and a small country's four over fifteen, each in exactly the
// right turn: the first research, the second, the order. Whoever came a turn late had them a turn later. Here he says once
// what he wants, as one orders a car: his staff begins the research, puts up the factory or the shipyard, puts the money
// by and orders the unit, each in the first turn it can be done, and he is told when it arrives.
//
// How it works. A wish is a unit of the BUILD screen he has pressed MAKE IT HAPPEN for, three at most at once. At the
// press, and then as each month of his opens (turn.ts beginHuman, before the desks of his staff), the step is taken that
// the unit's card offers as a press: the same orders, the same checks, the same prices, nothing he could not have pressed
// himself that day. The first wish has the first call on teams, money and factories. For what is still to be paid the
// staff's other desks leave the money and the men alone (staffspends.ts putBy, menBy), and only from the month it takes
// to have it there in time. More of the country's people are never called up for him: that costs political capital, and
// the choice is his (his list says when a unit waits for men).
//
// It is the player's alone: no computer country wishes for anything. Its own switch, the flag 'wish:on' (row "wishrule"):
// off, nothing of it is read or written. Its one saved field, Game.wishes, stands only while something is wished for.
//
// Nothing here is a rule of the calendar. The board itself, with the prices of smaller corps and the turns of saving, is
// made by the bridge, which keeps the player's books: it hands both in (WishHands).

import { BUDGET } from './economy';
import { FAR, type BoardRoad, type BoardUnit, type RaiseBoard } from './raiseboard';
import { harbourSite, yardLevel } from './arsenal';
import { headline } from './game';
import { monthsFor, teamsOf, techById, techOf, workOf } from './tech';
import { townName } from './towns';
import type { Build, Game } from './types';
import { turnToDate } from '../core/ticket';

/** How many units he can have his staff at work on at once. */
export const WISHES = 3;
/** One step of the road to a unit, in the war's own turns: `a` the turn it began, `b` the turn it is done. */
export interface WishStep { k: 'tech' | 'factory' | 'yard'; text: string; a: number; b: number }
/** One wish: the unit's key on the BUILD screen without its size, and its name there; the turn he pressed and the turn it was to stand by then; the steps taken; and the order for it once that is placed (`placed` the turn it was, `due` when it stands), or the turn it came. */
export interface Wish {
  key: string; name: string; since: number; due: number; steps: WishStep[];
  /** A corps' divisions on the card when he pressed: it never comes smaller for the sake of the others. */
  ask?: number;
  /** The orders placed for it that are works, by their number on the queue: taking one back ends the wish. */
  works?: number[];
  order?: number; placed?: number; city?: number; label?: string; divs?: number; came?: number;
  /** Money and men (in divisions' worth) that no desk of his staff touches this month, for its sake. */
  by?: number; men?: number;
  /** The turn the BUILD screen was first found to hold no card for it any more: a month later his staff gives it up. */
  lost?: number;
  /** The day he was last told of where it came later than promised, and the turn the list told it. */
  told?: number; late?: number;
}

export const wishOn = (g: Game): boolean => g.flags.open === 1 && g.flags['wish:on'] === 1;

/** Turns the rule on or off in a campaign under way. Off, every wish is forgotten; what was begun for one goes on. False outside the grand campaign and in a war nobody plays. */
export function setWish(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['wish:on'] = 1;
  else { delete g.flags['wish:on']; delete g.wishes; }
  return true;
}

/** What this country wishes for, the first pressed first. Only the player ever wishes for anything. */
export const wishesOf = (g: Game, nat: string | null): Wish[] => (nat && nat === g.human && wishOn(g) ? g.wishes?.[nat] ?? [] : []);
const bare = (key: string): string => key.split('@')[0];

/** A unit's name with room to say it whole: the card's "Colonial" is a corps, its "Marines" are Marines. */
export const wholeName = (u: Pick<BoardUnit, 'name' | 'own'>): string => (u.own && !/s$|cavalry$/i.test(u.name) ? `${u.name} corps` : u.name === 'Motorised' ? 'Motorised infantry' : u.name);
const PROPER = /^(Commonwealth|Guards|Marines|Ardennes|Evzones|Legion|New Zealand)/;
/** That name inside a sentence: "heavy tanks", "Marines", "Soviet tanks". */
export const saidName = (name: string): string => (PROPER.test(name) || (/ tanks$/.test(name) && !/^(Heavy|Light)/.test(name)) ? name : name.charAt(0).toLowerCase() + name.slice(1));
/** Whether that name is spoken of as "are here" and "them". */
export const manyOf = (name: string): boolean => /s( from .+)?$/i.test(name) && !/corps$/i.test(name);
export const wishFor = (g: Game, nat: string | null, key: string): Wish | undefined => wishesOf(g, nat).find((w) => w.key === bare(key) && w.came === undefined);

/** Writes the list back, leaving nothing behind where it is empty. */
function keep(g: Game, nat: string, list: Wish[]): void {
  if (list.length) (g.wishes ??= {})[nat] = list;
  else if (g.wishes) {
    delete g.wishes[nat];
    if (!Object.keys(g.wishes).length) delete g.wishes;
  }
}

/** The money his staff's other desks leave alone for his wishes, and the men, in divisions' worth. */
export const wishMoney = (g: Game, nat: string): number => wishesOf(g, nat).reduce((t, w) => t + (w.by ?? 0), 0);
export const wishMen = (g: Game, nat: string): number => wishesOf(g, nat).reduce((t, w) => t + (w.men ?? 0), 0);
/** The turns past the promised day from which the list tells him that a unit comes later, and the turns before it tells him of that unit again. */
export const LATE = 3;
/**
 * As a month opens: a unit that comes LATE turns or more after the day promised at the press, `day` as things stand, is
 * told of on his list that month; and again only when it has moved as far once more, or was back on its day in between.
 * (In a war that goes badly the day moves every month: so not twice within LATE turns either.)
 */
export function noteLate(g: Game, w: Wish, day: number): void {
  if (w.order !== undefined || w.came !== undefined || day <= w.due) { delete w.told; delete w.late; return; }
  if (day - (w.told ?? w.due) < LATE || (w.late !== undefined && g.turn - w.late < LATE)) return;
  w.told = day; w.late = g.turn;
}

// ---- The road to a unit -------------------------------------------------------------------------------

/**
 * One stretch of the road to a unit, in turns from now: research, a factory or a shipyard, a line that is busy, the men,
 * the rifles, money still to be saved when all else is there, and the building of the unit itself. What was begun
 * before now starts below 0.
 */
export interface Leg { k: 'tech' | 'factory' | 'yard' | 'line' | 'men' | 'arms' | 'money' | 'build'; text: string; from: number; to: number }
const FREED: Record<string, string> = { works: 'A factory comes free', slip: 'A slip comes free', foot: 'A town comes free' };
export interface Road { legs: Leg[]; /** The turns until it stands; FAR where nothing brings it as things are. */ ready: number }
/** What the road is worked out from: a card of the BUILD screen, or a wish. */
export interface Aim { name: string; cost: number; turns: number; where: string; road: BoardRoad; /** The turns until his staff can take a step for it: 1 once it has done this month's. */ first?: number }

const worksText = (g: Game, w: NonNullable<BoardRoad['works']>): string => {
  const r = g.regions[w.region], at = townName(r);
  return w.what === 'factory' ? (w.costs.length > 1 ? `${w.costs.length} factories in ${at}` : `Factory in ${at}`) : harbourSite(g, g.human ?? '', r) && yardLevel(g, r) < 1 ? `Harbour at ${at}` : `Shipyard at ${at}`;
};

/** The longest the last missing thing but money can take from now, one team on the research. `line`: the turns until a place that could take it is free. */
function waitOf(g: Game, a: Aim, t: number, seen: Map<string, { from: number; to: number }>, w: { ordered: number; end: number }, line: number, money: number, gain: number): number {
  const s = techOf(g, g.human!)!;
  let learn = 0;
  for (const id of a.road.tech) { const at = seen.get(id); learn += at ? Math.max(0, at.to - t) : s.done.includes(id) ? 0 : monthsFor(techById(id)!, g.turn, g); }
  const rest = a.road.works ? a.road.works.costs.slice(w.ordered).reduce((x, y) => x + y, 0) : 0;
  const put = a.road.works ? (rest > 0 ? (rest <= money ? 0 : gain > 0 ? Math.ceil((rest - money) / gain) : FAR) + a.road.works.turns : 0) : 0;
  return Math.max(learn, put, w.end - t, a.road.line - t, line, a.road.men - t, a.road.arms - t, 0);
}

/**
 * What must lie in the treasury now so that a unit is not held up for want of it: the works still to order at once, and
 * its own price by the turn everything else is there, a turn's income early.
 */
export const keptFor = (works: number, cost: number, wait: number, gain: number): number => Math.max(works, Math.min(works + cost, works + cost - Math.max(0, gain) * Math.max(0, wait - 1)));

/**
 * The road to each of these units, the first with the first call on teams, money and factories: every month from now is
 * gone through as wishStep will go through it. `money` and `gain` are the treasury and what it gains in a turn. Two
 * units that can only be built in the same factory are built there one after the other. It reads and never writes.
 */
export function roads(g: Game, nat: string, aims: Aim[], money: number, gain: number): Road[] {
  const s = techOf(g, nat), teams = teamsOf(g, nat), MOST = 100, eps = 1e-6;
  const seen = new Map<string, { from: number; to: number }>();
  const busy: number[] = []; // (the turn each team at work is free)
  if (s) for (const w of workOf(s)) { const to = Math.max(1, Math.ceil(w.left - 1e-9)); seen.set(w.id, { from: to - Math.max(to, Math.round(w.of)), to }); if (!w.spy) busy.push(to); }
  const put = aims.map((a) => ({ ordered: 0, from: -1, end: a.road.works?.left ?? 0, at: -1, there: -1, busy: -1 }));
  const free = new Map<string, number>(); // (the turn each place that builds is free again)
  for (const a of aims) for (const l of a.road.lines) free.set(l.id, l.free);
  let left = money;
  for (let t = 0; t < MOST && put.some((p, i) => p.at < 0 && !aims[i].road.stuck); t++) {
    let held = 0;
    aims.forEach((a, i) => {
      const p = put[i], W = a.road.works;
      if (p.at >= 0 || a.road.stuck || !s) return;
      const idle = t < (a.first ?? 0); // (this month's steps are taken already)
      if (!idle) for (const id of a.road.tech) {
        const x = techById(id);
        if (!x || seen.has(id) || s.done.includes(id)) continue;
        if (x.needs.some((n) => !s.done.includes(n) && !((seen.get(n)?.to ?? Infinity) <= t)) || busy.filter((b) => b > t).length >= teams) continue;
        const to = t + monthsFor(x, g.turn, g);
        seen.set(id, { from: t, to }); busy.push(to);
      }
      while (!idle && W && p.ordered < W.costs.length && left - held >= W.costs[p.ordered] - eps) {
        left -= W.costs[p.ordered++];
        if (p.from < 0) p.from = t;
        p.end = Math.max(p.end, t + W.turns);
      }
      const learned = a.road.tech.every((id) => s.done.includes(id) || (seen.get(id)?.to ?? Infinity) <= t);
      if (!idle && learned && (!W || p.ordered >= W.costs.length) && Math.max(p.end, a.road.line, a.road.men, a.road.arms) <= t) {
        const line = a.road.lines.find((l) => (free.get(l.id) ?? 0) <= t);
        if (a.road.lines.length && !line) { if (p.busy < 0) p.busy = t; }
        else {
          if (p.there < 0) p.there = t;
          if (left - held >= a.cost - eps) { left -= a.cost; p.at = t; if (line) free.set(line.id, t + a.turns); return; }
        }
      }
      held += keptFor(W ? W.costs.slice(p.ordered).reduce((x, y) => x + y, 0) : 0, a.cost, waitOf(g, a, t, seen, p, a.road.lines.length ? Math.max(0, Math.min(...a.road.lines.map((l) => free.get(l.id) ?? 0)) - t) : 0, left - held, gain), gain);
    });
    left += gain;
  }
  return aims.map((a, i) => {
    const p = put[i], legs: Leg[] = [], W = a.road.works;
    if (a.road.stuck || p.at < 0) return { legs, ready: FAR };
    for (const id of a.road.tech) { const at = seen.get(id); if (at) legs.push({ k: 'tech', text: techById(id)!.name, from: at.from, to: at.to }); }
    if (W) legs.push({ k: W.what, text: worksText(g, W), from: Math.max(0, p.from), to: p.end });
    const freed = Math.max(a.road.line, p.busy >= 0 ? p.there : 0);
    if (freed > 0) legs.push({ k: 'line', text: FREED[a.road.lines[0]?.id.split(':')[1] ?? ''] ?? 'A place comes free', from: a.road.line > 0 ? 0 : p.busy, to: freed });
    if (a.road.men > 0) legs.push({ k: 'men', text: 'Men come of age', from: 0, to: a.road.men });
    if (a.road.arms > 0) legs.push({ k: 'arms', text: 'Rifles come in', from: 0, to: a.road.arms });
    if (p.at > p.there) legs.push({ k: 'money', text: 'Saving up', from: p.there, to: p.at });
    legs.push({ k: 'build', text: a.where ? `Built in ${a.where}` : 'Built', from: p.at, to: p.at + a.turns });
    return { legs, ready: p.at + a.turns };
  });
}

/** One row of the road as it is drawn, in the war's own turns: from the opening of `a` to the opening of `b`. */
export interface Row { k: Leg['k']; text: string; a: number; b: number }
/** The whole road of a wish, or of a unit nobody has pressed yet: the steps behind it and the ones to come, in the order they begin. */
export function roadRows(g: Game, w: Wish | null, road: Road | null): Row[] {
  const rows: Row[] = [];
  for (const x of w?.steps ?? []) rows.push({ k: x.k, text: x.text, a: x.a, b: x.b });
  for (const x of road?.legs ?? []) {
    const a = g.turn + x.from, b = g.turn + x.to, was = rows.find((r) => r.k === x.k && r.text === x.text);
    if (was) { was.a = Math.min(was.a, a); was.b = Math.max(was.b, b); } else rows.push({ k: x.k, text: x.text, a, b });
  }
  if (w?.order !== undefined) rows.push({ k: 'build', text: g.regions[w.city ?? -1] ? `Built in ${townName(g.regions[w.city!])}` : 'Built', a: w.placed ?? g.turn, b: w.due });
  const last = (r: Row): number => (r.k === 'build' ? 1 : 0);
  return rows.sort((x, y) => last(x) - last(y) || x.a - y.a || x.b - y.b);
}

// ---- The staff's step ---------------------------------------------------------------------------------

/** What the bridge hands in: the BUILD screen as it stands, the turn's gain, and the orders, each the player's own press. */
export interface WishHands {
  board(): RaiseBoard | null;
  gain(): number;
  research(id: string): boolean;
  works(what: 'factory' | 'yard', region: number): Build | null;
  /** `within`: what may be spent on it so that the others he asked for keep their days. A corps for which that is too little comes smaller, though no smaller than the `ask` divisions he was promised. */
  order(u: BoardUnit, within: number, ask: number): Build | null;
  /** The unit inside a sentence, by its key: "a tank corps", "destroyers". */
  words(key: string): string;
  /** The card that takes the place of a unit no longer on the BUILD screen, and the turn it would stand: tanks of his own for tanks bought abroad. Null where nothing does. */
  instead(w: Wish): { u: BoardUnit; due: number } | null;
}
/** The bridge lays its month here as it loads: beginHuman (turn.ts) runs it before the desks of the player's staff. Nothing stands here in the browser's rules, and in a war nobody plays. */
export const WISH_MONTH: { run: ((g: Game) => void) | null } = { run: null };
export function wishMonth(g: Game): void { if (g.human && (g.wishes?.[g.human]?.length ?? 0) > 0 && wishOn(g)) WISH_MONTH.run?.(g); }

const label = (g: Game, turn: number): string => turnToDate(turn).label;
const cash = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');

/** Why this unit cannot be wished for, or null. `u` is its card. */
export function whyNoWish(g: Game, nat: string, u: BoardUnit): string | null {
  if (!wishOn(g) || nat !== g.human) return 'It cannot be ordered ahead.';
  if (u.state === 'ready') return 'You can order it now.';
  if (wishFor(g, nat, u.key)) return 'Your staff is at work on it already.';
  if (u.road.stuck) return u.why ?? 'Nothing your staff can do brings it now.';
  if (wishesOf(g, nat).filter((w) => w.came === undefined).length >= WISHES) return `Your staff is at work on ${WISHES} units already. Drop one, or wait until one is here.`;
  return null;
}

/** He wants this unit: his staff goes to work on it. `due` is the turn it is to stand. */
export function addWish(g: Game, nat: string, u: BoardUnit, due: number): Wish | null {
  if (whyNoWish(g, nat, u) !== null) return null;
  const w: Wish = { key: bare(u.key), name: wholeName(u), since: g.turn, due, steps: [], ...(u.key.startsWith('corps:') ? { ask: Math.max(1, Math.round(u.men)) } : {}) };
  keep(g, nat, [...wishesOf(g, nat), w]);
  return w;
}
/** He no longer wants it: the staff takes no further step. What was begun goes on. */
export function dropWish(g: Game, nat: string, key: string): Wish | null {
  const w = wishFor(g, nat, key);
  if (!w) return null;
  keep(g, nat, wishesOf(g, nat).filter((x) => x !== w));
  return w;
}
function placedFor(g: Game, w: Wish, b: Build): void {
  w.order = b.id; w.placed = g.turn; w.due = b.eta; w.city = b.line ?? b.region; w.label = b.name;
  if (b.divs) w.divs = b.divs;
  delete w.by; delete w.men;
}
/** He has ordered the unit himself, by whichever press: the wish for it is on its way like any other. */
export function wishBought(g: Game, nat: string | null, key: string, b: Build): void {
  const w = wishFor(g, nat, key);
  if (w && w.order === undefined) placedFor(g, w, b);
}
/** Whether an order on the queue, or one that came this month, was placed for a wish: his staff's own next step waits on it, so it stops no run of quiet months. */
export const wishWork = (g: Game, nat: string | null, id: number): boolean => wishesOf(g, nat).some((w) => w.order === id || !!w.works?.includes(id));
/** An order due this month that could not be handed over (no port left for the ship, no ground left for the corps): it has not come, and his staff begins that step again. */
export function orderLost(g: Game, nat: string, id: number): void {
  const w = wishesOf(g, nat).find((x) => x.came === undefined && x.order === id);
  if (w) { delete w.order; delete w.placed; delete w.city; delete w.label; delete w.divs; }
}
/** The wishes whose unit came as this month opened. */
export const wishesCame = (g: Game, nat: string | null): Wish[] => wishesOf(g, nat).filter((w) => w.came === g.turn);
/** The wish an order on the queue was placed for, if any: taking the order back ends it. */
export const wishOfOrder = (g: Game, nat: string | null, id: number): Wish | undefined => wishesOf(g, nat).find((w) => w.came === undefined && (w.order === id || !!w.works?.includes(id)));

/**
 * The staff takes every step that can be taken now, for each wish in its turn, and puts by what the next ones cost.
 * Returns what was done for each, in a sentence. With `news` it stands in the month's news too.
 */
export function wishStep(g: Game, nat: string, hands: WishHands, news = false): { w: Wish; did: string; at: number }[] {
  const n = g.nations[nat], out: { w: Wish; did: string; at: number }[] = [];
  let list = wishesOf(g, nat);
  if (!n?.alive || !list.length) return out;
  // What arrived last month has been told of. What was ordered and stands no longer on the queue has come, or was lost with its city.
  list = list.filter((w) => w.came === undefined || w.came >= g.turn);
  for (const w of list) {
    if (w.order === undefined || w.came !== undefined) continue;
    const b = n.queue.find((x) => x.id === w.order);
    if (b) { w.due = Math.max(b.eta, b.waits === undefined ? 0 : g.turn + 1); continue; }
    if (w.due <= g.turn) { w.came = g.turn; delete w.by; delete w.men; continue; }
    delete w.order; delete w.placed; delete w.city; delete w.label; delete w.divs;
  }
  keep(g, nat, list);
  const gain = hands.gain();
  // (What is put by for the units pressed after this one. Romania's first corps of tanks took the arm's own two divisions
  // for all there was, and the bombers beside it came two turns late.)
  const byOf = list.map((w) => (w.order === undefined && w.came === undefined ? w.by ?? 0 : 0));
  let held = 0;
  if (news) list = stillHad(g, nat, hands, list);
  for (const [i, w] of list.entries()) {
    if (w.order !== undefined || w.came !== undefined) { delete w.by; delete w.men; continue; }
    const did: string[] = [];
    let at = -1, u: BoardUnit | undefined;
    for (let k = 0; k < 12; k++) {
      u = hands.board()?.units.find((x) => bare(x.key) === w.key);
      if (!u) break;
      if (u.state === 'ready') {
        if (n.pp - held < u.cost - 1e-6) break;
        const b = hands.order(u, n.pp - held - byOf.slice(i + 1).reduce((x, y) => x + y, 0), w.ask ?? 0);
        if (!b) break;
        placedFor(g, w, b);
        const what = hands.words(u.key);
        did.push(`${what} ${manyOf(what) ? 'are' : 'is'} ordered${g.regions[b.line ?? b.region] ? ` in ${townName(g.regions[b.line ?? b.region])}` : ''}${u.cost > 0 ? ` for ${cash(u.cost)}` : ''}, ready ${label(g, b.eta)}`);
        at = b.line ?? b.region;
        break;
      }
      // (His men are his to call up. Every other press of the card's is the staff's, in the card's order.)
      const x = u.needs.find((y) => !y.ok && y.fix && y.fix.why === null && y.fix.do !== 'callup' && !('cost' in y.fix && n.pp - held < y.fix.cost - 1e-6));
      const f = x?.fix;
      if (!f || f.do === 'callup') break;
      if (f.do === 'research') {
        if (!hands.research(f.id)) break;
        const t = techById(f.id)!;
        w.steps.push({ k: 'tech', text: t.name, a: g.turn, b: g.turn + f.turns });
        did.push(`a team begins ${t.name}, ready ${label(g, g.turn + f.turns)}`);
      } else {
        const text = u.road.works ? worksText(g, u.road.works) : '', b = hands.works(f.do, f.region);
        if (!b) break;
        (w.works ??= []).push(b.id);
        const same = w.steps.find((y) => y.k === f.do && y.a === g.turn);
        if (same) same.b = Math.max(same.b, b.eta);
        else { w.steps.push({ k: f.do, text, a: g.turn, b: b.eta }); did.push(`${f.do === 'factory' ? 'a factory goes' : b.harbour ? 'a harbour with a shipyard goes' : 'the shipyard goes'} up in ${townName(g.regions[f.region])}, ready ${label(g, b.eta)}`); }
        at = f.region;
      }
    }
    delete w.by; delete w.men;
    if (u && w.order === undefined && !u.road.stuck) {
      const by = keptFor(u.road.works?.costs.reduce((x, y) => x + y, 0) ?? 0, u.cost, u.wait, gain);
      if (by > 0) w.by = by;
      // (The men from the month its own price is being put by: until then the staff may still raise others with them.)
      if (u.men > 0 && by > 0) w.men = u.men;
      held += by;
    }
    if (did.length) out.push({ w, did: did.join('; and '), at });
  }
  keep(g, nat, list);
  if (news) for (const x of out) tell(g, nat, x, hands.words(x.w.key));
  return out;
}

/**
 * As a month opens, the wishes the BUILD screen still has a card for. (The playtest of 25 December 2026: six small
 * countries asked for tanks from abroad beside heavy tanks of their own. In the fourth month their own works could build
 * tanks, a country that builds its own is sold none, and the wish without a card kept one of the three places for 21
 * months.) Where another card takes its place his staff goes on toward that; else he is told, and a month later it is given up.
 */
function stillHad(g: Game, nat: string, hands: WishHands, list: Wish[]): Wish[] {
  const cards = hands.board()?.units;
  if (!cards) return list;
  return list.filter((w) => {
    if (w.order !== undefined || w.came !== undefined || cards.some((x) => bare(x.key) === w.key)) { delete w.lost; return true; }
    const other = hands.instead(w), was = saidName(w.name);
    if (other) {
      const { u, due } = other;
      w.key = bare(u.key); w.name = wholeName(u); w.due = due;
      delete w.lost; delete w.told; delete w.late; delete w.ask;
      if (u.key.startsWith('corps:')) w.ask = Math.max(1, Math.round(u.men));
      headline(g, 'info', `Your staff can no longer buy ${was}: it works toward ${hands.words(u.key)} of your own instead${due - g.turn < FAR ? `, here ${label(g, due)}` : ''}.`, nat);
      return true;
    }
    if (w.lost === undefined || w.lost >= g.turn) { w.lost ??= g.turn; delete w.by; delete w.men; return true; }
    headline(g, 'info', `Your staff has given up ${was}: your country can no longer raise ${manyOf(w.name) ? 'them' : 'it'}.`, nat);
    return false;
  });
}

function tell(g: Game, nat: string, x: { w: Wish; did: string; at: number }, what: string): void {
  headline(g, 'info', x.w.order !== undefined ? `Your staff has done what you asked: ${x.did}.` : `Toward ${what}: ${x.did}.`, nat, x.at >= 0 ? x.at : undefined);
  // (The laboratories' own line said a team was free: it is not, and which work it went on to is said in its place.)
  for (const h of g.headlines) if (h.turn === g.turn && h.nat === nat && h.kind === 'info' && x.w.steps.some((s) => s.k === 'tech' && s.a === g.turn)) h.text = h.text.replace(/ A research team is free for new work\.$/, '');
}
