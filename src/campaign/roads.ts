// Japan's war plans (release 2; Brian, 16 December 2026: "make sure japan attacks east and west and it changes game to
// game. i don't want it to become repetitive", "i want countries to be oppertunistic. if they see your bogged down in
// one thearter they might try and take advantage of it else where", "really work well and try and support your allies").
//
// Until now the computer's Japan had one great choice, the strike south on America, Britain and the Dutch together
// (far-pacific-war.json, 'south'), and one cause for it, the oil freeze (readiness.ts): in eight wars nobody played it
// fell in the same three months on the same three enemies and took the same places in the same order. Where this rule
// reads, Japan's staff has several ROADS and weighs them every month from what stands on the map. Everything is in
// data/campaign/roads.json; what the rule keeps is in the campaign's flags, so a save has no new field. Behind its own
// switch (the flag 'roads'), on the whole-world map, at the stops of the history dial that keep no book, and only for
// a Japan the computer runs. With the switch off, at stops 1 and 2, or for a player's Japan, nothing here is read or
// written and every war is what it was.
//
//   THE ROADS. Each is a first blow on some of history's three enemies:
//     all     south and east together: America, Britain and the Dutch at once (history's);
//     south   Britain and the Dutch, for Malaya and the oil of the Indies; America left to its patience (roused.ts);
//     east    America first: its fleet at Pearl Harbor, Wake, Guam, the Philippines; Britain later;
//     west    Britain and the Dutch, and the weight to the mainland: the army held for the Philippines goes to Burma
//             for India, and the staff presses its fronts on the mainland harder; the Pacific on the defensive.
//     (The Dutch are at war the day Britain is while they stand with the Allies, and the Indies of a fallen
//     Netherlands are in British keeping: a blow on Britain is a blow on the Indies. pacific.ts.)
//   THE PICK. Each road has a weight: its base, plus what the staff reads on the map ('reads': its oil running down
//     after a freeze, Britain and America tied down elsewhere, the Indies orphaned, China near breaking, America's
//     patience, Germany or Italy at war with the country the blow would draw away, and what a blow on an America
//     still at peace with them would cost those friends), times the staff's character, times a LEAN drawn once a war
//     from the war's seed. So two wars differ on the same map, and the same seed gives the same war. No dates.
//   READY. A road is ready when the forces the strike south names for the road's own enemies stand on their quays,
//     its striking fleet is fit and in reach if it flies a strike, and the test of strength passes at the road's own
//     beaches: readiness.ts's test, cut to the road's enemies as staff.ts asGoes cuts the plan. Nothing here raises a
//     force. So the floor is the map's: no road is ready before its landing forces stand on the map.
//   GO. The staff favours the road of greatest weight; ready, it strikes on a monthly draw whose chance grows with
//     its oil running down, with what the map adds to the road, with its nerve, and with every month it has waited
//     ready. The freeze is no longer the only cause: an opening can take Japan to war with its oil still flowing, and
//     the freeze adds urgency. Pressed for oil it no longer waits for the odds and takes a ready road that brings oil.
//   THE BLOW is the strike south itself, gone that month against the road's enemies alone: the flag it waits on is
//     raised here (pacific.json 'ready'.'flag') and staff.ts asGoes cuts its strikes and landings to their ground. Its
//     fronts (planfronts.ts) stand for the whole plan: those of an enemy still at peace wait, their rows the plan's
//     reserve, and their landings are owed from the day that war comes, by whatever road.
//   THE SECOND BLOW. A road that left an enemy out may strike it later ('second'), when its forces stand ready: when
//     oil forces it, when America is coming in anyway, or when the two stand in one alliance and the other would
//     declare next month (pacific.ts, tie 2). Declared here, as the staff's month opens.
//   THE NEWS. The month Japan strikes, the declaration of war carries the road in plain words and the reason that
//     weighed most, for every player to read.
//
// `busyElsewhere` is the one reading of "tied down elsewhere": a small pure function, to be replaced by the
// computer-opponent thread's general reading with a one-line change (the call in `roadTerms`).

import data from '../../data/campaign/roads.json';
import type { Game } from './types';
import { allied, atWar, bloc, collapseScore, declareWar, headline } from './game';
import { leash, stopOf } from './history';
import { PACIFIC, freezeAt, readyRules, type ReadyRules } from './pacific';
import { oilMonths } from './resources';
import { rousedAt, rousedOn } from './roused';
import { shoreOf } from './world';
import { fleetsOf, orderedTo, shipCount } from './navy';
import { plannedStrike } from './carriers';
import { asGoes, characterOf, launch, monthly, ops, roadHooks, type Op } from './staff';
import { planHook, sailedKey, type FollowOn, type PlanFront } from './planfronts';
import { armyOnQuays, gatherFleet, weighed, type Readiness } from './readiness';
import { staffEye } from './staffknows';
import { tiedRead } from './opening';

/** What a road reads on the map, each from 0 to 1 (`roadTerms`). */
export interface Terms { oil: number; britainBusy: number; americaBusy: number; orphan: number; china: number; patience: number; axisBritain: number; axisAmerica: number; drag: number }
type Term = keyof Terms;
const TERMS: Term[] = ['oil', 'britainBusy', 'americaBusy', 'orphan', 'china', 'patience', 'axisBritain', 'axisAmerica', 'drag'];

/** A later blow on the enemies a road left out. */
interface Second { declare: string[]; oil?: number; patience?: number; bound?: boolean; chance: number; gather?: number }
/** What a road changes in the strike south's fronts. */
interface FrontChanges { skip?: string[]; place?: Record<string, string>; then?: Record<string, FollowOn[]>; drop?: Record<string, string[]> }
export interface Road {
  id: string; name: string;
  /** Whom the first blow falls on, and whether the road brings oil. */
  declare: string[]; oil: boolean;
  base: number; character: Record<string, number>; reads: Partial<Record<Term, number>>;
  second?: Second; fronts?: FrontChanges;
  /** Shores of the strike south this road's plan never lands on, at war with their holder or not (the road west passes the Philippines by). */
  off?: string[];
  /** The road west: how much harder the staff presses its fronts while this road is its plan. */
  press?: { attackAt: number; minOdds: number };
}
interface Rules {
  stops: number[]; america: string; britain: string;
  lean: { low: number; high: number }; apart: number;
  terms: { oil: { long: number; short: number }; orphans: string[]; china: { full: number }; patience: { unread: number } };
  busy: { war: number; fought: number; home: number; away: number; months: number };
  go: { base: number; oil: number; open: number; wait: number; nerve: Record<string, number>; pressed: number; pressedChance: number; raid: number };
  roads: Road[];
  says: { on: string; off: string; nowhere: string; why: Partial<Record<Term, string>>; second: Record<string, string>; met: Record<string, string> } & Record<string, unknown>;
}
export const ROADS = data as unknown as Rules;

const ROAD = 'roads:road', AT = 'roads:at', WHY = 'roads:why', READY = 'roads:ready', SECOND = 'roads:second', TOLD = 'roads:told', RAID = 'roads:raid';
const clamp = (x: number, a = 0, b = 1): number => Math.max(a, Math.min(b, x));

/** The switch as set (the options row). */
export const roadsSet = (g: Game): boolean => g.flags.roads === 1;
/** Switches Japan's war plans on or off in a campaign under way. A road already taken is kept. */
export function setRoads(g: Game, on: boolean): boolean {
  if (on) g.flags.roads = 1;
  else delete g.flags.roads;
  return roadsSet(g);
}
/** True where the rule reads: the switch on, the Pacific's ties read (the whole world, the grand campaign before its last act), at a stop that keeps no book. */
export const roadsOn = (g: Game): boolean => g.flags.roads === 1 && readyRules(g) !== null && ROADS.stops.includes(stopOf(g));
/** True for the staff the rule reads for: the computer's Japan, alive. */
const reads = (g: Game, nat: string): boolean => roadsOn(g) && nat === PACIFIC!.power && nat !== g.human && !!g.nations[nat]?.alive;

/**
 * The road this war's Japan has taken, or null: kept from the month it struck, and read from then on whatever
 * becomes of the switch (the plan's fronts are numbered by it), while the Pacific's ties read and no player sits there.
 */
export function roadTaken(g: Game): Road | null {
  const k = g.flags[ROAD];
  return k !== undefined && readyRules(g) !== null && PACIFIC!.power !== g.human ? ROADS.roads[k - 1] ?? null : null;
}
/** The month the road was taken, and the month of its second blow (0: none). */
export const roadAt = (g: Game): number => (roadTaken(g) ? g.flags[AT] ?? 0 : 0);
export const secondAt = (g: Game): number => (roadTaken(g) ? g.flags[SECOND] ?? 0 : 0);

// ---- Tied down elsewhere -------------------------------------------------------------------------------------

/**
 * How tied down `target` is away from `watcher`, from 0 (free to turn on the watcher with everything) to 1 (fighting
 * for its life elsewhere, with little on the watcher's side of the world). Four things a staff can see, weighed by
 * roads.json 'busy': it is at war with somebody other than the watcher; it has fought one of them on land of late;
 * one of them holds ground of its home country; and the share of its field army and of its warships that stands off
 * the watcher's side of the world (the old chart, the Americas, the far side: world.ts shoreOf). It changes nothing.
 * Where 'The enemy under your fog' reads for the watcher, the fourth is not read off the true map: it is how much of
 * the target's army the watcher's side sees and reckons to be taken up elsewhere (opening.ts tiedRead), and where its
 * ships lie is not counted, since no staff knows that of a navy it has not found.
 * (One small function on purpose: the computer-opponent thread's general reading takes its place.)
 */
export function busyElsewhere(g: Game, watcher: string, target: string): number {
  const B = ROADS.busy, T = g.nations[target], W = g.nations[watcher];
  if (!T?.alive || T.dormant || !W || W.capital < 0) return 0;
  const foes = T.atWar.filter((e) => e !== watcher && !!g.nations[e]?.alive);
  const war = foes.length ? 1 : 0;
  const fought = foes.some((e) => Math.max(T.lastFight[e] ?? -99, g.nations[e].lastFight[target] ?? -99) >= g.turn - B.months) ? 1 : 0;
  const homeSide = T.capital >= 0 ? shoreOf(T.capital) : -1;
  const home = g.regions.some((r) => r.owner === target && shoreOf(r) === homeSide && foes.includes(r.ctrl)) ? 1 : 0;
  // (The enemy under your fog, staffknows.ts: where another country's corps and ships stand is not the watcher's to
  // read off the map. It reads how much of that army is taken up elsewhere as its side sees and reckons it:
  // opening.ts tiedRead. The three above are public: declared wars, battles in the news, who holds what ground.)
  if (staffEye(g, watcher, characterOf(g, watcher))) return clamp(B.war * war + B.fought * fought + B.home * home + B.away * tiedRead(g, watcher, target).tied);
  const side = shoreOf(W.capital);
  let army = 0, near = 0, ships = 0, shipsNear = 0;
  for (const c of g.corps) {
    if (c.nat !== target || c.dead || c.kind === 'fort') continue;
    const w = c.divs * c.str;
    army += w;
    if (shoreOf(c.reg) === side) near += w;
  }
  for (const f of g.fleets) {
    if (f.nat !== target) continue;
    const n = shipCount(f.ships);
    ships += n;
    if (shoreOf(f.base) === side) shipsNear += n;
  }
  const off = (all: number, here: number): number | null => (all > 0 ? 1 - here / all : null);
  const parts = [off(army, near), off(ships, shipsNear)].filter((x): x is number => x !== null);
  const away = parts.length ? parts.reduce((a, b) => a + b, 0) / parts.length : 0;
  return clamp(B.war * war + B.fought * fought + B.home * home + B.away * away);
}

// ---- What the staff reads ------------------------------------------------------------------------------------

/** Japan's friends: the living members of the bloc it leans to, itself left out. */
const friends = (g: Game, nat: string): string[] => Object.values(g.nations).filter((n) => n.id !== nat && n.alive && !n.dormant && bloc(n) === PACIFIC!.bloc).map((n) => n.id);

/** How much of America's patience is used up, 0 to 1: 1 once it stands in an alliance, and 'unread' where its patience is not read. */
function patience(g: Game): number {
  const U = g.nations[ROADS.america];
  if (!U?.alive || U.dormant) return 0;
  if (bloc(U) !== null) return 1;
  return rousedOn(g) ? clamp(rousedAt(g) / 100) : ROADS.terms.patience.unread;
}

/** What the staff reads on the map this month, each from 0 to 1. It changes nothing. */
export function roadTerms(g: Game, nat: string): Terms {
  const X = ROADS.terms, A = ROADS.america, B = ROADS.britain;
  const months = freezeAt(g) > 0 ? oilMonths(g, nat) : Infinity;
  const oil = Number.isFinite(months) ? clamp((X.oil.long - months) / (X.oil.long - X.oil.short)) : 0;
  const C = g.nations[PACIFIC!.china];
  const china = C?.alive && C.resilience > 0 ? clamp(collapseScore(g, C.id) / C.resilience / X.china.full) : 0;
  const pals = friends(g, nat);
  const fights = (id: string): boolean => !!g.nations[id]?.alive && pals.some((p) => atWar(g, p, id));
  const used = patience(g);
  return {
    oil,
    // (The one reading of "tied down elsewhere": swap the two calls for the computer-opponent thread's.)
    britainBusy: busyElsewhere(g, nat, B),
    americaBusy: busyElsewhere(g, nat, A),
    orphan: X.orphans.some((id) => { const n = g.nations[id]; return !!n && !n.alive && !!n.fellOn; }) ? 1 : 0,
    china,
    patience: used,
    axisBritain: fights(B) ? 1 : 0,
    axisAmerica: fights(A) ? 1 : 0,
    drag: g.nations[A]?.alive && pals.length && !fights(A) ? 1 - used : 0,
  };
}

/** Of the countries named, those a blow could still fall on: living, not on Japan's side, not yet at war with it. */
const openTo = (g: Game, nat: string, ids: string[]): string[] => ids.filter((id) => { const n = g.nations[id]; return !!n?.alive && !n.dormant && !allied(g, nat, id) && !atWar(g, nat, id); });

/** True while America and Britain stand in one alliance: a blow on one brings the other to war a month later (pacific.ts, tie 2). */
function pairBound(g: Game): boolean {
  const a = g.nations[ROADS.america], b = g.nations[ROADS.britain];
  if (!a?.alive || !b?.alive || a.dormant || b.dormant) return false;
  const side = bloc(a);
  return side !== null && side !== 'league' && bloc(b) === side;
}

/** The road's lean in this war: drawn once from the war's seed. */
export const leanOf = (g: Game, nat: string, road: Road): number => ROADS.lean.low + (ROADS.lean.high - ROADS.lean.low) * monthly(g, nat, 'road', 'lean', road.id);

/** A road's weight this month, what the map adds to it (0 to 1), and the reading that adds most. */
export function roadWeight(g: Game, nat: string, road: Road, T: Terms, foes: string[]): { want: number; open: number; top: Term | null } {
  let add = 0, top: Term | null = null, most = 0;
  for (const k of TERMS) {
    const v = (road.reads[k] ?? 0) * T[k];
    add += v;
    if (v > most) { most = v; top = k; }
  }
  let want = Math.max(0, road.base + add) * leanOf(g, nat, road) * (road.character[characterOf(g, nat)] ?? 1);
  // (A road that leaves one of the two out while they stand in one alliance: the other declares next month.)
  const pair = [ROADS.america, ROADS.britain];
  if (pairBound(g) && pair.some((id) => foes.includes(id)) && pair.some((id) => !foes.includes(id) && !atWar(g, nat, id))) want *= ROADS.apart;
  return { want, open: clamp(add), top };
}

/** The strike south as it would go against `foes` alone: its strikes and landings cut to ground they hold or Japan already fights for (as staff.ts asGoes cuts it). */
function cut(g: Game, nat: string, op: Op, foes: string[], owedOnly = false, off: string[] = []): Op {
  const foe = (nm: string): boolean => { const r = g.byName[nm]; return !!r && !off.includes(nm) && (foes.includes(r.ctrl) || (!owedOnly && atWar(g, nat, r.ctrl))); };
  const strikes = op.strikes?.filter((s) => foe(s.harbour));
  const landings = op.landings?.filter((L) => L.to.some(foe) && (!owedOnly || g.corps.some((c) => c.nat === nat && c.name === L.corps && !c.dead && g.flags[sailedKey(c)] === undefined)));
  return { ...op, declare: foes, strikes: strikes?.length ? strikes : undefined, landings: landings?.length ? landings : undefined };
}

/** One road as the staff weighs it this month. */
export interface Weighed { road: Road; k: number; foes: string[]; as: Op; want: number; open: number; top: Term | null; test: Omit<Readiness, 'month' | 'first'> }

/** For the measuring harness and the tests: told what the staff read each month it weighed its roads, and what it did. Nothing in the game listens. */
export const roadsWatch: { tell: ((e: { nat: string; turn: number; terms: Terms; pressed: boolean; roads: { id: string; want: number; open: number; ready: boolean; forces: number; asked: number; fleet: boolean }[]; favoured: string | null; pick: string | null; chance: number; struck: boolean; second?: string[] }) => void) | null } = { tell: null };

/** The great choice the roads are roads of, where its month is the staff's own to choose. */
function choice(g: Game, nat: string): { R: ReadyRules; op: Op } | null {
  const R = readyRules(g);
  const op = R ? ops(nat).find((o) => o.id === R.choice) : undefined;
  return R && op && leash(g, nat, op.id).kind === 'free' ? { R, op } : null;
}

/** Every road still open to the staff, weighed: the test for each is readiness.ts's own, cut to the road's enemies. It changes nothing. */
export function roadsWeighed(g: Game, nat: string): { terms: Terms; pressed: boolean; roads: Weighed[] } | null {
  const X = reads(g, nat) ? choice(g, nat) : null;
  if (!X) return null;
  const terms = roadTerms(g, nat), pressed = terms.oil >= ROADS.go.pressed;
  const pair = [ROADS.america, ROADS.britain];
  const roads: Weighed[] = [];
  ROADS.roads.forEach((road, k) => {
    const foes = openTo(g, nat, road.declare);
    // (A road with neither of the two great enemies left to strike is no road.)
    if (!foes.some((id) => pair.includes(id))) return;
    const as = cut(g, nat, X.op, foes, false, road.off);
    roads.push({ road, k, foes, as, ...roadWeight(g, nat, road, terms, foes), test: weighed(g, nat, X.R, as, pressed) });
  });
  return { terms, pressed, roads };
}

/** The striking fleet home from its anchorage, where the road taken flies no strike. */
function fleetHome(g: Game, nat: string, R: ReadyRules, op: Op): void {
  const s = (op.strikes ?? []).find((x) => x.fleet === R.gather.fleet);
  const f = fleetsOf(g, nat).find((x) => x.name === R.gather.fleet);
  if (s?.home && f && g.regions[f.base]?.name === R.gather.base) orderedTo(g, f, s.home, undefined, true);
}

/**
 * The staff's month (ai.ts, before its great choices are read, in the place of readiness.ts's own month): the
 * gathering, the weighing, and the draw; and once a road is taken, its second blow. True where the rule read the
 * month (readiness.ts then reads nothing), false where it does not read.
 */
export function roadsMonth(g: Game, nat: string): boolean {
  if (!reads(g, nat)) return false;
  const X = choice(g, nat);
  if (!X) return false;
  const { R, op } = X;
  const done = g.flags[`st:done:${nat}:${op.id}`];
  if (done !== undefined || g.flags[R.flag] !== undefined) {
    // (A strike that fell before the switch was put on took no road: it stays the war it is.)
    if ((done ?? 0) > 0 && roadTaken(g)) { secondMonth(g, nat, R, op); raidOwed(g, nat, R, op); }
    return true;
  }
  const W = roadsWeighed(g, nat);
  if (!W || !W.roads.length) return true;
  const G = ROADS.go, { terms, pressed, roads } = W;
  // The gathering: by cause, as readiness.ts gathers. While a road that flies the strike has its army on its quays,
  // the striking fleet lies at the anchorage the strike is flown from.
  if (roads.some((x) => (x.as.strikes ?? []).some((s) => s.fleet === R.gather.fleet) && armyOnQuays(g, nat, x.as))) gatherFleet(g, nat, R);
  const best = (list: Weighed[]): Weighed | null => list.reduce<Weighed | null>((a, b) => (a && a.want >= b.want ? a : b), null);
  const favoured = best(roads.filter((x) => x.want > 0));
  if (roads.some((x) => x.test.ready) && g.flags[READY] === undefined) g.flags[READY] = g.turn;
  // (Pressed for oil, a staff whose favourite is not ready takes the best ready road that brings oil.)
  const pick = favoured?.test.ready ? favoured : pressed ? best(roads.filter((x) => x.want > 0 && x.road.oil && x.test.ready)) : null;
  let chance = 0, struck = false;
  if (pick) {
    const waited = g.turn - (g.flags[READY] ?? g.turn);
    chance = clamp((G.base + G.oil * terms.oil + G.open * pick.open) * (G.nerve[characterOf(g, nat)] ?? 1) + G.wait * waited);
    if (pressed) chance = Math.max(chance, G.pressedChance);
    struck = monthly(g, nat, 'road', 'go', g.turn) < chance;
  }
  if (struck && pick) {
    g.flags[ROAD] = pick.k + 1;
    g.flags[AT] = g.turn;
    if (pick.top) g.flags[WHY] = TERMS.indexOf(pick.top) + 1;
    // The blow: the flag the strike south waits on. staff.ts takes the choice this month, cut to the road (`roadWay`).
    g.flags[R.flag] = g.turn;
    // (A road that flies no strike, now or by its second blow, sends the striking fleet home from its anchorage.)
    if (!pick.as.strikes && !pick.road.second?.declare.some((id) => (op.strikes ?? []).some((x) => g.byName[x.harbour]?.ctrl === id))) fleetHome(g, nat, R, op);
  }
  roadsWatch.tell?.({
    nat, turn: g.turn, terms, pressed,
    roads: roads.map((x) => ({ id: x.road.id, want: x.want, open: x.open, ready: x.test.ready, forces: x.test.forces, asked: x.test.asked, fleet: x.test.fleet })),
    favoured: favoured?.road.id ?? null, pick: pick?.road.id ?? null, chance, struck,
  });
  return true;
}

/**
 * The second blow: the enemies the road left out, struck when their forces stand ready and a cause has come: oil,
 * America coming in anyway, the two bound in one alliance, or the enemy at war with Japan already by its own act or
 * a tie's (then at once, ready or not: the war is on). The war is declared here, as the staff's month opens; the
 * strike south's own landings on their ground are owed from that day (ai.ts owedLandings) and are read by the first
 * day's test that month (`roadsBlowDay`).
 */
function secondMonth(g: Game, nat: string, R: ReadyRules, op: Op): void {
  const road = roadTaken(g), S = road?.second;
  if (!road || !S || !roadsOn(g) || g.flags[SECOND] !== undefined) return;
  const pair = [ROADS.america, ROADS.britain];
  const live = S.declare.filter((id) => { const n = g.nations[id]; return !!n?.alive && !n.dormant && !allied(g, nat, id); });
  if (!live.some((id) => pair.includes(id))) return;
  const foes = live.filter((id) => !atWar(g, nat, id));
  // (One of the two is at war with Japan already: it declared, or a tie brought it in.)
  const met = live.some((id) => pair.includes(id) && atWar(g, nat, id));
  const terms = roadTerms(g, nat);
  const bound = !!S.bound && pairBound(g);
  const cause = met || (S.oil !== undefined && terms.oil >= S.oil) || (S.patience !== undefined && terms.patience >= S.patience) || bound;
  let as = cut(g, nat, op, live, true, road.off);
  const flies = (o: Op): boolean => (o.strikes ?? []).some((s) => s.fleet === R.gather.fleet);
  if (flies(as) && (cause || (S.gather !== undefined && terms.patience >= S.gather))) gatherFleet(g, nat, R);
  // (A blow with no landing left to make is not struck on a country at peace: a carrier strike alone opens no war.)
  if (!cause || (!met && !as.landings?.length)) return;
  // (Pressed, at war already, or about to be declared on, the staff no longer waits for the odds; and a blow the
  // other side is about to answer anyway goes without its carrier strike if the fleet is not fit and in reach.)
  const sure = met || bound, pressed = sure || terms.oil >= ROADS.go.pressed;
  let test = weighed(g, nat, R, as, pressed);
  let owed = false;
  if (sure && !test.fleet && flies(as)) { as = { ...as, strikes: undefined }; test = weighed(g, nat, R, as, pressed); owed = true; }
  const struck = (met || test.ready) && monthly(g, nat, 'road', 'second', g.turn) < (sure ? 1 : S.chance);
  roadsWatch.tell?.({ nat, turn: g.turn, terms, pressed, roads: [{ id: road.id, want: 0, open: 0, ready: test.ready, forces: test.forces, asked: test.asked, fleet: test.fleet }], favoured: road.id, pick: struck ? road.id : null, chance: sure ? 1 : S.chance, struck, second: live });
  if (!struck) return;
  g.flags[SECOND] = g.turn;
  for (const e of foes) declareWar(g, nat, e);
  const now = live.filter((e) => atWar(g, nat, e));
  if (!now.length) return;
  launch(g, nat, now, op.push ?? 2);
  for (const s of as.strikes ?? []) plannedStrike(g, nat, s.fleet, s.harbour, s.home);
  // (A blow that went without its carrier strike still owes it: flown when the fleet is fit and in reach, `raidOwed`.)
  if (owed) g.flags[RAID] = g.turn;
  else if (!as.strikes) fleetHome(g, nat, R, op);
  const says = met ? ROADS.says.met : ROADS.says.second;
  const line = says[now.find((e) => says[e] !== undefined) ?? ''];
  if (line) tell(g, nat, line);
}

/**
 * The carrier strike a second blow went without, because the striking fleet was not yet fit and in reach: the fleet
 * goes on gathering and the strike is flown the first month it can be, while the harbour's holder is still at war
 * with Japan. Given up after 'go'.'raid' months (the fleet is no longer waited for at anchor), and the fleet sent home.
 */
function raidOwed(g: Game, nat: string, R: ReadyRules, op: Op): void {
  const since = g.flags[RAID];
  if (since === undefined || since <= 0 || since === g.turn) return;
  const strikes = (op.strikes ?? []).filter((x) => x.fleet === R.gather.fleet && atWar(g, nat, g.byName[x.harbour]?.ctrl ?? ''));
  if (!strikes.length || !roadsOn(g) || g.turn - since > ROADS.go.raid) { g.flags[RAID] = -g.turn; fleetHome(g, nat, R, op); return; }
  gatherFleet(g, nat, R);
  if (!weighed(g, nat, R, { ...op, declare: [], landings: undefined, strikes }, true).fleet) return;
  for (const x of strikes) plannedStrike(g, nat, x.fleet, x.harbour, x.home);
  g.flags[RAID] = -g.turn;
}

/** The road's line, laid after the month's first declaration of war by `nat` so the month card tells one story; a line of its own where none is found. */
function tell(g: Game, nat: string, line: string): void {
  const h = g.headlines.find((x) => x.turn === g.turn && x.kind === 'war' && x.nat === nat && / declares war on /.test(x.text));
  if (h) h.text = `${h.text} ${line}`;
  else headline(g, 'event', line, nat);
}

/**
 * The news of the road (ai.ts, once the month's declarations are made): the month Japan strikes, its declaration of
 * war carries the road it took, in plain words, and the reason that weighed most. Told once.
 */
export function roadsTold(g: Game, nat: string): void {
  const road = roadTaken(g);
  if (!road || nat !== PACIFIC!.power || g.flags[AT] !== g.turn || g.flags[TOLD] !== undefined) return;
  g.flags[TOLD] = g.turn;
  const line = ROADS.says[road.id];
  if (typeof line !== 'string') return;
  const why = ROADS.says.why[TERMS[(g.flags[WHY] ?? 0) - 1]];
  tell(g, nat, why ? `${line} ${why}` : line);
}

/**
 * True on the day of Japan's second blow for a shore whose holder came to war with it this month or the last: the
 * landing is read by the plan's first-day test, as the strike south's own first day is (ai.ts hopsReading).
 */
export function roadsBlowDay(g: Game, nat: string, holder: string): boolean {
  if (g.flags[SECOND] !== g.turn || !roadTaken(g) || nat !== PACIFIC!.power || !atWar(g, nat, holder)) return false;
  return Math.max(g.flags[`war:${nat}:${holder}`] ?? 0, g.flags[`war:${holder}:${nat}`] ?? 0) >= g.turn - 1;
}

// ---- What the road changes in the plan (the hooks staff.ts and planfronts.ts read) -----------------------------

/**
 * Whom the strike south declares on in a war whose Japan has taken a road: the road's own enemies that are still
 * open, in the place of history's list and of those in its way (staff.ts asGoes, before pacific.ts inTheWay). Null
 * where no road is taken, and for every other choice.
 */
export function roadWay(g: Game, nat: string, op: { id: string }): string[] | null {
  const road = roadTaken(g), R = readyRules(g);
  if (!road || !R || nat !== PACIFIC!.power || op.id !== R.choice) return null;
  return openTo(g, nat, road.declare);
}

const changed = new Map<string, PlanFront[]>();
/** The strike south's fronts as a road has them: hops before on ground it leaves at peace struck out, a front's end moved, a row's follow-ons on a front dropped, follow-ons added. */
function frontsOf(road: Road, fronts: PlanFront[]): PlanFront[] {
  const F = road.fronts;
  if (!F) return fronts;
  let out = changed.get(road.id);
  if (!out) {
    const skip = F.skip ?? [];
    out = fronts.map((f) => {
      const drop = F.drop?.[f.id] ?? [];
      const kept = (f.then ?? []).filter((t) => !drop.includes(t.corps) && !t.to.every((nm) => skip.includes(nm))).map((t) => (t.after ? { ...t, after: t.after.filter((nm) => !skip.includes(nm)) } : t));
      const then = [...kept, ...(F.then?.[f.id] ?? [])];
      return { ...f, place: F.place?.[f.id] ?? f.place, then: then.length ? then : undefined };
    });
    changed.set(road.id, out);
  }
  return out;
}

roadHooks.way = roadWay;
roadHooks.off = (g, nat, op) => (roadWay(g, nat, op) ? roadTaken(g)?.off ?? [] : []);
roadHooks.press = (g, nat) => {
  const road = roadTaken(g);
  return road?.press && roadsOn(g) && nat === PACIFIC!.power ? road.press : null;
};
planHook.read = (g, nat, op) => {
  const road = roadTaken(g), R = readyRules(g);
  if (!road || !R || nat !== PACIFIC!.power || op.id !== R.choice || !op.fronts) return null;
  // (The plan as it stands this month: its own landings are those on ground Japan now fights for, so a row whose
  // first landing lies on ground still at peace owes none yet, and its follow-ons do not wait behind it.)
  // (staff.ts asGoes keeps it off the shores the road passes by: 'off'.)
  return { op: asGoes(g, nat, op), fronts: frontsOf(road, op.fronts) };
};
