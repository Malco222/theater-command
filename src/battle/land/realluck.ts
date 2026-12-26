// Luck like real battles, the field's side (release 2; Brian, 22 December 2026; the land playtest's ODDS-6 to ODDS-8).
// Every number is in data/campaign/realluck.json with its reason. Nothing here is read unless the ticket carries
// reckoning.spread.real, which only the campaign's switch lays (src/campaign/realluck.ts). Imports nothing of the
// campaign's code, so the field's own bundle (land-rules.js) stays free of it.
//
// The fight itself is as it always was. The odds wear the two armies at the rates the field gives ('exchange', measured
// on it), and each quits at a point of its own, drawn for the battle: the attack wins where the defence reaches its point
// first. The two middles stand apart by just what makes that happen as often as the card said.
import data from '../../../data/campaign/realluck.json';
import type { ForceTicket, Reckoning, Side } from '../core/types';

export interface RealLuckData {
  sigma: number;
  hold: [number, number];
  middle: { level: number; attack: number; held: [number, number]; chance: [number, number] };
  exchange: { even: number; odds: number; ground: Record<string, number>; size: { from: number; by: number }; numbers: number; dug: number; mired: number };
  staff: { noise: number; seen: number };
  town: { dice: [number, number] };
  bill: { fought: Record<Side, number> };
}
export const REALLUCK = data as unknown as RealLuckData;

const held = (x: number, [lo, hi]: readonly [number, number]): number => Math.min(hi, Math.max(lo, x));

/** The normal quantile (Acklam), as the field spread's bench drew it (fs/final/benchq.ts zOf), coefficients verbatim. */
export function zOf(p: number): number {
  const a = [-39.69683028665376, 220.9460984245205, -275.9285104469687, 138.357751867269, -30.66479806614716, 2.506628277459239];
  const b = [-54.47609879822406, 161.5858368580409, -155.6989798598866, 66.80131188771972, -13.28068155288572];
  const c = [-0.007784894002430293, -0.3223964580411365, -2.400758277161838, -2.549732539343734, 4.374664141464968, 2.938163982698783];
  const d = [0.007784695709041462, 0.3224671290700398, 2.445134137142996, 3.754408661907416];
  const pl = 0.02425;
  if (p < pl) { const q = Math.sqrt(-2 * Math.log(p)); return (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) / ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1); }
  if (p > 1 - pl) { const q = Math.sqrt(-2 * Math.log(1 - p)); return -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) / ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1); }
  const q = p - 0.5, r = q * q;
  return (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q / (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1);
}
/** The normal distribution's own share under z (Abramowitz and Stegun 26.2.17). */
export function shareUnder(z: number): number {
  const t = 1 / (1 + 0.2316419 * Math.abs(z)), d = 0.3989422804014327 * Math.exp((-z * z) / 2);
  const q = d * t * (0.31938153 + t * (-0.356563782 + t * (1.781477937 + t * (-1.821255978 + t * 1.330274429))));
  return z >= 0 ? 1 - q : q;
}

/** The card's chance that the attack carries the ground at these odds: the day's luck at 1.2 or better (chanceOn in game.ts). */
export const cardChance = (odds: number, dice: readonly [number, number]): number => held((dice[1] - 1.2 / Math.max(1e-6, odds)) / (dice[1] - dice[0]), [0, 1]);

/** What bears on how two armies wear each other and the card's odds don't say. */
export interface Meeting {
  terrain: string;
  /** Divisions a side, the two sides' mean. */
  size: number;
  /** The attack's divisions over the defence's. */
  numbers: number;
  /** The share of the defence that is dug in, and of the attack that is tanks, by divisions. */
  dug: number;
  tanks: number;
}
/** A battle's meeting from its ticket. */
export function meetingOf(t: { place: { terrain: string }; att: { forces: readonly ForceTicket[] }; def: { forces: readonly ForceTicket[] } }): Meeting {
  const divs = (F: readonly ForceTicket[], of: (f: ForceTicket) => boolean = () => true): number => F.reduce((a, f) => a + (of(f) ? Math.max(0.1, f.divs) : 0), 0);
  const a = Math.max(0.1, divs(t.att.forces)), d = Math.max(0.1, divs(t.def.forces));
  return { terrain: t.place.terrain, size: (a + d) / 2, numbers: a / d, dug: divs(t.def.forces, (f) => f.dug === true) / d, tanks: divs(t.att.forces, (f) => f.kind === 'arm') / a };
}
/**
 * The logarithm of how much faster the attack is worn than the defence on the field, at these odds in this meeting. Of a
 * battle only guessed at, the ground alone (a string): the usual meeting there, so a bar shown gives nothing away.
 */
export function exchangeAt(odds: number, at: Meeting | string): number {
  const X = REALLUCK.exchange, usual = X.even - X.odds * Math.log(held(odds, [0.1, 8])), ground = (t: string): number => X.ground[t] ?? 0;
  if (typeof at === 'string') return usual + ground(at);
  return usual + ground(at.terrain) + X.size.by * Math.log(held(at.size, [0.5, 24]) / X.size.from) + X.numbers * Math.log(held(at.numbers, [0.125, 8])) + X.dug * at.dug + (at.terrain === 'marsh' ? X.mired * at.tanks : 0);
}

/** The middles the two breaking points are drawn about: as far apart as makes the field win as often as the card says. */
export function middles(odds: number, dice: readonly [number, number], at: Meeting | string): Record<Side, number> {
  const M = REALLUCK.middle, apart = REALLUCK.sigma * Math.SQRT2 * zOf(held(cardChance(odds, dice), M.chance)) + exchangeAt(odds, at);
  return { att: held(M.level * Math.exp(M.attack * apart), M.held), def: held(M.level * Math.exp((M.attack - 1) * apart), M.held) };
}
/** An army's breaking point from its share of the battle's draw (0..1), about its middle. */
export const pointAt = (u: number, middle: number): number => held(middle * Math.exp(REALLUCK.sigma * zOf(held(u, [1e-9, 1 - 1e-9]))), REALLUCK.hold);

/** One side as the staff find it in the middle of a fight: worn, running (as a share of what breaks it), its middle, and its true breaking point where the asker may know it. */
export interface Standing { worn: number; running: number; middle: number; point?: number }

/** What an army has left before it quits, against its breaking point. */
const leftOf = (s: Standing, point: number): number => Math.max(0.002, point * (1 - Math.min(1, Math.max(s.running, s.worn / point))));

/** The logarithm of the attack's wear against the defence's: the card's at first, the fight's own as it goes on. */
function wearing(att: Standing, def: Standing, before: number): number {
  const k = Math.min(1, (att.worn / att.middle + def.worn / def.middle) / 2 / REALLUCK.staff.seen);
  return (1 - k) * before + k * Math.log((att.worn + 0.005) / (def.worn + 0.005));
}

/**
 * Who quits first from here, were the battle handed to the staff: under 0, the defence. 'before' is what the card's odds
 * gave (exchangeAt), 'noise' the rest of the day's own share of luck.
 */
export const outlast = (att: Standing & { point: number }, def: Standing & { point: number }, before: number, noise = 0): number =>
  Math.log(leftOf(def, def.point)) - Math.log(leftOf(att, att.point)) + wearing(att, def, before) + REALLUCK.staff.noise * noise;

/**
 * The staff's chance that the attack carries the ground from here, as the asker can know it: a breaking point he may not
 * know (the enemy's, always) is every point it can still be, since the army has not quit yet.
 */
export function chanceFrom(att: Standing, def: Standing, before: number): number {
  const points = (s: Standing): number[] => {
    if (s.point !== undefined) return [s.point];
    const from = held(shareUnder(Math.log(Math.max(1e-6, s.worn) / s.middle) / REALLUCK.sigma), [0, 0.995]), n = 24;
    return Array.from({ length: n }, (_, i) => pointAt(from + ((1 - from) * (i + 0.5)) / n, s.middle));
  };
  const A = points(att), D = points(def);
  let p = 0;
  for (const a of A) for (const d of D) p += shareUnder(-outlast({ ...att, point: a }, { ...def, point: d }, before) / REALLUCK.staff.noise);
  return p / (A.length * D.length);
}

/** Where the staff's verdict falls on the campaign's scale: a throw of the day's luck like the one the card would have made, on the winner's side of the line. */
export function verdictR(k: Pick<Reckoning, 'odds' | 'dice'>, win: boolean, roll: number): number {
  const bar = 1 - cardChance(k.odds, k.dice), at = win ? bar + (1 - bar) * roll : bar * roll;
  const R = k.odds * (k.dice[0] + (k.dice[1] - k.dice[0]) * at);
  return win ? Math.max(1.2, R) : Math.min(1.19, R);
}
