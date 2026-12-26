// The month's wait, fifth round (26 December 2026): a computer staff that weighs its harbours and beaches for a landing
// keeps its eye while it asks (src/campaign/staffknows.ts staffEyesKept; ai.ts crossSea and its takeAim). Before, every
// test of strength (staff.ts holdsAshore) asked for a new eye, and each new eye walked the whole chart and every corps
// again to reckon where the enemy's unseen divisions stand. Nothing a staff decides may differ: the kept eye must give
// each question the answer a new eye would give, and must be given up with every order.
import { describe, expect, it } from 'vitest';
import { eyesKept, setStaffFog, staffEye, staffEyesKept, unseenSpread } from '../src/campaign/staffknows';
import { atWar, createGame, declareWar } from '../src/campaign/game';
import { reckon } from '../src/campaign/ashore';
import { characterOf, holdsAshore, startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import { looking, whatIf } from '../src/campaign/look';
import type { Game } from '../src/campaign/types';

/** A grand campaign France leads (seed 3), her first month open, at war with Germany, the computer staffs under the fog. */
function opened(): Game {
  const g = startOpen(createGame(3, 'FRA'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'FRA', 'GER')) declareWar(g, 'GER', 'FRA');
  setStaffFog(g, true);
  return g;
}
const eyeOf = (g: Game) => staffEye(g, 'GER', characterOf(g, 'GER'))!;

describe('a staff keeps its eye while it asks', () => {
  it('is handed a new eye for every question outside, and the one it had inside', () => {
    const g = opened();
    expect(eyeOf(g)).not.toBe(eyeOf(g));
    const kept = eyesKept();
    const [a, b] = staffEyesKept(g, kept, () => [eyeOf(g), eyeOf(g)]);
    expect(a).toBe(b);
    // The same store opened again with no order between: still that eye, with what it has worked out.
    expect(staffEyesKept(g, kept, () => eyeOf(g))).toBe(a);
    // An order gives the eye up (ai.ts crossSea after every ship move, hop after every landing).
    kept.eyes.clear();
    expect(staffEyesKept(g, kept, () => eyeOf(g))).not.toBe(a);
    // Outside again nothing is kept.
    expect(eyeOf(g)).not.toBe(eyeOf(g));
  });

  it('adds nothing inside another, and starts anew for another war', () => {
    const g = opened();
    const outer = eyesKept(), inner = eyesKept();
    staffEyesKept(g, outer, () => staffEyesKept(g, inner, () => eyeOf(g)));
    expect(outer.eyes.size).toBe(1);
    expect(inner.eyes.size).toBe(0);
    const other = opened();
    const first = staffEyesKept(g, outer, () => eyeOf(g));
    expect(staffEyesKept(other, outer, () => eyeOf(other))).not.toBe(first);
  });

  // (Speed, 26 December 2026: the chief's list asked for a new eye for every shore a landing can sail for, at every click.)
  it('is one eye for a whole look at the war, and a new one where a look changes the war to ask what if', () => {
    const g = opened();
    const [a, b, tried, after] = looking(g, () => [eyeOf(g), eyeOf(g), whatIf(() => eyeOf(g)), eyeOf(g)]);
    expect(b).toBe(a);
    expect(tried).not.toBe(a);
    expect(after).toBe(a);
    // The next look has its own.
    expect(looking(g, () => eyeOf(g))).not.toBe(a);
  });

  it('weighs every harbour the same with the kept eye as with a new eye for each', () => {
    const g = opened();
    const force = g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort' && c.reg >= 0).slice(0, 3);
    const shores = g.regions.filter((r) => r.ctrl === 'FRA' && r.port && r.seas.length > 0);
    expect(force.length).toBe(3);
    expect(shores.length).toBeGreaterThan(3);
    // The question is a real one: Germany reckons French divisions it cannot see.
    expect(unseenSpread(g, eyeOf(g), 'FRA').size).toBeGreaterThan(0);
    const weigh = (): string[] => shores.map((r) => JSON.stringify(reckon(g, 'GER', r, force, 0, undefined, undefined, undefined, eyeOf(g))));
    const holds = (): boolean[] => shores.flatMap((r) => [1, 2, 3].map((k) => holdsAshore(g, 'GER', r, force.slice(0, k))));
    const each = weigh(), eachHolds = holds();
    const kept = eyesKept();
    expect(staffEyesKept(g, kept, weigh)).toEqual(each);
    expect(staffEyesKept(g, kept, holds)).toEqual(eachHolds);
    expect(kept.eyes.size).toBe(1);
    expect(new Set(each).size).toBeGreaterThan(1);
  });
});
