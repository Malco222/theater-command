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

import { BUDGET, PRODUCTION } from './economy';
import { FAR, type BoardRoad, type BoardUnit, type RaiseBoard } from './raiseboard';
import { harbourSite, yardLevel } from './arsenal';
import { armySize, draftsPace, headline, theName } from './game';
import { govMul } from './government';
import { classGapLeft, classNow, earlyCall, menLeft, menRules, menSpare } from './manpower';
import { riflesStand } from './rifles';
import { asideOf, monthsFor, putAside, stopResearch, takeUp, teamsOf, techById, techOf, workOf } from './tech';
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
  /** The town that fell with works for it still going up there, what they were, and the turn his staff found it so. */
  fell?: { town: string; what: 'factory' | 'yard'; turn: number };
  order?: number; placed?: number; city?: number; label?: string; divs?: number; came?: number;
  /** Money and men (in divisions' worth) that no desk of his staff touches this month, for its sake: what has to lie there now if none of the units is to come later. */
  by?: number; men?: number;
  /** The turn the BUILD screen was first found to hold no card for it any more: a month later his staff gives it up. */
  lost?: number;
  /** The day he was last told of where it came later than promised, and the turn the list told it. */
  told?: number; late?: number;
  /** The turns it has been put off for units that had their men while it waited for its own. */
  gave?: number;
  /** The teams taken off other work for its research: which work, for which technology, and the turn it was. */
  lent?: { of: string; tech: string; turn: number }[];
  /** The force it is a part of, by its number, and that force's name inside a sentence (forces.ts). None for a unit he asked for by itself. */
  force?: number; group?: string;
  /** It came, and has a card of its own on the screen (newHere). Without it the month's report names it among what was delivered. */
  card?: true;
}

export const wishOn = (g: Game): boolean => g.flags.open === 1 && g.flags['wish:on'] === 1;

/** Turns the rule on or off in a campaign under way. Off, every wish is forgotten, and the forces they made up (forces.ts); what was begun for one goes on. False outside the grand campaign and in a war nobody plays. */
export function setWish(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['wish:on'] = 1;
  else {
    delete g.flags['wish:on']; delete g.wishes; delete g.forces;
    for (const k of Object.keys(g.flags)) if (k.startsWith('here:')) delete g.flags[k]; // (newHere)
  }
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
/** The unit he asked for by itself, by its key. (One that belongs to a force is the force's, and he may ask for another beside it.) */
export const wishFor = (g: Game, nat: string | null, key: string): Wish | undefined => wishesOf(g, nat).find((w) => w.key === bare(key) && w.came === undefined && w.force === undefined);
/** What a wish is called where the units he asked for are named together: a force by its own name and each once, any other unit by its name. */
export const askedNames = (list: Wish[]): string[] => [...new Set(list.map((w) => w.group ?? saidName(w.name)))];

/** Writes the list back, leaving nothing behind where it is empty. */
function keep(g: Game, nat: string, list: Wish[]): void {
  if (list.length) (g.wishes ??= {})[nat] = list;
  else if (g.wishes) {
    delete g.wishes[nat];
    if (!Object.keys(g.wishes).length) delete g.wishes;
  }
}

/** How many more turns a unit that waits for men may be put off for others that have theirs: a quarter of the road it was promised, two at least, all told. */
const yieldOf = (w: Wish): number => Math.max(2, Math.ceil((w.due - w.since) / 4)) - (w.gave ?? 0);

/**
 * What the road of a wish is worked out from, by its card. (A corps he was promised at one division comes at two only for
 * money and men nothing else he asked for needs: its road is reckoned at the one.)
 */
export function aimOf(g: Game, u: BoardUnit, w?: Wish): Aim {
  const at = u.city >= 0 ? u.city : u.road.works?.what === 'factory' ? u.road.works.region : -1, part = w?.ask !== undefined && u.men > w.ask ? w.ask / u.men : 1;
  return {
    name: u.name, cost: u.cost * part, men: u.men * part, turns: u.turns, city: u.city, where: g.regions[at] ? townName(g.regions[at]) : '', road: u.road,
    ...(u.rifles > 0 ? { rifles: u.men * part } : {}),
    ...(w ? { day: w.due - g.turn, gives: yieldOf(w) } : {}),
  };
}

/** The money his staff's other desks leave alone for his wishes, and the men, in divisions' worth. */
export const wishMoney = (g: Game, nat: string): number => wishesOf(g, nat).reduce((t, w) => t + (w.by ?? 0), 0);
export const wishMen = (g: Game, nat: string): number => wishesOf(g, nat).reduce((t, w) => t + (w.men ?? 0), 0);
/** The turns past the promised day from which the list tells him that a unit comes later, and the turns before it tells him of that unit again: three, or a sixth of a long road. (The second playtest: a battleship 22 turns away was told of as late for three, and was back in time a month after.) */
export const LATE = 3;
const lateFrom = (w: Pick<Wish, 'due' | 'since'>): number => Math.max(LATE, Math.ceil((w.due - w.since) / 6));
/**
 * As a month opens: a unit that comes that much after the day promised at the press, `day` as things stand, is
 * told of on his list that month; and again only when it has moved as far once more, or was back on its day in between.
 * (In a war that goes badly the day moves every month: so not twice within LATE turns either.)
 */
export function noteLate(g: Game, w: Pick<Wish, 'due' | 'since' | 'order' | 'came' | 'told' | 'late'>, day: number): void {
  if (w.order !== undefined || w.came !== undefined || day <= w.due) { delete w.told; delete w.late; return; }
  if (day - (w.told ?? w.due) < lateFrom(w) || (w.late !== undefined && g.turn - w.late < LATE)) return;
  w.told = day; w.late = g.turn;
}

// ---- The road to a unit -------------------------------------------------------------------------------

/**
 * One stretch of the road to a unit, in turns from now: research, a factory or a shipyard, a line that is busy, the men,
 * the rifles, money still to be saved when all else is there, and the building of the unit itself. What was begun
 * before now starts below 0.
 */
export interface Leg { k: 'tech' | 'factory' | 'yard' | 'line' | 'men' | 'arms' | 'money' | 'build'; text: string; from: number; to: number }
const FREED: Record<string, string> = { works: 'A factory comes free', slip: 'A slip comes free', foot: 'A town comes free', abroad: 'The shipment before it' };
export interface Road { legs: Leg[]; /** The turns until it stands; FAR where nothing brings it as things are. */ ready: number }
/** What the road is worked out from: a card of the BUILD screen, or a wish. */
export interface Aim {
  name: string; cost: number; turns: number; where: string; road: BoardRoad;
  /** The men it takes, in divisions' worth, and the city its card names. */
  men: number; city?: number;
  /** What it takes of the store of rifles, in divisions' worth: of a country that arms its new corps from one. */
  rifles?: number;
  /** The turns until his staff can take a step for it: 1 once it has done this month's. */
  first?: number;
  /** The turns until the day it was promised for, and how many turns it may still be put off while it waits for men (yieldOf): of a wish alone. */
  day?: number; gives?: number;
  /** As if more of his people were called up for it. */
  call?: boolean;
  /** Its research may take a team off work that no unit he asked for needs. Left out, `plan` settles it. */
  lend?: boolean;
}
/** A team taken off its work for a unit's research: which work, for which technology and unit, and the turn it leaves. */
export interface Lent { of: string; tech: string; by: number; t: number }

/** The works a unit waits for, as the road names them: "Factory in Riga", "Harbour at Helsinki". */
export const worksText = (g: Game, w: NonNullable<BoardRoad['works']>): string => {
  const r = g.regions[w.region], at = townName(r);
  return w.what === 'factory' ? (w.costs.length > 1 ? `${w.costs.length} factories in ${at}` : `Factory in ${at}`) : harbourSite(g, g.human ?? '', r) && yardLevel(g, r) < 1 ? `Harbour at ${at}` : `Shipyard at ${at}`;
};

/**
 * The reserve of men as a road reckons with it, in divisions' worth: what is there today, what a turn brings, and what
 * the armies in the field are `short` of and draw first, at most `rate` a turn, each division of it `paid` for from the
 * treasury. (The sweep of 26 December 2026: Japan, whose war in China takes 500 a month in replacements, was promised
 * every force a month early.) And the store of `rifles` of a country that arms its new corps from one: four corps at
 * once were each promised the same rifles in China, and came four turns late.
 */
export interface Pool { have: number; month: number; /** The turns before the next class comes of age, after one was called up early. */ gap?: number; short: number; rate: number; paid?: number; rifles?: { have: number; month: number } | null }
/** `early`: as if the next class were called up early today (manpower.ts), which only the player does. */
export function menPool(g: Game, nat: string, early = false): Pool | null {
  if (!menRules(g)) return null;
  const have = Math.max(0, menLeft(g, nat)), store = riflesStand(g, nat, 1), mul = govMul(g, nat, 'men'), call = early ? earlyCall(g, nat, mul) : null;
  return { have: have + (call?.divs ?? 0), month: classNow(g, nat, mul), gap: call ? call.gap : classGapLeft(g, nat), short: Math.max(0, have - menSpare(g, nat)), rate: PRODUCTION.manpower * draftsPace(g, nat) * Math.max(g.nations[nat].armyPeak, armySize(g, nat)),
    paid: PRODUCTION.replacementCost, rifles: store && store.need > 0 ? { have: store.stock / store.need, month: store.inflow / store.need } : null };
}

const MOST = 100, eps = 1e-6;
/**
 * What is there of one thing, money or men, in each turn from now once all that is spoken for has been paid. Something may
 * be taken in a turn when it is there then and what is spoken for later is still there too, with `spare` over.
 */
class Store {
  private least: number[] = []; // (the least that is left in any later turn in which something is paid)
  private last = -1;
  constructor(private left: number[], private spare = 0) { this.count(); }
  private count(): void { this.least = this.left.map(() => Infinity); for (let t = this.last - 1; t >= 0; t--) this.least[t] = Math.min(this.least[t + 1], this.left[t + 1]); }
  /** What may be taken in this turn. */
  room(t: number): number { return Math.min(this.left[t], this.least[t] - this.spare); }
  /** The first turn from `t` on that has so much to give; MOST and more for none. */
  when(x: number, t: number): number { while (t < MOST && this.room(t) < x - eps) t++; return t; }
  take(x: number, t: number): void { for (let k = t; k < this.left.length; k++) this.left[k] -= x; if (x > 0) this.last = Math.max(this.last, t); this.count(); }
  /** Comes in besides, from a turn on. */
  add(x: number, t: number): void { for (let k = t; k < this.left.length; k++) this.left[k] += x; this.count(); }
  /** What nothing spoken for needs, of what is there today, with so much over. */
  free(spare = 0): number { return Math.max(0, Math.min(this.left[0], this.least[0] - spare)); }
}

/** How the units are brought about, one after the other: for each the turn its order goes out (MOST where none does), and what the BUILD screen and the staff's step read of it. */
interface Laid {
  roads: Road[]; at: number[];
  /** The turns until its men are there, and until all else it needs is, but for the money. */
  men: number[]; else: number[];
  /** What may be spent on it today, so that the ones before it keep their days, and the city that has a line for it (-1 for any). */
  room: number[]; city: number[];
  /** What has to lie in the treasury (a turn's income early) and in the reserve today for it, beside the ones before it. */
  money: number[]; heads: number[];
  /** What no unit needs, of the treasury and of the reserve today. */
  free: { money: number; men: number };
  lent: Lent[];
  /** The turn a team goes back to each work put aside. */
  back: Map<string, number>;
}

/** The units brought about in this order, the first with the first call on teams, money, men and factories. */
function lay(g: Game, nat: string, aims: Aim[], order: number[], money: number, gain: number, pool: Pool | null): Laid {
  const s = techOf(g, nat), teams = teamsOf(g, nat), turns = Array.from({ length: MOST + 1 }, (_, t) => t);
  const seen = new Map<string, { from: number; to: number }>(), lent: Lent[] = [], back = new Map<string, number>();
  let busy: { id: string; to: number }[] = []; // (the turn each team at work is free)
  if (s) for (const w of workOf(s)) { const to = Math.max(1, Math.ceil(w.left - 1e-9)); seen.set(w.id, { from: to - Math.max(to, Math.round(w.of)), to }); if (!w.spy) busy.push({ id: w.id, to }); }
  const idle = s?.aside ? asideOf(g, s).map((w) => ({ id: w.id, left: Math.max(1, Math.ceil(w.left - 1e-9)) })) : [], ours = new Set(aims.flatMap((a) => a.road.tech));
  // The research, turn by turn: it takes no money, and a team that is free takes the first step there is.
  const known = (id: string, t: number): boolean => !!s && (s.done.includes(id) || (seen.get(id)?.to ?? Infinity) <= t);
  for (let t = 0; s && t < MOST && (idle.length > 0 || aims.some((a) => !a.road.stuck && a.road.tech.some((id) => !s.done.includes(id) && !seen.has(id)))); t++) {
    busy = busy.filter((b) => b.to > t);
    for (const i of order) {
      const a = aims[i];
      if (!a.road.stuck && t >= (a.first ?? 0)) for (const id of a.road.tech) {
        const x = techById(id);
        if (!x || seen.has(id) || s.done.includes(id) || x.needs.some((n) => !known(n, t))) continue;
        if (busy.length >= teams) {
          // (The work that would hold its team longest. One that is through next month is let finish.)
          const w = a.lend && busy.length === teams ? busy.filter((b) => !ours.has(b.id) && b.to > t + 1).sort((p, q) => q.to - p.to)[0] : undefined;
          if (!w) continue;
          busy = busy.filter((b) => b !== w); idle.push({ id: w.id, left: w.to - t }); lent.push({ of: w.id, tech: id, by: i, t });
        }
        const kept = idle.findIndex((w) => w.id === id), to = t + (kept >= 0 ? idle.splice(kept, 1)[0].left : monthsFor(x, g.turn, g));
        seen.set(id, { from: t, to }); busy.push({ id, to });
      }
    }
    // (And a team that has nothing more to do for them goes back to what was put aside.)
    while (idle.length && busy.length < teams) { const w = idle.shift()!; busy.push({ id: w.id, to: t + w.left }); back.set(w.id, t); }
  }
  // The money and the men are spoken for in the order of the units, each at the first turn that puts off none before it.
  // (What his staff's other desks and he himself are told is free leaves a whole turn's income over.)
  const aside = Math.max(0, gain), spare = SPARE * aside, come = (t: number): number => (pool ? pool.have + pool.month * Math.max(0, t - (pool.gap ?? 0)) : 0), drawn = (t: number): number => (pool ? Math.min(pool.short, pool.rate * t, come(t)) : 0); // (the armies draw no more men, and pay for none, than there are)
  const purse = new Store(turns.map((t) => money + gain * t - (pool?.paid ?? 0) * drawn(t)), spare);
  const reserve = pool && new Store(turns.map((t) => come(t) - drawn(t)));
  const arms = pool?.rifles && new Store(turns.map((t) => pool.rifles!.have + pool.rifles!.month * t));
  const free = new Map<string, number>(), taken = new Map<string, [number, number][]>(); // (each place that builds: the turn it is free, and when it is spoken for)
  for (const a of aims) for (const l of a.road.lines) free.set(l.id, l.free);
  const put = new Map<string, { n: number; end: number }>(); // (the works begun for one of them, and the turn they stand: the next that needs them pays for none twice)
  const n = aims.length, out: Laid = { roads: [], at: Array(n).fill(MOST), men: Array(n).fill(0), else: Array(n).fill(0), room: Array(n).fill(0), city: Array(n).fill(-1), money: Array(n).fill(0), heads: Array(n).fill(0), free: { money: 0, men: 0 }, lent, back };
  out.roads = aims.map(() => ({ legs: [], ready: FAR }));
  for (const i of order) {
    const a = aims[i], W = a.road.works, legs = out.roads[i].legs, first = a.first ?? 0, had = purse.free(aside), stood = reserve?.free() ?? 0;
    out.room[i] = purse.room(0);
    if (a.road.stuck || !s) continue;
    const site = W ? `${W.what}:${W.region}` : '', went = put.get(site);
    let from = -1, end = Math.max(W?.left ?? 0, went?.end ?? 0);
    for (const c of W?.costs.slice(went?.n ?? 0) ?? []) {
      const t = purse.when(c, Math.max(first, from));
      if (t < MOST) purse.take(c, t);
      from = from < 0 ? t : from; end = Math.max(end, t + W!.turns);
    }
    if (W && W.costs.length > (went?.n ?? 0)) put.set(site, { n: W.costs.length, end });
    const learned = a.road.tech.reduce((t, id) => Math.max(t, s.done.includes(id) ? 0 : seen.get(id)?.to ?? MOST), 0);
    if (a.call && reserve && a.road.called < MOST) reserve.add(Math.max(0, a.men - reserve.room(a.road.called)), a.road.called);
    const rifles = arms && a.rifles ? arms.when(a.rifles, 0) : a.road.arms, own = Math.max(first, learned, end, a.road.line, rifles);
    /** A line that is free in this turn, and for as long as the unit is built there: in the card's own city before others. */
    const lineAt = (t: number): string | null => {
      const l = a.road.lines.filter((x) => (free.get(x.id) ?? 0) <= t && !(taken.get(x.id) ?? []).some(([p, q]) => p < t + a.turns && q > t));
      return (l.find((x) => x.id.startsWith(`${a.city ?? -1}:`)) ?? l[0])?.id ?? null;
    };
    const lined = (t: number): boolean => (!a.road.lines.length || lineAt(t) !== null) && !(arms && a.rifles && arms.room(t) < a.rifles - eps), manned = (t: number): boolean => (reserve ? reserve.room(t) >= a.men - eps : t >= a.road.men);
    let line = own; while (line < MOST && !lined(line)) line++;
    // (Men who are there today and drawn by the armies before all else is ready are men it waits for: Finland's heavy tanks came ten turns later in May 1940, and "its research takes longer" was the reason given.)
    let men = reserve ? reserve.when(a.men, 0) : a.road.men;
    if (reserve && men <= line && line < MOST && !manned(line)) men = reserve.when(a.men, line);
    let there = Math.max(line, men); while (there < MOST && !(lined(there) && manned(there))) there++;
    let at = there; while (at < MOST && !(lined(at) && manned(at) && purse.room(at) >= a.cost - eps)) at++;
    out.men[i] = men; out.else[i] = Math.max(own, line);
    if (Math.max(from, end, learned, at) >= MOST) { // (nothing brings it as things are: all there is lies ready for it, but no money for want of men, since it is there again before they are)
      if (there < MOST) out.money[i] = Math.min(had, (W?.costs ?? []).reduce((x, y) => x + y, 0) + a.cost);
      out.heads[i] = Math.min(stood, a.men);
      continue;
    }
    out.at[i] = at;
    const id = lineAt(at);
    if (id !== null) { taken.set(id, [...(taken.get(id) ?? []), [at, at + a.turns]]); out.city[i] = Number(id.split(':')[0]); }
    purse.take(a.cost, at); reserve?.take(a.men, at); if (a.rifles) arms?.take(a.rifles, at);
    out.money[i] = had - purse.free(aside); out.heads[i] = stood - (reserve?.free() ?? 0);
    for (const x of a.road.tech) { const t = seen.get(x); if (t) legs.push({ k: 'tech', text: techById(x)!.name, from: t.from, to: t.to }); }
    if (W) legs.push({ k: W.what, text: worksText(g, W), from: Math.max(0, from), to: end });
    const freed = Math.max(a.road.line, line > own ? line : 0);
    if (freed > 0) legs.push({ k: 'line', text: FREED[a.road.lines[0]?.id.split(':')[1] ?? ''] ?? (a.road.lines.length ? 'A place comes free' : 'The works open'), from: a.road.line > 0 ? 0 : own, to: freed });
    if (men > 0) legs.push({ k: 'men', text: 'Men come of age', from: 0, to: men });
    if (rifles > 0) legs.push({ k: 'arms', text: 'Rifles come in', from: 0, to: rifles });
    if (at > there) legs.push({ k: 'money', text: 'Saving up', from: there, to: at });
    legs.push({ k: 'build', text: a.where ? `Built in ${a.where}` : a.road.lines[0]?.id.includes(':abroad:') ? 'Shipped to you' : 'Built', from: at, to: at + a.turns });
    out.roads[i].ready = at + a.turns;
  }
  out.free = { money: purse.free(spare), men: reserve ? reserve.free() : Infinity };
  return out;
}
/** The share of a turn's income that stays over beside a price spoken for, when a unit asked for later goes out before it: income is never the same to the coin. */
const SPARE = 0.25;

/** One unit that goes out before one asked for earlier, the turns that one comes later for it, and whether it was men it waited for longest. */
export interface Gives { ahead: number; behind: number; turns: number; men: boolean }
export interface Plan extends Laid { order: number[]; gives: Gives[] }

/**
 * The road to each of these units, the first pressed with the first call. `money` and `gain` are the treasury and what it
 * gains in a turn, `pool` the reserve of men. It reads and never writes.
 *
 * A unit asked for later goes out as soon as that puts off none before it, as a good clerk serves whom he can while a
 * long order is made ready. (The second playtest of 25 December 2026: Greece's artillery was 230 short of what was kept
 * for the heavy tanks in March, and in every month until October, though paying for it in March moved nothing else.)
 * And one that has all it needs today goes before one that waits for men, though that one comes a little later for it.
 * (The same: Finland's heavy tanks waited a year for men, and tanks that had theirs stood three turns away all autumn.)
 * How much later: what yieldOf says, or half of what it waits still where that is more, since a unit three years away is
 * no reason to build nothing. No other promise is moved for it.
 *
 * Its research takes a team that is free. Where none is, a team leaves other work for it if the unit is then here LEND
 * turns sooner at the least, and no other unit later. What that team has learned is kept, and one goes back to it once
 * no unit asked for needs it. (25 December 2026: with both teams on work of 28 turns Germany's heavy tanks, twelve turns
 * away, read forty, and Romania's tanks thirty-three for five.)
 *
 * At war the men there are today are gone tomorrow, for the armies draw them. So there a unit that can go out within LATE
 * turns goes before any that cannot, whatever that one needs in men, as long as it takes neither its money nor its place.
 * (Finland, February 1940: artillery's 15,000 men were kept eight months for the heavy tanks. The armies had them by
 * September, and neither came.)
 */
export function plan(g: Game, nat: string, aims: Aim[], money: number, gain: number, pool: Pool | null): Plan {
  let best = ranked(g, nat, aims, money, gain, pool), now = aims;
  const s = techOf(g, nat), ours = new Set(aims.flatMap((a) => a.road.tech)), work = s ? workOf(s).filter((w) => !w.spy) : [];
  // Whose research would be through sooner with a team that is on other work.
  if (work.some((w) => !ours.has(w.id))) for (const [i, a] of aims.entries()) {
    if (a.lend !== undefined || a.road.stuck || a.road.tech.every((id) => work.some((w) => w.id === id))) continue;
    const than = now.map((x, k) => (k === i ? { ...x, lend: true } : x)), p = ranked(g, nat, than, money, gain, pool);
    if (best.at[i] - p.at[i] < LEND || p.at.some((t, k) => t > best.at[k])) continue;
    best = p; now = than;
  }
  return best;
}
/** The turns a unit has to gain by it before a team is taken off other work. */
const LEND = 2;
function ranked(g: Game, nat: string, aims: Aim[], money: number, gain: number, pool: Pool | null): Plan {
  let order = aims.map((_, i) => i), now = lay(g, nat, aims, order, money, gain, pool);
  const gives: Gives[] = [], war = g.nations[nat].atWar.length > 0, bare = aims.map((a) => ({ ...a, men: 0, road: { ...a.road, men: 0 } }));
  for (let i = 1; i < aims.length; i++) {
    const a = aims[i], first = a.first ?? 0;
    if (a.road.stuck || now.at[i] - first < 2) continue;
    const other = [i, ...order.filter((x) => x !== i)], then = lay(g, nat, aims, other, money, gain, pool), sooner = now.at[i] - then.at[i];
    const moved = order.slice(0, order.indexOf(i)).flatMap((j) => (then.at[j] > now.at[j] ? [{ ahead: i, behind: j, turns: then.at[j] - now.at[j], men: now.men[j] > first && now.men[j] >= now.else[j] }] : []));
    // (What the order alone moves, with nobody short of men.)
    const paid = war && moved.length ? [order, other].map((o) => lay(g, nat, bare, o, money, gain, null).at) : null;
    const may = moved.every(({ behind: j, turns, men }) => {
      const b = aims[j];
      if (paid && then.at[i] <= first + LATE && now.at[j] > first + LATE && paid[1][j] <= paid[0][j]) return true;
      if (then.at[j] >= MOST) return false;
      return then.at[j] + b.turns <= (b.day ?? -1) || (men && then.at[i] <= first && turns <= Math.max(b.gives ?? 0, Math.floor((now.at[j] - first) / 2)));
    });
    if (sooner <= (paid ? 0 : moved.reduce((t, x) => t + x.turns, 0)) || !may) continue;
    order = other; now = then; gives.push(...moved);
  }
  return { ...now, order, gives };
}

/** One row of the road as it is drawn, in the war's own turns: from the opening of `a` to the opening of `b`. */
export interface Row { k: Leg['k']; text: string; a: number; b: number }
/** The country that sold him what is on order for a wish, or undefined where his own works build it. */
export const boughtOf = (g: Game, w: Wish): string | undefined => (g.human && w.order !== undefined && w.came === undefined ? g.nations[g.human].queue.find((b) => b.id === w.order)?.from : undefined);
/** The whole road of a wish, or of a unit nobody has pressed yet: the steps behind it and the ones to come, in the order they begin. */
export function roadRows(g: Game, w: Wish | null, road: Road | null): Row[] {
  const rows: Row[] = [];
  for (const x of w?.steps ?? []) rows.push({ k: x.k, text: x.text, a: x.a, b: x.b });
  for (const x of road?.legs ?? []) {
    const a = g.turn + x.from, b = g.turn + x.to, was = rows.find((r) => r.k === x.k && r.text === x.text);
    if (was) { was.a = Math.min(was.a, a); was.b = Math.max(was.b, b); } else rows.push({ k: x.k, text: x.text, a, b });
  }
  const from = w ? boughtOf(g, w) : undefined;
  if (w?.order !== undefined) rows.push({ k: 'build', text: from ? `On its way from ${theName(g.nations[from])}` : g.regions[w.city ?? -1] ? `Built in ${townName(g.regions[w.city!])}` : 'Built', a: w.placed ?? g.turn, b: w.due });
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
  /** `within`: the money and the men that may go into it so that the others he asked for keep their days. A corps for which that is too little comes smaller, though no smaller than the `ask` divisions he was promised. */
  order(u: BoardUnit, within: { money: number; men: number }, ask: number): Build | null;
  /** The unit inside a sentence, by its key: "a tank corps", "destroyers". */
  words(key: string): string;
  /** The card that takes the place of a unit no longer on the BUILD screen, and the turn it would stand: tanks of his own for tanks bought abroad. Null where nothing does. */
  instead(w: Wish): { u: BoardUnit; due: number } | null;
}
/** The bridge lays its month here as it loads: beginHuman (turn.ts) runs it before the desks of the player's staff. Nothing stands here in the browser's rules, and in a war nobody plays. */
export const WISH_MONTH: { run: ((g: Game) => void) | null } = { run: null };
export function wishMonth(g: Game): void {
  if (!g.human) return;
  if ((g.wishes?.[g.human]?.length ?? 0) > 0 && wishOn(g)) WISH_MONTH.run?.(g);
  // (Where no unit needs them any more, the teams go back to the work they were taken off, also with the rule switched off since.)
  if (g.nations[g.human]?.tech?.aside) for (const id of takeUp(g, g.human)) {
    const w = g.nations[g.human].tech!.work.find((x) => x.id === id)!;
    headline(g, 'info', `A research team is back at work on ${techById(id)!.name}, ready ${label(g, g.turn + Math.max(1, Math.ceil(w.left - 1e-9)))}.`, g.human);
    notFree(g, g.human);
  }
}

const label = (g: Game, turn: number): string => turnToDate(turn).label;
/** " until June 1940": the turn a team is back at the work it left, counted from now. */
export const untilWords = (g: Game, back: number | undefined): string => (back === undefined ? ' for a while' : ` until ${label(g, g.turn + back)}`);
const cash = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');

/** Why this unit cannot be wished for, or null. `u` is its card. */
export function whyNoWish(g: Game, nat: string, u: BoardUnit): string | null {
  if (!wishOn(g) || nat !== g.human) return 'It cannot be ordered ahead.';
  if (u.state === 'ready') return 'You can order it now.';
  if (wishFor(g, nat, u.key)) return 'Your staff is at work on it already.';
  if (u.road.stuck) return u.why ?? 'Nothing your staff can do brings it now.';
  if (wishesOf(g, nat).filter((w) => w.came === undefined && w.force === undefined).length >= WISHES) return `Your staff is at work on ${WISHES} units already. Drop one, or wait until one is here.`;
  return null;
}

/** He wants this unit: his staff goes to work on it. `due` is the turn it is to stand. */
export function addWish(g: Game, nat: string, u: BoardUnit, due: number): Wish | null {
  return whyNoWish(g, nat, u) !== null ? null : layWish(g, nat, u, due);
}
/** The wish itself, whatever its card says: a force (forces.ts) holds units that he could order today, and two of a kind. */
export function layWish(g: Game, nat: string, u: BoardUnit, due: number): Wish {
  const w: Wish = { key: bare(u.key), name: wholeName(u), since: g.turn, due, steps: [], ...(u.key.startsWith('corps:') ? { ask: Math.max(1, Math.round(u.men)) } : {}) };
  keep(g, nat, [...wishesOf(g, nat), w]);
  return w;
}
/** He no longer wants it: the staff takes no further step. What was begun goes on. */
export function dropWish(g: Game, nat: string, which: string | Wish): Wish | null {
  const w = typeof which === 'string' ? wishFor(g, nat, which) : wishesOf(g, nat).find((x) => x === which);
  if (!w) return null;
  keep(g, nat, wishesOf(g, nat).filter((x) => x !== w));
  // (Pressed and thought better of in one month: the team taken off its work for it is back there as if nothing had been, unless another unit may need what it began.)
  if (!wishesOf(g, nat).some((x) => x.came === undefined && x.order === undefined)) for (const x of w.lent ?? []) if (x.turn === g.turn && stopResearch(g, nat, x.tech)) takeUp(g, nat);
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
/** The units he asked for by themselves that came as this month opened. (A force is told of once, when the last of it is here: forces.ts forcesCame.) */
export const wishesCame = (g: Game, nat: string | null): Wish[] => wishesOf(g, nat).filter((w) => w.came === g.turn && w.force === undefined);
/**
 * (The playtest of whole campaigns, 26 December 2026: YOUR BREAKTHROUGH FORCE IS READY filled the screen 204 times in 45
 * wars, twelve times in one German war of thirty months.) A card stops the war, so it is kept for the first of its kind:
 * which of these, a way of fighting ('force:break') or a unit ('corps:arm'), he has had no card for in this war. Those
 * are written down as told.
 */
export function newHere(g: Game, nat: string, keys: string[]): string[] {
  const mine = [...new Set(keys)].filter((k) => g.flags[`here:${nat}:${k}`] === undefined);
  for (const k of mine) g.flags[`here:${nat}:${k}`] = g.turn;
  return mine;
}
/** Six turns on the slip: there are few of them in a war, and the day one is handed over keeps its card, by itself or in a force. */
export const ALWAYS = ['ship:bb', 'ship:cv'];
/** As a month opens: which of the units he asked for by themselves have a card. */
export function wishCards(g: Game, nat: string): void {
  for (const w of wishesCame(g, nat)) if (newHere(g, nat, [w.key]).length || ALWAYS.includes(w.key)) w.card = true;
}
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
  // (The units of a force stay on the list until the last of them has come and been told of.)
  const whole = (id: number): boolean => list.some((x) => x.force === id && (x.came === undefined || x.came >= g.turn));
  list = list.filter((w) => w.came === undefined || w.came >= g.turn || (w.force !== undefined && whole(w.force)));
  for (const w of list) {
    if (w.order === undefined || w.came !== undefined) continue;
    const b = n.queue.find((x) => x.id === w.order);
    if (b) { w.due = Math.max(b.eta, b.waits === undefined ? 0 : g.turn + 1); continue; }
    if (w.due <= g.turn) { w.came = g.turn; delete w.by; delete w.men; continue; }
    delete w.order; delete w.placed; delete w.city; delete w.label; delete w.divs;
  }
  for (const w of list) if (w.works && w.came === undefined) fallen(g, nat, w);
  keep(g, nat, list);
  const gain = hands.gain();
  if (news) list = stillHad(g, nat, hands, list);
  for (const w of list) if (w.order !== undefined || w.came !== undefined) { delete w.by; delete w.men; }
  const cardOf = (cards: BoardUnit[] | undefined, w: Wish): BoardUnit | undefined => cards?.find((x) => bare(x.key) === w.key);
  /** The roads to those still to be ordered, from today; `first` 1 once this month's steps are taken. */
  const laid = (first: number): { w: Wish; aim: Aim }[] & { by?: Plan } => {
    const cards = hands.board()?.units, going: { w: Wish; aim: Aim }[] & { by?: Plan } = list.flatMap((w) => { const u = w.order === undefined && w.came === undefined ? cardOf(cards, w) : undefined; return u ? [{ w, aim: { ...aimOf(g, u, w), first } }] : []; });
    if (going.length) going.by = plan(g, nat, going.map((x) => x.aim), n.pp, gain, menPool(g, nat));
    return going;
  };
  const going = laid(0), by = going.by;
  // (What no unit needs may go into a larger corps.)
  const over = { money: by?.free.money ?? 0, men: by?.free.men ?? 0 };
  for (const i of by?.order ?? []) {
    const { w, aim } = going[i], did: string[] = [], lent = by!.lent.filter((x) => x.by === i && x.t === 0);
    let at = -1, room = by!.room[i];
    for (const x of lent) putAside(g, nat, x.of);
    for (let k = 0; k < 12; k++) {
      const u = cardOf(hands.board()?.units, w);
      if (!u) break;
      if (u.state === 'ready') {
        if (by!.at[i] > 0 || Math.min(n.pp, room) < aim.cost - 1e-6) break;
        const had = n.pp, stood = menRules(g) ? menLeft(g, nat) : Infinity;
        const b = hands.order(by!.city[i] >= 0 ? { ...u, city: by!.city[i] } : u, { money: aim.cost + over.money, men: aim.men + over.men }, w.ask ?? 0);
        if (!b) break;
        over.money = Math.max(0, over.money - Math.max(0, had - n.pp - aim.cost));
        if (Number.isFinite(stood)) over.men = Math.max(0, over.men - Math.max(0, stood - menLeft(g, nat) - aim.men));
        placedFor(g, w, b);
        const what = hands.words(u.key);
        did.push(`${what} ${manyOf(what) ? 'are' : 'is'} ordered${g.regions[b.line ?? b.region] ? ` in ${townName(g.regions[b.line ?? b.region])}` : ''}${u.cost > 0 ? ` for ${cash(had - n.pp)}` : ''}, ready ${label(g, b.eta)}`);
        // (A unit asked for earlier that waits for men lets this one go first.)
        const late = by!.gives.filter((x) => x.ahead === i && going[x.behind].w.order === undefined);
        for (const x of late) { const e = going[x.behind].w; e.gave = (e.gave ?? 0) + x.turns; }
        if (late.length) did.push(`${manyOf(what) ? 'they go' : 'it goes'} before ${firstWords(late.map((x) => ({ w: going[x.behind].w, turns: x.turns, men: x.men })))}`);
        at = b.line ?? b.region;
        break;
      }
      // (His men are his to call up. Every other press of the card's is the staff's, in the card's order.)
      const x = u.needs.find((y) => !y.ok && y.fix && y.fix.why === null && y.fix.do !== 'callup' && y.fix.do !== 'early' && y.fix.do !== 'rifles' && !('cost' in y.fix && Math.min(n.pp, room) < y.fix.cost - 1e-6));
      const f = x?.fix;
      if (!f || f.do === 'callup' || f.do === 'early' || f.do === 'rifles') break; // (rifle works, a level a press for years to come, are his to order)
      if (f.do === 'research') {
        if (!hands.research(f.id)) break;
        const t = techById(f.id)!;
        w.steps.push({ k: 'tech', text: t.name, a: g.turn, b: g.turn + f.turns });
        const off = lent.find((x) => x.tech === f.id);
        if (off) (w.lent ??= []).push({ of: off.of, tech: f.id, turn: g.turn });
        did.push(off ? `a team leaves ${techById(off.of)!.name}${untilWords(g, by!.back.get(off.of))} and begins ${t.name}, ready ${label(g, g.turn + f.turns)}` : `a team begins ${t.name}, ready ${label(g, g.turn + f.turns)}`);
      } else {
        const text = u.road.works ? worksText(g, u.road.works) : '', had = n.pp, b = hands.works(f.do, f.region);
        if (!b) break;
        room -= had - n.pp;
        (w.works ??= []).push(b.id);
        const same = w.steps.find((y) => y.k === f.do && y.a === g.turn);
        if (same) same.b = Math.max(same.b, b.eta);
        else { const lost = fellFor(g, list, w, 0); w.steps.push({ k: f.do, text, a: g.turn, b: b.eta }); did.push(`${lost?.what === f.do ? `${lost.town} has fallen, with the one that was going up there, so ` : ''}${f.do === 'factory' ? 'a factory goes' : b.harbour ? 'a harbour with a shipyard goes' : 'the shipyard goes'} up in ${townName(g.regions[f.region])}, ready ${label(g, b.eta)}`); }
        at = f.region;
      }
    }
    // (A step the card did not offer after all: its team goes straight back.)
    if (lent.some((x) => !w.steps.some((y) => y.k === 'tech' && y.a === g.turn && y.text === techById(x.tech)?.name))) takeUp(g, nat);
    if (did.length) out.push({ w, did: did.join('; and '), at });
  }
  // What the next steps take is put by, of the treasury and of the reserve of men.
  // (At war the men are here one month and gone the next. The same playtest: Japan's treasury held all but 80 of the heavy
  // tanks' 8,800 the day he asked, the staff kept 1,271, for the men were three turns away, and the towns had the rest;
  // in October the men were there and the money was not, in November the money and not the men.) So where the men are
  // near, the whole price lies ready.
  for (const w of list) { delete w.by; delete w.men; }
  const left = laid(1), then = left.by, war = n.atWar.length > 0;
  if (then) for (const [i, { w, aim }] of left.entries()) {
    if (aim.road.stuck) continue;
    const near = war && then.men[i] > 0 && then.men[i] <= LATE && then.else[i] <= LATE;
    const money = near ? (aim.road.works?.costs ?? []).reduce((x, y) => x + y, 0) + aim.cost : then.money[i];
    if (money > 1e-6) w.by = money;
    if (then.heads[i] > 1e-6) w.men = then.heads[i];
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

/** The town that fell with works for it, or for another unit of its force, still going up: this month, or no more than `ago` turns back. */
export const fellFor = (g: Game, list: Wish[], w: Wish, ago: number): Wish['fell'] => list.find((x) => x.fell !== undefined && g.turn - x.fell.turn <= ago && (x === w || (w.force !== undefined && x.force === w.force)))?.fell;
/**
 * Works that were going up for it in a town the enemy has taken since are no step of its road any more. (China, 26 December
 * 2026: Foochow fell in November with the shipyard half built. His staff began another at Ningpo that month, and the
 * cruiser's card said "Shipyard at Foochow, ready February 1940" for two months more.) The order stays where it is: the
 * works stand if the town is his again on the day.
 */
function fallen(g: Game, nat: string, w: Wish): void {
  for (const b of g.nations[nat].queue) {
    const r = g.regions[b.region];
    if (!w.works!.includes(b.id) || r.ctrl === nat) continue;
    const town = townName(r), what = b.item === 'factory' ? 'factory' : 'yard';
    w.works = w.works!.filter((x) => x !== b.id);
    w.steps = w.steps.filter((x) => x.k !== what || x.b <= g.turn || !x.text.endsWith(town));
    w.fell = { town, what, turn: g.turn };
  }
}

/** "your heavy tanks, which wait for men and come 2 turns later for it": the units one goes before. */
export function firstWords(late: { w: Wish; turns: number; men: boolean }[]): string {
  const names = askedNames(late.map(({ w }) => w)).map((x) => `your ${x}`), many = names.length > 1 || manyOf(late[0].w.group ?? late[0].w.name), most = Math.max(...late.map((x) => x.turns));
  return `${names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0]}, which ${late.every((x) => x.men) ? `${many ? 'wait' : 'waits'} for men and ` : ''}${many ? 'come' : 'comes'} ${most >= MOST - LATE ? 'much' : most === 1 ? 'a turn' : `${most} turns`} later for it`;
}

function tell(g: Game, nat: string, x: { w: Wish; did: string; at: number }, what: string): void {
  headline(g, 'info', x.w.order !== undefined ? `Your staff has done what you asked: ${x.did}.` : `Toward ${what}: ${x.did}.`, nat, x.at >= 0 ? x.at : undefined);
  if (x.w.steps.some((s) => s.k === 'tech' && s.a === g.turn)) notFree(g, nat);
}
/** The laboratories' own line said a team was free: it is not, and which work it went on to is said in its place. */
function notFree(g: Game, nat: string): void {
  for (const h of g.headlines) if (h.turn === g.turn && h.nat === nat && h.kind === 'info') h.text = h.text.replace(/ A research team is free for new work\.$/, '');
}
