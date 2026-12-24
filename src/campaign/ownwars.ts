// Wars of a country's own choosing (release 2; Brian, 24 December 2026, of the anything goes setting: "make sure the
// historical parts you keep bringing up about when countries actually attack as well as the size of their armies. Don't
// apply to that. I want that game mode to be like a sandbox where it's completely different and not tied to historical
// timelines and events").
//
// Everything here answers only where noScript(g) does: the last stop of the history dial with that switch on. There the
// staffs leave history's list of great attacks unread (staff.ts opsOf: Germany's blow in the west, the Winter War, Italy's
// entry and the rest, each with its month and its victim), and take their great choices from three places:
//   - the chances they see (opening.ts), as at stops 3 and 4;
//   - `own:X`, a neighbour the staff has marked for itself. Each country is dealt a will of its own from the war's seed
//     (`willOf`): whether it starts wars at all, when it wakes, how keen it is, how far it wants to outnumber the army it
//     would meet. A staff that is awake looks over its own frontier (`markOf`) and weighs the grudge it was dealt against
//     each neighbour, what his ground is worth beside its own, and how far its free army outnumbers the one it would meet.
//     Then it is like any other great choice: the army comes up, the player is warned if the frontier is his, and the blow
//     falls only if the odds on the frontier hold.
//   - `friend:X`, a friend's war: a member of an alliance goes to war beside a fellow member (`friendCalls`).
// No month, no country's name and no order of battle is read. A staff knows of its neighbour's army what its own side can
// see and reckon and no more (opening.ts, readOn), the same as in every other choice it makes. No dice are thrown but the
// war's deal and the monthly throw every great choice has, so a war with the switch off goes on to the letter.
//
// Like a street where nobody has read the old newspapers: who quarrels with whom is up to the neighbours who live there.

import ownData from '../../data/campaign/ownwars.json';
import type { Game, Region } from './types';
import { allied, atWar, bloc, fieldArmy, sameSide, theName } from './game';
import { dealtClaims, firstHome, mapStrength, noScript } from './noscript';
import { friendNeed, readOn, shieldOf, tasteOf } from './opening';
import { monthly, type Op, type Temper } from './staff';

type Span = [number, number];
export const OWN = ownData as unknown as {
  leave: string[];
  will: { content: number; wakes: Span; early: number; keen: Span; bar: Span; prep: number };
  mark: { grudge: number; claim: number; prize: number; odds: number; vp: number; fac: number; oil: number; least: number; friends: number; held: number; behind: number; pass: number; rest: number; idle: number; restless: number; alone: number };
  sea: { seas: number; colony: number; lift: number; least: number; bar: number; pull: number; prep: number };
  arms: { ahead: number; more: number; match: number };
  march: { odds: number; push: number };
  friend: { chance: number; least: number; attacked: number; need: number; push: number };
  nerve: { attackAt: Span; persist: Span; minOdds: Span };
};

/** The ids of the two kinds of great choice made here. The first is an opening op too (opening.ts isOpeningOp), told and called off by the same lines. */
export const OWN_OP = 'opening:own:';
export const FRIEND_OP = 'friend:';

const between = (r: Span, x: number): number => r[0] + (r[1] - r[0]) * x;
const deal = (g: Game, nat: string, k: string): number => monthly(g, nat, 'ownwars', k);
/** True where this country's staff chooses its own wars: the switch, no player, and none whose choices the Pacific's rules make. */
export const choosesOwn = (g: Game, nat: string): boolean => noScript(g) && nat !== g.human && !OWN.leave.includes(nat);

/** What a country is dealt for this war: see ownwars.json, 'will'. */
export interface Will { content: boolean; wakes: number; keen: number; bar: number; prep: number }
export function willOf(g: Game, nat: string): Will {
  const W = OWN.will;
  return {
    content: deal(g, nat, 'content') < W.content,
    wakes: Math.round(between(W.wakes, deal(g, nat, 'wakes') ** W.early)),
    keen: between(W.keen, deal(g, nat, 'keen')),
    bar: between(W.bar, deal(g, nat, 'bar')),
    prep: 1 + Math.min(W.prep - 1, Math.floor(deal(g, nat, 'prep') * W.prep)),
  };
}

/** A staff's nerve for this war, in place of the national characters of open.json. Null where those stand. */
export function nerveDealt(g: Game, nat: string): Temper | null {
  if (!noScript(g)) return null;
  const N = OWN.nerve;
  return { attackAt: between(N.attackAt, deal(g, nat, 'attackAt')), persist: between(N.persist, deal(g, nat, 'persist')), minOdds: between(N.minOdds, deal(g, nat, 'minOdds')) };
}

/** True where a province this country holds touches one the other holds. */
export function facing(g: Game, nat: string, x: string): boolean {
  for (const r of g.regions) if (r.ctrl === nat) for (const j of r.nb) if (g.regions[j].ctrl === x) return true;
  return false;
}
/** The same from ground that is no colony: the frontier an army can march over without crossing the world first. */
export function bordering(g: Game, nat: string, x: string): boolean {
  for (const r of g.regions) if (r.ctrl === nat && !r.overseas) for (const j of r.nb) if (g.regions[j].ctrl === x) return true;
  return false;
}
/** Whoever holds ground next to a country's own, in the order of the map. */
function neighbours(g: Game, nat: string): string[] {
  const out = new Set<string>();
  for (const r of g.regions) if (r.ctrl === nat) for (const j of r.nb) { const z = g.regions[j].ctrl; if (z && z !== nat) out.add(z); }
  return [...out];
}
const WATERS = new WeakMap<Region[], Map<string, Set<number>>>();
/** The seas within so many of a country's own coast, by the first day's map. */
function watersOf(g: Game, nat: string): Set<number> {
  const kept = WATERS.get(g.regions) ?? WATERS.set(g.regions, new Map()).get(g.regions)!, had = kept.get(nat);
  if (had) return had;
  const seen = new Set<number>();
  for (const r of g.regions) if (firstHome(r) === nat) for (const z of r.seas) seen.add(z);
  let edge = [...seen];
  for (let k = 1; k < OWN.sea.seas; k++) {
    const next: number[] = [];
    for (const z of edge) for (const j of g.seas[z].adj) if (!seen.has(j)) { seen.add(j); next.push(j); }
    edge = next;
  }
  kept.set(nat, seen);
  return seen;
}
/** The harbours a country could send an army to by sea, of anyone it cannot march on: none without the shipping, or an army worth sending. */
export function shoresOf(g: Game, nat: string): Map<string, Region[]> {
  const n = g.nations[nat], S = OWN.sea, out = new Map<string, Region[]>();
  if (!(n?.sealift >= S.lift) || fieldArmy(g, nat) < S.least) return out;
  const near = watersOf(g, nat);
  for (const r of g.regions) if (r.port && r.ctrl && r.ctrl !== nat && r.seas.some((z) => near.has(z))) (out.get(r.ctrl) ?? out.set(r.ctrl, []).get(r.ctrl)!).push(r);
  for (const x of [...out.keys()]) if (bordering(g, nat, x)) out.delete(x);
  return out;
}
/** True where a staff could come at this country by sea alone. */
export const acrossSea = (g: Game, nat: string, x: string): boolean => shoresOf(g, nat).has(x);
/**
 * Where a staff could come at another country: null for his own soil, over the frontier; the places to begin with where
 * that is his colonies alone, or harbours across the sea; undefined where it cannot come at him at all.
 */
function wayTo(g: Game, nat: string, x: string): Region[] | null | undefined {
  const line = new Set<Region>();
  for (const r of g.regions) if (r.ctrl === nat && !r.overseas) for (const j of r.nb) { const q = g.regions[j]; if (q.ctrl !== x) continue; if (!q.overseas) return null; line.add(q); }
  return line.size ? [...line] : shoresOf(g, nat).get(x);
}
/** True where the two countries' own soil meets: no colony on either side of the line. */
export const homeFrontier = (g: Game, nat: string, x: string): boolean => bordering(g, nat, x) && wayTo(g, nat, x) === null;
/** True for a country big enough, by what it holds on the map, to go for the other at all, however busy that one is: Uruguay is no match for Brazil at war with Colombia. */
export const bigEnough = (g: Game, nat: string, x: string): boolean => mapStrength(g, nat) >= OWN.mark.alone * mapStrength(g, x);
/** The ground a war for those places would be for: they and what lies next to them. */
function overThere(g: Game, x: string, places: Region[]): Region[] {
  const out = new Set<Region>(places);
  for (const r of places) for (const j of r.nb) if (g.regions[j].ctrl === x) out.add(g.regions[j]);
  return [...out];
}
/** What a country's own part of the world is worth to whoever holds it: its towns, its factories and its oil, colonies left out. */
const worthOf = (g: Game, x: string): number => worthIn(g.regions.filter((r) => r.ctrl === x && !r.overseas));
const worthIn = (ground: Region[]): number => ground.reduce((s, r) => s + OWN.mark.vp * r.vp + OWN.mark.fac * r.fac + (r.oil ? OWN.mark.oil : 0), 0);

/** How many times the army it would meet a staff's own free army counts, as it reads the two. `there`: the share of the other's army it would find in its way. */
export function numbersOn(g: Game, nat: string, x: string, there = 1): number {
  // (What stands on its frontiers in the wars it has already is spoken for.)
  let mine = fieldArmy(g, nat);
  for (const e of g.nations[nat].atWar) if (g.nations[e]?.alive) mine -= readOn(g, nat, e).here;
  const his = readOn(g, nat, x);
  let meet = his.army * (1 - his.tied) * there;
  for (const y of Object.keys(g.nations)) {
    const Y = g.nations[y];
    if (y === x || y === nat || !Y.alive || Y.dormant || !allied(g, x, y) || atWar(g, nat, y)) continue;
    const r = readOn(g, nat, y);
    meet += r.army * (1 - r.tied) * (facing(g, nat, y) ? 1 : OWN.mark.friends);
  }
  return mine <= 0 ? 0 : mine / Math.max(0.5, meet);
}

/** Whether a country could be marked at all: the gates that cost nothing. */
function open(g: Game, nat: string, x: string): boolean {
  const n = g.nations[nat], X = g.nations[x];
  return !!n?.alive && !n.dormant && !n.league && !!X?.alive && !X.dormant && x !== nat && !allied(g, nat, x) && !atWar(g, nat, x);
}

/** The share of a country's army a war for these places would find in its way: the whole on its own soil, part of it where all that lies in reach is colonies. */
const inWay = (places: Region[] | null): number => (!places || places.some((r) => !r.overseas) ? 1 : OWN.sea.colony);

/**
 * The neighbour a staff has its eye on this month, or null: the best mark by grudge, prize and numbers, if any is good
 * enough. Passed over are a neighbour beyond a colony's frontier alone, one the staff found too strong on the ground
 * not long ago (`passOver`), the one who keeps a dangerous neighbour busy (opening.ts shieldOf), and any while a strong
 * one stands free to march behind the staff's back.
 */
export function markOf(g: Game, nat: string): string | null {
  const W = willOf(g, nat), M = OWN.mark, last = g.flags[`own:last:${nat}`];
  if (!choosesOwn(g, nat) || W.content || g.turn < W.wakes || (last !== undefined && g.turn - last < M.rest)) return null;
  const home = Math.max(1, worthOf(g, nat));
  // (An army that has stood idle for long settles for less.)
  const idle = Math.min(1, Math.max(0, g.turn - Math.max(W.wakes, last ?? 0)) / M.idle);
  let best: string | null = null, top = M.least * (1 - M.restless * idle);
  const look = (x: string, shores?: Region[]): void => {
    const passed = g.flags[`own:pass:${nat}:${x}`];
    if (!open(g, nat, x) || !bigEnough(g, nat, x) || (passed !== undefined && g.turn - passed < M.pass)) return;
    const places = shores ?? wayTo(g, nat, x);
    if (places === undefined) return;
    const k = numbersOn(g, nat, x, inWay(places));
    if (k < W.bar * (shores ? OWN.sea.bar : 1)) return;
    const prize = places ? worthIn(overThere(g, x, places)) : worthOf(g, x);
    const score = (M.grudge * grudgeOf(g, nat, x) + M.prize * Math.min(1, prize / home) + M.odds * Math.min(1, (k - 1) / 2)) * (shores ? OWN.sea.pull : 1);
    if (score > top && !shieldOf(g, nat, x) && !behind(g, nat, x)) { top = score; best = x; }
  };
  for (const x of neighbours(g, nat)) if (bordering(g, nat, x)) look(x);
  for (const [x, shores] of shoresOf(g, nat)) look(x, shores);
  return best;
}

/** What a country has against a neighbour, 0 to 1, by the war's deal; the one whose ground it claims (noscript.ts dealtClaims) has given it cause. */
export function grudgeOf(g: Game, nat: string, x: string): number {
  const k = deal(g, nat, `grudge:${x}`), c = OWN.mark.claim;
  return dealtClaims(g).some((a) => a.nat === nat && a.on === x) ? c + (1 - c) * k : k;
}

/**
 * How many times the army a country out of every enemy's reach keeps at home (noscript.ts `idleHome`) this staff wants.
 * Without this the great powers beyond Europe stood still at their first year's strength in every war, so that a hungry
 * Japan never grew into the numbers it asks before it marches, and a content America never answered a neighbour's arming.
 */
export function armsWanted(g: Game, nat: string): number {
  if (!choosesOwn(g, nat)) return 1;
  const W = willOf(g, nat), A = OWN.arms;
  if (!W.content && g.turn >= W.wakes - A.ahead) return A.more;
  const mine = fieldArmy(g, nat);
  for (const x of new Set([...neighbours(g, nat), ...shoresOf(g, nat).keys()])) if (g.nations[x]?.alive && !allied(g, nat, x) && mine < A.match * readOn(g, nat, x).here) return A.more;
  return 1;
}

/** Notes that a staff has looked its mark over on the ground and found the odds too long: it looks elsewhere for a while. */
export const passOver = (g: Game, nat: string, x: string): void => { g.flags[`own:pass:${nat}:${x}`] = g.turn; };

/** True where a staff goes for this neighbour on its own account; `keeping` while its army is already coming up for it. */
export function covets(g: Game, nat: string, x: string, keeping: boolean): boolean {
  if (!choosesOwn(g, nat) || !open(g, nat, x)) return false;
  if (!keeping) return markOf(g, nat) === x;
  const places = wayTo(g, nat, x);
  if (places === undefined) return false;
  return numbersOn(g, nat, x, inWay(places)) >= willOf(g, nat).bar * (bordering(g, nat, x) ? 1 : OWN.sea.bar) * OWN.mark.held && !shieldOf(g, nat, x) && !behind(g, nat, x);
}

/**
 * The neighbour a staff will not turn its back on, or null: one at war, no friend and no part of the war it would be
 * choosing, with as much of its army beside the staff's own ground as `behind` of the staff's free army. What counts is
 * the army that stands there: a colony's frontier with an empire whose army is an ocean away holds nobody back.
 * (opening.ts backOf, the caution of a chance at stops 3 to 5, weighs the whole army wherever it is.)
 */
export function behind(g: Game, nat: string, x: string): string | null {
  const mine = fieldArmy(g, nat);
  for (const z of neighbours(g, nat)) {
    const Z = g.nations[z];
    if (z === x || !Z?.alive || Z.dormant || allied(g, nat, z) || allied(g, x, z) || atWar(g, nat, z) || !Z.atWar.some((e) => g.nations[e]?.alive)) continue;
    if (readOn(g, nat, z).here >= OWN.mark.behind * mine) return z;
  }
  return null;
}

/** The friend whose war with a country a staff would join, or null: a fellow member of its alliance, against a country it can come at. */
export function friendCalls(g: Game, nat: string, x: string): string | null {
  if (!choosesOwn(g, nat) || !open(g, nat, x)) return null;
  const n = g.nations[nat], X = g.nations[x];
  if (!bloc(n)) return null;
  let best: string | null = null, need = -1;
  for (const f of X.atWar) {
    if (f === nat || !g.nations[f]?.alive || !sameSide(g, nat, f)) continue;
    const k = (g.flags[`war:${x}:${f}`] ? 1 : 0) + friendNeed(g, f);
    if (k > need) { need = k; best = f; }
  }
  if (best === null) return null;
  if (facing(g, nat, x)) return best;
  // Across the sea only against the friend's chief enemy, the one with the greatest army: nobody crosses an ocean to fight the least of them.
  if (!(n.sealift > 0) || fieldArmy(g, nat) < OWN.friend.least || !g.regions.some((r) => r.ctrl === x && r.port && !r.overseas)) return null;
  const his = readOn(g, nat, x).army;
  return g.nations[best].atWar.every((e) => e === x || !g.nations[e]?.alive || sameSide(g, nat, e) || readOn(g, nat, e).army <= his) ? best : null;
}
/** The monthly chance that a staff joins that friend's war. */
function friendChance(g: Game, nat: string, x: string): number {
  const f = friendCalls(g, nat, x), F = OWN.friend;
  return f ? Math.min(1, F.chance * tasteOf(g, nat).loyalty * (g.flags[`war:${x}:${f}`] ? F.attacked : 1) * (1 + F.need * friendNeed(g, f))) : 0;
}

/**
 * The great choices a staff makes on its own account, one of each kind against every other country in the order the
 * countries are kept, so that a choice keeps its place in the staff's list from month to month. staff.ts reads them
 * after history's and the chances (`opsOf`); their conditions 'own:X' and 'friend:X' are the two readings above.
 */
export function ownOps(g: Game, nat: string): Op[] {
  if (!choosesOwn(g, nat) || !g.nations[nat]) return [];
  const W = willOf(g, nat), out: Op[] = [];
  const others = Object.keys(g.nations).filter((x) => x !== nat);
  for (const x of others) {
    const f = friendCalls(g, nat, x);
    out.push({ id: `${FRIEND_OP}${x}`, name: `beside its friends against ${g.nations[x].name}`, side: true, declare: [x], chief: x, if: [`friend:${x}`], chance: friendChance(g, nat, x), push: OWN.friend.push,
      ...(f ? { news: `It stands by ${theName(g.nations[f])}${g.flags[`war:${x}:${f}`] ? ', which was attacked' : ''}.` } : {}) });
  }
  // (Across the sea there is no frontier to weigh: the ships gather, war is declared, and the staff looks for its beach as in any war.)
  const over = shoresOf(g, nat);
  for (const x of others) out.push({ id: `${OWN_OP}${x}`, name: `its own war with ${g.nations[x].name}`, declare: [x], chief: x, if: [`own:${x}`, 'quiet'], ...(over.has(x) ? { sea: true, prep: OWN.sea.prep } : { ratio: OWN.march.odds, prep: W.prep }), chance: W.content ? 0 : W.keen, push: OWN.march.push });
  return out;
}

/** True for a neighbour marked on the staff's own account. */
export const isOwnOp = (op: { id: string } | null | undefined): boolean => !!op && op.id.startsWith(OWN_OP);

/** What a staff wants of a country, in words: his oil, his factories, or the ground on the frontier. */
export function wants(g: Game, nat: string, x: string): string {
  const places = wayTo(g, nat, x);
  const his = places ? overThere(g, x, places) : g.regions.filter((r) => r.ctrl === x && !r.overseas);
  const oil = his.find((r) => r.oil);
  if (oil) return `the oil of ${oil.name}`;
  const works = his.reduce<typeof his[number] | null>((b, r) => (r.fac > (b?.fac ?? 1) ? r : b), null);
  if (works) return `the factories of ${works.name}`;
  const edge = his.filter((r) => r.nb.some((j) => g.regions[j].ctrl === nat)).sort((a, b) => b.vp - a.vp || a.id - b.id)[0] ?? his[0];
  return edge?.name ?? 'the ground on its frontier';
}
