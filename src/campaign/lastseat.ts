// The last seat of a government in exile, and a landing on it (release 2; the small countries' playtest of 25 December
// 2026, finds 15 and 16).
//
// The Netherlands led from Batavia, December 1942: one press of SEND 14 CORPS UP left one corps of the five in the city,
// the page said "Guards stay at your capital", and in January two Japanese corps landed there. With Batavia went more than
// half of the Indies, no other port could take the government, and the campaign was over without a warning: the reading of
// the country in danger (danger.ts) counts armies that come by road. The same war with those five corps left where they
// stood was never landed on.
//
// So, for the player's own country while it is led from its colonies, three things are read here:
//   seatIsLast   whether its seat is the last one: taken, no other port could take the government (exile.ts seatAfter),
//                and the loss of it passes what the country will bear;
//   seaThreat    the strongest landing the enemy could make on it next month with the troops he can see in the harbours
//                within a landing's range, and its odds against the troops that stand there, as the rules reckon a landing;
//   seatGuard    how many divisions ought to stay there while a landing could come at all.
// It writes nothing, throws no dice, and no computer country reads it. Only what his own side can see is counted.
import openData from '../../data/campaign/open.json';
import { COLLAPSE, allied, armySize, assess, atWar, exhausted, fights, homeLost, hostileUnits } from './game';
import { inExile, seatAfter, seatShare } from './exile';
import { sightOf } from './intel';
import { seaComers } from './leftempty';
import { landingOpts } from './navy';
import { willLost } from './resources';
import { besieged, townHeld } from './siege';
import { STACK, type Corps, type Game, type Region } from './types';

const DESCENT = (openData as unknown as { descent?: { odds?: number; strength?: { wave?: number } } }).descent;
/** The odds from which a computer's staff goes ashore against a defended beach (open.json, 'descent'). */
export const LANDS_AT = DESCENT?.odds ?? 1.5;
/** The most corps that come ashore together. */
const WAVE = Math.min(STACK, DESCENT?.strength?.wave ?? 3);
/** Divisions that ought to stay at a last seat an enemy's shipping can reach, whatever he can see in its harbours. */
export const SEAT_LEAST = 3;
/** How much more than the landing he can see today a guard is reckoned for: a month's reinforcements. */
const SEAT_MARGIN = 1.25;

const weight = (cs: readonly Corps[]): number => cs.reduce((s, c) => s + c.divs * c.str, 0);
/** His side's troops in the place, in the field and inside the town. */
const holding = (g: Game, nat: string, r: Region): Corps[] => [...r.units, ...(r.garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, nat) && (fights(u) || u.kind === 'fort'));

/** The share of his colonies a month's fighting may take besides the seat: near enough to the line, the seat is as good as the last. */
const SEAT_NEAR = 0.1;

/**
 * Whether the seat of the player's government in exile is its last: 'sure' where its loss alone ends the war, 'near' where
 * it does with a little more of the colonies lost that month (January 1943: Batavia fell, and Semarang beside it), null
 * where the government would go on from another port, or the country can bear the loss.
 */
export function seatIsLast(g: Game, nat: string): 'sure' | 'near' | null {
  const n = g.nations[nat];
  if (nat !== g.human || !n?.alive || n.capital < 0 || !inExile(g, nat)) return null;
  const seat = g.regions[n.capital];
  if (!allied(g, nat, seat.ctrl) || seatAfter(g, nat, SEAT_NEAR)) return null;
  const inside = g.corps.reduce((s, c) => (c.nat === nat && !c.dead && c.reg === seat.id ? s + c.divs * c.str : s), 0);
  const army = n.armyPeak > 0 ? Math.max(0, Math.min(1, (armySize(g, nat) - inside) / n.armyPeak)) : 1;
  const score = (more: number): number => COLLAPSE.capital + COLLAPSE.home * (homeLost(g, nat) + seatShare(g, nat) + more) + COLLAPSE.army * (1 - army) + exhausted(g, nat) + willLost(g, nat);
  if (score(SEAT_NEAR) < n.resilience) return null;
  return !seatAfter(g, nat) && score(0) >= n.resilience ? 'sure' : 'near';
}

/** A landing that could come to the last seat next month. */
export interface SeaThreat {
  /** Whose, and the harbour it would come from: -1 where he only knows that their ships, or a harbour he cannot see into, are within range. */
  nat: string;
  at: number;
  /** The corps that could come from there, the strongest first, and their weight in divisions. None where `at` is -1. */
  wave: Corps[];
  weight: number;
  /** Its odds against the troops in the place, as a landing is reckoned: 0 where nobody is seen, Infinity where nobody holds the place. */
  odds: number;
  /** The troops of his side in the place: corps, and their weight. */
  corps: number;
  own: number;
  /** The place could be taken next month: the odds are those a staff goes ashore at, or it stands all but empty. */
  open: boolean;
  /** With the seat lost the war is over for him; false: it is with a little more lost besides. */
  sure: boolean;
}

/** The strongest landing that could come to the last seat of the player's government, or null: it is not the last, it is besieged already, or no enemy can reach it over the sea. */
export function seaThreat(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): SeaThreat | null {
  const last = seatIsLast(g, nat);
  if (!last) return null;
  const seat = g.regions[g.nations[nat].capital];
  if (!seat.seas.length || besieged(g, seat)) return null;
  // (The Dutch fleet closed the Java Sea against every ship it had found in December 1942, and the landing came through it
  // all the same: with the war at stake no sea counts as shut.)
  const { ports, ships } = seaComers(g, nat, seat, seen, -1, false);
  const mine = holding(g, nat, seat), own = weight(mine);
  let best: SeaThreat | null = null;
  for (const p of ports) {
    const wave = p.troops.filter((c) => c.nat === p.nat).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id).slice(0, Math.min(WAVE, g.nations[p.nat].sealift));
    if (!wave.length) continue;
    const odds = hostileUnits(g, seat, p.nat).length ? assess(g, wave, seat, landingOpts(g, wave, seat)).odds : townHeld(g, seat) ? assess(g, wave, seat, { town: true }).odds : Infinity;
    if (!best || odds > best.odds) best = { nat: p.nat, at: p.at, wave, weight: weight(wave), odds, corps: mine.length, own, open: odds >= LANDS_AT || own < 1, sure: last === 'sure' };
  }
  if (best) return best;
  const who = ports[0]?.nat ?? ships?.nat;
  return who && atWar(g, nat, who) ? { nat: who, at: -1, wave: [], weight: 0, odds: 0, corps: mine.length, own, open: own < 1, sure: last === 'sure' } : null;
}

/**
 * How many divisions ought to stay at the seat when armies are sent away from it: 0 where it is not the last or nobody
 * can reach it. Enough that the landing he can see today, and a quarter more, would have less than the odds a staff goes
 * ashore at; and never fewer than SEAT_LEAST.
 */
export function seatGuard(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): number {
  const t = seaThreat(g, nat, seen);
  if (!t) return 0;
  return Math.max(SEAT_LEAST, Number.isFinite(t.odds) ? (t.own * t.odds * SEAT_MARGIN) / LANDS_AT : t.weight * SEAT_MARGIN);
}
