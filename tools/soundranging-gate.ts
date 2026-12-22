// Sound ranging, measured (release 2; Brian, 28 November 2026; the design director's ruling of 02:36Z that day): the same
// battles fought with the rule off and on. Not a test and not shipped: a measuring tool, as tools/land-luck/measure.ts is,
// whose tickets it fights. It prints, for each side's batteries, how many were found by their own fire from far back, the
// seconds to locate them and what they lost while not located, on against off, and how many battles ended another way.
// Nothing is tuned after it.
//
//   tickets <tickets.json>                                      battles of his own with guns on both sides, in every country
//   fight <tickets.json> <out.jsonl> <seeds> <part>/<parts>     every ticket fought on and off, one line a pair; resumable
//   table <out.jsonl> [...]
//
// tools/land-luck's tickets (measure.mjs tickets <tickets.json> 36 96) serve too, but few of those armies bring guns (15 of
// 219 on 22 December 2026), and only a battery is ranged: they show how often it comes up in a war. HEDGES and HEDGE_DIR as there: with
// them the fields have the hedges, gates and walls the 3D game lays, which batteries hide behind.
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import '../unreal/TheaterCommand/Rules/custom-bridge';
import { execFileSync } from 'node:child_process';
import { appendFileSync, existsSync, mkdirSync, readFileSync, renameSync, unlinkSync, writeFileSync } from 'node:fs';
import { latLonOf } from '../src/battle/air/sky';
import type { FieldTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land/field';
import { liveTicket, ticketSky } from '../src/battle/land/live';
import type { LandUnit } from '../src/battle/land/units';
import { createGame } from '../src/campaign/game';
import { realLuckFor } from '../src/campaign/realluck';

interface Item { id: string; tags: string[]; odds: number; ticket: FieldTicket<LandPlace>; live: Record<string, unknown> }
/** One battery found by its own fire from far back: its side, when, the seconds till it was located (null: never), the seconds it fired of them, and its losses the while, as a share of its strength. */
interface Found { s: Side; t: number; secs: number | null; fired: number; lost: number }
interface Fought { w: number; how: string; sec: number; la: number; ld: number; found: Found[] }
interface Pair { id: string; tags: string[]; odds: number; s: number; h: number; on: Fought; off: Fought; same: boolean }

/** The rows of the Battle rules card his game has on, as tools/land-luck/measure.ts has them, with luck like real battles and line of sight. */
const ROWS = { platoons: false, smoke: false, bearers: false, ownkit: true, blast: true, escort: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, tankmind: true, life: true, exits: true, fallen: true, sight: true };

let earth: Map<string, [number, number]> | null = null;
const latLonFor = (name: string): [number, number] | undefined => (earth ??= new Map(createGame(1, null).regions.map((r) => [r.name, latLonOf(r.x, r.y)]))).get(name);

function hedgesFor(live: { header(): unknown }, key: string): { hedges: unknown[]; gates: unknown[] } | null {
  const tool = process.env.HEDGES, dir = process.env.HEDGE_DIR ?? '/tmp/soundranging-hedges';
  if (!tool) return null;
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

function fight(x: Item, s: number, on: boolean): Fought & { h: number } {
  const t = structuredClone(x.ticket);
  t.seed = (t.seed + s * 7919) >>> 0;
  t.att.human = false; t.def.human = false;
  t.reckoning.spread = realLuckFor(t);
  const at = latLonFor(t.place.name);
  const live = liveTicket(t, { ...ROWS, ...x.live, soundranging: on, me: null, ...(at ? { sky: { ...ticketSky(t), latLon: at } } : {}) } as Parameters<typeof liveTicket>[1]);
  const sim = live.sim, f = hedgesFor(live, `${x.id}#${s}`);
  if (f?.hedges.length) live.hedges(f.hedges as Parameters<typeof live.hedges>[0], f.gates as Parameters<typeof live.hedges>[1]);
  const b = sim as unknown as { drill: unknown; reveal(u: LandUnit, how: string, by?: LandUnit): void; farBack(u: LandUnit, by?: LandUnit): boolean };
  b.drill = null;
  const found: Found[] = [], open: { u: LandUnit; f: Found; str: number }[] = [], reveal = b.reveal.bind(sim);
  // (read off the rule's own test in both arms, so on and off count the same batteries)
  b.reveal = (u, how, by) => {
    const far = !!u.hid && how === 'fired' && b.farBack(u, by);
    reveal(u, how, by);
    if (far) { const n: Found = { s: u.side, t: r1(sim.t), secs: null, fired: 0, lost: 0 }; found.push(n); open.push({ u, f: n, str: u.str }); }
  };
  for (let i = 0; i < 400000 && !sim.over; i++) {
    sim.step();
    for (let k = open.length - 1; k >= 0; k--) {
      const { u, f: n, str } = open[k];
      n.lost = r4((str - u.str) / Math.max(1e-9, u.str0));
      if (u.engaged !== undefined && u.state !== 'gone' && u.state !== 'withdrawn') n.fired = r1(n.fired + 0.1);
      if (u.unloc === undefined) { if (u.state !== 'gone' && u.state !== 'withdrawn') n.secs = r1(sim.t - n.t); open.splice(k, 1); }
    }
  }
  const o = sim.over!;
  return { w: o.winner === 'att' ? 1 : 0, how: o.how, sec: o.seconds, la: r4(o.lost.att), ld: r4(o.lost.def), found, h: f?.hedges.length ?? 0 };
}

const mean = (a: number[]): number => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length);
const middle = (a: number[]): number => { const b = [...a].sort((x, y) => x - y); return b.length ? b[Math.floor(b.length / 2)] : NaN; };

function table(files: string[]): void {
  const P = files.flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as Pair));
  const hit = P.filter((p) => p.on.found.length || p.off.found.length);
  console.log(`${P.length} battles fought off and on (${new Set(P.map((p) => p.id)).size} tickets); in ${hit.length} a battery was found by its own fire from far back`);
  console.log('\n                       batteries  located   seconds to locate   seconds of      lost while not located,');
  console.log('                           found             (middle, mean)     its own fire    % of the battery');
  for (const s of ['att', 'def'] as Side[]) for (const arm of ['off', 'on'] as const) {
    const F = P.flatMap((p) => p[arm].found.filter((f) => f.s === s)), L = F.filter((f) => f.secs !== null);
    console.log(`${s === 'att' ? "the attack's " : "the defence's"} ${arm.padEnd(4)}${String(F.length).padStart(14)}${`${Math.round(100 * L.length / Math.max(1, F.length))}%`.padStart(9)}${middle(L.map((f) => f.secs!)).toFixed(0).padStart(10)}${mean(L.map((f) => f.secs!)).toFixed(0).padStart(8)}${mean(L.map((f) => f.fired)).toFixed(0).padStart(16)}${(100 * mean(F.map((f) => f.lost))).toFixed(1).padStart(22)}`);
  }
  const won = (arm: 'on' | 'off', q: Pair[]): number => 100 * mean(q.map((p) => p[arm].w));
  const line = (name: string, q: Pair[]): void => {
    const d = q.map((p) => p.on.w - p.off.w), se = 196 * Math.sqrt(mean(d.map((v) => (v - mean(d)) ** 2)) / Math.max(1, q.length));
    console.log(`${name.slice(0, 26).padEnd(27)}${String(q.length).padStart(5)}${won('off', q).toFixed(1).padStart(8)}${won('on', q).toFixed(1).padStart(8)}   ${(100 * mean(d) >= 0 ? '+' : '') + (100 * mean(d)).toFixed(1)} ±${se.toFixed(1)}   to the attack ${d.filter((v) => v > 0).length}, to the defence ${d.filter((v) => v < 0).length}   lost off/on: attack ${(100 * mean(q.map((p) => p.off.la))).toFixed(1)}/${(100 * mean(q.map((p) => p.on.la))).toFixed(1)}, defence ${(100 * mean(q.map((p) => p.off.ld))).toFixed(1)}/${(100 * mean(q.map((p) => p.on.ld))).toFixed(1)}`);
  };
  console.log('\n                               n  att won off    on   change      battles that ended the other way');
  line('all battles', P); line('where a battery was found', hit);
  line("only the attack's found", hit.filter((p) => !p.on.found.some((f) => f.s === 'def') && !p.off.found.some((f) => f.s === 'def')));
  line("only the defence's found", hit.filter((p) => !p.on.found.some((f) => f.s === 'att') && !p.off.found.some((f) => f.s === 'att')));
  for (const g of [...new Set(hit.map((p) => p.tags[0]))].sort()) line(`  ${g}`, hit.filter((p) => p.tags[0] === g));
  const bad = P.filter((p) => !p.on.found.length && !p.same);
  console.log(`\nwith no battery found so, off and on fought the same battle in ${P.filter((p) => !p.on.found.length && p.same).length} of ${P.filter((p) => !p.on.found.length).length}${bad.length ? ` (NOT in ${bad.map((p) => p.id).join(', ')})` : ''}`);
}

/** Battles of his own as his game's table opens them, guns with both armies: every country, tanks or none, even odds and not. */
function tickets(out: string): void {
  const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC, items: Item[] = [];
  const mixes: [string, Record<string, number>, Record<string, number>][] = [
    ['i2g1vi2g1', { inf: 2, art: 1 }, { inf: 2, art: 1 }], ['i3g1vi2g1', { inf: 3, art: 1 }, { inf: 2, art: 1 }],
    ['a1i2g1vi3g1', { arm: 1, inf: 2, art: 1 }, { inf: 3, art: 1 }], ['a1i1g1va1i1g1', { arm: 1, inf: 1, art: 1 }, { arm: 1, inf: 1, art: 1 }],
  ];
  let n = 0;
  for (const place of ['pomorze', 'maine', 'valdai', 'sidi-barrani', 'algiers', 'calabria', 'orel', 'panama']) for (const [name, a, d] of mixes) for (const [ta, td] of [[1, 1], [3, 1], [1, 2]] as const) {
    const pair = [['GER', 'FRA'], ['USA', 'GER'], ['SOV', 'GER'], ['UK', 'ITA'], ['GER', 'SOV']][n++ % 5];
    const look = TC.customLook({ domain: 'land', place, size: 'great', role: 'att', seed: 1939, luck: true, me: { nat: pair[0], kit: 3, train: ta, buys: a }, them: { nat: pair[1], kit: 3, train: td, buys: d, works: n % 3 ? 0 : 1 } }) as { ticket: Item['ticket'] | null; live: Record<string, unknown> };
    if (look.ticket) items.push({ id: `guns:${place}:${name}:${ta}${td}${n % 3 ? '' : ':dug'}`, tags: [look.ticket.place.terrain], odds: look.ticket.reckoning.odds, ticket: look.ticket, live: { designYears: look.live.designYears, kitYears: look.live.kitYears } });
  }
  writeFileSync(out, JSON.stringify(items));
  console.log(`${items.length} tickets, ${items.filter((x) => (['att', 'def'] as Side[]).every((s) => x.ticket[s].forces.some((f) => f.kind === 'art'))).length} with guns on both sides`);
}

const [what, ...rest] = process.argv.slice(2);
if (what === 'table') table(rest);
else if (what === 'tickets') tickets(rest[0]);
else if (what === 'fight') {
  const [tickets, out, seeds, part] = rest, [me, of] = part.split('/').map(Number);
  const items = JSON.parse(readFileSync(tickets, 'utf8')) as Item[];
  const done = new Set(existsSync(out) ? readFileSync(out, 'utf8').split('\n').filter(Boolean).map((l) => { const p = JSON.parse(l) as Pair; return `${p.id}#${p.s}`; }) : []);
  let n = 0;
  for (let s = 0; s < Number(seeds); s++) for (const x of items) {
    if (n++ % of !== me - 1 || done.has(`${x.id}#${s}`)) continue;
    const { h, ...on } = fight(x, s, true), { h: _h, ...off } = fight(x, s, false);
    const same = JSON.stringify([on.w, on.how, on.sec, on.la, on.ld]) === JSON.stringify([off.w, off.how, off.sec, off.la, off.ld]);
    appendFileSync(out, JSON.stringify({ id: x.id, tags: x.tags, odds: x.odds, s, h, on, off, same } satisfies Pair) + '\n');
  }
} else console.error('tickets <tickets.json> | fight <tickets.json> <out.jsonl> <seeds> <part>/<parts> | table <out.jsonl> [...]');
