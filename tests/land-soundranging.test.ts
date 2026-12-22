// Sound ranging (release 2, off; Brian, 28 November 2026: every shot from a hidden enemy gun tightens a circle round it on
// the map; the design director's ruling of 02:36Z that day, Form 1). A battery hidden in cover that fires from far back is
// located by its own fire: 25 seconds of it, its circle closing from 300 m to 60 m and the fire back at it rising from a
// half to the whole by the same one function; silent under cover it keeps what is left of its circle; an enemy within its
// sight locates it at once. Off, every battle is as before.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, sampleTicket, withTeams } from '../src/battle/land';
import { GROUNDS } from '../src/battle/land/field';
import { landUnitOut, livePiece } from '../src/battle/land/live';
import { rangedAt } from '../src/battle/land/rules';
import type { LandUnit } from '../src/battle/land/units';
import type { Side } from '../src/battle/core/types';

const H = LAND.hide, L = H.locate, DT = 0.1;
/** What has been said so far in a battle nobody else reads. */
type Word = { what: string; text: string; x?: number; y?: number };
const news = (b: LandBattle): Word[] => (b as unknown as { events: Word[] }).events;
type Inside = { blow: (u: LandUnit, t: LandUnit) => { dmg: number } };
const dmg = (b: LandBattle, u: LandUnit, t: LandUnit): number => (b as unknown as Inside).blow(u, t).dmg;
/** Each side's battery that fires from far back: the defence's field guns, the attack's mortar team (it has no guns here). */
const gun = (b: LandBattle, side: Side): LandUnit => b.units.find((u) => u.side === side && u.kind === 'art' && u.team === (side === 'def' ? undefined : 'mor'))!;
const foot = (b: LandBattle, side: Side): LandUnit => b.units.find((u) => u.side === side && u.kind === 'inf' && !u.team)!;

/** Two batteries far apart on the open field, the one of 'side' behind a hedge line; everyone else sent home. */
function field(side: Side, on: boolean, human: Side = side === 'def' ? 'att' : 'def'): { b: LandBattle; g: LandUnit; foe: LandUnit } {
  const ticket = withTeams(sampleTicket('plains', 1.3, { seed: 5, humanAtt: human === 'att' }));
  ticket.def.human = human === 'def';
  const b = new LandBattle(ticket);
  b.ai.att = b.ai.def = false;
  if (on) b.ranging = true;
  const g = gun(b, side), foe = gun(b, side === 'def' ? 'att' : 'def');
  const x = b.field.w / 2;
  g.x = x; g.y = b.field.h / 2 + (side === 'def' ? 450 : -450); g.home = [g.x, g.y];
  foe.x = x; foe.y = b.field.h / 2 + (side === 'def' ? -450 : 450); foe.home = [foe.x, foe.y];
  expect(b.hedgesOn([{ kind: 'hedgerow', points: [[x - 200, g.y], [x + 200, g.y]] }])).toBe(true);
  for (const u of b.units) if (u !== g && u !== foe) u.state = 'gone';
  // (two batteries are no army: nobody judges the day, so the two can go on as long as the test needs)
  (b as unknown as { judge: () => void }).judge = () => {};
  b.hideOn();
  expect(g.hid).toBe(true);
  return { b, g, foe };
}
/** The battery's fire held or let go: with nobody in reach it is silent. */
const hush = (foe: LandUnit, quiet: boolean): void => { foe.state = quiet ? 'withdrawn' : 'steady'; };
const run = (b: LandBattle, secs: number, each?: () => void): void => { for (let k = 0; k < Math.round(secs / DT); k++) { b.step(); each?.(); } };

describe('one function gives the share and the circle', () => {
  it('from a half at 300 m to the whole at 60 m, evenly, by the figures already in the rules', () => {
    expect(rangedAt(L.secs)).toEqual({ share: L.fire, r: H.search.ahead });
    expect(rangedAt(0)).toEqual({ share: 1, r: H.search.reach });
    const mid = rangedAt(L.secs / 2);
    expect(mid.share).toBeCloseTo((L.fire + 1) / 2, 9);
    expect(mid.r).toBeCloseTo((H.search.ahead + H.search.reach) / 2, 9);
    expect(rangedAt(1e9)).toEqual(rangedAt(L.secs));
    expect(rangedAt(-1)).toEqual(rangedAt(0));
  });
});

describe('a battery hidden in cover, firing from far back', () => {
  for (const side of ['def', 'att'] as Side[]) {
    it(`is ranged by its own fire (${side}): 25 seconds of it locate it, the circle closing and the fire back rising`, () => {
      const { b, g, foe } = field(side, true);
      b.step();
      expect(g.hid).toBeUndefined();
      expect(g.ranged).toBe(true);
      const t0 = b.t, seen: { left: number; r: number }[] = [];
      let secs = 0;
      while (g.unloc !== undefined && secs < 60) {
        const c = b.ring(g);
        if (c) {
          expect(Math.hypot(c.x - g.x, c.y - g.y)).toBeLessThan(c.r);
          seen.push({ left: g.unloc! - b.t, r: c.r });
        }
        g.str = g.str0; foe.str = foe.str0; g.mor = foe.mor = 1; g.state = foe.state = 'steady';
        b.step(); secs += DT;
      }
      expect(b.t - t0).toBeGreaterThan(L.secs - 0.5);
      expect(b.t - t0).toBeLessThan(L.secs + 0.5);
      expect(g.ranged).toBeUndefined();
      expect(b.ring(g)).toBeNull();
      expect(seen[0].r).toBeGreaterThan(H.search.ahead - 5);
      expect(seen[seen.length - 1].r).toBeLessThan(H.search.reach + 5);
      for (let k = 1; k < seen.length; k++) expect(seen[k].r).toBeLessThan(seen[k - 1].r);
    });
  }

  it('the blow back takes the share its circle stands for, and nothing else of it changes', () => {
    const at = (left: number | null): number => {
      const { b, g, foe } = field('def', true);
      b.step();
      if (left === null) { delete g.unloc; delete g.ranged; } else g.unloc = b.t + left;
      return dmg(b, foe, g);
    };
    const whole = at(null);
    for (const left of [25, 20, 12.5, 5, 0.1]) expect(at(left) / whole).toBeCloseTo(rangedAt(left).share, 9);
  });

  it('silent under cover it keeps what is left of its circle, however long; firing again closes it on', () => {
    const { b, g, foe } = field('def', true);
    run(b, 10);
    const r0 = b.ring(g)!.r, left = g.unloc! - b.t;
    hush(foe, true);
    b.step();
    run(b, 60);
    expect(g.engaged).toBeUndefined();
    expect(g.unloc! - b.t).toBeCloseTo(left, 1);
    expect(b.ring(g)!.r).toBeCloseTo(r0, 0);
    hush(foe, false);
    run(b, 5);
    expect(g.engaged).toBe(foe.id);
    expect(g.unloc! - b.t).toBeCloseTo(left - 5, 0);
    expect(b.ring(g)!.r).toBeLessThan(r0 - 30);
  });

  it('silent in the open it is located by the plain clock, as today', () => {
    const { b, g, foe } = field('def', true);
    run(b, 5);
    hush(foe, true);
    g.y += LAND.hide.hedge.near + 40; g.home = [g.x, g.y];
    expect(b.onHedge(g.x, g.y)).toBe(false);
    run(b, L.secs);
    expect(g.unloc).toBeUndefined();
    expect(g.ranged).toBeUndefined();
  });

  it('an enemy within its sight locates it at once', () => {
    const { b, g, foe } = field('def', true);
    run(b, 3);
    const f = foot(b, 'att');
    f.state = 'steady'; f.str = f.str0; f.x = g.x; f.y = g.y - 60; f.home = [f.x, f.y];
    expect(b.gap(g, f)).toBeLessThan(H.sight.guns);
    b.step();
    expect(foe.id).not.toBe(f.id);
    expect(g.unloc).toBeUndefined();
    expect(g.ranged).toBeUndefined();
  });

  it('only fire from far back is ranged: a gun over open sights, or men on foot, wait as today', () => {
    const { b, g, foe } = field('def', true);
    foe.y = g.y - 170; foe.home = [foe.x, foe.y];
    expect(b.gap(g, foe)).toBeLessThan(LAND.guns.closeAt);
    expect(b.gap(g, foe)).toBeGreaterThan(H.sight.guns);
    b.step();
    expect(g.hid).toBeUndefined();
    expect(g.unloc).toBeDefined();
    expect(g.ranged).toBeUndefined();
    expect(b.ring(g)).toBeNull();
  });

  it('the circle comes from the seed and the block, never the dice: twice the same, another seed another middle', () => {
    const middle = (seed: number): [number, number] => {
      const { b, g } = field('def', true);
      b.step();
      (b.ticket as { seed: number }).seed = seed;
      const c = b.ring(g)!;
      return [c.x - g.x, c.y - g.y];
    };
    expect(middle(5)).toEqual(middle(5));
    expect(middle(5)).not.toEqual(middle(6));
  });
});

describe('what the player is told and shown', () => {
  it('the enemy battery opens fire: the news says what its fire does and stands at the circle, not at the guns', () => {
    const { b, g } = field('def', true, 'att');
    b.step();
    const found = news(b).find((e) => e.what === 'land:found')!, c = b.ring(g)!;
    expect(found.text).toContain('Enemy guns hidden in the hedges open fire');
    expect(found.text).toContain('Each round they fire tightens the circle round them.');
    expect(Math.hypot(found.x! - g.x, found.y! - g.y)).toBeGreaterThan(1);
    expect(Math.hypot(found.x! - c.x, found.y! - c.y)).toBeLessThan(20);
    expect(news(b).map((e) => e.text).join(' ')).not.toMatch(/spotter/i);
  });

  it('his own battery opens fire: he is told what it costs, and when the enemy has it', () => {
    const { b, g, foe } = field('def', true, 'def');
    b.step();
    expect(news(b).find((e) => e.what === 'land:found')!.text).toContain(`${g.name} opens fire from the hedges. Each round it fires helps the enemy find it.`);
    run(b, L.secs + 1, () => { g.str = g.str0; foe.str = foe.str0; g.mor = foe.mor = 1; g.state = foe.state = 'steady'; });
    expect(news(b).find((e) => e.what === 'land:located')!.text).toBe(`The enemy has located your ${g.name} in the hedges.`);
  });

  it('the live feed carries the circle while it is ranged, and nothing once it is located or with the rule off', () => {
    const { b, g } = field('def', true, 'att');
    b.step();
    const out = landUnitOut(g, b.t, true, false, b), c = b.ring(g)!;
    expect((out.ring as number[])[2]).toBeCloseTo(c.r, 1);
    expect((out.ring as number[])[0]).toBeCloseTo(c.x, 1);
    delete g.unloc; delete g.ranged;
    expect('ring' in landUnitOut(g, b.t, true, false, b)).toBe(false);
    const off = field('def', false, 'att');
    off.b.step();
    expect(off.g.unloc).toBeDefined();
    expect('ring' in landUnitOut(off.g, off.b.t, true, false, off.b)).toBe(false);
  });
});

describe("the computer's batteries take cover before the clock starts", () => {
  /** The player attacks; a hedge line runs 'back' metres behind each side's battery, far enough that neither stands on it. */
  const drawn = (on: boolean, back: number): { b: LandBattle; theirs: LandUnit; his: LandUnit; at: [number, number][] } => {
    const b = new LandBattle(withTeams(sampleTicket('plains', 1.3, { seed: 5, humanAtt: true })));
    b.ranging = on;
    // (the field's own woods felled, so the hedges are the only cover)
    b.field.ground.forEach((k, i) => { if (k === GROUNDS.indexOf('woods')) b.field.ground[i] = GROUNDS.indexOf('open'); });
    const theirs = gun(b, 'def'), his = gun(b, 'att');
    const line = (g: LandUnit, dir: number): { kind: string; points: [number, number][] } => ({ kind: 'hedgerow', points: [[g.x - 250, g.y + dir * back], [g.x + 250, g.y + dir * back]] });
    expect(b.hedgesOn([line(theirs, 1), line(his, -1)])).toBe(true);
    b.hideOn();
    const at = [theirs, his].map((g): [number, number] => [g.x, g.y]);
    b.step();
    return { b, theirs, his, at };
  };

  it('into the nearest hedge or wood, inside their own ground, and hidden there; his own stay where he put them', () => {
    const { b, theirs, his, at } = drawn(true, 60);
    const [far, side] = [Math.abs(theirs.y - at[0][1]), Math.abs(theirs.x - at[0][0])];
    expect(far + side).toBeGreaterThan(20);
    expect(far).toBeLessThanOrEqual(H.guns.back);
    expect(side).toBeLessThanOrEqual(H.guns.across);
    expect(theirs.hid || theirs.ranged).toBe(true);
    for (const u of b.units) if (u !== theirs && u.kind !== 'fort') expect(Math.abs(u.x - theirs.x) < (u.w + theirs.w) / 2 - 1 && Math.abs(u.y - theirs.y) < (u.d + theirs.d) / 2 - 1).toBe(false);
    expect([his.x, his.y]).toEqual(at[1]);
    expect(his.hid).toBeUndefined();
  });

  it('nowhere where no cover lies near, and not with the rule off', () => {
    const none = drawn(true, 900);
    expect([none.theirs.x, none.theirs.y]).toEqual(none.at[0]);
    const off = drawn(false, 60);
    expect([off.theirs.x, off.theirs.y]).toEqual(off.at[0]);
    expect(off.theirs.hid).toBeUndefined();
  });
});

describe('the switch', () => {
  it('off unless asked for, and only with hiding on', () => {
    const sim = (o: Record<string, unknown>): LandBattle => (livePiece('normandy-1944', undefined, { me: null, ...o }) as unknown as { sim: LandBattle }).sim;
    expect(sim({}).ranging).toBe(false);
    expect(sim({ soundranging: true }).ranging).toBe(true);
    expect(sim({ soundranging: true, hide: false }).ranging).toBe(false);
  });

  it('off, a battery found by its fire is as it always was: a flat half for 25 seconds, silent or not', () => {
    const { b, g, foe } = field('def', false);
    b.step();
    expect(g.ranged).toBeUndefined();
    const until = g.unloc!;
    hush(foe, true);
    run(b, 10);
    expect(g.unloc).toBe(until);
    expect(news(b).some((e) => e.what === 'land:located')).toBe(false);
    run(b, L.secs - 9);
    expect(g.unloc).toBeUndefined();
  });
});

// ---- The 3D game's side (Unreal-only files, read as text: they cannot be built here; what they show is checked by
// Tools/land_live/ranging.sh) ----

describe("the 3D game's side", () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
  it('one row on the Battle rules card, off there and off on the ship list, and passed by the bridge to the rules', () => {
    expect(src('Battle/LandLive.cpp')).toMatch(/\{ TEXT\("soundranging"\), TEXT\("Sound ranging"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoSoundRanging"\), false, TEXT\("TheaterLandRuleSoundRanging"\) \}/);
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("soundranging"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("soundranging"\), false, /);
    const bridge = readFileSync('unreal/TheaterCommand/Rules/land-bridge.ts', 'utf8');
    expect(bridge).toContain('soundranging: opts?.soundranging === true');
    expect(bridge).toContain('soundranging: o.soundranging === true');
  });
});
