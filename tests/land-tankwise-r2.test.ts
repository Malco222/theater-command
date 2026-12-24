// The general plans around tanks (release 2; LandBattle.tankwise, src/battle/land/stafftanks.ts, whose head says whose
// job it was built on; shipped on since Brian's yes of 24 December 2026, card "Teach the computer's army to plan around
// tanks rifles can't hurt?"). These tests hold that the rules have it off unless asked, and that off, or on without the rule it
// reads (only anti-tank weapons take a tank), a battle is the battle it was; that on, foot with little that stops a
// tank takes a block of their line that is no tank from further along it, an attack's pinning tanks take the tank
// block that foot was sent away from, and a defence's idle tanks go to an enemy tank block in a fight with their foot
// and come home after; and that no habit reads an enemy block its side has not found.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, PRACTICE_GROUNDS, practiceTicket } from '../src/battle/land';
import { thinkFor } from '../src/battle/land/ai';
import { LiveBattle } from '../src/battle/land/live';
import { answerTanks, footElsewhere, tankwise, tanksForTanks, TANKWISE } from '../src/battle/land/stafftanks';
import type { FieldTicket, ForceTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land';

type T = FieldTicket<LandPlace>;
type U = LandBattle['units'][number];
const ground = (terrain: string) => PRACTICE_GROUNDS.find((p) => p.terrain === terrain)!;
/**
 * A practice battle with tanks on both sides (the attack's third corps, the defence's second), the foot of both
 * without anti-tank guns or launchers in its kit, as most armies' is in 1939: the early small guns alone, which is
 * little that stops a tank (LAND.pierce.guns.without under LAND.pierce.shy).
 */
const ticket = (terrain = 'plains', seed = 3): T => {
  const t = practiceTicket(ground(terrain), { seed, nat: { att: 'SOV', def: 'GER' } });
  const bare = (f: ForceTicket): ForceTicket => ({ ...f, kit: { ...f.kit, atGuns: false, atHand: false, atTd: false } });
  return { ...t, att: { ...t.att, forces: t.att.forces.map(bare) }, def: { ...t.def, forces: t.def.forces.map((f, i) => bare(i === 1 ? { ...f, kind: 'arm' } : f)) } };
};
const OPTS = { sight: true, pierce: true, armour: true, longshot: true } as const;
const open = (t: T, o: object = {}): LandBattle => {
  const b = new LiveBattle(t, null, { ...OPTS, ...o }).sim;
  (b as unknown as { drill: unknown }).drill = null; // (the fight alone)
  return b;
};
const alive = (u: U): boolean => u.state !== 'gone' && u.state !== 'withdrawn' && u.state !== 'routing';
const isFoot = (u: U): boolean => !u.team && LAND.pierce.foot.includes(u.kind);
const tanks = (b: LandBattle, side: Side): U[] => b.units.filter((u) => u.side === side && u.kind === 'arm' && !u.team);
const foot = (b: LandBattle, side: Side): U[] => b.units.filter((u) => u.side === side && isFoot(u));
/** Every block found, still and with the bare kit, so a test lays the field itself. */
const still = (b: LandBattle): void => {
  for (const u of b.units) {
    delete u.hid; u.order = null; u.path = []; delete u.engaged; delete u.aim; delete u.waits; delete u.reserve;
    if (isFoot(u)) u.kit = { ...u.kit, atGuns: false, atHand: false, atTd: false };
  }
};
const put = (u: U, x: number, y: number): void => { u.x = x; u.y = y; };
const away = (b: LandBattle, side: Side, keep: U[]): void => { for (const u of b.units) if (u.side === side && !keep.includes(u)) put(u, u.x, side === 'att' ? 40 : b.field.h - 40); };
/** The battle told as its blocks at the end. */
const told = (b: LandBattle): string => `${b.t.toFixed(1)} ${b.units.map((u) => `${u.id}:${u.x.toFixed(1)},${u.y.toFixed(1)},${u.str.toFixed(3)},${u.state}`).join(' ')}`;
const fight = (b: LandBattle, steps = 60000): LandBattle => { for (let i = 0; i < steps && !b.over; i++) b.step(); return b; };

describe('the general plans around tanks: the switch', () => {
  it('is off unless asked, needs the rule it reads, and off calls no tank out', () => {
    const b = open(ticket());
    expect(b.tankwise).toBe(false);
    expect(tankwise(b, 'att') || tankwise(b, 'def')).toBe(false);
    fight(b, 2500);
    expect(b.tankCalls.size).toBe(0);
    const on = open(ticket(), { tankwise: true });
    expect(tankwise(on, 'att') && tankwise(on, 'def')).toBe(true);
    // (a measuring tool's one side, and its staffs that do not read what stops a tank)
    on.tankwiseOnly = 'def';
    expect(tankwise(on, 'att')).toBe(false);
    expect(tankwise(on, 'def')).toBe(true);
    on.tankwiseOnly = null; on.pierceStaff = false;
    expect(tankwise(on, 'def')).toBe(false);
    // (without "only anti-tank weapons take a tank" there is nothing to plan around)
    expect(tankwise(open(ticket(), { tankwise: true, pierce: false }), 'att')).toBe(false);
  }, 120_000);

  it('on without the rule it reads, the battle is the battle it was to the last block', () => {
    const was = told(fight(open(ticket(), { pierce: false })));
    expect(told(fight(open(ticket(), { pierce: false, tankwise: true })))).toBe(was);
  }, 240_000);
});

describe('the general plans around tanks: foot with little that stops a tank', () => {
  it('takes a block of their line that is no tank from further along it, the nearest, and none its side has not found', () => {
    const b = open(ticket(), { tankwise: true });
    still(b);
    const u = foot(b, 'att')[0], [tank] = tanks(b, 'def'), [g1, g2] = foot(b, 'def');
    put(u, 600, 500); put(tank, 600, 1200); put(g1, 1500, 1200); put(g2, 2300, 1200);
    const foes = [tank, g1, g2];
    expect(footElsewhere(b, u, foes)).toBe(g1);
    // (not found: the staff's list leaves it out, and the next along is taken)
    g1.hid = true;
    expect(footElsewhere(b, u, foes.filter((f) => !f.hid))).toBe(g2);
    // (only tanks found: it takes the tank block, as it did)
    expect(footElsewhere(b, u, [tank])).toBeNull();
    // (their guns and teams are no block of their line)
    const gun = b.units.find((f) => f.side === 'def' && f.kind === 'art');
    if (gun) expect(footElsewhere(b, u, [tank, gun])).toBeNull();
    // (off: the older reading, its own lane alone)
    b.tankwise = false;
    expect(footElsewhere(b, u, foes)).toBeNull();
  });

  it('over whole battles is ordered at a tank for less of the time while a block that is none stands found', () => {
    /** Seconds the attack's foot was ordered at a tank block while a found block of their line that is none stood. */
    const watch = (on: boolean, seed: number): number => {
      const b = open(ticket('plains', seed), on ? { tankwise: true } : {});
      let secs = 0, next = 0;
      for (let i = 0; i < 60000 && !b.over; i++) {
        b.step();
        if (b.t < next) continue;
        next = b.t + 1;
        const theirs = b.units.filter((f) => f.side === 'def' && alive(f) && !f.hid);
        if (!theirs.some((f) => isFoot(f))) continue;
        for (const u of foot(b, 'att')) {
          if (!alive(u) || u.order?.kind !== 'attack') continue;
          const t = u.order.target === undefined ? undefined : b.unit(u.order.target);
          if (t && t.kind === 'arm' && !t.team) secs++;
        }
      }
      return secs;
    };
    let off = 0, on = 0;
    for (const seed of [3, 5, 8]) { off += watch(false, seed); on += watch(true, seed); }
    expect(off).toBeGreaterThan(0);
    expect(on).toBeLessThan(off * 0.6);
  }, 480_000);
});

describe('the general plans around tanks: an attack\'s tanks take the tanks', () => {
  it('a pinning tank block takes the found tank block its foot was sent away from, once, and only where that foot is shy of her', () => {
    const b = open(ticket(), { tankwise: true });
    still(b);
    const [u, other] = tanks(b, 'att'), partner = foot(b, 'att')[0], [tank] = tanks(b, 'def'), g = foot(b, 'def')[0];
    put(u, 600, 500); put(partner, 700, 500); put(tank, 650, 1200); put(g, 1500, 1200);
    partner.order = { kind: 'attack', target: g.id, x: g.x, y: g.y };
    const foes = [tank, g];
    expect(tanksForTanks(b, 'att', u, partner, foes)).toBe(tank);
    // (one of its side's blocks is at her already: it goes with its foot as it did)
    if (other) {
      other.order = { kind: 'attack', target: tank.id, x: tank.x, y: tank.y };
      expect(tanksForTanks(b, 'att', u, partner, foes)).toBeNull();
      other.order = null;
    }
    // (out of its lane, LAND.quiet across the field)
    put(tank, 600 + LAND.quiet + 50, 1200);
    expect(tanksForTanks(b, 'att', u, partner, foes)).toBeNull();
    put(tank, 650, 1200);
    // (not found)
    tank.hid = true;
    expect(tanksForTanks(b, 'att', u, partner, foes)).toBeNull();
    delete tank.hid;
    // (its foot has the guns for her: nothing to take over)
    partner.kit = { ...partner.kit, atGuns: true };
    expect(tanksForTanks(b, 'att', u, partner, foes)).toBeNull();
    // (and lorried foot is no tank block)
    partner.kit = { ...partner.kit, atGuns: false };
    expect(tanksForTanks(b, 'att', partner, null, foes)).toBeNull();
  });
});

describe('the general plans around tanks: a defence\'s tanks answer tanks', () => {
  /** A defending tank block at its place, a block of its foot 300 m along the line in a fight with an attacking tank block. */
  const laid = (): { b: LandBattle; u: U; own: U; tank: U; foes: U[] } => {
    const b = open(ticket(), { tankwise: true });
    still(b);
    const [u] = tanks(b, 'def'), own = foot(b, 'def')[0], [tank] = tanks(b, 'att');
    away(b, 'att', [tank]);
    u.home = [1000, 1400]; put(u, 1000, 1400);
    put(own, 1300, 1350); put(tank, 1300, 1180);
    own.engaged = tank.id; tank.engaged = own.id;
    return { b, u, own, tank, foes: b.units.filter((f) => f.side === 'att' && alive(f)) };
  };
  const open1 = (): boolean => false;

  it('an idle tank block goes at the tank block fighting its foot, stays on that errand, and is sent home when it is over', () => {
    const { b, u, own, tank, foes } = laid();
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(true);
    expect(u.order).toMatchObject({ kind: 'attack', target: tank.id });
    expect(b.tankCalls.get(u.id)).toBe(tank.id);
    // (still hers while the fight lasts, with no second order given)
    const order = u.order;
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(true);
    expect(u.order).toBe(order);
    // (in a fight of its own with her, its foot out of it: it holds her as its foot did)
    delete own.engaged; tank.engaged = u.id; u.engaged = tank.id;
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(true);
    // (she has left the fight: the errand is over and it goes back to where it was drawn up)
    delete tank.engaged; delete u.engaged;
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(false);
    expect(b.tankCalls.has(u.id)).toBe(false);
    expect(u.order).toMatchObject({ kind: 'move', x: 1000, y: 1400 });
  });

  it('not for a tank its side has not found, one beyond its call or behind the defence\'s bar, nor with an enemy before it', () => {
    let { b, u, tank, foes } = laid();
    tank.hid = true;
    expect(answerTanks(b, 'def', u, foes.filter((f) => !f.hid), open1)).toBe(false);
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(false);
    ({ b, u, tank, foes } = laid());
    expect(answerTanks(b, 'def', u, foes, () => true)).toBe(false);
    u.home = [1300 - TANKWISE.answer.call - 100, 1180]; put(u, u.home[0], u.home[1]);
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(false);
    ({ b, u, tank, foes } = laid());
    const near = foot(b, 'att')[0];
    put(near, u.x, u.y - TANKWISE.answer.clear + 60);
    expect(b.gap(u, near)).toBeLessThanOrEqual(TANKWISE.answer.clear);
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(false);
    expect(b.tankCalls.size).toBe(0);
    expect(u.order).toBeNull();
  });

  it('never the held reserve, a block in a fight or under orders, nor foot; and two tank blocks share two fights', () => {
    const { b, u, own, tank, foes } = laid();
    u.reserve = 'held';
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(false);
    delete u.reserve;
    u.order = { kind: 'move', x: 900, y: 1400 };
    expect(answerTanks(b, 'def', u, foes, open1)).toBe(false);
    u.order = null;
    expect(answerTanks(b, 'def', own, foes, open1)).toBe(false);
    // (a second fight, and a second tank block of the defence: one goes to each)
    const second = tanks(b, 'att')[1], own2 = foot(b, 'def')[1], u2 = tanks(b, 'def')[1] ?? null;
    if (second && own2) {
      put(own2, 700, 1350); put(second, 700, 1180);
      own2.engaged = second.id; second.engaged = own2.id;
      const both = b.units.filter((f) => f.side === 'att' && alive(f));
      expect(answerTanks(b, 'def', u, both, open1)).toBe(true);
      const first = b.tankCalls.get(u.id)!;
      if (u2) {
        u2.home = [1000, 1450]; put(u2, 1000, 1450);
        expect(answerTanks(b, 'def', u2, both, open1)).toBe(true);
        expect(b.tankCalls.get(u2.id)).not.toBe(first);
      }
    }
  });

  it('through the staff\'s own thinking: the defence calls the block out with the rule on, and leaves it standing with it off', () => {
    for (const on of [true, false]) {
      const { b, u, tank } = laid();
      b.tankwise = on;
      thinkFor(b, 'def');
      if (on) expect(u.order).toMatchObject({ kind: 'attack', target: tank.id });
      else expect(u.order).toBeNull();
      expect(b.tankCalls.has(u.id)).toBe(on);
    }
  });

  it('in whole battles calls tanks out with the rule on, and the battles still end', () => {
    let calls = 0;
    for (const seed of [1, 4, 10]) {
      const b = open(ticket('desert', seed), { tankwise: true });
      const seen = new Set<number>();
      for (let i = 0; i < 60000 && !b.over; i++) { b.step(); for (const id of b.tankCalls.keys()) seen.add(id); }
      expect(b.over).toBeTruthy();
      calls += seen.size;
    }
    expect(calls).toBeGreaterThan(0);
  }, 480_000);
});

// ---- The 3D game's side (Unreal-only files, read as text: they cannot be built here) -----------------------------------

describe("the 3D game's side", () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
  it('one row on the Battle rules card, shipped on since Brian\'s yes of 24 December, and passed by the bridge to the rules', () => {
    expect(src('Battle/LandLive.cpp')).toMatch(/\{ TEXT\("tankwise"\), TEXT\("The general plans around tanks"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoTankwise"\), false, TEXT\("TheaterLandRuleTankwise"\) \}/);
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("tankwise"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("tankwise"\), true, TEXT\("ON from the next update of his game \(Brian 24 Dec 05:17Z, /);
    const bridge = readFileSync('unreal/TheaterCommand/Rules/land-bridge.ts', 'utf8');
    expect(bridge).toContain('tankwise: opts?.tankwise === true');
    expect(bridge).toContain('tankwise: o.tankwise === true');
    expect(new LiveBattle(ticket(), null, { ...OPTS, tankwise: true }).sim.tankwise).toBe(true);
    expect(new LiveBattle(ticket(), null, { ...OPTS }).sim.tankwise).toBe(false);
  });
});
