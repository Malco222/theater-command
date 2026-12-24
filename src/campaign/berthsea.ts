// Ships in harbour, the fleets' part (release 2, berths.ts; built switched off on 22 December 2026): a computer's fleet
// waiting at a forward base in a tense peace spends some months at sea, and a raid that missed it is told afterwards.
// It reuses what the far side already has for a month of peace at sea (navy.ts navalUpkeep, the row 'cruise' and
// Fleet.cruised, ruling 234(d)): this file only says which fleets, how likely and where, from what is on the map and the
// war's seed. Everything it calls of other files it calls at run time; it runs nothing as it loads.

import { BERTHS, berthsOn, berthsSay } from './berths';
import { Rng, hashString } from '../core/rng';
import type { AirReport, Align, Fleet, Game, Nation, Region } from './types';
import { allied, atWar, headline } from './game';
import { atSea, fleetName, fleetReach, foeInReach, inPassage, keptByHand, surfaceShips } from './navy';
import { fleetFound } from './carriers';
import { hasAirfield } from './air';
import { oilMonths } from './resources';
import { alertNation } from './traits';
import { keepsWatch } from './watch';
import { ops } from './staff';
import { seaWhere } from './sea-words';

const LEAN: Record<Align, number> = { allies: 1, allies_cobelligerent: 1, leaning_allies: 1, independent: 0, leaning_axis: -1, axis_cobelligerent: -1, axis: -1 };
const cap = (s: string): string => s[0].toUpperCase() + s.slice(1);
const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`${g.seed}:berths:${key.join(':')}`)).next();

/** The seas within so many seas of a harbour's own (0 for its own), by the chart alone. */
function seasNear(g: Game, r: Region, hops: number): Map<number, number> {
  const d = new Map<number, number>(), q: number[] = [];
  for (const z of r.seas) if (!d.has(z)) { d.set(z, 0); q.push(z); }
  for (let i = 0; i < q.length; i++) {
    const at = d.get(q[i])!;
    if (at >= hops) continue;
    for (const j of g.seas[q[i]].adj) if (!d.has(j)) { d.set(j, at + 1); q.push(j); }
  }
  return d;
}

/** True where a power holds ground it has taken: a province it controls that neither it nor a country on its side owns. */
const hasTaken = (g: Game, X: Nation): boolean => g.regions.some((r) => r.ctrl === X.id && r.owner !== X.id && !allied(g, X.id, r.owner));
/** A navy's battleships and carriers. */
const heavy = (g: Game, nat: string): number => g.fleets.reduce((s, f) => s + (f.nat === nat ? f.ships.bb + f.ships.cv : 0), 0);

/**
 * The powers a fleet watches from its base in a tense peace (berths.json 'sea'): at peace with its country and not on
 * its side, leaning the other way, holding ground they have taken, with a battle fleet, and with a harbour within
 * 'near' seas of the fleet's base. All of it on the map; no date is read.
 */
export function berthWatched(g: Game, f: Fleet): Nation[] {
  const N = g.nations[f.nat], S = BERTHS.sea;
  if (!N || f.base < 0) return [];
  const near = seasNear(g, g.regions[f.base], S.near);
  const holds = new Set<string>();
  for (const z of near.keys()) for (const id of g.seas[z].coast) { const r = g.regions[id]; if (r.port) holds.add(r.ctrl); }
  return Object.values(g.nations).filter((X) => X.id !== N.id && X.alive && !X.dormant && holds.has(X.id) && LEAN[X.align] * LEAN[N.align] < 0
    && !atWar(g, N.id, X.id) && !allied(g, N.id, X.id) && heavy(g, X.id) >= S.ships && hasTaken(g, X)).sort((a, b) => (a.id < b.id ? -1 : 1));
}

/** What the rule reads for one fleet this month: the chance it puts to sea, and why it is what it is. Null where the rule does not read for it. */
export function berthChance(g: Game, f: Fleet): { chance: number; watched: Nation[]; oil: boolean; seen: boolean } | null {
  const N = g.nations[f.nat], S = BERTHS.sea;
  // (A player's country is never moved for him, whoever runs his navy.)
  if (!berthsOn(g) || !N || !N.alive || N.dormant || f.nat === g.human || keptByHand(g, f)) return null;
  if (f.base < 0 || inPassage(f) || f.duty === 'raid' || f.tied || !surfaceShips(f) || !(f.ships.cv > 0 || f.ships.bb > 0)) return null;
  // (A fleet its admiral has at sea in a war is his; one back from last month's month at sea lies in harbour as this month opens.)
  if (atSea(f) && f.cruised === undefined) return null;
  // (With an enemy of a war its country is in within its reach, it is its admiral's.)
  if (N.atWar.length && foeInReach(g, f, g.regions[f.base])) return null;
  // (A navy whose own staff still has a war of its own to open is not waiting: it is preparing, and its fleets are its plan's.)
  if (ops(f.nat).some((o) => o.declare?.some((x) => !!g.nations[x]?.alive && !atWar(g, f.nat, x)))) return null;
  const watched = berthWatched(g, f);
  if (!watched.length) return null;
  const near = seasNear(g, g.regions[f.base], S.near);
  const oil = oilMonths(g, f.nat) < S.oilMonths;
  const seen = alertNation(g, f.nat) || keepsWatch(g, f.nat)
    || g.fleets.some((x) => watched.some((W) => W.id === x.nat) && atSea(x) && near.has(x.zone) && fleetFound(g, x, f.nat) !== 'none');
  const chance = Math.min(S.most, (f.ships.cv > 0 ? S.chance.cv : S.chance.bb) * (oil ? S.oil : 1) * (seen ? S.seen : 1));
  return { chance, watched, oil, seen };
}

const outFlag = (f: Fleet): string => `berths:out:${f.id}`, whyFlag = (f: Fleet): string => `berths:why:${f.id}`;

/**
 * A fleet's month at sea in a tense peace (navy.ts navalUpkeep, beside the row 'cruise' and in its place where this
 * reads): null where the rule does not read for the fleet; else the sea it spends this month in, or -1 where it lies
 * in harbour. Why it went is kept in the campaign's flags for the telling: the outpost it ferries aircraft to, or -1
 * for exercises.
 */
export function berthCruise(g: Game, f: Fleet): { z: number } | null {
  const c = berthChance(g, f);
  if (!c) return null;
  if (draw(g, 'sea', f.id, g.turn) >= c.chance) { delete g.flags[outFlag(f)]; delete g.flags[whyFlag(f)]; return { z: -1 }; }
  const S = BERTHS.sea, base = g.regions[f.base], reach = new Set(fleetReach(g, f));
  const foes = new Set(c.watched.map((W) => W.id));
  // Its own waters and the seas next to them, in its reach, off no shore the watched power holds.
  const free = (hops: number): number[] => [...seasNear(g, base, hops).keys()].filter((z) => (z === f.home || reach.has(z)) && !g.seas[z].coast.some((id) => foes.has(g.regions[id].ctrl))).sort((a, b) => a - b);
  const seas = free(S.out);
  // The outposts: its own country's airfields on those seas, on an island or overseas, that are not its base.
  const posts: { r: Region; z: number }[] = [];
  if (f.ships.cv > 0) for (const z of free(S.post)) for (const id of g.seas[z].coast) {
    const r = g.regions[id];
    if (id !== f.base && r.ctrl === f.nat && (r.nb.length === 0 || r.overseas) && hasAirfield(g, id) && !base.nb.includes(id) && !posts.some((p) => p.r.id === id)) posts.push({ r, z });
  }
  let z = seas.includes(f.home) ? f.home : seas[0] ?? f.home, why = -1;
  if (posts.length && draw(g, 'ferry', f.id, g.turn) < S.ferry) {
    const p = posts[Math.floor(draw(g, 'post', f.id, g.turn) * posts.length)];
    z = p.z; why = p.r.id;
  } else if (seas.length) z = seas[Math.floor(draw(g, 'drill', f.id, g.turn) * seas.length)];
  g.flags[outFlag(f)] = g.turn;
  g.flags[whyFlag(f)] = why;
  return { z };
}

/** Why a fleet on its month at sea is out, in words. */
function whyOut(g: Game, f: Fleet): string {
  const W = BERTHS.says.why, where = seaWhere(g.seas[f.zone]?.name ?? 'sea');
  if (g.flags[outFlag(f)] !== f.cruised) return berthsSay(W.plain, { where });
  const post = g.flags[whyFlag(f)] ?? -1;
  return post >= 0 && g.regions[post] ? berthsSay(W.ferry, { place: g.regions[post].name }) : berthsSay(W.drill, { where });
}

/** One raid on a harbour: the fleets based there that were on their month at sea, told to their country and to the raider. */
function tell(g: Game, rep: AirReport): void {
  const gone = g.fleets.filter((x) => x.base === rep.region && atSea(x) && x.cruised !== undefined && x.cruised >= rep.turn - 1
    && atWar(g, rep.attNat, x.nat) && (x.ships.cv > 0 || x.ships.bb > 0));
  if (!gone.length) return;
  const harbour = g.regions[rep.region].name, Y = BERTHS.says;
  for (const x of gone) headline(g, 'info', berthsSay(Y.goneOwn, { Fleet: cap(fleetName(x)), harbour, why: whyOut(g, x) }), x.nat, rep.region);
  // (The raider is told only what its pilots saw: which great ships were not there.)
  const found = (c: 'cv' | 'bb'): boolean => (rep.ships ?? []).some((s) => s.ships[c] > 0);
  const adj = g.nations[gone[0].nat]?.adj ?? '';
  const line = gone.some((x) => x.ships.cv > 0) && !found('cv') ? Y.goneFoeCv : gone.some((x) => x.ships.bb > 0) && !found('bb') ? Y.goneFoeBb : Y.goneFoe;
  headline(g, 'info', berthsSay(line, { harbour, adj }), rep.attNat, rep.region);
}

/** The lines `tell` writes, as patterns: each sentence of berths.json with its names left open. Made when first asked. */
let GONE: RegExp[] | null = null;
function gonePatterns(): RegExp[] {
  GONE ??= [BERTHS.says.goneOwn, BERTHS.says.goneFoeCv, BERTHS.says.goneFoeBb, BERTHS.says.goneFoe]
    .map((t) => new RegExp(`^${t.replace(/[.*+?^$()|[\]\\]/g, '\\$&').replace(/\{\w+\}/g, '.+')}$`));
  return GONE;
}

/**
 * A country's lines of news, among a month's headlines, that a fleet based in a raided harbour was at sea (`tell`): its
 * own fleet's, or what its pilots did not find there. For the month card, which says them under the raid's own story:
 * as lines of small news they were lost among a dozen others the month of a great raid (the Mac's pictures of
 * 24 December 2026: "Six battleships ... are sunk at anchor" stood alone, the carriers' line nowhere).
 */
export function berthsNews<T extends { kind: string; text: string; nat?: string; region?: number }>(hs: T[], nat: string, region: number): T[] {
  return hs.filter((h) => h.kind === 'info' && h.nat === nat && h.region === region && gonePatterns().some((re) => re.test(h.text)));
}

/**
 * The raids on harbours flown since this was last asked (navy.ts navalUpkeep, as each country's month opens): where a
 * fleet based there was on its month at sea, its country and the raider are told once. It keeps the last report read
 * in the campaign's flags. Nothing with the switch off.
 */
export function berthsTold(g: Game): void {
  if (!berthsOn(g)) return;
  const seen = g.flags['berths:seen'] ?? 0;
  let top = seen;
  const fresh: AirReport[] = [];
  for (let i = g.airReports.length - 1; i >= 0; i--) {
    const rep = g.airReports[i];
    if (rep.id <= seen || rep.turn < g.turn - 1) break;
    top = Math.max(top, rep.id);
    if (rep.mission === 'harbour' && rep.region >= 0 && g.regions[rep.region]) fresh.push(rep);
  }
  for (const rep of fresh.reverse()) tell(g, rep);
  if (top !== seen) g.flags['berths:seen'] = top;
}
