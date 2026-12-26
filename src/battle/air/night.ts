// A night raid flown by the player (release 2, ticket.ts MORE_KINDS 'night'; the owner, 25 December 2026, to the idea
// "Fly the night raid": your staff settles every night raid on paper; fly it, with the searchlights sweeping, colored
// target flares falling and the bombers black against the burning city).
//
// The design director kept the night off the field for want of choices worth giving (b384(c)): "night comes when night
// choices change the result through the rules". These are three, each booked in the campaign by laws it already has (the
// bombers lost, and how well the bombs that fell counted: FoughtAir.night, as the day's cloud is, FoughtAir.day):
//
// - the flares: bomb on the red as they lie, or go round once more for the green, which mostly lie nearer, at the price
//   of a full circle under the guns with the night fighters drawn in;
// - the corkscrew: shakes off a night fighter or a searchlight, and nobody can bomb while it lasts;
// - the height, which was there before: the higher, the fewer lights and guns reach, and the wider the bombs fall.
//
// The numbers and why: data/battle/air-night.json. A raid given no order bombs on the red and never corkscrews, and is
// the raid card's own night on average. The throws come from a stream of their own (fork 101 of the battle's seed), and
// nothing here exists for any other raid: without place.dark no line of sim.ts that asks for it does anything.

import data from '../../../data/battle/air-night.json';
import type { Rng } from '../../core/rng';
import { SKY, type Band } from './book';

export const NIGHT = data as unknown as {
  flares: { lead: number; next: number; red: number; green: number; fade: number; good: number; poor: number };
  round: { r: number; fighters: number };
  corkscrew: { for: number; rest: number; fighters: number; loose: number; speed: number; scatter: number; gather: number };
  height: { aim: [number, number, number] };
  lights: { every: number; half: number; hold: number; guns: number; cloud: number; gaps: number; band: [number, number, number]; least: number; level: number; heavy: number; most: number };
};

/** What the ticket tells of the night over the target: the searchlights round it, and the moon (0 none, 1 full; shown, never counted). */
export interface DarkPlace { lamps: number; moon: number }

/** The searchlights round a target: those every defended target has, more for each level built there and for its heavy guns. */
export const lampsAt = (level: number, heavy: number): number =>
  Math.min(NIGHT.lights.most, Math.round(NIGHT.lights.least + NIGHT.lights.level * level + NIGHT.lights.heavy * heavy));

export type FlareColour = 'red' | 'green';
/** One fall of target flares: where they lie on the board, how far from the aiming point (metres), how well bombs on them count (1 the average night), and when they fell (battle seconds; null until they have). */
export interface Flares { colour: FlareColour; x: number; y: number; off: number; aim: number; at: number | null }

/** How well bombs count on flares that lie `off` metres from the aiming point: 1 is the mean over the red flares' own scatter. */
export function flareAim(off: number): number {
  const F = NIGHT.flares, k = (F.fade * F.fade) / (F.fade * F.fade + 2 * F.red * F.red);
  return Math.exp(-((off / F.fade) ** 2)) / k;
}

/** How good a fall of flares is, in a word: for the line that tells of it, and the order bar. */
export const flareWord = (off: number): 'good' | 'fair' | 'poor' => (off <= NIGHT.flares.good ? 'good' : off >= NIGHT.flares.poor ? 'poor' : 'fair');

/** A distance as the crews call it: '300 m', '1.4 km'. */
export const metres = (m: number): string => (m < 1000 ? `${Math.max(50, Math.round(m / 50) * 50)} m` : `${(Math.round(m / 100) / 10).toFixed(1)} km`);

/** The night as each view carries it for the 3D game: the searchlights that can reach the raid, the moon, and the flares that have fallen. */
export interface NightView { lamps: number; moon: number; flares: { colour: FlareColour; x: number; y: number; off: number; how: 'good' | 'fair' | 'poor'; at: number }[] }

/** What one bomber group is doing in the dark. Air seconds throughout. */
export interface DarkGroup {
  /** It goes round again for the green (the player's order), until it has. */
  wait: boolean;
  /** Its circle: how much of it is flown (0..1), its middle and where on it the group started; null before and after. */
  round: { p: number; x: number; y: number; from: number } | null;
  /** It has been round. */
  been: boolean;
  /** The corkscrew: what is left of it, how long before it can be ordered again, and how scattered the group is (0..1). */
  screw: number;
  rest: number;
  scatter: number;
  /** The searchlight that holds it: which (a number that rises with each) and how long yet; null while none does. */
  lit: { id: number; left: number } | null;
  /** The flares it dropped on, how well its bombs counted, and the height they fell from. */
  on: FlareColour | null;
  aim: number;
  from: Band;
}

/** The night of one battle: its flares, and each bomber group's state. */
export class NightBook {
  readonly flares: Record<FlareColour, Flares>;
  readonly groups = new Map<number, DarkGroup>();
  /** Whether searchlights can reach the raid at all: lamps there, and not too much cloud below it. */
  readonly beams: boolean;
  /** The share of the sky open to them. */
  private readonly open: number;
  /** When the red fell (air seconds since: counts up from 0), null before. */
  private since: number | null = null;
  private caught = 0;
  private rng: Rng;

  constructor(readonly place: DarkPlace, cover: number, rng: Rng) {
    this.rng = rng;
    const F = NIGHT.flares, T = SKY.target;
    const fall = (colour: FlareColour, side: number): Flares => {
      // A circular scatter: how far (a Rayleigh draw) and which way.
      const u = rng.next(), v = rng.next();
      const off = side * Math.sqrt(-2 * Math.log(1 - u * 0.995)), way = v * 2 * Math.PI;
      return { colour, x: T.x + Math.cos(way) * off, y: T.y + Math.sin(way) * off, off, aim: flareAim(off), at: null };
    };
    this.flares = { red: fall('red', F.red), green: fall('green', F.green) };
    this.beams = place.lamps > 0 && cover <= NIGHT.lights.cloud;
    this.open = Math.max(NIGHT.lights.gaps, 1 - cover);
  }

  of(id: number): DarkGroup {
    let g = this.groups.get(id);
    if (!g) this.groups.set(id, (g = { wait: false, round: null, been: false, screw: 0, rest: 0, scatter: 0, lit: null, on: null, aim: 1, from: 1 }));
    return g;
  }

  /** The flares' clock: `lead` is how far the leading bombers still are from the target. Answers a fall as it happens. */
  drop(lead: number, dt: number, t: number): Flares | null {
    const F = NIGHT.flares;
    if (this.since === null) {
      if (lead > F.lead) return null;
      this.since = 0; this.flares.red.at = t;
      return this.flares.red;
    }
    this.since += dt;
    if (this.flares.green.at === null && this.since >= F.next) { this.flares.green.at = t; return this.flares.green; }
    return null;
  }

  /** The flares a group bombs on now: the red, or for one that went round the nearer of the two; null before any has fallen. */
  best(g: DarkGroup): Flares | null {
    const { red, green } = this.flares;
    if (red.at === null) return null;
    return g.been && green.at !== null && green.off < red.off ? green : red;
  }

  /** The mean wait for a searchlight to find a group at that height, air seconds. */
  wait(band: Band): number {
    const L = NIGHT.lights, n = this.place.lamps;
    return (L.every * (n + L.half)) / Math.max(1, n) / L.band[band] / this.open;
  }

  /**
   * How hard the guns fire at a group now against their mean: harder while a light holds it, less while none does, one
   * on average over a run (the share of the time a light holds it: its hold over its hold and the wait for the next).
   */
  guns(g: DarkGroup, band: Band): number {
    if (!this.beams) return 1;
    const L = NIGHT.lights, held = L.hold / (L.hold + this.wait(band));
    return (g.lit ? L.guns : 1) / (1 + (L.guns - 1) * held);
  }

  /** What the night fighters do to a group now: all of it, or less while it corkscrews. */
  fighters(g: DarkGroup): number { return g.screw > 0 ? NIGHT.corkscrew.fighters : 1; }

  /** How well a group's bombs would count if they fell now: its flares, its height, and how scattered a corkscrew has left it. */
  aimNow(g: DarkGroup, band: Band = 1): number { return (this.best(g)?.aim ?? 1) * NIGHT.height.aim[band] * (1 - NIGHT.corkscrew.scatter * g.scatter); }

  /** Orders a corkscrew; false while one is under way or the crews are not rested. */
  screw(g: DarkGroup): boolean {
    if (g.screw > 0 || g.rest > 0) return false;
    g.screw = NIGHT.corkscrew.for; g.scatter = 1;
    if (g.lit) g.lit.left = Math.min(g.lit.left, NIGHT.corkscrew.loose);
    return true;
  }

  /**
   * One group's tick: the corkscrew and the crews' rest, and the searchlights. `under`: it is inside the guns' ring on
   * its way in. Answers 'lit' as a light finds it and 'dark' as it loses it.
   */
  tick(g: DarkGroup, band: Band, under: boolean, dt: number): 'lit' | 'dark' | null {
    const K = NIGHT.corkscrew;
    if (g.screw > 0) { g.screw = Math.max(0, g.screw - dt); if (g.screw <= 0) g.rest = K.rest; }
    else {
      g.rest = Math.max(0, g.rest - dt);
      g.scatter = Math.max(0, g.scatter - dt / K.gather);
    }
    if (g.lit) {
      g.lit.left -= dt;
      if (g.lit.left > 0 && under) return null;
      g.lit = null;
      return 'dark';
    }
    // (No light finds a group that is corkscrewing: it is out of the beam before the lamps can settle on it.)
    if (!under || !this.beams || g.screw > 0) return null;
    if (this.rng.next() >= 1 - Math.exp(-dt / this.wait(band))) return null;
    g.lit = { id: ++this.caught, left: NIGHT.lights.hold };
    return 'lit';
  }
}

/** The after card's account of the night (at most two lines), from the groups that bombed. */
export function nightLines(o: { bombed: { on: FlareColour; n: number; off: number; from?: Band }[]; aim: number; round: boolean }): string[] {
  const n = o.bombed.reduce((s, b) => s + b.n, 0);
  if (n <= 0) return [];
  const by = (c: FlareColour): { n: number; off: number } => { const xs = o.bombed.filter((b) => b.on === c); return { n: xs.reduce((s, b) => s + b.n, 0), off: xs[0]?.off ?? 0 }; };
  const red = by('red'), green = by('green');
  const one = (c: FlareColour, off: number): string => `the ${c} flares, ${metres(off)} from the aiming point`;
  const on = red.n && green.n ? `${one('red', red.off)}, and on ${one('green', green.off)}` : red.n ? one('red', red.off) : one('green', green.off);
  const pct = Math.round(o.aim * 100);
  // (Where most of them bombed from: the height is his order, and what it did to the bombs belongs beside it.)
  const at = (b: Band): boolean => 2 * o.bombed.reduce((s, x) => s + ((x.from ?? 1) === b ? x.n : 0), 0) > n;
  const wide = at(2) ? ' From high up, bombs fall wider.' : at(0) ? ' From low down, bombs fall closer together.' : '';
  return [`The bombs fell on ${on}: ${pct >= 105 ? 'better than' : pct <= 95 ? 'worse than' : 'as well as on'} a usual night (${pct}%).${wide}${o.round ? ' The raid went round again to wait for the green.' : ''}`];
}
