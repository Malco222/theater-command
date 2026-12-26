// Bread trains (release 2; Brian, 23 December 2026 03:45Z, "keep going" to the idea "send your own food to calm an
// angry province or win over a hungry neutral"). The numbers and the rule's words are in data/campaign/bread.json.
//
// It is squeezing the other way round (squeeze.ts): supplies go out, and people come over. An occupier feeds a province
// it holds, and the anger there dies down and the bands on its roads thin out. A member of an alliance feeds a neutral
// the war has cut off from its food, and that people's opinion moves toward its side. Both are standing orders, paid
// each month from the giver's own supplies, and the giver's armies come first.
//
// Who is hungry is read from the map: what a country bought abroad in peace, and how many of its ways in the war has
// shut. A bread ship sails the same seas as any other cargo and is sunk by the same enemy (trade.ts). The same for
// every country. How fond a computer country is of it is drawn for each war from the campaign's seed, never the game's
// dice. The whole of it is behind the flag 'bread' (the Options row 'Bread trains'). Off, every war is the war without it.

import data from '../../data/campaign/bread.json';
import { Rng, hashString } from '../core/rng';
import { landRun } from './breadstate';
import { partisansAt } from './columns';
import { courtable, majorsOf, receptive, step } from './diplomacy';
import { allied, bloc, headline, placeName, theName } from './game';
import { ownPath } from './league';
import { seaOdds, seaReading, zoneOf } from './navy';
import { RES, keepsStores, resRules, stores, storesOf } from './resources';
import { angerOf, easeLand, occupiedLand, occupies, squeezed } from './squeeze';
import { tradeRoute, type TradeCtx } from './trade';
import type { BreadRun, Game, Nation, Region } from './types';

export const BREAD = data as unknown as {
  ration: number; least: number; calm: number; quiet: number;
  needs: Record<string, number>; ruined: Record<string, number>;
  sea: number; land: number; search: number; through: number; hungry: number;
  pull: number; top: number; upto: number; cold: number; most: number; price: number;
  ai: { least: number; most: number; spare: number; anger: number; bands: number; each: number; worth: number; keep: number };
};

export const breadOn = (g: Game): boolean => g.flags.open === 1 && g.flags.bread === 1 && resRules(g);

/** The Options switch. Off, every order is forgotten. */
export function setBread(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.bread = 1;
  else { delete g.flags.bread; delete g.bread; }
  return breadOn(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`bread:${g.seed}:${key.join(':')}`)).next();
const clamp = (x: number, a: number, b: number): number => Math.max(a, Math.min(b, x));

/** Every bread order a country has given that still stands. */
export const runsOf = (g: Game, nat: string): BreadRun[] => (breadOn(g) ? (g.bread ?? []).filter((b) => b.by === nat) : []);
/** Its order for a neutral, or undefined. */
export const folkRun = (g: Game, nat: string, to: string): BreadRun | undefined => runsOf(g, nat).find((b) => b.nat === to);
export { landRun } from './breadstate';

function end(g: Game, run: BreadRun): void {
  g.bread = (g.bread ?? []).filter((b) => b !== run);
  if (!g.bread.length) delete g.bread;
}

// ---- Who is hungry ----------------------------------------------------------------------------------------------

/** What of the usual cargoes passes each sea for a country at peace: less where one side's war fleets shut it to the other. */
function seasOpen(g: Game): number[] {
  const at = majorsOf(g).filter((m) => g.nations[m]?.alive && g.nations[m].atWar.length);
  // (One sea reading for them all: each sea is looked at once for the seven of them.)
  return seaReading(g, () => g.seas.map((_, z) => {
    let worst = 0;
    for (const m of at) { const o = seaOdds(g, z, m); worst = Math.max(worst, o.shut ? 1 : o.risk); }
    return 1 - BREAD.search * worst;
  }));
}

/** The best road from the open ocean to every sea, as the share of the cargoes that come through. */
function roadsIn(g: Game): number[] {
  const open = seasOpen(g), best = new Array<number>(g.seas.length).fill(0), done = new Array<boolean>(g.seas.length).fill(false);
  const ocean = zoneOf(g, 'natl');
  if (ocean < 0) return best;
  best[ocean] = open[ocean];
  for (;;) {
    let at = -1;
    for (let z = 0; z < best.length; z++) if (!done[z] && best[z] > 0 && (at < 0 || best[z] > best[at])) at = z;
    if (at < 0) return best;
    done[at] = true;
    for (const z of g.seas[at].adj) best[z] = Math.max(best[z], best[at] * open[z]);
  }
}

/** The roads by sea, worked out once for a set of countries looked at in the same moment. */
export interface HungerCtx { roads?: number[]; trade: TradeCtx }
export const hungerCtx = (): HungerCtx => ({ trade: new Map() });

/** How open a country's ways to the world's food are, 0 to 1: its harbours and its land neighbours. */
export function waysOpen(g: Game, nat: string, ctx: HungerCtx = hungerCtx()): { open: number; sea: number | null; land: number | null } {
  // (A country with no harbour on the map still has its fishing ports, as in trade.ts: Ireland's bread comes by sea.)
  const ports = new Set<number>(), coasts = new Set<number>(), beside = new Set<string>();
  for (const r of g.regions) {
    if (r.owner !== nat || r.ctrl !== nat || r.overseas) continue;
    for (const z of r.seas) { coasts.add(z); if (r.port) ports.add(z); }
    for (const j of r.nb) { const o = g.regions[j]; if (!o.overseas && o.owner !== nat) beside.add(o.ctrl); }
  }
  beside.delete(nat);
  const seas = ports.size ? ports : coasts;
  const roads = seas.size ? (ctx.roads ??= roadsIn(g)) : null;
  const sea = roads ? Math.max(...[...seas].map((z) => roads[z])) : null;
  const land = beside.size ? [...beside].reduce((s, id) => s + (g.nations[id]?.atWar.length ? BREAD.through : 1), 0) / beside.size : null;
  const parts = (sea === null ? 0 : BREAD.sea) + (land === null ? 0 : BREAD.land);
  return { open: parts ? ((sea ?? 0) * BREAD.sea + (land ?? 0) * BREAD.land) / parts : 1, sea, land };
}

/** The share of its food a neutral goes without this month, 0 to 1. */
export function hungerOf(g: Game, nat: string, ctx?: HungerCtx): number {
  const need = BREAD.needs[nat] ?? BREAD.needs._default, ruined = BREAD.ruined[nat] ?? 0;
  if (need + ruined <= 0) return 0;
  return clamp(need * (1 - waysOpen(g, nat, ctx).open) + ruined, 0, 1);
}

/** All a country's people eat in a month, in supplies: what its own land gives, and what it bought abroad in peace. */
function eats(g: Game, nat: string): number {
  let own = 0;
  for (const r of g.regions) if (r.owner === nat && r.ctrl === nat && !r.overseas) own += grown(r);
  return own / (1 - clamp(BREAD.needs[nat] ?? BREAD.needs._default, 0, 0.9));
}
const grown = (r: Region): number => RES.sup.land[r.terrain] + r.fac * RES.sup.factory;

// ---- What it costs, and what it does -----------------------------------------------------------------------------

/** The supplies a month of bread for a province costs. */
export const landCost = (g: Game, r: Region): number => Math.max(BREAD.least, grown(r) * BREAD.ration);

/** How many countries send this neutral bread, `nat` counted among them. */
const givers = (g: Game, nat: string, to: string): number => new Set([nat, ...(g.bread ?? []).filter((b) => b.nat === to).map((b) => b.by)]).size;

/** The supplies a month of bread for a neutral costs this giver: its part of all that is missing. */
export const folkCost = (g: Game, nat: string, to: string, ctx?: HungerCtx): number => (eats(g, to) * hungerOf(g, to, ctx)) / givers(g, nat, to);

const sideOf = (g: Game, nat: string): 'allies' | 'axis' | null => { const b = g.nations[nat] ? bloc(g.nations[nat]) : null; return b === 'allies' || b === 'axis' ? b : null; };

/** The way the bread goes, and the share of it lost at sea. */
export function wayTo(g: Game, nat: string, to: string, ctx: HungerCtx = hungerCtx()): { way: 'land' | 'sea' | 'none'; lost: number; seas: number[] } {
  const r = tradeRoute(g, nat, to, ctx.trade);
  return { way: r.way, lost: r.way === 'none' ? 1 : r.lost, seas: r.seas };
}

/** How far a month of this giver's bread would move a neutral's opinion toward its side, all of it landed. */
export function folkPull(g: Game, nat: string, to: string, ctx?: HungerCtx): number {
  const b = sideOf(g, nat), T = g.nations[to];
  if (!b || !T) return 0;
  return (Math.min(BREAD.top, BREAD.pull * hungerOf(g, to, ctx)) * receptive(T, b)) / givers(g, nat, to);
}

/** True where the bread can reach a province: by ground its side holds, from its own land, or by a harbour whose sea is not shut to it. */
export function roadToLand(g: Game, nat: string, r: Region): boolean {
  return (r.port && r.seas.some((z) => !seaOdds(g, z, nat).shut)) || groundTo(g, nat, r);
}

/** True where ground its side holds joins a province to the giver's own land. */
function groundTo(g: Game, nat: string, r: Region): boolean {
  const seen = new Set([r.id]), next = [r.id];
  while (next.length) {
    const at = g.regions[next.pop()!];
    if (at.owner === nat && at.id !== r.id) return true;
    for (const j of at.nb) {
      const o = g.regions[j];
      if (!seen.has(j) && (o.ctrl === nat || allied(g, o.ctrl, nat))) { seen.add(j); next.push(j); }
    }
  }
  return false;
}

/** True where a giver's bread goes by ship and not by train, to a province it holds or to a neutral. */
export const byShip = (g: Game, nat: string, to: number | string): boolean => (typeof to === 'number' ? !groundTo(g, nat, g.regions[to]) : wayTo(g, nat, to).way === 'sea');

/** The supplies a country could send this month and still give its own armies and people all they need at the next reckoning; for one that keeps no stores, what its money buys. */
export function spare(g: Game, nat: string): number {
  if (!keepsStores(g, nat)) return Math.max(0, g.nations[nat]?.pp ?? 0) / BREAD.price;
  const b = stores(g, nat)!.sup;
  return Math.max(0, Math.min(b.stock, b.stock + b.net));
}

/** What all its bread orders cost it a month. */
export const breadBill = (g: Game, nat: string, ctx: HungerCtx = hungerCtx()): number => runsOf(g, nat).reduce((s, b) => s + (b.nat ? folkCost(g, nat, b.nat, ctx) : landCost(g, g.regions[b.reg!])), 0);

// ---- The orders ----------------------------------------------------------------------------------------------------

const OFF = 'Bread trains are switched off in Options.';

/** Why no bread can go to this province, or null. */
export function whyNotFeedLand(g: Game, nat: string, reg: number): string | null {
  if (!breadOn(g)) return OFF;
  const r = g.regions[reg];
  if (!r) return 'Click a province you occupy first.';
  const name = placeName(r.name);
  if (r.ctrl !== nat) return `You do not hold ${name}.`;
  if (!occupies(g, nat, r)) return r.owner === nat ? `The people of ${name} are your own.` : `The people of ${name} are an ally's.`;
  if (landRun(g, r)) return `Your bread goes to ${name} already.`;
  if (angerOf(g, r) <= 0 && !squeezed(g, r) && partisansAt(g, nat, r.id) <= 0) return `The people of ${name} are quiet. They need no bread from you.`;
  if (!roadToLand(g, nat, r)) return `${name} is cut off: no train and no ship of yours can reach it.`;
  return null;
}

/** Orders bread for a province every month. More is no longer taken from it. Returns why not, or null when it is done. */
export function feedLand(g: Game, nat: string, reg: number): string | null {
  const why = whyNotFeedLand(g, nat, reg);
  if (why) return why;
  if (squeezed(g, g.regions[reg])) easeLand(g, nat, reg);
  (g.bread ??= []).push({ by: nat, reg, since: g.turn, ...(angerOf(g, g.regions[reg]) > 0 ? { calms: 1 as const } : {}) });
  return null;
}

/** Why no bread can go to this neutral, or null. */
export function whyNotFeedFolk(g: Game, nat: string, to: string, ctx: HungerCtx = hungerCtx()): string | null {
  if (!breadOn(g)) return OFF;
  const T = g.nations[to], b = sideOf(g, nat);
  if (!T || to === nat) return 'Pick a neutral country first.';
  if (!b) return 'Only a member of the Allies or the Axis can win a neutral over with bread.';
  if (!courtable(T) || ownPath(g, to)) return `${T.name} is not open to being won over.`;
  if (folkRun(g, nat, to)) return `Your bread goes to ${theName(T)} already.`;
  if (hungerOf(g, to, ctx) < BREAD.hungry) return `The people of ${theName(T)} have enough to eat.`;
  if (T.opinion * (b === 'axis' ? 1 : -1) <= -BREAD.cold) return `${T.name} would turn your bread away: feeling there runs too strongly against your side.`;
  if (wayTo(g, nat, to, ctx).way === 'none') return `No way is open to ${theName(T)}: no border, no ground at peace with you both between, and the sea is closed.`;
  if (runsOf(g, nat).filter((x) => x.nat).length >= BREAD.most) return `You feed ${BREAD.most} neutrals already. Stop one first.`;
  return null;
}

/** Orders bread for a hungry neutral every month. Returns why not, or null when it is done. */
export function feedFolk(g: Game, nat: string, to: string): string | null {
  const why = whyNotFeedFolk(g, nat, to);
  if (why) return why;
  (g.bread ??= []).push({ by: nat, nat: to, since: g.turn });
  return null;
}

/** Stops the bread for a province or a neutral. */
export function stopBread(g: Game, nat: string, to: number | string): string | null {
  const run = runsOf(g, nat).find((b) => (typeof to === 'number' ? b.reg === to : b.nat === to));
  if (!run) return 'No bread of yours goes there.';
  end(g, run);
  return null;
}

// ---- What the room shows --------------------------------------------------------------------------------------------

export interface HungryRow {
  nat: string;
  /** The share of its food it goes without, 0 to 1. */
  hunger: number;
  cost: number;
  /** The points of opinion a month of bread moves it toward the viewer's side, what is sunk on the way taken off. */
  pull: number;
  way: 'land' | 'sea' | 'none';
  lost: number;
  run?: BreadRun;
  why: string | null;
  /** Who else feeds it. */
  others: string[];
}

/** Every neutral that goes hungry, and every one this country feeds, the hungriest first. */
export function hungryNeutrals(g: Game, nat: string): HungryRow[] {
  if (!breadOn(g)) return [];
  const ctx = hungerCtx(), out: HungryRow[] = [];
  for (const T of Object.values(g.nations)) {
    if (T.id === nat || !courtable(T) || ownPath(g, T.id)) continue;
    const run = folkRun(g, nat, T.id), hunger = hungerOf(g, T.id, ctx);
    if (hunger < BREAD.hungry && !run) continue;
    const way = wayTo(g, nat, T.id, ctx);
    out.push({
      nat: T.id, hunger, cost: folkCost(g, nat, T.id, ctx), pull: folkPull(g, nat, T.id, ctx) * (1 - way.lost), way: way.way, lost: way.lost, run,
      why: run ? null : whyNotFeedFolk(g, nat, T.id, ctx), others: [...new Set((g.bread ?? []).filter((b) => b.nat === T.id && b.by !== nat).map((b) => b.by))],
    });
  }
  return out.sort((a, b) => b.hunger - a.hunger || (a.nat < b.nat ? -1 : 1));
}

// ---- The month -----------------------------------------------------------------------------------------------------------

/** Takes a month's bread out of the giver's depots, or its treasury. */
function pay(g: Game, nat: string, cost: number): void {
  const st = storesOf(g, nat);
  if (st) st.sup = Math.max(0, st.sup - cost);
  else g.nations[nat].pp -= cost * BREAD.price;
}

/** As the month turns (turn.ts), after the squeezed land's: every country's bread leaves, or does not, and does its work. */
export function breadMonth(g: Game): void {
  if (!g.bread) return;
  if (!breadOn(g)) { delete g.bread; return; }
  const ctx = hungerCtx();
  const tell = (nat: string, text: string, reg?: number): void => { if (nat === g.human) headline(g, 'event', text, nat, reg); };
  // (Every order is read against the month as it closed: what one giver sends does not change what the next one finds.)
  const news: { T: Nation; by: Nation }[] = [];
  const left = new Map<string, number>();
  for (const run of [...g.bread]) {
    const by = g.nations[run.by];
    if (!by?.alive) { end(g, run); continue; }
    if (!left.has(run.by)) left.set(run.by, spare(g, run.by));
    const short = (cost: number): boolean => {
      if (cost <= left.get(run.by)! + 1e-9) { left.set(run.by, left.get(run.by)! - cost); return false; }
      if (run.why !== 'short') tell(run.by, `No bread left for ${run.nat ? theName(g.nations[run.nat]) : placeName(g.regions[run.reg!].name)} this month: your own armies come first, and your ${keepsStores(g, run.by) ? 'depots have' : 'treasury has'} nothing to spare. The order stands.`, run.reg);
      run.why = 'short'; run.got = 0;
      return true;
    };
    if (run.reg !== undefined) {
      const r = g.regions[run.reg];
      if (r.ctrl !== run.by || !occupies(g, run.by, r)) { end(g, run); continue; }
      if (!roadToLand(g, run.by, r)) {
        if (run.why !== 'way') tell(run.by, `No bread reaches ${placeName(r.name)}: it is cut off from you.`, r.id);
        run.why = 'way'; run.got = 0;
        continue;
      }
      const cost = landCost(g, r);
      if (short(cost)) continue;
      pay(g, run.by, cost);
      delete run.why; run.got = 1; run.sent = (run.sent ?? 0) + cost;
      const o = g.occ?.[r.id];
      if (o && o.by === run.by && o.anger > 0) o.anger = Math.max(0, o.anger - BREAD.calm);
      if (run.calms && angerOf(g, r) <= 0) {
        if (o && o.since === undefined) { delete g.occ![r.id]; if (!Object.keys(g.occ!).length) delete g.occ; }
        tell(run.by, `The people of ${placeName(r.name)} are quiet again. Your bread has done its work there and stops.`, r.id);
        end(g, run);
      }
      continue;
    }
    const T = g.nations[run.nat!], b = sideOf(g, run.by);
    if (!T || !b || !courtable(T) || ownPath(g, T.id)) {
      if (T) {
        tell(run.by, T.alive && allied(g, T.id, run.by) ? `${T.name} stands on your side now, and your bread helped. No more is sent.`
          : `${!T.alive ? `${T.name} has fallen.` : T.atWar.length ? `${T.name} is at war now.` : `${T.name} is no longer open to being won over.`} No more of your bread goes there.`, T.capital);
      }
      end(g, run);
      continue;
    }
    if (hungerOf(g, T.id, ctx) < BREAD.hungry) { tell(run.by, `The ways to ${theName(T)} are open again and its people have enough to eat. Your bread stops.`, T.capital); end(g, run); continue; }
    if (T.opinion * (b === 'axis' ? 1 : -1) <= -BREAD.cold) { tell(run.by, `${T.name} turns your bread away: feeling there runs too strongly against your side.`, T.capital); end(g, run); continue; }
    const way = wayTo(g, run.by, T.id, ctx);
    if (way.way === 'none') {
      if (run.why !== 'way') tell(run.by, `Your bread cannot reach ${theName(T)}: every way there is shut.`, T.capital);
      run.why = 'way'; run.got = 0;
      continue;
    }
    const cost = folkCost(g, run.by, T.id, ctx);
    if (short(cost)) continue;
    pay(g, run.by, cost);
    if (!run.sent) news.push({ T, by });
    delete run.why; run.got = 1 - way.lost; run.sent = (run.sent ?? 0) + cost;
    const s = b === 'axis' ? 1 : -1, warm = T.opinion * s;
    // (Friends, not soldiers: bread brings them so far and no further.)
    if (warm < BREAD.upto) T.opinion = clamp(s * Math.min(BREAD.upto, warm + folkPull(g, run.by, T.id, ctx) * (1 - way.lost)), -100, 100);
    // (A neutral the player feeds is his affair, as one he courts: the history dial does not hold it back from joining.)
    if (run.by === g.human && g.flags.hist !== undefined) g.flags[`courted:${T.id}`] = g.turn;
    if (way.lost > 0 && draw(g, g.turn, 'ship', run.by, T.id) < way.lost) tell(run.by, `A bread ship for ${theName(T)} is sunk in ${worstSea(g, run.by, way.seas)}. The rest comes through.`, T.capital);
  }
  if (g.human) for (const { T, by } of news) if (by.id !== g.human) headline(g, 'info', `${by.adj} bread reaches ${theName(T)}, whose people are hungry. They will remember who sent it.`, by.id, T.capital);
}

/** The sea on the way where the enemy is most dangerous. */
function worstSea(g: Game, nat: string, seas: number[]): string {
  const z = seas.reduce((a, b) => (seaOdds(g, b, nat).risk > seaOdds(g, a, nat).risk ? b : a), seas[0]);
  return `the ${g.seas[z].name}`;
}

// ---- The computer's staffs ---------------------------------------------------------------------------------------------

/** How fond a computer country is of it in this war, 0 to 1. */
export const givingOf = (g: Game, nat: string): number => BREAD.ai.least + (BREAD.ai.most - BREAD.ai.least) * draw(g, 'gives', nat);

/** A computer staff's month (turn.ts stepAI), after what it takes from its occupied land: orders it can no longer afford are stopped, and new ones given. */
export function aiBread(g: Game, nat: string): void {
  if (nat === g.human || !breadOn(g) || !keepsStores(g, nat)) return;
  const n = g.nations[nat], A = BREAD.ai;
  if (!n?.alive) return;
  const mine = runsOf(g, nat), b = stores(g, nat)!.sup;
  // (Its own armies first: with its depots under half of what it calls plenty, it feeds nobody.)
  if (b.stock < b.cap * A.spare * 0.5) { for (const run of mine) end(g, run); return; }
  const roads = new Set((g.columns?.[nat] ?? []).flatMap((run) => run.path));
  const bands = (r: Region): boolean => roads.has(r.id) && partisansAt(g, nat, r.id) >= A.bands;
  for (const run of mine) if (run.reg !== undefined && !run.calms && !roads.has(run.reg)) end(g, run);
  if (b.stock < b.cap * A.spare || draw(g, g.turn, 'think', nat) >= givingOf(g, nat)) return;
  let room = A.each - runsOf(g, nat).filter((x) => x.reg !== undefined).length;
  if (room > 0) for (const r of occupiedLand(g, nat)) {
    if (room <= 0) break;
    if (squeezed(g, r) || (angerOf(g, r) < A.anger && !bands(r))) continue;
    if (feedLand(g, nat, r.id) === null) room--;
  }
  const side = sideOf(g, nat);
  if (!side || !majorsOf(g).includes(nat) || runsOf(g, nat).some((x) => x.nat)) return;
  const ctx = hungerCtx();
  let best: { to: string; worth: number } | null = null;
  for (const T of Object.values(g.nations)) {
    // (One that is as friendly as bread can make it is won already: its bread goes where it changes something.)
    const s = side === 'axis' ? 1 : -1;
    if (T.opinion * s >= BREAD.upto - 5 || whyNotFeedFolk(g, nat, T.id, ctx) !== null) continue;
    const pull = folkPull(g, nat, T.id, ctx) * (1 - wayTo(g, nat, T.id, ctx).lost);
    if (pull < A.worth) continue;
    const worth = pull / (1 + folkCost(g, nat, T.id, ctx)) * (0.6 + 0.8 * draw(g, 'likes', nat, T.id)) * (step(T) * s < 0 ? A.keep : 1);
    if (!best || worth > best.worth) best = { to: T.id, worth };
  }
  if (best) feedFolk(g, nat, best.to);
}
