// An enemy army that has just come up beside his (release 2; the small countries' playtest of 25 December 2026, find 18).
//
// Greece, August 1941: eleven German divisions stood new at Macedonia, beside Salonika's seven, and the chief's list said
// "NEXT AIM: TAKE TIRANA" and "NOTHING IS ON ORDER". A month later Salonika, Thrace and Thessaly were gone. The home
// alarms begin when the enemy stands on his ground, or can come to his capital (danger.ts); a run of quiet months stops
// for enemy troops where none stood, and the list of a month he plays himself said nothing. So:
//   enemyBeside   as he hands a month over: how much of the enemy he can see beside his ground, and where;
//   noteArrivals  as the next one opens: where an army's weight more stands there than did;
//   arrivals      the provinces where so much more has come up that it now outweighs his side there, the dearest first.
// It is told in the month it happens and while it is true: once he has brought up enough, the row is gone. All of it is
// what his own side can see (his sightOf). The marks are flags, dated, in the player's own save; no computer country reads them.
import { threatTo } from './alarms';
import { allied, fights } from './game';
import { sightOf } from './intel';
import { besieged, fieldCtrl } from './siege';
import { humanUp, onEve } from './turn';
import type { Corps, Game, Region } from './types';

/** So many divisions more than a month ago make an army that has come up; fewer is a front's coming and going. */
export const ARRIVED_LEAST = 3;
/** ... and it is told only where all he sees there weighs this much against what his side has in the place. */
export const ARRIVED_OVER = 1.25;

/** The mark of a province an army came up beside: the month it did, and where most of it came to. */
const CAME = 'came:';
const weigh = (cs: Corps[], who: (c: Corps) => boolean): number => cs.reduce((n, c) => (!c.dead && who(c) ? n + c.divs * c.str : n), 0);

/** The enemy he can see beside his ground, by the province it stands in, in divisions at full strength. Nothing is written. */
export function enemyBeside(g: Game, seen?: Uint8Array): Map<number, number> {
  const out = new Map<number, number>(), me = g.human;
  if (!me || !g.nations[me]?.alive || !g.nations[me].atWar.length) return out;
  const foe = threatTo(g, me), sight = seen ?? sightOf(g, me);
  for (const r of g.regions) {
    if (!sight[r.id] || !r.nb.some((j) => g.regions[j].ctrl === me)) continue;
    const w = weigh(r.units, foe);
    if (w > 0) out.set(r.id, w);
  }
  return out;
}

/** What his side has in a province to hold it with: its fighting corps and its fort troops, in the field and in the town. */
const holders = (g: Game, nat: string, r: Region): number => weigh([...r.units, ...(r.garr ?? [])], (c) => allied(g, nat, c.nat) && (fights(c) || c.kind === 'fort'));

/** As his month opens: the provinces of his beside which an army's weight of the enemy has come up since he handed the last one over (`before`, enemyBeside of then; `held`, his ground of then). */
export function noteArrivals(g: Game, before: Map<number, number>, held: Set<number>): void {
  for (const k of Object.keys(g.flags)) if (k.startsWith(CAME)) delete g.flags[k];
  const now = enemyBeside(g), more = (j: number): number => (now.get(j) ?? 0) - (before.get(j) ?? 0);
  if (!now.size) return;
  for (const id of held) {
    const r = g.regions[id];
    if (r.ctrl !== g.human || r.nb.reduce((n, j) => n + more(j), 0) < ARRIVED_LEAST) continue;
    g.flags[CAME + id] = g.turn * 100000 + r.nb.reduce((a, j) => (more(j) > more(a) ? j : a), r.nb[0]);
  }
}

/** A province of his beside which an enemy army came up this month that his side there is no match for. */
export interface Arrival {
  region: number;
  /** Where most of it came to, and whose that is. */
  from: number;
  by: string;
  /** All he can see beside the place, and what his side has in it, in divisions at full strength. */
  weight: number;
  held: number;
}

/** The arrivals of this month, the capital first, then by what the place is worth. */
export function arrivals(g: Game, seen?: Uint8Array): Arrival[] {
  const me = g.human;
  if (!me || !humanUp(g) || onEve(g)) return [];
  const out: Arrival[] = [];
  let now: Map<number, number> | null = null;
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith(CAME) || Math.floor(g.flags[k] / 100000) !== g.turn) continue;
    const r = g.regions[Number(k.slice(CAME.length))];
    if (!r || fieldCtrl(g, r) !== me || besieged(g, r)) continue;
    now ??= enemyBeside(g, seen);
    const from = g.flags[k] % 100000, foe = threatTo(g, me), there = g.regions[from]?.units.filter((c) => !c.dead && foe(c)).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id) ?? [];
    const weight = r.nb.reduce((n, j) => n + (now!.get(j) ?? 0), 0), held = holders(g, me, r);
    if (now.has(from) && there.length && weight >= ARRIVED_LEAST && weight >= held * ARRIVED_OVER) out.push({ region: r.id, from, by: there[0].nat, weight, held });
  }
  const cap = g.nations[me].capital, at = (x: Arrival): Region => g.regions[x.region];
  return out.sort((a, b) => Number(b.region === cap) - Number(a.region === cap) || Number(at(b).cap) - Number(at(a).cap) || at(b).vp - at(a).vp || at(b).fac - at(a).fac || b.weight / (b.held + 1) - a.weight / (a.held + 1) || a.region - b.region);
}
