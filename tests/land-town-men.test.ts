// The drawn men of a land battle among houses, lorries and hedges (src/battle/land/drill.ts, round.ts), 24 December 2026.
// The faults, each with its check below: men climbed into their lorry through her side, ran through a parked lorry or a
// wreck from end to end, were left a thousand metres behind by a lorry held up in a town, or ran on the spot at a wall; a
// division held up by the one before it jogged to and fro; what trails a tank division swung about it like a broom as it
// turned; men walked down the middle of a hedge; lorried men got down
// for a moment's jam; a lorry turned about among the men who had just climbed down.
import { describe, expect, it } from 'vitest';
import { sampleTicket } from '../src/battle/land';
import { livePiece, liveTicket, type LiveBattle, type LiveOpts } from '../src/battle/land/live';

/** The rows as his game sends them (Release2Ship.cpp), 23 December 2026. */
const ROWS: LiveOpts = {
  me: null, setup: false, platoons: false, cutters: true, hide: true, relief: true, rider: true, phones: true, bearers: true, patrol: true, captured: true, worn: true, escort: true, life: true, shellwise: true,
  tankmind: true, pierce: true, runs: true, longshot: true, sight: true, exits: true, fallen: true, ownpace: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, trucks: true, wet: true,
  wrecks: true, ownkit: true, soundranging: true, snowquiet: true, crossing: true,
};
interface M { role: string; pose: string; x: number; y: number; v: number; face: number; until: number; spot: [number, number]; slotAt: [number, number]; went?: number; fell?: number; job?: unknown; pr?: unknown; esc?: number; hp?: string; dodged?: number; bend?: [number, number]; aim?: [number, number]; k: number }
interface Sq { u: { id: number; kind: string; side: string; x: number; y: number; face: number; w: number; d: number }; men: M[]; veh: M[]; phase: string; speed: number; heading: number; harm: number; nextThink: number; down: boolean; boarding?: number; hop?: unknown; left?: number; of?: number; esc?: string }
interface D {
  squads: Map<number, Sq>; stands(sq: Sq, m: M): boolean; hullFace(v: M): number; arrive(sq: Sq, m: M): void; pairs(sq: Sq): void; leadOf(sq: Sq, m: M): M | undefined;
  houses: { meets(ax: number, ay: number, bx: number, by: number, r: number): boolean } | null;
}
const drillOf = (L: LiveBattle): D => L.drill as unknown as D;
const RIDES = new Set(['tank', 'lorry', 'gun']), GOING = new Set(['walk', 'run', 'advance', 'creep', 'crawl', 'flee']);
const foot = (d: D, sq: Sq, m: M): boolean => !RIDES.has(m.role) && m.fell === undefined && !m.job && m.pose !== 'mounted' && m.pose !== 'ride' && d.stands(sq, m);

/** A battle at the first step from t0 on at which a block of the drill's answers 'want'. */
function until(L: LiveBattle, t0: number, want: (sq: Sq) => boolean): Sq {
  while (!L.sim.over) {
    L.tick(0.1, 1);
    if (L.sim.t < t0) continue;
    for (const sq of drillOf(L).squads.values()) if (want(sq)) return sq;
  }
  throw new Error('no such block');
}

/** Lorried infantry attack over open country with a farmhouse every ninety metres. */
function lorries(seed: number): LiveBattle {
  const T = sampleTicket('plains', 1.4, { seed, nat: { att: 'USA', def: 'GER' }, style: { att: 'bold', def: 'static' } });
  for (const f of T.att.forces) if (f.kind === 'inf') f.kind = 'mot';
  const L = liveTicket(T, ROWS), f = L.sim.field, homes = [];
  for (let y = f.h * 0.2; y < f.h * 0.75; y += 90) for (let x = 60 + (Math.round(y / 90) % 2) * 45; x < f.w - 60; x += 90) homes.push({ x, y, yaw: (x * 7 + y) % 3, long: 12, deep: 8 });
  expect(L.solids(homes)).toBe(homes.length);
  return L;
}

/** Where a point lies by a vehicle: metres on past her middle, and out to her side. */
const by = (d: D, v: M, x: number, y: number): [number, number] => {
  const a = d.hullFace(v), ox = x - v.x, oy = y - v.y;
  return [ox * Math.sin(a) + oy * Math.cos(a), Math.abs(ox * Math.cos(a) - oy * Math.sin(a))];
};

describe('the drawn men among houses, lorries and hedges', () => {
  it('lorried men climb in by the tail, keep up with their lorries through a town, never run on the spot, and she waits for them', () => {
    const L = lorries(3), d = drillOf(L), was = new Map<M, { x: number; y: number; pose: string; n: number }>(), stood = new Map<M, boolean>();
    let side = 0, tail = 0, far = 0, spot = 0, among = 0;
    const bed = ([on, off]: [number, number]): boolean => Math.abs(on) < 2.8 && off < 0.9;
    while (!L.sim.over && L.sim.t < 240) {
      L.tick(0.1, 1);
      for (const sq of d.squads.values()) {
        if (sq.u.kind !== 'mot') continue;
        for (const m of sq.men) {
          const p = was.get(m);
          if (!foot(d, sq, m)) { was.delete(m); continue; }
          if (p) for (const v of sq.veh) {
            if (v.v > 0 || !bed(by(d, v, m.x, m.y))) continue;
            const from = by(d, v, p.x, p.y);
            if (!bed(from)) { if (from[0] <= -2.8) tail++; else side++; }
          }
          if (Math.hypot(m.x - sq.u.x, m.y - sq.u.y) - Math.hypot(sq.u.w, sq.u.d) / 2 > 100) far += 0.1;
          const n = p && p.pose === m.pose && GOING.has(m.pose) && m.v > 0 && !m.hp && Math.hypot(m.x - p.x, m.y - p.y) < 0.01 ? p.n + 1 : 0;
          if (n === 10) spot++;
          was.set(m, { x: m.x, y: m.y, pose: m.pose, n });
        }
        // (a parked lorry sets off within ten seconds of the last man down: is one of them right by her?)
        for (const v of sq.veh) {
          if (stood.get(v) && v.v > 0 && sq.left !== undefined && L.sim.t - sq.left < 10 && sq.phase !== 'flee' && sq.men.some((m) => foot(d, sq, m) && Math.hypot(m.x - v.x, m.y - v.y) < 5)) among++;
          stood.set(v, v.pose === 'parked' && v.v === 0);
        }
      }
    }
    expect(tail).toBeGreaterThan(300);
    expect(side).toBeLessThan(tail / 2);
    expect(far).toBeLessThan(1000);
    expect(spot).toBeLessThan(5);
    expect(among).toBe(0);
  }, 300_000);

  it('a division shoved to and fro behind another halts, and goes on once it gets clear', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L);
    const sq = until(L, 60, (q) => q.u.kind === 'inf' && q.u.side === 'att' && q.phase === 'bound' && q.speed > 1);
    const x = sq.u.x, y = sq.u.y, fx = Math.sin(sq.u.face), fy = Math.cos(sq.u.face);
    let going = 0, all = 0;
    for (let k = 0; k < 100; k++) {
      const s = 0.3 * [0, 1, 2, 3, 2, 1][k % 6];
      sq.u.x = x + fx * s; sq.u.y = y + fy * s;
      L.tick(0.1, 1);
      if (k >= 60) for (const m of sq.men) if (foot(d, sq, m) && m.esc === undefined && !m.pr) { all++; if (m.v > 1 && GOING.has(m.pose)) going++; }
    }
    expect(going / all).toBeLessThan(0.1);
    expect(sq.speed).toBe(0);
    for (let k = 0; k < 35; k++) { sq.u.x = x + fx * 0.3 * k; sq.u.y = y + fy * 0.3 * k; L.tick(0.1, 1); }
    expect(sq.speed).toBeGreaterThan(1);
  });

  it('what goes with a tank division trails it round a turn, and is not swung about it', () => {
    const L = livePiece('prokhorovka-1943', 3, ROWS), d = drillOf(L);
    const sq = until(L, 20, (q) => q.u.kind === 'mot' && q.of !== undefined && q.u.d > 0), own = d.squads.get(sq.of!)!.u;
    const x = own.x, y = own.y, f0 = own.face, far = (): number => Math.hypot(sq.u.x - x, sq.u.y - y), R = far();
    let most = 0, lx = sq.u.x, ly = sq.u.y;
    for (let k = 0; k < 400; k++) {
      own.x = x; own.y = y; own.face = f0 + 1.5;
      L.tick(0.1, 1);
      own.x = x; own.y = y; own.face = f0 + 1.5;
      most = Math.max(most, Math.hypot(sq.u.x - lx, sq.u.y - ly));
      lx = sq.u.x; ly = sq.u.y;
    }
    const a = Math.atan2(x - sq.u.x, y - sq.u.y);
    // (never faster than a lorry at a walk; and behind it at last)
    expect(most).toBeLessThan(2);
    expect(Math.abs(Math.atan2(Math.sin(a - f0 - 1.5), Math.cos(a - f0 - 1.5)))).toBeLessThan(0.2);
  });

  it('a man goes round a wreck in his way, not through her', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L);
    expect(L.solids([{ x: 5, y: 5, yaw: 0, long: 4, deep: 4 }])).toBe(1);
    const sq = until(L, 30, (q) => q.u.kind === 'inf' && q.phase !== 'flee' && q.men.some((m) => foot(d, q, m) && m.role === 'rifle' && !m.pr));
    const m = sq.men.find((q) => foot(d, sq, q) && q.role === 'rifle' && !q.pr)!, tanks = [...d.squads.values()].find((q) => q.u.kind === 'arm' && !q.esc && q.men.some((v) => v.role === 'tank' && v.fell === undefined))!;
    const v = tanks.men.find((q) => q.role === 'tank' && q.fell === undefined)!, x = m.x, y = m.y;
    let through = 0, end = 99;
    sq.nextThink = Infinity;
    for (let k = 0; k < 70 && end > 1; k++) {
      Object.assign(v, { x: x + 9, y, face: 0, v: 0, went: 0, pose: 'halt', spot: [x + 9, y], fell: L.sim.t - 30 });
      Object.assign(m, { pose: 'run', v: 4, until: Infinity, spot: [x + 18, y], esc: undefined, aim: undefined, hp: undefined });
      L.tick(0.1, 1);
      const [on, off] = by(d, v, m.x, m.y);
      if (Math.abs(on) < 2.5 && off < 1.2) through++;
      end = Math.hypot(m.x - x - 18, m.y - y);
    }
    expect(through).toBe(0);
    expect(end).toBeLessThan(2);
  });

  it('men go along beside a hedge, not down its middle', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L), u = [...d.squads.values()].find((q) => q.u.kind === 'inf' && q.u.side === 'att')!.u;
    const fx = Math.sin(u.face), fy = Math.cos(u.face), at = (a: number, l: number): [number, number] => [u.x + fy * a + fx * l, u.y - fx * a + fy * l];
    // (three banks along its way)
    expect(L.hedges([-24, 0, 24].map((a) => ({ kind: 'hedgerow', points: [at(a, u.d / 2 + 5), at(a, u.d / 2 + 260)] })) as never, [])).toBe(true);
    const x0 = u.x, y0 = u.y;
    let on = 0, near = 0;
    while (L.sim.t < 90) {
      L.tick(0.1, 1);
      const sq = d.squads.get(u.id)!;
      for (const m of sq.men) {
        if (!foot(d, sq, m) || !GOING.has(m.pose) || m.v < 1) continue;
        const a = (m.x - x0) * fy - (m.y - y0) * fx, l = (m.x - x0) * fx + (m.y - y0) * fy;
        if (l < u.d / 2 + 10 || l > u.d / 2 + 250 || Math.abs(Math.cos(m.face - u.face)) < 0.9) continue;
        const off = Math.min(...[-24, 0, 24].map((q) => Math.abs(a - q)));
        if (off < 3) { near++; if (off < 1) on++; }
      }
    }
    expect(near).toBeGreaterThan(500);
    expect(on / near).toBeLessThan(0.2);
  });

  it('lorried men stay aboard in a moment\'s jam, and mount again soon when their division has left them behind', () => {
    const L = lorries(3), d = drillOf(L), jam = new Map<Sq, { x: number; y: number; n: number }>(), left = new Map<Sq, { n: number; x: number; y: number }>();
    let held = 0, down = 0, gone = 0, up = 0;
    while (!L.sim.over && L.sim.t < 200) {
      for (const [sq, j] of jam) if (j.n < 25) { sq.u.x = j.x; sq.u.y = j.y; }
      L.tick(0.1, 1);
      for (const sq of d.squads.values()) {
        if (sq.u.kind !== 'mot') continue;
        const j = jam.get(sq), g = left.get(sq);
        // (each held where it is for two and a half seconds, once, on its way up)
        if (!j) { if (!sq.down && sq.speed > 5 && sq.phase === 'deploy') { jam.set(sq, { x: sq.u.x, y: sq.u.y, n: 0 }); held++; } }
        else if (j.n < 25) { j.n++; if (sq.down) { down++; j.n = 99; } }
        // (each once down and all off: carried 200 m on, and on at eight metres a second)
        if (!g) { if (sq.down && sq.hop === undefined && sq.boarding === undefined && sq.left !== undefined && L.sim.t > sq.left + 5 && sq.phase !== 'flee') { left.set(sq, { n: 0, x: sq.u.x - Math.sin(sq.u.face) * 200, y: sq.u.y - Math.cos(sq.u.face) * 200 }); gone++; } }
        else if (g.n < 35) { g.n++; g.x += Math.sin(sq.u.face) * 0.8 * -1; g.y += Math.cos(sq.u.face) * 0.8 * -1; sq.u.x = g.x; sq.u.y = g.y; if (sq.boarding !== undefined) { up++; g.n = 99; } }
      }
    }
    expect(held).toBeGreaterThan(2);
    expect(down).toBe(0);
    expect(gone).toBeGreaterThan(2);
    expect(up).toBeGreaterThan(gone / 2);
  }, 300_000);

  it('men who go with a tank let her go once their own division has moved off elsewhere', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L);
    const sq = until(L, 30, (q) => q.u.kind === 'inf' && q.phase !== 'flee' && q.men.filter((m) => foot(d, q, m) && m.esc !== undefined).length > 1);
    const men = sq.men.filter((m) => foot(d, sq, m) && m.esc !== undefined), x = sq.u.x + 250 * Math.cos(sq.u.face), y = sq.u.y - 250 * Math.sin(sq.u.face);
    for (let k = 0; k < 20; k++) { sq.u.x = x; sq.u.y = y; L.tick(0.1, 1); }
    expect(men.filter((m) => m.fell === undefined && m.esc !== undefined).length).toBe(0);
  });

  it('a stretcher bearer who is there first kneels till his mate comes', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L), still = new Map<M, { x: number; y: number; n: number }>();
    let trod = 0, fetched = 0;
    while (!L.sim.over && L.sim.t < 240) {
      L.tick(0.1, 1);
      for (const sq of d.squads.values()) for (const m of sq.men) {
        if (!m.job) { still.delete(m); continue; }
        const p = still.get(m), n = p && m.pose === 'walk' && Math.hypot(m.x - p.x, m.y - p.y) < 0.01 ? p.n + 1 : 0;
        if (!p) fetched++;
        if (n === 5) trod++;
        still.set(m, { x: m.x, y: m.y, n });
      }
    }
    expect(fetched).toBeGreaterThan(5);
    expect(trod).toBe(0);
  }, 300_000);

  it('one who steps out of a tank\'s way is on a knee there, not flat, and the men round a leader go his way round a house', () => {
    const L = livePiece('normandy-1944', 3, ROWS), d = drillOf(L);
    const sq = until(L, 60, (q) => q.u.kind === 'inf' && q.u.side === 'att' && q.phase === 'bound' && q.speed > 1);
    const m = sq.men.find((q) => foot(d, sq, q) && q.role === 'rifle' && !q.pr)!;
    Object.assign(m, { pose: 'run', v: 4.5, dodged: L.sim.t, aim: undefined, esc: undefined }); sq.harm = 0;
    d.arrive(sq, m);
    expect(m.pose).toBe('wait');
    const pr = sq.men.find((q) => foot(d, sq, q) && q.pr && d.leadOf(sq, q)?.role === 'officer')!, K = d.leadOf(sq, pr)!;
    Object.assign(K, { pose: 'run', v: 4, spot: [K.x + 20, K.y], bend: [K.x, K.y + 10] });
    Object.assign(pr, { x: K.x - 1, y: K.y - 1 });
    d.pairs(sq);
    // (on along his way to the corner, not off to where his place lies)
    expect(pr.spot[1] - K.y).toBeGreaterThan(pr.spot[0] - K.x + 1);
  });
});
