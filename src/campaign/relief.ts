// Fresh corps for tired ones (release 2; the late wars' third round, 26 December 2026).
//
// The Soviet Union by hand stood still from July 1943 to April 1946, 240 to 254 provinces, and lost its long campaign.
// Its front was six provinces wide and full: corps at a quarter to a half of their strength filled every place, and no
// more could stand there (game.ts fits). Behind them waited 57 corps the page had no place for, 27 of them at full
// strength in the towns of the Urals and Siberia where they had formed in 1941 and 1942. They never left them in four
// years. A computer staff rests its worn corps (ai.ts relieve); the player had no such order.
//
// So a corps under half its strength at a full front changes places with a fresh one that waits behind it: both march
// this month, the tired one first, to the place the other leaves or to another just behind the front, where it takes its
// drafts. No more than half of the corps at one place change in a month, so that it is never held by newcomers alone. And
// where too few fresh ones stand within a march of it, those that wait farther back set off, one for each tired corps
// that finds nobody.
//
// It is the player's own, read and ordered like BRING THE RESERVES UP (reserves.ts): nothing here moves a corps he has
// told to hold, one with an order of any kind, or one of another country.

import { km } from './air';
import { allied, fights, hostileUnits, roomForAll } from './game';
import { farGround, marchMonths, marchOf, orderMarch } from './marches';
import { RESERVE_WORN, freeToGo, planReserves, type ReservePlan } from './reserves';
import { holdsLine } from './round';
import type { Corps, Game } from './types';

/** A corps with this share of its men and arms or more is fresh. */
export const RELIEF_FRESH = 0.85;
/** The fresh one must bring so many times what the tired one still has. */
export const RELIEF_GAIN = 1.4;
/** Farther off than this, as the crow flies, no corps comes in a month. */
const MONTH_KM = 1200;

/** One change: the tired corps and where it goes, the fresh one and the place at the front it takes over. */
export interface Relief { tired: Corps; back: number; fresh: Corps; front: number }
/** A fresh corps that sets off for the ground behind the front, and the months its road takes. */
export interface Coming { c: Corps; to: number; months: number }
export interface ReliefPlan {
  swaps: Relief[];
  coming: Coming[];
  /** Tired corps at the front with nobody to change with this month. */
  wait: number;
  /** Fresh ones already on the road to the front. */
  road: number;
}

const weighs = (c: Corps): number => c.divs * c.str;
const fresh = (c: Corps): boolean => fights(c) && c.str >= RELIEF_FRESH;
const NONE: ReliefPlan = { swaps: [], coming: [], wait: 0, road: 0 };

/** The last reckoning for a plan of the reserves, which is made anew when anything in it changes. Nobody writes into it. */
const kept = new WeakMap<ReservePlan, ReliefPlan>();
/** Who would change places with whom, as the armies stand now. Reads the game only. */
export function planRelief(g: Game, plan: ReservePlan | null = planReserves(g)): ReliefPlan {
  if (!g.human || !plan || plan.now.eve) return NONE;
  const had = kept.get(plan) ?? reliefNow(g, g.human, plan);
  kept.set(plan, had);
  return had;
}
function reliefNow(g: Game, me: string, plan: ReservePlan): ReliefPlan {
  // (Those the front has no place for. Whoever it has room for goes up without anybody coming back: that is the reserves' own press.)
  const sent = new Set(plan.goals.flatMap((x) => x.send.map((w) => w.c)));
  const pool = plan.now.waiting.filter((c) => c.nat === me && fresh(c) && !sent.has(c) && !plan.now.hearth?.corps.has(c));
  const tired = plan.now.fronts.filter((f) => f.war && f.weight > 0).flatMap((f) => {
    const there = f.held.filter((c) => c.nat === me && fights(c)), worn = there.filter((c) => c.str < RESERVE_WORN && c.ap > 0 && !c.hold && marchOf(g, c) < 0 && freeToGo(g, c) && !holdsLine(g, c));
    return worn.sort((a, b) => a.str - b.str || a.id - b.id).slice(0, Math.max(1, Math.floor(there.length / 2))).map((c) => ({ c, front: f.region, need: f.weight / Math.max(1, there.reduce((n, x) => n + weighs(x), 0)) }));
  }).sort((a, b) => b.need - a.need || a.c.str - b.c.str || a.c.id - b.c.id);
  if (!tired.length) return NONE;
  const line = new Set(plan.now.fronts.map((f) => f.region)), used = new Set<Corps>(), going = new Map<number, Corps[]>();
  const quiet = (id: number): boolean => { const r = g.regions[id]; return !line.has(id) && allied(g, me, r.ctrl) && !hostileUnits(g, r, me).length; };
  // (Speed: one search of the roads for all corps of a kind at a place, and none for those too far off to come this month.)
  const grounds = new Map<string, ReturnType<typeof farGround>>();
  const groundOf = (c: Corps): ReturnType<typeof farGround> => { const key = `${c.reg}|${c.kind}`, had = grounds.get(key) ?? farGround(g, c); grounds.set(key, had); return had; };
  const off = (c: Corps, id: number): number => km(g, c.reg, id);
  const near = (c: Corps, id: number): number => (off(c, id) > MONTH_KM ? Infinity : groundOf(c).get(id)?.cost ?? Infinity);
  const swaps: Relief[] = [], left: typeof tired = [];
  for (const t of tired) {
    const f = pool.filter((c) => !used.has(c) && c.ap > 0 && weighs(c) >= RELIEF_GAIN * weighs(t.c) && near(c, t.front) <= c.ap)
      .sort((a, b) => weighs(b) - weighs(a) || near(a, t.front) - near(b, t.front) || a.id - b.id)[0];
    // (The place it leaves, or another behind the front the tired one reaches this month.)
    const back = f ? [f.reg, ...plan.now.behind.map((b) => b.region)].find((id) => quiet(id) && near(t.c, id) <= t.c.ap && roomForAll(g, g.regions[id], [...(going.get(id) ?? []), t.c])) : undefined;
    if (!f || back === undefined) { left.push(t); continue; }
    used.add(f);
    going.set(back, [...(going.get(back) ?? []), t.c]);
    swaps.push({ tired: t.c, back, fresh: f, front: t.front });
  }
  // One fresh corps from farther back for each tired one that found nobody, beside those on the road and those behind the front.
  const road = g.corps.filter((c) => !c.dead && c.nat === me && fresh(c) && marchOf(g, c) >= 0).length;
  const closeUp = new Set(plan.close.flatMap((x) => x.send.map((w) => w.c))), by = new Set(plan.now.behind.map((b) => b.region));
  const ready = pool.filter((c) => !used.has(c) && (closeUp.has(c) || by.has(c.reg))).length;
  let want = left.length + swaps.length - road - ready;
  const coming: Coming[] = [];
  // (The roads of the nearest few are looked at, three for each one wanted.)
  const away = (c: Corps): number => Math.min(...[...by].map((id) => off(c, id)));
  const rest = want > 0 && by.size ? pool.filter((c) => !used.has(c) && !closeUp.has(c) && !by.has(c.reg)).map((c) => ({ c, km: away(c) })).sort((a, b) => a.km - b.km || a.c.id - b.c.id).slice(0, 3 * want).map((x) => x.c) : [];
  const far = rest.map((c) => {
    const ground = groundOf(c), to = [...by].filter((id) => quiet(id) && ground.has(id)).sort((a, b) => ground.get(a)!.cost - ground.get(b)!.cost || a - b)[0];
    return { c, to: to ?? -1, months: to === undefined ? Infinity : marchMonths(c, ground.get(to)!.cost) };
  }).filter((x) => x.to >= 0).sort((a, b) => a.months - b.months || a.c.id - b.c.id);
  for (const x of far) { if (want <= 0) break; coming.push(x); want--; }
  return { swaps, coming, wait: left.length, road };
}

/** Gives the orders of a plan: the tired corps leaves first, then the fresh one takes its place; a change whose first half fails is left out whole. */
export function orderRelief(g: Game, plan: ReliefPlan): { swaps: Relief[]; coming: Coming[] } {
  const swaps: Relief[] = [], coming: Coming[] = [];
  for (const x of plan.swaps) {
    if (orderMarch(g, x.tired, x.back, true).why) continue;
    if (!orderMarch(g, x.fresh, x.front, true).why) swaps.push(x);
  }
  for (const x of plan.coming) if (!orderMarch(g, x.c, x.to, true).why) coming.push(x);
  return { swaps, coming };
}

