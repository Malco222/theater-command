// Tanks on the battle card (release 2; the land playtest of 15 December 2026, ODDS-5 and ODDS-2). Two switches, each by
// itself, the grand campaign's only, switched in any month:
//
// (a) "Tanks can hold against tanks" (tankStand). KIND gives an armoured corps attack 24 and defence 11, so two equal
//     tank armies met at 24 / 11: 2.5 to 1 for whoever attacked, and the attacker won 40 fights of 40 for a tenth of his
//     strength. The 11 is what tanks are worth at holding ground on foot, against men: thinly manned, no line of rifles.
//     Against tanks it is their guns that hold, and a gun counts as much standing as moving, and more behind a crest
//     with only the turret showing. So a defending armoured corps' worth rises from its 11 to STAND with the share of
//     the attack that is itself armour: nothing changes against an attack on foot, and against an attack all of tanks it
//     is the attacker's own 24 and an eighth more. The record: BRL Memorandum Report 798 (Hardison, 1954), the US 3rd
//     and 4th Armored Divisions, August to December 1944, 77 tank fights: attacking, the Allies lost 23 in a hundred of
//     their tanks and the Germans they came at 33; attacked, they lost 7 and the Germans 60; the defence fired first in
//     57 of 68 fights, and the side that did seldom lost.
//
// (b) "The odds count how good the tanks are" (tankWorth). The field weighs every tank's blow on a tank by whether her gun
//     gets through that face at that range and puts her out (battle/land/armour.ts), so at equal card odds a corps in
//     Panthers beat one in Shermans nine times in ten, and the card said nothing of it. On, the card reads the same sheet
//     for the same models (each side's own by its own research: kitVehicleOf, never its flag's record or the month) and
//     multiplies the odds by what the field makes of it, fitted to the field below.
//
// Never twice: the field lays its blocks at the card's A and D, so (b)'s term rides with the ticket (Reckoning.tanks) and
// the field takes it back out when it weighs the shells itself (LandBattle.measured, sim.ts): there the shells are the
// term. (a) is no such term: the field has nothing of its own for it, so it stays in the blocks' power.

import { turnToDate } from '../core/ticket';
import { armourWeight, kitVehicleOf } from '../battle/land/armour';
import { LAND } from '../battle/land/rules';
import { supportRules } from './support';
import { kitYear } from './tech';
import type { TicketLine } from '../core/ticket';
import { KIND, type Game, type Kind } from './types';

/** "Tanks can hold against tanks": the campaign's switch, read at every use. */
export const tankStandOn = (g: Game): boolean => supportRules(g) && g.flags.tankStand === 1;
/** Switches it, in any month: answers whether it is on. */
export function setTankStand(g: Game, on: boolean): boolean {
  if (on) g.flags.tankStand = 1;
  else delete g.flags.tankStand;
  return tankStandOn(g);
}
/** "The odds count how good the tanks are": the campaign's switch, read at every use. */
export const tankWorthOn = (g: Game): boolean => supportRules(g) && g.flags.tankWorth === 1;
/** Switches it, in any month: answers whether it is on. */
export function setTankWorth(g: Game, on: boolean): boolean {
  if (on) g.flags.tankWorth = 1;
  else delete g.flags.tankWorth;
  return tankWorthOn(g);
}

export const TANK_CARD = {
  /** (a) An armoured division's defence against an attack all of tanks: its guns' 24, and an eighth for standing hull-down. */
  stand: 27,
  /**
   * (b) How the field's own weights come together on the card, fitted to it (landfix round 2, tankcard: 4,300 fights of two
   * equal tank armies, 48 pairings of the drawn models at every kit, each spread over the odds; the fitted card's even
   * point is the field's within 5 in a hundred, 4 of them the sample's own noise; the notes have the table).
   *   range, side: the field's tank duel: metres apart, and the share of its blows that land on a side or a rear plate.
   *   power: the odds go as (their blow on ours / ours on theirs) to this power.
   *   apart: where the two are far apart in quality the attack makes a little less of it either way: few good tanks
   *     are too few to carry the ground, and few good ones standing are hard to shift. At most this, in the odds' logarithm.
   *   stall: an attack whose guns hardly get through runs out of day before the defence breaks, whatever comes back at it:
   *     its odds are never better than this times what its blows weigh.
   *   meet: where infantry share the fight, tanks meet tanks only as far as the side with the fewer of them allows, and for
   *     less again, since many of their shells go at the men: a side half tanks fights at 27 in a hundred of what the
   *     tanks would make of it alone, not 50 (fitted to 2,300 fights of tanks and infantry in seven shapes of army; the
   *     card's even point is the field's within 6 in a hundred there, 13 at the worst).
   */
  range: 160, side: 0.23, power: 0.45, apart: 0.15, stall: 1.7, meet: 1.68,
};

/** One corps, or a battle group's lent division, as it weighs on the field: its nation, its arm and its weight. */
export interface Weighed { nat: string; kind: Kind; w: number }

const total = (xs: Weighed[]): number => xs.reduce((a, x) => a + x.w, 0);

/** The share of a side's weight that is armour, 0 to 1. */
export const armourShare = (xs: Weighed[]): number => { const all = total(xs); return all > 0 ? total(xs.filter((x) => x.kind === 'arm')) / all : 0; };

/** (a) What a defending armoured corps' worth is multiplied by against this attack: 1 against men on foot. */
export const standMul = (attack: Weighed[]): number => 1 + (TANK_CARD.stand / KIND.arm.def - 1) * armourShare(attack);

/** The tank a nation's armour fights in, as the field picks her (each army its own kit): by its own research. */
export function tankOf(g: Game, nat: string): { model: string; year: number } | null {
  const year = kitYear(g, nat) ?? turnToDate(g.turn).year, model = kitVehicleOf('arm', nat, year);
  return model ? { model, year } : null;
}

/** What a tank's blow on a tank weighs on the field, over the plates it lands on (1 at the field's par). Null where unknown. */
export function blowWeight(by: { model: string; year: number }, on: string, turn: number): number | null {
  const w = (f: 'front' | 'side'): number | null => armourWeight(by.model, on, f, TANK_CARD.range, turn, LAND.armour.lo, LAND.armour.hi, by.year);
  const front = w('front'), side = w('side');
  return front === null || side === null ? null : front * (1 - TANK_CARD.side) + side * TANK_CARD.side;
}

/** (b) as the card prices it: what each side's strength is multiplied by, and the two tanks that meet for its line. */
export interface TankTerm {
  /** What the attack's and the defence's strength were multiplied by, already in A, D and odds (Reckoning.tanks). */
  att: number; def: number;
  /** The tank most of each side's armour fights in, and what her blow on the other's weighs. */
  ours: { model: string; blow: number }; theirs: { model: string; blow: number };
}

/**
 * How good each side's tanks are against the other's, on the odds: null where either side has none, or the sheet does not
 * know them. The two sides' weights as the ticket lays them ('guard': the town guard's, in the defence's). Tanks only
 * meet tanks in part of a fight that infantry share: with infantry on either side it tells for less.
 */
export function tankTerm(g: Game, att: Weighed[], def: Weighed[], guard = 0): TankTerm | null {
  const A = total(att), D = total(def) + guard;
  const mix = (xs: Weighed[], all: number): { nat: string; share: number; tank: { model: string; year: number } }[] => {
    const by = new Map<string, number>();
    for (const x of xs) if (x.kind === 'arm' && x.w > 0) by.set(x.nat, (by.get(x.nat) ?? 0) + x.w / all);
    return [...by].map(([nat, share]) => ({ nat, share, tank: tankOf(g, nat)! })).filter((x) => x.tank);
  };
  if (!(A > 0) || !(D > 0)) return null;
  const a = mix(att, A), d = mix(def, D);
  if (!a.length || !d.length) return null;
  const sum = (xs: { share: number }[]): number => xs.reduce((p, x) => p + x.share, 0), sa = sum(a), sd = sum(d), few = Math.min(1, sa, sd);
  // (How much of the fight is tank against tank, shared among the nations' tanks by what each brings.)
  const meet = few / (1 + TANK_CARD.meet * (1 - few)) / (sa * sd);
  let up = 1, back = 1;
  for (const x of a) for (const y of d) {
    const to = blowWeight(x.tank, y.tank.model, g.turn), fro = blowWeight(y.tank, x.tank.model, g.turn);
    if (to === null || fro === null) continue;
    up += meet * x.share * y.share * (to - 1); back += meet * x.share * y.share * (fro - 1);
  }
  const L = Math.log(up / back), T = Math.min(Math.exp(TANK_CARD.power * L - (TANK_CARD.apart * L * L) / (1 + L * L)), TANK_CARD.stall * up);
  const most = <X extends { share: number }>(xs: X[]): X => xs.reduce((p, x) => (x.share > p.share ? x : p));
  const m = most(a).tank, n = most(d).tank;
  return {
    att: Math.sqrt(T), def: 1 / Math.sqrt(T),
    ours: { model: m.model, blow: blowWeight(m, n.model, g.turn) ?? 1 }, theirs: { model: n.model, blow: blowWeight(n, m.model, g.turn) ?? 1 },
  };
}

/** The models as a player reads them, more than one. */
const NAMES: Record<string, string> = {
  LightTank: 'light tanks', MediumTank: 'medium tanks', PanzerIV: 'Panzer IVs', 'PanzerIV:short': 'short-gunned Panzer IVs', Panther: 'Panthers',
  Matilda: 'Matildas', Sherman: 'Shermans', T34: 'T-34s', 'T34-85': 'T-34/85s', CharB1: 'Char B1s', M13: 'M13s', Type97: 'Type 97s', 'Type97:47': 'long-gunned Type 97s', '7TP': '7TPs',
};
const nameOf = (m: string): string => NAMES[m] ?? 'tanks';

/** Which side the card's reader is on, if either: "your tanks" and "their tanks", else "the attackers'" and "the defenders'". */
export type Reader = 'att' | 'def' | null;
export const readerOf = (g: Game, att: Set<string>, def: Set<string>): Reader => (g.human === null ? null : att.has(g.human) ? 'att' : def.has(g.human) ? 'def' : null);

/** The card's label for (b)'s line, and for (a)'s. */
export const TANKS_LINE = 'Tank against tank', STAND_LINE = 'Tanks holding';

/** (b)'s line in plain words. Null where the tanks move the odds by less than 3 in a hundred. */
export function tankLine(t: TankTerm, reader: Reader): TicketLine | null {
  const T = t.att / t.def, pct = Math.round((T - 1) * 100);
  if (Math.abs(pct) < 3) return null;
  const whose = (s: 'att' | 'def'): string => (reader === null ? (s === 'att' ? 'the attackers\'' : 'the defenders\'') : s === reader ? 'your' : 'their');
  const effect = `Attack ${pct > 0 ? 'up' : 'down'} ${Math.abs(pct)}%`;
  const ours = nameOf(t.ours.model), theirs = nameOf(t.theirs.model);
  // (Neither gets through the other: the attack runs out of day.)
  if (t.ours.blow < 0.35 && t.theirs.blow < 0.35) return { label: TANKS_LINE, value: `Neither ${whose('att')} ${ours} nor ${whose('def')} ${theirs} can get through the other's armour: the attack breaks nothing`, effect };
  const s = pct > 0 ? 'att' : 'def', o = s === 'att' ? 'def' : 'att';
  const win = s === 'att' ? t.ours : t.theirs, lose = s === 'att' ? t.theirs : t.ours, k = win.blow / Math.max(0.05, lose.blow);
  const by = lose.blow < 0.35 ? `${whose(o)} guns hardly get through ${s === reader || reader === null ? 'the front of them' : 'their front'}`
    : `hit for hit ${whose(s)} guns do ${k < 1.95 ? `${Math.round((k - 1) * 100)}% more harm` : `about ${k < 2.5 ? 'twice' : `${Math.round(k)} times`} the harm`}`;
  const line = `${whose(s)} ${s === 'att' ? ours : theirs} outgun ${whose(o)} ${s === 'att' ? theirs : ours}: ${by}`;
  return { label: TANKS_LINE, value: line[0].toUpperCase() + line.slice(1), effect };
}

/** (a)'s line, where tanks stand against tanks: what it adds to the defending tanks' worth. Null where it adds nothing worth saying. */
export function standLine(mul: number, reader: Reader): TicketLine | null {
  const pct = Math.round((mul - 1) * 100);
  if (pct < 5) return null;
  const who = reader === 'def' ? 'Your tanks stand and fight theirs' : reader === 'att' ? 'Their tanks stand and fight yours' : 'The defenders\' tanks stand and fight the attackers\'';
  return { label: STAND_LINE, value: `${who} from cover: tank guns hold tanks far better than they hold men on foot`, effect: `Tank defence up ${pct}%` };
}
