// Hedges slow men on foot, and vehicles clear the way (release 2, on by the ship list; Brian, 22 December 2026: "have it that
// the soldiers can run through hedge rows faster when they are knocked down vs not", "so there is an advantage of having
// vechicles clear a pay"). A standing hedge costs a block on foot some seconds; the lanes a tank or a lorry has flattened, by
// either side, let it through at its own pace for the rest of the battle. Off, a battle is as before.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, sampleTicket, withTeams } from '../src/battle/land';
import { livePiece, liveTicket } from '../src/battle/land/live';
import type { LandUnit } from '../src/battle/land/units';
import { DT, type Side } from '../src/battle/core/types';

const C = LAND.crossing;
const game = (f: string): string => readFileSync(`unreal/TheaterCommand/${f}`, 'utf8');

interface Scene { b: LandBattle; foot: LandUnit; tank: LandUnit; foe: LandUnit; x: number; y: number; on: number }
/** One foot block and one tank block of `side` before a hedge right across the middle of the practice ground, nobody else about. */
function scene(side: Side, kind: string, crossing: boolean, gates: { x: number; y: number }[] = []): Scene {
  const ticket = withTeams(sampleTicket('plains', 1.3, { seed: 5, humanAtt: true }));
  ticket.def.human = true;
  if (!ticket[side].forces.some((f) => f.kind === 'arm')) ticket[side].forces[0].kind = 'arm';
  const b = new LandBattle(ticket);
  b.ai.att = b.ai.def = false;
  b.crossing = crossing;
  const foot = b.units.find((u) => u.side === side && u.kind === 'inf' && !u.team)!, tank = b.units.find((u) => u.side === side && u.kind === 'arm')!, foe = b.units.find((u) => u.side !== side)!;
  const x = b.field.w / 2, y = b.field.h / 2, on = side === 'att' ? 1 : -1;
  if (kind) expect(b.hedgesOn([{ kind, points: [[x - 600, y], [x + 600, y]] }], gates.map((g) => ({ x: x + g.x, y: y + g.y, width: 3 })))).toBe(true);
  for (const u of b.units) if (u !== foot && u !== tank && u !== foe) u.state = 'gone';
  Object.assign(foe, { x: 60, y: y + on * (y - 60) });
  Object.assign(foot, { x, y: y - on * 60, face: side === 'att' ? 0 : Math.PI });
  Object.assign(tank, { x: b.field.w - 100, y: y - on * 60, face: side === 'att' ? 0 : Math.PI });
  (b as unknown as { judge: () => void }).judge = () => {};
  b.setup = null;
  return { b, foot, tank, foe, x, y, on };
}
/** Seconds the foot block takes from 60 m before the hedge to 60 m past it. */
function across(s: Scene): number {
  const go = s.y + s.on * 60;
  s.b.command({ do: 'move', units: [s.foot.id], x: s.foot.x, y: s.y + s.on * 90 }, s.foot.side);
  let i = 0;
  for (; i < 2000 && (go - s.foot.y) * s.on > 0; i++) s.b.step();
  return i * DT;
}
/** The tank block drives through the hedge `at` metres to one side of the foot block's way, and out of its road. */
function drive(s: Scene, at = 0, tank = s.tank): void {
  const aside = s.foot.x;
  s.foot.x = 100;
  Object.assign(tank, { x: s.x + at, y: s.y - s.on * 70, face: s.on > 0 ? 0 : Math.PI });
  s.b.command({ do: 'move', units: [tank.id], x: s.x + at, y: s.y + s.on * 150 }, tank.side);
  for (let i = 0; i < 1500 && (s.y + s.on * 100 - tank.y) * s.on > 0; i++) s.b.step();
  tank.order = null; tank.path = []; tank.x = s.b.field.w - 100;
  s.foot.x = aside;
}

describe('a hedge across the way of a block on foot', () => {
  for (const side of ['att', 'def'] as Side[]) {
    it(`costs it seconds while it stands, and next to none where tanks have been through (${side})`, () => {
      const free = across(scene(side, '', true)), off = across(scene(side, 'hedgerow', false)), standing = across(scene(side, 'hedgerow', true));
      expect(off).toBeCloseTo(free, 1);
      expect(standing - off).toBeGreaterThan(4);
      expect(standing - off).toBeLessThan(10);
      const cleared = scene(side, 'hedgerow', true);
      drive(cleared);
      expect(cleared.b.lanes.filter((l) => l.open).length).toBe(cleared.tank.figures);
      expect(across(cleared) - off).toBeLessThan(0.25 * (standing - off));
      // (with the rule off the same drive leaves nothing behind)
      const before = scene(side, 'hedgerow', false);
      drive(before);
      expect(before.b.lanes).toHaveLength(0);
      expect(across(before)).toBeCloseTo(off, 1);
    });
  }
  it('serves both sides: the enemy walks through what your tanks flattened', () => {
    const s = scene('att', 'hedgerow', true), alone = across(scene('att', 'hedgerow', true));
    s.foe.kind = 'arm'; s.foe.figures = s.tank.figures; s.foe.w = s.tank.w; s.foe.d = s.tank.d;
    drive(s, 0, s.foe);
    s.foe.state = 'gone';
    expect(across(s)).toBeLessThan(alone - 3);
  });
  it('goes by its kind: a garden hedge costs less than a bank, a stone wall nothing, as before', () => {
    const off = across(scene('att', '', false)), bank = across(scene('att', 'bank', true)) - off, garden = across(scene('att', 'garden', true)) - off, wall = across(scene('att', 'wall', true)) - off;
    expect(garden).toBeGreaterThan(0.5);
    expect(garden).toBeLessThan(bank - 1);
    expect(wall).toBeCloseTo(0, 1);
  });
  it('a gateway is one narrow way: it helps a little, never a whole battalion', () => {
    const off = across(scene('att', '', false)), bare = across(scene('att', 'hedgerow', true)) - off, gated = across(scene('att', 'hedgerow', true, [{ x: 5, y: 0 }])) - off;
    expect(gated).toBeLessThan(bare - 0.3);
    expect(gated).toBeGreaterThan(0.4 * bare);
  });
  it('counts only the gaps before its own front, and in its own hedge', () => {
    const bare = across(scene('att', 'hedgerow', true)), far = scene('att', 'hedgerow', true);
    drive(far, 400);
    expect(far.b.lanes.some((l) => l.open)).toBe(true);
    expect(across(far)).toBeCloseTo(bare, 1);
  });
  it('men who break run through it as before', () => {
    const run = (crossing: boolean): number => {
      const s = scene('att', 'hedgerow', crossing);
      s.foot.y = s.y + 40; s.foot.state = 'routing';
      (s.b as unknown as { nerve: () => void }).nerve = () => {};
      let i = 0;
      for (; i < 600 && s.foot.y > s.y - 40; i++) s.b.step();
      return i;
    };
    expect(run(true)).toBe(run(false));
  });
});

describe('the day', () => {
  it('is a little longer where hedges slow the men, never on other ground nor with the rule off', () => {
    const day = (kind: string, crossing: boolean): number => scene('att', kind, crossing).b.dayEnds;
    const usual = day('', false);
    for (const [kind, crossing] of [['', true], ['wall', true], ['hedgerow', false]] as [string, boolean][]) expect(day(kind, crossing)).toBe(usual);
    expect(day('hedgerow', true)).toBe(Math.round(usual * C.day));
  });
});

describe('the lanes', () => {
  it('are laid out ahead of the vehicles, and men may use them once those are through', () => {
    const s = scene('att', 'hedgerow', true);
    s.foot.x = 100;
    Object.assign(s.tank, { x: s.x, y: s.y - 70, face: 0 });
    s.b.command({ do: 'move', units: [s.tank.id], x: s.x, y: s.y + 150 }, 'att');
    for (let i = 0; i < 1500 && !s.b.lanes.length; i++) s.b.step();
    const l = s.b.lanes[0];
    expect(l.open).toBe(false);
    expect(s.tank.y).toBeLessThan(s.y);
    expect(Math.abs(l.y - s.y)).toBeLessThan(0.01);
    // (a tank steers for the place it will go through; a man climbs, or takes a gate, until it is down)
    expect(s.b.gateOn(l.x + 3, s.y - 20, l.x + 3, s.y + 20, 0, true)).toBe(l);
    expect(s.b.gateOn(l.x + 3, s.y - 20, l.x + 3, s.y + 20)).toBeNull();
    expect(s.b.climbAt(l.x, s.y, [])).toBe(C.climb.pace.hedgerow);
    for (let i = 0; i < 1500 && !l.open; i++) s.b.step();
    // (the drawn men wait for a drawn vehicle to have gone through: then the hedge lies flat on the screen too)
    expect(s.b.gateOn(l.x + 3, s.y - 20, l.x + 3, s.y + 20)).toBeNull();
    l.flat = true;
    expect(s.b.gateOn(l.x + 3, s.y - 20, l.x + 3, s.y + 20)).toBe(l);
    expect(s.b.climbAt(l.x, s.y, [l])).toBe(1);
    expect(s.b.climbAt(l.x + 12, s.y, [l])).toBe(C.climb.pace.hedgerow);
    // Told once, to the player whose tanks they are.
    expect(s.b.log.filter((e) => e.what === 'land:lane')).toHaveLength(1);
  });
  it('are forgotten where the vehicles turn away before they get there', () => {
    const s = scene('att', 'hedgerow', true);
    s.foot.x = 100;
    Object.assign(s.tank, { x: s.x, y: s.y - 70, face: 0 });
    s.b.command({ do: 'move', units: [s.tank.id], x: s.x, y: s.y + 150 }, 'att');
    for (let i = 0; i < 1500 && !s.b.lanes.length; i++) s.b.step();
    s.b.command({ do: 'move', units: [s.tank.id], x: s.x, y: s.y - 300 }, 'att');
    for (let i = 0; i < 600; i++) s.b.step();
    expect(s.b.lanes).toHaveLength(0);
  });
  it('are never driven through a stone wall', () => {
    const s = scene('att', 'wall', true);
    drive(s);
    expect(s.b.lanes).toHaveLength(0);
  });
  it('lorries clear them too, until their men get down and go on foot', () => {
    const s = scene('att', 'hedgerow', true);
    s.tank.kind = 'mot';
    drive(s);
    expect(s.b.lanes.some((l) => l.open)).toBe(true);
    const down = scene('att', 'hedgerow', true);
    down.tank.kind = 'mot'; down.tank.met = true;
    drive(down);
    expect(down.b.lanes).toHaveLength(0);
  });
});

describe('the drawn men and vehicles', () => {
  /** Normandy with a bank right across the field every 150 m and no gate in any; what went over them, and how fast. */
  const fight = (drill: boolean): { result: string; bank: number[]; lane: number[]; hulls: number } => {
    const L = livePiece('normandy-1944', 11, { me: null, platoons: false, tankmind: true, sight: true, crossing: true }), sim = L.sim, f = sim.field, lines: [number, number][][] = [];
    for (let y = 150; y < f.h - 50; y += 150) lines.push([[0, y], [f.w, y]]);
    expect(L.hedges(lines.map((points) => ({ kind: 'hedgerow', points })) as never, [])).toBe(true);
    if (!drill) (sim as unknown as { drill: unknown }).drill = null;
    const bank: number[] = [], lane: number[] = [], was = new Map<object, [number, number]>();
    let hulls = 0;
    for (let i = 0; i < 1500 && !sim.over; i++) {
      sim.step();
      const D = L.drill as unknown as { squads: Map<number, { men: { x: number; y: number; role: string; fell?: number; pose: string }[]; veh: { x: number; y: number }[] }> } | null;
      if (drill) for (const sq of D!.squads.values()) for (const m of sq.men) {
        const p = was.get(m); was.set(m, [m.x, m.y]);
        const d = p ? Math.hypot(m.x - p[0], m.y - p[1]) : 0;
        if (!p || m.fell !== undefined || m.pose === 'mounted' || d < 1e-6 || d > 4) continue;
        const k = sim.hedgeMeet(p[0], p[1], m.x, m.y);
        if (!k) continue;
        if (m.role === 'tank') hulls++;
        else if (m.role !== 'gun') (sim.lanes.some((g) => g.flat && Math.hypot(g.x - k.x, g.y - k.y) < 1.5) ? lane : bank).push(d / DT);
      }
    }
    return { result: JSON.stringify([sim.t, sim.over, sim.units.map((u) => [u.id, u.state, u.str, u.x, u.y, u.face]), sim.lanes.map((g) => [g.x, g.y, g.open])]), bank, lane, hulls };
  };
  it('climb a standing bank and run through a flattened one, and the fight never looks at them', () => {
    const on = fight(true), mean = (a: number[]): number => a.reduce((x, y) => x + y, 0) / a.length;
    expect(on.hulls).toBeGreaterThan(5);
    expect(on.bank.length).toBeGreaterThan(100);
    expect(on.lane.length).toBeGreaterThan(20);
    expect(mean(on.lane)).toBeGreaterThan(1.7 * mean(on.bank));
    expect(fight(false).result).toBe(on.result);
  });
});

describe('off unless asked', () => {
  it('in the rules, the bridge, on the Battle rules card, and on in the ship list', () => {
    const ticket = (): Parameters<typeof liveTicket>[0] => sampleTicket('plains', 1.3, { seed: 5 });
    expect(liveTicket(ticket(), { me: null }).sim.crossing).toBe(false);
    expect(liveTicket(ticket(), { me: null, crossing: true }).sim.crossing).toBe(true);
    expect(game('Source/TheaterCommand/Battle/LandLive.cpp')).toMatch(/\{ TEXT\("crossing"\), TEXT\("[^"]+"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoCrossing"\), false, TEXT\("TheaterLandRuleCrossing"\)/);
    // (and never without the look that knocks the hedges down: men would run through hedges that stand on the screen)
    expect(game('Source/TheaterCommand/Battle/LandLive.cpp')).toMatch(/RuleKey\.Equals\(TEXT\("crossing"\), ESearchCase::CaseSensitive\) && !KnocksDown\(\)/);
    expect(game('Source/TheaterCommand/Release2Ship.cpp')).toMatch(/\{ TEXT\("crossing"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("crossing"\), true, /);
    const bridge = game('Rules/land-bridge.ts');
    expect(bridge).toContain('crossing: opts?.crossing === true');
    expect(bridge).toContain('crossing: o.crossing === true');
  });
});
