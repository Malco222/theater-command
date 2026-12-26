// The reserves only ships can bring to the front (release 2, the campaign's seventh round). MOVE THE ARMY sends the corps
// that wait in the rear to the thinnest places at the front, by road (reserves.ts). For a country behind the sea it ended
// in a line: "9 corps need ships, since no road leads from there to the front" (Britain, September 1942), "13 corps need
// ships" (America, September 1943), and each of them was the player's to pick up, one harbour at a time.
//
//   planSea     which of them his ships could take to a place at the front that is short of troops, by which harbours, how
//               long it takes and how safe the crossing is;
//               Where none is, and an army stands idle all the same, the harbour of his side from which most of the enemy's
//               shores could be landed on, for as many as his ships carry (`gather`);
//   sendSea     the orders: to each corps the one order over the sea that a click on the map gives (marches.ts
//               orderSeaMarch): by road to the harbour, by ship as soon as one is free, and on by road.
//
// The player's own, as reserves.ts is: no computer country reads it and nothing is ordered that he has not pressed for.
import { skyKept, skyReadingKept } from './air';
import { allied, atWar, fights, placed, roomForAll } from './game';
import { SHORE_RISK, pull } from './goodshores';
import { SEA_SPARES, farGround, forTheFront, marchMonths, nearGround, orderSeaMarch, waitsForShips } from './marches';
import { NAVY, beachheads, foeShores, landingRisk, liftLeft, seaKept, seaPathTo, seaReadingKept, seaSearch } from './navy';
import { fits } from './islands';
import { harbourShut } from './neutralports';
import { NIGHT } from './nightpresses';
import type { FrontPlace, ReservePlan, Reserves } from './reserves';
import { gatherHere } from './round';
import { seaLook, seaMarchTo, type SeaLook, type SeaMarch } from './seamarch';
import type { Corps, Game, Region } from './types';

/** A crossing on which more than this share of a force would be caught at sea is not offered here: he can still order it on the map. */
export const SEA_SAFE = 0.1;
/** The months a corps may be under way to a place over the sea. */
export const SEA_FAR = 5;
/** A place is short of troops while the enemy he can see beside it weighs more than this share of what stands there or is on its way. */
export const SEA_WANT = 0.7;
/**
 * A place whose own troops are outweighed more than this many times falls before a slow ship is there: nobody is sent on a
 * crossing of more than a month to it. (Find 39 of the playtest of 25 December 2026, Britain from April 1941, eight months:
 * of twelve corps shipped to Borneo and Sumatra eight were turned back on the way, the place lost before they came, and
 * three landed; with this eight went and eight landed, for the same ground in all.) Coast guns hold nobody off for months.
 */
export const SEA_LOST = 2;
/**
 * The months a foothold of his must have stood against the army beside it to be sent more all the same, by ships that are there
 * within a month, where SEA_LOST gives it up. (The second night of whole campaigns, 26 December 2026: Japan in Anything goes held
 * Foochow with four corps from December 1939 to December 1941, 20 Chinese divisions beside them, while 21 corps stood idle at home,
 * the crossing safe and room on the quay. MOVE THE ARMY said that no front short of troops could be reached safely by sea.)
 */
export const SEA_STOOD = 3;
/** The most corps one press brings over the sea to one place. */
export const SEA_MOST = 3;
/** The fewest it brings to a front where none of his own troops stand, and the most such fronts it offers. */
export const SEA_FORCE = 2, SEA_ALLIES = 3;
/**
 * No front wants them, and so many corps stand where no road leads to one: they gather at a harbour from which the enemy's
 * shores can be landed on. (The playtest of late wars, 26 December 2026, find H: from June 1944 to April 1946, Japan the only
 * enemy left, America's army grew from 155 to 297 divisions at Norfolk, New York and in Germany, the list had no row for it
 * in 23 months, and the long campaign was lost.) SEA_LOOKED: the harbours a crossing is asked for, those
 * with most in reach; SEA_CAMPS: the most of them one press fills; SEA_CAMP_FAR: the months a corps may be under way to one;
 * SEA_FACES: the provinces from a harbour opposite the enemy within which an army is where the war is (`facing`).
 */
export const SEA_IDLE = 6, SEA_LOOKED = 12, SEA_CAMPS = 2, SEA_CAMP_FAR = 4, SEA_FACES = 6;
/** How far on the map a shore may lie from his next aim and still be a way to it: Calais from Berlin, not Gascony from Rome. */
export const AIM_NEAR = 320;
/** The enemy's place he plays for next, while that war is on; -1 without one. And how far a province lies from it on the map. */
export const aimAtWar = (g: Game): number => {
  const aim = g.flags['aim:open'] === 1 ? g.regions[g.flags['aim:at']] : undefined;
  return aim && g.human && atWar(g, g.human, aim.ctrl) ? aim.id : -1;
};
export const aimFar = (g: Game, aim: number, id: number): number => Math.hypot(g.regions[id].x - g.regions[aim].x, g.regions[id].y - g.regions[aim].y);

/** One corps over the sea, and the months from this one until it is there (0: this month; 1: next month), as the note after the order counts them. */
export interface SeaWay { c: Corps; way: SeaMarch; months: number }
export interface SeaGoal {
  front: FrontPlace;
  send: SeaWay[];
  /** The first and the last of them there, in months from this one (SeaWay). */
  first: number; last: number;
  /** The worst of their crossings: the share of the men caught at sea. */
  risk: number;
  /** His own fight: his ground, or a place where troops of his stand or are bound. The press for all of them sends to these; an ally's front has a press of its own. */
  own: boolean;
  /** A small piece of ground of his across the water (navy.ts beachheads) from which a road leads to the enemy's capital, and which only an attack makes larger: it takes corps while it has room, also where the enemy beside it is weak. */
  foothold?: true;
  /** No front: a harbour to gather at, and the enemy's shores a landing from there could reach, those worth most first. */
  gather?: number[];
}
export interface SeaReserves {
  goals: SeaGoal[];
  /** The corps that only ships can move, those with too long a road among them, and those of them no place is found for. */
  all: Corps[]; left: Corps[];
  /** The corps no road leads from to a front, those inland among them, with no enemy across the water from them (`apart`). */
  idle: Corps[];
  /** Those of a large army overseas (SEA_IDLE) that do have the enemy's shore across the water: they wait for a landing, not for a front. */
  poised: Corps[];
  /** Corps his ships can still carry this month, and in a whole month. */
  ships: number; lift: number;
}

const weigh = (cs: readonly Corps[]): number => cs.reduce((n, c) => n + (fights(c) || c.kind === 'fort' ? c.divs * c.str : 0), 0);
const kept = new WeakMap<Reserves, { key: string; now: SeaReserves }>();
/** What a crossing turns on beside what the plan by road was read from: the ships left, and the switches that open or shut a harbour. */
const keyOf = (g: Game, ships: number): string => `${ships}|${g.flags.neutralports}|${g.flags.secondwave}|${g.flags.berths}|${g.flags.wayover}`;

/** Who would go over the sea, and where, before anything is ordered; null where nobody waits for ships. `plan`: the page's plan by road, whose corps count as there. */
export function planSea(g: Game, plan: ReservePlan | null): SeaReserves | null {
  const me = g.human, all = plan ? [...plan.now.stays.filter((x) => x.why === 'sea').flatMap((x) => x.corps), ...plan.far, ...plan.late] : [];
  // (America at war with Germany alone, January 1941: no enemy stood beside its side's ground, so the page looked at the border of a
  // country that may be next, Japan's at Hong Kong, and ten corps were told that they need ships, not where to. In a war of his the
  // harbours to land from are read all the same; a border at peace is still no place to ship an army to.)
  if (!plan || !me || (plan.now.eve && !g.nations[me].atWar.length) || !(all.length || farOf(plan).length >= SEA_IDLE)) return null;
  // (The ships the plan by road has taken for corps with a long road are spoken for: reserves.ts byShip.)
  const ships = Math.max(0, liftLeft(g, me) - [...plan.goals, ...plan.close].reduce((n, x) => n + x.send.filter((w) => w.sea).length, 0)), lift = g.nations[me].sealift, key = keyOf(g, ships), had = kept.get(plan.now);
  if (had && had.key === key) return had.now;
  // (Nothing moves while it reads: each sea and the air over it are reckoned once.)
  const now = lift > 0 ? seaReadingKept(g, seaKept(), () => skyReadingKept(g, skyKept(), () => shareSea(g, me, plan, all, ships, lift))) : { goals: [], all, left: all, ...apart(g, me, plan), ships, lift };
  kept.set(plan.now, { key, now });
  return now;
}

/**
 * Whether a road leads on from there to an enemy's seat of government, over his side's ground and the enemy's alone: from Kushiro to
 * Tokyo, not from Mindanao, where America's garrison of March 1942 holds what it has always held.
 */
function onward(g: Game, me: string, from: readonly number[]): boolean {
  const seats = new Set(g.nations[me].atWar.map((n) => g.nations[n].capital).filter((id) => id >= 0 && atWar(g, me, g.regions[id].ctrl))), seen = new Set(from);
  if (seats.size) for (const id of seen) for (const j of g.regions[id].nb) {
    if (seats.has(j)) return true;
    if (allied(g, me, g.regions[j].ctrl) || atWar(g, me, g.regions[j].ctrl)) seen.add(j);
  }
  return false;
}
function shareSea(g: Game, me: string, plan: ReservePlan, all: Corps[], ships: number, lift: number): SeaReserves {
  const road = new Map(plan.goals.map((x) => [x.front.region, x.send.map((w) => w.c)] as const));
  // (The newcomer's night of 26 December 2026: three corps ashore at Kushiro, five marches from Tokyo, with room for three more and the sea
  // open; no more enemy beside them than they could hold, so the page sent the next seven corps to Alaska and California instead.)
  const heads = new Set((NIGHT.foothold ? beachheads(g, me) : []).flatMap((x) => (x.front && onward(g, me, x.ground) ? x.ground : [])));
  const mine = (f: FrontPlace): boolean => g.regions[f.region].ctrl === me || [...f.held, ...f.coming].some((c) => c.nat === me && c.kind !== 'fort');
  // (Nor to a place his supplies do not reach: find 33 of the playtest of 25 December 2026, one corps shipped to Atjeh, out of
  // supply the month it landed and gone the next.)
  const fed = g.supply[me];
  const places = plan.now.fronts.filter((f) => f.war && !f.coast && f.weight > 0 && (!fed || !!fed[f.region])).map((f) => ({ f: { ...f, coming: [...f.coming, ...(road.get(f.region) ?? [])] }, own: mine(f), foot: mine(f) && heads.has(f.region), send: [] as SeaWay[] }));
  const want = (x: (typeof places)[number]): number => x.f.weight / (weigh(x.f.held) + weigh(x.f.coming) + weigh(x.send.map((w) => w.c)) + 1);
  // (One look at the map for corps of one kind in one place: what the ships can do for one they can do for the next.)
  // (`near`: the places a road leads to as well, by ship from a harbour near it.)
  type Ground = ReturnType<typeof farGround>;
  const looks = new Map<string, { c: Corps; ground: Ground; sea: SeaLook; near?: { ground: Ground; sea: SeaLook }; ways: Map<string, SeaMarch | null> }>();
  const look = (c: Corps): NonNullable<ReturnType<typeof looks.get>> => {
    const key = `${c.reg}|${c.kind}|${c.ap}|${c.apMax}`;
    let l = looks.get(key);
    if (!l) { const ground = farGround(g, c); looks.set(key, (l = { c, ground, sea: seaLook(g, c, ground), ways: new Map() })); }
    return l;
  };
  const nearBy = (l: ReturnType<typeof look>): { ground: Ground; sea: SeaLook } => {
    if (!l.near) { const ground = nearGround(l.c, l.ground); l.near = { ground, sea: seaLook(g, l.c, ground) }; }
    return l.near;
  };
  /** The months to a place by ship, where that is the way an order would take (marches.ts seaGround). */
  const monthsTo = (c: Corps, to: number): number | undefined => {
    const l = look(c), road = l.ground.get(to);
    if (!road) return l.sea.months(to);
    if (marchMonths(c, road.cost) <= SEA_SPARES + 1) return undefined;
    const n = nearBy(l).sea.months(to);
    return n !== undefined && n + SEA_SPARES <= marchMonths(c, road.cost) ? n : undefined;
  };
  /**
   * The harbour a corps goes by that has no room for it behind those sent before it, or -1: a corps that sails this month stands on
   * that quay until the next, and an order is refused by the same count (navy.ts whyNotQuay). (America, December 1943: SHIP 6 CORPS OUT
   * to Rome and Tuscany, both by Anzio, whose quay took three; "3 corps could not go: there is no such road to Tuscany".)
   */
  const full = (c: Corps, way: SeaMarch): number => {
    const before = places.flatMap((x) => x.send).filter((o) => o.way.sails <= 0 && o.c !== c);
    for (const p of new Set([way.port, ...(way.sails <= 0 ? [way.via] : [])])) {
      const there = before.filter((o) => o.way.via === p).map((o) => o.c), r = g.regions[p];
      if (there.length && !fits(g, r, me, [c], { rows: placed(g, r, me).length + there.length, with: there })) return p;
    }
    return -1;
  };
  const wayTo = (c: Corps, to: number): SeaWay | null => {
    const l = look(c), n = monthsTo(c, to), shut = new Set<number>();
    if (n === undefined || n > SEA_FAR) return null;
    const on = l.ground.has(to) ? nearBy(l) : l;
    for (;;) {
      const key = `${to}|${[...shut].join()}`;
      let way = l.ways.get(key);
      if (way === undefined) l.ways.set(key, (way = c === l.c && !shut.size ? on.sea.to(to) : seaMarchTo(g, c, to, on.ground, undefined, shut)));
      if (!way || way.risk >= SEA_SAFE || way.arrives > SEA_FAR) return null;
      const p = full(c, way);
      if (p < 0) return { c, way, months: way.arrives };
      if (p !== way.port) return null;
      shut.add(p);
    }
  };
  /** Whether the place would fall before a corps that takes longer than a month could stand in it (SEA_LOST). */
  const lost = (x: (typeof places)[number]): boolean => x.f.weight > SEA_LOST * (weigh(x.f.held.filter((c) => c.kind !== 'fort')) + weigh(x.f.coming));
  /** Whether it is a foothold that has stood against them for SEA_STOOD months: what comes within the month stands in it too. */
  const stood = (x: (typeof places)[number]): boolean => x.foot && g.turn - g.regions[x.f.region].since >= SEA_STOOD && x.f.held.some((c) => c.nat === me && fights(c) && c.kind !== 'fort');
  /** The corps that would be there first of those left, room and a safe crossing given. */
  const first = (x: (typeof places)[number], cs: Corps[]): SeaWay | null => {
    const most = lost(x) ? 1 : SEA_FAR;
    let best: SeaWay | null = null;
    for (const c of cs) {
      if (!roomForAll(g, g.regions[x.f.region], [...x.f.coming, ...x.send.map((w) => w.c), c])) continue;
      const w = wayTo(c, x.f.region);
      if (w && w.months <= most && (!best || w.months < best.months)) best = w;
    }
    return best;
  };
  // (Those the ships of this month and the next can take aboard: an order over the sea waits two months for a ship, and then ends.)
  let left = all.filter(fights).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id), room = ships + lift;
  // His own fights share them out, the thinnest place first, one corps at a time.
  const given = new Set<(typeof places)[number]>();
  for (let more = true; more && left.length && room > 0;) {
    more = false;
    for (const x of places.filter((y) => y.own && !given.has(y) && y.send.length < SEA_MOST && (y.foot || want(y) > SEA_WANT)).sort((a, b) => want(b) - want(a) || a.f.region - b.f.region)) {
      const best = first(x, left);
      if (!best) continue;
      x.send.push(best); left = left.filter((c) => c !== best.c); room--; more = true;
      break;
    }
    // (The newcomer's night of 26 December 2026: America's one press took a corps out of Wales for Aparri, which nobody held, with four Japanese
    // corps beside it. A place that would fall with all who can come as well gets nobody, and the next in need may have them.)
    if (!more) for (const x of places) if (x.own && x.send.length && !stood(x) && x.f.weight > SEA_LOST * weigh([...x.f.held.filter((c) => c.kind !== 'fort'), ...x.f.coming, ...x.send.map((w) => w.c)])) {
      left = [...left, ...x.send.map((w) => w.c)]; room += x.send.length; x.send = []; given.add(x); more = true;
    }
  }
  // An ally's front takes a force or nobody: where the enemy is strongest first, one place filled before the next, and
  // no lone corps halfway round the world. (America in September 1943 was offered seven corps for five places, four of
  // them one corps each in China and the Sudan.)
  const theirs = places.filter((x) => !x.own && want(x) > SEA_WANT).sort((a, b) => b.f.weight - a.f.weight || a.f.region - b.f.region);
  let opened = 0;
  for (const x of theirs) {
    if (opened >= SEA_ALLIES || left.length < SEA_FORCE || room < SEA_FORCE) break;
    let rest = left;
    while (x.send.length < Math.min(SEA_MOST, room) && want(x) > SEA_WANT) {
      const best = first(x, rest);
      if (!best) break;
      x.send.push(best); rest = rest.filter((c) => c !== best.c);
    }
    if (x.send.length < SEA_FORCE) { x.send = []; continue; }
    left = rest; room -= x.send.length; opened++;
  }
  const goals: SeaGoal[] = places.filter((x) => x.send.length).map((x) => ({
    front: x.f, own: x.own, ...(x.foot ? { foothold: true as const } : {}), send: x.send.sort((a, b) => a.months - b.months || a.c.id - b.c.id),
    first: Math.min(...x.send.map((w) => w.months)), last: Math.max(...x.send.map((w) => w.months)), risk: Math.max(...x.send.map((w) => w.way.risk)),
  }));
  // (Where the front takes less than half of what the ships carry, the rest of them take an idle army nearer the enemy.)
  const gone = new Set(goals.flatMap((x) => x.send.map((w) => w.c)));
  const { idle, poised } = apart(g, me, plan);
  if (gone.size * 2 < lift) {
    // (Those that wait on a quay for their ship already have the places of the month to come.)
    const free = room - g.corps.filter((c) => !c.dead && c.nat === me && waitsForShips(g, c)).length;
    for (const x of gatherAt(g, me, idle.filter((c) => !gone.has(c)), free, wayTo, monthsTo)) { goals.push(x); for (const w of x.send) gone.add(w.c); }
  }
  return { goals, all, left: all.filter((c) => !gone.has(c)), idle, poised, ships, lift };
}

/**
 * The corps no road leads from to any front, on a coast or inland, and those with a road too long to be sent on (`far`, `late`). (The
 * newcomer's playtest of 26 December 2026: Germany gave in, and of America's army in Europe 28 corps had a road to a front
 * of the Soviet Union's on the Amur, more than six months away. So they "waited in the rear" for good, with ships in every harbour.)
 */
const farOf = (plan: ReservePlan): Corps[] => [...plan.now.stays.filter((x) => x.why === 'sea' || x.why === 'cut').flatMap((x) => x.corps), ...plan.far, ...plan.late].filter(fights);
/** His side's harbours by the seas they stand on, his own before an ally's: those on the same seas reach the same shores, so one search answers for all of them. */
function harbours(g: Game, me: string): Region[][] {
  const by = new Map<string, Region[]>();
  for (const r of g.regions) if (r.port && r.seas.length && allied(g, me, r.ctrl)) { const k = r.seas.join(); by.set(k, [...(by.get(k) ?? []), r]); }
  return [...by.values()].map((ports) => ports.sort((a, b) => Number(b.ctrl === me) - Number(a.ctrl === me) || a.id - b.id));
}
/**
 * The provinces of his side within SEA_FACES of a harbour from which a shore of the enemy can be reached, at whatever risk:
 * an army there guards the water between, or waits for it to be cleared. (Britain, November 1940: "25 of your 33 divisions
 * stand where no enemy is, most of them in Kent, London and Hampshire", and one press shipped nine corps to Iceland.)
 */
function facing(g: Game, me: string): Uint8Array {
  const out = new Uint8Array(g.regions.length), foes = foeShores(g, me);
  let edge = harbours(g, me).filter((ports) => { const ways = seaSearch(g, me, ports[0], { max: NAVY.landing.range }); return foes.some((r) => !!seaPathTo(ways, r)); }).flat().map((r) => r.id);
  for (const j of edge) out[j] = 1;
  for (let n = 0; n < SEA_FACES; n++) {
    const next: number[] = [];
    for (const i of edge) for (const j of g.regions[i].nb) if (!out[j] && allied(g, me, g.regions[j].ctrl)) { out[j] = 1; next.push(j); }
    edge = next;
  }
  return out;
}
/** The idle of them, with no enemy across the water from where they stand either, and the poised, who have one. */
function apart(g: Game, me: string, plan: ReservePlan): { idle: Corps[]; poised: Corps[] } {
  const cs = farOf(plan);
  if (cs.length < SEA_IDLE) return { idle: [], poised: [] };
  const near = facing(g, me);
  return { idle: cs.filter((c) => !near[c.reg]), poised: cs.filter((c) => !!near[c.reg]) };
}
/** Where an army no front has a use for would gather, for a landing after it (SEA_IDLE); nowhere if it stands well already, or no harbour is in reach. `months`: the same way as `wayTo`, by the look at the map alone. */
function gatherAt(g: Game, me: string, idle: Corps[], room: number, wayTo: (c: Corps, to: number) => SeaWay | null, months: (c: Corps, to: number) => number | undefined): SeaGoal[] {
  if (idle.length < SEA_IDLE || room < SEA_FORCE) return [];
  const foes = foeShores(g, me), wanted = new Set<number>(), worth = new Map(foes.map((r) => [r.id, pull(g, r, wanted)] as const)), fed = g.supply[me];
  const open = (r: Region): boolean => !harbourShut(g, me, r) && (!fed || !!fed[r.id]) && !r.nb.some((j) => atWar(g, me, g.regions[j].ctrl));
  // (America in January 1943, its next aim Rome and Sardinia just taken: the page sent four corps from Virginia to an island off
  // Sumatra, three months away, for the 21 shores in reach of it.) The harbours a landing could bring nearer to his aim come first.
  const aim = aimAtWar(g);
  const from = harbours(g, me).map((ports) => ports.filter(open)).filter((ports) => ports.length).map((ports) => {
    const ways = seaSearch(g, me, ports[0], { max: NAVY.landing.range });
    const shores = foes.filter((r) => { const path = seaPathTo(ways, r); return !!path && landingRisk(g, me, path, r) < SHORE_RISK; }).sort((a, b) => worth.get(b.id)! - worth.get(a.id)! || a.id - b.id);
    return { ports, shores, worth: shores.reduce((n, r) => n + worth.get(r.id)!, 0), aims: aim >= 0 && shores.some((r) => aimFar(g, aim, r.id) <= AIM_NEAR) };
  }).filter((x) => x.shores.length).sort((a, b) => Number(b.aims) - Number(a.aims) || b.worth - a.worth || a.ports[0].id - b.ports[0].id);
  if (!from.length) return [];
  // (Those on a quay with half as much in reach as the best have come far enough: what they need is the landing itself.)
  const most = Math.max(...from.map((x) => x.worth)), good = from.filter((x) => x.aims || x.worth >= most / 2), near = new Set(good.flatMap((x) => x.ports.map((r) => r.id)));
  let far = idle.filter((c) => !near.has(c.reg));
  if (far.length < SEA_IDLE) return [];
  const out: SeaGoal[] = [];
  // (A second harbour is one of the good ones: from Vinh, five months away, one shore was in reach, and seven from Sakhalin.)
  for (const x of from.slice(0, SEA_LOOKED)) for (const r of x.ports.slice(0, 3)) {
    if (out.length >= SEA_CAMPS || out.length && !good.includes(x) || room < SEA_FORCE || far.length < SEA_FORCE) return out;
    // (Those that are there first, and of those the strongest.)
    const send: SeaWay[] = [], soon = far.map((c) => ({ c, n: months(c, r.id) ?? Infinity })).filter((y) => y.n <= SEA_CAMP_FAR).sort((a, b) => a.n - b.n || b.c.divs * b.c.str - a.c.divs * a.c.str || a.c.id - b.c.id);
    for (const { c } of soon) {
      if (send.length >= room || !roomForAll(g, r, [...send.map((w) => w.c), c])) break;
      const w = wayTo(c, r.id);
      if (w && w.months <= SEA_CAMP_FAR) send.push(w);
    }
    if (send.length < SEA_FORCE) continue;
    send.sort((a, b) => a.months - b.months || a.c.id - b.c.id);
    const went = new Set(send.map((w) => w.c)), held = r.units.filter((u) => !u.dead && allied(g, u.nat, me));
    out.push({ front: { region: r.id, war: false, foes: 0, weight: 0, dark: false, held, coming: [] }, own: true, send, first: send[0].months, last: send[send.length - 1].months, risk: Math.max(...send.map((w) => w.way.risk)), gather: x.shores.map((y) => y.id) });
    far = far.filter((c) => !went.has(c));
    room -= send.length;
    break;
  }
  return out;
}

/** Orders the plan, or the part of it for one place: with no place named, his own fights only. Who set out, and who could not and why. */
export function sendSea(g: Game, plan: SeaReserves, only = -1): { went: SeaWay[]; goals: SeaGoal[]; stayed: { c: Corps; why: string }[] } {
  const went: SeaWay[] = [], goals: SeaGoal[] = [], stayed: { c: Corps; why: string }[] = [];
  for (const goal of plan.goals) {
    if (only >= 0 ? goal.front.region !== only : !goal.own) continue;
    const send: SeaWay[] = [];
    for (const x of goal.send) {
      const done = orderSeaMarch(g, x.c, goal.front.region);
      if (done.why || (!done.kept && !done.moved)) stayed.push({ c: x.c, why: done.why || 'the way is closed' });
      else { if (goal.gather) gatherHere(g, x.c, goal.front.region, Math.max(done.kept ? 1 : 0, done.months)); else if (goal.own) forTheFront(g, x.c); send.push({ ...x, months: done.kept ? Math.max(1, done.months) : 0 }); }
    }
    went.push(...send);
    if (send.length) goals.push({ ...goal, send });
  }
  return { went, goals, stayed };
}
