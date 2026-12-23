// The staffs know what stops a tank (release 2; the design director's ruling of 26 November 2026 on the general and the
// rule "Only anti-tank weapons stop tanks", built 22 December; LandBattle.pierceStaff, ai.ts knowsKit). With that rule on,
// a computer's staff aims its guns at the tanks its foot is fighting, sends tanks where the enemy is tanks and foot where
// he is foot, keeps riflemen with nothing that stops a tank off her in their lane and in their works before her, and
// weighs that when it picks where to attack. It draws no die, and in a battle with no tanks nothing moves.
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, SAMPLE_KIT, reachOf, sampleTicket, type LandUnit } from '../src/battle/land';
import { thinkFor } from '../src/battle/land/ai';
import { GROUNDS } from '../src/battle/land/field';
import { runOut } from '../src/battle/core';
import type { ForceKit, Side } from '../src/battle/core/types';

// (the battle's dice and a few of its counters are private: the tests reach them by name)
// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Sim = any;
const LONG = 300_000;

interface Stage { b: Sim; att: LandUnit[]; def: LandUnit[] }
/** A plains field, each side one block of each kind named, in that order, with no style of command and nobody in a fight. */
function stage(att: string[], def: string[], kit: Partial<Record<Side, ForceKit | null>> = {}, set?: (b: Sim) => void): Stage {
  const t = sampleTicket('plains', 1.2, { seed: 13, kit: { att: null, def: null, ...kit } });
  const all = [...t.att.forces, ...t.def.forces], of = (k: string) => all.find((f) => f.kind === k)!;
  const lay = (side: Side, kinds: string[]): void => {
    t[side].forces = kinds.map((k, i) => ({ ...of(k), corps: (side === 'att' ? 100 : 200) + i, nat: t[side].nat, share: 1 / kinds.length, dug: false, kit: k === 'inf' ? kit[side] ?? undefined : undefined })) as typeof t.att.forces;
  };
  lay('att', att); lay('def', def);
  const b = new LandBattle(t) as Sim;
  b.pierce = true;
  b.style = { att: null, def: null };
  set?.(b);
  const blocks = (side: Side, kinds: string[]): LandUnit[] => { const us = b.units.filter((u: LandUnit) => u.side === side); return kinds.map((k) => us.splice(us.findIndex((u: LandUnit) => u.kind === k), 1)[0]); };
  const st = { b, att: blocks('att', att), def: blocks('def', def) };
  for (const u of [...st.att, ...st.def]) { expect(u).toBeDefined(); u.order = null; delete u.reserve; }
  // (each corps is one block here: the rest of it is not on the field)
  for (const u of b.units) if (![...st.att, ...st.def].includes(u)) u.state = 'gone';
  return st;
}
const put = (u: LandUnit, x: number, y: number): void => { u.x = x; u.y = y; u.home = [x, y]; };
/** Two blocks in a fight with each other. */
const fighting = (u: LandUnit, t: LandUnit): void => { u.engaged = t.id; t.engaged = u.id; };
const target = (u: LandUnit): number | undefined => (u.order?.kind === 'attack' ? u.order.target : undefined);

describe('guns onto the tanks', () => {
  /** The defence: a gun, and two blocks on foot, one against a tank block and one against foot. */
  const scene = (set?: (b: Sim) => void): Stage => {
    const s = stage(['arm', 'inf', 'arm'], ['art', 'inf', 'inf'], { def: SAMPLE_KIT }, set), [tank, foot, far] = s.att, [gun, one, two] = s.def;
    put(gun, 1500, 1900); put(one, 1300, 1300); put(two, 1700, 1300);
    put(tank, 1300, 1150); put(foot, 1700, 1150); put(far, 2100, 600);
    fighting(one, tank); fighting(two, foot);
    return s;
  };
  it("a gun with her in reach fires on the tank block its side's foot is fighting, whoever stands nearer, and lets her go when she is done", () => {
    const { b, att, def } = scene();
    expect(b.gap(def[0], att[0])).toBeLessThan(reachOf(def[0]));
    thinkFor(b, 'def');
    expect(def[0].aim).toBe(att[0].id);
    att[0].state = 'routing'; def[1].engaged = undefined; att[0].engaged = undefined;
    thinkFor(b, 'def');
    expect(def[0].aim).toBeUndefined();
    expect(b.tankAims.size).toBe(0);
  });
  it('the worst worn of the foot she could break is helped first', () => {
    const { b, att, def } = scene();
    put(att[2], 1700, 1150); put(att[1], 2100, 600); att[1].engaged = undefined; fighting(def[2], att[2]);
    def[2].str = def[2].str0 * 0.5;
    thinkFor(b, 'def');
    expect(def[0].aim).toBe(att[2].id);
  });
  it('never a tank out of its reach, one nobody has found, or one that only tanks are fighting', () => {
    for (const [what, set] of [
      ['reach', (s: Stage) => put(s.def[0], 1500, 1150 + reachOf(s.def[0]) + 800)],
      ['hidden', (s: Stage) => { s.att[0].hid = true; }],
      ['nobody', (s: Stage) => { s.def[1].engaged = undefined; s.att[0].engaged = undefined; }],
    ] as [string, (s: Stage) => void][]) {
      const s = scene();
      set(s);
      thinkFor(s.b, 'def');
      expect(s.def[0].aim, what).toBeUndefined();
    }
  });
  it("on the player's side, handed over, an aim he gave stands", () => {
    const { b, att, def } = scene((x) => { x.ticket.def.human = true; });
    def[0].aim = att[1].id;
    thinkFor(b, 'def');
    expect(def[0].aim).toBe(att[1].id);
  });
  it('not with the rule off, nor with the staffs told to leave it', () => {
    for (const set of [(b: Sim) => { b.pierce = false; }, (b: Sim) => { b.pierceStaff = false; }]) {
      const { b, def } = scene(set);
      thinkFor(b, 'def');
      expect(def[0].aim).toBeUndefined();
    }
  });
});

describe('riflemen in their lane', () => {
  const scene = (kit: ForceKit | null, set?: (b: Sim) => void): Stage => {
    const s = stage(['inf'], ['arm', 'inf'], { att: kit }, set);
    put(s.att[0], 1500, 500); put(s.def[0], 1500, 1500); put(s.def[1], 1500 + LAND.quiet - 20, 1500);
    return s;
  };
  it('with nothing that pierces armour they go for the foot beside her, not for the tanks before them', () => {
    const { b, att, def } = scene(null);
    thinkFor(b, 'att');
    expect(target(att[0])).toBe(def[1].id);
  });
  it('with armour piercing guns they stand to the tanks; so too with the rule off, and where nothing else is near', () => {
    for (const s of [scene(SAMPLE_KIT), scene(null, (b) => { b.pierce = false; }), scene(null, (b) => { b.pierceStaff = false; })]) {
      thinkFor(s.b, 'att');
      expect(target(s.att[0])).toBe(s.def[0].id);
    }
    const s = scene(null);
    put(s.def[1], 1500 + LAND.quiet + 20, 1500);
    thinkFor(s.b, 'att');
    expect(target(s.att[0])).toBe(s.def[0].id);
  });
});

describe('a reserve goes where it is wanted', () => {
  /** Foot struck hardest by foot, foot struck less by tanks; the reserve is a block of the kind given. */
  const sent = (kind: string, set?: (b: Sim) => void): { to?: number; tank: number; foot: number } => {
    const { b, att, def } = stage(['inf', 'arm'], ['inf', 'inf', kind], {}, set), [foot, tank] = att, [one, two, held] = def;
    put(one, 1200, 1300); put(two, 1800, 1300); put(held, 1500, 1900);
    put(foot, 1200, 1150); put(tank, 1800, 1150);
    fighting(one, foot); fighting(two, tank);
    one.str = one.str0 * 0.7; held.reserve = 'held';
    thinkFor(b, 'def');
    return { to: target(held), tank: tank.id, foot: foot.id };
  };
  it('tanks against the tanks, foot against the foot, though another stretch is struck harder', () => {
    const arm = sent('arm'), inf = sent('inf');
    expect(arm.to).toBe(arm.tank);
    expect(inf.to).toBe(inf.foot);
  });
  it('told to leave it, both go where the line is struck hardest', () => {
    for (const k of ['arm', 'inf']) { const r = sent(k, (b) => { b.pierceStaff = false; }); expect(r.to).toBe(r.foot); }
  });
});

describe('riflemen in their works', () => {
  /** A block on foot with a wavering one before it, and a tank block near enough that one to cover it, or not. */
  const out = (kit: ForceKit | null, near: boolean, set?: (b: Sim) => void): boolean => {
    const { b, att, def } = stage(['inf', 'arm'], ['inf'], { def: kit }, set);
    put(def[0], 1500, 1300); put(att[0], 1500, 1100); put(att[1], near ? 1650 : 2600, near ? 1000 : 300);
    att[0].state = 'wavering';
    thinkFor(b, 'def');
    return target(def[0]) === att[0].id;
  };
  it('with nothing that stops a tank they do not step out under her guns, and do where none is near', () => {
    expect(out(null, true)).toBe(false);
    expect(out(null, false)).toBe(true);
    expect(out(SAMPLE_KIT, true)).toBe(true);
    expect(out(null, true, (b) => { b.pierceStaff = false; })).toBe(true);
  });
});

describe('where to attack', () => {
  /** The first block of the main effort, of a line of one tank block and one on foot that score alike otherwise. */
  const main = (tank: number, kit: ForceKit | null, set?: (b: Sim) => void): string => {
    const { b, def } = stage(['inf', 'inf', 'inf'], ['arm', 'inf'], { att: kit }, (x) => { x.style.att = { ...STYLED }; set?.(x); });
    put(def[0], 1200, 1500); put(def[1], 1800, 1500);
    b.field.ground.fill(GROUNDS.indexOf('open'));
    def[1].power0 = 100; def[0].power0 = 100 / tank; def[1].str = def[1].str0; def[0].str = def[0].str0;
    thinkFor(b, 'att');
    return b.unit(b.plan.att.main[0]).kind;
  };
  it('a stretch held by tanks is harder by what the army lacks against them', () => {
    // A tank block a tenth lighter is the softer spot, till the army has little that stops her.
    expect(main(1.1, SAMPLE_KIT)).toBe('arm');
    expect(main(1.1, null)).toBe('inf');
    expect(main(1.1, null, (b) => { b.pierceStaff = false; })).toBe('arm');
    expect(main(1.6, null)).toBe('arm');
  });
});
/** A methodical staff's numbers, as a battle with a style on its ticket has them. */
const STYLED = (() => { const b = new LandBattle(sampleTicket('plains', 1.2, { seed: 13, style: { att: 'methodical' } })) as Sim; return b.style.att; })();

describe('whole battles', () => {
  const fight = (tanks: boolean, set: (b: Sim) => void, seed = 13): { b: Sim; sig: string } => {
    const t = sampleTicket('plains', 1.2, { seed, kit: { att: null, def: SAMPLE_KIT } });
    if (!tanks) for (const s of ['att', 'def'] as Side[]) t[s].forces = t[s].forces.filter((f) => f.kind !== 'arm');
    const b = new LandBattle(t) as Sim;
    b.ai.att = b.ai.def = true; b.pierce = true;
    set(b);
    runOut(b);
    return { b, sig: JSON.stringify([b.over, b.t, b.units.map((u: LandUnit) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.aim ?? null])]) };
  };
  it('with no tanks on the field nothing moves', () => {
    expect(fight(false, () => {}).sig).toBe(fight(false, (b) => { b.pierceStaff = false; }).sig);
  }, LONG);
  it('with the rule off nothing moves', () => {
    expect(fight(true, (b) => { b.pierce = false; }).sig).toBe(fight(true, (b) => { b.pierce = false; b.pierceStaff = false; }).sig);
  }, LONG);
  it('the same battle twice, and no thought draws a die', () => {
    expect(fight(true, () => {}).sig).toBe(fight(true, () => {}).sig);
    const { b } = stage(['arm', 'inf'], ['art', 'inf']);
    let drawn = 0;
    const next = b.rng.next.bind(b.rng);
    b.rng.next = () => { drawn++; return next(); };
    thinkFor(b, 'def'); thinkFor(b, 'att');
    expect(drawn).toBe(0);
  }, LONG);
});
