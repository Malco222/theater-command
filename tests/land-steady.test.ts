// The drawn men of a land battle who ran in circles, paced to and fro or were up and down twice a second for nothing
// (src/battle/land/drill.ts, sim.ts gateOn), 24 December 2026: in eight battles 65,800 soldier seconds of it, 11,000
// since. The causes, each with its check below: the men who keep by another went round him as he looked about, and
// dropped on a knee before he had stopped; a block jostled by the one beside it turned its men about at every step, or
// had them get up and walk back; a gun laid a few degrees over and back sent her crew with her; a man through a gate went
// back into it for the next hedge; the base of fire ran back into line under fire; a rifleman turned back for a tank.
// A lorry went round and round by a gate she was through, a tank left behind swung about between two places, and men fired
// through the backs of friends (Drill.holds).
// And the men who threw themselves down and were on their feet again within a second, or up and down again (Drill.keepsTo).
import { describe, expect, it } from 'vitest';
import { LandBattle, sampleTicket, withTeams } from '../src/battle/land';
import { livePiece, type LiveBattle, type LiveOpts } from '../src/battle/land/live';

/** The rows as his game sends them (Release2Ship.cpp), 23 December 2026. */
const ROWS: LiveOpts = {
  me: null, setup: false, platoons: false, cutters: true, hide: true, relief: true, rider: true, phones: true, bearers: true, patrol: true, captured: true, worn: true, escort: true, life: true, shellwise: true,
  tankmind: true, pierce: true, runs: true, longshot: true, sight: true, exits: true, fallen: true, ownpace: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, trucks: true, wet: true,
  wrecks: true, ownkit: true, soundranging: true, snowquiet: true, crossing: true,
};
interface M { shot?: number; aim?: [number, number]; n: number; role: string; pose: string; x: number; y: number; v: number; face: number; until: number; spot: [number, number]; tall?: number; tallAt?: number; pr?: unknown; esc?: number; fell?: number; job?: unknown; hp?: string; burst?: number; bar?: number; cover?: string; k: number; slotAt: [number, number]; tm?: { ph: string } }
interface Sq { u: { id: number; kind: string; side: string; x: number; y: number; face: number; w: number; d: number; engaged?: number }; men: M[]; veh: M[]; phase: string; since: number; heading: number; speed: number; nextThink: number }
interface D { squads: Map<number, Sq>; holds(sq: Sq, m: M, aim: [number, number]): boolean; thisSide(sq: Sq, v: M, p: [number, number]): [number, number]; mindPlace(u: Sq['u'], m: M, form: 'line' | 'wedge'): [number, number]; stands(sq: Sq, m: M): boolean; pairs(sq: Sq): void; leadOf(sq: Sq, m: M): M | undefined; step(): void; go(sq: Sq, m: M, p: [number, number], pose: string, pace: number, until: number): void; arrive(sq: Sq, m: M): void }
const drillOf = (L: LiveBattle): D => L.drill as unknown as D;
const RIDES = new Set(['tank', 'lorry', 'gun']), GOING = new Set(['walk', 'run', 'advance', 'creep', 'crawl', 'flee']);
const wrap = (a: number): number => Math.atan2(Math.sin(a), Math.cos(a));

/** 0 lying, 1 on a knee or bent low, 2 on his feet. */
const LYING = new Set(['crawl', 'hide', 'fire_prone', 'lmg_burst', 'observe']), LOW = new Set(['creep', 'wait', 'fire_kneel', 'cower']);
const height = (m: M): number => (LYING.has(m.pose) ? 0 : LOW.has(m.pose) ? 1 : 2);

/**
 * The battle fought to its end: of a thousand seconds a man is on the field, those in which he paced, circled, spun or
 * changed his pose without end (over his last six); and how many times in an hour he went down and was up again, or up
 * and down again, within a second.
 */
function restless(L: LiveBattle): { restless: number; flops: number } {
  const T = 60, at = new Map<M, { x: number[]; y: number[]; f: number[]; p: string[] }>(), was = new Map<M, { h: number; from: number; t: number }>();
  let bad = 0, all = 0, flops = 0, tenths = 0;
  while (!L.sim.over) {
    L.tick(0.1, 1);
    const whole = Math.round(L.sim.t * 10) % 10 === 0;
    for (const sq of drillOf(L).squads.values()) for (const m of sq.men) {
      if (RIDES.has(m.role) || m.fell !== undefined || m.job || m.pose === 'mounted' || m.pose === 'ride' || !drillOf(L).stands(sq, m)) { at.delete(m); was.delete(m); continue; }
      const now = height(m), w = was.get(m);
      tenths++;
      if (!w) was.set(m, { h: now, from: now, t: -9 });
      else if (now !== w.h) {
        if (L.sim.t - w.t < 0.95 && now > w.h !== w.h > w.from) flops++;
        w.from = w.h; w.h = now; w.t = L.sim.t;
      }
      let h = at.get(m); if (!h) at.set(m, h = { x: [], y: [], f: [], p: [] });
      h.x.push(m.x); h.y.push(m.y); h.f.push(m.face); h.p.push(m.pose);
      if (h.x.length > T + 1) { h.x.shift(); h.y.shift(); h.f.shift(); h.p.shift(); }
      if (!whole || h.x.length <= T) continue;
      let sum = 0, turn = 0, flips = 0;
      for (let i = 1; i <= T; i++) { sum += Math.hypot(h.x[i] - h.x[i - 1], h.y[i] - h.y[i - 1]); turn += Math.abs(wrap(h.f[i] - h.f[i - 1])); if (h.p[i] !== h.p[i - 1]) flips++; }
      const net = Math.hypot(h.x[T] - h.x[0], h.y[T] - h.y[0]);
      all++;
      if ((sum > 4 && net < 1) || (sum > 10 && net < sum / 4) || flips >= 8 || (turn > 12 && sum < 2)) bad++;
    }
  }
  return { restless: (1000 * bad) / all, flops: flops / (tenths / 36000) };
}

/** A battle at the first step from t0 on at which a block of the drill's answers 'want'. */
function until(L: LiveBattle, t0: number, want: (sq: Sq) => boolean): Sq {
  while (!L.sim.over) {
    L.tick(0.1, 1);
    if (L.sim.t < t0) continue;
    for (const sq of drillOf(L).squads.values()) if (want(sq)) return sq;
  }
  throw new Error('no such block');
}

describe('the drawn men are steady', () => {
  for (const [key, seed] of [['prokhorovka-1943', 17], ['normandy-1944', 3]] as const) it(`${key}, seed ${seed}: few run in circles, pace or bob up and down`, () => {
    const o = restless(livePiece(key, seed, ROWS));
    // (before: 17 and 21 in a thousand)
    expect(o.restless).toBeLessThan(12);
    // (before: 46 and 43 an hour; 11 since)
    expect(o.flops).toBeLessThan(20);
  });

  it('a man lying down goes a short way on his belly, and one who walks forward firing halts on his feet', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), d = drillOf(L);
    const sq = until(L, 60, (q) => q.u.kind === 'inf' && q.phase === 'fight' && q.men.filter((m) => m.role === 'rifle' && height(m) === 0 && m.aim).length > 3);
    const m = sq.men.find((o) => o.role === 'rifle' && height(o) === 0 && o.aim)!, t = L.sim.t;
    m.spot = [m.x, m.y];
    d.go(sq, m, [m.x + 1, m.y], 'run', 4, t + 0.1);
    const far = Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y);
    if (far < 3.5) { expect(m.pose).toBe('crawl'); expect(m.until).toBeGreaterThan(t + far / m.v); }
    // (a long way he goes on his feet, and not so fast that it is over in a stride)
    // (toward the middle of his block, so that he is not held at the edge of its ring)
    m.pose = 'fire_prone';
    const to = Math.atan2(sq.u.x - m.x, sq.u.y - m.y);
    d.go(sq, m, [m.x + 14 * Math.sin(to), m.y + 14 * Math.cos(to)], 'run', 4, t + 5);
    expect(m.pose).toBe('run');
    m.pose = 'walk';
    d.arrive(sq, m);
    expect(m.pose).toBe('fire_stand');
  });

  it('a man through a gate goes on, though a second hedge meets the first beside it', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), s = L.sim;
    const g = { x: 1000, y: 1000, width: 3 };
    // (a hedge along the x axis with a gate in it, another that leaves it 6 m east of the gate and slants back over the way on)
    expect(L.hedges([
      { kind: 'hedgerow', points: [[940, 1000], [998.5, 1000]] }, { kind: 'hedgerow', points: [[1001.5, 1000], [1060, 1000]] },
      { kind: 'hedgerow', points: [[1006, 1000], [980, 1030]] },
    ] as never, [g] as never)).toBe(true);
    expect(s.gateOn(1000, 990, 1010, 1060)).toMatchObject({ x: 1000, y: 1000 });
    // on the far side, bound for a place beyond the second hedge: not back into the gate he came out of
    expect(s.gateOn(1000, 1002, 1010, 1060)).toBeNull();
    // and no man on foot goes 50 m round for a gate: over the bank he is sooner there
    expect(s.gateOn(955, 995, 950, 1005)).toBeNull();
    expect(s.gateOn(985, 995, 985, 1005)).toMatchObject({ x: 1000, y: 1000 });
    // a lorry goes on through till her tail is clear of it, and then no more round to its mouth (she went round and round)
    expect(s.gateOn(1000, 1002, 1010, 1060, 0, 3.5)).toMatchObject({ x: 1000, y: 1000 });
    expect(s.gateOn(1000, 1006, 1010, 1060, 0, 3.5)).toBeNull();
  });

  it('a lorry parks this side of a hedge she has no gate through', () => {
    const L = livePiece('normandy-1944', 7, ROWS), d = drillOf(L);
    const sq = [...d.squads.values()].find((q) => q.u.kind === 'mot' && q.veh.length)!, v = sq.veh[0], u = sq.u;
    // (a metres to its right, l metres behind its line)
    const at = (a: number, l: number): [number, number] => [u.x + a * Math.cos(u.face) - (l + u.d / 2) * Math.sin(u.face), u.y - a * Math.sin(u.face) - (l + u.d / 2) * Math.cos(u.face)];
    const lay = (l: number, gate?: number): void => {
      const [x, y] = at(gate ?? 0, l);
      expect(L.hedges([{ kind: 'hedgerow', points: gate === undefined ? [at(-150, l), at(150, l)] : [at(-150, l), at(gate - 2, l)] }, { kind: 'hedgerow', points: [at((gate ?? 0) + 2, l), at(150, l)] }] as never, (gate === undefined ? [] : [{ x, y, width: 4 }]) as never)).toBe(true);
    };
    [v.x, v.y] = at(0, 20);
    const p = at(0, 110);
    lay(70);
    const [x, y] = d.thisSide(sq, v, p), l = -((x - u.x) * Math.sin(u.face) + (y - u.y) * Math.cos(u.face)) - u.d / 2;
    expect(l).toBeGreaterThan(55);
    expect(l).toBeLessThan(67);
    // (one with a gate in it she goes through, and one hard behind the line is no place to park)
    lay(70, 20);
    expect(d.thisSide(sq, v, p)).toBe(p);
    lay(35);
    expect(d.thisSide(sq, v, p)).toBe(p);
  });

  it('a field gun stands where no house is in front of her, and is pushed clear of one as her target changes', () => {
    const L = livePiece('normandy-1944', 11, ROWS), d = drillOf(L), sq = [...d.squads.values()].find((q) => q.u.kind === 'art')!, u = sq.u;
    const guns = (): M[] => [...d.squads.values()].find((q) => q.u === u)!.men.filter((m) => m.role === 'gun'), dir = [Math.sin(u.face), Math.cos(u.face)], side = [dir[1], -dir[0]];
    // (a house 40 m before each of them, and one to the left of that)
    const homes = guns().flatMap((g) => [[g.x + 40 * dir[0], g.y + 40 * dir[1]], [g.x + 40 * dir[0] - 14 * side[0], g.y + 40 * dir[1] - 14 * side[1]]]).map(([x, y]) => ({ x, y, yaw: 0, long: 9, deep: 7 }));
    const shut = (g: M, x: number, y: number): boolean => homes.some((h) => {
      const l = Math.hypot(x - g.x, y - g.y), ux = (x - g.x) / l, uy = (y - g.y) / l, ox = h.x - g.x, oy = h.y - g.y, on = ox * ux + oy * uy;
      return on > 0 && on < Math.min(l, 80) && Math.abs(ox * uy - oy * ux) < 3;
    });
    expect(guns().every((g) => shut(g, g.x + 300 * dir[0], g.y + 300 * dir[1]))).toBe(true);
    expect(L.solids(homes as never)).toBe(homes.length);
    expect(guns().filter((g) => shut(g, g.x + 300 * dir[0], g.y + 300 * dir[1]))).toHaveLength(0);
    const shots = new Map<number, number | undefined>();
    let n = 0, through = 0;
    for (let i = 0; i < 1800 && !L.sim.over; i++) {
      L.tick(0.1, 1);
      for (const g of guns()) { if (g.shot !== undefined && g.shot !== shots.get(g.k) && g.aim) { n++; if (shut(g, g.aim[0], g.aim[1])) through++; } shots.set(g.k, g.shot); }
    }
    expect(n).toBeGreaterThan(40);
    expect(through).toBeLessThan(n / 20);
  }, 60000);

  it('nobody fires through the back of a friend, or before he has turned to his target: he waits, or steps across to a clear line', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), d = drillOf(L);
    let m!: M, aim!: [number, number];
    const across = (o: M): number => (o.x - m.x) * Math.cos(m.face) - (o.y - m.y) * Math.sin(m.face), ahead = (o: M): number => (o.x - m.x) * Math.sin(m.face) + (o.y - m.y) * Math.cos(m.face);
    const sq = until(L, 60, (q) => q.u.kind === 'inf' && q.phase === 'fight' && q.men.some((o) => {
      if (o.role !== 'rifle' || o.pose !== 'fire_prone' || !o.aim || o.v > 0 || o.pr || o.esc !== undefined || o.cover !== 'none' || !d.stands(q, o)) return false;
      m = o; aim = [o.x + 300 * Math.sin(o.face), o.y + 300 * Math.cos(o.face)];
      // (nobody near his line but those who lie, and room beside him)
      return !d.holds(q, o, aim) && [...d.squads.values()].every((s) => s.men.every((x) => x === o || Math.abs(across(x)) > 6 || Math.abs(ahead(x)) > 20));
    }));
    const mate = sq.men.find((o) => o !== m && o.role === 'rifle' && !o.pr && d.stands(sq, o))!, t = L.sim.t;
    Object.assign(mate, { x: m.x + 5 * Math.sin(m.face), y: m.y + 5 * Math.cos(m.face), v: 0 });
    mate.spot = [mate.x, mate.y];
    mate.pose = 'fire_prone';
    expect(d.holds(sq, m, aim)).toBe(false);
    mate.pose = 'fire_kneel';
    expect(d.holds(sq, m, aim)).toBe(true);
    expect(m.burst).toBeCloseTo(t + 0.3, 5);
    expect(m.pose).toBe('fire_prone');
    // (held up for two seconds, by one who kneels there still)
    m.bar = t - 2;
    expect(d.holds(sq, m, aim)).toBe(true);
    expect(m.pose).toBe('crawl');
    const by = Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y);
    expect(by).toBeGreaterThan(0.8);
    expect(by).toBeLessThan(3);
    [m.x, m.y] = m.spot; m.pose = 'fire_prone'; m.v = 0;
    expect(d.holds(sq, m, aim)).toBe(false);
    m.face += 1;
    expect(d.holds(sq, m, aim)).toBe(true);
  });

  it('the men beside a gunner or an officer stay where they lie while he looks about', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), d = drillOf(L);
    let n = 0;
    const still = (sq: Sq, m: M): boolean => d.stands(sq, m) && !(m.v > 0 && GOING.has(m.pose)) && !m.hp;
    until(L, 60, (sq) => sq.u.kind === 'inf' && sq.phase === 'fight');
    for (const sq of d.squads.values()) {
      if (sq.u.kind !== 'inf' || (sq.phase !== 'fight' && sq.phase !== 'hold')) continue;
      const by = sq.men.filter((m) => m.pr && still(sq, m)).map((m) => ({ m, L: d.leadOf(sq, m) })).filter((o) => o.L && o.L.role !== 'gun' && still(sq, o.L));
      const face = new Map(by.map((o) => [o.L!, o.L!.face]));
      for (let k = 0; k < 4; k++) d.pairs(sq);
      const was = by.map((o) => [...o.m.spot]);
      // (he looks 30 degrees to one side and to the other, a look each)
      for (let k = 0; k < 6; k++) {
        for (const [l, f] of face) l.face = f + (k % 2 ? 0.52 : -0.52);
        d.pairs(sq);
        by.forEach((o, i) => { n++; expect(Math.hypot(o.m.spot[0] - was[i][0], o.m.spot[1] - was[i][1]), `block ${sq.u.id}, man ${o.m.n}`).toBeLessThan(0.3); });
      }
    }
    expect(n).toBeGreaterThan(100);
  });

  it('a tank keeps to her side of her platoon leader, in line and in wedge, and one left behind makes for that same place', () => {
    const L = livePiece('normandy-1944', 7, ROWS), d = drillOf(L);
    let last!: M;
    const sq = until(L, 5, (q) => {
      const tanks = q.men.filter((m) => m.role === 'tank' && d.stands(q, m));
      last = tanks.find((m) => m.k === 3)!;
      return q.u.kind === 'arm' && (q.phase === 'deploy' || q.phase === 'bound') && q.speed > 3 && tanks.length === 4 && last.tm?.ph === q.phase;
    });
    for (const m of sq.men.filter((o) => o.role === 'tank' && o.k > 0)) {
      const line = d.mindPlace(sq.u, m, 'line')[0] - d.mindPlace(sq.u, sq.men.find((o) => o.k === 0)!, 'line')[0], wedge = d.mindPlace(sq.u, m, 'wedge')[0];
      expect(Math.sign(line)).toBe(Math.sign(wedge));
    }
    // (left 90 m behind, she made for a rifleman's place at the other end of the block, and at each order for her own again)
    const fx = Math.sin(sq.u.face), fy = Math.cos(sq.u.face), own = d.mindPlace(sq.u, last, 'wedge')[0];
    last.x = sq.u.x - 90 * fx; last.y = sq.u.y - 90 * fy;
    for (let k = 0; k < 20; k++) {
      L.tick(0.1, 1);
      const [rx, ry] = [Math.cos(sq.u.face), -Math.sin(sq.u.face)];
      expect(Math.abs((last.slotAt[0] - sq.u.x) * rx + (last.slotAt[1] - sq.u.y) * ry - own)).toBeLessThan(12);
    }
  });

  it('a gun crew keeps its posts while she is laid a few degrees over and back', () => {
    const L = livePiece('normandy-1944', 14, ROWS), d = drillOf(L);
    let n = 0;
    until(L, 40, (sq) => sq.phase === 'battery');
    for (const sq of d.squads.values()) {
      if (sq.phase !== 'battery') continue;
      const guns = sq.men.filter((m) => m.role === 'gun' && m.v === 0), face = guns.map((g) => g.face);
      const crew = sq.men.filter((m) => m.pr && guns.includes(d.leadOf(sq, m)!) && !m.hp && d.stands(sq, m));
      for (let k = 0; k < 4; k++) d.pairs(sq);
      const was = crew.map((m) => [...m.spot]);
      for (let k = 0; k < 6; k++) {
        guns.forEach((g, i) => { g.face = face[i] + (k % 2 ? 0.12 : -0.05); });
        d.pairs(sq);
        crew.forEach((m, i) => { n++; expect(Math.hypot(m.spot[0] - was[i][0], m.spot[1] - was[i][1]), `block ${sq.u.id}, man ${m.n}`).toBeLessThan(0.1); });
      }
    }
    expect(n).toBeGreaterThan(20);
  });

  it('a block that is jostled as it goes keeps its way, and its men theirs', () => {
    const L = livePiece('normandy-1944', 3, ROWS);
    const sq = until(L, 20, (q) => q.u.kind === 'inf' && q.u.side === 'att' && q.phase === 'deploy' && q.speed > 1.5), way = sq.heading, shove = sq.speed * 0.16;
    let turned = 0;
    for (let k = 0; k < 30; k++) {
      // (a little further back than it steps on, and as far on again, a step each, as the block beside it shoves it)
      const j = k % 2 ? shove : -shove;
      sq.u.x += Math.sin(way) * j; sq.u.y += Math.cos(way) * j;
      L.tick(0.1, 1);
      if (Math.abs(wrap(sq.heading - way)) > 1) turned++;
    }
    // (before: at every other step)
    expect(turned).toBe(0);
  });

  it('a block shoved back a few metres in its attack stays down and fires: its men do not walk back with it', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L);
    const sq = until(L, 60, (q) => q.u.kind === 'inf' && q.u.side === 'att' && q.phase === 'bound' && q.speed > 1);
    const fx = Math.sin(sq.u.face), fy = Math.cos(sq.u.face), men = sq.men.filter((m) => m.role === 'rifle' && !m.pr && m.esc === undefined && d.stands(sq, m));
    const s0 = sq.u.x * fx + sq.u.y * fy;
    let at: number[] = [], back = 0;
    for (let k = 0; k < 40; k++) {
      // (3 m/s back, whatever it wants, for four seconds)
      const s = sq.u.x * fx + sq.u.y * fy, to = s0 - 0.3 * (k + 1);
      sq.u.x += fx * (to - s); sq.u.y += fy * (to - s);
      L.tick(0.1, 1);
      if (k === 15) at = men.map((m) => m.x * fx + m.y * fy);
    }
    const stood = men.filter((m) => d.stands(sq, m) && m.fell === undefined && m.esc === undefined);
    men.forEach((m, i) => { if (stood.includes(m) && at[i] - (m.x * fx + m.y * fy) > 2) back++; });
    expect(stood.length).toBeGreaterThan(15);
    expect(back / stood.length).toBeLessThan(0.25);
  });

  it('nobody turns back for a tank behind him, and a block does not change its mind between a bound and a fight every second', () => {
    const L = livePiece('prokhorovka-1943', 17, ROWS), d = drillOf(L), was = new Map<M, number | undefined>(), ph = new Map<Sq, [string, number]>();
    let picked = 0, behind = 0, short = 0, turns = 0;
    while (!L.sim.over && L.sim.t < 200) {
      L.tick(0.1, 1);
      for (const sq of d.squads.values()) {
        const p = ph.get(sq);
        if (!p || p[0] !== sq.phase) {
          if (p && ((p[0] === 'fight' && sq.phase === 'bound') || (p[0] === 'bound' && sq.phase === 'fight'))) { turns++; if (L.sim.t - p[1] < 1.9) short++; }
          ph.set(sq, [sq.phase, L.sim.t]);
        }
        if (sq.u.kind !== 'inf') continue;
        for (const m of sq.men) {
          if (m.esc !== undefined && was.get(m) === undefined) {
            picked++;
            // (well behind him, the way the block goes)
            if ((m.spot[0] - m.x) * Math.sin(sq.heading) + (m.spot[1] - m.y) * Math.cos(sq.heading) < -12 && sq.speed > 1) behind++;
          }
          was.set(m, m.esc);
        }
      }
    }
    expect(picked).toBeGreaterThan(20);
    expect(behind).toBe(0);
    expect(turns).toBeGreaterThan(5);
    expect(short).toBe(0);
  });

  it('a fight\'s base of fire goes to ground about where it is: it does not run back into line', () => {
    const L = livePiece('prokhorovka-1943', 17, ROWS), d = drillOf(L), ph = new Map<Sq, string>(), look: { sq: Sq; m: M; x: number; y: number; t: number }[] = [];
    let n = 0, ran = 0;
    while (!L.sim.over) {
      L.tick(0.1, 1);
      for (const sq of d.squads.values()) {
        if (sq.u.kind === 'inf' && sq.u.side === 'att' && sq.phase === 'fight' && ph.get(sq) === 'bound') for (const m of sq.men) if (m.role === 'rifle' && !m.pr && d.stands(sq, m)) look.push({ sq, m, x: m.x, y: m.y, t: L.sim.t });
        ph.set(sq, sq.phase);
      }
      for (let i = look.length - 1; i >= 0; i--) {
        const o = look[i];
        if (L.sim.t < o.t + 8) continue;
        look.splice(i, 1);
        if (o.m.fell !== undefined || o.sq.phase !== 'fight') continue;
        n++;
        // (away from the enemy, against the block's front)
        if ((o.m.x - o.x) * Math.sin(o.sq.u.face) + (o.m.y - o.y) * Math.cos(o.sq.u.face) < -5) ran++;
      }
    }
    expect(n).toBeGreaterThan(300);
    // (before: 13 in 100)
    expect(ran / n).toBeLessThan(0.06);
  });

  it('a machine gun team pushed along by friends coming through takes up its guns and goes with them, then sets them up again', () => {
    const b = new LandBattle(withTeams(sampleTicket('plains', 1.3, { seed: 5, nat: { att: 'USA', def: 'GER' }, style: { att: 'methodical', def: 'bold' } })));
    const drill = b.drillOn({ sections: true, teamwork: true }) as unknown as D, u = b.units.find((x) => x.team === 'mg' && x.side === 'def')!;
    const sq = drill.squads.get(u.id)!, guns = sq.men.filter((m) => m.role === 'hmg'), still = (m: M): boolean => !GOING.has(m.pose) && m.v === 0;
    while (b.t < 60) b.step();
    expect(guns.every(still)).toBe(true);
    const was = new Map(sq.men.map((m) => [m, GOING.has(m.pose)])), turns = new Map<M, number[]>();
    let most = 0;
    const watch = (): void => {
      b.step();
      for (const m of sq.men) {
        const g = GOING.has(m.pose), at = turns.get(m) ?? [];
        if (m.fell === undefined && g !== was.get(m)) at.push(b.t);
        was.set(m, g); turns.set(m, at.filter((t) => t > b.t - 3));
        most = Math.max(most, turns.get(m)!.length);
      }
    };
    // (as sim.spread eases a block off the ground of one marching through it: three metres a second, for 30 seconds)
    const from = u.x;
    for (let i = 0; i < 300; i++) { u.x += 0.3 * (from > 1000 ? -1 : 1); watch(); }
    expect(guns.every((m) => Math.hypot(m.x - u.x, m.y - u.y) < 70)).toBe(true);
    for (let i = 0; i < 300; i++) watch();
    expect(guns.every(still)).toBe(true);
    // (before: a gunner and his crew started and stopped 12 times in three seconds)
    expect(most).toBeLessThan(5);
  });

  it('a company that goes round something on its way in keeps its line: it does not run together into a crowd', () => {
    // (two American companies before Le Mesnil that turn along the hedges at 70 to 110 seconds, the enemy before them)
    const L = livePiece('normandy-1944', 11, ROWS), d = drillOf(L);
    let least = Infinity, looks = 0;
    // How long its line is, end to end, whichever way it lies: four in five of its riflemen.
    const line = (men: M[]): number => Math.max(...[0, 1, 2, 3, 4, 5, 6, 7].map((k) => {
      const at = men.map((m) => m.x * Math.cos((k * Math.PI) / 8) + m.y * Math.sin((k * Math.PI) / 8)).sort((p, q) => p - q);
      return at[Math.floor(at.length * 0.9)] - at[Math.floor(at.length * 0.1)];
    }));
    while (L.sim.t < 125) {
      L.tick(0.1, 1);
      if (L.sim.t < 70 || Math.round(L.sim.t * 10) % 20) continue;
      for (const sq of d.squads.values()) {
        const men = sq.men.filter((m) => m.fell === undefined && m.role === 'rifle');
        if (sq.u.kind !== 'inf' || sq.u.side !== 'att' || men.length < 60) continue;
        least = Math.min(least, line(men)); looks++;
      }
    }
    expect(looks).toBeGreaterThan(50);
    // (before: 46 metres)
    expect(least).toBeGreaterThan(65);
  });

  it('an assault that halts before the enemy lies as deep as it came, not all in one straight row', () => {
    const L = livePiece('prokhorovka-1943', 17, ROWS), d = drillOf(L);
    let most = 0, looks = 0;
    while (L.sim.t < 200) {
      L.tick(0.1, 1);
      if (L.sim.t < 160 || Math.round(L.sim.t * 10) % 50) continue;
      for (const sq of d.squads.values()) {
        const men = sq.men.filter((m) => m.fell === undefined && m.role === 'rifle');
        if (sq.u.kind !== 'inf' || sq.u.side !== 'att' || sq.phase !== 'fight' || men.length < 40) continue;
        // The most of its riflemen in any strip three metres deep across its front.
        const on = men.map((m) => (m.x - sq.u.x) * Math.sin(sq.u.face) + (m.y - sq.u.y) * Math.cos(sq.u.face));
        most = Math.max(most, Math.max(...on.map((p) => on.filter((q) => q >= p && q < p + 3).length)) / men.length); looks++;
      }
    }
    expect(looks).toBeGreaterThan(10);
    // (before: 41 in 100)
    expect(most).toBeLessThan(0.3);
  });
});
