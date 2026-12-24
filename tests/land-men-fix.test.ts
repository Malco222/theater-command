// The drawn men's land fix of 15 December 2026 (the playtest's findings HITS-4, HITS-5, HITS-7, ODDS-11, ODDS-12, AI-15,
// GROUND-5 and GROUND-13). Brian's rules: most shots miss but every hit shows on what it struck; squads are
// individuals; nothing is drawn inside a house or a wall. The drill is looks only (ruling 217): every battle here is
// fought twice, the drill on with every one of these on and once with no drill at all (sim.drill = null), and the two
// must end the same to the last digit. Then, in the battle with the drill:
//   HITS-4  every man who falls is drawn shot by a block whose fire struck his block in the rules a moment before
//           (a shell's, before the burst Shell blasts held his loss for);
//   HITS-5  a mortar bomb or a gun's shell that kills a man flies its time, and he falls as it lands, not before;
//   ODDS-11 with the stretcher bearers off and the fallen row on, about three in four of the men who fall lie wounded
//           (LAND.bearers.killed's mean killed), one rate for every flag; with the row off none does;
//   AI-15   with squad life on, of the men on the move on open ground within 300 m of the enemy few are drawn upright;
//   GROUND  no man, lorry or gun is drawn inside a house the 3D field laid, and no man at rest inside its walls.
import { describe, expect, it } from 'vitest';
import { livePiece, liveTicket, type LiveBattle, type LiveOpts } from '../src/battle/land/live';
import { PIECES, ticketOf } from '../src/battle/land/pieces';
import { LAND } from '../src/battle/land/rules';
import { GROUNDS, groundAt } from '../src/battle/land/field';
import { DRILL, type Solid } from '../src/battle/land/drill';
import type { LandUnit } from '../src/battle/land/units';

/** His ON rows (Release2Ship and the Battle rules card's defaults), the bearers off as he ships them. */
const HIS: LiveOpts = { me: null, setup: false, cutters: true, hide: true, relief: true, rider: true, phones: true, patrol: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worn: true, wet: true, captured: true, wrecks: true, smoke: false, bearers: false, bocage: false } as LiveOpts;
const FIX: LiveOpts = { ...HIS, life: true, exits: true, fallen: true } as LiveOpts;

type Case = { name: string; build: (o: LiveOpts) => LiveBattle };
const CASES: Case[] = [
  { name: 'Normandy 1944, seed 1', build: (o) => livePiece('normandy-1944', 1, o) },
  { name: 'Prokhorovka 1943, seed 14', build: (o) => livePiece('prokhorovka-1943', 14, o) },
  { name: 'Normandy 1944, seed 3, as a campaign battle', build: (o) => liveTicket(ticketOf(PIECES.find((p) => p.key === 'normandy-1944')!, 3, null), o) },
];

const digest = (L: LiveBattle): string => {
  const s = L.sim;
  const units = s.allBlocks().map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged ?? null]);
  return JSON.stringify({ over: s.over, t: s.t, units });
};

/** Houses and a stone wall laid where blocks stand at the start (the 3D field's are not in the cloud): the drill must keep its men out of them. */
function solidsFor(L: LiveBattle): Solid[] {
  const out: Solid[] = [];
  for (const u of L.sim.units.filter((x) => x.kind === 'inf').slice(0, 6)) {
    out.push({ x: u.x, y: u.y, yaw: 0.3, long: 12, deep: 7 });
    out.push({ x: u.x + 25, y: u.y - 10, yaw: -0.4, long: 9, deep: 6 });
    for (let i = -6; i <= 6; i++) out.push({ x: u.x + 2 * i, y: u.y + 14, yaw: 0, long: 2, deep: 0.7, wall: true });
  }
  return out;
}

interface Seen {
  digest: string; kills: number; wrong: number; shells: number; shellFly: number; early: number;
  fallen: number; wounded: number; nearUp: number; nearAll: number; farBent: number; farAll: number;
  inHouse: number; inWall: number; samples: number;
}

const UPRIGHT = new Set(['walk', 'run']);
const GAIT = new Set(['walk', 'run', 'advance', 'creep', 'crawl']);
const OPEN = new Set(['open', 'field', 'road', 'park', 'blown']);

function fight(c: Case, opts: LiveOpts, solids: boolean): Seen {
  const L = c.build(opts);
  const boxes = solids ? solidsFor(L) : [];
  if (solids) expect(L.solids(boxes)).toBe(boxes.length);
  const s: Seen = { digest: '', kills: 0, wrong: 0, shells: 0, shellFly: 0, early: 0, fallen: 0, wounded: 0, nearUp: 0, nearAll: 0, farBent: 0, farAll: 0, inHouse: 0, inWall: 0, samples: 0 };
  // (who struck each block in the rules, the last 0.65 s: sim.suffer's from)
  const sim = L.sim as unknown as { suffer: (t: LandUnit, d: number, nm: number, from?: [LandUnit, number][], ...r: unknown[]) => unknown };
  const was = sim.suffer.bind(sim);
  let now = new Map<number, Set<number>>();
  const recent: { t: number; m: Map<number, Set<number>> }[] = [];
  sim.suffer = (t, d, nm, from = [], ...r) => {
    if (d > 0) { const m = now.get(t.id) ?? new Set<number>(); for (const [u] of from) m.add(u.id); if (!from.length) m.add(-1); now.set(t.id, m); }
    return was(t, d, nm, from, ...r);
  };
  const kill = new Map<string, number>(), seenFall = new Set<string>();
  const inside = (x: number, y: number, wall: boolean): boolean => boxes.some((b) => {
    if (!!b.wall !== wall) return false;
    const dx = x - b.x, dy = y - b.y, u = dx * Math.cos(b.yaw) + dy * Math.sin(b.yaw), v = -dx * Math.sin(b.yaw) + dy * Math.cos(b.yaw);
    return Math.abs(u) <= b.long / 2 && Math.abs(v) <= b.deep / 2;
  });
  let k = 0;
  while (!L.sim.over && k++ < 100000) {
    now = new Map();
    const d = L.tick(0.1, 1);
    recent.push({ t: L.sim.t, m: now });
    while (recent.length && recent[0].t < L.sim.t - DRILL.blast.hold - 0.65) recent.shift();
    for (const r of d.rounds) {
      if (r.r !== 'kill' || r.ok === undefined) continue;
      const key = `${r.on}:${r.ok}:${r.oj ?? -1}`;
      if (L.sim.unit(r.on)?.kind !== 'arm') kill.set(key, r.l);
      if ((r.w === 'mortar' || r.w === 'gun') && L.sim.unit(r.on)?.kind !== 'arm') { s.shells++; s.shellFly += r.l - r.t; }
      if (r.by === undefined) continue;
      s.kills++;
      // (a shell's losses Shell blasts hold back for a burst, DRILL.blast.hold seconds at most, fall to who struck then)
      const back = r.w === 'gun' || r.w === 'mortar' || r.w === 'tank' ? DRILL.blast.hold + 0.65 : 0.65;
      if (!recent.some((x) => x.t >= L.sim.t - back && x.m.get(r.on)?.has(r.by!))) s.wrong++;
    }
    if (k % 5) continue;
    for (const blk of L.drill.view()) {
      const u = L.sim.unit(blk.id);
      if (!u) continue;
      const own = new Map((L.drill.squad(blk.id)?.men ?? []).map((x) => [`${x.k}:${x.j ?? -1}`, x] as const));
      for (const m of blk.men) {
        const key = `${blk.id}:${m.k}:${m.j ?? -1}`;
        if (m.d !== undefined) {
          if (!seenFall.has(key) && m.r !== 'tank' && m.r !== 'gun' && m.r !== 'lorry') {
            seenFall.add(key); s.fallen++;
            if (m.wd !== undefined) s.wounded++;
            const l = kill.get(key);
            // (one whose round is still in flight as the battle ends falls with the rest, at its last step)
            if (l !== undefined && m.d < l - 0.15 && !(L.sim.over && m.d >= L.sim.t - 0.15)) s.early++;
          }
          continue;
        }
        s.samples++;
        if (boxes.length && m.p !== 'mounted' && m.r !== 'tank') {
          if (inside(m.x, m.y, false)) s.inHouse++;
          else if (!GAIT.has(m.p) && m.p !== 'flee' && inside(m.x, m.y, true)) s.inWall++;
        }
        if (m.r === 'tank' || m.r === 'gun' || m.r === 'lorry' || m.r === 'hmg' || m.r === 'mortar' || !GAIT.has(m.p) || m.v < 0.3 || blk.ph === 'flee' || m.lv !== undefined) continue;
        if (!OPEN.has(groundAt(L.sim.field, m.x, m.y))) continue;
        let near = Infinity;
        for (const e of L.sim.units) if (e.side !== u.side && e.state !== 'gone' && e.state !== 'withdrawn' && e.str > 0) near = Math.min(near, Math.hypot(e.x - m.x, e.y - m.y) - Math.max(e.w, e.d) / 2);
        if (near <= 250) { s.nearAll++; if (UPRIGHT.has(m.p)) s.nearUp++; }
        else if (near > 400) {
          s.farAll++;
          // (his own gait head up, drawn bent low)
          const o = own.get(`${m.k}:${m.j ?? -1}`);
          if (o && (o.pose === 'walk' || o.pose === 'run') && o.pose !== m.p) s.farBent++;
        }
      }
    }
  }
  s.digest = digest(L);
  return s;
}

function bare(c: Case): string {
  const L = c.build(HIS);
  (L.sim as unknown as { drill: unknown }).drill = null;
  for (let g = 0; !L.sim.over && g < 100000; g++) L.sim.step();
  return digest(L);
}

describe('the drawn men (land fix 15 December): looks only, every hit shown, squads bent low, clear of houses', () => {
  for (const [i, c] of CASES.entries()) {
    it(`${c.name}: the battle ends the same with the drawn men or none, and they are drawn right`, () => {
      const on = fight(c, FIX, i === 0);
      expect(on.digest).toBe(bare(c));
      // HITS-4: each fall drawn to a block that struck his block in the rules a moment before.
      expect(on.kills).toBeGreaterThan(100);
      expect(on.wrong).toBe(0);
      // HITS-5: shells and bombs fly their time, and no man falls before his lands.
      if (on.shells) expect(on.shellFly / on.shells).toBeGreaterThan(0.8);
      expect(on.early).toBe(0);
      // ODDS-11: about three in four of the fallen lie wounded (one rate for all: 1 - LAND.bearers.killed's mean).
      const killed = Object.values(LAND.bearers.killed as Record<string, number>), mean = killed.reduce((a, x) => a + x, 0) / killed.length;
      expect(on.fallen).toBeGreaterThan(100);
      expect(Math.abs(on.wounded / on.fallen - (1 - mean))).toBeLessThan(0.08);
      // AI-15: few drawn head up on the move in the open near the enemy; far from him, every man is drawn in his own gait.
      expect(on.nearAll).toBeGreaterThan(1000);
      expect(on.nearUp / on.nearAll).toBeLessThan(0.25);
      expect(on.farBent).toBe(0);
      // GROUND-5, GROUND-13: none drawn in a house, none at rest in a wall.
      if (i === 0) { expect(on.inHouse).toBe(0); expect(on.inWall).toBe(0); }
      console.log(`${c.name}: ${JSON.stringify({ ...on, digest: on.digest.length })}`);
    }, 1800000);
  }

  it('a man sent to a place in the line of a stone wall stops beside it, and stays there', () => {
    const L = livePiece('prokhorovka-1943', 14, FIX), D = L.drill as unknown as { squads: Map<number, { u: LandUnit; men: { role: string; x: number; y: number; v: number; pose: string; spot: [number, number] }[] }>; walk(sq: unknown): void };
    L.sim.field.ground.fill(GROUNDS.indexOf('open'));
    const sq = [...D.squads.values()].find((q) => q.u.kind === 'inf')!, m = sq.men.find((x) => x.role === 'rifle')!;
    m.x = sq.u.x; m.y = sq.u.y;
    const wall = m.y + 5, place: [number, number] = [m.x, wall + 0.05];
    expect(L.solids([-4, -2, 0, 2, 4].map((k) => ({ x: m.x + k, y: wall, yaw: 0, long: 2, deep: 0.7, wall: true })))).toBe(5);
    let gone = 0;
    for (let i = 0; i < 120; i++) {
      // (his order again every half second, as one stalking the enemy gets it; before, he went in and out of the wall for as long as it held)
      if (i % 5 === 0) { m.spot = [...place]; m.pose = 'creep'; m.v = 2.5; }
      const x = m.x, y = m.y;
      D.walk(sq);
      if (i >= 60) gone += Math.hypot(m.x - x, m.y - y);
    }
    expect(gone).toBeLessThan(0.01);
    expect(Math.abs(m.y - wall)).toBeGreaterThan(0.35);
    expect(Math.abs(m.y - wall)).toBeLessThan(1.2);
  });

  it('Normandy 1944, seed 1, with the fallen row off: every man who falls lies dead, as before', () => {
    const off = fight(CASES[0], { ...FIX, fallen: false } as LiveOpts, false);
    expect(off.fallen).toBeGreaterThan(100);
    expect(off.wounded).toBe(0);
  }, 1800000);
});
