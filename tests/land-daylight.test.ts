// Attacks with line of sight on are decided by the fighting, not by the clock (22 December 2026; LandBattle.sight,
// LAND.los: press, stand, area, close, day, night). Before it, a main effort whose target had gone to ground stood on
// its start line all day, and attacks in streets and woods met too late for the clock: they ran out of time, and the
// defence kept the ground.
//
// What must hold. Off: nothing of it (tests/land-sight.test.ts holds the battles to the last figure). On: a staff's
// attack goes on at a block gone to ground where it was last seen, finds it or finds nobody, and never knows more; a
// block in a fight with an enemy it sees does not walk past it; an attack that has found one enemy of a line comes on
// along its front, not all at that one; guns fire by the map at half weight where nobody sees,
// and no straight blow ever passes a shut line; foot fight harder close in among trees and houses, both sides alike;
// the day runs longer, and at its end a defence close to breaking gives up its ground; few battles in woods and
// streets end on the clock, a strong attack still takes them; and the drill, watching, changes nothing.
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, sampleTicket, withTeams, type LandUnit } from '../src/battle/land';
import { thinkFor } from '../src/battle/land/ai';
import { GROUNDS, type LandField, type LandPlace } from '../src/battle/land/field';
import { livePiece, liveTicket } from '../src/battle/land/live';
import type { FieldTicket, Side } from '../src/battle/core/types';

const LONG = 600_000;
// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Sim = any;
type Ticket = FieldTicket<LandPlace>;
const G = (g: (typeof GROUNDS)[number]): number => GROUNDS.indexOf(g);
const s = (ground: Parameters<typeof sampleTicket>[0], odds: number, n: number): Ticket => sampleTicket(ground, odds, { seed: n * 7919 + 13 });
/** The switches the 3D game ships on, set by hand, and line of sight. */
const ship = (b: Sim): void => { b.hideOn(); b.measured = true; b.cutters = true; b.phones = true; b.patrol = true; b.escort = true; b.sight = true; };
function fight(t: Ticket, set: (b: Sim) => void): Sim {
  const b = new LandBattle(t) as Sim;
  b.ai.att = b.ai.def = true;
  set(b);
  while (!b.over) b.step();
  return b;
}

/** A plains battle laid bare, its staffs asleep: the first foot block of each side 'gap' metres apart, the rest far off. */
function duel(gap = 120, hide = true): { b: Sim; a: LandUnit; d: LandUnit } {
  const b = new LandBattle(s('plains', 1.2, 3)) as Sim;
  b.ai.att = b.ai.def = false;
  if (hide) b.hideOn();
  b.sight = true;
  const f = b.field as LandField;
  f.ground.fill(0); f.height.fill(10);
  delete f.dugInto; delete f.beneath;
  const foot = (side: Side): LandUnit => b.units.find((u: LandUnit) => u.side === side && u.kind === 'inf')!;
  const a = foot('att'), d = foot('def');
  let i = 0;
  for (const u of b.units as LandUnit[]) {
    if (u === a || u === d) continue;
    u.x = 100 + ((i++ * 170) % 2800); u.y = u.side === 'att' ? 40 : 1960; u.face = u.side === 'att' ? 0 : Math.PI; u.home = [u.x, u.y]; u.path = []; u.order = null;
  }
  d.x = 1500; d.y = 1000; d.face = Math.PI; d.home = [d.x, d.y];
  a.x = 1500; a.face = 0;
  for (let off = 900; off > 0; off -= 0.5) { a.y = d.y - off; if (b.gap(a, d) <= gap) break; }
  a.home = [a.x, a.y]; a.path = []; a.order = null; d.path = []; d.order = null;
  b.step();
  return { b, a, d };
}
/** Woods (or other cover) laid round a point. */
function lay(b: Sim, g: (typeof GROUNDS)[number], x0: number, y0: number, x1: number, y1: number): void {
  const f = b.field as LandField;
  for (let i = 0; i < f.ground.length; i++) { const x = ((i % f.cols) + 0.5) * f.cell, y = (Math.floor(i / f.cols) + 0.5) * f.cell; if (x > x0 && x < x1 && y > y0 && y < y1) f.ground[i] = G(g); }
  b.sightlines = undefined; b.seenBy.clear(); b.watchedBy.clear();
}
/** The staff's own order (never the player's): an attack at that block. */
const staffAttack = (b: Sim, u: LandUnit, t: LandUnit): boolean => {
  b.staffing = true;
  const did = b.command({ do: 'attack', units: [u.id], target: t.id }, u.side);
  b.staffing = false;
  return did;
};
const until = (b: Sim, secs: number, done: () => boolean): void => { const end = b.t + secs; while (!b.over && b.t < end - 1e-9 && !done()) b.step(); };

describe('an enemy gone to ground', () => {
  const gone = (): { b: Sim; a: LandUnit; d: LandUnit } => {
    const w = duel(500);
    lay(w.b, 'woods', 1380, 940, 1620, 1060);
    until(w.b, LAND.los.calm + 2, () => !!w.d.hid);
    expect(w.d.hid).toBe(true);
    return w;
  };

  it('is attacked where it was last seen, by a staff; the player\'s blocks take no order at it, nor a staff at one never seen', () => {
    const { b, a, d } = gone();
    expect(b.lostTrack(d)).toEqual([d.x, d.y]);
    expect(b.command({ do: 'attack', units: [a.id], target: d.id }, 'att')).toBe(false);
    expect(staffAttack(b, a, d)).toBe(true);
    expect(a.order).toMatchObject({ kind: 'attack', target: d.id, x: d.x, y: d.y });
    // it goes on till it finds it, and they fight
    until(b, 200, () => !d.hid);
    expect(d.hid).toBeUndefined();
    expect(d.lostAt).toBeUndefined();
    until(b, 60, () => a.engaged === d.id);
    expect(a.engaged).toBe(d.id);
    // hidden from the start and never seen: nobody knows of it
    const n = duel(500);
    n.d.hid = true;
    expect(n.b.lostTrack(n.d)).toBe(null);
    expect(staffAttack(n.b, n.a, n.d)).toBe(false);
  });

  it('that has slipped away meanwhile is not followed: the attack comes to the place, finds nobody, and forgets it', () => {
    const { b, a, d } = gone();
    const was: [number, number] = [d.x, d.y];
    // (moved off behind their backs, into other woods far across the field)
    lay(b, 'woods', 2380, 1500, 2720, 1700);
    d.x = 2550; d.y = 1600; d.home = [d.x, d.y];
    expect(staffAttack(b, a, d)).toBe(true);
    until(b, 200, () => !a.order);
    expect(a.order).toBe(null);
    expect(Math.hypot(a.x - was[0], a.y - was[1])).toBeLessThan(35);
    expect(d.hid).toBe(true);
    expect(b.lostTrack(d)).toBe(null);
    expect(staffAttack(b, a, d)).toBe(false);
  });
});

describe('on its way at an enemy it cannot see', () => {
  it('a block stands and fights another it does see near by; it never walks past it, and with nobody else there it walks on', () => {
    const go = (other_: boolean): { moved: number; a: LandUnit; e: LandUnit } => {
      // its order is at a block behind houses; one more stands in the open beside them
      const { b, a, d } = duel(110, false);
      lay(b, 'buildings', 1380, a.y + 20, 1590, d.y - 20);
      const e = (b.units as LandUnit[]).find((u) => u.side === 'def' && u.kind === 'inf' && u !== d)!;
      if (other_) { e.x = a.x + 180; e.y = a.y + 40; e.home = [e.x, e.y]; e.face = -Math.PI / 2; }
      a.order = { kind: 'attack', x: d.x, y: d.y, target: d.id };
      expect(b.canSee(a, d)).toBe(false);
      const at = [a.x, a.y];
      for (let i = 0; i < 30; i++) b.step();
      return { moved: Math.hypot(a.x - at[0], a.y - at[1]), a, e };
    };
    const met = go(true), alone = go(false);
    expect(met.a.engaged).toBe(met.e.id);
    expect(met.moved).toBeLessThan(5);
    expect(alone.moved).toBeGreaterThan(8);
  });
});

describe('an attack that has found little of their line', () => {
  it('comes on along its front: a block far to one side of the one enemy found goes forward in its own lane, not across the field; the line found, or off, straight at him', () => {
    const orders = (sight: boolean, found: number): { kind: string; dx: number; lane: number; dy: number }[] => {
      const { b } = duel(500);
      b.sight = sight;
      b.style.att = null;
      const line = (b.units as LandUnit[]).filter((u) => u.side === 'def' && u.kind !== 'art' && u.kind !== 'fort');
      line.forEach((u, i) => { u.x = 2600 - i * 40; u.y = 1500; u.home = [u.x, u.y]; if (i < found) delete u.hid; else u.hid = true; });
      for (const u of b.units as LandUnit[]) if (u.side === 'def' && !line.includes(u)) u.hid = true;
      const mine = (b.units as LandUnit[]).filter((u) => u.side === 'att' && u.kind === 'inf');
      mine.forEach((u, i) => { u.x = 300 + i * 300; u.y = 700; u.order = null; u.path = []; u.engaged = undefined; });
      b.staffing = true; thinkFor(b, 'att'); b.staffing = false;
      return mine.map((u) => ({ kind: u.order?.kind ?? 'none', dx: Math.round(Math.abs((u.order?.x ?? u.x) - u.x)), lane: Math.min(...line.slice(0, found).map((f) => Math.abs(f.x - u.x))), dy: (u.order?.y ?? u.y) - u.y }));
    };
    const few = orders(true, 1);
    expect(few.some((o) => o.lane > LAND.los.front)).toBe(true);
    for (const o of few) if (o.lane > LAND.los.front) { expect(o.kind).toBe('move'); expect(o.dx).toBe(0); expect(o.dy).toBeGreaterThan(100); } else expect(o.kind).toBe('attack');
    for (const all of [orders(true, 99), orders(false, 1)]) for (const o of all) expect(o.kind).toBe('attack');
  });

  it('among trees no block walks on past an enemy on top of it, whoever it was sent at; in the open it goes on, as ever', () => {
    const go = (woods: boolean): number => {
      const { b, a, d } = duel(40, false);
      const far = (b.units as LandUnit[]).find((u) => u.side === 'def' && u.kind === 'inf' && u !== d)!;
      if (woods) lay(b, 'woods', 1000, 600, 2000, 1400);
      // beside it, a little ahead; its target far on
      d.x = a.x + 100; d.y = a.y; d.home = [d.x, d.y]; d.face = -Math.PI / 2;
      far.x = a.x; far.y = a.y + 700; far.home = [far.x, far.y];
      a.order = { kind: 'attack', x: far.x, y: far.y, target: far.id };
      expect(b.gap(a, d)).toBeLessThan(LAND.los.pass);
      const at = [a.x, a.y];
      for (let i = 0; i < 30; i++) b.step();
      expect(a.engaged).toBe(d.id);
      return Math.hypot(a.x - at[0], a.y - at[1]);
    };
    expect(go(true)).toBeLessThan(3);
    expect(go(false)).toBeGreaterThan(8);
  });
});

describe('fire by the map', () => {
  it('guns with nobody seen fire where an enemy stands or was last seen, at LAND.los.area; never one never found, never straight fire', () => {
    const { b, d } = duel(500);
    const gun = (b.units as LandUnit[]).find((u) => u.side === 'att' && u.kind === 'art' && !u.team) ?? null;
    const g = gun ?? ((): LandUnit => { const u = (b.units as LandUnit[]).find((x) => x.side === 'att' && x.kind !== 'inf')!; u.kind = 'art'; return u; })();
    g.x = 1500; g.y = 200; g.home = [g.x, g.y]; g.order = null; g.path = [];
    for (const u of b.units as LandUnit[]) if (u.side === 'def' && u !== d) { u.x = 60; u.y = 1980; }
    b.watched = () => false;
    expect(b.direct(g, d)).toBe(false);
    expect(b.mayStrike(g, d)).toBe(false);
    expect(b.suspect(g, d)).toBe(true);
    expect(b.seenTargetOf(g)).toBe(d);
    // half the harm a seen target takes, the dice alike
    const dealt = (seen: boolean): number => {
      const x = duel(500), h = (x.b.units as LandUnit[]).find((u) => u.id === g.id)!;
      h.kind = 'art'; h.x = 1500; h.y = 200; h.order = null; h.path = [];
      for (const u of x.b.units as LandUnit[]) if (u !== h && u !== x.d) { u.x = 60; u.y = u.side === 'att' ? 20 : 1980; }
      x.b.watched = () => seen;
      const was = x.d.str;
      x.b.step();
      return was - x.d.str;
    };
    expect(dealt(false) / dealt(true)).toBeCloseTo(LAND.los.area, 6);
    // a block never found is nobody's to fire at; a foot block straight at it neither
    d.hid = true; delete d.lostAt;
    expect(b.suspect(g, d)).toBe(false);
    d.lostAt = [d.x, d.y];
    expect(b.suspect(g, d)).toBe(true);
    const foot = (b.units as LandUnit[]).find((u) => u.side === 'att' && u.kind === 'inf')!;
    expect(b.suspect(foot, d)).toBe(false);
  });

  it('no straight blow passes a shut line, in woods, in streets or behind hedges, a battle long', () => {
    const watch = (b: Sim): { straight: number; shut: number } => {
      const n = { straight: 0, shut: 0 }, was = b.blow.bind(b);
      b.blow = (u: LandUnit, t: LandUnit, spill?: unknown) => { if (!spill && b.direct(u, t)) { n.straight++; if (!b.lines().sees(u, LAND.los.eye[mot(u)], t, LAND.los.eye[mot(t)]) && !b.canSee(u, t)) n.shut++; } return was(u, t, spill); };
      return n;
    };
    const mot = (u: LandUnit): 'foot' | 'wheels' | 'tracks' | 'guns' | 'fixed' => (u.kind === 'arm' ? 'tracks' : u.kind === 'mot' ? 'wheels' : u.kind === 'art' && !u.team ? 'guns' : u.kind === 'fort' ? 'fixed' : 'foot');
    for (const g of ['forest', 'urban'] as const) {
      let n = { straight: 0, shut: 0 };
      const b = fight(withTeams(s(g, 1.3, 2)), (x) => { ship(x); n = watch(x); });
      expect(b.over).toBeTruthy();
      expect(n.straight).toBeGreaterThan(100);
      expect(n.shut).toBe(0);
    }
  }, LONG);
});

describe('close fighting', () => {
  it('foot within LAND.los.close.within metres strike men harder among trees and houses, either side alike; never in the open, further off, or at a tank', () => {
    const C = LAND.los.close, at = (gap: number, g: (typeof GROUNDS)[number]): { b: Sim; a: LandUnit; d: LandUnit } => { const w = duel(gap, false); if (g !== 'open') lay(w.b, g, 1200, 700, 1800, 1300); return w; };
    for (const g of C.ground.filter((x) => x !== 'blown')) {
      const w = at(40, g);
      expect(w.b.closeIn(w.a, w.d, g)).toBe(C.punch);
      expect(w.b.closeIn(w.d, w.a, g)).toBe(C.punch);
    }
    const open = at(40, 'open'), far = at(C.within + 20, 'woods');
    expect(open.b.closeIn(open.a, open.d, 'open')).toBe(1);
    expect(far.b.closeIn(far.a, far.d, 'woods')).toBe(1);
    const tank = at(40, 'woods');
    tank.d.kind = 'arm';
    expect(tank.b.closeIn(tank.a, tank.d, 'woods')).toBe(1);
    expect(tank.b.closeIn(tank.d, tank.a, 'woods')).toBe(1);
  });
});

describe('the end of the day', () => {
  it('comes LAND.los.day times as late with line of sight on, for the battle, its header and its view alike; off, at the ticket\'s', () => {
    const t = s('plains', 1.2, 1);
    const off = new LandBattle(t) as Sim, on = new LandBattle(t) as Sim;
    on.sight = true;
    expect(off.dayEnds).toBe(t.limit);
    expect(off.view().limit).toBe(t.limit);
    expect(on.dayEnds).toBe(Math.round(t.limit * LAND.los.day));
    expect(on.view().limit).toBe(on.dayEnds);
    for (const sight of [false, true]) {
      const lb = liveTicket(t, { me: null, sight } as never);
      expect(lb.header().limit).toBe(sight ? on.dayEnds : t.limit);
    }
  });

  it('leaves the ground with the defence, unless it is close to breaking, the attack much less so, and up at its line', () => {
    const N = LAND.los.night;
    const end = (def: number, att: number, gap = 60, sight = true): Sim => {
      const { b } = duel(gap, false);
      b.sight = sight;
      b.brink = (x: Side) => ({ bar: x === 'def' ? def : att, worn: 0, running: 0, holding: false });
      b.t = b.dayEnds - 0.05;
      b.judge();
      if (!b.over) { b.t = b.dayEnds; b.judge(); }
      return b;
    };
    const won = end(N.bar + 0.1, N.bar + 0.1 - N.over - 0.01);
    expect(won.over).toMatchObject({ how: 'time', winner: 'att' });
    expect(won.over.lines[0]).toMatch(/line was close to breaking when the day was done, and gave up its ground in the night\.$/);
    expect(won.over.R).toBeGreaterThanOrEqual(1.2);
    for (const b of [end(N.bar - 0.05, 0), end(0.9, 0.9 - N.over + 0.02), end(0.95, 0.2, N.near + 60), end(0.95, 0.2, 60, false)]) {
      expect(b.over).toMatchObject({ how: 'time', winner: 'def' });
      expect(b.over.lines[0]).toMatch(/line held until the day was done\.$/);
    }
  });
});

describe('whole battles in woods and streets', () => {
  it('few end on the clock, a strong attack takes them as often as with line of sight off or near it, and none runs on', () => {
    for (const g of ['forest', 'urban'] as const) {
      const n = 10, got = { clock: 0, won: 0, wonOff: 0, longest: 0 };
      for (let i = 1; i <= n; i++) {
        const t = withTeams(s(g, 1.6, i)), on = fight(t, ship), off = fight(t, (b) => { ship(b); b.sight = false; });
        if (on.over.how === 'time') got.clock++;
        if (on.over.winner === 'att') got.won++;
        if (off.over.winner === 'att') got.wonOff++;
        got.longest = Math.max(got.longest, on.over.seconds);
      }
      expect(got.clock, `${g}: ${JSON.stringify(got)}`).toBeLessThanOrEqual(2);
      expect(got.won, `${g}: ${JSON.stringify(got)}`).toBeGreaterThanOrEqual(got.wonOff - 3);
      expect(got.won, `${g}: ${JSON.stringify(got)}`).toBeGreaterThanOrEqual(n / 2);
      expect(got.longest).toBeLessThanOrEqual(560);
    }
  }, LONG);

  it('the drawn men and tanks, watching, change nothing', () => {
    const all = { me: null, platoons: false, hide: true, armour: true, relief: true, cutters: true, phones: true, patrol: true, worn: true, escort: true, sight: true };
    const fig = (b: Sim): string => JSON.stringify({ t: b.t, over: b.over && [b.over.R, b.over.how, b.over.winner], units: b.units.map((u: LandUnit) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.engaged ?? null, u.lostAt ?? null]) });
    for (const make of [() => liveTicket(s('forest', 1.3, 3), all as never), () => livePiece('normandy-1944', 6, all as never)]) {
      const seen = make(), bare = make();
      (bare.sim as Sim).drill = null;
      seen.to(240, 5000);
      while (bare.sim.t < seen.sim.t - 1e-9 && !bare.sim.over) bare.sim.step();
      expect(seen.sim.t).toBeGreaterThan(200);
      expect(fig(seen.sim)).toBe(fig(bare.sim));
    }
  }, LONG);
});
