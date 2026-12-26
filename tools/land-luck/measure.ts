// Luck like real battles, measured (release 2; the land playtest's ODDS-6, ODDS-7 and ODDS-8): how often an attack wins on
// the field against the chance its card gave, by the card's odds, and what each side loses. Not a test and not shipped: a
// measuring tool, as tools/snipers-gate.ts is. The one calibration is data/campaign/realluck.json. Run it by
// tools/land-luck/run.sh, whose head says how.
//
//   tickets <tickets.json> [months] [take]    battles of your own over every kind of ground and mix, and attacks out of
//                                             computer-played wars, each as its ticket stands with the switch on
//   rare <tickets.json> [months] [wars] [take]    attacks out of the wars on the rarer grounds alone (swamp, mountains, city
//                                             streets, the northern forests), 'take' of each kind and band of odds
//   small <tickets.json> [months] [each]      small armies laid on the wars' own borders (one or two corps a side of one to
//                                             three divisions; cavalry, tanks, foot), 'each' of every mix on every ground
//   fight <tickets.json> <arm> <out.jsonl> <seeds> <part>/<parts>     battles fought to their end, one line each
//   trace <tickets.json> <arm> <out.jsonl> <seeds> <part>/<parts>     the same with nobody ever quitting, for the fit
//   check <trace.jsonl> [...]                 the bands from the traces, over every draw of the two breaking points
//   table <out.jsonl> [...]                   the bands from the fights, and by ground, by arms and by works
//   pair <trace.jsonl> <out.jsonl>            whether each fight ended as its trace says it must, on the points it drew
//   fit <trace.jsonl> [...]                   the numbers of realluck.json worked out afresh from the traces
//
// An arm is comma-separated words: luck | noluck (the switch), sight | nosight (line of sight), pierce | nopierce (only
// anti-tank weapons take a tank), bearers | nobearers (the stretcher bearers), runs | noruns (planes hit what they fly
// over), long | nolong (tanks duel at long range), staff | nostaff (with pierce, the staffs know what stops a tank),
// atguns | noatguns (anti-tank batteries of their own), stand, facing, teams (a stand is kept, units face the fire that
// hurts most, every infantry force with its own machine guns and mortars: each with the ones before it), gunwise |
// nogunwise (the general uses his guns well: the computer opponent thread's staff habits, staffguns.ts), tankwise |
// notankwise (the general plans around tanks: the same thread's, stafftanks.ts; it acts only with pierce and staff); all
// but the first two are as ROWS below has them where not said. Every run is resumable.
import { execFileSync } from 'node:child_process';
import { appendFileSync, existsSync, mkdirSync, readFileSync, renameSync, unlinkSync, writeFileSync } from 'node:fs';
import { latLonOf } from '../../src/battle/air/sky';
import { liveTicket, ticketSky } from '../../src/battle/land/live';
import { staffOnly } from '../../src/battle/land/offered';
import { ownTeams } from '../../src/battle/land/own-teams';
import { landTicket } from '../../src/battle/land/ticket';
import { createGame, ensureSupply, hostileUnits, limitAttackers, atWar } from '../../src/campaign/game';
import { loadGame } from '../../src/campaign/save';
import { stepAI } from '../../src/campaign/turn';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';
import { REALLUCK, cardChance, meetingOf, middles, pointAt, type Meeting } from '../../src/battle/land/realluck';
import { LAND } from '../../src/battle/land/rules';
import { realLuckFor, setRealLuck } from '../../src/campaign/realluck';
import type { FieldTicket } from '../../src/battle/core/types';
import type { LandPlace } from '../../src/battle/land/field';
import type { Game } from '../../src/campaign/types';

type T = FieldTicket<LandPlace>;
/** The calls his game's table makes, so a battle of your own here follows every switch his follows. */
const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
interface Item { id: string; set: 'own' | 'war'; tags: string[]; odds: number; ticket: T; live: Record<string, unknown> }

// ---- The tickets ------------------------------------------------------------------------------------------------------

/** The rows of the Battle rules card his game has on (Release2Ship.cpp, LandLive.cpp), the drawn-only ones left out. */
const ROWS = { platoons: false, smoke: false, bearers: true, runs: true, pierce: true, longshot: true, ownkit: true, blast: true, escort: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, tankmind: true, life: true, exits: true, fallen: true, cracks: true, trueambush: true, patient: true, tankwise: true };

const tagsOf = (t: T): string[] => {
  const foot = (s: 'att' | 'def'): boolean => !t[s].forces.some((f) => f.kind === 'arm' || f.kind === 'mot');
  const arm = (s: 'att' | 'def'): boolean => t[s].forces.some((f) => f.kind === 'arm');
  return [
    t.place.terrain, foot('att') && foot('def') ? 'foot only' : arm('att') && arm('def') ? 'tanks both sides' : arm('att') ? 'tanks attack' : arm('def') ? 'tanks defend' : 'lorried',
    ...(t.place.fort ? ['fort works'] : []), ...(t.def.forces.some((f) => f.dug) ? ['dug in'] : ['not dug in']),
    ...(t.place.townSize === 'capital' || t.place.townSize === 'city' || t.place.terrain === 'urban' ? ['streets'] : []), ...(t.place.river ? ['river'] : []),
  ];
};

function ownTickets(): Item[] {
  const out: Item[] = [];
  const places = ['pomorze', 'maine', 'valdai', 'sidi-barrani', 'algiers', 'calabria', 'orel', 'panama'];
  const mixes: [string, Record<string, number>, Record<string, number>][] = [
    ['i2v2', { inf: 2 }, { inf: 2 }], ['i3v2', { inf: 3 }, { inf: 2 }], ['i4v2', { inf: 4 }, { inf: 2 }], ['i3v1', { inf: 3 }, { inf: 1 }], ['i2v3', { inf: 2 }, { inf: 3 }],
    ['a1i2v1i2', { arm: 1, inf: 2 }, { arm: 1, inf: 2 }], ['a1i2vi3', { arm: 1, inf: 2 }, { inf: 3 }], ['a2vi2', { arm: 2 }, { inf: 2 }], ['a2va2', { arm: 2 }, { arm: 2 }], ['i3va1i1', { inf: 3 }, { arm: 1, inf: 1 }], ['m2i1vi2', { mot: 2, inf: 1 }, { inf: 2 }],
    ['i3g1vi2', { inf: 3, art: 1 }, { inf: 2 }],
  ];
  let n = 0;
  for (const [pi, place] of places.entries()) for (const [mi, [name, a, d]] of mixes.entries()) for (const [ta, td] of [[1, 1], [3, 1], [1, 2]] as const) {
    const works = (pi + mi + ta) % 3 === 0 ? 1 : 0;
    // (every other one, so that the set stays a good mix at a size that can be fought)
    if ((pi * 7 + mi * 3 + ta + td) % 2) continue;
    const pairs = [['GER', 'FRA'], ['USA', 'GER'], ['SOV', 'GER'], ['UK', 'ITA'], ['GER', 'SOV']][n++ % 5];
    const look = TC.customLook({ domain: 'land', place, size: 'great', role: 'att', seed: 1939, luck: true, me: { nat: pairs[0], kit: 3, train: ta, buys: a }, them: { nat: pairs[1], kit: 3, train: td, buys: d, works } }) as unknown as { ticket: T | null; live: Record<string, unknown> };
    if (!look.ticket) continue;
    out.push({ id: `own:${place}:${name}:${ta}${td}${works ? ':dug' : ''}`, set: 'own', tags: tagsOf(look.ticket), odds: look.ticket.reckoning.odds, ticket: look.ticket, live: { designYears: look.live.designYears, kitYears: look.live.kitYears } });
  }
  return out;
}

/** The computer's war as his game starts one: every campaign rule that is on in this tree's own ship list. */
function war(seed: number): Game {
  TC.start({ human: null, view: 'grand', seed });
  TC.r2Ship([...readFileSync(`${process.env.TREE ?? '.'}/unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp`, 'utf8').matchAll(/EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("[^"]*"\), TEXT\("([^"]*)"\), true/g)].map((m) => m[1]));
  const g = loadGame((TC.save() as { text: string }).text) as Game;
  setRealLuck(g, true);
  return g;
}

function warTickets(months: number, take: number): Item[] {
  const out: Item[] = [];
  for (const seed of [1, 2]) {
    const g = war(seed);
    let last = g.turn;
    while (g.turn <= months) {
      stepAI(g);
      if (g.turn === last) continue;
      last = g.turn;
      if ((g.turn + seed * 2) % 4) continue;
      out.push(...attacksNow(g, `war${seed}:${g.turn}`));
    }
  }
  // A stratified pick: the bands of odds in turn, each ground in turn, so no one kind of attack fills the set.
  const by = new Map<string, Item[]>();
  for (const x of out) { const k = `${bandOf(x.odds)}|${x.ticket.place.terrain}|${x.tags.includes('dug in')}|${x.tags[1]}`; (by.get(k) ?? by.set(k, []).get(k)!).push(x); }
  const keys = [...by.keys()].sort(), picked: Item[] = [];
  const perBand = new Map<number, number>();
  for (let i = 0; picked.length < take && i < 200; i++) for (const k of keys) {
    const x = by.get(k)![i], b = Number(k.split('|')[0]);
    if (!x || (perBand.get(b) ?? 0) >= take / 6) continue;
    perBand.set(b, (perBand.get(b) ?? 0) + 1);
    picked.push(x);
  }
  return picked;
}

/** The rarer grounds, which the main set holds too few of to judge, from every month of the wars: swamp, mountains, city streets and the northern pine forests. */
function rareTickets(months: number, seeds: number[], take: number): Item[] {
  const by = new Map<string, Item[]>();
  for (const seed of seeds) {
    const g = war(seed);
    let last = g.turn;
    while (g.turn <= months) {
      stepAI(g);
      if (g.turn === last) continue;
      last = g.turn;
      for (const x of attacksNow(g, `rare${seed}:${g.turn}`)) {
        const T = x.ticket.place.terrain, at = latLonFor(x.ticket.place.name);
        const kind = T === 'forest' ? (at && at[0] > 55 && at[1] > 5 ? 'pine forest' : null) : ['marsh', 'mountain', 'urban'].includes(T) ? T : null;
        if (!kind) continue;
        if (kind === 'pine forest') x.tags.push('pine');
        const k = `${kind}|${x.tags[1]}|${bandOf(x.odds)}`, q = by.get(k) ?? by.set(k, []).get(k)!;
        // (no place twice in a kind while another could stand in for it)
        if (q.length < take && (kind === 'marsh' || !q.some((y) => y.ticket.place.name === x.ticket.place.name))) q.push(x);
      }
    }
  }
  return [...by.keys()].sort().flatMap((k) => by.get(k)!);
}

/** What a laid corps is made of: its kind, how many divisions, how full its ranks. */
interface Laid { kind: string; divs: number; str: number }
const SMALL_GROUNDS = ['plains', 'forest', 'hills', 'marsh', 'mountain', 'desert'] as const;

/**
 * Small armies, which the wars' own attacks and the great battles hold hardly any of (the land playtest's ODD3-2): laid on
 * borders where two countries are at war, in the corps' own names, as the campaign's ticket would have them.
 */
function smallTickets(months: number, each: number): Item[] {
  const g = war(1);
  while (g.turn <= months) stepAI(g);
  ensureSupply(g);
  const out: Item[] = [], keep = { human: g.human, order: g.order, phase: g.phase };
  let state = 20261226;
  const u = (a: number, b: number): number => { state = (Math.imul(state, 1103515245) + 12345) & 0x7fffffff; return a + (b - a) * (state / 0x7fffffff); };
  const of = (n: number, x: () => Laid): Laid[] => Array.from({ length: n }, x), one = (a: number, b: number): number => Math.floor(u(a, b + 0.999));
  const mixes: [string, () => [Laid[], Laid[]]][] = [
    ['div', () => [of(1, () => ({ kind: 'inf', divs: 1, str: u(0.5, 1) })), of(1, () => ({ kind: 'inf', divs: 1, str: u(0.3, 1) }))]],
    ['worn', () => [of(1, () => ({ kind: 'inf', divs: one(1, 3), str: u(0.15, 0.4) })), of(1, () => ({ kind: 'inf', divs: one(1, 3), str: u(0.15, 0.4) }))]],
    ['corps', () => [of(1, () => ({ kind: 'inf', divs: 3, str: u(0.6, 1) })), of(1, () => ({ kind: 'inf', divs: one(2, 3), str: u(0.4, 1) }))]],
    ['cav', () => [of(one(1, 2), () => ({ kind: 'cav', divs: 1, str: u(0.6, 1) })), of(one(1, 2), () => ({ kind: 'cav', divs: 1, str: u(0.4, 1) }))]],
    ['cavinf', () => [of(one(1, 2), () => ({ kind: 'cav', divs: 1, str: u(0.6, 1) })), of(1, () => ({ kind: 'inf', divs: 1, str: u(0.4, 1) }))]],
    ['arm', () => [of(1, () => ({ kind: 'arm', divs: one(1, 2), str: u(0.5, 1) })), of(1, () => ({ kind: 'arm', divs: one(1, 2), str: u(0.3, 1) }))]],
    ['arminf', () => [of(1, () => ({ kind: 'arm', divs: one(1, 2), str: u(0.4, 1) })), of(1, () => ({ kind: 'inf', divs: one(1, 3), str: u(0.3, 1) }))]],
    ['infarm', () => [of(1, () => ({ kind: 'inf', divs: one(1, 3), str: u(0.4, 1) })), of(1, () => ({ kind: 'arm', divs: 1, str: u(0.3, 1) }))]],
    ['two', () => [of(2, () => ({ kind: 'inf', divs: one(2, 3), str: u(0.5, 1) })), of(one(1, 2), () => ({ kind: 'inf', divs: one(2, 3), str: u(0.4, 1) }))]],
  ];
  const borders = g.regions.flatMap((to) => to.nb.filter((j) => g.regions[j].ctrl !== to.ctrl && atWar(g, g.regions[j].ctrl, to.ctrl) && !hostileUnits(g, g.regions[j], g.regions[j].ctrl).length).map((j) => ({ from: g.regions[j], to })));
  if (!borders.length) return out;
  for (const terrain of SMALL_GROUNDS) for (const [name, mix] of mixes) for (let k = 0, tries = 0; k < each && tries < each * 6; tries++) {
    const { from, to } = borders[Math.floor(u(0, borders.length))] ?? borders[0], nat = from.ctrl, was = { from: from.units, to: to.units, terrain: to.terrain, all: g.corps.length };
    try {
      const lay = (x: Laid, who: string, r: typeof to): (typeof g.corps)[number] => {
        const like = g.corps.find((c) => c.nat === who && c.kind === x.kind && !c.dead) ?? g.corps.find((c) => c.nat === who && !c.dead && c.kind !== 'fort') ?? g.corps[0];
        const c = { ...structuredClone(like), id: g.nextCorps + g.corps.length, nat: who, kind: x.kind, divs: x.divs, str: x.str, org: 1, xp: 0.15, mor: 0.5, reg: r.id, apMax: 4, ap: 4, general: null, hold: false, supplied: true, fought: false, dead: false } as (typeof g.corps)[number];
        for (const old of ['leave', 'dug', 'dugFor', 'joint', 'divisions']) delete (c as unknown as Record<string, unknown>)[old];
        g.corps.push(c);
        return c;
      };
      const [mine, theirs] = mix();
      to.terrain = terrain;
      from.units = mine.map((x) => lay(x, nat, from)); to.units = theirs.map((x) => lay(x, to.ctrl!, to));
      g.human = nat; g.order = [nat!, ...keep.order.filter((x) => x !== nat)]; g.phase = 0;
      const t = landTicket(g, from.units, to);
      if (!t || !t.reckoning.luck || staffOnly(t)) continue;
      const { seen: _s, ...reckoning } = t.reckoning;
      if (reckoning.odds < 0.45 || reckoning.odds > 8) continue;
      const v = structuredClone({ ...t, reckoning }) as T;
      v.att.human = false; v.def.human = false;
      out.push({ id: `small:${terrain}:${name}:${k++}:${to.name}`, set: 'war', tags: [...tagsOf(v), `mix ${name}`], odds: reckoning.odds, ticket: v, live: {} });
    } finally { from.units = was.from; to.units = was.to; to.terrain = was.terrain; g.corps.length = was.all; g.human = keep.human; g.order = keep.order; g.phase = keep.phase; }
  }
  return out;
}

/** Every attack a front would allow this month, each country asked in turn as if its general sat at the table. */
function attacksNow(g: Game, key: string): Item[] {
  const out: Item[] = [], keep = { human: g.human, order: g.order, phase: g.phase };
  ensureSupply(g);
  for (const target of g.regions) {
    const near = new Map<string, typeof g.corps>();
    for (const j of target.nb) for (const c of g.regions[j].units) {
      if (c.dead || c.kind === 'fort' || c.leave !== undefined || c.org < 0.35 || !atWar(g, c.nat, target.ctrl)) continue;
      (near.get(c.nat) ?? near.set(c.nat, []).get(c.nat)!).push(c);
    }
    for (const [nat, cs] of near) {
      if (!hostileUnits(g, target, nat).length) continue;
      const aps = cs.map((c) => c.ap);
      try {
        for (const c of cs) c.ap = c.apMax;
        g.human = nat; g.order = [nat, ...keep.order.filter((x) => x !== nat)]; g.phase = 0;
        const going = limitAttackers(g, cs, target);
        // (the whole force, and half of it: the odds of a player's own picks spread wider than a staff's)
        for (const [w, force] of [['all', going], ['half', going.slice(0, Math.ceil(going.length / 2))]] as const) {
          if (!force.length || (w === 'half' && going.length < 2)) continue;
          const t = landTicket(g, force, target);
          if (!t || !t.reckoning.luck || staffOnly(t) || t.def.forces.length > 7) continue;
          const { seen: _s, ...reckoning } = t.reckoning;
          if (reckoning.odds < 0.45 || reckoning.odds > 8) continue;
          const u = structuredClone({ ...t, reckoning }) as T;
          u.att.human = false; u.def.human = false;
          out.push({ id: `${key}:${target.name}:${nat}:${w}`, set: 'war', tags: tagsOf(u), odds: reckoning.odds, ticket: u, live: {} });
        }
      } finally { cs.forEach((c, i) => { c.ap = aps[i]; }); g.human = keep.human; g.order = keep.order; g.phase = keep.phase; }
    }
  }
  return out;
}

// ---- The fights ---------------------------------------------------------------------------------------------------------

export const BANDS: [number, number][] = [[0.44, 0.8], [0.8, 1.2], [1.2, 1.7], [1.7, 2.5], [2.5, 4], [4, 99]];
const bandOf = (o: number): number => BANDS.findIndex(([a, b]) => o >= a && o < b);

interface Fighter { kind: string }
interface Arm { luck: boolean; sight: boolean; pierce?: boolean; bearers?: boolean; runs?: boolean; long?: boolean; staff?: boolean; atguns?: boolean; stand?: boolean; facing?: boolean; teams?: boolean; gunwise?: boolean; tankwise?: boolean; cracks?: boolean; trueambush?: boolean; patient?: boolean }
function armOf(words: string): Arm {
  const a: Arm = { luck: false, sight: false };
  for (const w of words.split(',')) {
    if (w === 'luck' || w === 'noluck') a.luck = w === 'luck';
    else if (w === 'sight' || w === 'nosight') a.sight = w === 'sight';
    else if (w === 'pierce' || w === 'nopierce') a.pierce = w === 'pierce';
    else if (w === 'bearers' || w === 'nobearers') a.bearers = w === 'bearers';
    else if (w === 'runs' || w === 'noruns') a.runs = w === 'runs';
    else if (w === 'long' || w === 'nolong') a.long = w === 'long';
    else if (w === 'staff' || w === 'nostaff') a.staff = w === 'staff';
    else if (w === 'atguns' || w === 'noatguns') a.atguns = w === 'atguns';
    else if (w === 'gunwise' || w === 'nogunwise') a.gunwise = w === 'gunwise';
    else if (w === 'tankwise' || w === 'notankwise') a.tankwise = w === 'tankwise';
    else if (w === 'cracks' || w === 'nocracks') a.cracks = w === 'cracks';
    else if (w === 'trueambush' || w === 'notrueambush') a.trueambush = w === 'trueambush';
    else if (w === 'patient' || w === 'nopatient') a.patient = w === 'patient';
    // (each works only with the ones before it, as in his game: land-bridge.ts landStartTicket)
    else if (w === 'stand') a.stand = true;
    else if (w === 'facing') a.stand = a.facing = true;
    else if (w === 'teams') a.stand = a.facing = a.teams = true;
    else throw new Error(`no such word: ${w}`);
  }
  return a;
}
/**
 * The 3D field's hedges and gates, which the line of sight reads and only the C++ knows: a build of the land field's
 * stand-alone test that writes them out (HEDGES=<that program>; HEDGE_DIR=<a folder to keep them in>). Without it the
 * sight arm is measured on fields with no hedges, and says so in its lines ("h": 0).
 */
function hedgesFor(live: { header(): Record<string, unknown> }, key: string): { hedges: unknown[]; gates: unknown[] } | null {
  const tool = process.env.HEDGES, dir = process.env.HEDGE_DIR ?? '/tmp/land-luck-hedges';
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

/** Where each place lies on the earth, by the campaign's own map: the 3D game lays hedges by it. */
let earth: Map<string, [number, number]> | null = null;
const latLonFor = (name: string): [number, number] | undefined => (earth ??= new Map(createGame(1, null).regions.map((r) => [r.name, latLonOf(r.x, r.y)]))).get(name);

/** SET="teams.mg.nerve=1.6,teams.mor.punch=0.3": numbers of LAND tried out in this run only. */
for (const w of (process.env.SET ?? '').split(',').filter(Boolean)) {
  const [path, v] = w.split('='), keys = path.split('.'), last = keys.pop()!;
  const o = keys.reduce((a, k) => a[k] as Record<string, unknown>, LAND as unknown as Record<string, unknown>);
  if (typeof o?.[last] !== 'number') throw new Error(`no such number: ${path}`);
  o[last] = Number(v);
}

function open(x: Item, s: number, arm: Arm) {
  const t = arm.teams ? ownTeams(structuredClone(x.ticket)).ticket : structuredClone(x.ticket);
  t.seed = (t.seed + s * 7919) >>> 0;
  t.att.human = false; t.def.human = false;
  const card = cardChance(t.reckoning.odds, t.reckoning.dice);
  // (each seed a battle of its own, so its draw is laid afresh, as the campaign lays it; without the switch, today's ticket)
  if (arm.luck) t.reckoning.spread = realLuckFor(t);
  else { delete t.reckoning.spread; t.reckoning.dice = t.reckoning.luck!; delete t.reckoning.luck; }
  const at = latLonFor(t.place.name);
  const live = liveTicket(t, { ...ROWS, ...x.live, sight: arm.sight, ...(arm.pierce === undefined ? {} : { pierce: arm.pierce }), ...(arm.bearers === undefined ? {} : { bearers: arm.bearers }), ...(arm.atguns === undefined ? {} : { atguns: arm.atguns }), ...(arm.gunwise ? { gunwise: true } : {}), ...(arm.tankwise ? { tankwise: true } : {}), ...(arm.cracks === undefined ? {} : { cracks: arm.cracks }), ...(arm.trueambush === undefined ? {} : { trueambush: arm.trueambush }), ...(arm.patient === undefined ? {} : { patient: arm.patient }), ...(arm.stand ? { stand: true } : {}), ...(arm.facing ? { facing: true } : {}), ...(arm.teams ? { teams: true } : {}), ...(arm.runs === undefined ? {} : { runs: arm.runs }), ...(arm.long === undefined ? {} : { longshot: arm.long }), me: null, ...(at ? { sky: { ...ticketSky(t), latLon: at } } : {}) } as Parameters<typeof liveTicket>[1]);
  const sim = live.sim;
  if (arm.staff !== undefined) sim.pierceStaff = arm.staff;
  let h = 0;
  if (arm.sight) {
    const f = hedgesFor(live as unknown as { header(): Record<string, unknown> }, `${x.id}#${s}`);
    if (f?.hedges.length) { live.hedges(f.hedges as Parameters<typeof live.hedges>[0], f.gates as Parameters<typeof live.hedges>[1]); h = f.hedges.length; }
  }
  (sim as unknown as { drill: unknown }).drill = null;
  return { t, sim, h, card };
}
const r4 = (v: number): number => Math.round(v * 1e4) / 1e4;
/** What every line says of its battle: the ticket, the arm, the card's chance under the record's luck, and the run of luck it is read off. */
const told = (x: Item, s: number, arm: Arm, card: number, h: number, sim: { fortune: number }) => ({ id: x.id, set: x.set, tags: x.tags, odds: x.odds, dice: x.ticket.reckoning.dice, chance: r4(card), luck: arm.luck, sight: arm.sight, ...(arm.pierce !== undefined ? { pierce: arm.pierce } : {}), ...(arm.bearers !== undefined ? { bearers: arm.bearers } : {}), ...(arm.runs !== undefined ? { runs: arm.runs } : {}), ...(arm.long !== undefined ? { long: arm.long } : {}), s, h, f: r4(sim.fortune) });

/**
 * A battle fought on with nobody ever quitting, and each side's state written down every second: from it any pair of
 * break points can be judged afterwards (the fight itself never reads a break point until it is reached, but for a
 * small army's worn blocks falling back while its fresh ones hold). For the fitting only; the table's figures are of
 * battles fought to their own end.
 */
function trace(x: Item, s: number, arm: Arm): Record<string, unknown> {
  const { sim, h, card } = open(x, s, arm);
  const b = sim as unknown as { judge(): void; brokenShare(s: string): number; freshShare(s: string): number; wornShare(s: string): number; lostShares(): Record<'att' | 'def', number>; units: { side: string; state: string; str: number; str0: number; power0: number; kind: string }[]; power: Record<'att' | 'def', number>; t: number; over: unknown; dayEnds: number };
  // (the day the battle itself keeps to: a quarter longer with line of sight on, LAND.los.day)
  const rows: number[][] = [], limit = b.dayEnds;
  let next = 0, done = false;
  // The loser's count at the end: every block still standing falls back, and leaves its stragglers.
  const beaten = (side: 'att' | 'def'): number => b.units.filter((u) => u.side === side).reduce((a, u) => a + u.power0 * (1 - (u.state === 'gone' ? u.str * (side === 'att' ? 0.9 : 0.85) : u.state === 'withdrawn' ? u.str : u.str * 0.95) / u.str0), 0) / b.power[side];
  b.judge = () => {
    if (b.t < next) return;
    next = b.t + 1;
    const L = b.lostShares();
    rows.push([Math.round(b.t), r4(b.wornShare('att')), r4(b.wornShare('def')), r4(b.brokenShare('att')), r4(b.brokenShare('def')), r4(b.freshShare('att')), r4(b.freshShare('def')), r4(L.att), r4(L.def), r4(beaten('att')), r4(beaten('def'))]);
    const last = rows[rows.length - 1];
    if (b.t >= limit * 1.3 || last[3] >= 0.8 || last[4] >= 0.8 || last[1] > 0.55 || last[2] > 0.55) done = true;
  };
  for (let i = 0; i < 400000 && !done && !b.over; i++) sim.step();
  // (the quiet minutes before the first loss are not kept)
  const from = Math.max(0, rows.findIndex((q) => q[1] > 0 || q[2] > 0) - 1);
  return { ...told(x, s, arm, card, h, sim), meet: meetingOf(x.ticket), limit, rows: rows.slice(from) };
}

function fight(x: Item, s: number, arm: Arm): Record<string, unknown> {
  const { t, sim, h, card } = open(x, s, arm);
  // How far off tanks fight tanks: the gaps of their blows at one another, metres, their middle and the first.
  const B = sim as unknown as { blow(u: Fighter, t: Fighter, ...r: unknown[]): unknown; gap(u: Fighter, t: Fighter): number }, blow = B.blow.bind(sim), gaps: number[] = [];
  B.blow = (u, e, ...r) => { if (u.kind === 'arm' && e.kind === 'arm') gaps.push(Math.round(B.gap(u, e))); return blow(u, e, ...r); };
  // (how steady each army looked in the last half minute: the share of its blocks not steady, second by second)
  const shaken: Record<'att' | 'def', number>[] = [], begins = { at: -1 };
  let next = 0;
  for (let i = 0; i < 400000 && !sim.over; i++) {
    if (sim.t >= next) {
      next += 1;
      const at = { att: 0, def: 0 }, all = { att: 0, def: 0 };
      for (const u of sim.units) if (u.state !== 'withdrawn') { all[u.side]++; if (u.state !== 'steady') at[u.side]++; }
      shaken.push({ att: at.att / Math.max(1, all.att), def: at.def / Math.max(1, all.def) });
      if (begins.at < 0 && (sim.comingApart('att') || sim.comingApart('def'))) begins.at = sim.t;
    }
    sim.step();
  }
  const duel = gaps.length ? { duel: [gaps[0], [...gaps].sort((a, b) => a - b)[gaps.length >> 1], gaps.length] } : {};
  const o = sim.over!, S = t.reckoning.spread;
  return { ...told(x, s, arm, card, h, sim), w: o.winner === 'att' ? 1 : 0, how: o.how, sec: o.seconds, R: o.R, ...duel, la: r4(o.lost.att), ld: r4(o.lost.def), since: r4((o.seconds) - (sim.contactAt ?? o.seconds)), crack: begins.at < 0 ? null : r4(o.seconds - begins.at), before: [20, 10, 1].map((q) => { const v = shaken[Math.max(0, shaken.length - q)]; return v ? r4(o.winner === 'att' ? v.def : v.att) : 0; }), ...(S?.real ? { Wa: r4(S.W.att / S.real.mid.att), Wd: r4(S.W.def / S.real.mid.def) } : {}) };
}

// ---- The table ----------------------------------------------------------------------------------------------------------

interface Row { id: string; set: string; tags: string[]; odds: number; chance: number; luck: boolean; sight: boolean; w: number; how: string; la: number; ld: number; Wa?: number; Wd?: number }
const mean = (a: number[]): number => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length);
const sd = (a: number[]): number => { const m = mean(a); return Math.sqrt(mean(a.map((v) => (v - m) ** 2))); };
const pc = (v: number, n = 5): string => (100 * v).toFixed(1).padStart(n);

/** One line of the table. The ± is 1.96 standard errors of the share won, the battles of one ticket taken together (they are not independent). */
function line(name: string, rows: Row[]): string {
  const n = rows.length, p = mean(rows.map((r) => r.w)), c = mean(rows.map((r) => r.chance));
  const by = new Map<string, number>();
  for (const r of rows) by.set(r.id, (by.get(r.id) ?? 0) + r.w - r.chance);
  const off = p - c, m = by.size, k = n / Math.max(1, m), se = m > 1 ? Math.sqrt([...by.values()].reduce((a, v) => a + (v - off * k) ** 2, 0) / (m - 1) / m) / k : 0;
  const lost = rows.filter((r) => !r.w).map((r) => r.la), beat = rows.filter((r) => r.w).map((r) => r.ld);
  return `${name.padEnd(18)}${String(n).padStart(6)}${mean(rows.map((r) => r.odds)).toFixed(2).padStart(7)}${pc(p, 8)}${pc(c, 7)}${(off >= 0 ? '+' : '') + (100 * off).toFixed(1).padStart(4)} ±${(196 * se).toFixed(1).padStart(4)}${pc(rows.filter((r) => r.how === 'time').length / n, 8)}  | ${pc(mean(lost))} (${pc(sd(lost), 4)}) ${pc(mean(beat))} (${pc(sd(beat), 4)}) | ${pc(mean(rows.filter((r) => r.w).map((r) => r.la)))} ${pc(mean(rows.filter((r) => !r.w).map((r) => r.ld)))}`;
}
function table(files: string[]): void {
  const all = files.flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as Row)).filter((r) => bandOf(r.odds) >= 0);
  for (const luck of [false, true]) for (const sight of [false, true]) {
    const rows = all.filter((r) => r.luck === luck && r.sight === sight);
    if (!rows.length) continue;
    console.log(`\n== luck like real battles ${luck ? 'ON' : 'OFF'}, line of sight ${sight ? 'ON' : 'OFF'}: ${rows.length} battles, ${new Set(rows.map((r) => r.id)).size} tickets`);
    console.log('                       n   odds   field   card   apart         time%  | beaten attack (sd), defence (sd) | winning attack, defence');
    BANDS.forEach(([a, b], i) => { const q = rows.filter((r) => bandOf(r.odds) === i); if (q.length) console.log(line(b > 50 ? `${a} up` : `${a} to ${b}`, q)); });
    console.log(line('all', rows));
    const groups: [string, (r: Row) => string][] = [['ground', (r) => r.tags[0]], ['arms', (r) => r.tags[1]], ['works', (r) => (r.tags.includes('dug in') ? 'dug in' : 'in the open')], ['from', (r) => (r.set === 'own' ? 'battles of your own' : 'the wars')]];
    for (const [g, f] of groups) { console.log(` by ${g}`); for (const k of [...new Set(rows.map(f))].sort()) console.log(line(k.slice(0, 17), rows.filter((r) => f(r) === k))); }
    const W = (s: 'Wa' | 'Wd', w: number): number => mean(rows.filter((r) => r.w === w && r[s] !== undefined && ['rout', 'spent'].includes(r.how)).map((r) => r[s]!));
    if (luck) console.log(` a beaten army's own point over its middle, on average (realluck.json bill.fought): attack ${W('Wa', 0).toFixed(2)}, defence ${W('Wd', 1).toFixed(2)}`);
  }
}

// ---- The fit ------------------------------------------------------------------------------------------------------------

interface Trace { id: string; meet: Meeting; tags: string[]; odds: number; dice: [number, number]; chance: number; sight: boolean; limit: number; rows: number[][] }
/** The points an army may draw about a middle, as so many equal shares of the draw. */
const SHARES = Array.from({ length: 24 }, (_, i) => (i + 0.5) / 24);

/** How a traced battle ends over every pair of breaking points at the numbers REALLUCK holds now: the share won, run out of day, and the losses. */
function judged(t: Trace): { p: number; time: number; la: number; ld: number } {
  const mid = middles(t.odds, t.dice, t.meet), end = t.rows.findIndex((r) => r[0] >= t.limit), stop = end < 0 ? t.rows.length : end;
  const at = (s: 'att' | 'def'): number[] => SHARES.map((u) => {
    const W = pointAt(u, mid[s]), [w, r, f] = s === 'att' ? [1, 3, 5] : [2, 4, 6];
    const i = t.rows.findIndex((q) => q[r] >= LAND.breaks || (q[w] >= W && q[f] <= LAND.fought));
    return i < 0 || i >= stop ? Infinity : i;
  });
  const A = at('att'), D = at('def'), n = A.length * D.length;
  let p = 0, time = 0, la = 0, ld = 0;
  for (const a of A) for (const d of D) {
    if (d < a) { p++; ld += t.rows[d][10]; } else { if (a === Infinity) time++; la += a === Infinity ? t.rows[stop - 1][7] : t.rows[a][9]; }
  }
  return { p: p / n, time: time / n, la: la / n, ld: ld / n };
}

/** The bands from the traces at the numbers realluck.json holds: each battle over every draw, so far steadier than as many fights. The ± is over the tickets. */
function check(files: string[]): void {
  const all = files.flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as Trace & { set: string })).filter((t) => bandOf(t.odds) >= 0 && t.rows.length);
  for (const sight of [false, true]) {
    const T = all.filter((t) => t.sight === sight).map((t) => ({ t, j: judged(t) }));
    if (!T.length) continue;
    const row = (name: string, q: typeof T): string => {
      const by = new Map<string, number[]>();
      for (const x of q) (by.get(x.t.id) ?? by.set(x.t.id, []).get(x.t.id)!).push(x.j.p - x.t.chance);
      const d = [...by.values()].map(mean), won = q.reduce((a, x) => a + x.j.p, 0), se = d.length > 1 ? sd(d) / Math.sqrt(d.length - 1) : 0;
      const off = mean(q.map((x) => x.j.p - x.t.chance));
      return `${name.slice(0, 20).padEnd(20)}${String(q.length).padStart(5)}${mean(q.map((x) => x.t.odds)).toFixed(2).padStart(7)}${pc(won / q.length, 8)}${pc(mean(q.map((x) => x.t.chance)), 7)}  ${((off >= 0 ? '+' : '') + (100 * off).toFixed(1)).padStart(5)} ±${(196 * se).toFixed(1).padStart(4)}${pc(mean(q.map((x) => x.j.time)), 8)}  | ${pc(q.reduce((a, x) => a + x.j.la, 0) / Math.max(1e-9, q.length - won))} ${pc(q.reduce((a, x) => a + x.j.ld, 0) / Math.max(1e-9, won))}`;
    };
    console.log(`\n== traced, line of sight ${sight ? 'ON' : 'OFF'}: ${T.length} battles, ${new Set(T.map((x) => x.t.id)).size} tickets\n                        n   odds   field   card   apart         time%  | beaten attack, defence lose`);
    BANDS.forEach(([a, b], i) => { const q = T.filter((x) => bandOf(x.t.odds) === i); if (q.length) console.log(row(b > 50 ? `${a} up` : `${a} to ${b}`, q)); });
    console.log(row('all', T));
    const groups: [string, (t: Trace & { set: string }) => string][] = [['ground', (t) => t.tags[0]], ['arms', (t) => t.tags[1]], ['size', (t) => (t.meet.size <= 1.5 ? 'to 1.5 divisions' : t.meet.size <= 3 ? '1.5 to 3 divisions' : t.meet.size <= 6 ? '3 to 6 divisions' : 'over 6 divisions')], ['numbers', (t) => (t.meet.numbers < 0.8 ? 'fewer attack' : t.meet.numbers > 1.25 ? 'more attack' : 'as many attack')], ['works', (t) => (t.tags.includes('dug in') ? 'dug in' : 'in the open')], ['from', (t) => (t.set === 'own' ? 'battles of your own' : 'the wars')]];
    for (const [g, f] of groups) { console.log(` by ${g}`); for (const k of [...new Set(T.map((x) => f(x.t)))].sort()) console.log(row(k, T.filter((x) => f(x.t) === k))); }
  }
}

/** Each fight against its trace: the points it drew, read off the trace, must give the winner the fight gave. Only a small army held up by its fresh blocks can part them. */
function pair(traces: string, fights: string): void {
  const read = <R,>(f: string): R[] => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as R);
  const T = new Map(read<Trace & { s: number }>(traces).map((t) => [`${t.id}#${t.s}#${t.sight}`, t]));
  let n = 0, same = 0;
  for (const r of read<Row & { s: number; dice: [number, number] }>(fights)) {
    const t = T.get(`${r.id}#${r.s}#${r.sight}`);
    if (!t || r.Wa === undefined || Math.abs(t.odds - r.odds) > 1e-9) continue;
    const mid = middles(r.odds, r.dice, t.meet), stop = t.rows.findIndex((q) => q[0] >= t.limit);
    const at = (w: number, run: number, f: number, W: number): number => { const i = t.rows.findIndex((q) => q[run] >= LAND.breaks || (q[w] >= W && q[f] <= LAND.fought)); return i < 0 || (stop >= 0 && i >= stop) ? Infinity : i; };
    n++;
    if ((at(2, 4, 6, r.Wd! * mid.def) < at(1, 3, 5, r.Wa * mid.att) ? 1 : 0) === r.w) same++;
  }
  console.log(`${same} of ${n} fights ended as their traces say (the numbers in realluck.json must be the ones they were fought on)`);
}

/** Works out level, attack, even, odds, ground and what size, numbers, works and a swamp's tanks add, from traces: the field's share won by band, ground, size, numbers and works on the card's, each sight arm on its own, the beaten armies' losses near what they were. */
function fit(files: string[]): void {
  const traces = files.flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l) as Trace)).filter((t) => bandOf(t.odds) >= 0 && t.rows.length);
  const grounds = ['plains', 'forest', 'hills', 'desert', 'marsh', 'mountain', 'urban'].filter((g) => traces.some((t) => t.tags[0] === g)), M = REALLUCK.middle, X = REALLUCK.exchange;
  const lay = (v: number[]): void => { M.level = Math.exp(v[0]); M.attack = v[1]; X.even = v[2]; X.odds = v[3]; grounds.forEach((g, i) => { X.ground[g] = v[4 + i]; }); const k = 4 + grounds.length; X.size.by = v[k]; X.numbers = v[k + 1]; X.dug = v[k + 2]; X.mired = v[k + 3]; };
  // (what the card has to be right about besides its odds and the ground: armies of one division as of ten, few against many, works and none, and swamps with and without tanks)
  const kinds: [string, (t: Trace) => boolean][] = [['up to 1.5 divisions', (t) => t.meet.size <= 1.5], ['1.5 to 3 divisions', (t) => t.meet.size > 1.5 && t.meet.size <= 3], ['3 to 6 divisions', (t) => t.meet.size > 3 && t.meet.size <= 6], ['over 6 divisions', (t) => t.meet.size > 6],
    ['fewer divisions', (t) => t.meet.numbers < 0.8], ['as many divisions', (t) => t.meet.numbers >= 0.8 && t.meet.numbers <= 1.25], ['more divisions', (t) => t.meet.numbers > 1.25], ['dug in', (t) => t.meet.dug > 0.5], ['in the open', (t) => t.meet.dug <= 0.5], ['swamp, on foot', (t) => t.meet.terrain === 'marsh' && t.meet.tanks < 0.2], ['swamp, with tanks', (t) => t.meet.terrain === 'marsh' && t.meet.tanks >= 0.2]];
  const arms = [false, true].filter((s) => traces.some((t) => t.sight === s));
  const score = (v: number[], say = false): number => {
    if (v[1] < 0.1 || v[1] > 0.9 || v[0] > -0.7 || v[0] < -4) return 1e9;
    lay(v);
    let e = grounds.reduce((a, _g, i) => a + 0.0005 * v[4 + i] ** 2, 0);
    for (const s of arms) {
      const T = traces.filter((t) => t.sight === s), J = T.map(judged);
      const apart = (f: (t: Trace) => boolean): [number, number] => { let n = 0, d = 0; T.forEach((t, i) => { if (f(t)) { n++; d += J[i].p - t.chance; } }); return [n, n ? d / n : 0]; };
      BANDS.forEach((_b, i) => { const [n, d] = apart((t) => bandOf(t.odds) === i); if (n) e += d * d; if (say && n) console.log(`  sight ${s ? 'on ' : 'off'}  ${BANDS[i].join(' to ').padEnd(12)} n ${String(n).padStart(4)}  apart ${pc(d)}`); });
      for (const g of grounds) { const [n, d] = apart((t) => t.tags[0] === g); if (n) e += 0.5 * d * d; if (say && n) console.log(`  sight ${s ? 'on ' : 'off'}  ${g.padEnd(12)} n ${String(n).padStart(4)}  apart ${pc(d)}`); }
      for (const [name, f] of kinds) { const [n, d] = apart(f); if (n) e += 0.5 * (n / (n + 20)) * d * d; if (say && n) console.log(`  sight ${s ? 'on ' : 'off'}  ${name.padEnd(20)} n ${String(n).padStart(4)}  apart ${pc(d)}`); }
      const won = J.reduce((a, j) => a + j.p, 0), LA = J.reduce((a, j) => a + j.la, 0) / (J.length - won), LD = J.reduce((a, j) => a + j.ld, 0) / won, tm = mean(J.map((j) => j.time));
      // (What beaten armies lost before the switch, 17 and 21 in 100; and as few days run out as may be.)
      e += 2 * ((LA - 0.17) ** 2 + (LD - 0.21) ** 2) + 0.3 * tm ** 2;
      if (say) console.log(`  sight ${s ? 'on ' : 'off'}  a beaten attack loses ${pc(LA)}, a beaten defence ${pc(LD)}; the day runs out ${pc(tm)}`);
    }
    return e;
  };
  // (Nelder and Mead's simplex, from the numbers as they stand)
  const x0 = [Math.log(M.level), M.attack, X.even, X.odds, ...grounds.map((g) => X.ground[g] ?? 0), X.size.by, X.numbers, X.dug, X.mired], n = x0.length;
  let S = [x0, ...x0.map((_, i) => x0.map((v, j) => (j === i ? v + 0.15 : v)))].map((x) => ({ e: score(x), x }));
  for (let i = 0; i < Number(process.env.STEPS ?? 160); i++) {
    S.sort((a, b) => a.e - b.e);
    const c = x0.map((_, j) => S.slice(0, n).reduce((a, q) => a + q.x[j], 0) / n), w = S[n];
    const at = (k: number): { e: number; x: number[] } => { const x = c.map((v, j) => v + k * (w.x[j] - v)); return { e: score(x), x }; };
    const r = at(-1);
    if (r.e < S[0].e) { const far = at(-2); S[n] = far.e < r.e ? far : r; } else if (r.e < S[n - 1].e) S[n] = r;
    else { const k = at(0.5); if (k.e < w.e) S[n] = k; else S = S.map((q, m) => { if (!m) return q; const x = q.x.map((v, j) => (v + S[0].x[j]) / 2); return { e: score(x), x }; }); }
  }
  S.sort((a, b) => a.e - b.e);
  score(S[0].x, true);
  const r3 = (v: number): number => Math.round(v * 1000) / 1000;
  console.log(`middle: level ${r3(M.level)}, attack ${r3(M.attack)}\nexchange: even ${r3(X.even)}, odds ${r3(X.odds)}, ground ${JSON.stringify(Object.fromEntries(grounds.map((g) => [g, r3(X.ground[g])])))}, size.by ${r3(X.size.by)}, numbers ${r3(X.numbers)}, dug ${r3(X.dug)}, mired ${r3(X.mired)}`);
}
const [cmd, ...rest] = process.argv.slice(2);
if (cmd === 'tickets' || cmd === 'rare' || cmd === 'small') {
  const items = cmd === 'small' ? smallTickets(Number(rest[1] ?? 10), Number(rest[2] ?? 4)) : cmd === 'rare' ? rareTickets(Number(rest[1] ?? 36), (rest[2] ?? '1,2').split(',').map(Number), Number(rest[3] ?? 3)) : [...ownTickets(), ...warTickets(Number(rest[1] ?? 44), Number(rest[2] ?? 90))];
  writeFileSync(rest[0], JSON.stringify(items));
  const n: Record<string, number> = {};
  for (const x of items) { const k = `${x.set} ${BANDS[bandOf(x.odds)]?.join('-')}`; n[k] = (n[k] ?? 0) + 1; for (const q of x.tags) n[`tag ${q}`] = (n[`tag ${q}`] ?? 0) + 1; }
  console.log(JSON.stringify(n, null, 1));
} else if (cmd === 'fight' || cmd === 'trace') {
  const items = JSON.parse(readFileSync(rest[0], 'utf8')) as Item[], arm = armOf(rest[1]), out = rest[2], seeds = Number(rest[3]), [part, parts] = (rest[4] ?? '1/1').split('/').map(Number);
  const had = new Set(existsSync(out) ? readFileSync(out, 'utf8').split('\n').filter(Boolean).map((l) => { const q = JSON.parse(l); return `${q.id}#${q.s}`; }) : []);
  let i = 0;
  for (let s = 1; s <= seeds; s++) for (const x of items) {
    if (i++ % parts !== part - 1 || had.has(`${x.id}#${s}`)) continue;
    appendFileSync(out, JSON.stringify(cmd === 'fight' ? fight(x, s, arm) : trace(x, s, arm)) + '\n');
  }
} else if (cmd === 'table') table(rest);
else if (cmd === 'fit') fit(rest);
else if (cmd === 'check') check(rest);
else if (cmd === 'pair') pair(rest[0], rest[1]);
