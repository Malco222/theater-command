/**
 * (Release 2) What a building is worth to the player who pays for it. The campaign playtest of 24 December 2026, find 5:
 * "110 TOWNS CAN BUILD" on Germany's list, 74 of them conquered towns that pay next to nothing, only 17 with a building
 * that pays for itself in two years, and a school first on the board. And find 6: a Romania with 13,591 in hand, nothing
 * on order, and a run of quiet months that went past it.
 *
 * This file reckons, for every building that could go up in a town of his, how many months it takes to earn its price
 * back by the month's own books (economy.ts `ledger`), or what it gives that he is short of now; which towns are
 * therefore worth building in; what a small purse should buy, or wait for; and when money lies idle.
 *
 * Nothing here is a rule of the war. The bridge alone reads it, for the player's lists: no computer country's builders
 * do (they keep to buildings.ts civicNext), so a war nobody plays is the same war with this file or without it.
 */
import { CIVIC, buildersFull, civicKeep, civicLevel, civicLine, civicPrice, civicRules, civicSum, orderCivic, settledFor, titlesOn, whyNotCivic, type CivicLine, type CivicOrder } from './buildings';
import { BUDGET, budgeted, ledger, needsOf, provinceYield, type Ledger } from './economy';
import { HOSP, hospOn } from './fieldhospitals';
import { allied } from './game';
import { sightOf } from './intel';
import { islandOf } from './islands';
import { foesBeside, weight } from './openground';
import { whatIf } from './look';
import { keepsStores } from './resources';
import { besieged } from './siege';
import { townName } from './towns';
import { MEN_PER_DIV, type Game, type Region, type Terrain } from './types';
import { wishMoney } from './wish';

/**
 * `back`: a building that earns its price back within this many months is worth its place on his list; a slower one is
 * a small gain. `save`: the plan would rather wait this many months for the best building than buy a poor one.
 * `upkeep`: the months of upkeep and orders the plan keeps in hand. `grown`: the months the treasury grows with nothing
 * bought before the money is called idle. `bank`: how many infantry corps the treasury would pay for, over what the plan
 * keeps in hand, before it is idle although towns are being built; `begins`, how many before the months are counted;
 * `again`, after how many more of them he is told once more. `rich`: the months of income a treasury
 * holds that lies idle whatever he buys, while it still grows. `wounded`: the men a month a hospital must bring back
 * to count while men are short.
 */
export const TOWN_WORTH = { back: 36, save: 3, upkeep: 2, grown: 3, bank: 2, begins: 1, again: 6, rich: 6, wounded: 500 } as const;

const TOP = 3;

/** The month's books, read once: what one more unit of a town's money, of a conquered province's pay and of trade adds to what is left at the month's end. */
export interface TownBooks {
  /** What reaches the treasury of each unit a town earns: the sea's and the bombers' toll, production methods, the difficulty, the cabinet, the border watch. */
  net: number;
  /** The share of its worth that ground pays this month: half at peace, all of it once industry is on war work. */
  footing: number;
  /** What trade agreements pay now, and the share the towns' commerce adds to them (it has a most). */
  trade: number; boost: number;
  /** True for a power that keeps stocks: its farms send supplies, not money. */
  keeps: boolean;
}

const GROUND_LINES = ['capital', 'factories', 'occupied', 'homeland', 'land', 'ports', 'oil', 'prizes'];

/** (`L`: his ledger, where the caller has read it already. Here and in planKeeps: one picture or page asks for it many times over.) */
export function townBooks(g: Game, nat: string, L: Ledger = ledger(g, nat)): TownBooks {
  const keeps = keepsStores(g, nat);
  const line = (key: string): number => L.income.find((l) => l.key === key)?.amount ?? 0;
  const ground = GROUND_LINES.reduce((sum, key) => sum + line(key), 0);
  const peace = L.changes.find((l) => l.key === 'peace')?.amount ?? 0;
  const before = L.income.reduce((sum, l) => sum + l.amount, 0) + peace;
  // (A country at peace that mans its frontier pays the watch a share of all that comes in, watch.ts: Bolivia's page said
  // a market hall pays back in 21 months where the MONEY page, which asks the ledger, said 26.)
  const watch = L.gross > 0 ? (L.upkeep.find((l) => l.key === 'watch')?.amount ?? 0) / L.gross : 0;
  return { net: (before > 0 ? L.gross / before : 1) * (1 - watch), footing: ground > 0 ? 1 + peace / ground : 1, trade: line('trade'), boost: civicSum(g, nat, keeps).trade, keeps };
}

/** A line's worth at a level: the level that earns the town its title does the title's share more. */
const doing = (g: Game, level: number): number => (level >= CIVIC.titles.level && titlesOn(g) ? level * (1 + CIVIC.titles.bonus) : level);
const placeWorth = (r: Region): number => CIVIC.place.base + BUDGET.land[r.terrain as Terrain] / CIVIC.place.per;

/** What the next level of a line in a town adds to the month's balance, in points: the difference the ledger itself would show once it stands. */
export function townGain(g: Game, nat: string, b: TownBooks, r: Region, line: string): number {
  const l: CivicLine | undefined = civicLine(line);
  if (!l) return 0;
  const has = civicLevel(g, line, r.id), step = doing(g, has + 1) - doing(g, has), own = r.owner === nat;
  let gain = 0;
  if (l.money) gain += l.money * step * placeWorth(r) * (own ? 1 : BUDGET.occupied) * civicKeep(g, r);
  if (l.trade && (own || settledFor(g, nat, r))) gain += b.trade * (Math.min(CIVIC.caps.trade, b.boost + l.trade * step) - b.boost) / (1 + b.boost);
  if (l.sup && !b.keeps) gain += (l.moneyElse ?? 0) * step * (own ? 1 : BUDGET.occupied);
  if (l.tax && own) gain += l.tax * step * civicKeep(g, r);
  // (On conquered ground an administration lifts what the province pays: asked of the province's own reckoning, with the level laid on for the question.)
  if (l.occupiedShare && !own) {
    const key = `cv:${line}:${r.id}`, was = g.flags[key], any = g.flags['cv:any'], now = provinceYield(g, r, nat).total;
    g.flags['cv:any'] = 1;
    g.flags[key] = has + 1;
    try { gain += (whatIf(() => provinceYield(g, r, nat)).total - now) * b.footing; } finally {
      if (was === undefined) delete g.flags[key]; else g.flags[key] = was;
      if (any === undefined) delete g.flags['cv:any']; else g.flags['cv:any'] = any;
    }
  }
  return gain * b.net;
}

/** What one more factory in a province adds to the month's balance, in points. */
export function factoryGain(g: Game, nat: string, b: TownBooks, r: Region): number {
  const now = provinceYield(g, r, nat).total;
  r.fac += 1;
  try { return (whatIf(() => provinceYield(g, r, nat)).total - now) * b.footing * b.net; } finally { r.fac -= 1; }
}

/** The months a price takes to come back at this gain a month, as the player's own figures give it: Infinity where it never does. */
export function backIn(cost: number, gain: number): number {
  const adds = Math.round(gain * BUDGET.scale);
  return adds > 0 ? Math.max(1, Math.round(Math.round(cost * BUDGET.scale) / adds)) : Infinity;
}

/** A stretch of months to a price earned back: "a month", "17 months", "about 5 years". */
export const backSpan = (months: number): string => (months <= 1 ? 'a month' : months < TOWN_WORTH.back + 12 ? `${months} months` : `about ${Math.round(months / 12)} years`);

/** "Pays back in 17 months.", "Pays back only in about 5 years.", '' where it earns no money at all. */
export function backSaid(months: number): string {
  if (!Number.isFinite(months)) return '';
  if (months > 240) return 'Hardly earns its price back.';
  return `Pays back ${months > TOWN_WORTH.back ? 'only ' : ''}in ${backSpan(months)}.`;
}

/**
 * What a building's card says it is worth, before what it does: how soon it pays back, and what it adds in all where
 * the books give another figure than the town's own (`effect`: "45 more a month"; the sea's toll, the difficulty, the
 * trade it lifts); then what he is short of that it gives.
 */
export function worthSaid(cost: number, gain: number, effect: string, need = ''): string {
  const back = backIn(cost, gain), adds = Math.round(gain * BUDGET.scale), own = /^(\d+) more /.exec(effect);
  const said = backSaid(back).replace(/\.$/, '');
  return [need, said ? `${said}${own && Math.abs(Number(own[1]) - adds) > 1 && back <= 240 ? `, at ${adds} a month in all` : ''}.` : '', effect].filter(Boolean).join(' ');
}

/** What his country is short of now, as the doorway reads it: farms asked for while the supplies run down, and whether men are short. */
export interface TownNeeds { farms: number; men: boolean }

/** One building worth looking at: where, what, its price and months, and what it is worth. */
export interface WorthOffer {
  region: number; town: string; own: boolean; line: string; label: string; level: number; repair: boolean;
  cost: number; months: number;
  /** What it adds to the month's balance in points, the months its price takes to come back, and what it gives that he is short of ('' for nothing). */
  gain: number; back: number; need: string;
}

export interface TownsWorth {
  /** Every building worth ordering, in every town he holds, the best return first. */
  all: WorthOffer[];
  /** The best of them in each town, in the same order. */
  best: WorthOffer[];
  /** Towns whose builders are free for something and have nothing worth it: the small gains. */
  small: number;
  /** How many of `best`'s towns the treasury can give a worthwhile building this month: the cheapest of each, until the money is spent. */
  pays: number;
}

/** The men a hospital would bring back a month in each place: the wounded of his corps there and next door, where it would be the best within their reach. */
function woundedNear(g: Game, nat: string): Map<number, number> {
  const out = new Map<number, number>();
  if (!hospOn(g)) return out;
  for (const c of g.corps) {
    if (c.dead || c.nat !== nat || !c.wd) continue;
    const at = g.regions[c.reg];
    if (!at) continue;
    let best = 0;
    for (const id of [at.id, ...at.nb]) if (g.regions[id].ctrl === nat) best = Math.max(best, civicLevel(g, 'hospital', id));
    for (const id of [at.id, ...at.nb]) if (g.regions[id].ctrl === nat && civicLevel(g, 'hospital', id) >= best) out.set(id, (out.get(id) ?? 0) + c.wd * HOSP.back * HOSP.raise * MEN_PER_DIV);
  }
  return out;
}

/** True where no home town of his has the factories a tank corps needs, so that he can raise none anywhere. */
export const lacksWorks = (g: Game, nat: string): boolean => { const need = needsOf(g, 'arm'); return need > 0 && !g.regions.some((r) => r.ctrl === nat && r.owner === nat && r.fac >= need); };

/** A factory as the arsenal offers it now, for the list: where it would put it, its price and its months. */
export interface FactoryOffer { region: number; label: string; cost: number; months: number }

/**
 * Every building in his towns that is worth its price: it pays back within TOWN_WORTH.back months, or it gives what he is
 * short of now. Home towns and taken towns are judged alike, each by what it would really pay him. Reads only, and costs
 * one reading of the books and one look at each province: the chief's list asks it for every picture of the month.
 */
export function townsWorth(g: Game, nat: string, needs: TownNeeds, factory: FactoryOffer | null = null, looked: TownsLooked | null = null): TownsWorth {
  const n = g.nations[nat], none: TownsWorth = { all: [], best: [], small: 0, pays: 0 };
  if (!civicRules(g) || !n?.alive || !budgeted(g)) return none;
  const { b, all: found, free } = looked ?? lookAtTowns(g, nat, needs);
  const all = found.slice();
  // (A factory needs no plot; it is listed where the builders of the town have nothing else in hand, and only where it pays or opens the way to tanks.)
  const at = factory ? g.regions[factory.region] : undefined;
  if (factory && at?.ctrl === nat && !buildersFull(g, nat, at.id)) {
    const gain = factoryGain(g, nat, b, at), back = backIn(factory.cost, gain), lacks = lacksWorks(g, nat), want = needsOf(g, 'arm');
    if (lacks || back <= TOWN_WORTH.back) all.push({ region: at.id, town: '', own: true, line: 'factory', label: factory.label, level: at.fac + 1, repair: false, cost: factory.cost, months: factory.months, gain, back, need: lacks ? `No town of yours has the ${want === 1 ? 'factory' : `${want} factories`} a tank corps needs, and this ${at.fac + 1 >= want ? 'gives you one that has' : 'is a step toward it'}.` : '' });
  }
  // Best return first. What he is short of has no months to count: it stands among the buildings that pay back in a year and a half.
  const rank = (o: WorthOffer): number => (o.need ? Math.min(o.back, 18) : o.back);
  all.sort((x, y) => rank(x) - rank(y) || y.gain - x.gain || x.cost - y.cost || x.region - y.region);
  const best: WorthOffer[] = [], seen = new Set<number>();
  for (const o of all) {
    o.town = townName(g.regions[o.region]);
    if (seen.has(o.region)) continue;
    seen.add(o.region);
    best.push(o);
  }
  const least = new Map<number, number>();
  for (const o of all) least.set(o.region, Math.min(least.get(o.region) ?? Infinity, o.cost));
  const prices = [...least.values()].sort((x, y) => x - y);
  let left = n.pp - wishMoney(g, nat), pays = 0; // (what is put by for a unit he has asked for is no town's, wish.ts)
  while (pays < prices.length && prices[pays] <= left + 1e-9) left -= prices[pays++];
  return { all, best, small: [...free].filter((id) => !seen.has(id)).length, pays };
}

/**
 * The look at each province the list is made from: every building that is worth its price or gives what he is short of,
 * a factory apart, and the towns that can take one. (Speed, 25 December 2026: a page asks for the list with the factory
 * and without it, and looked at every province twice.) The list takes a copy and changes nothing here but the towns' names.
 */
export interface TownsLooked { b: TownBooks; all: WorthOffer[]; free: Set<number> }
export function lookAtTowns(g: Game, nat: string, needs: TownNeeds, b: TownBooks = townBooks(g, nat), only?: Region): TownsLooked {
  const wards = needs.men ? woundedNear(g, nat) : null;
  const all: WorthOffer[] = [], farms: WorthOffer[] = [], free = new Set<number>();
  for (const r of only ? [only] : g.regions) {
    if (r.ctrl !== nat || buildersFull(g, nat, r.id)) continue;
    // (Nobody buys, sells or ploughs on an atoll, whatever the books say: he can build there himself, but it is not advised. Japan,
    // late 1940: his staff spent 2,700 on market halls at Ulithi, on Marcus Island and in the Eastern Marshalls.)
    const islet = !!islandOf(g, r)?.islet;
    for (const l of CIVIC.lines) {
      const has = civicLevel(g, l.id, r.id);
      if (has >= TOP || whyNotCivic(g, nat, r, l.id) !== null) continue;
      free.add(r.id);
      if (islet && l.id !== 'hospital') continue;
      const men = l.id === 'hospital' ? wards?.get(r.id) ?? 0 : 0;
      const pays = !!(l.money || l.tax || l.occupiedShare || (l.sup && !b.keeps));
      if (!pays && !(l.sup && needs.farms > 0) && men < TOWN_WORTH.wounded) continue;
      const { cost, months, repair } = civicPrice(g, l, r.id, has + 1), gain = pays ? townGain(g, nat, b, r, l.id) : 0, back = backIn(cost, gain);
      const o: WorthOffer = { region: r.id, town: '', own: r.owner === nat, line: l.id, label: l.levels[has], level: has + 1, repair, cost, months, gain, back, need: '' };
      if (l.sup && b.keeps) farms.push(o);
      else if (men >= TOWN_WORTH.wounded) all.push({ ...o, need: `Men are short, and this brings about ${(Math.round(men / 100) * 100).toLocaleString('en-US')} more of your wounded back each month.` });
      else if (back <= TOWN_WORTH.back) all.push(o);
    }
  }
  // (Only as many farms as would cover what is missing, the cheapest first: forty farms are not asked for where five would do.)
  farms.sort((x, y) => (y.own ? 1 : 0) - (x.own ? 1 : 0) || x.cost - y.cost || x.region - y.region);
  for (const o of farms.slice(0, needs.farms)) all.push({ ...o, need: 'Your supplies are running down, and this sends more.' });
  return { b, all, free };
}

/**
 * What the staff's plan leaves in his treasury, in points: about two months of what his forces cost and of what he
 * orders a month (what is on order now, each spread over its months), never more than the flat sum every country's
 * builders keep (CIVIC.ai.reserve). (Find 5: "The staff's plan row keeps 3,000 back, so a small country never sees it.")
 * And what is put by for a unit he has asked for on the BUILD screen (wish.ts), whole.
 */
export function planKeeps(g: Game, nat: string, L: Ledger = ledger(g, nat)): number {
  const orders = g.nations[nat].queue.reduce((sum, b) => sum + b.cost / Math.max(1, b.eta - b.ordered), 0);
  return Math.min(CIVIC.ai.reserve, TOWN_WORTH.upkeep * (L.upkeepTotal + orders)) + Math.max(0, -L.net) + wishMoney(g, nat);
}

export interface WorthPlan {
  list: CivicOrder[];
  /** The building worth waiting for, and the months of saving it is away; null where nothing is. */
  save: { o: WorthOffer; months: number } | null;
  /** The towns passed over because the enemy is too close (tooClose), by name. */
  near: string[];
  /** The buildings worth their price that cost more than TOWN_WORTH.save months of saving, a factory apart. */
  dear: number;
  /** A building is worth its price, and what his treasury keeps back (`leave`) puts it more than TOWN_WORTH.save months away. */
  held?: true;
}

/**
 * Whether an enemy is too close to a town for a building to be begun there: his army stands round it, or what can be seen
 * of him in the provinces next door is at least as strong as what stands here. (The playtest of the monthly orders, 25
 * December 2026, find 1: "BUILD THEM UP doesn't know there is an enemy." Finland's staff ordered a market hall at Petsamo
 * in October 1939, in the month it was shut in; it fell the next. Of the first 7,680 spent, 3,600 lay in two towns that
 * had fallen.) Behind an army that can hold the border, as in the Rhineland beside France, the towns go on building.
 */
export function tooClose(g: Game, nat: string, region: number, seen: Uint8Array): boolean {
  const r = g.regions[region];
  if (besieged(g, r)) return true;
  const foe = foesBeside(g, nat, region, seen);
  return foe.n > 0 && foe.weight >= weight(g, r.units.filter((u) => !u.dead && allied(g, u.nat, nat)));
}

/** Whether a price is one to save for: no more than TOWN_WORTH.save months of what he saves a month. It is asked of the price and not of what is still missing, so that the building he is told to save for is the same one next month. */
export const savedFor = (cost: number, earns: number): boolean => cost <= TOWN_WORTH.save * earns;

/**
 * What the player's staff would order one after another with his treasury, down to `leave`: the best return first, and
 * where the next best costs no more than TOWN_WORTH.save months of saving (`earns` a month), nothing poorer in its place.
 * Each is truly ordered, through orderCivic, so that builders and plots are counted as they would be, and all of it is
 * taken back before this returns: the war is left as it was. Towns he has queued buildings for himself are left to him,
 * and towns the enemy is too close to are passed over.
 */
export const worthPlan = (g: Game, nat: string, all: WorthOffer[], leave: number, earns: number): WorthPlan => whatIf(() => worthNow(g, nat, all, leave, earns));
function worthNow(g: Game, nat: string, all: WorthOffer[], leave: number, earns: number): WorthPlan {
  const n = g.nations[nat], list: CivicOrder[] = [];
  const near: string[] = [], close = new Map<number, boolean>(), seen = n.atWar.length ? sightOf(g, nat) : null;
  let save: WorthPlan['save'] = null, dear = 0, held: true | undefined;
  const spoken = new Set((g.townQueue?.[nat] ?? []).map((q) => q.region));
  const pp = n.pp, queued = n.queue.length, next = g.nextBuild;
  try {
    for (const o of all) {
      if (o.line === 'factory' || spoken.has(o.region) || buildersFull(g, nat, o.region)) continue;
      if (whyNotCivic(g, nat, g.regions[o.region], o.line) !== null) continue;
      if (seen && !close.has(o.region)) { close.set(o.region, tooClose(g, nat, o.region, seen)); if (close.get(o.region)) near.push(o.town); }
      if (close.get(o.region)) continue;
      const short = o.cost + leave - n.pp;
      if (short > 1e-9) {
        // (what costs more than a few months of saving is passed over for the next; the best of the others is waited for)
        if (!savedFor(o.cost, earns)) { dear++; continue; }
        const months = Math.ceil(short / earns - 1e-9);
        if (months <= TOWN_WORTH.save) save = { o, months }; else held = true;
        break;
      }
      if (orderCivic(g, nat, o.region, o.line)) list.push({ region: o.region, line: o.line, label: o.label, town: o.town, cost: o.cost, months: o.months, repair: o.repair });
    }
  } finally { n.pp = pp; n.queue.length = queued; g.nextBuild = next; }
  return { list, save, near, dear, ...(held ? { held } : {}) };
}

/** What a card says of each building it offers a man in his own towns: the words of worthSaid over the building's own (`effect`), and the months its price takes to come back; the books read once for all of them. */
export function offerWords(g: Game, nat: string, w: TownsWorth, books: TownBooks | null = null): (region: number, line: string, cost: number, effect: string) => { said: string; back: number } {
  const b = budgeted(g) && g.nations[nat]?.alive ? books ?? townBooks(g, nat) : null;
  const needs = new Map(w.all.filter((o) => o.need).map((o) => [`${o.region}:${o.line}`, o.need]));
  return (region, line, cost, effect) => {
    if (!b || !g.regions[region]) return { said: effect, back: Infinity };
    const gain = townGain(g, nat, b, g.regions[region], line);
    return { said: worthSaid(cost, gain, effect, needs.get(`${region}:${line}`) ?? ''), back: backIn(cost, gain) };
  };
}

// ---- Money that does nothing ------------------------------------------------------------------------------------------

/**
 * (Find 6: Romania's treasury went from 5,743 to 13,591 in seventeen months with nothing on order, and RUN QUIET MONTHS
 * passed it.) How long his money has lain idle, kept from month to month by the doorway beside its other counts:
 * `months` the months the treasury has grown with nothing on order and nothing bought; `at` what it held, in points,
 * when he was last told, and `told` how many months it had grown then; `fresh` true in the month he is told.
 */
export interface IdleMoney { months: number; at: number; fresh: boolean; told?: number }

/**
 * As a month opens: `spare` whether the treasury he handed the last one over with would already have paid for something,
 * and he had bought nothing; `had` and `has` the treasury then and now. Buying anything starts the count again, and so
 * does a treasury that can pay for nothing: a small country that saves for its first building is not told that its money
 * lies idle in the month it has enough. A month in which the treasury only fell adds nothing and takes nothing away.
 */
export function idleMonth(was: IdleMoney, spare: boolean, had: number, has: number): IdleMoney {
  if (!spare) return { months: 0, at: 0, fresh: false };
  return { ...was, months: Math.min(999, was.months + (has > had + 1e-9 ? 1 : 0)), fresh: false };
}

/**
 * Whether a treasury fills although something is on order: what the plan does not keep in hand of `purse` would pay for
 * TOWN_WORTH.bank infantry corps (`price` each), and the corps, aircraft and ships on order come to less than half of that.
 * (Find 46 of the campaign playtest of 25 December 2026: a player who builds in his towns every month always has something
 * on order, so Germany's treasury went from 4,421 to 26,670 in 24 months, and to 62,000 without the staff's plan, with no
 * word of it. And its second round: one brigade on order among 15,000 kept the row silent, and so did the plan itself. A
 * player who pays it each month hands the month over with what it left, 57 to 110 points in America, while the treasury
 * opened higher month after month, 159 at the last: so `purse` is what the month opened with.) `most`: for so many corps
 * instead. The months are counted from TOWN_WORTH.begins on and he is told at TOWN_WORTH.bank: counted from there too, the
 * first word came three months late, at 16,017 in Germany and 14,061 in Britain (the same playtest, its fourth round).
 */
export function bankFull(g: Game, nat: string, price: number, purse = g.nations[nat].pp, most: number = TOWN_WORTH.bank): boolean {
  const idle = purse - planKeeps(g, nat), units = g.nations[nat].queue.reduce((sum, b) => sum + (b.what === 'corps' || b.what === 'air' || b.what === 'ship' ? b.cost : 0), 0);
  return idle >= most * price && units < idle / 2;
}

/**
 * Whether he is to be told this month, given that the money would buy something: the first time it lies idle, and again
 * when it has doubled since. `gone`: while something is on order its row stands for that one month only, so then he is
 * told also once it has grown for TOWN_WORTH.again months more. (Double alone was a long time: told at 18,941 in April
 * 1941, Germany heard no more of it until 37,827, eleven months later.)
 */
export function idleTold(i: IdleMoney, has: number, gone = false): IdleMoney {
  if (i.months < TOWN_WORTH.grown || (i.at > 0 && has < 2 * i.at && !(gone && i.months >= (i.told ?? 0) + TOWN_WORTH.again))) return i;
  return { ...i, at: Math.max(1, Math.round(has)), fresh: true, told: i.months };
}
