// The reserves only ships can bring to the front (release 2, the campaign's seventh round). MOVE THE ARMY sends the corps
// that wait in the rear to the thinnest places at the front, by road (reserves.ts). For a country behind the sea it ended
// in a line: "9 corps need ships, since no road leads from there to the front" (Britain, September 1942), "13 corps need
// ships" (America, September 1943), and each of them was the player's to pick up, one harbour at a time.
//
//   planSea     which of them his ships could take to a place at the front that is short of troops, by which harbours, how
//               long it takes and how safe the crossing is;
//   sendSea     the orders: to each corps the one order over the sea that a click on the map gives (marches.ts
//               orderSeaMarch): by road to the harbour, by ship as soon as one is free, and on by road.
//
// The player's own, as reserves.ts is: no computer country reads it and nothing is ordered that he has not pressed for.
import { skyKept, skyReadingKept } from './air';
import { fights, roomForAll } from './game';
import { farGround, orderSeaMarch } from './marches';
import { liftLeft, seaKept, seaReadingKept } from './navy';
import type { FrontPlace, ReservePlan, Reserves } from './reserves';
import { seaMarchTo, seaMarches, type SeaMarch } from './seamarch';
import type { Corps, Game } from './types';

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
/** The most corps one press brings over the sea to one place. */
export const SEA_MOST = 3;
/** The fewest it brings to a front where none of his own troops stand, and the most such fronts it offers. */
export const SEA_FORCE = 2, SEA_ALLIES = 3;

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
}
export interface SeaReserves {
  goals: SeaGoal[];
  /** The corps that only ships can move, and those of them no place is found for. */
  all: Corps[]; left: Corps[];
  /** Corps his ships can still carry this month, and in a whole month. */
  ships: number; lift: number;
}

const weigh = (cs: readonly Corps[]): number => cs.reduce((n, c) => n + (fights(c) || c.kind === 'fort' ? c.divs * c.str : 0), 0);
const kept = new WeakMap<Reserves, { key: string; now: SeaReserves }>();
/** What a crossing turns on beside what the plan by road was read from: the ships left, and the switches that open or shut a harbour. */
const keyOf = (g: Game, ships: number): string => `${ships}|${g.flags.neutralports}|${g.flags.secondwave}|${g.flags.berths}`;

/** Who would go over the sea, and where, before anything is ordered; null where nobody waits for ships. `plan`: the page's plan by road, whose corps count as there. */
export function planSea(g: Game, plan: ReservePlan | null): SeaReserves | null {
  const me = g.human, all = plan?.now.stays.filter((x) => x.why === 'sea').flatMap((x) => x.corps) ?? [];
  if (!plan || !me || !all.length || plan.now.eve) return null;
  const ships = liftLeft(g, me), lift = g.nations[me].sealift, key = keyOf(g, ships), had = kept.get(plan.now);
  if (had && had.key === key) return had.now;
  // (Nothing moves while it reads: each sea and the air over it are reckoned once.)
  const now = lift > 0 ? seaReadingKept(g, seaKept(), () => skyReadingKept(g, skyKept(), () => shareSea(g, me, plan, all, ships, lift))) : { goals: [], all, left: all, ships, lift };
  kept.set(plan.now, { key, now });
  return now;
}

function shareSea(g: Game, me: string, plan: ReservePlan, all: Corps[], ships: number, lift: number): SeaReserves {
  const road = new Map(plan.goals.map((x) => [x.front.region, x.send.map((w) => w.c)] as const));
  const mine = (f: FrontPlace): boolean => g.regions[f.region].ctrl === me || [...f.held, ...f.coming].some((c) => c.nat === me && c.kind !== 'fort');
  // (Nor to a place his supplies do not reach: find 33 of the playtest of 25 December 2026, one corps shipped to Atjeh, out of
  // supply the month it landed and gone the next.)
  const fed = g.supply[me];
  const places = plan.now.fronts.filter((f) => f.war && !f.coast && f.weight > 0 && (!fed || !!fed[f.region])).map((f) => ({ f: { ...f, coming: [...f.coming, ...(road.get(f.region) ?? [])] }, own: mine(f), send: [] as SeaWay[] }));
  const want = (x: (typeof places)[number]): number => x.f.weight / (weigh(x.f.held) + weigh(x.f.coming) + weigh(x.send.map((w) => w.c)) + 1);
  // (One look at the map for corps of one kind in one place: what the ships can do for one they can do for the next.)
  const looks = new Map<string, { ground: ReturnType<typeof farGround>; months: Map<number, number>; ways: Map<number, SeaMarch | null> }>();
  const look = (c: Corps): NonNullable<ReturnType<typeof looks.get>> => {
    const key = `${c.reg}|${c.kind}|${c.ap}`;
    let l = looks.get(key);
    if (!l) { const ground = farGround(g, c); looks.set(key, (l = { ground, months: seaMarches(g, c, ground), ways: new Map() })); }
    return l;
  };
  const wayTo = (c: Corps, to: number): SeaWay | null => {
    const l = look(c), n = l.months.get(to);
    if (n === undefined || n > SEA_FAR) return null;
    let way = l.ways.get(to);
    if (way === undefined) l.ways.set(to, (way = seaMarchTo(g, c, to, l.ground)));
    return way && way.risk < SEA_SAFE ? { c, way, months: way.arrives } : null;
  };
  /** Whether the place would fall before a corps that takes longer than a month could stand in it (SEA_LOST). */
  const lost = (x: (typeof places)[number]): boolean => x.f.weight > SEA_LOST * (weigh(x.f.held.filter((c) => c.kind !== 'fort')) + weigh(x.f.coming));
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
  for (let more = true; more && left.length && room > 0;) {
    more = false;
    for (const x of places.filter((y) => y.own && y.send.length < SEA_MOST && want(y) > SEA_WANT).sort((a, b) => want(b) - want(a) || a.f.region - b.f.region)) {
      const best = first(x, left);
      if (!best) continue;
      x.send.push(best); left = left.filter((c) => c !== best.c); room--; more = true;
      break;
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
  const goals = places.filter((x) => x.send.length).map((x) => ({
    front: x.f, own: x.own, send: x.send.sort((a, b) => a.months - b.months || a.c.id - b.c.id),
    first: Math.min(...x.send.map((w) => w.months)), last: Math.max(...x.send.map((w) => w.months)), risk: Math.max(...x.send.map((w) => w.way.risk)),
  }));
  const gone = new Set(goals.flatMap((x) => x.send.map((w) => w.c)));
  return { goals, all, left: all.filter((c) => !gone.has(c)), ships, lift };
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
      else send.push({ ...x, months: done.kept ? Math.max(1, done.months) : 0 });
    }
    went.push(...send);
    if (send.length) goals.push({ ...goal, send });
  }
  return { went, goals, stayed };
}
