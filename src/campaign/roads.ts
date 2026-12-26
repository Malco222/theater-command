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
//     beaches: readiness.ts's test, cut to the road's enemies as staff.ts asGoes cuts the plan. The floor is the
//     map's: no road is ready before its landing forces stand on the map. (As first built nothing here raised a
//     force and those forces were dated rows, so no road was ready before November 1941. Since 22 December 2026 the
//     staff gathers them, and the shipping, when it prepares, by cause: THE MUSTER, below.)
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
import type { Corps, Game } from './types';
import { allied, atWar, bloc, collapseScore, datedRows, declareWar, headline, rowComes } from './game';
import { liftHook, planHook, roadHooks, rowHooks, seatHook } from './musterhooks';
import { leash, stopOf } from './history';
import { PACIFIC, freezeAt, readyRules, type ReadyRules } from './pacific';
import { drawMen, menLeft, returnMen } from './manpower';
import { oilMonths } from './resources';
import { rousedAt, rousedOn } from './roused';
import { shoreOf } from './world';
import { fleetsOf, orderedTo, shipCount } from './navy';
import { plannedStrike } from './carriers';
import { asGoes, characterOf, launch, monthly, ops, type Op } from './staff';
import { sailedKey, type FollowOn, type PlanFront } from './planfronts';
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
  /** The muster: the press at which a staff that favours this road begins to prepare (roads.json 'muster'). */
  gather?: number;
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
  muster: {
    eager: { low: number; high: number }; nerve: Record<string, number>; fade: number; patience: number;
    pace: number; pp: number; oil: number; men: { begin: number; floor: number }; china: { slow: number; stop: number };
    lift: { month: number; pp: number; keep: number; oil: number }; standing: string[]; also: string[];
  };
  roads: Road[];
  /** A player's Japan (the room THE SOUTHERN ARMY): the forces by where the plan sends them, and the words. */
  seat: { groups: { name: string; corps: string[] }[]; rest: string; says: Record<string, string> };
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
    // (The muster: the blow struck, the rest of the plan's rows are called on the same terms.)
    musterMonth(g, nat, op, null, true);
    // (A strike that fell before the switch was put on took no road: it stays the war it is.)
    if ((done ?? 0) > 0 && roadTaken(g)) { secondMonth(g, nat, R, op); raidOwed(g, nat, R, op); }
    return true;
  }
  const W = roadsWeighed(g, nat);
  // (No road left to weigh: one of the two great enemies is at war with Japan by its own act. The muster reads that as its cause.)
  if (!W || !W.roads.length) { musterMonth(g, nat, op, null, [ROADS.america, ROADS.britain].some((id) => atWar(g, nat, id))); return true; }
  const G = ROADS.go, { terms, pressed, roads } = W;
  // The muster: the staff prepares by cause, and gathers the plan's landing forces and its shipping while it does.
  musterMonth(g, nat, op, W, false);
  // The gathering: by cause, as readiness.ts gathers. While a road that flies the strike has its army on its quays,
  // the striking fleet lies at the anchorage the strike is flown from.
  if (roads.some((x) => (x.as.strikes ?? []).some((s) => s.fleet === R.gather.fleet) && armyOnQuays(g, nat, x.as))) gatherFleet(g, nat, R);
  const best = (list: Weighed[]): Weighed | null => list.reduce<Weighed | null>((a, b) => (a && a.want >= b.want ? a : b), null);
  const favoured = best(roads.filter((x) => x.want > 0));
  // (A road is ready for its blow only once its own landing forces are called and the shipping is whole: `mustered`.)
  const ready = (x: Weighed): boolean => x.test.ready && mustered(g, nat, op, x);
  if (roads.some(ready) && g.flags[READY] === undefined) g.flags[READY] = g.turn;
  // (Pressed for oil, a staff whose favourite is not ready takes the best ready road that brings oil.)
  const pick = favoured && ready(favoured) ? favoured : pressed ? best(roads.filter((x) => x.want > 0 && x.road.oil && ready(x))) : null;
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
    roads: roads.map((x) => ({ id: x.road.id, want: x.want, open: x.open, ready: ready(x), forces: x.test.forces, asked: x.test.asked, fleet: x.test.fleet })),
    favoured: favoured?.road.id ?? null, pick: pick?.road.id ?? null, chance, struck,
  });
  return true;
}

// ---- The muster: the plan's landing forces and its shipping, gathered by cause ---------------------------------
//
// (22 December 2026; roads.json 'muster'.) Until now a road could not be ready before November 1941: the forces the
// strike south lands with were dated rows (far-world.json, the 25th Army at Hainan and the rest), and Japan's sea lift
// rose from 4 to 11 on 1 October 1941 (pacific.ts liftMonth). Where this rule reads neither is the calendar's:
//   PREPARING. Each month the staff reads its PRESS: what the map adds to its favoured road, times its nerve, times an
//     eagerness drawn once a war. At the road's own 'gather', or pressed for oil, or with one of the two great enemies
//     at war with it already, and with men in reserve and China not going against it, it begins to prepare.
//   THE ROWS. While it prepares it calls the plan's rows, the favoured road's own landing forces first, so many
//     divisions' worth a month. A row called forms the month after as its dated row always formed (game.ts
//     expeditions, through `rowHooks`): its 'from' corps taken where they stand, and what it is worth beyond them
//     paid from the reserve of men, with production for its equipment. A row never called never comes by its date; a
//     row formed early is sent, and its date finds nothing to do. A landing row whose quay is not Japan's gathers on
//     the first of the plan's quays that is.
//   THE SHIPS. The record's added sea lift is gathered so many sailings a month, each paid for, and each held ship
//     costs production while no blow has fallen.
//   STANDING DOWN. Press under 'fade' of the road's 'gather' for 'patience' months: the ships go back to trade.
// What it keeps is flags: muster:at (the month it began), muster:road, muster:why, muster:fade, muster:lift (ships
// gathered), muster:china (the most Chinese ground held), muster:r:<row> (the month a row was called), muster:p:<row>
// (the quay it was sent to gather on), muster:m:<row> (the men paid for it), muster:told, muster:stood.

const M_AT = 'muster:at', M_ROAD = 'muster:road', M_WHY = 'muster:why', M_FADE = 'muster:fade', M_LIFT = 'muster:lift', M_CHINA = 'muster:china', M_TOLD = 'muster:told', M_STOOD = 'muster:stood';
const mRow = (i: number): string => `muster:r:${i}`, mPlace = (i: number): string => `muster:p:${i}`, mMen = (i: number): string => `muster:m:${i}`;

/** For the measuring harness and the tests: told what the muster did each month it read. Nothing in the game listens. */
export const musterWatch: { tell: ((e: { nat: string; turn: number; state: 'idle' | 'begins' | 'prepares' | 'stands down' | 'after'; why: string | null; road: string | null; press: number; bar: number; china: number; lift: number; called: string[]; left: string[]; men: number; pp: number }) => void) | null } = { tell: null };

/** True while Japan's staff is preparing a plan of war (the muster). */
export const preparing = (g: Game): boolean => g.flags[M_AT] !== undefined;

const rowSets = new Map<Op, { all: number[]; names: Map<string, number> }>();
/** The plan's rows the muster gathers: the dated rows of Japan's that the strike south names for its landings and fronts (and 'also'), but those raised for a war, those that stay as garrisons, and the China army's own ('standing'). */
function musterRows(g: Game, nat: string, op: Op): number[] {
  let S = rowSets.get(op);
  if (!S) {
    const U = ROADS.muster, names = new Set<string>(U.also);
    for (const L of op.landings ?? []) { names.add(L.corps); for (const w of L.with ?? []) names.add(w); }
    for (const f of op.fronts ?? []) {
      for (const nm of f.rows ?? []) names.add(nm);
      for (const L of f.land ?? []) { names.add(L.corps); for (const w of L.with ?? []) names.add(w); }
    }
    const all: number[] = [], seen = new Map<string, number>();
    datedRows().forEach((row, i) => {
      const o = row[6] ?? {};
      if (row[1] !== nat || !names.has(row[2]) || U.standing.includes(row[2]) || o.war || o.stay || seen.has(row[2])) return;
      seen.set(row[2], i);
      all.push(i);
    });
    rowSets.set(op, S = { all, names: seen });
  }
  const stop = stopOf(g);
  return S.all.filter((i) => { const st = datedRows()[i][6]?.stops as number[] | undefined; return !st || st.includes(stop); });
}

/**
 * The muster as it stands, for the tests, the measuring harness and a screen to come: each row the staff gathers, the
 * month it was called (null: not yet), and whether it has formed ('sent' 1) or been struck (2). Empty where the rule
 * does not read. It changes nothing.
 */
export function musterList(g: Game): { i: number; name: string; due: number; called: number | null; sent: number }[] {
  const nat = PACIFIC?.power, op = nat ? (reads(g, nat) ? choice(g, nat)?.op : seatPlan(g)?.op) : undefined;
  if (!op) return [];
  const all = datedRows();
  return musterRows(g, nat!, op).map((i) => ({ i, name: all[i][2] as string, due: all[i][0] as number, called: g.flags[mRow(i)] ?? null, sent: g.flags[`sent:${i}`] ?? 0 }));
}

/** What a row is worth in divisions, as its words lay it. */
const rowWorth = (row: any[]): number => row[4] * (row[6]?.str ?? (typeof row[6]?.est === 'number' ? row[6].est : 1));

/** The record's sea lift still to gather for `nat`: what its dated steps would add that no step has added yet (pacific.json 'lift'.'own'). */
function liftOwed(g: Game, nat: string): number {
  const rows = PACIFIC?.lift?.own?.[nat] ?? [];
  let n = 0;
  for (let i = 1; i < rows.length; i++) if (g.flags[`lift:own:${nat}:${i}`] === undefined) n += rows[i][1] - rows[i - 1][1];
  return n;
}

/** The share of the Chinese ground Japan holds against the most it has held since it began to prepare (kept only while it prepares, `keep`). */
function chinaHeld(g: Game, nat: string, keep: boolean): number {
  const C = PACIFIC!.china;
  let now = 0;
  for (const r of g.regions) if (r.owner === C && r.ctrl === nat) now++;
  const most = Math.max(g.flags[M_CHINA] ?? 0, now);
  if (keep && most !== g.flags[M_CHINA]) g.flags[M_CHINA] = most;
  return most > 0 ? now / most : 1;
}

/** True where a road's own blow is mustered: the shipping whole, and each of its landing forces called (or formed, or struck). */
function mustered(g: Game, nat: string, op: Op, x: Weighed): boolean {
  if (liftOwed(g, nat) > 0) return false;
  const rows = musterRows(g, nat, op), all = datedRows();
  const own = new Set<string>();
  for (const L of x.as.landings ?? []) { own.add(L.corps); for (const w of L.with ?? []) own.add(w); }
  return rows.every((i) => !own.has(all[i][2]) || g.flags[`sent:${i}`] || g.flags[mRow(i)] !== undefined);
}

/** The gathered ships back in trade, and their steps on the record the muster's to gather again. True where there were any. */
function shipsHome(g: Game, nat: string): boolean {
  const got = g.flags[M_LIFT] ?? 0;
  if (got <= 0) return false;
  const n = g.nations[nat], steps = PACIFIC?.lift?.own?.[nat] ?? [];
  n.sealift = Math.max(0, n.sealift - got);
  for (let i = 1; i < steps.length; i++) if (g.flags[`lift:own:${nat}:${i}`] !== undefined && g.flags[`muster:step:${i}`] !== undefined) { delete g.flags[`lift:own:${nat}:${i}`]; delete g.flags[`muster:step:${i}`]; }
  return true;
}

/** Men paid for a row that was struck before it formed go back to the reserve. */
function menBack(g: Game, nat: string, rows: number[]): void {
  for (const i of rows) if (g.flags[`sent:${i}`] === 2 && g.flags[mMen(i)] !== undefined) { returnMen(g, nat, (g.flags[mMen(i)] - 1) / 1000); delete g.flags[mMen(i)]; }
}

/** Where a row of the plan gathers: its own quay where that is Japan's or a friend's; else, for a landing force, the first of the plan's quays that is Japan's; else null (it waits for its ground). */
function quayOf(g: Game, nat: string, op: Op, row: any[]): string | null {
  const at = g.byName[row[5]];
  if (at && allied(g, nat, at.ctrl)) return row[5];
  // (The first of them, Hainan: an island, where a force that waits is drawn into no other war. As first built
  // it took the quay fewest rows were posted to, Canton, and the Kawaguchi Detachment marched off into the war
  // in China: the staff was never ready again.)
  return (op.landings ?? []).some((L) => L.corps === row[2]) ? (op.quays ?? []).find((nm) => g.byName[nm]?.ctrl === nat) ?? null : null;
}

/** A regiment only lent to the campaign, its time up: it never comes, as by its date. */
const lapsed = (g: Game, row: any[]): boolean => !!row[6]?.until && g.turn >= row[6].until;
/** The living corps a row is made from ('from'), where it names any. */
const madeFrom = (g: Game, nat: string, row: any[]): Game['corps'] => (Array.isArray(row[6]?.from) ? g.corps.filter((c) => c.nat === nat && !c.dead && (row[6].from as string[]).includes(c.name)) : []);
/** The men a row takes from the reserve: what it is worth beyond the corps its 'from' names, in divisions. */
const rowMen = (g: Game, nat: string, row: any[]): number => Math.max(0, rowWorth(row) - madeFrom(g, nat, row).reduce((sum, c) => sum + c.divs * c.str, 0));
/**
 * True while a corps a row is made from is only now being made itself, by a dated row of this month or the last: the
 * row waits for it. (Called in October 1939, the 25th Army's 5th Division was paid for in new men and never formed:
 * the division stood that month under its old name, and took the name the row reads as the same month's rows were read.)
 */
const sourceForming = (g: Game, nat: string, row: any[]): boolean => Array.isArray(row[6]?.from)
  && datedRows().some((r, j) => r[1] === nat && (row[6].from as string[]).includes(r[2]) && g.turn >= r[0] && g.turn - r[0] <= 1 && rowComes(g, nat, j) === 'due');

/**
 * A month's calls and ships, for the staff and for a player's Japan alike: the plan's rows, `first` before the plan's
 * other landing forces and those before the rest, so many divisions' worth a month (times `pace`) while the reserve of
 * men stands over `floor` and the treasury can pay; then the ships, where `ships` allows. The names of the rows called.
 */
function gather(g: Game, nat: string, op: Op, rows: number[], first: Set<string>, how: { pace: number; floor: number; ships: boolean }): string[] {
  const U = ROADS.muster, n = g.nations[nat], all = datedRows(), called: string[] = [];
  const landing = new Set((op.landings ?? []).map((L) => L.corps));
  const rank = (i: number): number => (first.has(all[i][2]) ? 0 : landing.has(all[i][2]) ? 1 : 2);
  const open = rows.filter((i) => !g.flags[`sent:${i}`] && g.flags[mRow(i)] === undefined).sort((a, b) => rank(a) - rank(b) || a - b);
  let budget = U.pace * how.pace;
  for (const i of open) {
    const row = all[i];
    if (lapsed(g, row)) continue;
    const place = quayOf(g, nat, op, row);
    if (!place || sourceForming(g, nat, row)) continue;
    const worth = rowWorth(row);
    if (called.length && worth > budget + 1e-9) break;
    const men = rowMen(g, nat, row), pp = worth * U.pp;
    if (menLeft(g, nat) - men < how.floor || n.pp < pp) break;
    drawMen(g, nat, men);
    n.pp -= pp;
    g.flags[mRow(i)] = g.turn;
    if (men > 0) g.flags[mMen(i)] = 1 + Math.round(men * 1000);
    if (place !== row[5]) g.flags[mPlace(i)] = g.byName[place].id + 1;
    budget -= worth;
    called.push(row[2]);
  }
  // The ships.
  const owed = liftOwed(g, nat);
  let got = g.flags[M_LIFT] ?? 0;
  if (owed > got) {
    if (how.ships) {
      for (let k = 0; k < Math.ceil(U.lift.month * how.pace) && got < owed && n.pp >= U.lift.pp; k++) { n.pp -= U.lift.pp; n.sealift += 1; got++; }
      g.flags[M_LIFT] = got;
    }
    // (Whole: the record's steps are taken, and the date adds nothing after.)
    if (got >= owed) {
      const steps = PACIFIC?.lift?.own?.[nat] ?? [];
      for (let i = 1; i < steps.length; i++) if (g.flags[`lift:own:${nat}:${i}`] === undefined) { g.flags[`lift:own:${nat}:${i}`] = g.turn; g.flags[`muster:step:${i}`] = g.turn; }
    }
  }
  return called;
}

/**
 * The muster's month (from `roadsMonth`): the press, the beginning or the standing down, and while the staff prepares
 * (or once its blow has fallen, `war`) the month's calls and ships. `W` null where no road is weighed any more.
 */
function musterMonth(g: Game, nat: string, op: Op, W: { terms: Terms; pressed: boolean; roads: Weighed[] } | null, war: boolean): void {
  const U = ROADS.muster, n = g.nations[nat], all = datedRows();
  const rows = musterRows(g, nat, op);
  const china = chinaHeld(g, nat, war || preparing(g));
  menBack(g, nat, rows);
  const favoured = W ? W.roads.filter((x) => x.want > 0).reduce<Weighed | null>((a, b) => (a && a.want >= b.want ? a : b), null) : null;
  const eager = U.eager.low + (U.eager.high - U.eager.low) * monthly(g, nat, 'road', 'muster', 'eager');
  const press = favoured ? favoured.open * (U.nerve[characterOf(g, nat)] ?? 1) * eager : 0;
  const bar = favoured?.road.gather ?? Infinity;
  let state: 'idle' | 'begins' | 'prepares' | 'stands down' | 'after' = war ? 'after' : 'idle', why: string | null = null;
  if (!war) {
    if (g.flags[M_AT] === undefined) {
      const cause = W && (W.pressed || W.terms.oil >= U.oil) ? 'oil' : press >= bar ? favoured!.top ?? 'press' : null;
      if (cause && menLeft(g, nat) >= U.men.begin && china >= U.china.stop) {
        g.flags[M_AT] = g.turn;
        if (favoured) g.flags[M_ROAD] = favoured.k + 1;
        g.flags[M_WHY] = TERMS.indexOf(cause as Term) + 1;
        delete g.flags[M_FADE];
        state = 'begins'; why = cause;
      }
    } else if (!(W && (W.pressed || W.terms.oil >= U.oil)) && press < bar * U.fade) {
      const faded = (g.flags[M_FADE] ?? 0) + 1;
      if (faded >= U.patience) {
        // Standing down: the ships go back to trade, and their steps on the record are the muster's to gather again.
        if (shipsHome(g, nat) && g.flags[M_TOLD] !== undefined) { headline(g, 'event', ROADS.says.stood as string, nat); delete g.flags[M_TOLD]; }
        delete g.flags[M_LIFT]; delete g.flags[M_CHINA]; delete g.flags[M_AT]; delete g.flags[M_ROAD]; delete g.flags[M_WHY]; delete g.flags[M_FADE]; delete g.flags[READY];
        g.flags[M_STOOD] = g.turn;
        state = 'stands down';
      } else { g.flags[M_FADE] = faded; state = 'prepares'; }
    } else { delete g.flags[M_FADE]; state = 'prepares'; }
  }
  const called: string[] = [];
  const active = war || state === 'begins' || state === 'prepares';
  // (The blow struck, what is left of the plan is called at half pace at the least: the war is on.)
  const pace = china >= U.china.slow ? 1 : china >= U.china.stop || war ? 0.5 : 0;
  if (active && pace > 0) {
    // (The favoured road's own landing forces first.)
    const first = new Set<string>();
    for (const L of favoured?.as.landings ?? []) { first.add(L.corps); for (const w of L.with ?? []) first.add(w); }
    const months = oilMonths(g, nat);
    called.push(...gather(g, nat, op, rows, first, { pace, floor: U.men.floor, ships: !Number.isFinite(months) || months >= U.lift.oil || freezeAt(g) <= 0 }));
    if ((g.flags[M_LIFT] ?? 0) > 0 && g.flags[M_TOLD] === undefined) { g.flags[M_TOLD] = g.turn; headline(g, 'event', ROADS.says.muster as string, nat); }
  }
  // (Held ships carry no trade: each costs production while no blow has fallen.)
  if (!war && preparing(g)) n.pp = Math.max(0, n.pp - U.lift.keep * (g.flags[M_LIFT] ?? 0));
  if (musterWatch.tell && (state !== 'after' || called.length)) {
    const left = rows.filter((i) => !g.flags[`sent:${i}`] && g.flags[mRow(i)] === undefined).map((i) => all[i][2] as string);
    musterWatch.tell({ nat, turn: g.turn, state, why, road: favoured?.road.id ?? null, press, bar, china, lift: n.sealift, called, left, men: menLeft(g, nat), pp: n.pp });
  }
}

// ---- A player's Japan: the southern army, gathered on his order -------------------------------------------------
//
// (22 December 2026; roads.json 'seat'.) The switch on, a player's Japan is freed of the same two dates, by the same
// hooks and at the same price: the plan's forces and its shipping come when he orders them gathered, a few a month, and
// not in November 1941. He decides what a staff would weigh (when, how low his reserve of men may run, and which forces
// come first), so none of the staff's caution holds him: only the pace, the men, the production and the quays do. He may
// send the ships back to trade in any month; the forces already formed stand. Until he orders it nothing of the plan
// comes. The bridge draws it as the room THE SOUTHERN ARMY.

const M_SEAT = 'muster:seat', M_FIRST = 'muster:first';

/** The strike south's plan where the order is a player's to give: his Japan, the switch on, wherever Japan's war plans read. */
function seatPlan(g: Game): { nat: string; op: Op; rows: number[] } | null {
  const nat = g.human;
  if (!nat || !roadsOn(g) || nat !== PACIFIC!.power || !g.nations[nat]?.alive) return null;
  const X = choice(g, nat);
  return X ? { nat, op: X.op, rows: musterRows(g, nat, X.op) } : null;
}
const seatWar = (g: Game, nat: string): boolean => [ROADS.america, ROADS.britain].some((id) => atWar(g, nat, id));
/** The names of a group's forces, those that sail behind them among them. */
function groupNames(op: Op, k: number): Set<string> {
  const names = new Set<string>(ROADS.seat.groups[k]?.corps ?? []);
  for (const L of op.landings ?? []) if (names.has(L.corps)) for (const w of L.with ?? []) names.add(w);
  return names;
}

/** One force of the southern army: where it gathers, how it stands, and the corps on the map it would be made from. */
export type SeatRow = { name: string; place: string; from: string[]; state: 'waits' | 'open' | 'called' | 'formed' | 'struck' | 'gone' };
export interface SeatView {
  /** 'gathered' once nothing more can be called today: a force whose ground is not his yet still comes when it is, while the order stands. */
  state: 'idle' | 'gathering' | 'gathered';
  /** Whether the order stands, and how many forces wait for ground that is not his. */
  ordered: boolean; waits: number;
  /** The sea lift: sailings a month now, and what the record's shipping would make it. */
  lift: { now: number; whole: number; got: number };
  groups: { k: number; name: string; first: boolean; rows: SeatRow[] }[];
  /** What is left to gather would take: divisions' worth of men, and production. */
  left: { rows: number; men: number; pp: number };
  /** The most a month may cost while he gathers, and what the held ships cost a month before a war with either great enemy. */
  month: number; keep: number;
  war: boolean;
}

/** The southern army as a player's Japan sees it, or null where the order is not his to give. It changes nothing. */
export function seatView(g: Game): SeatView | null {
  const P = seatPlan(g);
  if (!P) return null;
  const { nat, op, rows } = P, U = ROADS.muster, all = datedRows();
  const row = (i: number): SeatRow => {
    const r = all[i], sent = g.flags[`sent:${i}`], quay = quayOf(g, nat, op, r), p = g.flags[mPlace(i)];
    const called = g.flags[mRow(i)] !== undefined;
    return { name: r[2], place: (called && p ? g.regions[p - 1]?.name : undefined) ?? quay ?? r[5], from: sent || called ? [] : madeFrom(g, nat, r).map((c) => c.name), state: sent === 1 ? 'formed' : sent ? 'struck' : called ? 'called' : lapsed(g, r) ? 'gone' : quay ? 'open' : 'waits' };
  };
  const taken = new Set<number>();
  const groups = ROADS.seat.groups.map((G, k) => {
    const names = groupNames(op, k), mine = rows.filter((i) => !taken.has(i) && names.has(all[i][2]));
    mine.forEach((i) => taken.add(i));
    return { k, name: G.name, first: g.flags[M_FIRST] === k + 1, rows: mine.map(row) };
  });
  groups.push({ k: -1, name: ROADS.seat.rest, first: false, rows: rows.filter((i) => !taken.has(i)).map(row) });
  const open = rows.filter((i) => !g.flags[`sent:${i}`] && g.flags[mRow(i)] === undefined && !lapsed(g, all[i]));
  const got = g.flags[M_LIFT] ?? 0, owed = Math.max(0, liftOwed(g, nat) - got), now = g.nations[nat].sealift;
  const waits = open.filter((i) => !quayOf(g, nat, op, all[i])).length, ordered = preparing(g);
  return {
    state: !owed && open.length <= (ordered ? waits : 0) ? 'gathered' : ordered ? 'gathering' : 'idle',
    ordered, waits,
    lift: { now, whole: now + owed, got },
    groups: groups.filter((x) => x.rows.length),
    left: { rows: open.length, men: open.reduce((n, i) => n + rowMen(g, nat, all[i]), 0), pp: open.reduce((n, i) => n + rowWorth(all[i]) * U.pp, 0) + owed * U.lift.pp },
    month: U.pace * U.pp + U.lift.month * U.lift.pp, keep: seatWar(g, nat) ? 0 : U.lift.keep * got,
    war: seatWar(g, nat),
  };
}

/** A player's order: gather the southern army ('go'), send its ships back to trade ('stop'), or call one group's forces first ('first', its number). */
export function seatOrder(g: Game, what: 'go' | 'stop' | 'first', k = -1): { ok: boolean; said: string } {
  const P = seatPlan(g), S = ROADS.seat.says, V = seatView(g);
  if (!P || !V) return { ok: false, said: S.nowhere };
  if (what === 'first') {
    if (!ROADS.seat.groups[k]) return { ok: false, said: S.nowhere };
    if (g.flags[M_FIRST] === k + 1) { delete g.flags[M_FIRST]; return { ok: true, said: S.firstOff }; }
    g.flags[M_FIRST] = k + 1;
    return { ok: true, said: S.first.replace('{group}', ROADS.seat.groups[k].name.replace(/^For/, 'for')) };
  }
  if (what === 'go') {
    if (V.ordered || V.state !== 'idle') return { ok: false, said: V.state === 'gathered' ? S.gathered : S.already };
    g.flags[M_AT] = g.turn;
    return { ok: true, said: S.go };
  }
  if (!preparing(g)) return { ok: false, said: S.notGathering };
  const home = shipsHome(g, P.nat);
  delete g.flags[M_LIFT]; delete g.flags[M_AT];
  g.flags[M_STOOD] = g.turn;
  return { ok: true, said: home ? S.stopShips : S.stop };
}

/**
 * The plan's landings as a player's Japan reads them before the war: the enemies the plan declares on, and each landing
 * force with the corps on the map where it stands formed and the places it is meant for, the first choice first. Null
 * where the order is not his to give. It changes nothing.
 */
export function seatGoals(g: Game): { declare: string[]; goals: { name: string; corps: Game['corps'][number] | null; to: string[] }[] } | null {
  const P = seatPlan(g);
  if (!P) return null;
  return {
    declare: (P.op.declare ?? [ROADS.america, ROADS.britain]).slice(),
    goals: (P.op.landings ?? []).map((L) => ({ name: L.corps, corps: g.corps.find((c) => c.nat === P.nat && c.name === L.corps && !c.dead) ?? null, to: L.to.filter((nm) => !!g.byName[nm]) })),
  };
}
/**
 * (The newcomer's night playtest of 26 December 2026: gathered from October 1940 on, and by June 1941 SEND THEM UP and ATTACK AT n
 * PLACES had marched the 5th, 16th, 18th and 48th Divisions to Tsunyi, Ankang, Pichieh and Pingliang, months from any
 * harbor: "A landing force has to embark at a port".) A landing force of the plan, or one that sails behind it, on a quay
 * while the order to gather stands and a place it is meant for is not his: it waits for its crossing.
 */
const seatNames = new WeakMap<Game, { turn: number; to: Map<string, string[]> }>();
/** The places a corps of the player's Japan is meant for while its order to gather stands: its own force's, or those of the force it sails behind. */
export function seatTo(g: Game, c: Corps): readonly string[] {
  if (c.nat !== g.human || !PACIFIC || c.nat !== PACIFIC.power || !preparing(g)) return [];
  let had = seatNames.get(g);
  if (had?.turn !== g.turn) {
    const to = new Map<string, string[]>();
    const op = seatPlan(g)?.op;
    for (const L of op?.landings ?? []) for (const name of [L.corps, ...(L.with ?? [])]) to.set(name, [...(to.get(name) ?? []), ...L.to]);
    // (Those the plan keeps on their quay for a later landing: the 2nd Division, meant for Java, was marched from Sendai to Tsunyi as well.)
    for (const F of op?.fronts ?? []) for (const name of F.held ?? []) if (!to.has(name)) to.set(name, (F.then ?? []).filter((f) => f.corps === name && !f.stage).flatMap((f) => f.to));
    seatNames.set(g, (had = { turn: g.turn, to }));
  }
  return had.to.get(c.name) ?? [];
}
/**
 * What the plan has a player's forces do after their first landing, from its fronts: each force's next landing whose earlier places are
 * all his side's, the first of them that is not, with those that sail along and the harbours it may sail from; by front, those that go by road to
 * the enemy's town (Hong Kong, from Tungkun); and, by front, the forces that follow a landing ashore with the
 * places the front lands at. (The newcomer's night playtest of 26 December 2026: once the first beaches were taken the page was empty, the
 * tanks and guns for Luzon stood in Formosa, and nothing said that the plan goes on to Tarakan, Rabaul, Palembang and Batavia.)
 */
export function seatNext(g: Game): { hops: { corps: Corps; along: Corps[]; to: string[]; from: string[] }[]; behind: { rows: Corps[]; at: string[] }[]; road: { rows: Corps[]; to: string; place: string }[] } {
  const P = seatPlan(g), out: ReturnType<typeof seatNext> = { hops: [], behind: [], road: [] };
  if (!P || !preparing(g)) return out;
  const own = new Map(g.corps.filter((c) => c.nat === P.nat && !c.dead).map((c) => [c.name, c])), his = (nm: string): boolean => !!g.byName[nm] && allied(g, P.nat, g.byName[nm].ctrl);
  const first = new Map((P.op.landings ?? []).map((L) => [L.corps, L.to])), busy = new Set<string>();
  for (const F of P.op.fronts ?? []) {
    if (his(F.place)) continue;
    for (const f of F.then ?? []) {
      const corps = own.get(f.corps), to = f.to.filter((nm) => !!g.byName[nm] && !his(nm));
      if (!corps || f.stage || busy.has(f.corps) || !to.length || (f.after ?? []).some((nm) => !his(nm)) || (first.has(f.corps) && seatHook.waits?.(g, corps))) continue;
      busy.add(f.corps);
      out.hops.push({ corps, along: (f.with ?? []).map((nm) => own.get(nm)).filter((c): c is Corps => !!c && c.reg === corps.reg), to, from: (f.from ?? []).filter(his) });
    }
    for (const m of F.land ?? []) if (his(m.to) && g.byName[m.to].nb.includes(g.byName[F.place].id)) out.road.push({ rows: [m.corps, ...(m.with ?? [])].map((nm) => own.get(nm)).filter((c): c is Corps => !!c), to: m.to, place: F.place });
    const at = [...new Set([...F.rows.flatMap((nm) => first.get(nm) ?? []), ...(F.land ?? []).map((m) => m.to)])];
    if (at.length) out.behind.push({ rows: F.rows.filter((nm) => !first.has(nm) && !busy.has(nm)).map((nm) => own.get(nm)).filter((c): c is Corps => !!c), at });
  }
  return out;
}
// (One that stands beside such a place by land needs no ship for it: put ashore at Singora with Thailand on his side, the 5th Division has Kota Bharu before it.)
seatHook.waits = (g, c) => {
  const r = g.regions[c.reg];
  if (!r?.port || !r.seas.length) return false;
  const left = seatTo(g, c).map((nm) => g.byName[nm]).filter((x) => x && !allied(g, c.nat, x.ctrl));
  return left.length > 0 && !left.some((x) => r.nb.includes(x.id));
};

/** How many forces are still to gather, as the news and the to-do tip say it. */
export const seatLeftWords = (V: SeatView): string => (V.left.rows > 1 ? (ROADS.seat.says.monthLeft as string).replace('{left}', String(V.left.rows)) : V.left.rows === 1 ? (ROADS.seat.says.monthLeftOne as string) : (ROADS.seat.says.monthLeftNone as string));
/** A month's calls as his own news: the forces called, what is still to gather, and each corps on the map that left its ground to make one. Words only. */
export function seatNews(V: SeatView, called: string[], froms: Map<string, { name: string; at: string }[]>): string {
  const S = ROADS.seat.says, placeOf = (name: string): string => V.groups.flatMap((x) => x.rows).find((r) => r.name === name)?.place ?? '';
  const rest = seatLeftWords(V);
  const from = (name: string): string[] => (froms.get(name) ?? []).filter((c) => c.at && placeOf(name) && c.at !== placeOf(name))
    .map((c) => (S.monthFrom as string).replace('{from}', c.name).replace('{at}', c.at).replace('{place}', placeOf(name)));
  const k = called.filter((name) => from(name).length).length;
  const made = !k ? '' : called.length === 1 ? (S.monthMadeOnly as string) : k === 1 ? (S.monthMadeOne as string) : (S.monthMade as string).replace('{k}', String(k));
  const head = (called.length === 1 ? (S.monthCalledOne as string) : (S.monthCalled as string))
    .replace('{n}', String(called.length)).replace('{made}', made).replace('{rest}', rest).replace('{names}', called.join('; '));
  const gone = called.flatMap(from);
  return [head, ...new Set(gone)].join(' ');
}

/** The month of a player's Japan, as the month opens (pacific.ts liftMonth): what he ordered gathered is called and paid for. */
function seatMonth(g: Game): void {
  const P = seatPlan(g);
  if (!P) return;
  const { nat, op, rows } = P, S = ROADS.seat.says, n = g.nations[nat];
  // (Told once: the forces that came by themselves on a date now wait for his order.)
  if (g.flags[M_SEAT] === undefined) {
    g.flags[M_SEAT] = g.turn;
    if (seatView(g)!.state === 'idle') headline(g, 'event', S.news, nat);
  }
  menBack(g, nat, rows);
  if (!preparing(g)) return;
  const was = seatView(g)!.state;
  // (The playtest of 24 December 2026: a month's calls were told nowhere, and a division a force was made from left
  // the front without a word. Where each such corps stands is read before the call; the line is his own news.)
  const all = datedRows();
  const froms = new Map<string, { name: string; at: string }[]>(rows.map((i) => [all[i][2] as string, madeFrom(g, nat, all[i]).map((c) => ({ name: c.name, at: g.regions[c.reg]?.name ?? '' }))]));
  const called = gather(g, nat, op, rows, g.flags[M_FIRST] ? groupNames(op, g.flags[M_FIRST] - 1) : new Set(), { pace: 1, floor: 0, ships: true });
  if (called.length) headline(g, 'info', seatNews(seatView(g)!, called, froms), nat);
  // (Held ships carry no trade: each costs production while he is at war with neither great enemy.)
  if (!seatWar(g, nat)) n.pp = Math.max(0, n.pp - ROADS.muster.lift.keep * (g.flags[M_LIFT] ?? 0));
  if (was === 'gathering' && seatView(g)!.state === 'gathered') headline(g, 'event', S.done, nat);
}

rowHooks.when = (g, nat, i, row) => {
  if (!PACIFIC || nat !== PACIFIC.power || row[1] !== nat) return null;
  const op = reads(g, nat) ? choice(g, nat)?.op : nat === g.human ? seatPlan(g)?.op : undefined;
  if (!op || !musterRows(g, nat, op).includes(i)) return null;
  const at = g.flags[mRow(i)];
  if (at === undefined) return { hold: true };
  const p = g.flags[mPlace(i)];
  return { at, place: p ? g.regions[p - 1]?.name : undefined };
};
liftHook.own = (g, nat, _i, add) => {
  if (!PACIFIC || nat !== PACIFIC.power) return undefined;
  if (nat === g.human ? seatPlan(g) : reads(g, nat) && choice(g, nat)) return false;
  // (Part gathered before the rule stopped reading: the date brings the rest.)
  const got = g.flags[M_LIFT];
  if (!got) return undefined;
  delete g.flags[M_LIFT];
  return Math.max(0, add - got);
};
liftHook.month = seatMonth;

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
