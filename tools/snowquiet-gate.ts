// Snow deadens the field, measured (release 2; Brian, 28 November 2026; the design director's ruling DD-0236, form 2: "the
// gate prints how often it acts, each side and war, and a small size is reported, never widened"): the same battles fought
// with the rule off and on. Not a test and not shipped: a measuring tool, as tools/soundranging-gate.ts is. It prints, for
// each side's tanks, how many went into cover unseen, how they were found and from how far, and how many battles ended
// another way. Nothing is tuned after it.
//
//   tickets <tickets.json> [<land-luck tickets.json>]          battles of his own in the snow, tanks with one or both sides,
//                                                             and every ticket of tools/land-luck's that lies under deep snow
//   fight <tickets.json> <out.jsonl> <seeds> <part>/<parts>     every ticket fought on and off, one line a pair; resumable
//   table <out.jsonl> [...]
//   word                                                        where the campaign's weather word says snow and none lies
//
// HEDGES and HEDGE_DIR as in tools/land-luck/run.sh.
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import '../unreal/TheaterCommand/Rules/custom-bridge';
import { execFileSync } from 'node:child_process';
import { appendFileSync, existsSync, mkdirSync, readFileSync, renameSync, unlinkSync, writeFileSync } from 'node:fs';
import { latLonOf } from '../src/battle/air/sky';
import type { FieldTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land/field';
import { liveTicket, ticketSky } from '../src/battle/land/live';
import { LAND } from '../src/battle/land/rules';
import { snowLying, type SnowField } from '../src/battle/land/snow';
import type { LandUnit } from '../src/battle/land/units';
import { createGame } from '../src/campaign/game';
import { realLuckFor } from '../src/campaign/realluck';
import { WEATHER, zoneOfRegion } from '../src/campaign/weather';

interface Item { id: string; tags: string[]; odds: number; ticket: FieldTicket<LandPlace>; live: Record<string, unknown> }
/** One tank block found in its cover: its side, when, how, and how far off the nearest enemy block stood. */
interface Found { s: Side; t: number; how: string; far: number }
interface Fought { w: number; how: string; sec: number; la: number; ld: number; hid: Record<Side, number>; found: Found[] }
interface Pair { id: string; tags: string[]; odds: number; s: number; snow: number; on: Fought; off: Fought; same: boolean }

/** The rows of the Battle rules card his game has on, as tools/soundranging-gate.ts has them, and the looks his winters are laid by. */
const ROWS = { platoons: false, smoke: false, bearers: false, ownkit: true, blast: true, escort: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, tankmind: true, life: true, exits: true, fallen: true, sight: true, soundranging: true };
const LOOKS = 'plain,america,city,climate';

let earth: Map<string, [number, number]> | null = null;
const latLonFor = (name: string): [number, number] | undefined => (earth ??= new Map(createGame(1, null).regions.map((r) => [r.name, latLonOf(r.x, r.y)]))).get(name);
const skyFor = (t: FieldTicket<LandPlace>): ReturnType<typeof ticketSky> => { const at = latLonFor(t.place.name); return { ...ticketSky(t), ...(at ? { latLon: at } : {}) }; };

function hedgesFor(live: { header(): unknown }, key: string): { hedges: unknown[]; gates: unknown[] } | null {
  const tool = process.env.HEDGES, dir = process.env.HEDGE_DIR ?? '/tmp/snowquiet-hedges';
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

function fight(x: Item, s: number, on: boolean): Fought & { snow: number } {
  const t = structuredClone(x.ticket);
  t.seed = (t.seed + s * 7919) >>> 0;
  t.att.human = false; t.def.human = false;
  t.reckoning.spread = realLuckFor(t);
  const live = liveTicket(t, { ...ROWS, ...x.live, snowquiet: on, looksOn: LOOKS, me: null, sky: skyFor(t) } as Parameters<typeof liveTicket>[1]);
  const sim = live.sim, snow = snowLying(live.header() as unknown as SnowField, LOOKS), f = hedgesFor(live, `${x.id}#${s}`);
  if (f?.hedges.length) live.hedges(f.hedges as Parameters<typeof live.hedges>[0], f.gates as Parameters<typeof live.hedges>[1]);
  const b = sim as unknown as { drill: unknown; gap(a: LandUnit, b: LandUnit): number; reveal(u: LandUnit, how: string, by?: LandUnit): void };
  b.drill = null;
  const found: Found[] = [], reveal = b.reveal.bind(sim), hid: Record<Side, Set<number>> = { att: new Set(), def: new Set() };
  b.reveal = (u, how, by) => {
    if (u.hid && u.kind === 'arm') {
      const near = Math.min(...sim.units.filter((e) => e.side !== u.side && e.str > 0 && e.state !== 'gone' && e.state !== 'withdrawn').map((e) => b.gap(u, e)));
      found.push({ s: u.side, t: r1(sim.t), how, far: Math.round(by ? b.gap(u, by) : near) });
    }
    reveal(u, how, by);
  };
  for (let i = 0; i < 400000 && !sim.over; i++) {
    sim.step();
    for (const u of sim.units) if (u.hid && u.kind === 'arm') hid[u.side].add(u.id);
  }
  const o = sim.over!;
  return { w: o.winner === 'att' ? 1 : 0, how: o.how, sec: o.seconds, la: r4(o.lost.att), ld: r4(o.lost.def), hid: { att: hid.att.size, def: hid.def.size }, found, snow: r4(snow) };
}

const mean = (a: number[]): number => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length);

function table(files: string[]): void {
  const P = files.flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as Pair));
  const heard = (p: Pair): boolean => [...p.on.found, ...p.off.found].some((f) => f.how === 'heard');
  console.log(`${P.length} battles under deep snow fought off and on (${new Set(P.map((p) => p.id)).size} tickets); in ${P.filter((p) => p.off.hid.att + p.off.hid.def + p.on.hid.att + p.on.hid.def > 0).length} a tank block was hidden at some time, in ${P.filter(heard).length} one was found by ear`);
  console.log('\n                      tank blocks     found by ear     seen     by their own fire   left cover   other');
  console.log('                       hidden         n   from (m)      n  from (m)      n              n         n');
  for (const s of ['att', 'def'] as Side[]) for (const arm of ['off', 'on'] as const) {
    const F = P.flatMap((p) => p[arm].found.filter((f) => f.s === s)), of = (h: string): Found[] => F.filter((f) => f.how === h), far = (h: string): string => (of(h).length ? mean(of(h).map((f) => f.far)).toFixed(0) : '-');
    const rest = F.filter((f) => !['heard', 'seen', 'fired', 'out'].includes(f.how)).length;
    console.log(`${(s === 'att' ? "the attack's" : "the defence's").padEnd(14)}${arm.padEnd(4)}${String(P.reduce((n, p) => n + p[arm].hid[s], 0)).padStart(8)}${String(of('heard').length).padStart(10)}${far('heard').padStart(9)}${String(of('seen').length).padStart(9)}${far('seen').padStart(9)}${String(of('fired').length).padStart(8)}${String(of('out').length).padStart(15)}${String(rest).padStart(10)}`);
  }
  const won = (arm: 'on' | 'off', q: Pair[]): number => 100 * mean(q.map((p) => p[arm].w));
  const line = (name: string, q: Pair[]): void => {
    if (!q.length) return;
    const d = q.map((p) => p.on.w - p.off.w), se = 196 * Math.sqrt(mean(d.map((v) => (v - mean(d)) ** 2)) / Math.max(1, q.length));
    const lost = (k: 'la' | 'ld', arm: 'on' | 'off'): string => (100 * mean(q.map((p) => p[arm][k]))).toFixed(1);
    console.log(`${name.slice(0, 26).padEnd(27)}${String(q.length).padStart(5)}${won('off', q).toFixed(1).padStart(8)}${won('on', q).toFixed(1).padStart(8)}   ${(mean(d) >= 0 ? '+' : '') + (100 * mean(d)).toFixed(1)} ±${se.toFixed(1)}   to the attack ${d.filter((v) => v > 0).length}, to the defence ${d.filter((v) => v < 0).length}   lost: attack ${lost('la', 'off')} -> ${lost('la', 'on')}, defence ${lost('ld', 'off')} -> ${lost('ld', 'on')}`);
  };
  console.log('\n                               n  att won off    on   change      battles that ended the other way');
  line('all battles', P); line('where one was found by ear', P.filter(heard));
  for (const w of ['own', 'war']) line(w === 'own' ? 'battles of his own' : "a computer war's battles", P.filter((p) => p.id.startsWith('war') === (w === 'war')));
  for (const g of [...new Set(P.map((p) => p.tags[1] ?? p.tags[0]))].sort()) line(`  ${g}`, P.filter((p) => (p.tags[1] ?? p.tags[0]) === g));
  const calm = P.filter((p) => !heard(p));
  console.log(`\nwith none found by ear, off and on fought the same battle in ${calm.filter((p) => p.same).length} of ${calm.length}; ${P.filter((p) => !p.same).length} of all ${P.length} went another way in some figure`);
}

/** Every ticket of the file, and of ones made here, whose field lies under deep snow. */
function tickets(out: string, luck?: string): void {
  const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC, items: Item[] = [];
  const mixes: [string, Record<string, number>, Record<string, number>][] = [
    ['a1i2va1i2', { arm: 1, inf: 2 }, { arm: 1, inf: 2 }], ['a1i2vi3', { arm: 1, inf: 2 }, { inf: 3 }], ['a2vi2', { arm: 2 }, { inf: 2 }], ['a2va2', { arm: 2 }, { arm: 2 }],
    ['i3va1i1', { inf: 3 }, { arm: 1, inf: 1 }], ['a1i3va1i1', { arm: 1, inf: 3 }, { arm: 1, inf: 1 }], ['a1i1g1va1i1g1', { arm: 1, inf: 1, art: 1 }, { arm: 1, inf: 1, art: 1 }], ['i4va2', { inf: 4 }, { arm: 2 }],
  ];
  let n = 0;
  for (const place of ['orel', 'valdai']) for (const [name, a, d] of mixes) for (const [ta, td] of [[1, 1], [3, 1], [1, 2]] as const) {
    const pair = [['GER', 'SOV'], ['SOV', 'GER'], ['USA', 'GER'], ['GER', 'UK'], ['SOV', 'FIN']][n++ % 5];
    const look = TC.customLook({ domain: 'land', place, size: 'great', role: 'att', seed: 1939, luck: true, me: { nat: pair[0], kit: 3, train: ta, buys: a }, them: { nat: pair[1], kit: 3, train: td, buys: d, works: n % 3 ? 0 : 1 } }) as { ticket: Item['ticket'] | null; live: Record<string, unknown> };
    const tanks = name.startsWith('a') && name.split('v')[1].startsWith('a') ? 'tanks both sides' : name.startsWith('a') ? 'tanks attack' : 'tanks defend';
    if (look.ticket) items.push({ id: `own:${place}:${name}:${ta}${td}${n % 3 ? '' : ':dug'}`, tags: [place, tanks], odds: look.ticket.reckoning.odds, ticket: look.ticket, live: { designYears: look.live.designYears, kitYears: look.live.kitYears } });
  }
  const theirs = luck ? (JSON.parse(readFileSync(luck, 'utf8')) as Item[]) : [];
  const deep = [...items, ...theirs].filter((x) => snowLying(liveTicket(structuredClone(x.ticket), { me: null, sky: skyFor(x.ticket) }).header() as unknown as SnowField, LOOKS) >= LAND.hide.snow.from);
  const seen = new Set<string>(), once = deep.filter((x) => !seen.has(x.id) && seen.add(x.id));
  writeFileSync(out, JSON.stringify(once));
  console.log(`${once.length} tickets under deep snow: ${once.filter((x) => items.includes(x)).length} of ${items.length} made here, ${once.filter((x) => theirs.includes(x)).length} of ${theirs.length} of tools/land-luck's`);
}

/** Every province of the whole-world map, every month: where the weather word is 'snow' and no snow is drawn, by seeds. */
function word(): void {
  const g = createGame(1, null), months = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];
  let said = 0, bare = 0, deep = 0;
  const where = new Map<string, number>(), names = new Map<string, Set<string>>();
  for (const r of g.regions) {
    const zone = WEATHER.zones[zoneOfRegion(g, r.id)];
    if (!zone) continue;
    for (const m of zone.snow) for (let s = 0; s < 4; s++) {
      const h: SnowField = { seed: 1939 + s * 7919, date: `${months[m - 1]} 1943`, weather: 'snow', sky: { latLon: latLonOf(r.x, r.y) }, field: { ground: [], grounds: [], place: { terrain: r.terrain } } };
      const lies = snowLying(h, LOOKS);
      said++;
      if (lies >= LAND.hide.snow.from) deep++;
      if (lies === 0) { bare++; where.set(zone.name, (where.get(zone.name) ?? 0) + 1); names.set(zone.name, (names.get(zone.name) ?? new Set()).add(r.name)); }
    }
  }
  console.log(`the word is snow in ${said} (province, month, seed): deep snow drawn in ${deep}, thinner in ${said - deep - bare}, none in ${bare}`);
  for (const [z, n] of where) console.log(`  ${z}: ${n} drawn bare, in ${[...names.get(z)!].join(', ')}`);
}

const [what, ...rest] = process.argv.slice(2);
if (what === 'table') table(rest);
else if (what === 'word') word();
else if (what === 'tickets') tickets(rest[0], rest[1]);
else if (what === 'fight') {
  const [from, out, seeds, part] = rest, [me, of] = part.split('/').map(Number);
  const items = JSON.parse(readFileSync(from, 'utf8')) as Item[];
  const done = new Set(existsSync(out) ? readFileSync(out, 'utf8').split('\n').filter(Boolean).map((l) => { const p = JSON.parse(l) as Pair; return `${p.id}#${p.s}`; }) : []);
  let n = 0;
  for (let s = 0; s < Number(seeds); s++) for (const x of items) {
    if (n++ % of !== me - 1 || done.has(`${x.id}#${s}`)) continue;
    const { snow, ...on } = fight(x, s, true), { snow: _s, ...off } = fight(x, s, false);
    const same = JSON.stringify([on.w, on.how, on.sec, on.la, on.ld]) === JSON.stringify([off.w, off.how, off.sec, off.la, off.ld]);
    appendFileSync(out, JSON.stringify({ id: x.id, tags: x.tags, odds: x.odds, s, snow, on, off, same } satisfies Pair) + '\n');
  }
} else console.error('tickets <tickets.json> [<land-luck tickets.json>] | fight <tickets.json> <out.jsonl> <seeds> <part>/<parts> | table <out.jsonl> [...] | word');
