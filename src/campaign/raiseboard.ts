// The BUILD screen's own page (release 2; Brian, 24 December 2026, 13:02Z: "I'm still confused on how we build vehicles
// bombers fighters ships beyond just infantry ... What is required in terms of buildings in the cities as well as
// resources in order to build these?", 13:04Z: "I want the player to be able to build what they want based on how they
// want to attack or defend", "fun and easy to know what is required to build these more advanced units").
//
// Everything the screen shows, worked out from the arsenal's own offers (arsenal.ts), so nothing here decides what may be
// ordered: every unit with its price, its turns and a tick or a cross for each thing it needs; what one press does about
// a need that is missing (research it, put up the factory, enlarge the yard); how many turns away the unit is until
// then; the ways of fighting a unit serves; and the country's factory cities with what each line of theirs has on it.
// It reads and never writes. It stands where Quick building does (quickbuild.ts): null with that switch off.
//
// Money is in production points here, as in the rest of the rules: the bridge shows it times BUDGET.scale.

import data from '../../data/campaign/raiseboard.json';
import { ARSENAL, greatPower, harbourSite, homePort, isCity, liftFull, offers, rifleWorksNext, stepsCost, whyNoWorks, worksOpensAt, yardLevel, type Hull, type Offer, type Wing } from './arsenal';
import { canCancel, canRaiseKind, eliteNeeds, hillWorks, isHome, needsOf } from './economy';
import { abroad as overThere, inExile } from './exile';
import { barredKind } from './ground';
import { busyLines, captured, cityTurns, freeLines, kindSlot, linesAt, nextFree, slotOf, worksAt, type Lines, type Slot } from './lines';
import { MEN_PER_DIV, type Build, type Game, type Kind, type Region } from './types';
import { govMul } from './government';
import { classGapLeft, classNow, earlyCall, menLeft, menRules } from './manpower';
import { QUICK, quick, quickNeeds, worksAreFactories } from './quickbuild';
import { gateOf, hasTech, locked, monthsFor, teamsOf, techById, techOf, whyNotResearch, whyNoPara, workOf } from './tech';
import { eliteOf, specialsOf, whyNoElite } from './traits';
import { PLAN_WORDS, whyNoPlans } from './plans';
import { roomsFor } from './billets';
import { riflesStand } from './rifles';
import { besieged } from './siege';
import { WIDER, widerView } from './wider';
import { townName } from './towns';
import { turnToDate } from '../core/ticket';

export const BOARD = data as unknown as {
  /** `exile`: the hint for a country led from its colonies (exile.ts), whose corps are raised in their ports. */
  groups: { id: BoardGroup; label: string; hint: string; exile?: string }[];
  plans: { id: string; label: string; hint: string; picks: string[] }[];
  /** A special formation's name where its own is too long for a card, by its id. */
  short: Record<string, string>;
  units: Record<string, { name: string; best: string; beware: string }>;
  cities: number;
};
export type BoardGroup = 'foot' | 'guns' | 'air' | 'sea';

/** One line of a unit's checklist. */
export interface BoardNeed {
  /** What it is about, which chooses its sign: 'works' a factory, 'yard', 'town', 'line' (a free factory, slip or town), 'tech', 'men', 'money', 'friend' (a seller abroad), 'field', 'rifles' (a nation that arms its new corps from a store of them), 'limit', 'other'. */
  k: 'works' | 'yard' | 'town' | 'line' | 'tech' | 'men' | 'rifles' | 'money' | 'friend' | 'field' | 'limit' | 'other';
  ok: boolean;
  /** "1 factory", "Tank arm research", "30,000 men": the need itself; and how the country stands with it. */
  text: string; tail: string;
  /** How many of them, for the card's short row of ticks: 0 where a tick says it all. */
  n: number;
  /** What one press does about it, or null: the technology to begin, the region and the work to order there, more of the country's people to call up (wider.ts), at a price in political capital, or the next class to call up early (manpower.ts), after which none comes of age for `gap` turns. `why` it cannot be pressed now, in full; `under`: what of that stands under the press, where the line itself says some of it already. */
  fix: { do: 'research'; id: string; label: string; turns: number; why: string | null; under?: string } | { do: 'factory' | 'yard' | 'rifles'; region: number; label: string; cost: number; turns: number; why: string | null } | { do: 'callup'; label: string; men: number; capital: number; turns: number; why: string | null; under?: string } | { do: 'early'; label: string; men: number; gap: number; turns: number; why: string | null } | null;
}

export interface BoardUnit {
  key: string; id: string; group: BoardGroup;
  name: string; best: string; beware: string;
  /** Set for one of the nation's own special formations. */
  own: boolean;
  /** What is delivered: '3 divisions', '100 fighters'. */
  size: string;
  cost: number; turns: number;
  /** The men it takes, in divisions' worth. */
  men: number;
  /** The rifles it takes from the store, for a nation that keeps one (China): they are its price where no money is asked. 0 for every other. */
  rifles: number;
  /** 'ready' can be ordered now, 'poor' waits on money alone, 'busy' on a factory, a slip or a town coming free, 'locked' on something the country lacks. */
  state: 'ready' | 'poor' | 'busy' | 'locked';
  why: string | null;
  /** Why no number of turns brings a locked one, in two words for its picture: 'no coast', 'no plans', 'enough', or ''. */
  tag: string;
  /** The city that builds it (-1 where none can now), and whether its many factories make it a turn quicker there. */
  city: number; faster: boolean;
  note: string;
  /** The turns until the first one could stand, with every missing need begun today and the price saved up beside it; the same as `turns` where nothing is missing. FAR or more where the treasury is not growing, or where something is missing that no press here brings. */
  away: number;
  /** Of those, the turns until the last missing thing but money is there. */
  wait: number;
  /** How many of them could be ordered at once now: by lines, money and men. */
  most: number;
  plans: string[];
  needs: BoardNeed[];
  /** What still stands between the country and it, as figures: for the staff that takes the steps by itself, and the road the card draws (wish.ts). */
  road: BoardRoad;
}

/** What a unit still waits on: `tech` what has to be researched, in its order; `works` the levels still to order in one place (the price of each, and the turns one takes), or `left`, the turns until those going up there stand; the turns until a line is free, until the men are there and until the rifles are; and `stuck`, something that no turn and no press of his staff's brings. */
export interface BoardRoad {
  tech: string[];
  works: { what: 'factory' | 'yard'; region: number; costs: number[]; turns: number; left: number } | null;
  line: number; men: number; arms: number; stuck: boolean;
  /** The turns until the men are there if more of the country's people are called up for it, which only the player may do; `men` counts the classes that come of age alone. */
  called: number;
  /** Every place that could take it, free or not: which it is ("12:works:0"), and the turns until it is free. Units that want the same place wait for each other there (wish.ts). Empty where the place itself is still to be built, and with that rule off. */
  lines: { id: string; free: number }[];
}

/** One place in a city where something is built: empty where `id` is ''. */
export interface BoardSlot { slot: Slot | 'new'; id: string; name: string; left: number; order: number; cancel: boolean }
export interface BoardCity { region: number; name: string; cap: boolean; works: number; yard: number; faster: boolean; captured: boolean; free: number; slots: BoardSlot[] }
export interface RaiseBoard {
  units: BoardUnit[];
  cities: BoardCity[];
  /** The road to the first tanks of a country that cannot build one yet, in a sentence, or ''. */
  road: string;
}

/** A corps the country can only raise at a smaller size than the arm's own (the bridge's boardSize). */
export interface Smaller { divs: number; cost: number; months: number; ok: boolean; why: string | null; note: string }

/** So many turns away that no number is said: the treasury never gets there as things stand. */
export const FAR = 100;

const plural = (n: number, one: string, many = `${one}s`): string => `${n} ${n === 1 ? one : many}`;
const inTurns = (n: number): string => (n <= 1 ? 'next turn' : `in ${n} turns`);
/**
 * The men a unit is short of: the press that calls up more of the player's people where his country may (wider.ts), and
 * the turns until there are enough, by such calls or by the classes that come of age, whichever is sooner; `age` by those
 * classes alone.
 *
 * Where no such call can go out today, and for a great power, which has none, the press calls the next class up early
 * (manpower.ts), if that brings enough. (26 December 2026: a Japan of April 1943 with 38,000 in the treasury and no man in
 * the reserve read "15,000 men, you have 0" on every card, and tanks for April 1950. 75,000 men were one press away, on a
 * page the card did not name.)
 */
function menNeed(g: Game, nat: string, heads: number, men: number): { need: BoardNeed; turns: number; age: number } {
  const short = heads - men * MEN_PER_DIV, ok = short <= 1e-6;
  const need: BoardNeed = { k: 'men', ok, text: `${people(heads)} men`, tail: `you have ${people(men * MEN_PER_DIV)}`, n: 0, fix: null };
  if (ok) return { need, turns: 0, age: 0 };
  const mul = govMul(g, nat, 'men'), month = classNow(g, nat, mul) * MEN_PER_DIV;
  const age = Math.min(FAR, month > 0 ? Math.ceil(short / month - 1e-9) + classGapLeft(g, nat) : FAR);
  let turns = age;
  const v = nat === g.human ? widerView(g) : null;
  if (v && v.men > 0 && (!v.why || v.wants)) {
    const first = v.wants === 'months' ? Math.max(1, (g.flags[`widet:${nat}`] ?? g.turn) + WIDER.gap - g.turn) : v.wants ? 1 : 0;
    turns = Math.min(turns, first + (Math.ceil(short / v.men - 1e-9) - 1) * WIDER.gap);
    need.fix = {
      do: 'callup', label: `Call up ${people(v.men)} more men`, men: v.men, capital: v.cost, turns: 0, why: v.why,
      ...(v.wants === 'months' ? { under: `The next call can go out in ${turnToDate(g.turn + first).label}.` } : {}),
    };
  }
  const early = nat === g.human && (!need.fix || need.fix.why !== null) ? earlyCall(g, nat, mul) : null;
  if (early && short <= early.divs * MEN_PER_DIV + 1e-6) {
    need.fix = { do: 'early', label: `Call up ${people(early.divs * MEN_PER_DIV)} men early`, men: early.divs * MEN_PER_DIV, gap: early.gap, turns: 0, why: null };
    turns = 0;
  }
  return { need, turns: Math.min(turns, FAR), age };
}

/** (forces.ts) What a call-up of more of the player's people does for units that take so many men together: the press and its price, and the turns until the men are there. Null where they are there already, or no more can be called. */
export function callUpFor(g: Game, nat: string, divs: number): { early: boolean; label: string; price: string; why: string | null; turns: number; /** The divisions it brings the men for. */ divs: number } | null {
  const m = menNeed(g, nat, divs * MEN_PER_DIV, menLeft(g, nat)), f = m.need.fix;
  return f?.do === 'callup' || f?.do === 'early' ? { early: f.do === 'early', label: f.label, price: callPrice(f), why: f.why, turns: m.turns, divs: Math.floor(f.men / MEN_PER_DIV + 1e-6) } : null;
}
/** What a call-up costs, in a few words: "20 political capital", "no more men for 6 turns". */
export const callPrice = (f: { do: 'callup'; capital: number } | { do: 'early'; gap: number }): string => (f.do === 'early' ? `no more men for ${plural(f.gap, 'turn')}` : `${f.capital} political capital`);

const people = (n: number): string => (n >= 1e6 ? `${(n / 1e6).toFixed(n >= 1e7 ? 0 : 1)} million` : Math.round(n / 100) * 100 >= 1000 ? (Math.round(n / 100) * 100).toLocaleString('en-US') : String(Math.max(0, Math.round(n))));

/** The unit an order is, for its picture, its words and the plans it serves: 'arm', 'heavy', 'ftr', 'bb'. */
export function unitOf(g: Game, nat: string, key: string, kind?: string): string {
  const [group, item = ''] = key.split(':');
  if (group === 'elite') { const u = specialsOf(g, nat).find((x) => x.id === item) ?? eliteOf(nat); return u?.kind === 'arm' ? 'heavy' : u?.kind ?? kind ?? 'inf'; }
  return group === 'cadre' ? kind ?? 'inf' : group === 'para' ? 'para' : item;
}
/** The unit that an order on the queue is. */
export function unitOfBuild(b: Build): string {
  if (b.what === 'corps') return b.airborne ? 'para' : b.elite && b.kind === 'arm' ? 'heavy' : b.kind ?? 'inf';
  return b.item ?? b.what;
}

/**
 * What still has to be learned before this technology is done: its own missing steps first, in the order they are to be
 * taken, and the turns one team needs for all of them.
 */
export function roadTo(g: Game, nat: string, id: string): { steps: string[]; turns: number } {
  const s = techOf(g, nat), steps: string[] = [];
  let turns = 0;
  const visit = (x: string): void => {
    const t = techById(x);
    if (!t || !s || s.done.includes(x) || steps.includes(x)) return;
    for (const n of t.needs) visit(n);
    steps.push(x);
    const w = workOf(s).find((y) => y.id === x);
    turns += w ? Math.max(1, Math.ceil(w.left - 1e-9)) : monthsFor(t, g.turn, g);
  };
  visit(id);
  return { steps, turns };
}

/** The research a unit waits on, met or not; null where it waits on none. */
function techNeed(g: Game, nat: string, id: string): { need: BoardNeed; turns: number } {
  const t = techById(id)!, s = techOf(g, nat)!;
  if (hasTech(g, nat, id)) return { need: { k: 'tech', ok: true, text: `${t.name} research`, tail: 'done', n: 0, fix: null }, turns: 0 };
  const road = roadTo(g, nat, id), first = techById(road.steps[0]) ?? t;
  const at = workOf(s).find((w) => road.steps.includes(w.id));
  const more = road.steps.length - 1;
  if (at && at.id === first.id) return { need: { k: 'tech', ok: false, text: `${t.name} research`, tail: more ? `${first.name} is under way, then ${more} more: ${road.turns} turns in all` : `under way, ready ${inTurns(Math.ceil(at.left - 1e-9))}`, n: 0, fix: null }, turns: road.turns };
  const why = whyNotResearch(g, nat, first.id);
  const busy = why !== null && workOf(s).length >= teamsOf(g, nat) ? Math.min(...workOf(s).map((w) => Math.max(1, Math.ceil(w.left - 1e-9)))) : 0;
  return {
    need: {
      k: 'tech', ok: false, text: `${t.name} research`, n: 0,
      tail: `${more ? `${first.name} first, ` : ''}${plural(road.turns, 'turn')}${busy ? `, once a team is free ${inTurns(busy)}` : ''}`,
      fix: { do: 'research', id: first.id, label: `Research ${first.name}`, turns: monthsFor(first, g.turn, g), why, ...(busy ? { under: '' } : {}) }, // (the line says when a team is free)
    },
    turns: road.turns + busy,
  };
}

/** The rifles a nation that keeps a store of them (China: rifles.ts) gives a unit of so many divisions, and the turns until there are enough; null for every other nation. */
function rifleNeed(g: Game, nat: string, divs: number): { need: BoardNeed; turns: number; takes: number; most: number } | null {
  const s = divs > 0 ? riflesStand(g, nat, divs) : null;
  if (!s) return null;
  const hundreds = (x: number): number => Math.round(x / 100) * 100, takes = hundreds(s.need);
  const held = s.ok ? hundreds(s.stock) : Math.max(0, Math.min(hundreds(s.stock), takes - 100)); // (a store just short of it never reads as enough)
  const n = (x: number): string => x.toLocaleString('en-US'), comes = hundreds(s.inflow) > 0;
  // (rifleworks.ts: what brings more of them, one level at a press.)
  const more = s.ok ? null : rifleWorksNext(g, nat);
  return {
    need: { k: 'rifles', ok: s.ok, text: `${n(takes)} rifles`, tail: `${n(held)} in store, ${comes ? `${n(hundreds(s.inflow))} more come in each turn` : 'and none are coming in'}`, n: 0, fix: more ? { do: 'rifles', region: more.region, label: `${more.level > 1 ? 'Enlarge the' : 'Build'} rifle works at ${g.regions[more.region].name}`, cost: more.cost, turns: more.months, why: more.why } : null },
    turns: s.ok ? 0 : comes ? Math.min(FAR, Math.ceil((s.need - s.stock) / s.inflow - 1e-9)) : FAR, takes, most: Math.floor(s.stock / s.need + 1e-9),
  };
}

/** The place where works a unit lacks would go up: how many stand there or are on their way, and whether the next can be ordered but for its price (`open`). */
interface Work { region: number; have: number; cost: number; turns: number; why: string | null; open: boolean }

/**
 * Everything the BUILD screen shows, with the city picked on it (or -1). `smaller` offers a corps at another size than
 * its arm's own, and `saving` says how many turns of saving a price is away (0 where the treasury holds it), both in
 * the player's own books, which the bridge keeps.
 */
export function raiseBoard(g: Game, nat: string, sel = -1, smaller: (o: Offer) => Smaller | null = () => null, saving: (cost: number) => number = () => 0): RaiseBoard | null {
  const n = g.nations[nat];
  if (!n?.alive || !quick(g)) return null;
  const list = offers(g, nat, sel).filter((o) => o.group !== 'works');
  const busy = busyLines(g, nat);
  const name = (r: number): string => (g.regions[r] ? townName(g.regions[r]) : ''); // (the city's own name, as the map's tag has it: Essen, not the Ruhr)
  const factoriesComing = (r: number): Build[] => n.queue.filter((b) => b.what === 'work' && b.item === 'factory' && b.region === r);
  const yardsComing = (r: number): Build[] => n.queue.filter((b) => b.what === 'work' && b.item === 'yard' && b.region === r);

  // The best place to put up the works a unit lacks: where most of it stands already, the capital before others. For
  // tanks never a city on ground too steep for them while another will do (the playtest of 24 December: Nepal was offered
  // a second factory in Kathmandu, which could build it no tanks either), and never a city under siege.
  // (A country led from its colonies builds there: exile.ts. And a shipyard goes up in a colony's harbour where there is no
  // place for one at home, for the rules allow it: the playtest of 25 December, Holland on Java, "your country has no coast".)
  const memo = new Map<string, Work | null>();
  const best = (what: 'factory' | 'yard', kind = ''): Work | null => {
    const id = `${what}:${kind}`;
    if (memo.has(id)) return memo.get(id)!;
    const steepToo = !!kind && hillWorks(g, nat, kind);
    let at: Region | null = null, rank = -Infinity;
    for (const r of g.regions) {
      const far = overThere(g, nat, r);
      if (!isHome(g, nat, r) || (far && what === 'factory')) continue;
      if (what === 'yard' ? !r.port && !harbourSite(g, nat, r) : !isCity(r) || besieged(g, r) || (!!kind && !steepToo && barredKind(g, kind as Kind, r))) continue;
      const have = what === 'yard' ? yardLevel(g, r) + yardsComing(r.id).length : r.fac + factoriesComing(r.id).length;
      const k = have * 100 + (r.id === n.capital ? 50 : 0) + r.vp - (far ? 1e6 : 0);
      if (k > rank) { rank = k; at = r; }
    }
    const o = at ? offers(g, nat, at.id).find((x) => x.key === `work:${what}`) : undefined;
    const out = at && o ? { region: at.id, have: what === 'yard' ? yardLevel(g, at) + yardsComing(at.id).length : at.fac + factoriesComing(at.id).length, cost: o.cost, turns: o.months, why: o.why, open: o.why === null || o.poor } : null;
    memo.set(id, out);
    return out;
  };
  /** Why there is no place at all for such works. */
  const homeland = (): Region[] => g.regions.filter((r) => isHome(g, nat, r) && !overThere(g, nat, r));
  const inland = !homeland().some((r) => r.seas.length);
  const nowhere = (what: 'factory' | 'yard'): string => {
    const home = homeland();
    return what === 'yard' ? (!inland ? 'you have no harbour to build one in' : 'your country has no coast: take a harbour from another first') : home.some((r) => isCity(r) && besieged(g, r)) ? 'your cities are under siege' : 'you have no city to build one in';
  };

  const men = menRules(g) ? Math.max(0, menLeft(g, nat)) : Infinity;
  const drafted = new Set<string>(); // (the units that wait longest on their men)

  const units: BoardUnit[] = [];
  // (wish.ts) The turns the places at work are free in, by city and sort.
  const taken = new Map<string, number[]>();
  if (g.flags['wish:on'] === 1) for (const b of n.queue) {
    const s = b.line === undefined || b.waits !== undefined ? null : slotOf(g, b);
    if (s) taken.set(`${b.line}:${s}`, [...(taken.get(`${b.line}:${s}`) ?? []), b.eta]);
  }
  for (const o of list) {
    const id = unitOf(g, nat, o.key, o.kind);
    const words = BOARD.units[id];
    if (!words) continue;
    const small = smaller(o);
    const [group, item = ''] = o.key.split(':');
    const elite = group === 'elite' ? (specialsOf(g, nat).find((u) => u.id === item) ?? eliteOf(nat)) : null;
    const kind = elite ? elite.kind : group === 'corps' ? item : group === 'cadre' ? o.kind ?? 'inf' : 'inf';
    const slot: Slot = group === 'air' ? 'works' : group === 'ship' ? 'slip' : group === 'para' ? 'foot' : kindSlot(g, kind);
    const abroad = group === 'abroad' || (group === 'air' && o.from !== undefined);
    const needs: BoardNeed[] = [];
    let wait = 0; // the turns until the last missing thing is there, each begun today
    let free = Infinity; // how many lines could take one now
    let bill = 0; // what has to be put up first costs, every step of it
    const road: BoardRoad = { tech: [], works: null, line: 0, men: 0, called: 0, arms: 0, stuck: false, lines: [] };
    const cost = small ? small.cost : o.cost, turns = small ? small.months : o.months;

    if (abroad) {
      needs.push({ k: 'friend', ok: !!o.from, text: 'a friendly great power', tail: o.from ? `${g.nations[o.from].name} sells them` : 'none will sell now', n: 0, fix: null });
      // (One shipment of a kind at a time: a second is not stuck, it follows the first, and a plan for two counts on that.)
      const left = Math.max(0, ...n.queue.filter((b) => b.from !== undefined && (group === 'air' ? b.what === 'air' && b.item === item && b.surplus === undefined : b.what === 'corps')).map((b) => Math.max(1, b.eta - g.turn)));
      if (g.flags['wish:on'] === 1) road.lines.push({ id: `-1:abroad:${item}`, free: left });
      if (left && o.from) {
        needs.push({ k: 'line', ok: false, text: 'the last shipment home first', tail: `here ${inTurns(left)}`, n: 0, fix: null });
        wait = Math.max(wait, left);
        road.line = left;
      }
    } else if (group === 'air' && !worksAreFactories(g) && !greatPower(g, nat)) {
      // (At the strictest stops of history a smaller power builds aircraft where the record had a works, and factories
      // bring it none: Sweden's bombers could be ordered today, and the card asked for two factories in Stockholm.)
      const shut = whyNoWorks(g, nat, item as Wing) !== null, opens = shut ? worksOpensAt(g, nat, item as Wing) : null, them = item === 'ftr' ? 'fighters' : 'bombers';
      needs.push({ k: 'works', ok: !shut, text: 'aircraft works of your own', tail: !shut ? `they build ${them}` : opens ? `they build ${them} from ${turnToDate(opens).label}` : `none that build ${them}`, n: 0, fix: null });
      if (shut) { wait = Math.max(wait, opens ? opens - g.turn : FAR); if (opens) road.line = opens - g.turn; else road.stuck = true; }
    } else {
      // Where it is built: a factory city, a port with a yard big enough, or any town.
      const need = group === 'air' ? quickNeeds(g, item, ARSENAL.air[item as Wing].factories) : group === 'ship' ? ARSENAL.ships[item as Hull].yard : elite ? eliteNeeds(g, elite) : slot === 'works' ? needsOf(g, kind) : 0;
      const will = (r: Region): boolean => (group === 'air' ? worksAt(g, nat, r) >= need : group === 'ship' ? linesAt(g, nat, r).slip >= need : canRaiseKind(g, nat, r, kind, need));
      const places = g.regions.filter(will);
      const line = group === 'air' ? o.line ?? -1 : o.at;
      free = places.reduce((sum, r) => sum + freeLines(g, nat, r, slot, busy), 0);
      const seat = g.regions[line] && will(g.regions[line]) ? g.regions[line] : places.find((r) => r.id === n.capital) ?? places.slice().sort((a, b) => b.fac - a.fac)[0];
      if (slot === 'foot') needs.push({ k: 'town', ok: places.length > 0, text: inExile(g, nat) ? 'a port of yours' : 'any town at home', tail: seat ? `${name(seat.id)} trains them` : 'you hold none', n: 0, fix: null });
      else {
        const what = slot === 'slip' ? 'yard' : 'factory';
        const text = slot === 'slip' ? (need > 1 ? `a level ${need} shipyard` : 'a shipyard') : `${plural(need, 'factory', 'factories')} in one city`.replace('1 factory in one city', '1 factory');
        const k = slot === 'slip' ? 'yard' : 'works';
        if (seat) {
          const size = slot === 'slip' ? `level ${yardLevel(g, seat)}` : String(seat.fac);
          needs.push({ k, ok: true, text, tail: `${name(seat.id)} has ${size}`, n: need, fix: null });
        } else {
          // (Overseas ground and the like may hold works that do not count: said by what the best home city has.)
          const spot = best(what, slot === 'works' && group !== 'air' ? kind : '');
          const coming = spot ? (slot === 'slip' ? yardsComing(spot.region) : factoriesComing(spot.region)) : [];
          const on = !!spot && spot.have >= need && coming.length > 0;
          const left = coming.length ? Math.max(...coming.map((b) => Math.max(1, b.eta - g.turn))) : 0;
          const now = spot ? spot.have - coming.length : 0;
          // (The steps still to order: a battleship's yard is level 3, and the playtest of 24 December counted one step of
          // three. All of them can go up at once, so the last is ordered when the money for all is there.)
          const steps = spot && spot.open ? Math.max(0, need - spot.have) : 0;
          bill = spot ? stepsCost(g, nat, what, g.regions[spot.region], steps) : 0;
          if (spot && (on || steps)) road.works = { what, region: spot.region, costs: on ? [] : Array.from({ length: steps }, (_, i) => stepsCost(g, nat, what, g.regions[spot.region], i + 1) - stepsCost(g, nat, what, g.regions[spot.region], i)), turns: spot.turns, left };
          else road.stuck = true;
          const label = slot === 'slip' ? (spot && harbourSite(g, nat, g.regions[spot.region]) && !spot.have ? `Build a harbour at ${name(spot.region)}` : spot && spot.have ? `Enlarge the shipyard at ${name(spot.region)}` : `Build a shipyard at ${name(spot?.region ?? -1)}`) : `Build a factory in ${name(spot?.region ?? -1)}`;
          const none = slot === 'slip' && spot && harbourSite(g, nat, g.regions[spot.region]) && !homePort(g, nat) ? 'you have no harbour yet' : 'you have none yet';
          const toGo = steps > 1 ? `, ${steps} ${slot === 'slip' ? 'levels' : 'factories'} to build` : '';
          needs.push({
            k, ok: false, text, n: need,
            tail: !spot ? nowhere(what) : on ? `going up in ${name(spot.region)}, ready ${inTurns(left)}` : `${now ? `${name(spot.region)} has ${slot === 'slip' ? `level ${now}` : now}${coming.length ? ', and one going up' : ''}` : coming.length ? `one is going up in ${name(spot.region)}` : none}${toGo}`,
            fix: !spot || on ? null : { do: what, region: spot.region, label, cost: spot.cost, turns: spot.turns, why: spot.why },
          });
          // (No place for it, or a city with room for no more: no number of turns brings it.)
          wait = Math.max(wait, on ? left : steps ? Math.min(FAR, Math.max(left, saving(bill) + spot!.turns)) : FAR);
        }
      }
      if (g.flags['wish:on'] === 1) for (const r of places) {
        const on = taken.get(`${r.id}:${slot}`) ?? [], all = Math.max(on.length, linesAt(g, nat, r)[slot]);
        for (let k = 0; k < all; k++) road.lines.push({ id: `${r.id}:${slot}:${k}`, free: k < on.length ? Math.max(1, on[k] - g.turn) : 0 });
      }
      if (places.length && free <= 0) {
        const left = nextFree(g, nat, slot, will);
        needs.push({ k: 'line', ok: false, text: slot === 'works' ? 'a free factory' : slot === 'slip' ? 'a free slip' : 'a free town', tail: `all are busy, the next is free ${inTurns(left)}`, n: 0, fix: null });
        wait = Math.max(wait, left);
        road.line = left;
      }
    }
    // What has to be known first.
    const gate = abroad ? undefined : group === 'corps' || group === 'para' || group === 'ship' ? gateOf(group === 'para' ? 'para' : o.key)?.id : elite && elite.kind === 'arm' ? QUICK.heavy.tech : elite ? gateOf(`corps:${elite.kind}`)?.id : undefined;
    // (A ship laid down on a great power's plans needs no research of its own: the offer then carries no technology.)
    const tech = o.tech ?? (gate && (hasTech(g, nat, gate) || locked(g, nat, o.key) !== null) && !(group === 'ship' && !hasTech(g, nat, gate)) ? gate : undefined);
    if (tech && techById(tech)) {
      // (Heavy tanks behind the tanks' own research: the last technology is the need, and the road to it holds the first.)
      const of = elite && elite.kind === 'arm' ? QUICK.heavy.tech : tech;
      const t = techNeed(g, nat, of);
      needs.push(t.need);
      wait = Math.max(wait, t.turns);
      if (!t.need.ok) road.tech = roadTo(g, nat, of).steps;
    }
    if (o.at < 0 && group === 'air' && !needs.some((x) => !x.ok)) needs.push({ k: 'field', ok: false, text: 'an airfield', tail: 'build one in a province first', n: 0, fix: null });
    const heads = small ? small.divs * MEN_PER_DIV : o.men ?? 0;
    if (heads && Number.isFinite(men)) {
      const m = menNeed(g, nat, heads, men);
      if (m.turns > wait) drafted.add(o.key);
      needs.push(m.need);
      wait = Math.max(wait, m.turns);
      road.men = m.age; road.called = m.turns;
    }
    // (China's new corps are armed from its store of rifles, rifles.ts: a need like any other, with the month it is met.)
    const arms = group === 'air' || group === 'ship' || abroad ? null : rifleNeed(g, nat, heads / MEN_PER_DIV);
    if (arms) { needs.push(arms.need); wait = Math.max(wait, arms.turns); road.arms = arms.turns; }
    // (Release 2, billets.ts) Room at home for one more corps.
    const rooms = group === 'air' || group === 'ship' ? Infinity : roomsFor(g, nat, kind as Kind, heads / MEN_PER_DIV, o.at, !!elite || group === 'cadre' || group === 'para');
    if (rooms <= 0 && o.at >= 0) needs.push({ k: 'limit', ok: false, text: 'room for one more corps', tail: 'every province holds five', n: 0, fix: null });
    const paid = n.pp >= cost - 1e-9;
    if (cost > 0 || !arms) needs.push({ k: 'money', ok: paid, text: '', tail: '', n: 0, fix: null }); // (the bridge writes the money's words, in its own scale)
    const why = small ? (small.ok ? null : small.why) : o.why;
    // A limit on how many there may be, or a hull that waits on a great power's plans.
    // (A hull's plans in few words, the list's own way: the sentence of the arsenal took seven of the panel's narrow lines.)
    const plans = group === 'ship' && whyNoPlans(g, nat, item) !== null;
    if (plans) needs.push({ k: 'limit', ok: false, text: `plans for ${PLAN_WORDS[item as keyof typeof PLAN_WORDS].many}`, tail: 'only great powers draw them: take ground from one in a war, or send an agent to steal them', n: 0, fix: null });
    // (Said beside a short treasury too: "SAVE 2 TURNS" had him save up for troopships that no port would take.)
    const enough = o.key === 'ship:tp' && o.at >= 0 && liftFull(g, nat);
    if (enough) needs.push({ k: 'limit', ok: false, text: 'room for more troopships', tail: 'your ports can handle no more', n: 0, fix: null });
    const bar = group === 'ship' ? null : needs.some((x) => x.k === 'tech' && !x.ok) ? null : group === 'para' ? whyNoPara(g, nat) : elite ? whyNoElite(g, nat, elite.id) : null;
    if (bar) needs.push({ k: 'limit', ok: false, text: bar.replace(/\.$/, ''), tail: '', n: 0, fix: null });
    // Whatever else holds it (a date at the strictest stops, a limit on how many, plans, rifles): in the rules' own sentence.
    if (why && !needs.some((x) => !x.ok)) needs.push({ k: 'other', ok: false, text: why.replace(/\.$/, ''), tail: '', n: 0, fix: null });

    const missing = needs.filter((x) => !x.ok).map((x) => x.k);
    const state = !why ? 'ready' : missing.every((k) => k === 'money') ? 'poor' : missing.every((k) => k === 'money' || k === 'line') && !abroad ? 'busy' : 'locked';
    const city = group === 'air' ? o.line ?? -1 : o.at;
    // (Whatever has to be put up first is paid for too, before the unit is.)
    // (What nothing on this screen can bring, plans that no yard of the country holds or a limit reached, has no date.)
    const saved = needs.some((x) => !x.ok && (x.k === 'limit' || x.k === 'other' || x.k === 'friend' || x.k === 'field')) ? FAR : Math.min(FAR, saving(cost + bill));
    if (saved >= FAR && needs.some((x) => !x.ok && (x.k === 'limit' || x.k === 'other' || x.k === 'friend' || x.k === 'field'))) road.stuck = true;
    const each = heads / MEN_PER_DIV;
    const most = why ? 0 : group === 'cadre' || abroad ? 1 : Math.max(1, Math.min(9, free, rooms, arms ? arms.most : 9, cost > 0 ? Math.floor(n.pp / cost + 1e-9) : 9, each > 0 && Number.isFinite(men) ? Math.floor(men / each + 1e-9) : 9));
    units.push({
      key: small ? `${o.key}@${small.divs}` : o.key, id,
      group: group === 'air' ? 'air' : group === 'ship' ? 'sea' : id === 'arm' || id === 'heavy' || slot === 'works' ? 'guns' : 'foot',
      // (Said as short as a card is narrow, "Soviet tanks" for "Tanks from the Soviet Union": the Mac of 25 December 2026
      // drew the long one so small that nobody could read it. The list of needs names the country that sells them.)
      name: elite && id !== 'heavy' ? BOARD.short[elite.id] ?? elite.label.replace(/ corps$/i, '') : group === 'abroad' ? `${o.from ? g.nations[o.from].adj : 'Foreign'} tanks` : group === 'cadre' ? o.label.replace(/, a cadre$/, '') : words.name,
      best: words.best, beware: words.beware, own: group === 'elite' && (id !== 'heavy' || o.key === 'elite'),
      size: small ? plural(small.divs, 'division') : o.key === 'ship:tp' ? 'room for one corps' : o.size, cost, turns, men: each, rifles: arms ? arms.takes : 0, state, why,
      // (Why no number of turns brings it, on the card's picture: of a landlocked country's ships "NOT YET" was no answer.)
      tag: state !== 'locked' || Math.max(wait, saved) + turns < FAR ? '' : inland && missing.includes('yard') ? 'no coast' : plans ? 'no plans' : enough ? 'enough' : '',
      city, faster: slot === 'works' && !abroad && city >= 0 && g.regions[city].fac >= QUICK.big.factories && cityTurns(g.regions[city], turns + QUICK.big.faster) < turns + QUICK.big.faster,
      note: small ? small.note : o.note, away: Math.max(wait, saved) + turns, wait, most, needs, road,
      plans: BOARD.plans.filter((p) => p.picks.includes(id)).map((p) => p.id),
    });
  }
  // The rows in their order, each unit in its place in the words' list, a formation of the nation's own after its kin.
  const place = Object.keys(BOARD.units), row = BOARD.groups.map((x) => x.id);
  const rankOf = (u: BoardUnit): number => row.indexOf(u.group) * 1000 + place.indexOf(u.id) * 10 + (u.key.startsWith('cadre') ? 900 : u.key.startsWith('abroad') ? 2 : u.own ? 1 : 0);
  units.sort((a, b) => rankOf(a) - rankOf(b));

  // The cities that make things, and any town with something on its line.
  const cities: BoardCity[] = [];
  for (const r of g.regions) {
    if (r.ctrl !== nat) continue;
    const L: Lines = linesAt(g, nat, r);
    const own = n.queue.filter((b) => b.line === r.id && slotOf(g, b) !== null), rising = [...factoriesComing(r.id), ...yardsComing(r.id)];
    if (!L.works && !L.slip && !own.length && !rising.length) continue;
    const slots: BoardSlot[] = [];
    let open = 0;
    for (const s of ['foot', 'works', 'slip'] as Slot[]) {
      const on = own.filter((b) => slotOf(g, b) === s).sort((a, b) => a.eta - b.eta || a.id - b.id);
      for (const b of on) slots.push({ slot: s, id: unitOfBuild(b), name: b.waits === undefined ? b.name : `${b.name} waits for room at home`, left: b.waits === undefined ? Math.max(1, b.eta - g.turn) : 0, order: b.id, cancel: canCancel(g, b) });
      // (A corps that is ready and waits for room at home stands on the list and holds no line: billets.ts.)
      for (let k = on.filter((b) => b.waits === undefined).length; k < L[s]; k++) { slots.push({ slot: s, id: '', name: '', left: 0, order: 0, cancel: false }); if (s !== 'foot') open++; }
    }
    for (const b of rising) slots.push({ slot: 'new', id: b.item ?? 'factory', name: b.name, left: Math.max(1, b.eta - g.turn), order: b.id, cancel: b.ordered === g.turn });
    cities.push({ region: r.id, name: name(r.id), cap: r.id === n.capital, works: L.works, yard: L.slip, faster: L.works >= QUICK.big.factories, captured: captured(g, nat, r), free: open, slots });
  }
  cities.sort((a, b) => b.works - a.works || b.yard - a.yard || Number(b.cap) - Number(a.cap) || a.name.localeCompare(b.name));

  // A country that has no tanks of its own in reach is told how far off they are.
  const tanks = units.find((u) => u.key === 'corps:arm' || u.key.startsWith('corps:arm@'));
  let road = '';
  if (tanks && tanks.state === 'locked') {
    const tech = tanks.needs.find((x) => x.k === 'tech' && !x.ok), works = tanks.needs.find((x) => x.k === 'works' && !x.ok);
    const first = tanks.away - tanks.turns;
    // (Where the money takes longer than the rest, the money is what the sentence speaks of.)
    const why = first > tanks.wait ? 'to save up for them' : drafted.has('corps:arm') ? 'to gather the men for them' : tech && works ? 'for the research and the factory together' : tech ? 'to research them' : 'to put up the factory';
    if ((tech || works) && tanks.away < FAR) road = `Your first tanks are ${plural(tanks.away, 'turn')} away: ${first} ${why}, ${tanks.turns} to build.`;
  }
  return { units, cities: cities.slice(0, BOARD.cities), road };
}

/** How many of a city's factories and slips are at work, for the list of towns on the map (0 with the switch off). */
export function linesBusy(g: Game, nat: string, region: number, busy = busyLines(g, nat)): number {
  const l = busy.get(region);
  return quick(g) && l ? l.works + l.slip : 0;
}
/** When an order placed today would be handed over, in words. */
export const readyBy = (g: Game, turns: number): string => turnToDate(g.turn + turns).label;
