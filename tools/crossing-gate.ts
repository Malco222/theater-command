// Hedges slow men on foot, and vehicles clear the way, measured (release 2; Brian, 22 December 2026: "have it that the
// soldiers can run through hedge rows faster when they are knocked down vs not", "so there is an advantage of having
// vechicles clear a pay"; LAND.crossing): the same battles in hedged country fought with the rule off and on. Not a test
// and not shipped: a measuring tool, as tools/snowquiet-gate.ts is. It prints who won, how long the battles took and how
// many ran out of day, how often men on foot met a hedge, how much of their front the gaps served and what the crossing
// cost them, by whether tanks went before them.
//
//   tickets <tickets.json>                                      battles of his own in hedged country, tanks with one side,
//                                                              both or neither
//   fight <tickets.json> <out.jsonl> <seeds> <part>/<parts> [low] [lane] [day]   every ticket fought on and off, one line a pair; resumable
//                                                              (low: the pace kept at a hedgerow, to try another)
//   table <out.jsonl> [...]
//   lead <tickets.json>          the same block marched alone and behind tanks, over the same hedges
//   drawn <tickets.json> [ticket]  where the drawn men and vehicles of one battle go through the hedges, and how fast
//
// HEDGES and HEDGE_DIR as in tools/land-luck/run.sh: without the 3D game's own hedges there is nothing to measure.
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import '../unreal/TheaterCommand/Rules/custom-bridge';
import { execFileSync } from 'node:child_process';
import { appendFileSync, existsSync, mkdirSync, readFileSync, renameSync, unlinkSync, writeFileSync } from 'node:fs';
import { latLonOf } from '../src/battle/air/sky';
import { DT, type FieldTicket } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land/field';
import { liveTicket, ticketSky } from '../src/battle/land/live';
import { cardChance } from '../src/battle/land/realluck';
import { LAND } from '../src/battle/land/rules';
import type { LandUnit } from '../src/battle/land/units';
import { createGame } from '../src/campaign/game';
import { realLuckFor } from '../src/campaign/realluck';

interface Item { id: string; tags: string[]; odds: number; ticket: FieldTicket<LandPlace>; live: Record<string, unknown> }
/** One block on foot's crossing of one hedge: its side, whether it is the attack's, how much of its front was served, seconds lost. */
interface Hop { att: boolean; open: number; lost: number; bare: number }
interface Fought { w: number; how: string; sec: number; la: number; ld: number; hops: Hop[]; lanes: number; ms: number }
interface Pair { id: string; tags: string[]; odds: number; s: number; card?: number; on: Fought; off: Fought }

/** The rows of the Battle rules card his game has on that the fight reads. */
const ROWS = { platoons: false, smoke: false, bearers: true, ownkit: true, blast: true, escort: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, tankmind: true, life: true, exits: true, fallen: true, sight: true, soundranging: true, pierce: true, longshot: true, strafing: true };

let earth: Map<string, [number, number]> | null = null;
const latLonFor = (name: string): [number, number] | undefined => (earth ??= new Map(createGame(1, null).regions.map((r) => [r.name, latLonOf(r.x, r.y)]))).get(name);
const skyFor = (t: FieldTicket<LandPlace>): ReturnType<typeof ticketSky> => { const at = latLonFor(t.place.name); return { ...ticketSky(t), ...(at ? { latLon: at } : {}) }; };

function hedgesFor(live: { header(): unknown }, key: string): { hedges: { kind: string }[]; gates: unknown[] } {
  const tool = process.env.HEDGES, dir = process.env.HEDGE_DIR ?? '/tmp/crossing-hedges';
  if (!tool) throw new Error('HEDGES=<the hedge program> is needed: see tools/land-luck/run.sh');
  mkdirSync(dir, { recursive: true });
  const out = `${dir}/${key.replace(/[^\w.-]+/g, '_')}.json`;
  if (!existsSync(out)) {
    writeFileSync(`${out}.h`, JSON.stringify(live.header()));
    execFileSync(tool, [`${out}.h`, `${out}.t`], { stdio: 'ignore' });
    renameSync(`${out}.t`, out);
    unlinkSync(`${out}.h`);
  }
  return JSON.parse(readFileSync(out, 'utf8'));
}

const r4 = (v: number): number => Math.round(v * 1e4) / 1e4, r1 = (v: number): number => Math.round(v * 10) / 10;

function fight(x: Item, s: number, on: boolean): Fought {
  const t = structuredClone(x.ticket);
  t.seed = (t.seed + s * 7919) >>> 0;
  t.att.human = false; t.def.human = false;
  t.reckoning.spread = realLuckFor(t);
  const live = liveTicket(t, { ...ROWS, ...x.live, crossing: on, me: null, sky: skyFor(t) } as Parameters<typeof liveTicket>[1]);
  const sim = live.sim, f = hedgesFor(live, `${x.id}#${s}`);
  if (f.hedges.length) live.hedges(f.hedges as unknown as Parameters<typeof live.hedges>[0], f.gates as Parameters<typeof live.hedges>[1]);
  (sim as unknown as { drill: unknown }).drill = null;
  // (each time a block on foot is asked its pace at a hedge: one crossing while the askings follow each other)
  const hops: Hop[] = [], now = new Map<number, { h: Hop; t: number }>(), own = sim.hedgePace.bind(sim);
  sim.hedgePace = (u: LandUnit, head: number): number => {
    const k = own(u, head), low = LAND.crossing.pace.hedgerow;
    // (and what it would have been with no vehicle's lane there)
    const all = sim.lanes, self = sim as unknown as { lanes: typeof all };
    self.lanes = []; const bare = own(u, head); self.lanes = all;
    if (bare < 1) {
      let c = now.get(u.id);
      if (!c || c.t < sim.t - 2) { c = { h: { att: u.side === 'att', open: 0, lost: 0, bare: 0 }, t: sim.t }; hops.push(c.h); now.set(u.id, c); }
      c.t = sim.t; c.h.open = Math.max(c.h.open, Math.max(0, (k - low) / (1 - low))); c.h.lost += (1 - k) * DT; c.h.bare += (1 - bare) * DT;
    }
    return k;
  };
  const t0 = performance.now();
  for (let i = 0; i < 400000 && !sim.over; i++) sim.step();
  const o = sim.over!;
  return { w: o.winner === 'att' ? 1 : 0, how: o.how, sec: o.seconds, la: r4(o.lost.att), ld: r4(o.lost.def), hops: hops.map((h) => ({ att: h.att, open: r4(h.open), lost: r1(h.lost), bare: r1(h.bare) })), lanes: sim.lanes.filter((g) => g.open).length, ms: Math.round(performance.now() - t0) };
}

const mean = (a: number[]): number => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length);
const at = (a: number[], q: number): number => [...a].sort((x, y) => x - y)[Math.min(a.length - 1, Math.floor(a.length * q))] ?? 0;

function table(files: string[]): void {
  const P = files.flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as Pair));
  console.log(`${P.length} battles in hedged country fought off and on (${new Set(P.map((p) => p.id)).size} tickets)\n`);
  console.log('                                n  att won off    on   change        other way: att, def   ran out of day   median s     9 in 10 by   lost: attack        defence');
  const line = (name: string, q: Pair[]): void => {
    if (!q.length) return;
    const d = q.map((p) => p.on.w - p.off.w), se = 196 * Math.sqrt(mean(d.map((v) => (v - mean(d)) ** 2)) / Math.max(1, q.length));
    const won = (a: 'on' | 'off'): string => (100 * mean(q.map((p) => p[a].w))).toFixed(1), lost = (k: 'la' | 'ld', a: 'on' | 'off'): string => (100 * mean(q.map((p) => p[a][k]))).toFixed(1);
    const day = (a: 'on' | 'off'): string => (100 * mean(q.map((p) => (p[a].how === 'time' ? 1 : 0)))).toFixed(0), sec = (a: 'on' | 'off', k: number): string => at(q.map((p) => p[a].sec), k).toFixed(0);
    console.log(`${name.slice(0, 27).padEnd(28)}${String(q.length).padStart(5)}${won('off').padStart(9)}${won('on').padStart(8)}   ${((mean(d) >= 0 ? '+' : '') + (100 * mean(d)).toFixed(1)).padStart(5)} ±${se.toFixed(1)}   ${String(d.filter((v) => v > 0).length).padStart(8)},${String(d.filter((v) => v < 0).length).padStart(4)}   ${day('off').padStart(8)} -> ${day('on')}   ${sec('off', 0.5).padStart(6)} -> ${sec('on', 0.5)}   ${sec('off', 0.9).padStart(6)} -> ${sec('on', 0.9)}   ${lost('la', 'off')} -> ${lost('la', 'on')}   ${lost('ld', 'off')} -> ${lost('ld', 'on')}`);
  };
  line('all battles', P);
  if (P.every((p) => p.card !== undefined)) console.log(`  (the odds card gives the attack ${(100 * mean(P.map((p) => p.card!))).toFixed(1)}: ${[...new Set(P.map((p) => p.tags[0]))].map((g) => `${g} ${(100 * mean(P.filter((p) => p.tags[0] === g).map((p) => p.card!))).toFixed(1)}`).join(', ')})`);
  for (const k of [0, 1]) for (const g of [...new Set(P.map((p) => p.tags[k]))].sort()) line(`  ${g}`, P.filter((p) => p.tags[k] === g));
  for (const [lo, hi] of [[0, 0.8], [0.8, 1.25], [1.25, 2], [2, 99]]) line(`  odds ${lo} to ${hi === 99 ? 'more' : hi}`, P.filter((p) => p.odds >= lo && p.odds < hi));
  console.log('\ncrossings of a hedge by a block on foot, the rule on:\n                                a battle   seconds lost a crossing   none of its front served   some   all   mean share');
  const hop = (name: string, q: Pair[], a: boolean): void => {
    const H = q.flatMap((p) => p.on.hops.filter((h) => h.att === a));
    if (H.length) console.log(`${name.padEnd(30)}${(H.length / q.length).toFixed(1).padStart(8)}${mean(H.map((h) => h.lost)).toFixed(1).padStart(16)} (9 in 10 under ${at(H.map((h) => h.lost), 0.9).toFixed(1)})${(100 * mean(H.map((h) => (h.open < 0.01 ? 1 : 0)))).toFixed(0).padStart(14)}%${(100 * mean(H.map((h) => (h.open >= 0.01 && h.open < 0.95 ? 1 : 0)))).toFixed(0).padStart(14)}%${(100 * mean(H.map((h) => (h.open >= 0.95 ? 1 : 0)))).toFixed(0).padStart(6)}%${mean(H.map((h) => h.open)).toFixed(2).padStart(10)}`);
  };
  for (const g of [...new Set(P.map((p) => p.tags[1]))].sort()) for (const a of [true, false]) hop(`${g}: ${a ? 'attack' : 'defence'}`, P.filter((p) => p.tags[1] === g), a);
  const cleared = (h: Hop): boolean => h.bare > h.lost + 0.05, all = P.flatMap((p) => p.on.hops), by = all.filter(cleared), not = all.filter((h) => !cleared(h));
  console.log(`\nwhere vehicles had been through (${(100 * by.length / Math.max(1, all.length)).toFixed(0)} in 100 crossings): ${mean(by.map((h) => h.lost)).toFixed(1)} s lost, ${mean(by.map((h) => h.bare)).toFixed(1)} without them; elsewhere ${mean(not.map((h) => h.lost)).toFixed(1)} s`);
  for (const a of [true, false]) { const T = P.filter((p) => p.tags[1] === 'tanks both sides' || p.tags[1] === (a ? 'tanks attack' : 'tanks defend')); if (T.length) console.log(`  saved a battle by the ${a ? 'attack' : 'defence'} with tanks, all its blocks together: ${mean(T.map((p) => p.on.hops.filter((h) => h.att === a).reduce((n, h) => n + h.bare - h.lost, 0))).toFixed(0)} s`); }
  console.log(`\nlanes flattened a battle: ${mean(P.map((p) => p.on.lanes)).toFixed(1)}, at most ${Math.max(...P.map((p) => p.on.lanes))}; the rules' own time a battle ${mean(P.map((p) => p.off.ms)).toFixed(0)} ms off, ${mean(P.map((p) => p.on.ms)).toFixed(0)} on`);
}

function tickets(out: string): void {
  const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC, items: Item[] = [];
  const mixes: [string, Record<string, number>, Record<string, number>][] = [
    ['a1i2va1i2', { arm: 1, inf: 2 }, { arm: 1, inf: 2 }], ['a1i2vi3', { arm: 1, inf: 2 }, { inf: 3 }], ['a2i2vi3', { arm: 2, inf: 2 }, { inf: 3 }], ['i3va1i1', { inf: 3 }, { arm: 1, inf: 1 }],
    ['i4vi3', { inf: 4 }, { inf: 3 }], ['i4vi2', { inf: 4 }, { inf: 2 }], ['a1i3va1i1', { arm: 1, inf: 3 }, { arm: 1, inf: 1 }], ['a1i1g1va1i1g1', { arm: 1, inf: 1, art: 1 }, { arm: 1, inf: 1, art: 1 }],
  ];
  let n = 0;
  for (const place of PLACES) for (const [name, a, d] of mixes) for (const [ta, td] of [[1, 1], [3, 1], [1, 2]] as const) {
    const pair = [['USA', 'GER'], ['GER', 'UK'], ['UK', 'GER'], ['GER', 'FRA'], ['GER', 'USA']][n++ % 5];
    const look = TC.customLook({ domain: 'land', place, size: 'great', role: 'att', seed: 1939, luck: true, me: { nat: pair[0], kit: 3, train: ta, buys: a }, them: { nat: pair[1], kit: 3, train: td, buys: d, works: n % 3 ? 0 : 1 } }) as { ticket: Item['ticket'] | null; live: Record<string, unknown> };
    const [f, g] = name.split('v'), tanks = f.startsWith('a') && g.startsWith('a') ? 'tanks both sides' : f.startsWith('a') ? 'tanks attack' : g.startsWith('a') ? 'tanks defend' : 'no tanks';
    if (look.ticket) items.push({ id: `${place}:${name}:${ta}${td}${n % 3 ? '' : ':dug'}`, tags: [place, tanks], odds: look.ticket.reckoning.odds, ticket: look.ticket, live: { designYears: look.live.designYears, kitYears: look.live.kitYears } });
  }
  writeFileSync(out, JSON.stringify(items));
  console.log(`${items.length} tickets; ${PLACES.map((p) => { const x = items.find((i) => i.tags[0] === p)!, h = hedgesFor(liveTicket(structuredClone(x.ticket), { me: null, sky: skyFor(x.ticket) }), `look:${p}`); return `${p}: ${h.hedges.length} hedge lines (${[...new Set(h.hedges.map((q) => q.kind))].join(', ')}), ${h.gates.length} gates`; }).join('; ')}`);
}
/** His own battle's places that lie in hedged country. */
const PLACES = (process.env.PLACES ?? 'maine,panama').split(',');

/**
 * What leading with tanks is worth: the same foot block marched the same 500 m over hedged ground three ways, with the rule
 * off, with it on and nobody before it, and with it on behind a tank block that went the same way first. Nobody fires.
 */
function lead(from: string): void {
  const seen = new Set<string>(), rows: { place: string; n: number; off: number; alone: number; behind: number }[] = [];
  for (const x of JSON.parse(readFileSync(from, 'utf8')) as Item[]) {
    if (seen.has(x.tags[0]) || x.tags[1] !== 'tanks both sides') continue;
    seen.add(x.tags[0]);
    const march = (at: number, on: boolean, tanks: boolean): { sec: number; met: number } => {
      const t = structuredClone(x.ticket); t.seed = 7; t.att.human = true; t.def.human = true;
      const live = liveTicket(t, { ...ROWS, ...x.live, crossing: on, me: 'att', sky: skyFor(t) } as Parameters<typeof liveTicket>[1]), sim = live.sim, f = hedgesFor(live, x.id);
      live.hedges(f.hedges as unknown as Parameters<typeof live.hedges>[0], f.gates as Parameters<typeof live.hedges>[1]);
      (sim as unknown as { drill: unknown }).drill = null;
      sim.ai.att = sim.ai.def = false;
      const inf = sim.units.find((u) => u.side === 'att' && u.kind === 'inf' && !u.team)!, arm = sim.units.find((u) => u.side === 'att' && u.kind === 'arm')!, foe = sim.units.find((u) => u.side === 'def')!;
      sim.units.splice(0, sim.units.length, inf, arm, foe);
      const X = sim.field.w * (0.15 + 0.7 * ((at * 0.618) % 1)), y0 = sim.field.h * 0.15;
      Object.assign(foe, { x: X < sim.field.w / 2 ? sim.field.w - 60 : 60, y: sim.field.h - 40 });
      Object.assign(inf, { x: X, y: y0, face: 0 }); Object.assign(arm, tanks ? { x: X, y: y0 + inf.d / 2 + arm.d / 2 + 25, face: 0 } : { x: foe.x, y: 40 });
      sim.setup = false;
      if (tanks) sim.command({ do: 'move', units: [arm.id], x: X, y: y0 + 700 }, 'att');
      sim.command({ do: 'move', units: [inf.id], x: X, y: y0 + 500 }, 'att');
      let i = 0, met = 0, was = false;
      for (; i < 3000 && inf.y < y0 + 480 && !sim.over; i++) { sim.step(); const k = sim.hedgeMeet(inf.x, inf.y - 6, inf.x, inf.y + 6); if (k && k.kind !== 'wall' && !was) met++; was = !!k; }
      if (process.env.WHERE) console.log(at, on, tanks, i, inf.x - X, inf.y - y0, inf.w, inf.d, inf.order, sim.over);
      return { sec: i * DT, met };
    };
    for (let at = 1; at <= 12; at++) { const off = march(at, false, false); if (off.met) rows.push({ place: x.tags[0], n: off.met, off: off.sec, alone: march(at, true, false).sec, behind: march(at, true, true).sec }); }
  }
  for (const r of rows) console.log(`${r.place.padEnd(8)} ${r.n} hedges in 500 m: ${r.off.toFixed(0)} s with the rule off, ${r.alone.toFixed(0)} alone, ${r.behind.toFixed(0)} behind tanks`);
  console.log(`a hedge costs ${(mean(rows.map((r) => r.alone - r.off)) / mean(rows.map((r) => r.n))).toFixed(1)} s alone and ${(mean(rows.map((r) => r.behind - r.off)) / mean(rows.map((r) => r.n))).toFixed(1)} s behind tanks (${rows.length} marches)`);
}

/** The drawn men and vehicles of one battle, the rule off and on: how many cross a hedge at a gap or over the bank, and how fast. */
function drawn(from: string, id: string): void {
  interface Drawn { x: number; y: number; role: string; pose: string; fell?: number }
  const items = JSON.parse(readFileSync(from, 'utf8')) as Item[], x = items.find((i) => i.id === id) ?? items.find((i) => i.tags[1] === 'tanks both sides')!;
  for (const on of [false, true]) {
    const t = structuredClone(x.ticket); t.seed = 7; t.att.human = t.def.human = false;
    const live = liveTicket(t, { ...ROWS, ...x.live, crossing: on, me: null, sky: skyFor(t) } as Parameters<typeof liveTicket>[1]), sim = live.sim, f = hedgesFor(live, x.id);
    live.hedges(f.hedges as unknown as Parameters<typeof live.hedges>[0], f.gates as Parameters<typeof live.hedges>[1]);
    const drill = (sim as unknown as { drill: { squads: Map<number, { men: Drawn[]; veh: Drawn[] }> } }).drill, was = new Map<Drawn, [number, number]>();
    const n: Record<string, number[]> = { 'men at a gate or a cut': [], 'men in a lane': [], 'men over the bank': [], 'vehicles at a gate or a cut': [], 'vehicles in a lane': [], 'vehicles over the bank': [] };
    const over: [number, number][] = [];
    let ms = 0;
    for (let i = 0; i < 6000 && !sim.over; i++) {
      const t0 = performance.now(); sim.step(); ms += performance.now() - t0;
      for (const sq of drill.squads.values()) for (const m of [...sq.men, ...sq.veh]) {
        const p = was.get(m); was.set(m, [m.x, m.y]);
        if (!p || m.fell !== undefined || m.pose === 'mounted') continue;
        const d = Math.hypot(m.x - p[0], m.y - p[1]);
        if (d < 1e-6 || d > 4) continue;
        const k = sim.hedgeMeet(p[0], p[1], m.x, m.y);
        if (!k || k.kind === 'wall') continue;
        const who = ['tank', 'lorry', 'gun'].includes(m.role) ? 'vehicles' : 'men';
        if (who === 'vehicles') over.push([k.x, k.y]);
        const near = (g: { x: number; y: number; width?: number }): boolean => Math.hypot(g.x - k.x, g.y - k.y) < (g.width ?? 3) / 2 + 1.5;
        n[`${who} ${sim.lanes.some(near) ? 'in a lane' : sim.gates.some(near) ? 'at a gate or a cut' : 'over the bank'}`].push(d / DT);
      }
    }
    console.log(`${x.id}, the rule ${on ? 'on' : 'off'}: ${sim.over?.winner} after ${sim.over?.seconds} s, ${sim.lanes.length} lanes (${sim.lanes.filter((g) => over.some(([a, b]) => Math.hypot(a - g.x, b - g.y) < 3)).length} with a drawn vehicle through them, ${sim.lanes.filter((g) => over.some(([a, b]) => Math.hypot(a - g.x, b - g.y) < 8)).length} within 8 m), ${(ms / Math.max(1, sim.t / DT)).toFixed(2)} ms a step`);
    for (const [k, v] of Object.entries(n)) if (v.length) console.log(`  ${k.padEnd(28)}${String(v.length).padStart(6)} times, ${mean(v).toFixed(1)} m a second`);
  }
}

const [what, ...rest] = process.argv.slice(2);
if (what === 'table') table(rest);
else if (what === 'tickets') tickets(rest[0]);
else if (what === 'lead') lead(rest[0]);
else if (what === 'drawn') drawn(rest[0], rest[1]);
else if (what === 'fight') {
  const [from, out, seeds, part, low, lane, day] = rest, [me, of] = part.split('/').map(Number);
  // (another figure tried without a new build)
  if (low) LAND.crossing.pace.hedgerow = LAND.crossing.pace.bank = Number(low);
  if (lane) LAND.crossing.serves.lane = Number(lane);
  if (day) LAND.crossing.day = Number(day);
  // (OFF=<jsonl>[,...]: the same battles fought with the rule off already, taken from there)
  const known = new Map((process.env.OFF ?? '').split(',').filter(Boolean).flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l): [string, Pair] => { const p = JSON.parse(l) as Pair; return [`${p.id}#${p.s}`, p]; })));
  const items = JSON.parse(readFileSync(from, 'utf8')) as Item[];
  const done = new Set(existsSync(out) ? readFileSync(out, 'utf8').split('\n').filter(Boolean).map((l) => { const p = JSON.parse(l) as Pair; return `${p.id}#${p.s}`; }) : []);
  let n = 0;
  for (let s = 0; s < Number(seeds); s++) for (const x of items) {
    if (n++ % of !== me - 1 || done.has(`${x.id}#${s}`)) continue;
    appendFileSync(out, JSON.stringify({ id: x.id, tags: x.tags, odds: x.odds, s, card: r4(cardChance(x.ticket.reckoning.odds, x.ticket.reckoning.dice)), on: fight(x, s, true), off: known.get(`${x.id}#${s}`)?.off ?? fight(x, s, false) } satisfies Pair) + '\n');
  }
} else console.error('tickets <tickets.json> | lead <tickets.json> | drawn <tickets.json> [ticket] | fight <tickets.json> <out.jsonl> <seeds> <part>/<parts> [low] [lane] [day] | table <out.jsonl> [...]');
