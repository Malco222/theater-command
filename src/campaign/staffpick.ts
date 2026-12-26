// Your staff suggests a raid (release 2; the air battle tester, 26 December 2026). A list of targets is in order of
// distance and says nothing of which one pays, so a new player flew the nearest: a chance of one in ten. With the flag
// 'staffpick' on, the pages of airpages.ts start with the raid that wins the most for what it should cost, and with the
// groups it needs. It reads the raid card's own forecasts and nothing else, so the player is told no more than the cards
// would tell him one by one; nothing here is written, and no computer nation reads it. The numbers, what they were held
// against and the words are data/campaign/staffpick.json's.
import data from '../../data/campaign/staffpick.json';
import type { RaidKind, RaidPlan, RaidTarget } from './airwar';
import type { Game } from './types';
import { allied } from './game';
import { previewRaid, raidTargetsFor } from './turn';

interface Rules { least: number; more: number; look: number; glance: { near: number; look: number }; idle: number; rail: number; trade: number; kinds: number; says: { on: string; off: string } }
export const STAFFPICK = data as unknown as Rules;

/** The switch as set (the options row). */
export const staffPickSet = (g: Game): boolean => g.flags.staffpick === 1;
/** Switches it on or off in a campaign under way, in any month. */
export function setStaffPick(g: Game, on: boolean): boolean {
  if (on) g.flags.staffpick = 1;
  else delete g.flags.staffpick;
  return staffPickSet(g);
}
/** True where it reads: the switch on, in the grand campaign. */
export const staffPickOn = (g: Game): boolean => g.flags.staffpick === 1 && g.flags.open === 1;

/** The kinds the staff has a word on: every raid but a flight that only takes photographs. */
const KINDS: RaidKind[] = ['bomb', 'night', 'ground', 'line', 'town', 'superiority', 'strike', 'fleet', 'harbour', 'airfield'];

/** The chance a card promises: the low end of its band where the target is out of sight (the fog on raids). */
export const sureChance = (p: RaidPlan): number => (p.fog && !p.fog.live ? p.fog.success[0] : p.success);
/** The most a card has hope of: the high end of that band. */
export const topChance = (p: RaidPlan): number => (p.fog && !p.fog.live ? p.fog.success[1] : p.success);
/** What a raid should win over what it should cost, in aircraft. */
export const netOf = (p: RaidPlan): number => (p.worth ?? 0) + p.foeLossN - p.bomberLossN - p.fighterLossN;

/** What a raid should cost the enemy, in aircraft. */
const toWin = (p: RaidPlan): number => (p.worth ?? 0) + p.foeLossN;
/** Whether the raid does what it is for: no raid whose own card says that too few aircraft go to do it is worth the staff's word. */
function doesIt(p: RaidPlan): boolean {
  const f = p.figures;
  if (p.kind === 'ground') return Math.round((f.organisation ?? 0) * 100) > 0;
  if (p.kind === 'line') return (f.works ?? 0) >= 0.05;
  if (p.kind === 'airfield') return !!f.field && (f.field.shut || f.field.levels > 0 || f.field.ground > 0);
  if (p.kind === 'strike') return Math.round((f.ships ?? 0) * 100) > 0 || (f.trade?.share ?? 0) >= STAFFPICK.trade;
  if (p.kind === 'fleet' || p.kind === 'harbour') return !!f.sunk && Object.values(f.sunk).some((n) => n >= 0.15);
  return true;
}
/** Whether anything comes of it: it does what it is for, and costs the enemy an aircraft or its worth. */
export const gains = (p: RaidPlan): boolean => doesIt(p) && toWin(p) >= 1;
/**
 * How far the raid is of use beside what it wins. A raid on troops or on their fieldworks readies them for an attack in
 * the same month, and one by bombers on a place without industry goes for its railway: where no army of his side stands
 * beside them, or the line will hardly be cut, it wins the fighters it draws up and little else.
 */
function useOf(g: Game, p: RaidPlan): number {
  const r = g.regions[p.target];
  if (p.kind === 'ground' || p.kind === 'line') return r.nb.some((j) => g.regions[j].units.some((u) => !u.dead && allied(g, u.nat, g.human!))) ? 1 : STAFFPICK.idle;
  if (p.kind === 'bomb' || p.kind === 'night') return r.fac > 0 || (p.figures.rail ?? 0) >= STAFFPICK.rail ? 1 : STAFFPICK.idle;
  return 1;
}

/**
 * As few fighter groups as do it (23 groups sent over Sicily where the first 3 gave the same chance, and every one leaves
 * its patrol at home): the shortest run of the `more` that could join, nearest first, that comes within two points of what
 * all of them bring and loses hardly a bomber more. `weigh(n)` is the raid with the first n of them. Null where it cannot
 * be flown with them.
 */
export function fewestFighters(p: RaidPlan, more: number, weigh: (n: number) => RaidPlan): { plan: RaidPlan; send: number; few: number } | null {
  const all = weigh(more);
  if (all.why) return null;
  const points = (x: RaidPlan): number => Math.round(x.success * 100), few = Math.max(2, Math.ceil(p.bombers * 0.02));
  const does = (x: RaidPlan): boolean => !x.why && points(all) - points(x) <= 2 && Math.round(x.bomberLossN) - Math.round(all.bomberLossN) < few && (!!all.tooFew || !x.tooFew);
  let plan = all, send = more;
  for (let lo = 1; lo < send;) {
    const mid = (lo + send) >> 1, x = weigh(mid);
    if (does(x)) { plan = x; send = mid; } else lo = mid + 1;
  }
  return { plan, send, few };
}

export interface StaffPick {
  kind: RaidKind;
  /** How many targets were weighed. */
  of: number;
  /** The raid worth flying, its target and what it wins (netOf, less where it helps no army), or null where none is. */
  pick: { target: RaidTarget; plan: RaidPlan; gain: number } | null;
  /** The best chance on the list, whether or not it is worth flying, first of the raids that would do something; null where nothing on it can be flown. */
  best: { target: RaidTarget; plan: RaidPlan } | null;
}

/**
 * The raid of one kind the staff would fly, of the targets in reach of all his groups or of one (`group`, as on its page).
 * `plans` keeps each target's card as the page weighs it, so that no card is weighed twice.
 */
export function staffPick(g: Game, kind: RaidKind, all: RaidTarget[], group = -1, plans = new Map<number, RaidPlan>(), look = STAFFPICK.look): StaffPick {
  const lead = group >= 0 ? [group] : undefined;
  const cards = all.map((target) => {
    let plan = plans.get(target.id);
    if (!plan) plans.set(target.id, plan = previewRaid(g, kind, target.id, lead, true));
    return { target, plan };
  }).filter((x) => !x.plan.why);
  const out: StaffPick = { kind, of: all.length, pick: null, best: null };
  const good = (p: RaidPlan): boolean => sureChance(p) >= STAFFPICK.least && netOf(p) > 0 && gains(p);
  let joined = 0;
  const take = (target: RaidTarget, plan: RaidPlan, more: number): void => {
    const was = out.best?.plan;
    if (!was || (gains(plan) !== gains(was) ? gains(plan) : topChance(plan) > topChance(was))) out.best = { target, plan };
    if (!good(plan)) return;
    // (Its own groups alone, where the fighters of other fields add little.)
    const gain = netOf(plan) * useOf(g, plan);
    if (out.pick && gain <= out.pick.gain * (more > joined ? STAFFPICK.more : 1)) return;
    out.pick = { target, plan, gain };
    joined = more;
  };
  for (const x of cards) take(x.target, x.plan, 0);
  if (kind !== 'night') {
    const joins = (p: RaidPlan): number[] => p.seats.filter((x) => x.kind === 'ftr' && !x.why && !x.picked && x.aircraft >= 1).map((x) => x.id);
    let from: { target: RaidTarget; plan: RaidPlan } | null = null;
    for (const x of [...cards].sort((a, b) => toWin(b.plan) - toWin(a.plan)).slice(0, look)) {
      const more = joins(x.plan);
      if (!more.length) continue;
      const q = previewRaid(g, kind, x.target.id, [...x.plan.picked, ...more], true);
      if (q.why) continue;
      take(x.target, q, more.length);
      if (out.pick?.plan === q) from = x;
    }
    if (from && joined > 0) {
      const base = from.plan, more = joins(base);
      const few = fewestFighters(base, more.length, (n) => previewRaid(g, kind, from!.target.id, [...base.picked, ...more.slice(0, n)], true));
      if (few && good(few.plan)) out.pick = { target: from.target, plan: few.plan, gain: out.pick!.gain };
    }
  }
  return out;
}

/** The raids of every kind the staff would fly, the one that wins the most first, as many as the page PLAN A RAID has room for. */
export function staffPicks(g: Game): StaffPick[] {
  const { near, look } = STAFFPICK.glance;
  const all = KINDS.map((k) => staffPick(g, k, raidTargetsFor(g, k).slice(0, near), -1, undefined, look)).filter((x) => x.pick).sort((a, b) => b.pick!.gain - a.pick!.gain);
  // (One bombing raid of the two, by day or by night: the same bombers fly it.)
  const bombing = all.find((x) => x.kind === 'bomb' || x.kind === 'night');
  return all.filter((x) => x === bombing || (x.kind !== 'bomb' && x.kind !== 'night')).slice(0, STAFFPICK.kinds);
}
