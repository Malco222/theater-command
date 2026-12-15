// Tanks with minds of their own (release 2; Brian, 25 November 2026, 15:57Z: "i dont want the tanks and vehicles doing
// the exact same thing as each other. i want everything to see like it has its own mind"), with the tanks helper's
// plain mends beside it: no vehicle drawn inside another (AI-2), a shell drawn going through a tank's armour only into
// the tank the rules knock out (HITS-1), armoured infantry falling to a round at them (HITS-2) and never in their seats
// as their block leaves the field (HITS-3), and the killing shell's hole on a tank already full of scars (HITS-8).
// Looks only: a battle ends the very same with the drill off, the switch off or on.
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle } from '../src/battle/land/live';
import { DRILL, type Round } from '../src/battle/land/drill';

const UPTO = 200;
// (his rows on, as the playtest ran them)
const ROWS = {
  me: null, platoons: true, staff: true, radio: true, hide: true, armour: true, names: true, relief: true, rider: true, cutters: true,
  phones: true, patrol: true, captured: true, worn: true, wrecks: true, wet: true, blast: true, escort: true, trucks: true, mech: true,
  spg: true, td: true, cars: true, aa: true, light: true,
};

interface InMan { k: number; j?: number; role: string; pose: string; x: number; y: number; face: number; went?: number; fell?: number; ml?: string; roadF?: number; marks?: unknown[][] }
interface InSquad { u: { id: number; side: string; kind: string; state: string; figures: number; y: number }; men: InMan[]; veh: InMan[]; of?: number; esc?: boolean }
const HULLS = (DRILL as unknown as { hulls: { tank: [number, number]; lorry: [number, number]; gun: [number, number]; models: Record<string, [number, number]> } }).hulls;

/** How far two boxes (centre, facing, length, width) overlap: 0 when they are apart. */
function overlap(a: InMan, al: [number, number], b: InMan, bl: [number, number]): number {
  const ax = [[Math.sin(a.face), Math.cos(a.face)], [Math.cos(a.face), -Math.sin(a.face)], [Math.sin(b.face), Math.cos(b.face)], [Math.cos(b.face), -Math.sin(b.face)]];
  const ext = (m: InMan, [L, W]: [number, number], x: number, y: number): number => Math.abs(Math.sin(m.face) * x + Math.cos(m.face) * y) * L / 2 + Math.abs(Math.cos(m.face) * x - Math.sin(m.face) * y) * W / 2;
  let least = Infinity;
  for (const [x, y] of ax) {
    const o = ext(a, al, x, y) + ext(b, bl, x, y) - Math.abs((b.x - a.x) * x + (b.y - a.y) * y);
    if (o <= 0) return 0;
    least = Math.min(least, o);
  }
  return least;
}

interface Run {
  L: LiveBattle; result: string; frames: number; overlapped: number; deepest: number; moves: number; together: number;
  spread: number[]; tankShots: number; onMove: number; duel: number; struck: number; through: number; throughLived: number;
  mechFell: number; mechNoRound: number; mechGoneFell: number; hulls: number;
}

function run(key: string, seed: number, opts: Record<string, unknown>, drill = true): Run {
  const L = livePiece(key, seed, { ...ROWS, ...opts } as never);
  if (!drill) (L.sim as unknown as { drill: unknown }).drill = null;
  const squads = drill ? (L.drill as unknown as { squads: Map<number, InSquad> }).squads : new Map<number, InSquad>();
  const R: Run = { L, result: '', frames: 0, overlapped: 0, deepest: 0, moves: 0, together: 0, spread: [], tankShots: 0, onMove: 0, duel: 0, struck: 0, through: 0, throughLived: 0, mechFell: 0, mechNoRound: 0, mechGoneFell: 0, hulls: 0 };
  const moving = new Map<InMan, boolean>(), worn = new Set<string>(), kills = new Set<string>(), seen = { n: 0 };
  const hull = (sq: InSquad, m: InMan): [number, number] => HULLS.models[(m.ml ?? '').split('|')[0]] ?? (m.role === 'lorry' ? HULLS.lorry : m.role === 'gun' ? HULLS.gun : HULLS.tank);
  for (let i = 0; !L.sim.over && L.sim.t < UPTO - 1e-6; i++) {
    L.tick(0.1, 1);
    if (!drill) continue;
    const t = L.sim.t;
    // Main tanks: who starts or stops on the very tick a mate of hers does.
    for (const sq of squads.values()) {
      if (sq.u.kind !== 'arm' || sq.esc || sq.of !== undefined) continue;
      const changed: InMan[] = [];
      for (const m of sq.men) {
        if (m.role !== 'tank' || m.fell !== undefined || m.k >= sq.u.figures) continue;
        const mv = (m.went ?? 0) > 0.3, was = moving.get(m);
        if (was !== undefined && was !== mv) changed.push(m);
        moving.set(m, mv);
      }
      R.moves += changed.length;
      if (changed.length >= 2) R.together += changed.length;
    }
    // Every vehicle drawn, every half second: none inside another (a gun and her own tractor are hooked on).
    if (i % 5 === 0) {
      R.frames++;
      const vs: [InSquad, InMan, [number, number]][] = [];
      for (const sq of squads.values()) {
        const up = sq.u.state !== 'gone' && sq.u.state !== 'withdrawn';
        for (const m of sq.men) if ((m.role === 'tank' || m.role === 'gun') && (m.fell !== undefined || (up && (m.j !== undefined || m.k < sq.u.figures)))) vs.push([sq, m, hull(sq, m)]);
        if (up) for (const v of sq.veh) vs.push([sq, v, hull(sq, v)]);
      }
      R.hulls = Math.max(R.hulls, vs.length);
      let any = false;
      for (let a = 0; a < vs.length; a++) for (let b = a + 1; b < vs.length; b++) {
        const [qa, ma, ha] = vs[a], [qb, mb, hb] = vs[b];
        if (Math.abs(ma.x - mb.x) > 9 || Math.abs(ma.y - mb.y) > 9 || (ma.fell !== undefined && mb.fell !== undefined)) continue;
        if (qa === qb && (ma.role === 'gun') !== (mb.role === 'gun')) continue;
        const fa = { ...ma, face: ma.role === 'lorry' ? ma.roadF ?? ma.face : ma.face }, fb = { ...mb, face: mb.role === 'lorry' ? mb.roadF ?? mb.face : mb.face };
        const d = overlap(fa, ha, fb, hb);
        if (d > 0.1) { any = true; R.deepest = Math.max(R.deepest, d); }
      }
      if (any) R.overlapped++;
      // A platoon at a halt: each tank's nearest mate.
      for (const sq of squads.values()) {
        if (sq.u.kind !== 'arm' || sq.esc || sq.of !== undefined) continue;
        const ts = sq.men.filter((m) => m.role === 'tank' && m.fell === undefined && m.k < sq.u.figures);
        if (ts.length < 3 || ts.some((m) => (m.went ?? 0) > 0.3)) continue;
        for (const a of ts) R.spread.push(Math.min(...ts.filter((b) => b !== a).map((b) => Math.hypot(a.x - b.x, a.y - b.y))));
      }
    }
    // The rounds: tanks' main guns, and what they do at tanks.
    for (const r of L.drill.rounds() as (Round & { n: number })[]) {
      if (r.n <= seen.n) continue;
      seen.n = r.n;
      const bq = r.by !== undefined ? squads.get(r.by) : undefined, tq = squads.get(r.on);
      const shooter = bq?.men.find((m) => m.k === r.k && m.j === r.j);
      if (r.w === 'tank' && bq && shooter && bq.u.kind === 'arm' && !bq.esc) {
        R.tankShots++;
        if ((shooter.went ?? 0) > 1) R.onMove++;
        if (tq && tq.u.kind === 'arm' && !tq.esc && tq.of === undefined) { R.duel++; if (r.r !== 'miss') R.struck++; }
      }
      if (r.r === 'worn' && tq && tq.u.kind === 'arm' && !tq.esc && (r.w === 'tank' || r.w === 'gun' || r.w === 'at')) { R.through++; worn.add(`${r.on}:${r.ok}`); }
      if (r.r === 'kill' && (r.ok ?? 0) >= DRILL.mech.base) kills.add(`${r.on}:${r.ok}:${r.oj ?? -1}`);
    }
    // Armoured infantry's key men who fell this step: the round that took each, and where their block was.
    for (const sq of squads.values()) {
      if (sq.of === undefined || sq.esc) continue;
      for (const m of sq.men) {
        if (m.fell === undefined || Math.abs(m.fell - t) > 1e-6 || m.j !== undefined || m.k < DRILL.mech.base) continue;
        R.mechFell++;
        if (!kills.has(`${sq.of}:${m.k}:-1`)) R.mechNoRound++;
        const own = squads.get(sq.of)?.u;
        if (own && own.state === 'gone' && (own.y < 0 || own.y > L.sim.field.h)) R.mechGoneFell++;
      }
    }
  }
  for (const k of worn) { const [id, kk] = k.split(':').map(Number); const sq = squads.get(id); const m = sq?.men.find((x) => x.k === kk); if (m && m.fell === undefined) R.throughLived++; }
  const sim = L.sim as unknown as { over: unknown; t: number; log: unknown; units: { id: number; state: string; str: number; mor: number; x: number; y: number; face: number; figures: number; engaged?: number }[] };
  R.result = JSON.stringify({ over: sim.over, t: sim.t, log: sim.log, units: sim.units.map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged]) });
  return R;
}

const median = (v: number[]): number => { const s = [...v].sort((a, b) => a - b); return s.length ? s[Math.floor(s.length / 2)] : 0; };
const share = (a: number, b: number): number => (b ? a / b : 0);
const say = (what: string, r: Run): void => console.log(`${what}: ${r.frames} frames, ${r.overlapped} with two hulls in one another (deepest ${r.deepest.toFixed(2)} m, up to ${r.hulls} vehicles); tank starts and stops ${r.moves}, ${(100 * share(r.together, r.moves)).toFixed(0)}% on a mate's tick; halted platoons' nearest mate ${median(r.spread).toFixed(1)} m; main-gun rounds ${r.tankShots}, ${(100 * share(r.onMove, r.tankShots)).toFixed(0)}% on the move; at tanks ${r.duel}, ${(100 * share(r.struck, r.duel)).toFixed(0)}% strike; through the armour ${r.through}, on tanks that lived ${r.throughLived}; armoured infantry fell ${r.mechFell}, with no round ${r.mechNoRound}, as their block left ${r.mechGoneFell}`);

describe('tanks with minds of their own (looks only)', () => {
  const none = run('normandy-1944', 11, {}, false), off = run('normandy-1944', 11, {}), on = run('normandy-1944', 11, { tankmind: true });
  const pNone = run('prokhorovka-1943', 14, {}, false), pOn = run('prokhorovka-1943', 14, { tankmind: true });
  say('Normandy 11, tankmind off', off); say('Normandy 11, tankmind on', on); say('Prokhorovka 14, tankmind on', pOn);

  it('fights the very same battle with the drill off, the switch off and on', () => {
    expect(off.result).toBe(none.result);
    expect(on.result).toBe(none.result);
    expect(pOn.result).toBe(pNone.result);
  });

  it('never draws a tank, half-track, lorry, car or gun inside another (AI-2), off or on', () => {
    for (const r of [off, on, pOn]) { expect(r.hulls).toBeGreaterThan(10); expect(r.overlapped).toBe(0); }
  });

  it('starts and stops each tank at her own moment, in her own place 30 to 50 m from her mates (AI-3, AI-9)', () => {
    for (const r of [on, pOn]) {
      expect(r.moves).toBeGreaterThan(50);
      // (a tick is a tenth of a second: two tanks of a platoon of four each starting or stopping every few seconds on her
      // own share one now and then by chance; with the switch off, a platoon's tanks share a third of theirs)
      expect(share(r.together, r.moves)).toBeLessThan(0.2);
      expect(median(r.spread)).toBeGreaterThanOrEqual(25);
    }
    expect(share(on.together, on.moves)).toBeLessThan(0.6 * share(off.together, off.moves));
    expect(median(on.spread)).toBeGreaterThan(median(off.spread));
  });

  it('fires her main gun from the halt, rarely on the move, and most of her rounds at tanks miss (AI-12, AI-10)', () => {
    for (const r of [on, pOn]) {
      expect(r.tankShots).toBeGreaterThan(20);
      expect(share(r.onMove, r.tankShots)).toBeLessThan(0.08);
      expect(r.duel).toBeGreaterThan(10);
      // (one battle's 40 or so rounds at tanks is a small sample, and every killing round strikes: in the bocage's short
      // fights a single seed can sit above half; the two battles pooled must miss more often than they strike)
      expect(share(r.struck, r.duel)).toBeLessThan(0.65);
    }
    expect(share(on.struck + pOn.struck, on.duel + pOn.duel)).toBeLessThan(0.5);
    expect(share(off.struck, off.duel)).toBeGreaterThan(share(on.struck, on.duel));
  });

  it('draws shells through the armour of the tanks the rules knock out, rarely of the rest (HITS-1)', () => {
    for (const r of [off, on, pOn]) expect(r.throughLived).toBeLessThanOrEqual(Math.max(1, Math.ceil(0.25 * r.through)));
  });

  it('gives each armoured infantryman who falls his round, and none fall as their block leaves the field (HITS-2, HITS-3)', () => {
    for (const r of [off, on]) { expect(r.mechNoRound).toBe(0); expect(r.mechGoneFell).toBe(0); }
  });

  it('leaves the killing shell\'s hole on a tank already full of scars (HITS-8)', () => {
    const d = on.L.drill as unknown as { book(r: Round, v: InMan, mark: string): void; squads: Map<number, InSquad> };
    const sq = [...d.squads.values()].find((q) => q.u.kind === 'arm' && !q.esc && q.of === undefined)!, v = sq.men.find((m) => m.role === 'tank')!;
    v.marks = Array.from({ length: DRILL.rounds.marks }, () => ['front', 0, 1, 'gouge', 1]);
    d.book({ t: 9, l: 9, w: 'tank', on: sq.u.id, ok: v.k, x: v.x, y: v.y, r: 'kill', fc: 'left', u: 0.2, h: 1.1 } as Round, v, 'hole');
    expect(v.marks.length).toBe(DRILL.rounds.marks);
    expect(v.marks.some((x) => x[3] === 'hole')).toBe(true);
  });
});
