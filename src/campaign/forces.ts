// A WHOLE FORCE AT ONE PRESS (release 2, behind the switch 'forces'; it reads with MAKE IT HAPPEN on, wish.ts).
//
// Brian, 24 December 2026: "I want the player to be able to build what they want based on how they want to attack or
// defend", and "fun and easy to know what is required to build these more advanced units". The BUILD screen asks "How do
// you want to fight?" and lit the units that serve each answer; which of them belong together, and how many of each, the
// player had to know. It matters more than any single unit: in the game's own battles, the same money each, infantry,
// tanks and guns together have up to 1.4 times the odds of the best of them alone against troops dug in on close ground,
// and gun crews alone are the worst buy there is.
//
// So each answer has its force (data/campaign/forces.json): a few of each unit, chosen by the land that lies ahead. He
// may add to it and take from it, and one press has his staff build the whole of it. Every unit of the force is a wish of
// its own, marked with the force it is for, so the steps, the money put by and the dates are those of wish.ts, and none
// of them is worked out twice. This file holds what makes them one: which units, how many, and when the whole is here.

import data from '../../data/campaign/forces.json';
import { greatPower } from './arsenal';
import { allied, headline } from './game';
import type { BoardUnit } from './raiseboard';
import { eliteOf } from './traits';
import { ALWAYS, dropWish, layWish, newHere, wishOn, wishesOf, type Wish } from './wish';
import type { Game } from './types';

export interface ForcePart { id: string; any: string[]; own?: string; why: string }
interface ForceWords { name: string; parts: ForcePart[]; counts: Record<string, Record<string, number>>; say: Record<string, string> }
export const FORCES = data as unknown as { far: number; long: number; most: number; own: number; all: number; dry: { turns: number; few: string; none: string; help: string; alone: string; under: string }; forces: Record<string, ForceWords> };

/** A force his staff is building: which way of fighting it is for, when he pressed, and the turn the whole of it is to stand. Its units are the wishes marked with its number. */
export interface Force {
  id: number; plan: string; name: string; since: number; due: number;
  /** The day he was last told of where it comes later than promised, and the turn the list told it (wish.ts noteLate). */
  told?: number; late?: number;
  /** The turn the last of it came. */
  came?: number;
  /** It has a card of its own on the screen that day: what of it he had none for before, by the keys of wish.ts newHere. Without it a line of the month's news tells of it. */
  card?: string[];
}

export const forcesSet = (g: Game): boolean => g.flags.open === 1 && g.flags['forces:on'] === 1;
export const forcesOn = (g: Game): boolean => forcesSet(g) && wishOn(g);
/** Turns the rule on or off in a campaign under way. Off, a force on its way goes on as the single units it is made of. False outside the grand campaign and in a war nobody plays. */
export function setForces(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['forces:on'] = 1;
  else {
    delete g.flags['forces:on']; delete g.forces;
    for (const list of Object.values(g.wishes ?? {})) for (const w of list) { delete w.force; delete w.group; }
  }
  return true;
}

export const forcesOf = (g: Game): Force[] => (forcesOn(g) ? g.forces ?? [] : []);
/** The units of a force, the ones that are here among them. */
export const unitsOf = (g: Game, f: Force): Wish[] => wishesOf(g, g.human).filter((w) => w.force === f.id);
export const forceDone = (g: Game, f: Force): boolean => unitsOf(g, f).every((w) => w.came !== undefined);

export type Ground = 'open' | 'close' | 'mountain';
/** The land his armies would fight for: the provinces across his borders that an enemy holds, or in peace those of his neighbours. Null where no land border has any. */
export function landAhead(g: Game, nat: string): Ground | null {
  const n = g.nations[nat], foes = new Set(n.atWar.filter((x) => g.nations[x]?.alive)), seen = new Set<number>();
  const across = (mine: (ctrl: string) => boolean): number[] => {
    seen.clear();
    for (const r of g.regions) if (r.ctrl === nat) for (const a of r.nb) if (mine(g.regions[a].ctrl)) seen.add(a);
    return [...seen];
  };
  const at = across((c) => foes.has(c)), land = at.length ? at : across((c) => c !== nat && !!g.nations[c]?.alive && !allied(g, nat, c));
  if (!land.length) return null;
  const share = (...t: string[]): number => land.filter((i) => t.includes(g.regions[i].terrain)).length / land.length;
  return share('mountain') >= 0.5 ? 'mountain' : share('plains', 'desert') >= 0.5 ? 'open' : 'close';
}

/** One line of a force: the part it plays, the unit that plays it here, and how many of them the force opens with. */
export interface Pick { part: ForcePart; u: BoardUnit; n: number; /** Every unit of the country's that may stand for it, this one too. */ may: readonly BoardUnit[] }
/** How many of a unit one force may hold. */
export const mostOf = (u: BoardUnit): number => (u.own && u.id !== 'heavy' ? FORCES.own : FORCES.most);
/** Whether a unit is there within the turns a force may wait, the money for it left out. */
export const near = (u: BoardUnit): boolean => !u.road.stuck && u.wait <= FORCES.far;

/**
 * The force that goes with a way of fighting, as his country can raise it: `ground` names the counts it opens with, and
 * the line that says why. Empty where the country can raise none of it (a landlocked country's ships).
 * `money` and `gain`, in the treasury's own measure, make it smaller for a country that would save for it for years.
 */
export function forceFor(g: Game, nat: string, plan: string, units: BoardUnit[], money: number, gain: number, chosen: Record<string, string> = {}): { picks: Pick[]; ground: string; say: string } {
  const F = FORCES.forces[plan];
  if (!F) return { picks: [], ground: '', say: '' };
  const own = eliteOf(nat), may = new Map(F.parts.map((p) => {
    const is = (id: string): BoardUnit[] => units.filter((u) => !u.road.stuck && (u.own && own ? u.key.startsWith('elite') && own.id === id : u.id === id && !u.key.startsWith('abroad')));
    return [p.id, [...new Set([...p.any.flatMap(is), ...(p.own && own?.kind === p.own ? is(own.id) : [])])]] as const;
  }));
  const card = (p: ForcePart): BoardUnit | undefined => { const all = may.get(p.id)!; return all.find((u) => u.key === chosen[p.id]) ?? all.find(near) ?? all[0]; };
  const have = new Map(F.parts.map((p) => [p.id, card(p)] as const)), tanks = have.get('tanks');
  let ground = F.counts.any ? 'any' : F.counts.great ? (have.get('bb') && greatPower(g, nat) ? 'great' : 'small') : landAhead(g, nat) ?? 'close';
  if (F.counts.foot && ground !== 'mountain' && !(tanks && near(tanks))) ground = 'foot';
  const counts = F.counts[ground], picks: Pick[] = [];
  for (const part of F.parts) {
    const u = have.get(part.id);
    let n = counts[part.id];
    if (n === undefined) continue;
    // (Mountain troops of his own there are few of; and where a part has no unit its place goes to the infantry.)
    const over = u && near(u) ? Math.max(0, n - mostOf(u)) : n;
    n -= over;
    if (u && !picks.some((x) => x.u === u)) picks.push({ part, u, n, may: may.get(part.id)! });
    if (over && part.id === 'peaks') { const men = picks.find((x) => x.part.id === 'men') ?? (have.get('men') ? { part: F.parts.find((p) => p.id === 'men')!, u: have.get('men')!, n: counts.men ?? 0, may: may.get('men')! } : undefined); if (men) { if (!picks.includes(men)) picks.push(men); men.n += over; } }
  }
  for (const men of picks.filter((x) => x.part.id === 'men')) if (!near(men.u)) men.n = 0;
  // (Smaller where it would take years to pay for: one of the largest count at a time, and never under one.)
  const bill = (): number => picks.reduce((t, x) => t + x.n * x.u.cost, 0);
  while (bill() > money + Math.max(0, gain) * FORCES.long) {
    const most = Math.max(...picks.map((x) => x.n));
    if (most < 2) break;
    picks.filter((x) => x.n === most).at(-1)!.n--;
  }
  return { picks: picks.some((x) => x.n > 0) ? picks : [], ground, say: F.say[ground] ?? '' };
}

/** Why no further force can be begun, or null: one at a time, until all of the last is ordered. */
export function whyNoForce(g: Game, nat: string): string | null {
  if (!forcesOn(g) || nat !== g.human) return 'Your staff does not build whole forces.';
  const f = forcesOf(g).find((x) => unitsOf(g, x).some((w) => w.order === undefined && w.came === undefined));
  return f ? `Your staff is still ordering your ${f.name.toLowerCase()}. Wait until all of it is on order, or stop it first.` : null;
}

/** He wants the whole of it: each unit a wish of its own, the ones soonest here first. `due` is the turn the last of them is to stand. */
export function addForce(g: Game, nat: string, plan: string, list: { u: BoardUnit; due: number }[]): Force | null {
  if (whyNoForce(g, nat) !== null || !list.length) return null;
  const f: Force = { id: Math.max(0, ...(g.forces ?? []).map((x) => x.id)) + 1, plan, name: FORCES.forces[plan].name, since: g.turn, due: Math.max(...list.map((x) => x.due)) };
  (g.forces ??= []).push(f);
  for (const { u, due } of list) Object.assign(layWish(g, nat, u, due), { force: f.id, group: f.name.toLowerCase() });
  return f;
}

/** He no longer wants it: his staff orders nothing more for it. What is ordered still comes, each unit by itself. */
export function dropForce(g: Game, nat: string, id: number): Force | null {
  const f = forcesOf(g).find((x) => x.id === id);
  if (!f) return null;
  for (const w of unitsOf(g, f)) { if (w.order === undefined && w.came === undefined) dropWish(g, nat, w); else { delete w.force; delete w.group; } }
  forget(g, f);
  return f;
}
function forget(g: Game, f: Force): void {
  const left = (g.forces ?? []).filter((x) => x !== f);
  if (left.length) g.forces = left; else delete g.forces;
}

/**
 * He has taken back an order his staff placed for a unit he asked for, by whichever press: he no longer wants that unit, or it
 * would be ordered again next month. Works he takes back are taken back for every unit still to be ordered that would have the
 * same begun again (`again`). A force is over once nothing more of it is to come: `whole` are those with nothing left, `rest`
 * those that go on, `here` those whose other units all came before. None of them is told of as given up, nor as complete.
 */
export function takenBack(g: Game, nat: string, w: Wish, again: (w: Wish) => boolean): { units: Wish[]; whole: Force[]; rest: Force[]; here: Force[] } {
  const units = [w, ...(w.order === undefined ? wishesOf(g, nat).filter((x) => x !== w && x.order === undefined && x.came === undefined && again(x)) : [])];
  const of = forcesOf(g).filter((f) => units.some((x) => x.force === f.id));
  for (const x of units) dropWish(g, nat, x);
  const whole = of.filter((f) => !unitsOf(g, f).length), here = of.filter((f) => !whole.includes(f) && forceDone(g, f));
  for (const f of here) for (const x of unitsOf(g, f)) { delete x.force; delete x.group; }
  for (const f of [...whole, ...here]) forget(g, f);
  return { units, whole, here, rest: of.filter((f) => !whole.includes(f) && !here.includes(f)) };
}

/** The forces whose last unit came as this month opened. */
export const forcesCame = (g: Game): Force[] => forcesOf(g).filter((f) => { const w = unitsOf(g, f); return w.length > 0 && forceDone(g, f) && w.some((x) => x.came === g.turn); });

/** The month's news of a force that has no card: the sentence, and as the month's report reads it (monthcard.ts), its name. */
export const forceNews = (f: Force, made: string): string => `Your ${f.name.toLowerCase()} is ready: ${made}.`;
export const FORCE_NEWS = new RegExp(`^Your (${Object.values(FORCES.forces).map((x) => x.name.toLowerCase()).join('|')}) is ready: .+\\.$`);
/** As a month opens: the forces that are whole now, each with its card where the way of fighting or a unit in it is new to him, or a battleship or a carrier is in it. Those without one are handed back, for a line of news. */
export function forceCards(g: Game): Force[] {
  return forcesCame(g).filter((f) => {
    const all = unitsOf(g, f).map((w) => w.key), fresh = newHere(g, g.human!, [`force:${f.plan}`, ...all]);
    if (fresh.length || all.some((k) => ALWAYS.includes(k))) f.card = fresh;
    return !f.card;
  });
}

/** As a month opens, after the staff's step: a force that was whole last month has been told of, and one that has lost every unit is given up. */
export function forceMonth(g: Game): void {
  for (const f of forcesOf(g).slice()) if (unitsOf(g, f).length) { if (forceDone(g, f)) f.came ??= g.turn; } else {
    forget(g, f);
    if (f.came === undefined) headline(g, 'info', `Your staff has given up your ${f.name.toLowerCase()}: your country can no longer raise any of it.`, g.human ?? undefined);
  }
}
