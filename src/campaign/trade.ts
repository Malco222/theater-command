// Trade agreements, in the grand campaign. Two countries at peace with each other can sign one, and it pays both of
// them every month: the richer the two, the more. A country keeps as many agreements as it has trading houses. Goods
// go overland between neighbours and otherwise by sea, where an enemy can sink a share of them or close the way.
//
// Every number is in data/campaign/trade.json. In the history campaigns trade stays the flat sum of diplomacy.json.

import data from '../../data/campaign/trade.json';
import './far-rows'; // the far side's rows are laid over the data before anything reads it (off unless stage.json says so)
import diplomacyData from '../../data/campaign/diplomacy.json';
import { civicHouses, civicSum } from './buildings';
import { govMul } from './government';
import { provinceYield } from './economy';
import { atWar, bloc, headline } from './game';
import { lookAt } from './look';
import { canPass, seaOdds, seaReading, zoneOf } from './navy';
import { WORLD, worldOn } from './world';
import type { Game, Nation, Region, TradeDeal } from './types';
import { chartDist } from './wrap';
import { seaWhatList } from './sea-words';

export const TRADE = data as unknown as {
  base: number; scale: number; far: number; farLeast: number; colony: number; transit: { toll: number; most: number };
  houses: { major: number; minor: number; most: number };
  sign: { pc: number };
  cold: number;
  sea: { loss: number; most: number; raided: number };
  pairs: [string, string][];
  never: [string, string][];
};

const MAJORS = (diplomacyData as unknown as { majors: string[] }).majors;
// (The wider world's own great powers and opening agreements are read from world.ts.)

/** True when trade is by agreement: the grand campaign. */
export const tradeRules = (g: Game): boolean => g.flags.open === 1;

const can = (n: Nation | undefined): boolean => !!n && n.alive && !n.dormant;

/** What a country's provinces pay it a month, before anything else is counted: the measure of how much it has to trade. */
export function wealthOf(g: Game, nat: string): number {
  const n = g.nations[nat];
  if (!n) return 0;
  let sum = n.offmap?.industry ?? 0;
  // Before ruling 214's factor on a smaller power's land: what a country has to trade is as it was.
  for (const r of g.regions) if (r.ctrl === nat) sum += provinceYield(g, r, nat, false, true).total;
  return sum;
}

/** A nation's agreements. */
export const dealsOf = (g: Game, nat: string): TradeDeal[] => g.trade.filter((d) => d.a === nat || d.b === nat);
const other = (d: TradeDeal, nat: string): string => (d.a === nat ? d.b : d.a);
const dealOf = (g: Game, a: string, b: string): TradeDeal | undefined => g.trade.find((d) => (d.a === a && d.b === b) || (d.a === b && d.b === a));

/** How many agreements a country can keep. */
export function housesOf(g: Game, nat: string): number {
  return Math.min(TRADE.houses.most, housesBuilt(g, nat) + civicHouses(g, nat));
}

/** The trading houses a country has before its buildings open any. */
const housesBuilt = (g: Game, nat: string): number => {
  const H = TRADE.houses;
  return MAJORS.includes(nat) || !!g.nations[nat]?.offmap || (worldOn(g) && WORLD.great.includes(nat)) ? H.major : H.minor;
};

/**
 * Whether every trading house a country has is in use. Buildings only ever add houses, so a country using fewer than it
 * has without them has one free, and its buildings are counted only when they could decide it (trade is weighed
 * against every country in turn, and counting the buildings walks the map).
 */
export function housesFull(g: Game, nat: string): boolean {
  const used = dealsOf(g, nat).length;
  return used >= Math.min(TRADE.houses.most, housesBuilt(g, nat)) && used >= housesOf(g, nat);
}

// ---- The way the goods go ---------------------------------------------------------------------------

/** What a long way by sea leaves of an agreement's worth. */
const farWorth = (seas: number): number => Math.max(TRADE.farLeast, 1 - TRADE.far * Math.max(0, seas - 1));

export interface TradeRoute {
  way: 'land' | 'sea' | 'none';
  /** The seas crossed, in order, for a sea route. */
  seas: number[];
  /** The share of the goods sunk on the way. */
  lost: number;
  /** The share of an agreement's full worth this way leaves, for distance and tolls, before anything is sunk: 1 across a border between the two countries' home ground. */
  keeps: number;
  /** A land route by a border between colonies: the first country's province at that border. */
  via?: number;
  /** A land route across other countries: those countries, in order. */
  through?: string[];
}

const NONE: TradeRoute = { way: 'none', seas: [], lost: 0, keeps: 0 };

/** What is worked out once for a nation and reused while several routes are looked at. */
interface SeaView { shut: boolean[]; risk: number[]; from: number[] }
export type TradeCtx = Map<string, SeaView>;

function seaView(g: Game, nat: string, ctx: TradeCtx): SeaView {
  let v = ctx.get(nat);
  if (v) return v;
  const n = g.nations[nat];
  const war = n.atWar.length > 0;
  // (Each sea's closing and risk from one count of its sides: navy.ts seaOdds. The playtest's finding 41.)
  // (And all of them in one sea reading, so that what each sea holds is looked at once: navy.ts seasStanding.)
  const odds = war ? seaReading(g, () => g.seas.map((z) => seaOdds(g, z.id, nat))) : null;
  v = {
    shut: g.seas.map((_, i) => !!odds && odds[i].shut),
    risk: g.seas.map((_, i) => (odds ? odds[i].risk : 0)),
    from: [],
  };
  // Goods are landed at a harbour. A country with none on the map still has its fishing ports: any coast will do.
  const ports = new Set<number>(), coasts = new Set<number>();
  for (const r of g.regions) if (r.ctrl === nat) for (const z of r.seas) { coasts.add(z); if (r.port) ports.add(z); }
  if (n.offmap) { const z = zoneOf(g, n.offmap.sea); if (z >= 0) ports.add(z); }
  v.from = [...(ports.size ? ports : coasts)];
  ctx.set(nat, v);
  return v;
}

/** Which countries hold ground beside which, colonies left out, worked out once for a set of routes. */
const BORDERS = new WeakMap<TradeCtx, Map<string, Set<string>>>();
function borders(g: Game, ctx: TradeCtx): Map<string, Set<string>> {
  let m = BORDERS.get(ctx);
  if (m) return m;
  m = new Map();
  for (const r of g.regions) {
    if (r.overseas) continue;
    for (const j of r.nb) {
      const o = g.regions[j].ctrl;
      if (o === r.ctrl || g.regions[j].overseas) continue;
      let set = m.get(r.ctrl);
      if (!set) m.set(r.ctrl, (set = new Set()));
      set.add(o);
    }
  }
  BORDERS.set(ctx, m);
  return m;
}

/** The fewest other countries goods must cross overland from one country to another, through ground at peace with both; null if there is no such way. */
function landWay(g: Game, a: string, b: string, ctx: TradeCtx): string[] | null {
  const B = borders(g, ctx), most = TRADE.transit.most;
  const open = (c: string): boolean => { const n = g.nations[c]; return !!n && n.alive && !atWar(g, c, a) && !atWar(g, c, b); };
  const prev = new Map<string, string>([[a, '']]), depth = new Map<string, number>([[a, 0]]);
  const queue = [a];
  for (let i = 0; i < queue.length; i++) {
    const at = queue[i], d = depth.get(at)!;
    for (const c of B.get(at) ?? []) {
      if (prev.has(c)) continue;
      if (c === b) {
        const out: string[] = [];
        for (let x = at; x !== a; x = prev.get(x)!) out.unshift(x);
        return out;
      }
      if (d >= most || !open(c)) continue;
      prev.set(c, at); depth.set(c, d + 1);
      queue.push(c);
    }
  }
  return null;
}

/**
 * How goods would go between two countries. Across a border between their home ground if they have one. Otherwise
 * by whichever open way leaves most of the agreement's worth: by sea, by a border between their colonies, or
 * overland across countries at peace with both.
 */
export function tradeRoute(g: Game, a: string, b: string, ctx: TradeCtx = new Map()): TradeRoute {
  const kept = ROUTES.get(ctx);
  if (!kept) return routeNow(g, a, b, ctx);
  const k = `${a}|${b}`;
  let r = kept.get(k);
  if (!r) kept.set(k, (r = routeNow(g, a, b, ctx)));
  return r;
}
/**
 * The ways found so far for a set of routes that asks the same pair more than once: the trade book, which asks whether a
 * country would sign (and why not, twice) and then what it would pay. Only a set entered here keeps them, and only while
 * the book is read: nobody writes into one, and nothing it rests on changes meanwhile.
 */
const ROUTES = new WeakMap<TradeCtx, Map<string, TradeRoute>>();
function routeNow(g: Game, a: string, b: string, ctx: TradeCtx): TradeRoute {
  let colony = -1;
  for (const r of g.regions) {
    if (r.ctrl !== a) continue;
    for (const j of r.nb) {
      const o = g.regions[j];
      if (o.ctrl !== b) continue;
      if (!r.overseas && !o.overseas) return { way: 'land', seas: [], lost: 0, keeps: 1 };
      if (colony < 0) colony = r.id;
    }
  }
  const ways: TradeRoute[] = [];
  if (colony >= 0) ways.push({ way: 'land', seas: [], lost: 0, keeps: TRADE.colony, via: colony });
  else {
    const through = landWay(g, a, b, ctx);
    if (through?.length) ways.push({ way: 'land', seas: [], lost: 0, keeps: Math.max(TRADE.farLeast, 1 - TRADE.transit.toll * through.length), through });
  }
  const sea = seaRoute(g, a, b, ctx);
  if (sea.way === 'sea') ways.push(sea);
  let best = NONE;
  for (const w of ways) if (w.keeps * (1 - w.lost) > best.keeps * (1 - best.lost) + 1e-9) best = w;
  return best;
}

function seaRoute(g: Game, a: string, b: string, ctx: TradeCtx): TradeRoute {
  return seaRouteFrom(g, seaView(g, a, ctx).from, a, b, ctx);
}

/**
 * The safest sea way for goods of country a, loaded at these seas (its own harbours, or another country's port it
 * reaches by rail: Swedish ore at Narvik), to country b's harbours. The seas either country cannot sail are shut, and
 * each sea's risk is the greater of the two. NONE where no way is open.
 */
export function seaRouteFrom(g: Game, from: number[], a: string, b: string, ctx: TradeCtx = new Map()): TradeRoute {
  const A = seaView(g, a, ctx), B = seaView(g, b, ctx);
  if (!from.length || !B.from.length) return NONE;
  const N = g.seas.length;
  const shut = (z: number): boolean => A.shut[z] || B.shut[z];
  const risk = (z: number): number => Math.max(A.risk[z], B.risk[z]);
  const cost = new Array<number>(N).fill(Infinity), prev = new Array<number>(N).fill(-1), done = new Array<boolean>(N).fill(false);
  for (const z of from) if (!shut(z)) cost[z] = 1 + 20 * risk(z);
  for (;;) {
    let at = -1;
    for (let i = 0; i < N; i++) if (!done[i] && cost[i] < Infinity && (at < 0 || cost[i] < cost[at])) at = i;
    if (at < 0) break;
    done[at] = true;
    for (const j of g.seas[at].adj) {
      if (done[j] || shut(j) || !canPass(g, at, j, a) || !canPass(g, at, j, b)) continue;
      const c = cost[at] + 1 + 20 * risk(j);
      if (c < cost[j]) { cost[j] = c; prev[j] = at; }
    }
  }
  let end = -1;
  for (const z of B.from) if (cost[z] < Infinity && (end < 0 || cost[z] < cost[end])) end = z;
  if (end < 0) return NONE;
  const seas: number[] = [];
  for (let z = end; z >= 0; z = prev[z]) seas.unshift(z);
  let safe = 1;
  for (const z of seas) safe *= 1 - risk(z);
  return { way: 'sea', seas, lost: Math.min(TRADE.sea.most, (1 - safe) * TRADE.sea.loss), keeps: farWorth(seas.length) };
}

// ---- What a shut gate costs the trade that ran through it (Version 84.1; ruling 176(e)) ---------------

export interface GateTradeRow {
  nat: string;
  name: string;
  /** The countries (by id) its trade with stops, and those its trade with goes the long way round. */
  stops: string[];
  round: string[];
  /** What it loses a month by it, its own commerce counted. */
  loss: number;
}
const crosses = (seas: number[], a: number, b: number): boolean => seas.some((z, k) => k > 0 && ((seas[k - 1] === a && z === b) || (seas[k - 1] === b && z === a)));
/**
 * Every country whose agreements run through a gate, with what each loses a month when its holder shuts it: the
 * way the goods take with the gate open against the way they find with it shut. 'open' and 'shut' are one game
 * with the gate open and with it shut (one of them an exact copy), so nothing here changes either. The greatest
 * loser first.
 */
export function gateTrade(open: Game, shut: Game, gate: number): GateTradeRow[] {
  const gt = open.gates[gate];
  if (!gt || !tradeRules(open)) return [];
  const co: TradeCtx = new Map(), cs: TradeCtx = new Map();
  const pays = (g: Game, d: TradeDeal, r: TradeRoute): number => (r.way === 'none' ? 0 : dealWorth(g, d.a, d.b, r.keeps) * (1 - r.lost));
  const rows = new Map<string, GateTradeRow>();
  for (const d of open.trade) {
    if (!can(open.nations[d.a]) || !can(open.nations[d.b]) || atWar(open, d.a, d.b)) continue;
    const ro = tradeRoute(open, d.a, d.b, co);
    if (ro.way !== 'sea' || !crosses(ro.seas, gt.a, gt.b)) continue;
    const rs = tradeRoute(shut, d.a, d.b, cs);
    const less = pays(open, d, ro) - pays(shut, d, rs);
    if (less <= 1e-9) continue;
    for (const [me, them] of [[d.a, d.b], [d.b, d.a]]) {
      const row = rows.get(me) ?? rows.set(me, { nat: me, name: open.nations[me].name, stops: [], round: [], loss: 0 }).get(me)!;
      (rs.way === 'none' ? row.stops : row.round).push(them);
      row.loss += less * (1 + civicSum(open, me).trade) * govMul(open, me, 'trade');
    }
  }
  return [...rows.values()].sort((x, y) => y.loss - x.loss || (x.nat < y.nat ? -1 : 1));
}
/** A nation's own agreements, looked at again now: the way the goods go, and what gets through. */
export function refreshTrade(g: Game, nat: string): void {
  const ctx: TradeCtx = new Map();
  for (const d of dealsOf(g, nat)) refresh(g, d, ctx);
}

// ---- Who will sign ----------------------------------------------------------------------------------

const side = (n: Nation): number => { const b = bloc(n); return b === 'axis' ? 1 : b === 'allies' ? -1 : 0; };

/** True when the people of one country (outside both alliances) will not hear of trade with the other's alliance. */
function cold(a: Nation, b: Nation): boolean {
  const sa = side(a), sb = side(b);
  if (sa !== 0 && bloc(b) === null && b.opinion * sa <= -TRADE.cold) return true;
  if (sb !== 0 && bloc(a) === null && a.opinion * sb <= -TRADE.cold) return true;
  return false;
}

/** What an agreement between two countries would be worth to each a month, before either's own commerce is counted. 'keeps' is the share the way the goods go leaves of it (a route's 'keeps'), 'wealth' what each is worth to trade with, where the caller has it. */
export function dealWorth(g: Game, a: string, b: string, keeps = 1, wealth: (nat: string) => number = (nat) => wealthOf(g, nat)): number {
  return (TRADE.base + TRADE.scale * Math.sqrt(Math.max(0, wealth(a)) * Math.max(0, wealth(b)))) * keeps;
}

const barred = (a: string, b: string): boolean => TRADE.never.some(([x, y]) => (x === a && y === b) || (x === b && y === a));

const the = (n: Nation): string => (/^(United|Soviet|Netherlands|Dominican Republic)/.test(n.name) ? `the ${n.name}` : n.name);

/** Why two countries cannot sign a trade agreement now; null when they can. Written for the first of the two. */
export function whyNoTrade(g: Game, a: string, b: string, ctx: TradeCtx = new Map(), ownHouse = true): string | null {
  const A = g.nations[a], B = g.nations[b];
  const The = (n: Nation): string => { const s = the(n); return s[0].toUpperCase() + s.slice(1); };
  if (!tradeRules(g)) return 'Trade agreements are signed in the grand campaign.';
  if (!A || !B || a === b) return 'There is nobody to sign with.';
  if (!can(A)) return `${A.name} is in no state to trade.`;
  if (!can(B)) return B.dormant ? `${The(B)} keeps to itself for now.` : `${The(B)} has fallen.`;
  if (atWar(g, a, b)) return `You are at war with ${the(B)}.`;
  if (dealOf(g, a, b)) return `You already trade with ${the(B)}.`;
  if (barred(a, b)) return `${The(B)} will not sign with you.`;
  if (cold(A, B)) return `Feeling in ${bloc(B) === null ? the(B) : the(A)} runs too strongly against it.`;
  if (ownHouse && housesFull(g, a)) return 'Every trading house you have is in use. A merchant quarter in a harbour town or your capital opens another.';
  if (housesFull(g, b)) return `${The(B)} has no trading house free.`;
  if (tradeRoute(g, a, b, ctx).way === 'none') return `No way is open for goods between you and ${the(B)}: no border, no ground at peace with you both between, and the sea is closed.`;
  return null;
}

// ---- Signing and ending -----------------------------------------------------------------------------

function refresh(g: Game, d: TradeDeal, ctx: TradeCtx): void {
  const r = tradeRoute(g, d.a, d.b, ctx);
  d.worth = dealWorth(g, d.a, d.b, r.way === 'none' ? 1 : r.keeps);
  d.way = r.way === 'none' ? d.way : r.way;
  d.seas = r.seas;
  if (r.via !== undefined) d.via = r.via; else delete d.via;
  if (r.through?.length) d.through = r.through; else delete d.through;
  d.lost = r.way === 'none' ? 1 : r.lost;
  d.state = r.way === 'none' ? 'cut' : r.lost >= TRADE.sea.raided ? 'raided' : 'open';
}

/** Signs an agreement between two countries. The player pays political capital for one he signs himself. */
export function signTrade(g: Game, a: string, b: string, ctx: TradeCtx = new Map(), free = false): TradeDeal | null {
  if (whyNoTrade(g, a, b, ctx) !== null) return null;
  const A = g.nations[a];
  if (!free && a === g.human) {
    if (A.pc < TRADE.sign.pc) return null;
    A.pc -= TRADE.sign.pc;
  }
  const d: TradeDeal = { a, b, since: g.turn, worth: 0, way: 'land', seas: [], lost: 0, state: 'open' };
  refresh(g, d, ctx);
  g.trade.push(d);
  return d;
}

/** Ends the agreement between two countries, if there is one. */
export function endTrade(g: Game, a: string, b: string): boolean {
  const d = dealOf(g, a, b);
  if (!d) return false;
  g.trade = g.trade.filter((x) => x !== d);
  return true;
}

/** What a nation's agreements pay it this month, with its own commerce counted. */
export function tradeIncome(g: Game, nat: string): number {
  const L = lookAt(g);
  return L ? L.once(`trade:${nat}`, () => tradeNow(g, nat)) : tradeNow(g, nat);
}
function tradeNow(g: Game, nat: string): number {
  if (!tradeRules(g) || !g.trade.length) return 0;
  let sum = 0;
  for (const d of g.trade) if ((d.a === nat || d.b === nat) && d.state !== 'cut') sum += d.worth * (1 - d.lost);
  return sum > 0 ? sum * (1 + civicSum(g, nat).trade) * govMul(g, nat, 'trade') : 0;
}

/** The partner that would pay a country most, of those that would sign now. */
const byWorth = (g: Game, a: string, ctx: TradeCtx, skip: (b: string) => boolean): string | null => {
  let best: string | null = null, top = 0;
  for (const B of Object.values(g.nations)) {
    if (B.id === a || !can(B) || skip(B.id)) continue;
    if (whyNoTrade(g, a, B.id, ctx) !== null) continue;
    const r = tradeRoute(g, a, B.id, ctx);
    const pays = dealWorth(g, a, B.id, r.keeps) * (1 - r.lost);
    if (pays > top) { top = pays; best = B.id; }
  }
  return best;
};

/** The partner that would pay this country most of those that would sign now, or null: what a staff with a free trading house signs with. */
export const bestPartner = (g: Game, nat: string, ctx: TradeCtx = new Map()): string | null => byWorth(g, nat, ctx, () => false);

/**
 * A nation's month of trade, at the start of its turn: agreements that war, a fall or bad feeling have ended are
 * struck out, the rest are looked over (what they are worth, how the goods go, what is sunk), and a computer-run
 * country with a free trading house signs with the best partner it can find.
 */
export function tradeTick(g: Game, nat: string): void {
  if (!tradeRules(g)) return;
  const n = g.nations[nat];
  if (!n) return;
  const ctx: TradeCtx = new Map();
  for (const d of dealsOf(g, nat)) {
    const o = other(d, nat), O = g.nations[o];
    const dead = !can(n) || !can(O), war = atWar(g, nat, o), sour = !dead && !war && cold(n, O);
    if (dead || war || sour) {
      endTrade(g, d.a, d.b);
      const mine = g.human === nat || g.human === o;
      if (mine) {
        const them = g.nations[g.human === nat ? o : nat].name;
        headline(g, 'info', war ? `War ends your trade with ${them}.` : dead ? `Your trade with ${them} is at an end.` : `${them} breaks off its trade agreement with you: feeling there runs too strongly against it.`, g.human!);
      }
      continue;
    }
    const was = d.state;
    refresh(g, d, ctx);
    // The player hears of it whichever of the two countries' months finds the way closed.
    if (d.state === 'cut' && was !== 'cut' && (nat === g.human || o === g.human)) headline(g, 'info', `No goods are getting through from ${(nat === g.human ? O : n).name}: the way is closed to your trade.`, g.human!);
    // Two computer-run countries give up an agreement nothing is getting through, and look elsewhere.
    else if (d.state === 'cut' && nat !== g.human && o !== g.human) endTrade(g, d.a, d.b);
  }
  if (nat === g.human || !can(n) || n.capital < 0) return;
  for (let k = 0; k < 2 && !housesFull(g, nat); k++) {
    const b = byWorth(g, nat, ctx, (id) => id === g.human);
    if (!b || !signTrade(g, nat, b, ctx, true)) break;
  }
}

/** When the grand campaign opens: the agreements history had standing, then every country fills its houses with the best partners it can find. */
export function openTrade(g: Game): void {
  if (!tradeRules(g) || g.flags['trade:open']) return;
  g.flags['trade:open'] = 1;
  const ctx: TradeCtx = new Map();
  for (const [a, b] of [...TRADE.pairs, ...(worldOn(g) ? WORLD.pairs : [])]) signTrade(g, a, b, ctx, true);
  const order = Object.values(g.nations).filter(can).sort((x, y) => wealthOf(g, y.id) - wealthOf(g, x.id) || (x.id < y.id ? -1 : 1));
  for (let round = 0; round < TRADE.houses.most; round++) {
    let signed = false;
    for (const n of order) {
      if (housesFull(g, n.id)) continue;
      const b = byWorth(g, n.id, ctx, () => false);
      if (b && signTrade(g, n.id, b, ctx, true)) signed = true;
    }
    if (!signed) break;
  }
}

// ---- The books an interface shows -------------------------------------------------------------------

/** The line an agreement's goods follow on the map: capital to capital overland, harbour to harbour through the middle of each sea. Empty when no way is open. */
export function tradePath(g: Game, d: TradeDeal): [number, number][] {
  if (d.state === 'cut' || d.way === 'none') return [];
  const seat = (nat: string): Region | null => {
    const c = g.nations[nat]?.capital ?? -1;
    if (c >= 0 && g.regions[c]?.ctrl === nat) return g.regions[c];
    return g.regions.find((r) => r.ctrl === nat && r.owner === nat) ?? g.regions.find((r) => r.ctrl === nat) ?? null;
  };
  const A = seat(d.a), B = seat(d.b);
  if (d.way === 'land') {
    // A border between colonies: the line runs from the colony, not from the far-off capital.
    const from = d.via !== undefined && g.regions[d.via] ? g.regions[d.via] : A;
    const to = d.via !== undefined && from ? g.regions[from.nb.find((j) => g.regions[j].ctrl === d.b) ?? -1] ?? B : B;
    if (!from || !to) return [];
    // Across other countries the line runs by their capitals.
    const mid = (d.through ?? []).map(seat).filter((r): r is Region => !!r).map((r): [number, number] => [r.x, r.y]);
    return [[from.x, from.y], ...mid, [to.x, to.y]];
  }
  if (!d.seas.length) return [];
  const harbour = (nat: string, z: number, home: Region | null): Region | null => {
    let best: Region | null = null, far = Infinity;
    for (const id of g.seas[z].coast) {
      const r = g.regions[id];
      if (!r.port || r.ctrl !== nat) continue;
      const dist = home ? chartDist(g, r, home) : 0;
      if (dist < far) { far = dist; best = r; }
    }
    return best;
  };
  const pts: [number, number][] = [];
  const ha = harbour(d.a, d.seas[0], A), hb = harbour(d.b, d.seas[d.seas.length - 1], B);
  if (ha) pts.push([ha.x, ha.y]);
  for (const z of d.seas) pts.push([g.seas[z].x, g.seas[z].y]);
  if (hb) pts.push([hb.x, hb.y]);
  return pts.length >= 2 ? pts : [];
}

export interface TradeRow {
  nat: string;
  name: string;
  /** What it pays this nation a month now, and what it would with nothing sunk. */
  pays: number;
  full: number;
  way: 'land' | 'sea' | 'none';
  seas: number[];
  /** In words: 'Overland', 'By sea through the Baltic Sea'. */
  route: string;
  state: 'open' | 'raided' | 'cut';
  lost: number;
  since: number;
  /** The line to draw on the map, as points. */
  path: [number, number][];
}

export interface TradeOffer {
  nat: string;
  name: string;
  /** What it would pay this nation a month. */
  pays: number;
  way: 'land' | 'sea' | 'none';
  route: string;
  /** Why it cannot be signed now, or null. 'poor' is true when political capital is the only thing in the way, 'full' when only a free trading house of the nation's own is wanting. */
  why: string | null;
  poor: boolean;
  full: boolean;
}

export interface TradeBook {
  nat: string;
  /** Trading houses in use and in all, and the most any country can have. */
  used: number;
  houses: number;
  most: number;
  /** What all the agreements pay a month, and the share its commerce buildings add to that. */
  income: number;
  boost: number;
  /** What signing costs in political capital, and what the nation has. */
  cost: number;
  pc: number;
  deals: TradeRow[];
  offers: TradeOffer[];
}

const routeWords = (g: Game, r: { way: 'land' | 'sea' | 'none'; seas: number[]; via?: number; through?: string[] }): string => {
  if (r.way === 'land') {
    if (r.through?.length) { const ns = r.through.map((c) => (g.nations[c] ? the(g.nations[c]) : c)); return `Overland across ${ns.length <= 1 ? ns.join('') : `${ns.slice(0, -1).join(', ')} and ${ns[ns.length - 1]}`}`; }
    return r.via !== undefined && g.regions[r.via] ? `Overland, by way of ${g.regions[r.via].name}` : 'Overland';
  }
  if (r.way === 'none' || !r.seas.length) return 'No way open';
  return `By sea through ${seaWhatList(r.seas.map((z) => g.seas[z].name))}`;
};

/** Whether a nation has a trade book at all (tradeBook gives one): for a button that leads to it. */
export const hasTradeBook = (g: Game, nat: string): boolean => tradeRules(g) && !!g.nations[nat];

/**
 * A nation's trade: its agreements, and every country it could sign with, the richest prospect first. (Speed, 25 December
 * 2026: read as one sea reading, each way found once and each country's wealth summed once; the nation's own was summed
 * again for every country on the map.)
 */
export function tradeBook(g: Game, nat: string): TradeBook | null {
  return hasTradeBook(g, nat) ? seaReading(g, () => bookNow(g, nat)) : null;
}
function bookNow(g: Game, nat: string): TradeBook {
  const n = g.nations[nat];
  const ctx: TradeCtx = new Map();
  ROUTES.set(ctx, new Map());
  const purses = new Map<string, number>();
  const wealth = (x: string): number => { let w = purses.get(x); if (w === undefined) purses.set(x, (w = wealthOf(g, x))); return w; };
  // (The country's form of government counts here as it does in tradeIncome, so the rows add up to the headline.)
  const boost = civicSum(g, nat).trade, times = (1 + boost) * govMul(g, nat, 'trade');
  const deals: TradeRow[] = dealsOf(g, nat).map((d) => {
    const o = other(d, nat);
    return {
      nat: o, name: g.nations[o].name, pays: d.state === 'cut' ? 0 : d.worth * (1 - d.lost) * times, full: d.worth * times,
      way: d.way, seas: d.seas, route: d.state === 'cut' ? 'No way open' : routeWords(g, d), state: d.state, lost: d.lost, since: d.since, path: tradePath(g, d),
    };
  }).sort((x, y) => y.full - x.full || (x.nat < y.nat ? -1 : 1));
  const offers: TradeOffer[] = [];
  for (const B of Object.values(g.nations)) {
    if (B.id === nat || !can(B) || dealOf(g, nat, B.id)) continue;
    let why = whyNoTrade(g, nat, B.id, ctx);
    const full = why !== null && whyNoTrade(g, nat, B.id, ctx, false) === null;
    const r = atWar(g, nat, B.id) ? NONE : tradeRoute(g, nat, B.id, ctx);
    const poor = why === null && n.pc < TRADE.sign.pc;
    if (poor) why = `Needs ${TRADE.sign.pc} political capital.`;
    offers.push({ nat: B.id, name: B.name, pays: dealWorth(g, nat, B.id, r.way === 'none' ? 1 : r.keeps, wealth) * (1 - r.lost) * times, way: r.way, route: routeWords(g, r), why, poor, full });
  }
  const near = (o: TradeOffer): number => (o.why === null || o.poor || o.full ? 0 : 1);
  offers.sort((x, y) => near(x) - near(y) || y.pays - x.pays || (x.nat < y.nat ? -1 : 1));
  return { nat, used: deals.length, houses: housesOf(g, nat), most: TRADE.houses.most, income: tradeIncome(g, nat), boost, cost: TRADE.sign.pc, pc: n.pc, deals, offers };
}
