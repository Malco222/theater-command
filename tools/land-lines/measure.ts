// Shots through what hides the enemy, counted (release 2; the land testers' FILMS2-1 and RECHECK2-2, 26 December 2026: "38 of
// 180 tank shells go through a hill" in Calabria, 173 of 259 through a house in Kharkov, and closed hedge banks in Normandy).
// Not a test and not shipped: a measuring tool, as tools/land-luck is. It fights a battle with the 3D field handed over as the
// game hands it (hedges, gates, houses, walls, bridges), and for every aimed round the drill fires it looks along the
// line from the man or tank that fired to what was fired at: does the ground, a house or a closed hedge bank stand in it?
// The looking is its own, not the drill's, so that it can judge the drill. Run it by tools/land-lines/run.sh.
//
//   <piece's key | ticket.json> <seed> <me> <seconds after contact> [words,comma: a rule on, no<word>: off]
import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, renameSync, unlinkSync, writeFileSync } from 'node:fs';
import { Sightlines } from '../../src/battle/land/sight';
import { LAND } from '../../src/battle/land/rules';
import { LiveBattle } from '../../src/battle/land/live';
import '../../unreal/TheaterCommand/Rules/land-bridge';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
const [what = 'normandy-1944', seedArg = '11', meArg = 'none', forArg = '120', wordsArg = ''] = process.argv.slice(2);
const TREE = process.env.TREE ?? '.';
// (the bridge keeps the battle to itself: caught here as it writes its header)
let live: { sim: Sim } | undefined;
const heads = LiveBattle.prototype.header;
LiveBattle.prototype.header = function (this: LiveBattle, ...a: Parameters<typeof heads>) { live = this as unknown as { sim: Sim }; return heads.apply(this, a); };

// ---- The battle, with every rule his game has on (Release2Ship.cpp) --------------------------------------------------
const opts: Record<string, unknown> = { me: meArg === 'none' ? null : meArg, platoons: false };
for (const m of readFileSync(`${TREE}/unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp`, 'utf8').matchAll(/EKind::LandRule, TEXT\("[^"]*"\), TEXT\("[^"]*"\), TEXT\("([^"]*)"\), (true|false)/g)) opts[m[1]] = m[2] === 'true';
for (const w of wordsArg.split(',').filter(Boolean)) opts[w.replace(/^no/, '')] = !w.startsWith('no');
/** The looks his game has on (the same list), which the field is laid by: a city's houses are one of them. */
const TRIAL = [...readFileSync(`${TREE}/unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp`, 'utf8').matchAll(/EKind::TrialWord, TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([^"]*)"\), true/g)].map((m) => m[1]).join(',');
const file = what.endsWith('.json') ? JSON.parse(readFileSync(what, 'utf8')) : null;
if (file && Number(seedArg)) (file.ticket ?? file).seed = ((file.ticket ?? file).seed + Number(seedArg) * 7919) >>> 0;
const header = (file ? TC.landStartTicket(file, opts) : TC.landStart(what, Number(seedArg), opts)) as Record<string, unknown>;

/** The field as the 3D game lays it, by the small program tools/land-luck/hedges.sh builds (FIELD), kept beside it by name. */
interface Laid { look: string; hedges: { kind: string; points: [number, number][] }[]; gates: { x: number; y: number; width: number }[]; solids: { x: number; y: number; yaw: number; long: number; deep: number; wall?: boolean }[]; decks: unknown[] }
function laid(): Laid {
  const tool = process.env.FIELD!, dir = process.env.FIELD_DIR ?? '/tmp/land-lines', out = `${dir}/${what.replace(/.*\//, '').replace(/[^\w-]+/g, '_')}_${seedArg}.json`;
  mkdirSync(dir, { recursive: true });
  if (!existsSync(out)) {
    writeFileSync(`${out}.h`, JSON.stringify(header));
    execFileSync(tool, [`${out}.h`, `${out}.t`], { stdio: 'ignore', env: { ...process.env, LAND_FIELD_TRIAL: TRIAL } });
    renameSync(`${out}.t`, out);
    unlinkSync(`${out}.h`);
  }
  return JSON.parse(readFileSync(out, 'utf8')) as Laid;
}
const F = laid();
TC.landHedges(F.hedges, F.gates, F.solids, F.decks);

interface M { k: number; j?: number; x: number; y: number; role: string; pose: string; cover: string; aim?: [number, number]; fell?: number }
interface R { n: number; t: number; w: string; by?: number; k?: number; j?: number; on: number; ok?: number; oj?: number; x: number; y: number; r: string; m?: 1 }
interface Sim { t: number; over: unknown; contact?: number | null; contactAt?: number | null; field: ConstructorParameters<typeof Sightlines>[0]; units: { id: number; side: string; kind: string; team?: string; x: number; y: number; engaged?: number }[]; step(): void; drill: { squads: Map<number, { men: M[]; veh: M[] }>; rounds(): R[]; step?: unknown } }
if (!live) throw new Error('the bridge wrote no header');
TC.landBegin();
const sim = live.sim, look = new Sightlines(sim.field, F.hedges.filter((h) => h.kind === 'hedgerow' || h.kind === 'bank'));

// ---- What stands in a line ----------------------------------------------------------------------------------------------
const boxes = F.solids.filter((b) => !b.wall).map((b) => ({ ...b, c: Math.cos(b.yaw), s: Math.sin(b.yaw), hl: b.long / 2, hd: b.deep / 2 }));
const banks = F.hedges.filter((h) => h.kind === 'hedgerow' || h.kind === 'bank').flatMap((h) => h.points.slice(1).map((p, i) => [h.points[i][0], h.points[i][1], p[0], p[1]]));
const ground = (x: number, y: number): number => look.groundAt(x, y);
/** The way through a box, its first and last share of the line; null where it misses. A box either end stands in or against (1.5 m) is his own house. */
function through(ax: number, ay: number, bx: number, by: number, b: (typeof boxes)[0]): [number, number] | null {
  const own = (x: number, y: number): boolean => { const u = (x - b.x) * b.c + (y - b.y) * b.s, v = -(x - b.x) * b.s + (y - b.y) * b.c; return Math.abs(u) < b.hl + 1.5 && Math.abs(v) < b.hd + 1.5; };
  if (own(ax, ay) || own(bx, by)) return null;
  let t0 = 0, t1 = 1;
  for (const [o, d, h] of [[(ax - b.x) * b.c + (ay - b.y) * b.s, (bx - ax) * b.c + (by - ay) * b.s, b.hl], [-(ax - b.x) * b.s + (ay - b.y) * b.c, -(bx - ax) * b.s + (by - ay) * b.c, b.hd]]) {
    if (Math.abs(d) < 1e-9) { if (Math.abs(o) >= h) return null; continue; }
    const p = (-h - o) / d, q = (h - o) / d;
    t0 = Math.max(t0, Math.min(p, q)); t1 = Math.min(t1, Math.max(p, q));
  }
  return t0 < t1 ? [t0, t1] : null;
}
function inTheWay(ax: number, ay: number, za: number, bx: number, by: number, zb: number): 'hill' | 'house' | 'hedge' | null {
  const L = Math.hypot(bx - ax, by - ay), z0 = ground(ax, ay) + za, z1 = ground(bx, by) + zb, zAt = (k: number): number => z0 + (z1 - z0) * k;
  if (L < 3) return null;
  for (let s = 5; s < L - 5; s += 5) { const k = s / L; if (ground(ax + (bx - ax) * k, ay + (by - ay) * k) > zAt(k) + 0.3) return 'hill'; }
  for (const b of boxes) {
    if (Math.abs(b.x - (ax + bx) / 2) > L / 2 + 30 || Math.abs(b.y - (ay + by) / 2) > L / 2 + 30) continue;
    const q = through(ax, ay, bx, by, b);
    if (q && (q[1] - q[0]) * L > 0.5 && zAt((q[0] + q[1]) / 2) < ground(b.x, b.y) + 5) return 'house';
  }
  const near = LAND.hide.hedge.near;
  for (const [cx, cy, ex, ey] of banks) {
    const dx = bx - ax, dy = by - ay, fx = ex - cx, fy = ey - cy, den = dx * fy - dy * fx;
    if (Math.abs(den) < 1e-9) continue;
    const k = ((cx - ax) * fy - (cy - ay) * fx) / den, u = ((cx - ax) * dy - (cy - ay) * dx) / den;
    if (k * L <= near || (1 - k) * L <= near || u < 0 || u > 1) continue;
    if (zAt(k) < ground(ax + dx * k, ay + dy * k) + LAND.los.hedge.bank) return 'hedge';
  }
  return null;
}

// ---- The count ----------------------------------------------------------------------------------------------------------
const table = new Map<string, Record<string, number>>(), firing = { moments: 0, men: 0, up: 0 };
const tracks = new Map<string, [number, number][]>();
const took = new Map<string, { t: number; x: number; y: number }>();
let last = 0, contact = -1, kills = 0, again = 0;
const eye: Record<string, number> = { tank: LAND.los.eye.tracks, at: LAND.los.eye.foot, mg: LAND.los.eye.foot, rifle: LAND.los.eye.foot, grenade: LAND.los.eye.foot };
const find = (id: number | undefined, k: number | undefined, j: number | undefined): M | undefined => { const q = id !== undefined ? sim.drill.squads.get(id) : undefined; return q && [...q.men, ...q.veh].find((m) => m.k === k && m.j === j); };
let guard = 0, spent = 0, steps = 0;
while (!sim.over && guard++ < 200000) {
  const t0 = performance.now();
  sim.step();
  if (contact >= 0) { spent += performance.now() - t0; steps++; }
  if (contact < 0 && sim.units.some((u) => u.engaged !== undefined)) contact = sim.t;
  if (contact >= 0 && sim.t > contact + Number(forArg)) break;
  for (const r of sim.drill.rounds()) {
    if (r.n <= last) continue;
    last = r.n;
    if (!(r.w in eye) || r.m) continue;
    if (r.k === undefined) { const row = table.get(`${r.w} KILLS`) ?? { all: 0, hill: 0, house: 0, hedge: 0, open: 0, stopped: 0 }; row.all++; row.unseen = (row.unseen ?? 0) + 1; table.set(`${r.w} KILLS`, row); continue; }
    // (a killing round of a gun that took another at another place less than four seconds before: she can't have loaded)
    if (r.r === 'kill' && (r.w === 'tank' || r.w === 'at')) {
      const key = `${r.by}:${r.k}:${r.j ?? ''}`, was = took.get(key);
      if (was && r.t - was.t < 4 && Math.hypot(r.x - was.x, r.y - was.y) > 3) again++;
      took.set(key, r); kills++;
    }
    const s = find(r.by, r.k, r.j), v = r.ok !== undefined ? find(r.on, r.ok, r.oj) : undefined;
    if (!s) continue;
    const at: [number, number] | undefined = v ? [v.x, v.y] : s.aim;
    if (!at) continue;
    const gun = s.role === 'gun', o = inTheWay(s.x, s.y, gun ? LAND.los.eye.guns : s.role === 'tank' ? LAND.los.eye.tracks : eye[r.w], at[0], at[1], 1.5) ?? 'open';
    // (a round that strikes what stands in its way, and goes no further, went through nothing)
    const d = Math.hypot(at[0] - s.x, at[1] - s.y), flew = Math.hypot(r.x - s.x, r.y - s.y), stopped = o !== 'open' && r.r === 'miss' && flew < d - 5 && inTheWay(s.x, s.y, 1.5, r.x - ((r.x - s.x) / flew) * 1.5, r.y - ((r.y - s.y) / flew) * 1.5, 1.5) === null;
    const row = table.get(`${r.w}${r.r === 'kill' ? ' KILLS' : ''}`) ?? { all: 0, hill: 0, house: 0, hedge: 0, open: 0, stopped: 0 };
    row.all++; row[stopped ? 'stopped' : o]++;
    // (KILLS=1: each killing round that goes through something, by whom, at whom and how far; LIST=at: every round of that weapon that does)
    if ((process.env.KILLS && r.r === 'kill' && o !== 'open') || (process.env.LIST === r.w && o !== 'open' && !stopped)) { const by = sim.units.find((u) => u.id === r.by), on = sim.units.find((u) => u.id === r.on); console.log(`    ${sim.t.toFixed(1)} s: ${by?.kind} ${s.role} ${s.pose} at ${on?.kind} ${v?.role ?? '?'}${v?.j !== undefined ? '' : ' (key)'}, ${d.toFixed(0)} m, a ${o}`); }
    table.set(`${r.w}${r.r === 'kill' ? ' KILLS' : ''}`, row);
  }
  // Every second: where each gun tank of a block in a fight is (does she drive round and round on one spot?).
  if (Math.round(sim.t * 10) % 10 === 0) for (const u of sim.units) {
    const q = u.engaged !== undefined && u.kind === 'arm' ? sim.drill.squads.get(u.id) : undefined;
    for (const m of q ? q.men : []) if (m.role === 'tank' && m.fell === undefined) { const key = `${u.id}:${m.k}`, l = tracks.get(key) ?? []; l.push([m.x, m.y]); tracks.set(key, l); }
  }
  // Every second: how many of the men and tanks of blocks in a fight are firing at something.
  if (Math.round(sim.t * 10) % 10 === 0) for (const u of sim.units) {
    const q = u.engaged !== undefined ? sim.drill.squads.get(u.id) : undefined;
    if (!q) continue;
    firing.moments++;
    for (const m of q.men) if (m.fell === undefined) { firing.men++; if (m.aim) firing.up++; }
  }
}
const pc = (a: number, b: number): string => (b ? ((100 * a) / b).toFixed(0) : '-');
console.log(`${what.replace(/.*\//, '')} seed ${seedArg} ${wordsArg} | look ${F.look}, ${F.hedges.length} hedges, ${boxes.length} houses | contact ${contact.toFixed(0)} s, counted to ${sim.t.toFixed(0)} s | men of fighting blocks with an aim ${pc(firing.up, firing.men)} in 100`);
for (const [w, r] of [...table].sort()) console.log(`  ${w.padEnd(14)} ${String(r.all).padStart(6)}  through a hill ${pc(r.hill, r.all).padStart(3)}  a house ${pc(r.house, r.all).padStart(3)}  a hedge bank ${pc(r.hedge, r.all).padStart(3)}  | open ${pc(r.open, r.all).padStart(3)}  struck what stood there ${pc(r.stopped, r.all).padStart(3)}${r.unseen ? `  nobody seen to fire it ${pc(r.unseen, r.all).padStart(3)}` : ''}`);
console.log(`  killing shells of tanks and launchers that are seen fired: ${kills}, by one that had just fired another: ${again}`);
// (a tank that drives 30 m or more while never leaving a square 16 m wide)
let round = 0, stood = 0, moved = 0;
for (const l of tracks.values()) {
  let is = false;
  for (let i = 0; i < l.length && !is; i++) {
    let x0 = l[i][0], x1 = x0, y0 = l[i][1], y1 = y0, way = 0;
    for (let j = i + 1; j < l.length; j++) {
      x0 = Math.min(x0, l[j][0]); x1 = Math.max(x1, l[j][0]); y0 = Math.min(y0, l[j][1]); y1 = Math.max(y1, l[j][1]);
      if (x1 - x0 > 16 || y1 - y0 > 16) break;
      way += Math.hypot(l[j][0] - l[j - 1][0], l[j][1] - l[j - 1][1]);
      if (way >= 30) { is = true; break; }
    }
  }
  if (is) round++;
  for (let j = 1; j < l.length; j++) if (Math.hypot(l[j][0] - l[j - 1][0], l[j][1] - l[j - 1][1]) > 0.5) moved++; else stood++;
}
if (tracks.size) console.log(`  gun tanks in a fight: ${tracks.size}, driving 30 m or more inside a square 16 m wide: ${round}; on the move ${pc(moved, moved + stood)} in 100 of the seconds`);
// (what the drawing costs, and the fight itself, the same to the last man with a look on and off)
let sum = 0;
for (const u of sim.units as unknown as Record<string, number>[]) for (const v of [u.id, u.x, u.y, u.men ?? 0, u.org ?? 0]) sum = (Math.imul(sum, 31) + Math.round(v * 1000)) | 0;
console.log(`  the rules and the drill: ${((spent / steps) * 10).toFixed(1)} ms for a second of battle, from the first contact on; the fight ${(sum >>> 0).toString(16)}`);
