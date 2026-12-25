// An aircraft going down out of control through a tight box of bombers, and the bomber it may run into (switch 'crash',
// rules.ts; Brian, 25 December 2026: "if a plane is spiring out of of formation and going down it can hit and take
// down another plane", "have the other planes aware and try to avoid if possible", "but have the physics be real that
// they can hit each other", "enemy planes going down can take out bombers to if they cant control it").
//
// No chance is written down for it anywhere. The box is laid out bomber by bomber where the 3D game draws them (the
// 8th Air Force's spacing, AirShow.cpp TightSlotOf), the falling aircraft is flown down through it step by step by the
// same laws the 3D game flies it by (AirShow.cpp PilotFall), each airframe is its wing and its fuselage, and a bomber
// is in danger where the two really touch. Her pilots see it coming, or do not in time: after the time it takes them to
// see it and act they push away with what such a bomber can pull in formation, whichever way clears it best. One who
// is clear by then has broken away and comes back to her place; one who is not is struck, and that is a bomber lost
// on top of what the guns brought down.
//
// The numbers are in book.ts (SKY.crash). Everything drawn here comes from the crash's own stream, so with the switch
// off not a throw of the battle moves.

import type { Rng } from '../../core/rng';
import { SKY } from './book';
import type { Pass } from './doctrine';
import type { FallHow } from './types';

/** Metres right of the box's lead, ahead of it, and over it. */
type P3 = [x: number, y: number, z: number];

/** The box as it flies: how many are in it, their engines, how far it has opened, and how good its pilots are (0 to 1). */
export interface CrashBox { n: number; engines: number; open: 'tight' | 'loose' | 'broken'; speed: number; skill: number }
/** What is going down: how, which way it rolls, and where it comes from: a place in the box itself, or a fighter's pass at it. */
export interface Faller { how: FallHow; roll: 1 | -1; engines: number; ftr: boolean; pass?: Pass }
/** A bomber of the box on the way down: when the two meet (air seconds after the hit), and whether she got clear. */
export interface Met { at: number; slot: number; clear: boolean }
/** What the way down met: the bomber struck, if any, and those who broke away in time, in the order they were met. */
export interface Crash { struck: Met | null; clear: Met[] }

const lerp = (rng: Rng, [a, b]: readonly [number, number]): number => a + rng.next() * (b - a);
/** An airframe by its engines: span and length, metres. */
const frameOf = (engines: number, ftr: boolean): readonly [number, number] => SKY.crash.frame[ftr ? (engines > 1 ? 'ftr2' : 'ftr1') : engines > 2 ? 'bmr4' : 'bmr2'];

/** A bomber's place in her box (AirShow.cpp TightSlotOf): flights of three, eight of them a box, the next box in trail and lower. */
export function placeOf(slot: number, box: CrashBox): P3 {
  const B = SKY.crash.box, [span, long] = frameOf(box.engines, false);
  const clear = box.open === 'loose' ? B.loose : B.clear, wide = box.open === 'broken' ? 2 : 1, high = box.open === 'broken' ? 4 / 3 : 1;
  const across = span + clear, back = long + clear, lat = across + clear, row = (B.row * (clear / B.clear)) / 0.9;
  const v = B.vic[Math.floor(slot / 3) % 8], w = B.wing[slot % 3], trail = Math.floor(slot / 24);
  const depth = B.vic[7][1] * row + back + long + clear;
  return [(v[0] * lat + w[0] * across) * wide, -(v[1] * row + w[1] * back + trail * depth), (v[2] - 4 * trail) * B.step * high];
}

/** The least distance between two straight pieces, each from its middle 'c' half along 'h' either way. */
export function apart(c1: P3, h1: P3, c2: P3, h2: P3): number {
  const r: P3 = [c1[0] - c2[0], c1[1] - c2[1], c1[2] - c2[2]];
  const dot = (a: P3, b: P3): number => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const a = dot(h1, h1), e = dot(h2, h2), b = dot(h1, h2), c = dot(h1, r), f = dot(h2, r), d = a * e - b * b;
  const one = (v: number): number => (v < -1 ? -1 : v > 1 ? 1 : v);
  let s = d > 1e-9 ? one((b * f - c * e) / d) : 0;
  const t = one((b * s + f) / e);
  s = one((b * t - c) / a);
  return Math.hypot(r[0] + h1[0] * s - h2[0] * t, r[1] + h1[1] * s - h2[1] * t, r[2] + h1[2] * s - h2[2] * t);
}

/** Where the falling aircraft is and how it lies: its middle, its nose and its starboard wing. */
interface Pose { t: number; at: P3; nose: P3; wing: P3 }

/**
 * The way down, step by step from the hit, in the box's own frame (the box flies level at its speed, so an aircraft
 * that slows falls back through it). As the 3D game flies it: a wing gone, a spin or a fighter's tail gone, its way
 * through the air dies off and it drops; a heavy's tail gone, or its pilots hit, it holds a moment, then dives; one on
 * fire banks away and steepens. Hit and out of balance it also slews to the side it rolls to, for its first seconds.
 */
function wayDown(rng: Rng, f: Faller, box: CrashBox, from: P3, vel: P3): Pose[] {
  const C = SKY.crash, V = box.speed;
  const sink = lerp(rng, SKY.fate.fallV[f.how] as [number, number]), slew = f.roll * lerp(rng, C.slew), hold = f.how === 'pilot' ? lerp(rng, C.hold) : 0;
  const drops = f.how === 'wing' || f.how === 'spin' || f.how === 'explode' || f.how === 'breakup' || (f.how === 'tail' && f.ftr);
  const dive = f.how === 'burn' || f.how === 'flamer' ? lerp(rng, C.dive.burning) : lerp(rng, C.dive.steep);
  const rolls = f.roll * (drops ? (f.ftr ? C.rolls.ftr : C.rolls.bmr) : 0) * 2 * Math.PI;
  const out: Pose[] = [];
  // (its own way through the air, over the ground: the box's speed taken off as its place is laid)
  let at: P3 = [...from], hd = Math.atan2(vel[0], vel[1] + V), gam = Math.atan2(vel[2], Math.hypot(vel[0], vel[1] + V)), bank = 0;
  let v: P3 = [vel[0], vel[1] + V, vel[2]], spd = Math.hypot(...v);
  for (let t = 0; t <= C.look; t += C.dt) {
    const cg = Math.cos(gam), sh = Math.sin(hd), ch = Math.cos(hd);
    const nose: P3 = [cg * sh, cg * ch, Math.sin(gam)], cb = Math.cos(bank), sb = Math.sin(bank);
    // (its starboard wing: level right of its nose, turned down by its bank)
    const wing: P3 = [ch * cb + nose[2] * sh * sb, -sh * cb + nose[2] * ch * sb, -cg * sb];
    out.push({ t, at: [...at], nose, wing });
    const side = slew * Math.exp(-t / C.slewFor);
    if (drops) {
      const k = C.drag * (f.how === 'spin' ? 1.6 : 1) * C.dt;
      v = [v[0] - v[0] * k + side * ch * C.dt, v[1] - v[1] * k - side * sh * C.dt, v[2] + (-sink - v[2]) * 0.6 * C.dt];
      gam += (-1.13 - gam) * 1.2 * C.dt;
      bank += rolls * Math.min(1, t / 0.8) * C.dt;
      hd += f.roll * 0.6 * C.dt;
    } else if (t < hold) {
      v = [v[0] + side * ch * C.dt, v[1] - side * sh * C.dt, v[2]];
    } else {
      gam += (-dive - gam) * (f.how === 'pilot' ? 1.2 : 0.6) * C.dt;
      bank += (f.roll * 0.5 - bank) * 1.5 * C.dt;
      hd += f.roll * (f.how === 'tail' ? 0.25 : f.how === 'pilot' ? 0.05 : 0.2) * C.dt + (side / Math.max(spd, 40)) * C.dt;
      spd += -9.81 * Math.sin(gam) * 0.6 * C.dt;
      v = [Math.cos(gam) * Math.sin(hd) * spd, Math.cos(gam) * Math.cos(hd) * spd, Math.sin(gam) * spd];
    }
    at = [at[0] + v[0] * C.dt, at[1] + (v[1] - V) * C.dt, at[2] + v[2] * C.dt];
  }
  return out;
}

/** The first moment from 'after' on that the way down touches a bomber at 'c', moved over by 'over' at each moment; -1 never. */
function touch(way: Pose[], f: Faller, box: CrashBox, c: P3, over?: (t: number) => P3): number {
  const C = SKY.crash, [span, long] = frameOf(f.engines, f.ftr), [bs, bl] = frameOf(box.engines, false);
  const wreck = f.how === 'explode' || f.how === 'breakup';
  // (blown apart or broken up, what comes down on her is its biggest piece: the middle with the stub of a wing)
  const s = span * (wreck ? C.wreck : 1) * 0.5, l = long * (wreck ? C.wreck : 1) * 0.5, near = C.thick[f.ftr ? 'ftr' : 'bmr'], far = s + l + bs + bl;
  for (const p of way) {
    const o = over ? over(p.t) : null;
    const m: P3 = o ? [c[0] + o[0], c[1] + o[1], c[2] + o[2]] : c;
    if (Math.abs(p.at[0] - m[0]) > far || Math.abs(p.at[1] - m[1]) > far || Math.abs(p.at[2] - m[2]) > far) continue;
    const nose: P3 = [p.nose[0] * l, p.nose[1] * l, p.nose[2] * l], wing: P3 = [p.wing[0] * s, p.wing[1] * s, p.wing[2] * s];
    const body: P3 = [0, bl * 0.5, 0], wings: P3 = [bs * 0.5, 0, 0], root: P3 = [m[0], m[1] + bl * 0.15, m[2]];
    if (Math.min(apart(p.at, nose, m, body), apart(p.at, nose, root, wings), apart(p.at, wing, m, body), apart(p.at, wing, root, wings)) <= near) return p.t;
  }
  return -1;
}

/** Whether it is out of control at all: a burning one is flown clear of the box more often than not, a glide always. */
const wild = (rng: Rng, how: FallHow): boolean => rng.chance(SKY.crash.wild[how] ?? 0);

/** Where a fighter is as it is hit in its pass at a bomber of the box, and how fast it goes past it (the box's own frame). */
function passAt(rng: Rng, pass: Pass, at: P3): { from: P3; vel: P3 } {
  const A = SKY.crash.attack[pass], d = lerp(rng, A.off), s = lerp(rng, A.speed), side = rng.chance(0.5) ? 1 : -1;
  const [x, y, z] = A.from, l = Math.hypot(x, y, z), way: P3 = [(x / l) * side, y / l, z / l];
  const miss = SKY.crash.aim;
  // (it was flying at her, a little wide of her as such a pass broke off past her)
  const mark: P3 = [at[0] + rng.range(-miss, miss), at[1] + rng.range(-miss, miss), at[2] + rng.range(-miss, miss) * 0.6];
  return { from: [mark[0] + way[0] * d, mark[1] + way[1] * d, mark[2] + way[2] * d], vel: [-way[0] * s, -way[1] * s, -way[2] * s] };
}

/**
 * One aircraft's way down through the box, flown: null where it is still in its pilot's hands, or falls clear of all of
 * them. 'n' is the box without it.
 */
export function crashThrough(rng: Rng, f: Faller, box: CrashBox): Crash | null {
  if (box.n < 1 || !wild(rng, f.how)) return null;
  const C = SKY.crash, own = f.ftr ? -1 : rng.int(box.n + 1);
  const slots = Array.from({ length: box.n + (f.ftr ? 0 : 1) }, (_, k) => k).filter((k) => k !== own);
  const start = f.ftr ? passAt(rng, f.pass ?? 'quarter', placeOf(slots[rng.int(slots.length)], box)) : { from: placeOf(own, box), vel: [0, 0, 0] as P3 };
  const way = wayDown(rng, f, box, start.from, start.vel);
  const met = slots.map((slot) => ({ slot, c: placeOf(slot, box), at: -1 }));
  for (const m of met) m.at = touch(way, f, box, m.c);
  const clear: Met[] = [];
  for (const m of met.filter((x) => x.at >= 0).sort((a, b) => a.at - b.at)) {
    // How long until her pilots act: they fly on the bombers ahead of them, so what falls from ahead or over is seen
    // at once, and what comes up on them from behind only as the gunners call it.
    const first = way[0].at, blind = first[1] < m.c[1] - 5;
    const sudden = f.ftr || f.how === 'wing' || f.how === 'explode' || f.how === 'breakup', guard = lerp(rng, C.trouble);
    const see = Math.max(C.least, lerp(rng, C.see) * (C.slow - (C.slow - C.quick) * box.skill) + (blind ? C.behind : 0) - (sudden ? 0 : guard));
    const pull = lerp(rng, box.engines > 2 ? C.pull.bmr4 : C.pull.bmr2);
    const by = (t: number): number => { const s = Math.max(0, t - see), most = C.most / pull; return s < most ? 0.5 * pull * s * s : 0.5 * pull * most * most + C.most * (s - most); };
    const ways: P3[] = [[1, 0, 0], [-1, 0, 0], [0, 0, 1], [0, 0, -1], [0.7, 0, -0.7], [-0.7, 0, -0.7], [0.7, 0, 0.7], [-0.7, 0, 0.7]];
    const safe = m.at > see && ways.some((w) => touch(way, f, box, m.c, (t) => { const k = by(t); return [w[0] * k, 0, w[2] * k]; }) < 0);
    if (safe) { clear.push({ at: m.at, slot: m.slot, clear: true }); continue; }
    // Struck, and as a rule that is the end of her too; now and then she comes away with a torn wingtip.
    if (rng.chance(f.how === 'explode' || f.how === 'breakup' ? C.kills.wreck : f.ftr ? C.kills.ftr : C.kills.bmr)) return { struck: { at: m.at, slot: m.slot, clear: false }, clear };
    clear.push({ at: m.at, slot: m.slot, clear: true });
    return { struck: null, clear };
  }
  return clear.length ? { struck: null, clear } : null;
}
