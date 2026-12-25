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
//   seatGuard    how many divisions ought to stay there, or at any seat in exile, while a landing could come at all;
//   seatShort    whether fewer would, with some of them gone: the question of an attack's card (seat.ts seatLeftOpen).
// It writes nothing, throws no dice, and no computer country reads it. Only what his own side can see is counted.
import openData from '../../data/campaign/open.json';
import { COLLAPSE, allied, armySize, assess, atWar, exhausted, fights, homeLost, hostileUnits } from './game';
import { inExile, seatAfter, seatShare } from './exile';
import { sightOf } from './intel';
import { seaComers } from './leftempty';
import { marchOf } from './marches';
import { landingOpts } from './navy';
import { willLost } from './resources';
import { besieged, townHeld } from './siege';
import { STACK, type Corps, type Game, type Region } from './types';

const DESCENT = (openData as unknown as { descent?: { odds?: number; strength?: { wave?: number } } }).descent;
/** The odds from which a computer's staff goes ashore against a defended beach (open.json, 'descent'). */
export const LANDS_AT = DESCENT?.odds ?? 1.5;
/** The most corps that come ashore together. */
const WAVE = Math.min(STACK, DESCENT?.strength?.wave ?? 3);
/** Divisions that ought to stay at a seat in exile that an enemy's shipping can reach, whatever he can see in its harbours. */
export const SEAT_LEAST = 3;
/** How much more than the landing he can see today a guard is reckoned for: a month's reinforcements. */
const SEAT_MARGIN = 1.25;

const weight = (cs: readonly Corps[]): number => cs.reduce((s, c) => s + c.divs * c.str, 0);
/**
 * A corps under orders to march away from the place it stands in: it guards nothing there next month. (The same playtest,
 * find 23, November 1942: Batavia asked for three divisions and kept three, one of them on its way to Padang, and stood with two until February.)
 */
export const marchesOff = (g: Game, c: Corps): boolean => { const to = marchOf(g, c); return to >= 0 && to !== c.reg; };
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
  /** The troops of his side that stay in the place: corps, and their weight. */
  corps: number;
  own: number;
  /** The place could be taken next month: the odds are those a staff goes ashore at, or it stands all but empty. */
  open: boolean;
  /** With the seat lost the war is over for him ('sure'), or it is with a little more lost besides ('near'); null: the government would go on from another port. */
  last: 'sure' | 'near' | null;
}

/** The strongest landing that could come to the last seat of the player's government, or null: it is not the last, it is besieged already, or no enemy can reach it over the sea. */
export const seaThreat = (g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): SeaThreat | null => (seatIsLast(g, nat) ? landingAt(g, nat, seen) : null);

/** The same of any seat of his government in exile, its last or not. */
function landingAt(g: Game, nat: string, seen: Uint8Array): SeaThreat | null {
  if (nat !== g.human || !g.nations[nat]?.alive || g.nations[nat].capital < 0 || !inExile(g, nat)) return null;
  const seat = g.regions[g.nations[nat].capital], last = seatIsLast(g, nat);
  if (!allied(g, nat, seat.ctrl) || !seat.seas.length || besieged(g, seat)) return null;
  // (The Dutch fleet closed the Java Sea against every ship it had found in December 1942, and the landing came through it
  // all the same: with the war at stake no sea counts as shut.)
  const { ports, ships } = seaComers(g, nat, seat, seen, -1, false);
  const all = holding(g, nat, seat), mine = all.filter((c) => !marchesOff(g, c)), own = weight(mine), share = own > 0 ? weight(all) / own : 0;
  let best: SeaThreat | null = null;
  for (const p of ports) {
    const wave = p.troops.filter((c) => c.nat === p.nat).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id).slice(0, Math.min(WAVE, g.nations[p.nat].sealift));
    if (!wave.length) continue;
    // (Read against all who stand there today, and raised by the share of them that marches off this month.)
    const odds = share > 0 && hostileUnits(g, seat, p.nat).length ? assess(g, wave, seat, landingOpts(g, wave, seat)).odds * share : townHeld(g, seat) ? assess(g, wave, seat, { town: true }).odds : Infinity;
    if (!best || odds > best.odds) best = { nat: p.nat, at: p.at, wave, weight: weight(wave), odds, corps: mine.length, own, open: odds >= LANDS_AT || own < 1, last };
  }
  if (best) return best;
  const who = ports[0]?.nat ?? ships?.nat;
  return who && atWar(g, nat, who) ? { nat: who, at: -1, wave: [], weight: 0, odds: 0, corps: mine.length, own, open: own < 1, last } : null;
}

/**
 * How many divisions ought to stay at the seat of a government in exile when armies are sent away from it: 0 where no enemy
 * can reach it over the sea. SEAT_LEAST at any seat; at the last one enough that the landing he can see today, and a quarter
 * more, would have less than the odds a staff goes ashore at. (The same playtest, find 20: from August 1942 on Batavia was
 * stripped to half a division while other ports were left, and in October it was the last.)
 */
export function seatGuard(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): number {
  const t = landingAt(g, nat, seen);
  if (!t) return 0;
  return !t.last ? SEAT_LEAST : Math.max(SEAT_LEAST, Number.isFinite(t.odds) ? (t.own * t.odds * SEAT_MARGIN) / LANDS_AT : t.weight * SEAT_MARGIN);
}

/**
 * Too few of his side would stay at the seat of his government in exile to throw a landing back, once `gone` had left it: the landing, and which
 * of `ask` (those the staff may keep at home, all of `gone` unless told otherwise) have to stay, the strongest first. Null
 * where enough would stay, or the seat asks for no guard.
 */
export function seatShort(g: Game, nat: string, gone: readonly Corps[], seen: Uint8Array = sightOf(g, nat), ask: readonly Corps[] = gone): { sea: SeaThreat; stay: Corps[] } | null {
  const asked = seatGuard(g, nat, seen);
  if (!asked) return null;
  const going = new Set(gone);
  let left = weight(holding(g, nat, g.regions[g.nations[nat].capital]).filter((c) => !going.has(c) && !marchesOff(g, c)));
  if (left >= asked) return null;
  const stay: Corps[] = [];
  for (const c of [...ask].filter(fights).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id)) { if (left >= asked) break; stay.push(c); left += c.divs * c.str; }
  return { sea: landingAt(g, nat, seen)!, stay };
}
