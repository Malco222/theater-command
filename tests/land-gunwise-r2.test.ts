// The general uses his guns well (release 2; LandBattle.gunwise, src/battle/land/staffguns.ts, whose head says whose go
// it was built on). These tests hold that the rule is off unless asked and then no habit gives an order;
// that on, an attack's machine-gun teams and batteries come on with their foot, fire for more of the battle and never
// go ahead of the men they belong to; that teams fire where their own division's fight is, a mortar team first on a
// battery that has its side's tanks under its guns; that a battery takes the tank whose side is turned to it, keeps its
// ambush for one coming at it head on, and goes to the tanks when none comes its way; and that no habit reads an enemy
// block its side has not found.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, PRACTICE_GROUNDS, practiceTicket, reachOf } from '../src/battle/land';
import { LiveBattle } from '../src/battle/land/live';
import { ownTeams } from '../src/battle/land/own-teams';
import { fireWhereTheFightIs, gunwise, supportUp, toTheTanks } from '../src/battle/land/staffguns';
import type { FieldTicket, ForceTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land';

type T = FieldTicket<LandPlace>;
type U = LandBattle['units'][number];
const ground = (terrain: string) => PRACTICE_GROUNDS.find((p) => p.terrain === terrain)!;
/**
 * A practice battle with each division's own teams and its anti-tank guns. The attack comes with tanks (its third
 * corps); 'def' gives the defence tanks too, 'none' takes the attack's away.
 */
const ticket = (terrain = 'plains', seed = 3, tanks: 'att' | 'def' | 'none' = 'att'): T => {
  const t = practiceTicket(ground(terrain), { seed, nat: { att: 'SOV', def: 'GER' } });
  const kit = (f: ForceTicket): ForceTicket => ({ ...f, kit: { ...f.kit, atGuns: true } });
  const att = t.att.forces.map((f) => kit(tanks === 'none' && f.kind === 'arm' ? { ...f, kind: 'inf' } : f));
  const def = t.def.forces.map((f, i) => kit(tanks === 'def' && i === 1 ? { ...f, kind: 'arm' } : f));
  return ownTeams({ ...t, att: { ...t.att, forces: att }, def: { ...t.def, forces: def } }).ticket;
};
const OPTS = { atguns: true, sight: true, ownkit: true, pierce: true, armour: true, stand: true, facing: true, teams: true } as const;
const open = (t: T, o: object = {}): LandBattle => {
  const b = new LiveBattle(t, null, { ...OPTS, ...o }).sim;
  (b as unknown as { drill: unknown }).drill = null; // (the fight alone)
  return b;
};
const alive = (u: U): boolean => u.state !== 'gone' && u.state !== 'withdrawn' && u.state !== 'routing';
const teams = (b: LandBattle, side: Side, team: string): U[] => b.units.filter((u) => u.side === side && u.team === team);
const line = (b: LandBattle, side: Side): U[] => b.units.filter((u) => u.side === side && !u.team && u.kind !== 'art' && u.kind !== 'fort' && alive(u));
/** Every block found and still, so a test lays the field itself. */
const still = (b: LandBattle): void => { for (const u of b.units) { delete u.hid; u.order = null; u.path = []; delete u.engaged; delete u.aim; } };
const put = (u: U, x: number, y: number, face?: number): void => { u.x = x; u.y = y; if (face !== undefined) u.face = face; };

describe('the general uses his guns well: the switch', () => {
  it('is off unless asked, and off no habit gives an order or lays a gun', () => {
    const b = open(ticket());
    expect(b.gunwise).toBe(false);
    expect(gunwise(b, 'att')).toBe(false);
    for (let i = 0; i < 2500 && !b.over; i++) b.step();
    expect(b.gunNotes.size).toBe(0);
    expect(b.gunAims.size).toBe(0);
    const on = open(ticket(), { gunwise: true });
    expect(gunwise(on, 'att') && gunwise(on, 'def')).toBe(true);
    // (a measuring tool's one side)
    on.gunwiseOnly = 'def';
    expect(gunwise(on, 'att')).toBe(false);
    expect(gunwise(on, 'def')).toBe(true);
  }, 120_000);

  it('needs line of sight on: without it the staffs order as they did', () => {
    const b = open(ticket(), { gunwise: true, sight: false });
    for (let i = 0; i < 1500 && !b.over; i++) b.step();
    expect([...b.gunNotes.values()].filter((n) => n.why === 'up' || n.why === 'tanks')).toHaveLength(0);
  }, 120_000);
});

describe('the general uses his guns well: support weapons go in with their foot', () => {
  /** Seconds the attack's machine-gun teams and batteries spent firing, when the first of them fired, and whether one ever stood ahead of its side's leading foot. */
  const watch = (on: boolean, seed: number): { firing: number; first: number; ahead: number } => {
    const b = open(ticket('desert', seed, 'none'), on ? { gunwise: true } : {});
    let firing = 0, ahead = 0, next = 0, first = Infinity;
    for (let i = 0; i < 40000 && !b.over; i++) {
      b.step();
      if (b.t < next) continue;
      next = b.t + 1;
      const foot = line(b, 'att'), front = Math.max(...foot.map((f) => f.y + f.d / 2));
      for (const u of [...teams(b, 'att', 'mg'), ...teams(b, 'att', 'atg')]) {
        if (!alive(u)) continue;
        if (u.engaged !== undefined) { firing++; first = Math.min(first, b.t); }
        if (foot.length && b.gunNotes.get(u.id)?.why === 'up' && u.y - u.d / 2 > front + 1) ahead++;
      }
    }
    return { firing, first, ahead };
  };

  it('fires sooner and for more of the battle, and never from ahead of its own foot', () => {
    let off = 0, on = 0;
    for (const seed of [3, 5, 8]) {
      const a = watch(false, seed), c = watch(true, seed);
      off += a.firing; on += c.firing;
      expect(c.first).toBeLessThan(a.first);
      expect(c.ahead).toBe(0);
    }
    expect(on).toBeGreaterThan(off * 1.1);
  }, 240_000);

  it('halts the moment it sees an enemy it can harm inside its reach, and a machine gun never for a tank', () => {
    const b = open(ticket('plains', 3, 'def'), { gunwise: true });
    still(b);
    const mg = teams(b, 'att', 'mg')[0], foe = line(b, 'def').find((f) => f.kind !== 'arm')!, tank = line(b, 'def').find((f) => f.kind === 'arm')!;
    // (marching, an enemy on foot seen well inside its reach)
    put(mg, foe.x, foe.y - 500);
    mg.order = { kind: 'move', x: mg.x, y: mg.y + 300 }; mg.path = [[mg.x, mg.y + 300]];
    for (const f of b.units) if (f.side === 'def' && f !== foe) put(f, f.x, b.field.h - 40);
    expect(b.canSee(mg, foe)).toBe(true);
    expect(supportUp(b, 'att', mg, [foe])).toBe(true);
    expect(b.gunNotes.get(mg.id)?.why).toBe('halt');
    // (only a tank block in sight: it goes on with its foot)
    b.gunNotes.clear();
    put(tank, foe.x, foe.y); put(foe, foe.x, b.field.h - 40);
    mg.order = { kind: 'move', x: mg.x, y: mg.y + 300 }; mg.path = [[mg.x, mg.y + 300]];
    supportUp(b, 'att', mg, [tank]);
    expect(b.gunNotes.get(mg.id)?.why).not.toBe('halt');
  });
});

describe('the general uses his guns well: fire where the fight is', () => {
  it('lays a mortar team on a found battery that has its side\'s tanks under its guns, and one team only', () => {
    const b = open(ticket('plains', 3, 'att'), { gunwise: true });
    still(b);
    const mine = b.units.filter((u) => u.side === 'att'), gun = teams(b, 'def', 'atg')[0], tank = mine.find((u) => u.kind === 'arm')!;
    const mortars = teams(b, 'att', 'mor');
    expect(mortars.length).toBeGreaterThanOrEqual(2);
    put(tank, gun.x, gun.y - 400);
    for (const m of mortars) put(m, gun.x + (m.id % 2 ? 60 : -60), gun.y - 900);
    fireWhereTheFightIs(b, 'att', mine, b.units.filter((u) => u.side === 'def'), null);
    expect(mortars.filter((m) => m.aim === gun.id)).toHaveLength(1);
    // (the battery hidden again: nobody there knows it is there)
    for (const m of mortars) delete m.aim;
    b.gunAims.clear();
    gun.hid = true;
    fireWhereTheFightIs(b, 'att', mine, b.units.filter((u) => u.side === 'def' && !u.hid), null);
    expect(mortars.filter((m) => m.aim === gun.id)).toHaveLength(0);
  });

  it('lays a machine-gun team on the enemy its own division is fighting, never on a tank, and lifts the aim after', () => {
    const b = open(ticket('plains', 3, 'def'), { gunwise: true });
    still(b);
    const mine = b.units.filter((u) => u.side === 'att'), foes = b.units.filter((u) => u.side === 'def');
    const mg = teams(b, 'att', 'mg')[0], own = b.ownLine(mg)[0], foot = line(b, 'def').find((f) => f.kind !== 'arm')!, tank = line(b, 'def').find((f) => f.kind === 'arm')!;
    for (const f of foes) if (f !== foot && f !== tank) put(f, f.x, b.field.h - 40);
    // (the rest of its division far along the line: the block beside it is the one it goes in with)
    for (const o of b.ownLine(mg)) if (o !== own) put(o, 300, 700);
    put(own, 1500, 700); put(mg, 1440, 640); put(foot, 1500, 900); put(tank, 1300, 900);
    own.engaged = foot.id;
    expect(b.canSee(mg, foot)).toBe(true);
    fireWhereTheFightIs(b, 'att', mine, foes, null);
    expect(mg.aim).toBe(foot.id);
    own.engaged = tank.id;
    fireWhereTheFightIs(b, 'att', mine, foes, null);
    expect(mg.aim).toBeUndefined();
  });

  it('a battery takes the tank whose side is turned to it; hidden, it lets one coming head on come near first', () => {
    const b = open(ticket('plains', 3, 'att'), { gunwise: true });
    still(b);
    const mine = b.units.filter((u) => u.side === 'def'), foes = b.units.filter((u) => u.side === 'att');
    const gun = teams(b, 'def', 'atg')[0], tanks = foes.filter((u) => u.kind === 'arm'), own = line(b, 'def')[0];
    expect(tanks.length).toBeGreaterThanOrEqual(2);
    const [a, c] = tanks;
    for (const f of foes) if (f !== a && f !== c) put(f, f.x, 40);
    put(gun, 1500, 1300, Math.PI);
    // Both in its reach and seen: one head on, one side on (facing east), further off.
    put(a, 1500, 1000, 0); put(c, 1700, 900, Math.PI / 2);
    expect(b.canSee(gun, a) && b.canSee(gun, c)).toBe(true);
    fireWhereTheFightIs(b, 'def', mine, foes, null);
    expect(gun.aim).toBe(c.id);
    // Hidden, and neither within its holding range nor in a fight: it keeps its ambush for them.
    delete gun.aim; b.gunAims.clear(); gun.hid = true;
    put(a, 1500, 1300 - LAND.atguns.hold.wheels - 150, 0); put(c, 1800, 1300 - LAND.atguns.hold.wheels - 150, Math.PI / 2);
    expect(b.gap(gun, a)).toBeGreaterThan(LAND.atguns.hold.wheels);
    expect(b.gap(gun, a)).toBeLessThanOrEqual(reachOf(gun));
    fireWhereTheFightIs(b, 'def', mine, foes, null);
    expect(gun.aim).toBeUndefined();
    // One of them in a fight with a block of its own side is coming no nearer: that one it fires on from where it is.
    own.engaged = a.id;
    fireWhereTheFightIs(b, 'def', mine, foes, null);
    expect(gun.aim).toBe(a.id);
    // And the fight over, the aim is lifted: it fires as it always did.
    delete own.engaged;
    fireWhereTheFightIs(b, 'def', mine, foes, null);
    expect(gun.aim).toBeUndefined();
  });

  it('never takes an aim the player gave away from his own side\'s teams', () => {
    const t = ticket('plains', 3, 'def'), b = open({ ...t, att: { ...t.att, human: true } }, { gunwise: true });
    still(b);
    const mine = b.units.filter((u) => u.side === 'att'), foes = b.units.filter((u) => u.side === 'def');
    const mg = teams(b, 'att', 'mg')[0], own = b.ownLine(mg)[0], [f1, f2] = line(b, 'def').filter((f) => f.kind !== 'arm');
    put(own, 1500, 700); put(mg, 1440, 640); put(f1, 1500, 900); put(f2, 1300, 900);
    own.engaged = f1.id;
    mg.aim = f2.id;
    fireWhereTheFightIs(b, 'att', mine, foes, null);
    expect(mg.aim).toBe(f2.id);
  });
});

describe('the general uses his guns well: a battery goes to the tanks', () => {
  it('leaves a place no tank comes to for one beside the block the tanks are fighting, behind its row', () => {
    const b = open(ticket('plains', 3, 'att'), { gunwise: true });
    still(b);
    const foes = b.units.filter((u) => u.side === 'att'), gun = teams(b, 'def', 'atg')[0], own = line(b, 'def')[0], tank = foes.find((u) => u.kind === 'arm')!;
    for (const f of foes) if (f !== tank) put(f, f.x, 40);
    put(own, 900, 1300, Math.PI); put(tank, 900, 1130, 0); put(gun, 1900, 1380, Math.PI);
    own.engaged = tank.id; tank.engaged = own.id;
    expect(b.gap(gun, tank)).toBeGreaterThan(reachOf(gun));
    expect(toTheTanks(b, 'def', gun, foes)).toBe(true);
    const note = b.gunNotes.get(gun.id)!;
    expect(note.why).toBe('tanks');
    // (behind its own block's row, never before it; nearer the tank than it was; and to her side)
    expect(note.y).toBeGreaterThan(own.y);
    expect(Math.abs(note.x - tank.x)).toBeLessThan(Math.abs(gun.x - tank.x));
    expect(Math.abs(note.x - tank.x)).toBeGreaterThanOrEqual(350);
  });

  it('stays in its ambush while a tank is inside its reach, seen or not, and never moves for a tank its side has not found', () => {
    const b = open(ticket('plains', 3, 'att'), { gunwise: true });
    still(b);
    const foes = b.units.filter((u) => u.side === 'att'), gun = teams(b, 'def', 'atg')[0], own = line(b, 'def')[0], tank = foes.find((u) => u.kind === 'arm')!;
    for (const f of foes) if (f !== tank) put(f, f.x, 40);
    put(own, 900, 1300, Math.PI); put(tank, 900, 1130, 0); put(gun, 1300, 1380, Math.PI);
    own.engaged = tank.id;
    expect(b.gap(gun, tank)).toBeLessThanOrEqual(reachOf(gun));
    expect(toTheTanks(b, 'def', gun, foes)).toBe(false);
    put(gun, 1900, 1380, Math.PI);
    tank.hid = true;
    expect(toTheTanks(b, 'def', gun, foes.filter((f) => !f.hid))).toBe(false);
    expect(b.gunNotes.size).toBe(0);
  });
});

// ---- The 3D game's side (Unreal-only files, read as text: they cannot be built here) -----------------------------------

describe("the 3D game's side", () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
  it('one row on the Battle rules card, off there and off as shipped, and passed by the bridge to the rules', () => {
    expect(src('Battle/LandLive.cpp')).toMatch(/\{ TEXT\("gunwise"\), TEXT\("The general uses his guns well"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoGunwise"\), false, TEXT\("TheaterLandRuleGunwise"\) \}/);
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("gunwise"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("gunwise"\), false, /);
    const bridge = readFileSync('unreal/TheaterCommand/Rules/land-bridge.ts', 'utf8');
    expect(bridge).toContain('gunwise: opts?.gunwise === true');
    expect(bridge).toContain('gunwise: o.gunwise === true');
    expect(new LiveBattle(ticket(), null, { ...OPTS, gunwise: true }).sim.gunwise).toBe(true);
    expect(new LiveBattle(ticket(), null, { ...OPTS }).sim.gunwise).toBe(false);
  });
});
