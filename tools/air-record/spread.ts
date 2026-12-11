// How widely the same air battle's result spreads from one day to the next (Brian, 11 December 2026: "I don't want every
// air battle to be the same"; the rules helper's item 21). The same raid, the same forces, flown by the computer on both
// sides on many seeds: the Bremen-like day raid of the 3D game's stock film (tools/air-record/record.ts raidTicketOf: the
// browser campaign's British day raid on Bremen, flown as the Eighth's B-17s and P-51Bs of the month against the
// defence's Fw 190s), once with every fighter group that can go with it and once with the bombers alone. Prints the
// spread of bombers lost, escorts lost, defenders lost and bombers over the target (bombs on target), and, with the day
// rules on, what the day drew.
//
//   npx esbuild tools/air-record/spread.ts --bundle --platform=node --format=esm --outfile=dist/air-spread.mjs --log-level=warning
//   node dist/air-spread.mjs [seeds=200] [rules=]       (rules: a comma list for airRules, e.g. units,day,aces)

import { createGame, setWar } from '../../src/campaign/game';
import { planRaid, raidTargets } from '../../src/campaign/airwar';
import { seatsOf } from '../../src/campaign/bombers';
import { startOpen } from '../../src/campaign/staff';
import type { Game } from '../../src/campaign/types';
import { AirSim } from '../../src/battle/air/sim';
import { airTicket } from '../../src/battle/air/ticket';
import { airRules } from '../../src/battle/air/rules';
import { cloudOf } from '../../src/battle/air/sky';
import { fighterGuns, bomberGuns } from '../../src/battle/air/guns';
import type { AirPlace } from '../../src/battle/air/types';
import type { FieldTicket } from '../../src/battle/core/types';

export type Ticket = FieldTicket<AirPlace>;

/** The stand-in day raid on Bremen as the stock film flies it: escorted (every fighter that can go) or the bombers alone. */
export function bremen(escorted: boolean, defence = 1, prep?: (g: Game) => void): { g: Game; t: Ticket; at: { x: number; y: number } } {
  const g = startOpen(createGame(7, 'UK'));
  setWar(g, 'UK', 'GER');
  // (The game as a test wants it before the card is made: records for aces, bombers' missions for veteran crews.)
  prep?.(g);
  // (A lighter defence, for a raid the cap on a box's losses does not bound: the defender's fighters cut before the card is made.)
  if (defence !== 1) for (const f of g.airFleets) if (f.nat === 'GER') f.ftr = Math.round(f.ftr * defence);
  g.flags.airBattles = 1;
  const at = raidTargets(g, 'bomb', 'UK').find((x) => planRaid(g, 'bomb', x.id, undefined, 'UK').place === 'Bremen')!;
  const day = planRaid(g, 'bomb', at.id, undefined, 'UK');
  const ids = escorted ? [...day.picked, ...day.seats.filter((x) => !x.why && !x.picked && x.kind === 'ftr').map((x) => x.id)] : day.picked.filter((id) => (g.airFleets.find((f) => f.id === id)?.bmr ?? 0) > 0);
  const t = airTicket(g, 'bomb', at.id, ids, 'UK').ticket!;
  const when = { year: 1943, month: 11 };
  const names = { bmr: ['303rd Bomb Group', '91st Bomb Group', '384th Bomb Group'], ftr: ['354th Fighter Group', '357th Fighter Group'], def: ['Jagdgeschwader 1', 'Jagdgeschwader 11'] };
  let b = 0, f = 0, d = 0;
  t.att = { ...t.att, nat: 'USA', adj: 'American' };
  for (const x of t.att.forces) { x.nat = 'USA'; x.name = x.kind === 'bmr' ? names.bmr[b++ % 3] : names.ftr[f++ % 2]; }
  t.def = { ...t.def, nat: 'GER', adj: 'German' };
  for (const x of t.def.forces) { x.nat = 'GER'; x.name = names.def[d++ % 2]; }
  const P = t.place;
  P.nat = 'USA';
  P.when = when;
  P.models = { USA: { ftr: 'Mustang', bmr: 'B17' }, GER: { ftr: 'Fw190', bmr: 'He111' } };
  P.guns = Object.fromEntries(Object.entries(P.models).map(([n, k]) => [n, { ftr: fighterGuns(k.ftr, n, when), bmr: bomberGuns(k.bmr, n, when) }]));
  const bombers: NonNullable<AirPlace['bombers']> = {};
  for (const x of t.att.forces) {
    const fl = x.kind === 'bmr' ? g.airFleets.find((a) => a.id === x.corps) : undefined;
    const seats = fl ? seatsOf(g, { ...fl, nat: 'USA', bombers: undefined, ship: undefined, ashore: undefined }, x.men, t.seed) : null;
    if (seats) bombers[x.corps] = seats;
  }
  if (Object.keys(bombers).length) P.bombers = bombers; else delete P.bombers;
  return { g, t, at: { x: g.regions[at.id].x, y: g.regions[at.id].y } };
}

export interface Flown { won: boolean; seed: number; bmrLost: number; escLost: number; defLost: number; dropped: number; aimed: number; flew: { bmr: number; esc: number; def: number }; day?: { aim: number; told: string[] }; cover: number }

/**
 * One battle, the computer on both sides, to its end. Each seed is its own day, as each battle's seed is in the game:
 * given the target's map point, its sky is drawn from that seed as airTicket draws it (sky.ts cloudOf).
 */
export function flyOnce(t: Ticket, seed: number, show = false, at?: { x: number; y: number }): Flown {
  const place = at && t.place.when ? { ...t.place, cloud: cloudOf(at.x, at.y, t.place.when, seed) } : t.place;
  const s = new AirSim({ ...t, seed, place }, { show });
  s.ai.att = true; s.ai.def = true;
  let guard = 0;
  while (!s.over && guard++ < 200_000) s.step();
  const o = s.outcome();
  const sum = (side: 'att' | 'def', k: 'lostFtr' | 'lostBmr' | 'flewFtr' | 'flewBmr') => o.groups.filter((x) => x.side === side).reduce((a, x) => a + x[k], 0);
  return {
    won: s.over ? s.over.winner === 'att' : false, seed, bmrLost: sum('att', 'lostBmr'), escLost: sum('att', 'lostFtr'), defLost: sum('def', 'lostFtr'), dropped: o.dropped,
    // The bombs on target: the bombers that dropped, each at the day's aim (1 with the day rules off).
    aimed: Math.round(o.dropped * (o.day?.aim ?? 1) * 10) / 10,
    flew: { bmr: sum('att', 'flewBmr'), esc: sum('att', 'flewFtr'), def: sum('def', 'flewFtr') },
    cover: place.cloud?.cover ?? -1,
    ...(o.day ? { day: o.day } : {}),
  };
}

const q = (xs: number[], p: number): number => { const s = [...xs].sort((a, b) => a - b); const i = (s.length - 1) * p; const lo = Math.floor(i), hi = Math.ceil(i); return s[lo] + (s[hi] - s[lo]) * (i - lo); };
const mean = (xs: number[]): number => xs.reduce((a, b) => a + b, 0) / Math.max(1, xs.length);
const sd = (xs: number[]): number => { const m = mean(xs); return Math.sqrt(mean(xs.map((x) => (x - m) ** 2))); };
export const spreadOf = (xs: number[]): string => `mean ${mean(xs).toFixed(1)} sd ${sd(xs).toFixed(1)} | min ${Math.min(...xs)} p10 ${q(xs, 0.1).toFixed(0)} p50 ${q(xs, 0.5).toFixed(0)} p90 ${q(xs, 0.9).toFixed(0)} max ${Math.max(...xs)}`;

if (!process.env.VITEST) {
  const n = Number(process.argv[2] ?? 200);
  const rules = (process.argv[3] ?? '').split(',').map((x) => x.trim()).filter(Boolean);
  airRules(Object.fromEntries(rules.map((k) => [k, true])));
  const defence = Number(process.argv[4] ?? 1);
  const both: Flown[][] = [];
  for (const escorted of [true, false]) {
    const { t, at } = bremen(escorted, defence);
    const runs: Flown[] = [];
    for (let k = 0; k < n; k++) runs.push(flyOnce(t, (t.seed + k * 7919) >>> 0, false, at));
    const f = runs[0].flew;
    console.log(`\n${escorted ? 'ESCORTED' : 'UNESCORTED'} Bremen raid, rules [${rules.join(',')}], ${n} seeds: ${f.bmr} bombers, ${f.esc} escorts, ${f.def} defenders; card: bombers lost ${t.place.forecast.bmr.toFixed(1)}, escorts ${t.place.forecast.ftr.toFixed(1)}, defenders ${t.place.forecast.foe.toFixed(1)}`);
    console.log(`  bombers lost   ${spreadOf(runs.map((r) => r.bmrLost))}`);
    if (f.esc) console.log(`  escorts lost   ${spreadOf(runs.map((r) => r.escLost))}`);
    console.log(`  defenders lost ${spreadOf(runs.map((r) => r.defLost))}`);
    console.log(`  bombers over the target (dropped) ${spreadOf(runs.map((r) => r.dropped))}`);
    console.log(`  bombs on target (dropped x the day's aim) ${spreadOf(runs.map((r) => r.aimed))}`);
    // Who came off better: the defence's losses over the raid's (bombers and escorts), each day.
    const ratio = runs.map((r) => (r.defLost + 1) / (r.bmrLost + r.escLost + 1));
    console.log(`  defenders lost / raiders lost ${spreadOf(ratio.map((x) => Math.round(x * 100)))} (x100)`);
    console.log(`  days the bombers lost under half the card: ${runs.filter((r) => r.bmrLost < t.place.forecast.bmr / 2).length}; over half again: ${runs.filter((r) => r.bmrLost > t.place.forecast.bmr * 1.5).length}`);
    console.log(`  the raid won (the battle's own verdict): ${runs.filter((r) => r.won).length} of ${n}`);
    if (process.env.SPREAD_JSON) console.log(JSON.stringify(runs));
    both.push(runs);
  }
  // The same days (seeds, so the same cloud), escorted and not: how often the escort saved bombers.
  const [e, u] = both;
  console.log(`\nSame day, escorted against unescorted: the escorted raid lost fewer bombers on ${e.filter((r, k) => r.bmrLost < u[k].bmrLost).length} of ${n}, as many on ${e.filter((r, k) => r.bmrLost === u[k].bmrLost).length}, more on ${e.filter((r, k) => r.bmrLost > u[k].bmrLost).length}; it won on ${e.filter((r) => r.won).length}, the unescorted on ${u.filter((r) => r.won).length}`);
}
