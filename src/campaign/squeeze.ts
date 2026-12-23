// Squeezing occupied land (release 2; Brian, 22 December 2026 02:54Z, "go" to the idea: "You take food, fuel and
// workers from a province you occupy. Your armies there get more supplies now, but the locals turn against you and
// partisans grow faster. It's a short-term loan against the future."). The numbers and the rule's words are in
// data/campaign/squeeze.json.
//
// An occupier can order more taken from any province whose people are neither its own nor an ally's. While the order
// stands the province gives it more money, supplies and oil (economy.ts, resources.ts), and the troops there live off
// the country when their supply columns are caught (columns.ts). Every month of it the people grow angrier. Anger is
// the loan's interest: it takes a share of all the province gives, now and for as long as it lasts after the order is
// lifted; it feeds the partisans on the roads (columns.ts partisansAt); from ANGRY up they blow up the railway and the
// factories; and the people help their own side's army when it comes (game.ts assess).
//
// A few months of it before an offensive pay. A year or two cost more than they bring. The same for every country; how
// hard a computer country squeezes is drawn for each war. The draws are the campaign's seed's own, never the game's
// dice. The whole of it is behind the flag 'squeeze' (the Options row 'Squeeze the occupied land'). Off, nothing is
// taken, no anger is kept, and every war is the war without it.

import data from '../../data/campaign/squeeze.json';
import { Rng, hashString } from '../core/rng';
import { governorOf, hallShare } from './buildings';
import { BUDGET, budgeted, provinceYield, upkeep } from './economy';
import { allied, headline, placeName, theName } from './game';
import { RES, fieldYield, resRules, suppliesTaken } from './resources';
import { endLandRun } from './breadstate';
import { cutRail, onNet, railCut, wreckFactory } from './rails';
import type { Corps, Game, OccupiedGround, Region } from './types';

export const SQUEEZE = data as unknown as {
  money: number; top: number; supplies: number; oil: number; column: number; rest: number;
  month: number; fallen: number; hard: number; ease: number;
  loss: number; partisans: number; help: number; from: number; strike: number; half: number; factory: number;
  words: [number, string][];
  ai: { least: number; most: number; calm: number; poor: number; each: number; stop: number; span: number; again: number };
};

export const squeezeOn = (g: Game): boolean => g.flags.open === 1 && g.flags.squeeze === 1;

/** The Options switch. Off, every order is lifted and the anger forgotten. */
export function setSqueeze(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.squeeze = 1;
  else { delete g.flags.squeeze; delete g.occ; }
  return squeezeOn(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`squeeze:${g.seed}:${key.join(':')}`)).next();
const same = (g: Game, a: string, b: string): boolean => a === b || allied(g, a, b);

/** True for ground this country occupies: it holds it, and the people are neither its own nor an ally's. */
export const occupies = (g: Game, nat: string, r: Region): boolean =>
  r.ctrl === nat && !!r.owner && !same(g, r.owner, nat) && !(r.vichy && nat === 'FRA');

/** What is kept of a province for the country that occupies it now, or undefined where nothing is (always with the switch off). */
function kept(g: Game, r: Region): OccupiedGround | undefined {
  const o = g.occ?.[r.id];
  return o && o.by === r.ctrl && squeezeOn(g) && occupies(g, o.by, r) ? o : undefined;
}

/** True while more is taken from the province. */
export const squeezed = (g: Game, r: Region): boolean => kept(g, r)?.since !== undefined;
/** The people's anger at their occupier, 0 to 100. */
export const angerOf = (g: Game, r: Region): number => kept(g, r)?.anger ?? 0;
export const angerWord = (a: number): string => SQUEEZE.words.reduce((w, [from, word]) => (a >= from ? word : w), SQUEEZE.words[0][1]);

// ---- What it gives, and what the anger costs --------------------------------------------------------------------

/** The share of what a province gives that still comes in through the people's anger: 1 where there is none. */
const through = (anger: number): number => 1 - (SQUEEZE.loss * anger) / 100;

/** An occupier's share of a province's money, with `share` what it gets anyway: more while it is squeezed, less for the anger. */
export function moneyShare(g: Game, r: Region, share: number): number {
  const o = kept(g, r);
  if (!o) return share;
  return (o.since !== undefined ? Math.max(share, Math.min(SQUEEZE.top, share + SQUEEZE.money)) : share) * through(o.anger);
}

/** The same for its supplies, and for the oil of a captured field. */
export function goodsShare(g: Game, r: Region, share: number, good: 'sup' | 'oil'): number {
  const o = kept(g, r);
  if (!o) return share;
  return (o.since !== undefined ? Math.min(1, share + (good === 'oil' ? SQUEEZE.oil : SQUEEZE.supplies)) : share) * through(o.anger);
}

/** The troops standing on squeezed ground live off the country: a lost column costs them less. `share` is what their column brought. */
export function offTheLand(g: Game, c: Corps, share: number): number {
  const o = g.occ && kept(g, g.regions[c.reg]);
  return o && o.since !== undefined && same(g, c.nat, o.by) ? 1 - (1 - share) * (1 - SQUEEZE.column) : share;
}
/** And they eat better: what it does for a corps' month of rest, 1 anywhere else. */
export function betterFed(g: Game, c: Corps): number {
  const o = g.occ && kept(g, g.regions[c.reg]);
  return o && o.since !== undefined && same(g, c.nat, o.by) ? 1 + SQUEEZE.rest : 1;
}

/** What the anger adds to the partisans on a province's roads, before the garrison is counted. */
export const angryBands = (g: Game, r: Region): number => (g.occ ? (SQUEEZE.partisans * angerOf(g, r)) / 100 : 0);

/** What the people's help is worth to an army that comes to free them, 1 where there is none. */
export function peopleHelp(g: Game, nat: string, r: Region): number {
  const o = g.occ && kept(g, r);
  if (!o || o.anger <= 0 || same(g, nat, o.by)) return 1;
  return same(g, nat, r.owner) || !g.nations[r.owner]?.alive ? 1 + (SQUEEZE.help * o.anger) / 100 : 1;
}

// ---- The orders ------------------------------------------------------------------------------------------------------

/** Why more cannot be taken from this province, or null. */
export function whyNotSqueeze(g: Game, nat: string, reg: number): string | null {
  if (!squeezeOn(g)) return 'Squeezing the occupied land is switched off in Options.';
  const r = g.regions[reg];
  if (!r) return 'Click a province you occupy first.';
  if (r.ctrl !== nat) return `You do not hold ${placeName(r.name)}.`;
  if (!occupies(g, nat, r)) return r.owner === nat ? `The people of ${placeName(r.name)} are your own.` : `The people of ${placeName(r.name)} are an ally's.`;
  if (squeezed(g, r)) return `You are already taking more from ${placeName(r.name)}.`;
  return null;
}

/** Orders more taken from a province. Returns why not, or null when it is done. */
export function squeezeLand(g: Game, nat: string, reg: number): string | null {
  const why = whyNotSqueeze(g, nat, reg);
  if (why) return why;
  const r = g.regions[reg];
  // (Nobody squeezes and feeds the same people: its bread trains stop, bread.ts.)
  endLandRun(g, reg);
  (g.occ ??= {})[reg] = { by: nat, since: g.turn, anger: kept(g, r)?.anger ?? 0 };
  return null;
}

/** Lifts the order. The anger stays, and dies down with the months. */
export function easeLand(g: Game, nat: string, reg: number): string | null {
  const r = g.regions[reg];
  if (!r || r.ctrl !== nat || !squeezed(g, r)) return 'No more than usual is being taken from this province.';
  const o = g.occ![reg];
  if (o.anger > 0) delete o.since; else drop(g, reg);
  return null;
}

function drop(g: Game, reg: number): void {
  delete g.occ![reg];
  if (!Object.keys(g.occ!).length) delete g.occ;
}

/** Every province a country occupies, the richest first. */
export const occupiedLand = (g: Game, nat: string): Region[] => g.regions.filter((r) => occupies(g, nat, r))
  .map((r) => ({ r, w: provinceYield(g, r, nat).total })).sort((a, b) => b.w - a.w || a.r.id - b.r.id).map((x) => x.r);

/** The same order for every province it occupies at once. Returns how many it changed. */
export function squeezeAll(g: Game, nat: string, on: boolean): number {
  let n = 0;
  for (const r of g.regions) if (occupies(g, nat, r) && (on ? squeezeLand(g, nat, r.id) : easeLand(g, nat, r.id)) === null) n++;
  return n;
}

/** Divisions of the occupier's side standing on a province. */
export const garrison = (g: Game, r: Region): number => r.units.reduce((t, c) => t + (!c.dead && same(g, c.nat, r.ctrl) ? c.divs : 0), 0);

/** How much the anger rises there in a month of taking more. */
export function angerStep(g: Game, r: Region): number {
  const step = g.nations[r.owner]?.alive ? SQUEEZE.month : SQUEEZE.fallen;
  return Math.max(1, step - (governorOf(g, r) === 'hard' ? SQUEEZE.hard : 0));
}

/** The chance that the partisans strike in a province this month, by its anger and its garrison. */
export function strikeChance(g: Game, r: Region): number {
  const a = angerOf(g, r);
  if (a < SQUEEZE.from) return 0;
  const held = garrison(g, r);
  return ((SQUEEZE.strike * a) / 100) * (1 - held / (held + SQUEEZE.half));
}

export interface OccupiedRow {
  reg: number;
  /** Whose people they are. */
  people: string;
  squeezed: boolean;
  /** How many months more has been taken, this one counted. */
  months: number;
  anger: number;
  word: string;
  divisions: number;
  /** The money it gives a month now, and what it would give with the order the other way round. */
  money: number;
  other: number;
  /** The supplies it sends a month (food, steel, ammunition), and what it would with the order the other way round. */
  goods: number;
  otherGoods: number;
  /** The oil, the same two ways: nothing where there is no field. */
  oil: number;
  otherOil: number;
  /** The chance of a partisan strike there this month. */
  strike: number;
}

/** One occupied province as the room shows it. */
export function occupiedRow(g: Game, r: Region): OccupiedRow {
  const on = squeezed(g, r), anger = angerOf(g, r);
  const money = provinceYield(g, r).total;
  // (Every part of what it pays goes by the one share, economy.ts, so the other order's money is in proportion.)
  const bare = BUDGET.occupied + hallShare(g, r), more = Math.max(bare, Math.min(SQUEEZE.top, bare + SQUEEZE.money));
  const goods = resRules(g) ? suppliesTaken(g, r) : 0, oil = resRules(g) ? fieldYield(g, r) : 0;
  const S = RES.sup.occupied, O = RES.oil.occupied, moreS = Math.min(1, S + SQUEEZE.supplies), moreO = Math.min(1, O + SQUEEZE.oil);
  return {
    goods, otherGoods: on ? (goods * S) / moreS : (goods * moreS) / S, oil, otherOil: on ? (oil * O) / moreO : (oil * moreO) / O,
    reg: r.id, people: r.owner, squeezed: on, months: on ? g.turn - g.occ![r.id].since! + 1 : 0, anger, word: angerWord(anger),
    divisions: Math.round(garrison(g, r)), money, other: on ? (money * bare) / more : (money * more) / bare, strike: strikeChance(g, r),
  };
}

// ---- The month -----------------------------------------------------------------------------------------------------------

const listed = (rs: Region[]): string => {
  const names = rs.slice(0, 3).map((r) => placeName(r.name)), rest = rs.length - names.length;
  if (rest > 0) return `${names.join(', ')} and ${rest} more ${rest === 1 ? 'province' : 'provinces'}`;
  return names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0];
};

/** As the month turns (turn.ts): anger grows where more is taken and dies down where it is not, and the angry strike. */
export function squeezeMonth(g: Game): void {
  if (!g.occ || !squeezeOn(g)) return;
  const roused: Region[] = [], rails: Region[] = [], works: Region[] = [];
  const ids = Object.keys(g.occ).map(Number).sort((a, b) => a - b);
  for (const id of ids) {
    const r = g.regions[id], o = kept(g, r);
    if (!o || !g.nations[o.by]?.alive) { drop(g, id); continue; }
    const before = o.anger;
    if (o.since !== undefined) o.anger = Math.min(100, o.anger + angerStep(g, r));
    else {
      o.anger = Math.max(0, o.anger - SQUEEZE.ease);
      if (o.anger <= 0) { drop(g, id); continue; }
    }
    if (o.by === g.human && before < SQUEEZE.from && o.anger >= SQUEEZE.from) roused.push(r);
    if (draw(g, g.turn, 'strike', id) >= strikeChance(g, r)) continue;
    const people = g.nations[r.owner], by = people?.alive ? r.owner : undefined;
    const factory = draw(g, g.turn, 'what', id) < SQUEEZE.factory || !onNet(id) || railCut(g, id);
    const hit = factory ? wreckFactory(g, r) : cutRail(g, id, 'saboteurs', by);
    if (hit && g.human && (o.by === g.human || same(g, g.human, r.owner))) (factory ? works : rails).push(r);
  }
  if (!g.human) return;
  if (roused.length) headline(g, 'event', `The people of ${listed(roused)} are angry at what you take from them. Expect partisans on the roads, and at the railways and factories.`, g.human, roused[0].id);
  for (const mine of [true, false]) {
    const side = (rs: Region[]): Region[] => rs.filter((r) => (r.ctrl === g.human) === mine);
    const cut = side(rails), hit = side(works), kind = mine ? 'event' : 'info';
    if (cut.length) headline(g, kind, `Partisans blow up the railway in ${listed(cut)}${mine ? '. Your engineers must mend it' : ', behind the occupier\'s lines'}.`, cut[0].ctrl, cut[0].id);
    if (hit.length) headline(g, kind, `Partisans wreck a factory in ${listed(hit)}${mine ? '. It stands idle until it is rebuilt' : ', behind the occupier\'s lines'}.`, hit[0].ctrl, hit[0].id);
  }
}

/** How hard a computer country squeezes in this war, 0 to 1: drawn for each country from the campaign's seed. */
export const hardness = (g: Game, nat: string): number => SQUEEZE.ai.least + (SQUEEZE.ai.most - SQUEEZE.ai.least) * draw(g, 'hard', nat);

/** A computer staff's month (turn.ts stepAI): orders lifted where the anger has grown too great, and new ones where it needs the goods. */
export function aiSqueeze(g: Game, nat: string): void {
  if (nat === g.human || !squeezeOn(g) || !budgeted(g)) return;
  const n = g.nations[nat], A = SQUEEZE.ai;
  if (!n?.alive) return;
  const h = hardness(g, nat), stop = A.stop + A.span * h;
  const land = occupiedLand(g, nat);
  if (!land.length) return;
  // (It keeps the peace along the roads its own lorries took last month: a band there costs the front more than the
  // province could give. What the player reads on his own columns' roads, a staff reads on its own.)
  const roads = new Set((g.columns?.[nat] ?? []).flatMap((run) => run.path));
  let on = 0;
  for (const r of land) {
    if (!squeezed(g, r)) continue;
    if (!n.atWar.length || angerOf(g, r) >= stop || roads.has(r.id)) easeLand(g, nat, r.id); else on++;
  }
  if (!n.atWar.length) return;
  const short = (n.res?.oilMet ?? 1) < 1 || (n.res?.supMet ?? 1) < 1 || n.pp < A.poor * upkeep(g, nat).reduce((t, l) => t + l.amount, 0);
  if (draw(g, g.turn, 'think', nat) >= (short ? h : h * A.calm)) return;
  const room = Math.ceil(land.length * h) - on;
  const fresh: Region[] = [];
  for (const r of land) {
    if (fresh.length >= Math.min(A.each, room)) break;
    if (squeezed(g, r) || angerOf(g, r) > A.again || r.since >= g.turn || roads.has(r.id)) continue;
    if (squeezeLand(g, nat, r.id) === null) fresh.push(r);
  }
  // (The people tell their own side of it.)
  const heard = g.human ? fresh.filter((r) => same(g, g.human!, r.owner)) : [];
  if (heard.length) headline(g, 'info', `Word comes out of ${listed(heard)}: ${theName(n)} is taking the people's food, fuel and labour. Their anger will feed the partisans.`, nat, heard[0].id);
}
