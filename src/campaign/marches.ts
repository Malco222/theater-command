/**
 * Marches that carry on (Version 82; the design director's rulings 87 and 93, on Brian's ask of 2026-11-16: "if you
 * click on place to move for a unit but they are out of moves, then it will wait to the next turn and auto move
 * there").
 *
 * A march to friendly ground too far for this month, or ordered of an army with no moves left, is a standing order:
 * the corps goes as far as it can at once and on again as each of the player's months opens, until it arrives. It is
 * a player's order only: no computer country uses it, so no war that nobody plays can move.
 *
 * The rules for it:
 * - friendly ground only: a kept march never attacks, never enters a neutral or enemy ground, and crosses the sea only on
 *   an order given for it (below);
 * - the road is found again each month by the rules' own costs, so railways, rivers, mud and lost ground all count;
 * - its first leg always marches, whenever that is: an army with no moves left that is ordered back from the front
 *   goes as the next month opens, whatever the enemy has done in between (ruling 93);
 * - from the second leg on it halts only for news: the leg would end on ground the enemy he can see could strike
 *   now and could not when the order was given, or the army was attacked since its last leg, or the way is closed
 *   (there is no friendly road to the place any more);
 * - a march that ends always tells the player, and says why; any other order to the corps ends it.
 *
 * A march keeps its goal (release 2; the campaign playtest of 24 December 2026: one order sent 33 corps from France to
 * Warsaw, "about 3 months"; five months on 7 stood there and 26 stood in a line across Germany, each halted by a
 * province that was full and each with its order dropped):
 * - a province on the way that is full is a wait and never the end of the order: the corps goes round it where
 *   another friendly road has room and is no more than ROUND_MONTHS months longer, and where none is it marches up
 *   to the full province, stands there, keeps its goal and tries again as each month opens. (A corps that cannot
 *   move on for any other reason waits WAIT_MONTHS months, and then halts.)
 * - a place holds only so many corps. Where the goal has no room for a corps, it makes for the ground nearest the goal
 *   that has (the provinces beside it first), and its march ends there, told as an arrival: "IX Corps has arrived at
 *   Lodz, beside Warsaw: Warsaw has no room for it." The corps nearest the goal are given its room, and each
 *   month's places are given out afresh, so room that opens at the goal is taken by those still on the road.
 * - the head of a column marches first, so the corps behind it find the room it leaves;
 * - the month's news is one line for a goal's arrivals, one for the halts of an army, and one for all that wait, with
 *   the place where most of them stand and what is in their way (29 lines in his July 1941 before).
 *
 * One order over the sea (release 2; the same playtest, find 11: every army sent overseas took two orders and a month's
 * wait): a march ordered to friendly ground that no road leads to goes by road to a harbour, by ship to a port, and on by
 * road (seamarch.ts says which, how long, and in what words). It is a kept march in everything else. What is its own:
 * - in the harbour the corps goes aboard as the month opens, with its whole month before it, before any order of his is
 *   given that month; where no ship is free it waits and keeps its goal, SEA_WAIT months running, and then halts;
 * - it halts where the crossing has become dangerous since the order was given (the landing card's own mark for that);
 * - where its harbour or its port is lost, wrecked or beset it goes by another if there is one, and halts if there is none.
 *
 * One order for both interfaces, kept with the saved game in these flags:
 *   march:ID            where it is bound, as the region's id + 1
 *   marchRep:ID         the last battle report there was when it last marched (a later one with it in is an attack)
 *   marchWait:ID        the months running it has waited where it stands (1 in a save from before 24 December 2026)
 *   marchLegs:ID        the legs it has marched (0: not yet set off)
 *   marchAt:ID          the month the order was given
 *   marchAs:ID          how it stood when the march last left it (see settleMarches)
 *   marchStaff:ID       1 for a march his staff chose the place of, at one press for many (reserves.ts)
 *   marchWar:ID         1 for one of those to a place with an enemy near it: with none left near, it ends (warGone)
 *   marchSea:ID         for an order over the sea, until it is over the water: 1, or 2 where it was given knowing that the
 *                       crossing is dangerous; with marchQuay:ID and marchPort:ID, its harbour and its port (id + 1)
 *   hot:MONTH           1 once that month's reach is written down, and
 *   hot:MONTH:REGION    1 for each friendly province the visible enemy's reach covered in that month
 * A march without marchLegs and marchAt (one kept before ruling 93) is read as past its first leg, with nothing
 * known to have been covered when it was ordered.
 *
 * What an interface calls:
 *   planMarch(g, c, to)      before an order: can a march be kept there, how long, the road, and the pointer's line
 *   orderMarch(g, c, to)     the order
 *   planSeaMarch, orderSeaMarch   the same for a place over the water, where planMarch finds no road
 *   marchState(g, c)         for a corps on a march: where it is bound and about how many months are left
 *   forgetMarch(g, ids)      as any other order is given to those corps (or settleMarches as the month is handed over)
 *   advanceMarches(g)        as the player's month opens
 */
import { hashString } from '../core/rng';
import { garrisonLine } from './armies';
import { lookAt } from './look';
import { allied, atWar, ensureSupply, hasRoom, headline, hostileUnits, manyName, placeName, roomForAll } from './game';
import { crossingOf, noCrossing, riverName, type Crossing } from './rivers';
import { roadsFor } from './roadsteps';
import { SEA_DANGER, SEA_WAIT, countMonths, seaMarchTo, seaMarchWords, seaShut, type SeaMarch } from './seamarch';
import { liftLeft } from './navy';
import { canOrder, humanUp, onEve, orderMove, orderShip, reach, sight, type Reach } from './turn';
import type { Corps, Game } from './types';

const key = (id: number): string => `march:${id}`;
/** Where a corps is marching to on a standing order, or -1. */
export const marchOf = (g: Game, c: Corps): number => { const v = g.flags[key(c.id)]; return v !== undefined && v > 0 ? v - 1 : -1; };
/** True for a corps under an order over the sea that is not on the water yet: it holds a place on the ships. */
export const waitsForShips = (g: Game, c: Corps): boolean => marchOf(g, c) >= 0 && g.flags[`marchSea:${c.id}`] !== undefined;
/** Ends the standing marches of these corps, without a word. */
export function forgetMarch(g: Game, ids: number[]): void {
  for (const id of ids) for (const k of ['march', 'marchRep', 'marchWait', 'marchAs', 'marchLegs', 'marchAt', 'marchSea', 'marchQuay', 'marchPort', 'marchStaff', 'marchWar']) delete g.flags[`${k}:${id}`];
}
/** True for a march his staff ordered at a press of SEND (reserves.ts), and not he himself for that corps: a good attack on its way may take it along (goodattacks.ts). */
export const staffMarch = (g: Game, c: Corps): boolean => marchOf(g, c) >= 0 && g.flags[`marchStaff:${c.id}`] === 1;
/** Within so many provinces of a place, going by land, an enemy still makes it a place at the front. */
export const FRONT_NEAR = 3;
/** Whether ground of an enemy of theirs lies within FRONT_NEAR provinces of a place. */
function foeNear(g: Game, nat: string, to: number): boolean {
  const seen = new Set<number>([to]);
  let ring = [to];
  for (let n = 0; n < FRONT_NEAR && ring.length; n++) {
    const next: number[] = [];
    for (const i of ring) for (const j of g.regions[i].nb) if (!seen.has(j)) { if (atWar(g, nat, g.regions[j].ctrl)) return true; seen.add(j); next.push(j); }
    ring = next;
  }
  return false;
}
/** Notes that a march his staff chose goes to the front, so that it ends when the front there is gone. A place with no enemy near it is no such place: a border at peace, a harbour to gather in. */
export function forTheFront(g: Game, c: Corps): void { const to = marchOf(g, c); if (to >= 0 && foeNear(g, c.nat, to)) g.flags[`marchWar:${c.id}`] = 1; }
/**
 * True for a march his staff sent to the front when nothing of the enemy is left near the place: the country there has given in, or
 * the front has moved far on. (The newcomer's night of 26 December 2026: Germany gave in in November 1944, and ten American corps
 * went on for up to eight months to Oslo, Stettin and Liege with Japan the only enemy left.)
 */
const warGone = (g: Game, c: Corps, to: number): boolean => g.flags[`marchWar:${c.id}`] === 1 && !foeNear(g, c.nat, to);
const friendlyTo = (g: Game, c: Corps, id: number): boolean => { const r = g.regions[id]; return !!r && allied(g, c.nat, r.ctrl); };
const lastReportId = (g: Game): number => (g.reports.length ? g.reports[g.reports.length - 1].id : 0);
/**
 * How a corps stands, as a number: any order that sends it somewhere or sets it to something else changes it (a
 * move, an attack, digging in, a job, a town's garrison, a joint army, leave). What it is to do if attacked does not.
 */
const standing = (c: Corps): number => hashString([c.reg, c.ap, c.fought, c.digs, c.job?.what, c.job?.reg, c.town, c.joint, c.leave, c.school].join('|')) + 1;

/**
 * Every province a corps could march to over friendly ground, however many months it took, by the rules' own cost
 * of each step (what a move pays, and what it cannot cross): the weeks it is off, and the province before it on the
 * cheapest way. `mended`: as it would be with every bridge standing.
 */
export function farGround(g: Game, c: Corps, shut?: (id: number) => boolean, mended = false): Map<number, { cost: number; prev: number }> {
  // (Speed, 26 December 2026: kept while a look at the war lasts, as turn.ts `reach` is. Nobody writes into it.)
  const L = shut ? null : lookAt(g);
  return L ? L.onceOf(c, `${mended ? 'far mended' : 'far'} ${c.reg}`, () => farNow(g, c, undefined, mended)) : farNow(g, c, shut, mended);
}
function farNow(g: Game, c: Corps, shut?: (id: number) => boolean, mended = false): Map<number, { cost: number; prev: number }> {
  // (`shut`: provinces the road may not use, for a march that looks for a way round the ones that are full.)
  // (Speed, 26 December 2026: reckoned in plain rows by province, the nearest next from a heap, and written into the map at
  // the end. Of those equally near the one found first goes on first: which of two roads of one length is taken hangs on it.)
  const n = g.regions.length, costs = new Float64Array(n).fill(Infinity), prevs = new Int32Array(n), at = new Int32Array(n), done = new Uint8Array(n);
  const found = [c.reg], heap: number[] = [], dues: number[] = [], steps = roadsFor(g, c, mended);
  const sooner = (id: number, due: number, k: number): boolean => due < dues[k] || (due === dues[k] && at[id] < at[heap[k]]);
  const push = (id: number, due: number): void => {
    let k = heap.length;
    heap.push(id); dues.push(due);
    while (k > 0) { const up = (k - 1) >> 1; if (!sooner(id, due, up)) break; heap[k] = heap[up]; dues[k] = dues[up]; k = up; }
    heap[k] = id; dues[k] = due;
  };
  const pop = (): number => {
    const top = heap[0], id = heap.pop()!, due = dues.pop()!, m = heap.length;
    if (!m) return top;
    let k = 0;
    for (;;) {
      let l = 2 * k + 1;
      if (l >= m) break;
      if (l + 1 < m && sooner(heap[l + 1], dues[l + 1], l)) l++;
      if (sooner(id, due, l)) break;
      heap[k] = heap[l]; dues[k] = dues[l]; k = l;
    }
    heap[k] = id; dues[k] = due;
    return top;
  };
  costs[c.reg] = 0; prevs[c.reg] = -1;
  push(c.reg, 0);
  for (let count = 0; heap.length && count < 900;) {
    const a = pop();
    if (done[a]) continue;
    done[a] = 1; count++;
    const ca = costs[a], row = steps(a);
    for (let k = 0; k < row.length; k += 2) {
      const j = row[k], cost = ca + row[k + 1];
      if (done[j] || costs[j] <= cost || shut?.(j)) continue;
      if (costs[j] === Infinity) { at[j] = found.length; found.push(j); }
      costs[j] = cost; prevs[j] = a;
      push(j, cost);
    }
  }
  const out = new Map<number, { cost: number; prev: number }>();
  for (const id of found) out.set(id, { cost: costs[id], prev: prevs[id] });
  return out;
}

/** The road over friendly ground from where a corps stands to a place, the place itself last, and the weeks it costs; null if there is none. */
export function farRoad(g: Game, c: Corps, to: number): { road: number[]; cost: number } | null {
  return roadOver(g, c, to, () => farGround(g, c));
}

/** The corps' farGround, asked for only when it is needed: worked out once and kept while nothing in the war changes. */
export type GroundOf = () => Map<number, { cost: number; prev: number }>;

/** farRoad, over the corps' farGround as given. */
function roadOver(g: Game, c: Corps, to: number, groundOf: GroundOf): { road: number[]; cost: number } | null {
  if (to === c.reg || !friendlyTo(g, c, to)) return null;
  const ground = groundOf();
  const end = ground.get(to);
  if (!end) return null;
  const road: number[] = [];
  for (let at = to; at !== c.reg && at >= 0; at = ground.get(at)!.prev) road.unshift(at);
  return { road, cost: end.cost };
}

/** About how many months a march of so many weeks takes this corps, from the month it sets off. */
export const marchMonths = (c: Corps, cost: number): number => Math.max(1, Math.ceil(cost / Math.max(1, c.apMax ?? 4)));
/** "about a month", "about 3 months". */
export const aboutMonths = (n: number): string => (n === 1 ? 'about a month' : `about ${n} months`);

/** The leg of its road a corps can cover this month: the provinces it would pass through, the last the one it stops in. Empty if it cannot move along it. */
function marchLeg(g: Game, c: Corps, road: number[]): number[] {
  const m = reach(g, c);
  let far = -1;
  for (let i = 0; i < road.length; i++) { const r = m.get(road[i]); if (r && !r.attack) far = i; }
  if (far < 0) return [];
  const path: number[] = [];
  for (let at = road[far]; at !== c.reg && at >= 0; at = m.get(at)!.prev) path.unshift(at);
  return path;
}

/**
 * How many provinces lie between each province and the nearest of the places asked about, going as a march goes (from
 * a province to one beside it, `nb`); a province no march could ever come from keeps a number larger than any month.
 */
function hopsTo(g: Game, asked: Iterable<number>): Int32Array {
  const n = g.regions.length;
  const hops = new Int32Array(n).fill(1 << 30);
  // (the roads as they are walked, read backwards from the places asked about: `nb` is not taken to run both ways. Those
  // that lead to a province lie side by side in `back`, from `at` of it to `at` of the next.)
  const at = new Int32Array(n + 2);
  for (const r of g.regions) for (const j of r.nb) if (j >= 0 && j < n) at[j + 2]++;
  for (let i = 2; i < n + 2; i++) at[i] += at[i - 1];
  const back = new Int32Array(at[n + 1]);
  for (const r of g.regions) for (const j of r.nb) if (j >= 0 && j < n) back[at[j + 1]++] = r.id;
  let open: number[] = [];
  for (const id of asked) if (id >= 0 && id < n && hops[id] !== 0) { hops[id] = 0; open.push(id); }
  for (let d = 1; open.length; d++) {
    const next: number[] = [];
    for (const a of open) for (let i = at[a]; i < at[a + 1]; i++) { const j = back[i]; if (hops[j] > d) { hops[j] = d; next.push(j); } }
    open = next;
  }
  return hops;
}

/**
 * How far the enemy corps the player can see could strike next month, were each of them fresh: the ground it could
 * march onto, and the ground beside any place it could reach with a week still in hand. Kept to the ground that
 * matters to the asker. It reads the game and leaves it as it was.
 *
 * (Speed, 25 December 2026.) `asked`: the only places the asker will look up in the answer. Where it is given, an
 * enemy corps too far from every one of them to come near within its month is passed over, its reach never worked
 * out, and the answer is whole for those places and may lack others. For those places nothing differs. It rests on
 * one thing: a march step never costs less than one week of a corps' month (moveCost: the road's 1 or the arm's own
 * pace, and everything after that is added), and no step is begun without something of the month in hand (reach). So
 * a corps with A weeks ends within A provinces of where it stands, rounded up, an attack is next door, and the
 * ground beside what it reaches with a week in hand lies within A as well. tests/waste-enemy-reach.test.ts holds
 * both: the least step, and the same answer with and without `asked` through played months. A rule that ever takes
 * something off a march step has to leave `asked` out here, or count the steps anew. The same holds for every place on
 * the way: with A weeks left at a province more than A from all of them, nothing past it can matter, so reach is handed
 * the distances and turns back there.
 */
export function enemyReach(g: Game, matters: (id: number) => boolean, asked?: Iterable<number>): Set<number> {
  const danger = new Set<number>();
  const me = g.human;
  if (!me) return danger;
  const seen = sight(g);
  const hops = asked ? hopsTo(g, asked) : null;
  for (const e of g.corps) {
    if (e.dead || e.kind === 'fort' || !(seen[e.reg] > 0) || !atWar(g, e.nat, me)) continue;
    const had = e.ap;
    const fresh = Math.max(e.ap, e.apMax ?? e.ap);
    if (hops && hops[e.reg] > Math.ceil(fresh)) continue;
    e.ap = fresh;
    try {
      for (const [id, r] of reach(g, e, hops ?? undefined)) {
        if (id !== e.reg && matters(id)) danger.add(id);
        if (!r.attack && e.ap - r.cost >= 1) {
          for (const j of g.regions[id].nb) if (atWar(g, e.nat, g.regions[j].ctrl) && matters(j)) danger.add(j);
        }
      }
    } finally { e.ap = had; }
  }
  return danger;
}

/** The player's own and his allies' ground: where a kept march can be, and so the ground whose danger matters to one. */
const ourGround = (g: Game) => (id: number): boolean => { const r = g.regions[id]; return !!g.human && (r.ctrl === g.human || allied(g, r.ctrl, g.human)); };

/** Writes down, once a month, the friendly ground the visible enemy's reach covers: what a march ordered this month was ordered in the knowledge of. */
function keepHot(g: Game): void {
  if (g.flags[`hot:${g.turn}`]) return;
  g.flags[`hot:${g.turn}`] = 1;
  for (const id of enemyReach(g, ourGround(g))) g.flags[`hot:${g.turn}:${id}`] = 1;
}
/** True if the enemy's reach covered a province when this march was ordered. */
const wasHot = (g: Game, id: number, reg: number): boolean => { const at = g.flags[`marchAt:${id}`]; return at !== undefined && g.flags[`hot:${at}:${reg}`] === 1; };
/** Drops the reach of every month no march was ordered in. */
function sweepHot(g: Game): void {
  const keys = Object.keys(g.flags);
  const live = new Set(keys.filter((k) => k.startsWith('marchAt:')).map((k) => g.flags[k]));
  for (const k of keys) if (k.startsWith('hot:') && !live.has(Number(k.split(':')[1]))) delete g.flags[k];
}

/**
 * The bridges that are down on the shortest road a corps on wheels or tracks would have to a friendly place with every
 * bridge standing, the first of them on its way; null where none is. (The playtest of 26 December 2026: Germany, February
 * 1942, fourteen corps of tanks and guns idle since May 1941 for the bridges over the Meuse, and the army page said that
 * they were "more than 6 months' march" from Sedan.) `ground`: that corps' own farGround with `mended`.
 */
export function bridgeInTheWay(g: Game, c: Corps, to: number, ground = farGround(g, c, undefined, true)): Crossing | null {
  let from = c.reg;
  for (const id of roadOver(g, c, to, () => ground)?.road ?? []) { if (noCrossing(g, c.kind, from, id)) return crossingOf(from, id); from = id; }
  return null;
}
const bridgesDown = (g: Game, c: Corps, to: number): string => {
  const x = bridgeInTheWay(g, c, to);
  return x ? `The bridges over the ${riverName(x)} between ${placeName(g.regions[x.a].name)} and ${placeName(g.regions[x.b].name)} are down, and no other road takes ${c.name} there. Engineers can rebuild them from either bank.` : '';
};

/** Why a march to a place cannot be kept for this corps, in one line; '' when it can. */
export function whyNotMarch(g: Game, c: Corps, to: number, groundOf: GroundOf = () => farGround(g, c)): string {
  const r = g.regions[to];
  if (!r || !g.human || !humanUp(g)) return 'No orders can be given now.';
  if (!canOrder(g, c)) return `${c.name} takes no orders this month.`;
  // A corps inside a town never has a move, so a march kept for it would never set off (Version 84.2.4): it is told to take the field.
  if (c.town !== undefined) return garrisonLine(g, [c]);
  if (onEve(g)) return 'On the eve of war every army stays where it is placed.';
  if (to === c.reg) return `${c.name} is there already.`;
  if (atWar(g, c.nat, r.ctrl)) return c.ap > 0 ? 'A march is never kept onto enemy ground: an attack is planned in the month it is made, with the odds in front of you.' : 'No moves left this month. An attack is planned in the month it is made.';
  if (!allied(g, c.nat, r.ctrl)) return 'A kept march goes through friendly ground only.';
  if (!roadOver(g, c, to, groundOf)) return bridgesDown(g, c, to) || `A kept march goes through friendly ground only, and there is no such road to ${r.name}.`;
  return '';
}

/** What the pointer says of a corps with no moves left, before anything else. */
export const NO_MOVES = 'No moves left this month.';

export interface MarchPlan {
  /** True when a march to the place can be ordered: made at once, or kept. */
  ok: boolean;
  /** True when the corps has no move left this month: a march ordered now sets off as the next month opens. */
  spent: boolean;
  /** True when the corps reaches the place this month by an ordinary move: nothing would be kept. */
  now: boolean;
  /** About how many months the march takes: from next month for a spent corps, this month counted otherwise. */
  months: number;
  /** The road, the place itself last; empty where there is none. */
  road: number[];
  /** What an order here would do, for the pointer, without the click that gives it ("IX Corps marches here from next month, about 2 months."); the reason where it cannot. */
  line: string;
}

/**
 * Before an order is given: can this corps be marched to that place on a standing order, about how long it would
 * take, and the line for the pointer. It reads the game and leaves it as it was.
 */
export function planMarch(g: Game, c: Corps, to: number, kept: { ground?: GroundOf; reach?: () => Map<number, Reach> } = {}): MarchPlan {
  const spent = c.ap <= 0;
  // The corps' ground is worked out once for the question and the road both (or handed in, by one asking of many places).
  let ground: Map<number, { cost: number; prev: number }> | null = null;
  const groundOf = kept.ground ?? (() => (ground ??= farGround(g, c)));
  const why = whyNotMarch(g, c, to, groundOf);
  if (why) return { ok: false, spent, now: false, months: 0, road: [], line: why };
  const way = roadOver(g, c, to, groundOf)!;
  const at = spent ? undefined : (kept.reach ? kept.reach() : reach(g, c)).get(to);
  if (at && !at.attack) return { ok: true, spent, now: true, months: 0, road: way.road, line: '' };
  const months = spent ? marchMonths(c, way.cost) : 1 + marchMonths(c, Math.max(1, way.cost - c.ap));
  const line = spent ? `${c.name} marches here from next month, ${aboutMonths(months)}.` : `${c.name} marches here over ${aboutMonths(months)}, going on by itself as each month opens.`;
  return { ok: true, spent, now: false, months, road: way.road, line };
}

/** For a corps on a standing march: where it is bound, about how many months it has still to go, and its road; null for any other. */
export function marchState(g: Game, c: Corps): { to: number; months: number; road: number[] } | null {
  const to = marchOf(g, c);
  if (to < 0 || !g.regions[to]) return null;
  // (An order over the sea that is not over the water yet: the road to the harbour, the port, and the road on.)
  if (g.flags[`marchSea:${c.id}`] !== undefined) {
    const ground = seaGround(g, c, to, farGround(g, c), 1, seaKept(g, c.id)), m = ground && seaNow(g, c, to, ground);
    if (m) return { to, months: Math.max(1, m.arrives), road: [...m.road, m.port, ...m.on] };
  }
  const way = farRoad(g, c, to);
  return { to, months: way ? marchMonths(c, way.cost) : 1, road: way ? way.road : [] };
}

export interface MarchOrder {
  /** True when the march is kept: the corps goes on as each month opens. */
  kept: boolean;
  /** Provinces it marched through at once. */
  moved: number;
  /** About how many months it has still to go. */
  months: number;
  /** Why no march was ordered, where none was. */
  why: string;
}

/**
 * Orders a march to friendly ground however far: the corps sets off at once with the moves it has, and the rest of
 * the road is kept as a standing order. With no moves left it sets off as the next month opens, to the province
 * next door as to any other. `staff`: his staff chose the place, at one press for many (staffMarch).
 */
export function orderMarch(g: Game, c: Corps, to: number, staff = false): MarchOrder {
  const why = whyNotMarch(g, c, to);
  if (why) return { kept: false, moved: 0, months: 0, why };
  forgetMarch(g, [c.id]);
  const way = farRoad(g, c, to)!;
  const leg = marchLeg(g, c, way.road);
  const moved = leg.length ? orderMove(g, c, leg[leg.length - 1]) : 0;
  if (c.reg === to) return { kept: false, moved, months: 0, why: '' };
  keepHot(g);
  g.flags[key(c.id)] = to + 1;
  g.flags[`marchRep:${c.id}`] = lastReportId(g);
  g.flags[`marchLegs:${c.id}`] = moved > 0 ? 1 : 0;
  g.flags[`marchAt:${c.id}`] = g.turn;
  g.flags[`marchAs:${c.id}`] = standing(c);
  if (staff) { g.flags[`marchStaff:${c.id}`] = 1; forTheFront(g, c); }
  const left = farRoad(g, c, to);
  return { kept: true, moved, months: left ? marchMonths(c, left.cost) : 1, why: '' };
}

/** The harbour and the port an order over the sea goes by, as the war keeps them. */
const seaKept = (g: Game, id: number): { quay: number; port: number } => ({ quay: (g.flags[`marchQuay:${id}`] ?? 0) - 1, port: (g.flags[`marchPort:${id}`] ?? 0) - 1 });
/** How a corps under an order over the sea would go on today: by the harbour and the port it was given for while they serve, else by the best there is. */
function seaNow(g: Game, c: Corps, to: number, ground: Map<number, { cost: number; prev: number }>): SeaMarch | null {
  const kept = seaKept(g, c.id);
  return (kept.quay >= 0 && kept.port >= 0 ? seaMarchTo(g, c, to, ground, kept) : null) ?? seaMarchTo(g, c, to, ground);
}

/** So many months sooner by ship than by road, and an order goes over the sea though a road leads there; one that is under way, a month. */
export const SEA_SPARES = 3;
/** The harbours such an order looks at lie within so many months of road. */
const QUAY_NEAR = 2;
/** Of the ground a corps can march over, what lies near enough for the harbour it sails from. */
export function nearGround(c: Corps, ground: Map<number, { cost: number; prev: number }>): Map<number, { cost: number; prev: number }> {
  const most = QUAY_NEAR * Math.max(1, c.apMax ?? 4);
  return new Map([...ground].filter(([, w]) => w.cost <= most));
}
/**
 * The ground an order over the sea to a place is read on, or null where the road is to be taken: all of it where no road leads there,
 * the near part of it where the ships are there so many months sooner. (The newcomer's playtest of 26 December 2026, America with
 * Germany beaten: nine corps shipped from Bergen, Oslo and Philadelphia for the Kuskokwim in Alaska put in at Guatemala City and
 * Eureka, and since a road leads on from there each walked it, eight months through Mexico and Canada, with the ships in harbour.)
 */
export function seaGround(g: Game, c: Corps, to: number, ground: Map<number, { cost: number; prev: number }>, spare = SEA_SPARES, kept?: { quay: number; port: number }): Map<number, { cost: number; prev: number }> | null {
  const road = ground.get(to);
  if (!road) return ground;
  const months = marchMonths(c, road.cost);
  if (months <= spare + 1 || (g.nations[c.nat]?.sealift ?? 0) <= 0) return null;
  const near = nearGround(c, ground);
  if (near.has(to)) return null;
  const way = (kept && kept.quay >= 0 && kept.port >= 0 ? seaMarchTo(g, c, to, near, kept) : null) ?? seaMarchTo(g, c, to, near);
  return way && way.risk < SEA_DANGER && countMonths(c, way.arrives) + spare <= months ? near : null;
}

/** One order over the sea before it is given: as planMarch, with the way itself. `now` where it is there this month. */
export interface SeaPlan extends MarchPlan { way: SeaMarch | null }

/**
 * (Release 2; the campaign playtest of 24 December 2026, find 11.) Before an order is given: can this corps be sent over
 * the sea to a friendly place on one order, and the whole way in words for the pointer. `ok` false, with no line, where a
 * road leads there in good time (seaGround) or no such order can be given: then what planMarch says of the place stands. Reads the game only.
 */
export function planSeaMarch(g: Game, c: Corps, to: number, groundOf: GroundOf = () => farGround(g, c)): SeaPlan {
  const no: SeaPlan = { ok: false, spent: c.ap <= 0, now: false, months: 0, road: [], line: '', way: null };
  if (!g.human || !humanUp(g) || !g.regions[to] || to === c.reg || !friendlyTo(g, c, to) || !canOrder(g, c) || c.town !== undefined || onEve(g)) return no;
  const on = seaGround(g, c, to, groundOf()), way = on && seaMarchTo(g, c, to, on);
  return way ? { ok: true, spent: c.ap <= 0, now: way.arrives <= 0, months: countMonths(c, way.arrives), road: [...way.road, way.port, ...way.on], line: seaMarchWords(g, c, to, way), way } : no;
}

/** Orders a corps over the sea to a friendly place: it sets off for the harbour, or sails, at once if it can, and the rest is kept as a standing march. `words`: the whole way, as it was planned; `path`: the provinces it went through at once, or the port it sailed to. */
export function orderSeaMarch(g: Game, c: Corps, to: number): MarchOrder & { words: string; path: number[] } {
  const p = planSeaMarch(g, c, to), m = p.way;
  if (!p.ok || !m) return { kept: false, moved: 0, months: 0, why: whyNotMarch(g, c, to), words: '', path: [] };
  forgetMarch(g, [c.id]);
  let moved = 0, path: number[] = [];
  if (m.sails <= 0) { if (orderShip(g, c, m.via)) { moved = 1; path = [m.via]; } }
  else if (m.road.length) { const leg = marchLeg(g, c, m.road); moved = leg.length ? orderMove(g, c, leg[leg.length - 1]) : 0; path = leg.slice(0, moved); }
  if (c.reg === to) return { kept: false, moved, months: 0, why: '', words: p.line, path };
  keepHot(g);
  g.flags[key(c.id)] = to + 1;
  g.flags[`marchRep:${c.id}`] = lastReportId(g);
  g.flags[`marchLegs:${c.id}`] = moved > 0 ? 1 : 0;
  g.flags[`marchAt:${c.id}`] = g.turn;
  if (seaGround(g, c, to, farGround(g, c), 1, { quay: c.reg === m.via ? c.reg : m.quay, port: m.port })) seaKeep(g, c, m, m.risk >= SEA_DANGER);
  g.flags[`marchAs:${c.id}`] = standing(c);
  return { kept: true, moved, months: Math.max(1, m.arrives), why: '', words: p.line, path };
}
/** Keeps an order over the sea that is not over the water yet, by this harbour and this port (after a voyage in stages, from where it stands). */
function seaKeep(g: Game, c: Corps, m: SeaMarch, known: boolean): void {
  g.flags[`marchSea:${c.id}`] = known ? 2 : 1;
  g.flags[`marchQuay:${c.id}`] = (c.reg === m.via ? c.reg : m.quay) + 1;
  g.flags[`marchPort:${c.id}`] = m.port + 1;
}

/**
 * As the player hands his month over: any other order to a corps ends its standing march. An order always leaves
 * the corps standing otherwise than the march left it (moved, spent, dug in, in a town, on a job), so that is the
 * test. An interface that calls forgetMarch as each order is given has no need of this; it does no harm there.
 */
export function settleMarches(g: Game): void {
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('march:')) continue;
    const id = Number(k.slice(6));
    const c = g.corps.find((x) => x.id === id && !x.dead);
    if (!c) { forgetMarch(g, [id]); continue; }
    const as = g.flags[`marchAs:${id}`];
    if (as !== undefined && as !== standing(c)) forgetMarch(g, [id]);
  }
  sweepHot(g);
}

/** Why a march ended: it arrived (at its goal, or as near to a full goal as there was room), the enemy's reach now covers its next halt, it was attacked, or the way is closed. */
export type MarchEnd = 'arrived' | 'enemy' | 'attacked' | 'closed';
/** One march that ended. `beside` is given where it ended short of a goal that was full: the goal. */
export interface MarchNews { note: string; region: number; corps: number; arrived: boolean; why: MarchEnd; beside?: number }
/** A line of the month's news about the marches: one for several corps where they share it. */
export interface MarchLine { note: string; region: number; corps: number[] }
/** A corps that keeps its goal and waits where it stands: where, where it is bound, and the full province in its way (-1 where it is something else). */
export interface MarchWait { corps: number; at: number; to: number; behind: number }

/** The months running a march waits where no full province is what stops it, before it halts with "the way is closed". */
export const WAIT_MONTHS = 3;
/** A wait before a full province is told in its first month, and again so many months after while it lasts. */
const WAIT_TOLD = 3;
/** How much longer than its cheapest road, in months of marching, the way round a full province may be for a march to take it. */
export const ROUND_MONTHS = 2;

/**
 * How many of these corps a place has room for as things stand, taking them in the order given: what an order to
 * march there can promise before it is given. A corps standing there already is not counted.
 */
export function roomAtGoal(g: Game, to: number, corps: readonly Corps[]): number {
  const r = g.regions[to];
  if (!r) return 0;
  const taken: Corps[] = [];
  for (const c of corps) if (c.reg !== to && roomForAll(g, r, [...taken, c])) taken.push(c);
  return taken.length;
}

/**
 * Where a corps bound for a goal makes for this month: the goal while it has room for it, else the friendly ground
 * nearest the goal that has, the provinces beside the goal first and of those the one the corps reaches soonest.
 * `spoken` is the room already given to the corps ahead of it this month. Its own province always has room for it,
 * so a corps never turns back to a place farther from the goal than it stands.
 */
function aimOf(g: Game, c: Corps, to: number, ground: Map<number, { cost: number; prev: number }>, spoken: Map<number, Corps[]>): { aim: number; rings: number } {
  const room = (id: number): boolean => id === c.reg || roomForAll(g, g.regions[id], [...(spoken.get(id) ?? []).filter((x) => x !== c), c]);
  if (room(to)) return { aim: to, rings: 0 };
  const seen = new Set<number>([to]);
  let ring = [to];
  for (let rings = 1; ring.length; rings++) {
    const next: number[] = [];
    for (const a of ring) for (const j of g.regions[a].nb) {
      if (seen.has(j)) continue;
      seen.add(j);
      if (friendlyTo(g, c, j) && !hostileUnits(g, g.regions[j], c.nat).length) next.push(j);
    }
    let best = -1, cost = Infinity;
    for (const j of next) { const w = ground.get(j); if (w && w.cost < cost && room(j)) { cost = w.cost; best = j; } }
    if (best >= 0) return { aim: best, rings };
    ring = next;
  }
  return { aim: c.reg, rings: 0 };
}

/** "5 at Lodz, 4 at Plock and 3 at Radom": the places of so many corps, the fullest first, three named at most. */
function placesOf(g: Game, regs: number[]): string {
  const n = new Map<number, number>();
  for (const r of regs) n.set(r, (n.get(r) ?? 0) + 1);
  const rows = [...n.entries()].sort((a, b) => b[1] - a[1]);
  const said = rows.slice(0, 3).map(([r, k]) => `${k} at ${g.regions[r].name}`);
  const rest = rows.slice(3).reduce((k, x) => k + x[1], 0);
  if (rest) said.push(`${rest} elsewhere`);
  return said.length > 1 ? `${said.slice(0, -1).join(', ')} and ${said[said.length - 1]}` : said[0] ?? '';
}

/**
 * "has" or "have" for one corps on the march, and its halt as a line. (The campaign playtest of 24 December 2026, second
 * look: "1st South African and 50th Divisions has halted at Mersa Matruh on its march to Agedabia".)
 */
const hasOf = (c: Corps): string => (manyName(c.name) ? 'have' : 'has');
const haltWords = (c: Corps, at: string, goal: string, one: string, many: string): string => (manyName(c.name)
  ? `${c.name} have halted at ${at} on their march to ${goal}: ${many}. They wait for orders.`
  : `${c.name} has halted at ${at} on its march to ${goal}: ${one}. It waits for orders.`);

/**
 * As the player's month opens: every corps with a standing march goes on, waits, or ends its march. Returns each
 * march that ended (with why, and the province to show), the provinces armies marched into, the month's lines about
 * them as the news has them (`told`: one for a goal's arrivals, one for an army's halt, one for all that wait), and
 * the corps that wait with their goal kept.
 */
export function advanceMarches(g: Game, keep = 0): { ended: MarchNews[]; went: number[]; told: MarchLine[]; waiting: MarchWait[] } {
  const ended: MarchNews[] = [], went: number[] = [], told: MarchLine[] = [], waiting: MarchWait[] = [];
  const me = g.human;
  if (!me || !humanUp(g) || onEve(g)) return { ended, went, told, waiting };
  const keys = Object.keys(g.flags).filter((k) => k.startsWith('march:'));
  if (!keys.length) return { ended, went, told, waiting };
  let danger: Set<number> | null = null;
  const struck = (reg: number): boolean => (danger ??= enemyReach(g, ourGround(g))).has(reg);
  // The marches there are, the nearest its goal first: the head of a column moves before the corps behind it, which
  // then find the room it left, and the corps nearest a goal are the ones given its room.
  const live: { id: number; c: Corps; to: number; ground: Map<number, { cost: number; prev: number }>; far: number; nth: number }[] = [];
  for (const k of keys) {
    const id = Number(k.slice(6)), c = g.corps.find((x) => x.id === id && !x.dead);
    const to = c ? marchOf(g, c) : -1;
    if (!c || to < 0 || !g.regions[to]) { forgetMarch(g, [id]); continue; } // (the corps is no more: there is nobody to tell of)
    let ground = farGround(g, c);
    // (An order over the sea whose goal a road leads to now is over the water, or has no need of it: a march like any other. But for
    // one that has put in on the way, on a coast from which the road is longer than the rest of the voyage: seaGround.)
    const quay = g.flags[`marchSea:${id}`] === undefined ? -1 : seaKept(g, id).quay;
    if (quay >= 0) ground = seaGround(g, c, to, ground, 1, seaKept(g, id)) ?? ground;
    if (quay >= 0 && ground.has(to)) for (const f of ['marchSea', 'marchQuay', 'marchPort']) delete g.flags[`${f}:${id}`];
    live.push({ id, c, to, ground, far: ground.get(to)?.cost ?? ground.get(quay)?.cost ?? 1e9, nth: live.length });
  }
  live.sort((a, b) => a.far - b.far || a.nth - b.nth);
  const spoken = new Map<number, Corps[]>();
  const arrived: { c: Corps; to: number }[] = [], near: { c: Corps; to: number; rings: number }[] = [];
  const halted: { c: Corps; at: number; to: number; why: MarchEnd; one: string; many: string }[] = [];
  // (Those his staff sent to a front that is gone.)
  const quiet: { c: Corps; to: number }[] = [], NO_FOE = 'no enemy is left near there';
  // (Those that stand in a harbour and wait there for a ship, or for room at the port they are bound for.)
  const ashore: { c: Corps; at: number; port: number; cause: string }[] = [];
  for (const { id, c, to, ground } of live) {
    const here = g.regions[c.reg].name, goal = g.regions[to].name;
    const end = (why: MarchEnd, note: string, region: number, beside?: number): void => {
      forgetMarch(g, [id]);
      ended.push({ note, region, corps: id, arrived: why === 'arrived', why, ...(beside === undefined ? {} : { beside }) });
    };
    const halt = (why: MarchEnd, because: string, ofMany = because): void => {
      end(why, haltWords(c, here, goal, because, ofMany), c.reg);
      halted.push({ c, at: c.reg, to, why, one: because, many: ofMany });
    };
    const arrive = (): void => { end('arrived', `${c.name} ${hasOf(c)} arrived at ${goal}.`, to); arrived.push({ c, to }); };
    // (Its march ends short of a goal that is full, on the nearest ground with room: an arrival, and told as one.)
    const settle = (rings: number): void => {
      const at = g.regions[c.reg].name;
      end('arrived', rings <= 1 ? `${c.name} ${hasOf(c)} arrived at ${at}, beside ${goal}: ${goal} has no room for ${manyName(c.name) ? 'them' : 'it'}.` : `${c.name} ${hasOf(c)} arrived at ${at}, as near to ${goal} as there is room.`, c.reg, to);
      near.push({ c, to, rings });
    };
    if (c.reg === to) { arrive(); continue; }
    if (warGone(g, c, to)) { end('closed', haltWords(c, here, goal, NO_FOE, NO_FOE), c.reg); quiet.push({ c, to }); continue; }
    if (!canOrder(g, c)) { halt('closed', 'the way is closed'); continue; }
    // Its first leg always marches. After that it halts for news: an attack on it since its last leg, or (below)
    // a next halt the enemy can strike now and could not when the order was given.
    const first = g.flags[`marchLegs:${id}`] === 0;
    const since = g.flags[`marchRep:${id}`] ?? 0;
    const attacked = g.reports.some((r) => r.id > since && [...r.attackers, ...r.defenders].some((u) => u.name === c.name && u.nat === c.nat));
    if (!first && attacked) { halt('attacked', 'it was attacked', 'they were attacked'); continue; }
    // (One order over the sea, find 11 of the playtest of 24 December 2026.) While it is not over the water, the harbour is
    // what it marches to; standing there it goes aboard, or waits for a ship; and what ends the order says so.
    let sea = g.flags[`marchSea:${id}`] !== undefined && friendlyTo(g, c, to) ? seaNow(g, c, to, ground) : null;
    if (g.flags[`marchSea:${id}`] !== undefined && friendlyTo(g, c, to)) {
      const wait = (port: number, cause: string, because: string, ofMany = because): void => {
        const months = (g.flags[`marchWait:${id}`] ?? 0) + 1;
        if (months >= SEA_WAIT) { halt('closed', because, ofMany); return; }
        g.flags[`marchWait:${id}`] = months;
        g.flags[`marchAs:${id}`] = standing(c);
        ashore.push({ c, at: c.reg, port, cause });
      };
      if (!sea) {
        const kept = seaKept(g, id), shut = seaShut(g, c, kept.quay, kept.port);
        if (shut.room) wait(kept.port, shut.why, shut.why); else halt('closed', shut.why);
        continue;
      }
      if (sea.quay === c.reg) {
        const port = g.regions[sea.port].name;
        if (sea.risk >= SEA_DANGER && g.flags[`marchSea:${id}`] !== 2) { halt('enemy', `the crossing to ${placeName(port)} has become dangerous, about ${Math.round(sea.risk * 100)}% of the men would be caught at sea`); continue; }
        // (wayover.ts shipsKept) Ships that wait in port for the landing he has named carry nobody else: a wait that is no
        // fault of the crossing, so it does not wear the order out as two months without a ship do.
        if (keep > 0 && liftLeft(g, c.nat) <= keep) {
          g.flags[`marchAs:${id}`] = standing(c);
          ashore.push({ c, at: c.reg, port: sea.port, cause: 'your ships stay in port for the landing you have planned' });
          continue;
        }
        if (!orderShip(g, c, sea.via)) {
          const free = liftLeft(g, c.nat) > 0;
          wait(sea.port, free ? 'no corps can go aboard there this month' : 'all your shipping is in use this month', free ? 'it could not go aboard for two months' : 'no ship has been free to take it for two months', free ? 'they could not go aboard for two months' : 'no ships have been free to take them for two months');
          continue;
        }
        delete g.flags[`marchWait:${id}`];
        g.flags[`marchRep:${id}`] = lastReportId(g);
        went.push(c.reg);
        g.flags[`marchLegs:${id}`] = (g.flags[`marchLegs:${id}`] ?? 1) + 1;
        if (c.reg === to) { arrive(); continue; }
        seaKeep(g, c, sea, g.flags[`marchSea:${id}`] === 2);
        g.flags[`marchAs:${id}`] = standing(c);
        continue;
      }
      seaKeep(g, c, sea, g.flags[`marchSea:${id}`] === 2);
    }
    // No friendly road to the place any more: the one end that is not his own doing, an arrival or news of the enemy.
    if (!friendlyTo(g, c, to) || (!sea && !ground.has(to))) { halt('closed', 'the way is closed'); continue; }
    // Where it makes for this month: the goal, or with the goal full the nearest ground to it that has room.
    let { aim, rings } = aimOf(g, c, sea ? sea.quay : to, ground, spoken);
    if (sea && aim === c.reg) {
      // (The harbour it was given for is full and it can get no nearer: by another on the same seas, where one has room.)
      const other = seaMarchTo(g, c, to, ground);
      if (other && other.quay !== sea.quay) {
        sea = other;
        seaKeep(g, c, sea, g.flags[`marchSea:${id}`] === 2);
        ({ aim, rings } = aimOf(g, c, sea.quay, ground, spoken));
      }
    }
    spoken.set(aim, [...(spoken.get(aim) ?? []), c]);
    if (aim === c.reg) {
      // (A harbour that is full is a wait, as any full province on the road is.)
      if (!sea) { settle(rings); continue; }
      g.flags[`marchWait:${id}`] = (g.flags[`marchWait:${id}`] ?? 0) + 1;
      g.flags[`marchAs:${id}`] = standing(c);
      waiting.push({ corps: id, at: c.reg, to, behind: sea.quay });
      continue;
    }
    // Its road. The cheapest, as always; but where a province on that road is full as things stand, it goes by a road
    // whose provinces all have room for it, if there is one no more than ROUND_MONTHS months longer. (A longer way
    // round it does not take by itself: it marches up to the full province and waits there, and the month's line
    // names the province. Taken from the first month, and not only once it is stuck, so that a corps never marches
    // into a blind alley and back out of it month after month.)
    let way = roadOver(g, c, aim, () => ground)!;
    const noRoom = (j: number): boolean => j !== aim && j !== c.reg && !hasRoom(g, g.regions[j], c);
    if (way.road.some(noRoom)) {
      const round = roadOver(g, c, aim, () => farGround(g, c, noRoom));
      if (round && round.cost <= way.cost + ROUND_MONTHS * Math.max(1, c.apMax ?? 4)) way = round;
    }
    const leg = marchLeg(g, c, way.road);
    if (!leg.length) {
      // Nowhere to go this month. It keeps its goal and waits where it stands (the campaign playtest of 24 December
      // 2026: before, it waited one month and then halted with its order dropped, and a column of 26 corps stood across
      // Germany with no orders). Where all that stops it is that the next province on its road has no room for it,
      // the month's line names that province: he can make room, or send it another way. Anything else in its way is
      // given WAIT_MONTHS months to pass, and then it halts as it always did.
      const next = g.regions[way.road[0]];
      const full = !!next && allied(g, c.nat, next.ctrl) && !hostileUnits(g, next, c.nat).length && !hasRoom(g, next, c);
      const months = (g.flags[`marchWait:${id}`] ?? 0) + 1;
      if (!full && months > WAIT_MONTHS) { halt('closed', 'the way is closed'); continue; }
      g.flags[`marchWait:${id}`] = months;
      g.flags[`marchAs:${id}`] = standing(c);
      waiting.push({ corps: id, at: c.reg, to, behind: full ? next.id : -1 });
      continue;
    }
    const stop = leg[leg.length - 1];
    if (!first && struck(stop) && !wasHot(g, id, stop)) { const s = g.regions[stop].name; halt('enemy', `the enemy can now reach ${s}, its next halt`, `the enemy can now reach ${s}, their next halt`); continue; }
    delete g.flags[`marchWait:${id}`];
    const n = orderMove(g, c, stop);
    g.flags[`marchRep:${id}`] = lastReportId(g);
    if (n > 0) { went.push(c.reg); g.flags[`marchLegs:${id}`] = (g.flags[`marchLegs:${id}`] ?? 1) + 1; }
    if (c.reg === to) arrive();
    else if (c.reg === aim && !sea) settle(rings);
    else g.flags[`marchAs:${id}`] = standing(c);
  }
  // The month's lines. A halt wants his orders and is said first, an army's corps together; then those that wait,
  // in one line; then the arrivals, a goal's in one line.
  const say = (note: string, region: number, cs: Corps[]): void => { told.push({ note, region, corps: cs.map((c) => c.id) }); headline(g, 'info', note, me, region); };
  const groups = <T,>(rows: T[], keyOf: (x: T) => string): T[][] => {
    const by = new Map<string, T[]>();
    for (const x of rows) { const k = keyOf(x); const list = by.get(k); if (list) list.push(x); else by.set(k, [x]); }
    return [...by.values()];
  };
  for (const hs of groups(halted, (x) => `${x.at}|${x.to}|${x.one}`)) {
    const h = hs[0], at = g.regions[h.at].name, goal = g.regions[h.to].name;
    say(hs.length === 1 ? haltWords(h.c, at, goal, h.one, h.many)
      : `${h.c.name} and ${hs.length - 1} more corps have halted at ${at} on their march to ${goal}: ${h.many}. They wait for orders.`, h.at, hs.map((x) => x.c));
  }
  if (quiet.length) {
    const goals = [...groups(quiet, (x) => `${x.to}`)].sort((a, b) => b.length - a.length).map((xs) => g.regions[xs[0].to].name), at = groups(quiet, (x) => `${x.c.reg}`).sort((a, b) => b.length - a.length)[0][0].c.reg;
    const named = goals.length > 3 ? `${goals.slice(0, 3).join(', ')} and ${goals.length - 3} more places` : goals.length > 1 ? `${goals.slice(0, -1).join(', ')} and ${goals[goals.length - 1]}` : goals[0];
    say(quiet.length === 1 ? haltWords(quiet[0].c, g.regions[at].name, goals[0], NO_FOE, NO_FOE) : `${quiet.length} of your corps have halted on their marches to ${named}: ${NO_FOE}. They wait for orders.`, at, quiet.map((x) => x.c));
  }
  if (waiting.length) {
    const byId = new Map(live.map((x) => [x.id, x.c] as const));
    // (the place where most of them stand, and of those the province most of them are stopped by)
    const most = <T,>(rows: T[], keyOf: (x: T) => number): number => { const n = new Map<number, number>(); let best = keyOf(rows[0]); for (const x of rows) { const k = keyOf(x); n.set(k, (n.get(k) ?? 0) + 1); if (n.get(k)! > n.get(best)!) best = k; } return best; };
    const worst = most(waiting, (x) => x.at), there = waiting.filter((x) => x.at === worst);
    const behind = most(there, (x) => x.behind);
    const at = g.regions[worst].name, one = waiting.length === 1, w = waiting[0];
    // (One corps said in the plural, "44th and 51st Divisions", takes the plural's words.)
    const its = one && !manyName(byId.get(w.corps)!.name);
    const cause = behind >= 0 ? `${g.regions[behind].name}, next on ${its ? 'its' : 'their'} road, is full` : its ? 'it cannot move on this month' : 'they cannot move on this month';
    const goesOn = behind >= 0 ? 'when there is room' : `when ${its ? 'it' : 'they'} can`;
    // (A war as Thailand, 25 December 2026: "wait on their marches ... Bangkok, next on their road, is full" 23 months out of
    // 66.) The same wait at the same place for the same cause is told again after a quarter of a year, not every month.
    if (behind < 0 || !g.headlines.some((h) => h.nat === me && h.region === worst && h.turn < g.turn && h.turn > g.turn - WAIT_TOLD && h.text.includes(` march`) && h.text.includes(cause))) say(one ? `${byId.get(w.corps)!.name} ${its ? 'waits' : 'wait'} at ${at} on ${its ? 'its' : 'their'} march to ${g.regions[w.to].name}: ${cause}. ${its ? 'It keeps its orders and goes on' : 'They keep their orders and go on'} ${goesOn}.`
      : there.length === waiting.length ? `${waiting.length} of your corps wait at ${at} on their marches: ${cause}. They keep their orders and go on ${goesOn}.`
        : `${waiting.length} of your corps wait on their marches, ${there.length} of them at ${at}: ${cause}. They keep their orders and go on ${goesOn}.`,
    worst, waiting.map((x) => byId.get(x.corps)!));
  }
  // (Those in harbour with no ship to take them, or no room for them over there: a line for each harbour and port.)
  for (const ws of groups(ashore, (x) => `${x.at}|${x.port}|${x.cause}`)) {
    const w = ws[0], at = placeName(g.regions[w.at].name), port = placeName(g.regions[w.port].name), its = ws.length === 1 && !manyName(w.c.name);
    say(`${ws.length === 1 ? w.c.name : `${ws.length} of your corps`} ${its ? 'waits' : 'wait'} at ${at} for ${its ? 'a ship' : 'ships'} to ${port}: ${w.cause}. ${its ? 'It keeps its orders and tries' : 'They keep their orders and try'} again next month.`, w.at, ws.map((x) => x.c));
  }
  waiting.push(...ashore.map((x) => ({ corps: x.c.id, at: x.at, to: marchOf(g, x.c), behind: -1 })));
  for (const ns of groups(near, (x) => `${x.to}`)) {
    const x = ns[0], goal = g.regions[x.to].name, at = g.regions[x.c.reg].name;
    const beside = ns.every((y) => y.rings <= 1);
    // ("has no room for them": its room is taken, by corps standing there or by those nearer it on the same road.)
    say(ns.length === 1 ? (beside ? `${x.c.name} ${hasOf(x.c)} arrived at ${at}, beside ${goal}: ${goal} has no room for ${manyName(x.c.name) ? 'them' : 'it'}.` : `${x.c.name} ${hasOf(x.c)} arrived at ${at}, as near to ${goal} as there is room.`)
      : `${ns.length} corps have arrived ${beside ? `beside ${goal}, which has no room for them` : `as near to ${goal} as there is room`}: ${placesOf(g, ns.map((y) => y.c.reg))}.`, x.c.reg, ns.map((y) => y.c));
  }
  for (const got of groups(arrived, (x) => `${x.to}`)) {
    const x = got[0], goal = g.regions[x.to].name;
    say(got.length === 1 ? `${x.c.name} ${hasOf(x.c)} arrived at ${goal}.` : `${x.c.name} and ${got.length - 1} more corps have arrived at ${goal}.`, x.to, got.map((y) => y.c));
  }
  sweepHot(g);
  // (The supply window, turn.ts stepAI: the marches that took ground leave a fresh supply picture behind them.)
  ensureSupply(g);
  return { ended, went: [...new Set(went)], told, waiting };
}
