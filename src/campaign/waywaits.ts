// A landing that keeps his corps waiting (release 2, behind g.flags.wayover; the second night of whole campaigns, 26 December
// 2026). Britain named the crossing from Kent to Bremen as its plan in December 1939. It could never sail: German fighters
// over the beach, or too few men against those who held it. Five corps stood in Kent for eighteen months while France fell and
// the corps in Languedoc and the Congo asked for help, and the list said the same line every month.
//
//   freedFrom   where the corps on the quay would go today if the plan were dropped: the places MOVE THE ARMY would send them
//               to, by road and by sea (reserves.ts, seareserves.ts). Null while the landing can sail, and where nobody wants them.
//   sendFreed   the one press: the plan is dropped and they are ordered there.
//
// It weighs nothing itself: it asks the page's own plan with the crossing taken back for the moment of asking.
import { fights } from './game';
import { whatIf } from './look';
import { liftLeft, plannedCrossing } from './navy';
import { planReserves, sendReserves, type ReserveGoal, type ReservePlan } from './reserves';
import { planSea, sendSea, type SeaGoal, type SeaReserves } from './seareserves';
import type { Corps, Game } from './types';
import { dropWay, standing, type WayOver } from './wayover';
import { WAYOVER, wayOverOn } from './wayoverrule';

export interface Freed {
  /** The places by road, and those by ship, each with the corps of the quay that would go there. */
  land: ReserveGoal[]; sea: SeaGoal[];
  n: number;
}

/** Whether the landing cannot sail as things stand: the sky or the sea bars it, or his staff would not make it. */
export const landingStuck = (w: WayOver): boolean => w.planned && (!!w.barred || !w.fair);

const kept = new WeakMap<Game, { key: string; freed: Freed | null }>();

/** Asks with the crossing taken back; the plan stands again before anybody else reads the war. */
function undropped<T>(g: Game, me: string, f: () => T): T {
  const aim = `st:aim:${me}`, quay = `st:quay:${me}`, was = [g.flags[aim], g.flags[quay]] as const;
  return whatIf(() => {
    delete g.flags[aim]; delete g.flags[quay];
    try { return f(); } finally { [g.flags[aim], g.flags[quay]] = was; }
  });
}

const take = <G extends { send: { c: Corps }[] }>(goals: readonly G[], quay: ReadonlySet<Corps>): G[] =>
  goals.map((x) => ({ ...x, send: x.send.filter((s) => quay.has(s.c)) })).filter((x) => x.send.length > 0);

/**
 * The page's own plans with those corps free, cut down to them. Over the sea only a front where his own army fights
 * counts: an ally's is no reason to give up a landing (the same night, America in October 1942: five corps in the Highlands
 * wanted only the ships to carry them at once, and four of them were to go to Pskov and Kalinin, beside the row
 * OBJECTIVE: AN ARMY ASHORE). A harbour to gather at is no place to fight.
 */
function plans(g: Game, quay: ReadonlySet<Corps>): { land: ReservePlan | null; sea: SeaReserves | null } {
  const land = planReserves(g), sea = planSea(g, land), own = take((sea?.goals ?? []).filter((x) => x.own && !x.gather), quay);
  return { land: land && !land.now.eve ? { ...land, goals: take(land.goals, quay), close: [], border: [] } : null, sea: sea ? { ...sea, goals: own } : null };
}

/** Where the corps that wait on the quay are wanted now; null for a landing that can sail, or with nobody to want them. */
export function freedFrom(g: Game, w: WayOver): Freed | null {
  const me = g.human;
  if (!me || !wayOverOn(g) || !landingStuck(w) || !plannedCrossing(g, me)) return null;
  const quay = new Set(standing(g, w).there.filter(fights));
  if (quay.size < WAYOVER.spare) return null;
  const key = `${g.turn}|${w.quay}|${w.beach}|${liftLeft(g, me)}|${g.corps.filter((c) => !c.dead && c.nat === me).map((c) => `${c.id}.${c.reg}.${g.flags[`march:${c.id}`] ?? 0}`).join()}`, had = kept.get(g);
  if (had?.key === key) return had.freed;
  const p = undropped(g, me, () => plans(g, quay)), land = p.land?.goals ?? [], sea = p.sea?.goals ?? [];
  const n = [...land, ...sea].reduce((t, x) => t + x.send.length, 0), freed = n >= WAYOVER.spare ? { land, sea, n } : null;
  kept.set(g, { key, freed });
  return freed;
}

/** Drops the plan and orders them there: those who set out with the places they go to, and the first reason of any who could not. */
export function sendFreed(g: Game, w: WayOver): { ok: boolean; n: number; to: number[]; months: number; why: string } {
  const none = { ok: false, n: 0, to: [], months: 0, why: '' };
  if (!g.human || !freedFrom(g, w)) return none;
  const quay = new Set(standing(g, w).there.filter(fights));
  if (!dropWay(g).ok) return none;
  kept.delete(g);
  const p = plans(g, quay), went: { months: number }[] = [], to: number[] = [], stayed: { why: string }[] = [];
  const add = (did: { went: { months: number }[]; goals: { front: { region: number } }[]; stayed: { why: string }[] }): void => { went.push(...did.went); to.push(...did.goals.map((x) => x.front.region)); stayed.push(...did.stayed); };
  if (p.land?.goals.length) add(sendReserves(g, p.land));
  for (const x of p.sea?.goals ?? []) add(sendSea(g, p.sea!, x.front.region));
  return { ok: true, n: went.length, to, months: Math.max(0, ...went.map((x) => x.months)), why: stayed[0]?.why ?? '' };
}
