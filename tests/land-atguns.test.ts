// Anti-tank guns of their own (release 2; Brian, 23 December 2026, 14:05Z: "also dont forget anti tank cannon
// placements", "generals can place them in the starting deployment phase if they have them", 14:06Z: "if their crews get
// killed then the anti tank gun is out of action"; LAND.atguns, withAtGuns). These tests hold that only an army that has
// the guns brings them, carved from its own corps (the card's odds stand); that off, the battle is as it was; that he and
// the computer both place theirs before the clock starts, the computer's by the map alone; that they hide, hold their fire
// till the tanks are near and take tanks first; and that a gun falls silent once its crew is dead.
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, PRACTICE_GROUNDS, practiceTicket, reachOf, withAtGuns } from '../src/battle/land';
import { ARMOUR, atGunOf } from '../src/battle/land/armour';
import { LiveBattle, liveTicket } from '../src/battle/land/live';
import { ownTeams } from '../src/battle/land/own-teams';
import type { FieldTicket, ForceTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land';

type T = FieldTicket<LandPlace>;
const ground = (terrain: string) => PRACTICE_GROUNDS.find((p) => p.terrain === terrain)!;
/** A practice battle, the attack with tanks, whose foot has (or has not) researched anti-tank guns. */
const ticket = (terrain = 'plains', seed = 3, guns: Record<Side, boolean> = { att: true, def: true }): T => {
  const t = practiceTicket(ground(terrain), { seed, nat: { att: 'SOV', def: 'GER' } });
  const kit = (f: ForceTicket, on: boolean): ForceTicket => ({ ...f, kit: { ...f.kit, atGuns: on } });
  const att = t.att.forces.map((f, i) => (i === 0 ? { ...f, kind: 'arm' } : f));
  return { ...t, att: { ...t.att, forces: att.map((f) => kit(f, guns.att)) }, def: { ...t.def, forces: t.def.forces.map((f) => kit(f, guns.def)) } };
};
const OPTS = { atguns: true, sight: true, ownkit: true, pierce: true, armour: true } as const;
const SIDES = ['att', 'def'] as const;
const sum = (t: T, s: Side, k: 'share' | 'men'): number => t[s].forces.reduce((a, f) => a + f[k], 0);
const batteries = (b: LandBattle, s?: Side) => b.units.filter((u) => u.team === 'atg' && (!s || u.side === s));

describe('anti-tank guns: who has them', () => {
  it('carves the batteries out of the corps that have the guns, so each side counts what it counted', () => {
    const t0 = ticket(), t1 = withAtGuns(t0);
    for (const s of SIDES) {
      expect(sum(t1, s, 'share')).toBeCloseTo(sum(t0, s, 'share'), 9);
      expect(Math.abs(sum(t1, s, 'men') - sum(t0, s, 'men'))).toBeLessThanOrEqual(t1[s].forces.length);
      const atg = t1[s].forces.filter((f) => f.kind === 'atg');
      expect(atg.length).toBeGreaterThanOrEqual(1);
      expect(atg.length).toBeLessThanOrEqual(LAND.atguns.most);
      for (const f of atg) expect(t0[s].forces.some((g) => g.corps === f.corps && LAND.atguns.kinds.includes(g.kind))).toBe(true);
    }
  });

  it('gives none to an army that has not researched them', () => {
    const t1 = withAtGuns(ticket('plains', 3, { att: true, def: false }));
    expect(t1.att.forces.some((f) => f.kind === 'atg')).toBe(true);
    expect(t1.def.forces.some((f) => f.kind === 'atg')).toBe(false);
  });

  it('draws and weighs each army\'s own gun by what its kit has come to', () => {
    expect(atGunOf('GER', 1941)).toBe('AntiTankGun');
    expect(atGunOf('GER', 1942)).toBe('Pak40');
    expect(atGunOf('SOV', 1943)).toBe('ZiS3');
    expect(atGunOf('USA', 1944)).toBe('AntiTankGun');
    for (const m of ['AntiTankGun', 'Pak40', 'ZiS3']) expect(ARMOUR.models[m], m).toBeDefined();
    const live = new LiveBattle(ticket(), null, { ...OPTS, kitYears: { GER: 1943, SOV: 1943 } });
    const blocks = (live.header() as unknown as { blocks: { team?: string; nat: string; model: string | null }[] }).blocks.filter((x) => x.team === 'atg');
    expect(blocks.map((x) => x.model).sort()).toEqual(blocks.map((x) => (x.nat === 'GER' ? 'Pak40' : 'ZiS3')).sort());
    expect(blocks.length).toBeGreaterThanOrEqual(2);
  });

  it('is off unless asked, and with it off the battle is the one it was', () => {
    const run = (o: object): string => {
      const live = new LiveBattle(ticket(), null, { ...OPTS, ...o });
      for (let i = 0; i < 1500; i++) live.sim.step();
      return JSON.stringify(live.sim.units.map((u) => [u.id, u.x, u.y, u.str, u.mor, u.state]));
    };
    const { atguns: _on, ...without } = OPTS;
    const plain = new LiveBattle(ticket(), null, without);
    expect(batteries(plain.sim)).toHaveLength(0);
    for (let i = 0; i < 1500; i++) plain.sim.step();
    expect(run({ atguns: false })).toBe(JSON.stringify(plain.sim.units.map((u) => [u.id, u.x, u.y, u.str, u.mor, u.state])));
    expect(batteries(new LiveBattle(ticket(), null, { ...OPTS, hide: false }).sim)).toHaveLength(0);
  });
});

describe('anti-tank guns: placed before the battle', () => {
  it('lets the player put his where he wants them on his own ground before the clock starts, and nowhere else', () => {
    const t = ticket(), live = new LiveBattle({ ...t, def: { ...t.def, human: true } }, null, { ...OPTS, me: 'def', setup: true });
    const b = live.sim, gun = batteries(b, 'def')[0], z = b.field.zones.def;
    let put = 0;
    for (let x = z[0] + 60; x < z[2] - 60; x += 75) for (let y = z[1] + 30; y < z[3] - 30; y += 40) {
      if (b.placeWhy(gun, x, y) !== null) continue;
      expect(live.place(gun.id, x, y)).toBe(true);
      expect([gun.x, gun.y]).toEqual([x, y]);
      put++;
    }
    expect(put).toBeGreaterThan(5);
    const at = [gun.x, gun.y];
    expect(live.place(gun.id, (z[0] + z[2]) / 2, b.field.zones.att[1] + 50)).toBe(false);
    expect([gun.x, gun.y]).toEqual(at);
    // The computer's staff never moves the ones he placed.
    expect(live.begin()).toBe(true);
    for (let i = 0; i < 20; i++) b.step();
    expect(Math.hypot(gun.x - at[0], gun.y - at[1])).toBeLessThan(5);
  });

  it('the computer places its own by the map, never by where the enemy stands', () => {
    const spots = (shift: number): number[][] => {
      const live = new LiveBattle(ticket('forest', 5), null, OPTS), b = live.sim;
      for (const u of b.units) if (u.side === 'att') u.x += shift;
      b.step();
      return batteries(b, 'def').map((u) => [Math.round(u.x), Math.round(u.y)]);
    };
    expect(spots(0).length).toBeGreaterThan(0);
    expect(spots(120)).toEqual(spots(0));
  });

  it('hides them where there is cover, and their first shot is at a tank inside its held range', () => {
    let hid = 0, first = 0;
    for (const terrain of ['plains', 'forest', 'hills']) for (const seed of [3, 5, 8]) {
      const live = new LiveBattle(ticket(terrain, seed), null, OPTS), b = live.sim;
      const B = b as unknown as { drill: unknown; blow(u: object, e: object, ...r: unknown[]): unknown }, blow = B.blow.bind(b);
      B.drill = null; // (the fight alone)
      // (a battery is found as it fires, so whether it lay hidden is read before the step)
      let lay = new Set<number>();
      B.blow = (u, e, ...r) => {
        const g = u as (typeof b.units)[number], x = e as (typeof b.units)[number];
        if (g.team === 'atg' && lay.delete(g.id)) { first++; expect(b.gap(g, x)).toBeLessThanOrEqual((x.kind === 'arm' || x.kind === 'mot' ? LAND.atguns.hold.wheels : LAND.atguns.hold.foot) + 1); }
        return blow(u, e, ...r);
      };
      b.step();
      hid += batteries(b).filter((u) => u.hid).length;
      for (let i = 0; i < 6000 && !b.over; i++) { lay = new Set(batteries(b).filter((u) => u.hid && u.order?.kind !== 'attack' && u.aim === undefined).map((u) => u.id)); b.step(); }
    }
    expect(hid).toBeGreaterThan(6);
    expect(first).toBeGreaterThan(3);
  }, 240_000);
});

describe('anti-tank guns: in the fight', () => {
  it('takes a tank block before one on foot at the same distance', () => {
    const live = new LiveBattle(ticket(), null, OPTS), b = live.sim, gun = batteries(b, 'def')[0];
    const tank = b.units.find((u) => u.side === 'att' && u.kind === 'arm')!, foot = b.units.find((u) => u.side === 'att' && u.kind === 'inf')!;
    b.step();
    gun.hid = undefined; gun.face = Math.PI;
    for (const u of b.units) if (u.side === 'att') { u.hid = undefined; u.y = gun.y - 3 * reachOf(gun); }
    [tank.x, tank.y] = [gun.x + 40, gun.y - 420];
    [foot.x, foot.y] = [gun.x - 40, gun.y - 300];
    const aimed = (b as unknown as { targetOf(u: object, m: boolean): { id: number } | null }).targetOf(gun, false);
    expect(aimed?.id).toBe(tank.id);
  });

  it('a gun whose crew is dead is out of action: it stands silent while the others fire', () => {
    const live = new LiveBattle(ticket(), null, { ...OPTS, platoons: true }), b = live.sim, gun = batteries(b, 'def')[0];
    const B = b as unknown as { suffer(t: object, d: number, n: number, from: [object, number][]): void };
    const foe = b.units.find((u) => u.side === 'att' && u.kind === 'inf')!, dead = new Set<number>(), shots = new Map<number, number>();
    let last = -1, silent = 0, side = 0;
    for (let i = 0; i < 1600 && !b.over && gun.str > 0.02; i++) {
      // The enemy's foot stand in front of it, and hurt it a little each second.
      foe.x = gun.x + 60; foe.y = gun.y - 260; foe.hid = undefined; gun.mor = 1; foe.str = foe.str0;
      b.step();
      if (i % 10 === 0) B.suffer(gun, 0.012 * gun.power0, 0, [[foe, 0.012 * gun.power0]]);
      const men = live.drill.squad(gun.id)!.men, guns = men.filter((m) => m.role === 'gun');
      const crew = (k: number) => men.filter((m) => m.j !== undefined && m.fell === undefined && (m.sec ?? m.k) === k).length;
      for (const g of guns) {
        if (g.shot !== undefined && g.shot !== shots.get(g.k)) { shots.set(g.k, g.shot); expect(dead.has(g.k), `gun ${g.k} fires with its crew dead`).toBe(false); }
        if (g.hasSec && crew(g.k) === 0 && !dead.has(g.k)) dead.add(g.k);
      }
      // (gun by gun: never two crews both part gone, but for the man who falls between two)
      side = Math.max(side, guns.filter((g) => !dead.has(g.k) && crew(g.k) < 5).length);
      const out = guns.filter((g) => g.fell !== undefined).length;
      if (out > last) { last = out; silent = Math.max(silent, guns.filter((g) => g.fell !== undefined && g.pose === 'deployed').length); }
    }
    expect(shots.size).toBe(3);
    expect(dead.size).toBeGreaterThanOrEqual(2);
    expect(side).toBeLessThanOrEqual(1);
    // Out of action they stand where they stood; a tank's or a gun's shell may have wrecked one as well.
    expect(last).toBeGreaterThanOrEqual(2);
    expect(silent).toBeGreaterThanOrEqual(1);
  }, 240_000);
});

describe('anti-tank guns beside the machine gun and mortar teams', () => {
  it('stand on one field with them, each carved from the same corps, and a side still counts what it counted', () => {
    const t0 = ticket(), t1 = ownTeams(t0).ticket, t2 = withAtGuns(t1);
    for (const s of SIDES) {
      expect(sum(t2, s, 'share')).toBeCloseTo(sum(t0, s, 'share'), 9);
      expect(Math.abs(sum(t2, s, 'men') - sum(t0, s, 'men'))).toBeLessThanOrEqual(t2[s].forces.length);
      for (const kind of ['mg', 'mor', 'atg']) expect(t2[s].forces.some((f) => f.kind === kind), `${s} ${kind}`).toBe(true);
    }
    // (the switches as the 3D game sets them: the teams work only with the two rules before them)
    const live = liveTicket(t1, { me: null, ...OPTS, stand: true, facing: true, teams: true, teamwork: true });
    const arms = (s: Side): string[] => [...new Set(live.sim.units.filter((u) => u.side === s && u.team).map((u) => u.team as string))].sort();
    expect(arms('att')).toEqual(['atg', 'mg', 'mor']);
    expect(arms('def')).toEqual(['atg', 'mg', 'mor']);
    const fired = new Set<string>();
    while (!live.sim.over && live.sim.t < 900) {
      live.sim.step();
      for (const u of live.sim.units) if (u.team) for (const m of live.drill!.squad(u.id)?.men ?? []) if (m.pose === 'fire') fired.add(`${u.side} ${u.team}`);
    }
    expect(live.sim.over).toBeTruthy();
    // Every kind is seen at work before the day is out, on the side the attack comes to at least.
    for (const k of ['def mg', 'def mor', 'def atg']) expect(fired, k).toContain(k);
  });
});
