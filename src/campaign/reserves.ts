// Bringing the reserves up, and where new corps go (release 2; the campaign playtest of 24 December 2026, find 1).
//
// "Marching armies up by hand is most of a big country's clicking": of Germany's 2,254 presses in 60 months 62% were
// march orders, two in three of them a rear corps sent to the front, one army at a time; and a corps newly raised formed
// in the capital with nowhere to be sent. So the staff reads three things here, and the page MOVE THE ARMY
// (Rules/moves-page.ts) shows them before anything is ordered:
//   reservesOf    which of his corps wait in the rear with nothing to do, which stay where they are and why, and which
//                 places at the front have room;
//   planReserves  who would go where: the thinnest place against the enemy he can see first, and to it the corps with
//                 the shortest road, each with the months its road takes;
//   sendReserves  the orders: a march each, by marches.ts orderMarch, the same order a click on the map gives.
// And his standing order for new corps (NEW CORPS GO TO), kept with the saved game in one flag that is there only once
// he has given it:
//   newto               1: the thinnest front. 2 or more: a province, its id + 2
//
// It is the player's own: no computer country reads it, and nothing here gives an order he has not pressed for. Only
// what his side can see is counted (his sightOf, and what his map reports): an enemy the fog hides is not told of. No
// date and nothing of history is read: the front is where the enemy stands beside his side's ground today.
import { threatTo } from './alarms';
import { YIELD_ODDS, allied, atWar, ensureSupply, fights, headline, hostileUnits, manyName, placeName, roomForAll, roomless } from './game';
import { GOAL_KEYS, goalChecks, goalOf, goalState } from './goals';
import { sightOf } from './intel';
import { islandOf, roomForDivision } from './islands';
import { marchesOff, seatGuard } from './lastseat';
import { leftBehind, realUnit } from './leftempty';
import { SEA_SPARES, aboutMonths, bridgeInTheWay, farGround, forTheFront, marchMonths, marchOf, orderMarch, orderSeaMarch, planSeaMarch, staffMarch, type MarchLine } from './marches';
import { seatHook } from './musterhooks';
import { plannedCrossing } from './navy';
import { boundBy, vowKey } from './promised';
import { onWheels, riverName, type Crossing } from './rivers';
import { atFront, gathers, holdsLine, standsThisMonth } from './round';
import { openRoad } from './seat';
import { fieldCtrl } from './siege';
import { ghostAt } from './spyreport';
import { waitsForStorm } from './stormwait';
import { mustHold, takenOn } from './takenheld';
import { isTeam } from './teams';
import { canOrder, humanUp, onEve, townSiege } from './turn';
import { liftLeft } from './navy';
import { SEA_DANGER, type SeaMarch } from './seamarch';
import type { Corps, Game, Region } from './types';

/** A corps with less than this share of its men and arms stays in the rear and takes its drafts. */
export const RESERVE_WORN = 0.5;
/** The months a march of the staff's stands before a full province until its corps counts among those that wait for a place again. */
export const RESERVE_STUCK = 2;
/** A corps whose road to a place is longer than this many months is not sent there by one press. */
export const RESERVE_FAR = 6;
/**
 * A lone corps is not sent on a longer march than this many months to an ally's front where none of his own troops
 * stand. (Britain, September 1942, on the whole world: one corps from Colombo to Waichow in China, six months by road.)
 */
// (Nor any corps on a longer march than that to wait behind an ally's full front, where no troops of his stand or are on
// their way. The newcomer's second night, 26 December 2026: America, August 1943, CLOSE UP BEHIND THE FRONT sent five corps
// from Benghazi on a road of six months to Chernigov and Odessa, to stand behind Soviet armies, with Italy across the water.)
export const LONE_FAR = 3;
/**
 * Nor is any corps sent on a longer march than this many months while a front no farther from it than that is hard
 * pressed: the enemy he can see beside a place there weighs more than RESERVE_PRESSED of what stands in it or is on its
 * way. (The campaign playtest of 25 December 2026, find 26: Britain, May 1941, the Germans two provinces from Mersa
 * Matruh, and the strongest corps in Egypt was sent from Alexandria to Mogadishu, five months away. Cairo fell in September.)
 */
export const RESERVE_NEAR = 2, RESERVE_PRESSED = 0.5;
/** An enemy so many marches from the capital, before a front that is hard pressed: the quiet borders give up all but one corps each. */
const RESERVE_HOME = 3;
/**
 * The same corps, with that rule alone, would have gone to Tokar on the Red Sea, where two corps stood against a post, and
 * not to the desert in front of Cairo, which Britain's campaign asks for. So a place in front of such a town comes first.
 */
export const COVER_FAR = 3, COVER_WORTH = 3;
/** How many emptied coasts one corps next door may be the guard of (find 26: three corps of Java left at one press, each harbour counting on the troops of the next). */
export const RESERVE_COVER = 2;
/** The most corps, those there and on their way counted, that one press brings to a place with nobody seen beside it; and where he cannot see into all the enemy ground beside it. (The Soviet Union, April 1942: the front full, and six corps marched to the Arctic to look at nobody.) */
export const RESERVE_QUIET = 1, RESERVE_DARK = 2;
/**
 * So many divisions for each one that holds such a town, and one to stay on guard. (The playtest of whole campaigns, 26
 * December 2026: Germany beside Turin for twelve months, its guard worth a division and a half, two corps of one division
 * at the border and ten corps in the rear that "find no place: the front is full". One more made the storm 72%.)
 * Troops that fight, not guns: three gun units came to Milan first, and with five corps there the province was full.
 */
export const TOWN_WANTS = 2;
/** The most corps kept in one province just behind a front that has no room for them: the roads through it stay open. */
export const RESERVE_BEHIND = 3;
/** For so many months after the coast watch has named a coast of his, a corps is wanted there. */
export const RESERVE_COAST = 6;

/** A place at the front a corps could be sent to: his own ground, or a friend's. */
export interface FrontPlace {
  region: number;
  /** An enemy is beside it. False: he is at peace with the country beyond, and one of his campaigns asks him to fight it. */
  war: boolean;
  /** Corps that can march seen beside it (with those his map only reports), and their weight in divisions at their strength. */
  foes: number;
  weight: number;
  /** Ground of theirs beside it that he cannot see. */
  dark: boolean;
  /** His side's corps in the field there, and his own already on the march to it. */
  held: Corps[];
  coming: Corps[];
  /** A province just behind the front, for corps the front has no room for: the places at the front it stands behind, the thinnest first. Absent for a place at the front itself. */
  behind?: number[];
  /** A coast of his that the coast watch has named as within an enemy's reach, with nobody on it: it wants one corps, before any other place. */
  coast?: true;
  /** The town behind it that he can least afford to lose: his capital, or one his open campaigns ask him to hold, no more than COVER_FAR marches back. It wants troops COVER_WORTH times as much as another place. */
  covers?: number;
  /** A town of theirs beside it that nobody of theirs stands round, held by its own guard or by troops drawn back inside, and the divisions wanted here before a siege can begin (TOWN_WANTS). */
  town?: { at: number; need: number };
  /** The seat of his government in exile, with fewer divisions in it than a landing there asks for (lastseat.ts seatGuard, this many): served before any other place. */
  seat?: number;
}

/** Why a corps stays where it is. */
export type StayWhy = 'capital' | 'promise' | 'coast' | 'alarm' | 'taken' | 'border' | 'post' | 'worn' | 'plan' | 'camp' | 'air' | 'held' | 'harbour' | 'sea' | 'cut';
export interface StayPut { why: StayWhy; region: number; corps: Corps[] }

export interface Reserves {
  /** The corps that wait in the rear and can be sent: a friendly road joins each to the front. */
  waiting: Corps[];
  /** The places at the front, room or none, the thinnest first. */
  fronts: FrontPlace[];
  /** Those of them that have room for one more corps and that a friendly road joins to a corps that waits; and how many corps they have room for together. */
  room: FrontPlace[];
  places: number;
  /** Where the front has no room for all of them: the provinces just behind it, room or none; how many more corps those have room for; and how many of the waiting stand there already, at hand when ground opens, and need no order. */
  behind: FrontPlace[];
  close: number;
  ready: number;
  /** Where neither has room for all of them: the border of a country at peace with him that one of his open campaigns asks him to fight (`FrontPlace.war` false), the places with room there. And the waiting corps that stand on it already, as many as each place wants (`held` counts them). */
  border: FrontPlace[];
  there: Corps[];
  /** The corps left where they are, by the reason and the place. */
  stays: StayPut[];
  /** No enemy stands beside his side's ground where his corps could march: all the places are the border of a country he is at peace with (`FrontPlace.war` false). */
  eve: boolean;
  /** Troops beside a capital with an enemy two marches off, who guard it as well from the capital itself or from a place at the front beside it: they go there (`near`) and nowhere else. */
  hearth?: { corps: Set<Corps>; near: Set<number> };
  /** The front near his capital is hard pressed (`homePressed`): the borders at peace keep one corps each, and the others are called home. */
  home?: boolean;
}

const weigh = (cs: Corps[]): number => cs.reduce((n, c) => n + (fights(c) || c.kind === 'fort' ? c.divs * c.str : 0), 0);
/** How badly a place wants another corps: the enemy's weight beside it over what stands there or is on its way. Ground he cannot see into comes after every enemy he can, and a place with nobody beside it last. */
const wants = (f: FrontPlace, more: Corps[] = []): number => (f.seat ? 1e8 : f.coast ? 1e6 : f.weight > 0 ? f.weight * (f.covers === undefined ? 1 : COVER_WORTH) : f.dark ? 0.05 : f.town ? 0.04 : 0.01) / (weigh(f.held) + weigh(f.coming) + weigh(more) + 1);

/** Whether the enemy he can see beside this place at the front presses it hard (RESERVE_PRESSED). */
const hardPressed = (f: FrontPlace): boolean => f.war && f.weight > RESERVE_PRESSED * (weigh(f.held) + weigh(f.coming));

/** The countries one of his open campaigns asks him to beat, or whose flag flies where his must, and that he is at peace with. */
export function aimedAt(g: Game, me: string): Set<string> {
  const out = new Set<string>();
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, me, key) : undefined;
    if (!goal) continue;
    for (const c of goalChecks(g, me, goal)) {
      if (c.done) continue;
      const who = c.kind === 'beaten' ? c.who : (c.kind === 'own' || c.kind === 'hold') && c.place !== undefined ? g.regions[c.place].ctrl : undefined;
      if (who && who !== me && g.nations[who]?.alive && !atWar(g, me, who) && !allied(g, me, who)) out.add(who);
    }
  }
  return out;
}

/** The provinces no more than COVER_FAR marches in front of a town he can least afford to lose, over his side's ground: each with the nearest of those towns. */
export function covered(g: Game, me: string): Map<number, number> {
  const out = new Map<number, number>(), towns = new Set<number>();
  const mine = (id: number): boolean => id >= 0 && !!g.regions[id] && allied(g, me, g.regions[id].ctrl);
  if (mine(g.nations[me].capital)) towns.add(g.nations[me].capital);
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, me, key) : undefined;
    for (const name of [...(goal?.hold ?? []), ...(goal?.own ?? [])]) if (g.byName[name] && mine(g.byName[name].id)) towns.add(g.byName[name].id);
  }
  let walk = [...towns];
  for (const id of walk) out.set(id, id);
  for (let n = 0; n < COVER_FAR; n++) {
    const next: number[] = [];
    for (const id of walk) for (const j of g.regions[id].nb) if (!out.has(j) && mine(j)) { out.set(j, out.get(id)!); next.push(j); }
    walk = next;
  }
  return out;
}

/** What stands beside one of his side's places at the front: the part of a FrontPlace his own marches do not change. */
type Beside = Pick<FrontPlace, 'region' | 'foes' | 'weight' | 'dark' | 'town'>;
const keptBeside = new WeakMap<Game, Map<string, Beside[]>>();
/** Whom he is at war with and who stands with him, as one word: every reading kept below rests on it. (The playtest of 24 December 2026, on the campaign's sixth round: Italy read the page at peace, went to war with Yugoslavia, and SEND still marched its reserves to the Bulgarian border that month.) */
const sidesOf = (g: Game, me: string): string => { let w = '', a = ''; for (const n in g.nations) if (n !== me) { if (atWar(g, me, n)) w += `${n}.`; else if (allied(g, me, n)) a += `${n}${g.nations[n].atWar.length}.`; } return `${w}/${a}`; };

/** The places of his side's that have the enemy beside them (`eve` null), or the border of these countries (`eve`). */
function frontsOf(g: Game, me: string, seen: Uint8Array, bound: Map<number, Corps[]>, eve: Set<string> | null): FrontPlace[] {
  // (The walk over the whole map is made again only when ground has changed hands, a battle was fought, or an army of
  // his has gone to or come from ground that is not his side's: a march behind the front changes none of it.)
  let ground = 0;
  for (const r of g.regions) if (r.ctrl === me) ground = (Math.imul(ground, 31) + r.id) | 0;
  for (const c of g.corps) if (c.nat === me && !c.dead && g.regions[c.reg].ctrl !== me) ground = (Math.imul(ground, 31) + c.reg * 7 + c.id) | 0;
  const mark = `${g.turn}|${g.reports.length}|${ground}|${sidesOf(g, me)}|${eve ? [...eve].join() : ''}`;
  let book = keptBeside.get(g);
  if (!book) keptBeside.set(g, (book = new Map()));
  let list = book.get(mark);
  if (!list) { if (book.size > 3) book.clear(); book.set(mark, (list = besideOf(g, me, seen, eve))); }
  // (A town that those beside it can close round already asks for nobody more: Beirut, August 1945, five corps round it that
  // LAY SIEGE sends in one press, and two more marched to each of the three places that hold them.)
  const enough = (t: NonNullable<FrontPlace['town']>): boolean => weigh(g.regions[t.at].nb.flatMap((j) => g.regions[j].units.filter((u) => !u.dead && u.nat === me && fights(u)))) >= t.need;
  return list.filter((x) => reaches(g, me, x.region)).map((y) => { const x = y.town && enough(y.town) ? { ...y, town: undefined } : y, r = g.regions[x.region]; return { ...x, war: !eve, held: r.units.filter((u) => !u.dead && allied(g, u.nat, me)), coming: (bound.get(r.id) ?? []).filter((c) => c.reg !== r.id) }; });
}

/**
 * Whether his own supplies come to a place at an ally's front, or to ground beside it. (The newcomer's playtest of 26
 * December 2026: America, August 1944. Two corps at the Volga were sent through Siberia to Chuchow and Shihkiachwang, China's
 * front, where nothing from America came: both laid down their arms, and MOVE THE ARMY offered the next one the same road.)
 * An ally's troops live on their own country there; his would starve in three months, so it is no front of his. His own
 * ground is his to hold, fed or not.
 */
function reaches(g: Game, me: string, id: number): boolean {
  const fed = g.supply[me], r = g.regions[id];
  return r.ctrl === me || !fed || fed[id] > 0 || r.nb.some((j) => fed[j] > 0 && allied(g, me, g.regions[j].ctrl));
}

function besideOf(g: Game, me: string, seen: Uint8Array, eve: Set<string> | null): Beside[] {
  const out: Beside[] = [];
  const foe = eve ? (u: Corps): boolean => !u.dead && u.kind !== 'fort' && eve.has(u.nat) && fights(u) : threatTo(g, me);
  const theirs = (nat: string): boolean => (eve ? eve.has(nat) : atWar(g, me, nat));
  // (The newcomer's playtest of 26 December 2026: Italy, at peace with everyone in April 1940, was told to send eight corps
  // to Liege and the Rhineland, for its campaign aims at Britain and Germany was fighting Britain there.) At peace an ally's
  // border counts as his only where that ally is at peace with the country too: a front of the ally's own war is no border.
  const allysWar = (host: string): boolean => !!eve && host !== me && [...eve].some((n) => atWar(g, host, n));
  for (const r of g.regions) {
    if (!r.ctrl || !(r.ctrl === me || allied(g, me, r.ctrl)) || !r.nb.length || allysWar(r.ctrl)) continue;
    let front = false, foes = 0, weight = 0, dark = false, town: FrontPlace['town'];
    // (The newcomer's playtest, 26 December 2026, D9: four to nine German corps marched to Piedmont and Liguria while Italy
    // was at peace, and the front with France grew longer by it.) A friend's border with a country that friend is at
    // peace with is no front, unless troops of his own stand there already.
    const host = !eve && r.ctrl !== me && !r.units.some((u) => !u.dead && u.nat === me) ? r.ctrl : null;
    const war = (nat: string): boolean => theirs(nat) && (!host || nat === host || atWar(g, host, nat));
    for (const j of r.nb) {
      const x = g.regions[j];
      if (x.ctrl === r.ctrl && !x.units.length) continue;
      const hostile = war(fieldCtrl(g, x));
      if (hostile) { front = true; if (!seen[j]) dark = true; }
      if (!seen[j]) continue;
      for (const u of x.units) if (foe(u) && (!host || atWar(g, host, u.nat))) { front = true; foes++; weight += u.divs * u.str; }
      if (hostile && !eve && !x.units.some((u) => !u.dead)) {
        const v = townSiege(g, j), need = v && !v.by && v.inside >= 0 && (v.inside || v.guard > 0) ? TOWN_WANTS * Math.max(1, v.inside, v.guard) + 1 : 0;
        if (need && (!town || need < town.need)) town = { at: j, need };
      }
      // (What his map reports there counts as his map shows it, true or false, as on the attack card.)
      if (hostile) for (const s of ghostAt(g, j, me)?.list ?? []) if (war(s.nat)) { foes += s.corps; weight += s.divs; }
    }
    // (Ground with an enemy army on it is no place to march to: that is an attack.)
    if (!front || !allied(g, me, fieldCtrl(g, r)) || hostileUnits(g, r, me).length) continue;
    out.push({ region: r.id, foes, weight, dark, ...(town && !weight ? { town } : {}) });
  }
  return out;
}

/** How many more corps a province behind the front keeps: up to RESERVE_BEHIND of them, and a guard behind a place with nobody seen beside it. */
const spareBehind = (f: FrontPlace): number => Math.max(0, (f.weight > 0 ? RESERVE_BEHIND : RESERVE_QUIET) - f.held.filter(fights).length - f.coming.length);
/** Whether a place has room for this corps beside those there, those on their way and these; a quiet place is asked for a guard only. */
const takesOneMore = (g: Game, f: FrontPlace, more: Corps[], c: Corps): boolean => (f.seat ? weigh([...f.held, ...f.coming, ...more]) < f.seat : f.coast ? !f.coming.length && !more.length : f.behind ? more.length < spareBehind(f) : f.weight > 0 || f.held.filter(fights).length + f.coming.length + more.length < (f.dark ? RESERVE_DARK : RESERVE_QUIET) || (!!f.town && fights(c) && weigh([...f.held, ...f.coming, ...more].filter(fights)) < f.town.need))
  && roomForAll(g, g.regions[f.region], [...f.coming, ...more, c]);

/** The friendly provinces a road joins to any of these places. */
function joined(g: Game, me: string, from: number[]): Uint8Array {
  const out = new Uint8Array(g.regions.length), walk = [...from];
  for (const id of from) out[id] = 1;
  for (let i = 0; i < walk.length; i++) for (const j of g.regions[walk[i]].nb) {
    if (out[j] || !allied(g, me, g.regions[j].ctrl)) continue;
    out[j] = 1;
    walk.push(j);
  }
  return out;
}

/**
 * The provinces no road leads through (the small countries' playtest of 25 December 2026: Yugoslavia's only way south runs
 * through Macedonia, full all war long, and corps after corps was sent to Epirus and Thrace and stood at Serbia for months):
 * full of his side's troops that stay, those of `going` and those on the march left out. A march goes round such a
 * province where it can (marches.ts); so does this reckoning.
 */
function wallsOf(g: Game, me: string, going: readonly Corps[]): (id: number) => boolean {
  const off = new Set(going), kept = new Map<number, boolean>();
  const stays = (u: Corps): boolean => !u.dead && allied(g, u.nat, me) && u.kind !== 'eng' && !roomless(g, u) && !off.has(u) && (marchOf(g, u) < 0 || g.flags[`marchWait:${u.id}`] !== undefined);
  return (id) => {
    let wall = kept.get(id);
    if (wall === undefined) kept.set(id, (wall = islandOf(g, g.regions[id]) === null && !roomForDivision(g, g.regions[id], me, g.regions[id].units.filter(stays).length)));
    return wall;
  };
}
/** A march the staff gave that has stood before a full province for RESERVE_STUCK months: its corps waits, whatever its order says. */
const stuck = (g: Game, c: Corps): boolean => (g.flags[`marchWait:${c.id}`] ?? 0) >= RESERVE_STUCK && staffMarch(g, c) && g.flags[`marchSea:${c.id}`] === undefined;

const keptNow = new WeakMap<Game, { mark: string; now: Reserves }>();
/** Whether a coast would lie open to a landing with these corps gone and nobody next door to come to its help (leftempty.ts leftBehind, a walk over the seas for every enemy with ships): asked once a month of the same corps, and again when a war begins or ends. */
const keptCoast = new WeakMap<Game, { when: string; by: Map<string, 'one' | 'all' | ''> }>();
/** Where his fleets lie and what they are told to do: who may leave a coast hangs on them (the breaking test, 26 December 2026: a fleet sent to lay mines, and the page counted 6 corps to ship until a load made it 7). */
const fleetsAt = (g: Game, me: string): string => { let h = 0; for (const f of g.fleets) if (f.nat === me) for (const ch of `${f.id}.${f.base}.${f.zone}.${f.stance}`) h = (Math.imul(h, 31) + ch.charCodeAt(0)) | 0; return `${h}`; };
function coastAsks(g: Game, me: string, reg: number, go: Corps[], seen: Uint8Array): 'one' | 'all' | '' {
  const when = `${g.turn}|${sidesOf(g, me)}|${fleetsAt(g, me)}`;
  let kept = keptCoast.get(g);
  if (!kept || kept.when !== when) keptCoast.set(g, (kept = { when, by: new Map() }));
  const key = `${reg}|${go.map((c) => c.id).join('.')}|${g.regions[reg].units.length}`, had = kept.by.get(key);
  if (had !== undefined) return had;
  const bare = leftBehind(g, me, go, -1, seen, true);
  const out = !bare ? '' : bare.comer.how === 'landed' || bare.comer.how === 'shelled' ? 'all' : 'one';
  kept.by.set(key, out);
  return out;
}
/** The coasts of his country that the coast watch has named in the last `months` months (navy.ts, the place of its warning or of its line), still his own. */
export function coastsNamed(g: Game, me: string, months = RESERVE_COAST): number[] {
  const out = new Set<number>();
  for (let i = g.headlines.length - 1; i >= 0 && g.headlines[i].turn > g.turn - months; i--) {
    const h = g.headlines[i];
    if ((h.warn === 'Coast watch' || h.head?.startsWith('Coast watch')) && h.nat === me && h.region !== undefined && g.regions[h.region]?.ctrl === me) out.add(h.region);
  }
  return [...out];
}
/** A cheap count of what the reading rests on: the month, the battles fought, who is at war with him, and how each of his own corps stands. */
function markOf(g: Game, me: string): string {
  let h = 0;
  for (const c of g.corps) {
    if (c.nat !== me || c.dead) continue;
    h = (Math.imul(h, 31) + c.id * 7 + c.reg * 1009 + (c.town !== undefined ? 3 : 0) + (c.job ? 5 : 0) + (c.joint ? 11 : 0) + Math.round(c.str * 20)
      + (g.flags[`march:${c.id}`] ?? 0) * 17 + (g.flags[`held:${c.id}`] ?? 0) * 19 + (g.flags[`stood:${c.id}`] ?? 0) * 23) | 0;
  }
  return `${g.turn}|${g.reports.length}|${sidesOf(g, me)}|${g.waits?.length ?? 0}|${g.flags[`st:quay:${me}`] ?? 0}|${h}|${fleetsAt(g, me)}|${vowKey(g)}`;
}

/**
 * His reserves as they stand. `named`: places an alarm of his names (a town his campaign asks for with the enemy near
 * it): whoever stands there stays. It reads the game and orders nothing; the answer is kept until one of his corps
 * stands otherwise. Null when it is not his month, and outside the grand campaign.
 */
export function reservesOf(g: Game, seen?: Uint8Array, named: readonly number[] = []): Reserves | null {
  const me = g.human;
  if (!me || g.flags.open !== 1 || !g.nations[me]?.alive || !humanUp(g) || onEve(g)) return null;
  ensureSupply(g);
  const mark = `${markOf(g, me)}|${named.join(',')}`, had = keptNow.get(g);
  if (had && had.mark === mark) return had.now;
  const now = reservesNow(g, me, seen ?? sightOf(g, me), named);
  keptNow.set(g, { mark, now });
  return now;
}

/** A corps in the field that can be ordered and has no order of any kind. */
export const freeToGo = (g: Game, c: Corps): boolean => c.joint === undefined && c.kind !== 'eng' && !isTeam(c) && c.town === undefined && canOrder(g, c) && !c.job && !standsThisMonth(g, c) && !waitsForStorm(g, c) && c.stay !== true && c.garr !== 1;

function reservesNow(g: Game, me: string, seen: Uint8Array, named: readonly number[]): Reserves {
  const bound = new Map<number, Corps[]>(), mine = new Map<number, Corps[]>();
  for (const c of g.corps) {
    if (c.dead || c.nat !== me || c.kind === 'fort') continue;
    const to = stuck(g, c) ? -1 : marchOf(g, c);
    if (to >= 0) { const l = bound.get(to); if (l) l.push(c); else bound.set(to, [c]); }
    else { const l = mine.get(c.reg); if (l) l.push(c); else mine.set(c.reg, [c]); }
  }
  const stays: StayPut[] = [];
  const stay = (why: StayWhy, region: number, cs: Corps[]): void => {
    if (!cs.length) return;
    const had = stays.find((x) => x.why === why && x.region === region);
    if (had) had.corps.push(...cs); else stays.push({ why, region, corps: [...cs] });
  };
  // The corps that could go, before anybody is asked to stay: his own that fight, and guns, in the field, with no order of any kind.
  const free = (c: Corps): boolean => freeToGo(g, c);
  // The harbour of the crossing he has planned, while the beach is still the enemy's. (The second night of whole campaigns, 26 December
  // 2026: Japan landed at Foochow in December 1939, and for two years the four strongest corps it had stood in Sapporo "for the
  // crossing you have planned", with Foochow its own and no button anywhere to drop that plan.)
  const quay = plannedCrossing(g, me)?.from.id ?? -1;
  const pools = (fronts: Set<number>): Map<number, Corps[]> => {
    const out = new Map<number, Corps[]>();
    for (const [reg, cs] of mine) {
      if (!allied(g, me, g.regions[reg].ctrl) || fronts.has(reg)) continue;
      const could = cs.filter(free);
      if (could.length && !atFront(g, reg)) out.set(reg, could);
    }
    return out;
  };
  let eve = false;
  let fronts = frontsOf(g, me, seen, bound, null);
  let pool = pools(new Set(fronts.map((f) => f.region)));
  const probe = [...pool.values()][0]?.[0];
  const open = (fs: FrontPlace[]): FrontPlace[] => (probe ? fs.filter((f) => takesOneMore(g, f, [], probe)) : fs);
  const behindIt = covered(g, me);
  for (const f of fronts) { const town = behindIt.get(f.region); if (town !== undefined && f.weight > 0) f.covers = town; }
  let room = open(fronts), road = joined(g, me, fronts.map((f) => f.region));
  // (No enemy beside any ground his corps can march to: Germany in May 1941, at war with Britain across the sea, 62 corps
  // to bring from France to the Bug. The places are then the border of the country his campaign asks him to fight.)
  if (![...pool.keys()].some((reg) => road[reg])) {
    const at = aimedAt(g, me), border = at.size ? frontsOf(g, me, seen, bound, at) : [];
    if (border.length) { eve = true; fronts = border; pool = pools(new Set(border.map((f) => f.region))); room = open(fronts); road = joined(g, me, fronts.map((f) => f.region)); }
  }
  // (The playtest of round five, find 7: the coast watch named Hamburg twice, "a landing as soon as next month", nobody
  // stood there, and the page sent nobody.) A coast so named asks for a corps while nobody of his side holds it.
  const coasts = coastsNamed(g, me).filter((id) => !fronts.some((f) => f.region === id)), guard = (id: number): boolean => [...g.regions[id].units, ...(g.regions[id].garr ?? [])].some((u) => u.kind !== 'fort' && allied(g, u.nat, me) && realUnit(u));
  for (const id of coasts) if (probe && !guard(id)) room.push({ region: id, war: true, foes: 0, weight: 0, dark: false, held: [], coming: bound.get(id) ?? [], coast: true });
  room = room.filter((f) => !f.coast || takesOneMore(g, f, [], probe!));
  // (The small countries' playtest of 25 December 2026, find 20: half a division in Batavia, the last seat left, two corps
  // at Semarang beside it, and SEND brought it nobody.) The seat of a government in exile that has too few for a landing is
  // a place too, and the first to be served, also by those whom no road joins to the front.
  const cap = g.nations[me].capital, asked = cap >= 0 ? seatGuard(g, me, seen) : 0, around = new Set(asked > 0 ? g.regions[cap].nb.flatMap((j) => [j, ...g.regions[j].nb]) : []);
  const inSeat: Corps[] = asked > 0 ? [...g.regions[cap].units, ...(g.regions[cap].garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, me) && !marchesOff(g, u)) : [];
  const seat: FrontPlace | null = asked > 0 && !fronts.some((f) => f.region === cap) ? { region: cap, war: true, foes: 0, weight: 0, dark: false, held: inSeat, coming: bound.get(cap) ?? [], seat: asked } : null;
  const calls = !!seat && !!probe && takesOneMore(g, seat, [], probe), seatRoad = calls ? joined(g, me, [cap]) : null;
  let short = calls ? asked - weigh(seat!.held) - weigh(seat!.coming) : 0;
  if (calls) room = [seat!, ...room.filter((f) => f.region !== cap)];
  const leaving = new Set<Corps>(), waiting: Corps[] = [];
  let quays: Uint8Array | null = null;
  const quayByRoad = (reg: number): boolean => !!(quays ??= joined(g, me, g.regions.filter((p) => p.port && p.seas.length && allied(g, me, p.ctrl)).map((p) => p.id)))[reg];
  // (The newcomer's playtest, 26 December 2026: Hungary at war with Yugoslavia, seven divisions in Slovakia and at Debrecen
  // "guard your capital" for six months, and Transdanubia before the enemy with nobody in it.) Troops beside the capital with
  // no enemy next door guard it as well from the capital itself, or from a place at the front beside it: as many as those have room for.
  // (Not where the seat itself calls for a guard, a government's last harbour: that one comes first, and the rest stay by it.)
  const hearth = new Set<Corps>(), hearthPlaces = cap >= 0 && probe && !calls ? room.filter((f) => !f.seat && !f.coast && (f.region === cap || g.regions[cap].nb.includes(f.region))) : [];
  let hearthRoom = 0;
  for (const f of hearthPlaces) { const more: Corps[] = []; while (more.length < 5 && takesOneMore(g, f, more, probe!)) more.push(probe!); hearthRoom += more.length; }
  // (Who is asked to stay first: the lightest, and tanks and motorized troops last.)
  const quick = (c: Corps): number => (c.kind === 'arm' || c.kind === 'mot' ? 1 : 0);
  const light = (a: Corps, b: Corps): number => Number(realUnit(b)) - Number(realUnit(a)) || quick(a) - quick(b) || a.divs * a.str - b.divs * b.str || a.id - b.id;
  const threat = threatTo(g, me);
  const nearSeat = cap >= 0 && new Set(g.regions[cap].nb.flatMap((j) => [j, ...g.regions[j].nb])).size > 0
    && [...new Set(g.regions[cap].nb.flatMap((j) => [j, ...g.regions[j].nb]))].some((j) => j !== cap && !!seen[j] && g.regions[j].units.some(threat));
  const taken = takenOn(g);
  // A neutral's border: all he can see of its troops beside his ground, against his own that stay on that border.
  const borders = new Map<string, { across: number; at: number[] }>();
  const border = (o: string): { across: number; at: number[] } => {
    let b = borders.get(o);
    if (b) return b;
    borders.set(o, (b = { across: 0, at: [] }));
    for (const r of g.regions) {
      if (r.ctrl === me && r.nb.some((j) => g.regions[j].ctrl === o)) b.at.push(r.id);
      else if (r.ctrl === o && seen[r.id] && r.nb.some((j) => g.regions[j].ctrl === me)) b.across += weigh(r.units.filter((u) => !u.dead && u.nat === o && u.kind !== 'fort'));
    }
    return b;
  };
  // (The late wars of 26 December 2026: Germany in July 1944, ten divisions in Berlin before an enemy of four hundred,
  // and 28 from Lille to Savoy "watch the border" of Belgium, Spain and Switzerland, at peace with it all war long.)
  // With the enemy near his capital, in the strength that makes a front hard pressed against all his side has there, one
  // corps watches each such border, and the others are wanted at home: Germany of July 1944, not Germany of September 1939,
  // nor Moscow of December 1941, whose own troops near it were three times the enemy's. Not the border of a country in an
  // alliance with one of his enemies: Italy may come in any month.
  const homePressed = cap >= 0 && fronts.some(hardPressed) && ((): boolean => {
    let ring = new Set([cap]);
    for (let k = 0; k < RESERVE_HOME; k++) ring = new Set([...ring].flatMap((j) => [j, ...g.regions[j].nb]));
    let his = 0, foe = 0;
    for (const j of ring) for (const u of g.regions[j].units) if (threat(u)) foe += seen[j] ? weigh([u]) : 0; else if (!u.dead && allied(g, u.nat, me)) his += weigh([u]);
    return foe > RESERVE_PRESSED * his;
  })();
  const spared = (o: string): boolean => homePressed && !Object.values(g.nations).some((e) => e.alive && atWar(g, me, e.id) && allied(g, e.id, o));
  const watched = (o: string): boolean => {
    const b = border(o), there = b.at.flatMap((id) => g.regions[id].units).filter((u) => !u.dead && allied(g, u.nat, me) && !leaving.has(u) && !marchesOff(g, u) && !(pool.get(u.reg)?.includes(u) && !stays.some((x) => x.corps.includes(u))));
    return there.some(realUnit) && (spared(o) || weigh(there) * YIELD_ODDS >= b.across);
  };
  const sworn = boundBy(g);
  // Who next door to an emptied coast would be its guard: a corps already counted on for another first, then the lightest.
  const covers = new Map<Corps, number>();
  const guardNear = (reg: number): Corps | null => g.regions[reg].nb.flatMap((j) => g.regions[j].units).filter((u) => allied(g, u.nat, me) && realUnit(u) && !leaving.has(u) && !marchesOff(g, u) && (covers.get(u) ?? 0) < RESERVE_COVER)
    .sort((a, b) => (covers.get(b) ?? 0) - (covers.get(a) ?? 0) || light(a, b))[0] ?? null;
  for (const [reg, cs] of pool) {
    const r = g.regions[reg];
    const holds = cs.filter((c) => holdsLine(g, c));
    stay('held', reg, holds);
    let go = cs.filter((c) => !holds.includes(c)), beside: Corps[] = [];
    const keep = (why: StayWhy, them: Corps[]): void => { stay(why, reg, them); go = go.filter((c) => !them.includes(c)); };
    keep('air', go.filter((c) => c.airborne));
    // (The small countries' playtest of 25 December 2026: the garrisons of Medan, Palembang and Ambon, 15% to 25% of a
    // division at their fullest, were "under half strength" every month of the war.) A garrison small by design is no worn
    // corps while it has half of its own full strength; it stays all the same.
    keep('post', go.filter((c) => c.str < RESERVE_WORN && c.full !== undefined && c.full < 1 && c.str >= RESERVE_WORN * c.full));
    keep('worn', go.filter((c) => c.str < RESERVE_WORN));
    keep('coast', go.filter((c) => covers.has(c)));
    // (promised.ts) Troops he promised an ally at this very place.
    if (sworn.size) keep('promise', go.filter((c) => sworn.has(c.id)));
    if (named.includes(reg)) keep('alarm', go);
    if (reg === quay) keep('plan', go);
    // (The southern army of a player's Japan, roads.ts: its landing forces wait on their quays.)
    keep('plan', go.filter((c) => seatHook.waits?.(g, c)));
    keep('camp', go.filter((c) => gathers(g, c)));
    go.sort(light);
    // (Those on the march away do not stay either: with them counted, one press after another in the same month freed the
    // last guards of a border, since the troops the first had sent still stood there.)
    const left = (): Corps[] => [...r.units, ...(r.garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, me) && !go.includes(u) && !marchesOff(g, u));
    // The capital keeps a corps, and as many as its alarm asks for: none may leave whose going would open the road to it.
    if (reg === cap) {
      if (!left().some(realUnit)) keep('capital', go.filter(realUnit).slice(0, 1));
      while (go.length && openRoad(g, me, seen, { gone: new Set(go) })) keep('capital', go.slice(-1));
      // (The small countries' playtest of 25 December 2026, find 15: the Netherlands led from Batavia, one press left one
      // corps of the five there, and a landing the month after ended the campaign.) The seat of a government in exile
      // keeps what a landing would need to be thrown back, the strongest first.
      while (go.some(fights) && weigh(left()) < asked) keep('capital', go.filter(fights).slice(-1));
    } else if (nearSeat && r.nb.includes(cap)) {
      // (Nor do the troops on that road, with an enemy two marches off: but for as many as the seat itself is short of. Find 25
      // of the same playtest: two corps "guard your capital: Bandoeng" next door, and nobody was left in Batavia.)
      const home: Corps[] = [];
      let lacks = seatRoad?.[reg] ? short : 0;
      for (const c of go.filter(fights).reverse()) { if (lacks <= 0) break; home.push(c); lacks -= c.divs * c.str; }
      if (!r.nb.some((j) => seen[j] && g.regions[j].units.some(threat))) for (const c of go.filter((c) => fights(c) && !home.includes(c)).reverse()) if (hearth.size < hearthRoom) hearth.add(c);
      keep('capital', go.filter((c) => !home.includes(c) && !hearth.has(c)));
      beside = home;
    }
    // A harbour or a coast that is worth something to him and that an enemy could land at: leftempty.ts's own reading of
    // a march of months. One corps stays, or all of them where he has landed or shelled lately.
    if (go.length && r.seas.length) {
      // (Troops next door can meet a landing there, those that stay themselves: each for RESERVE_COVER such places, and
      // whoever is counted on so does not leave after them.)
      const asked = coastAsks(g, me, reg, [...go, ...r.units.filter((u) => u.nat === me && !go.includes(u) && marchesOff(g, u))], seen), near = asked ? guardNear(reg) : null, asks = near ? '' : asked;
      if (near) covers.set(near, (covers.get(near) ?? 0) + 1);
      if (asks) keep('coast', asks === 'all' ? go : go.filter(realUnit).slice(0, 1));
      // (Nor is a beach left bare from which a landing could march on that seat: Semarang, two provinces from Batavia.)
      else if ((coasts.includes(reg) || around.has(reg)) && !left().some(realUnit)) keep('coast', go.filter(realUnit).slice(0, 1));
    }
    // Ground he has taken goes back to its people where nobody of his side stands in it or beside it (takenheld.ts).
    if (go.length && taken) {
      const holder = (q: Region): boolean => [...q.units, ...(q.garr ?? [])].some((u) => !u.dead && allied(g, q.ctrl, u.nat) && !go.includes(u) && !leaving.has(u) && !marchesOff(g, u));
      const lost = [reg, ...r.nb].some((j) => { const x = g.regions[j]; return allied(g, me, x.ctrl) && mustHold(g, x) && !holder(x) && !x.nb.some((k) => holder(g.regions[k])); });
      if (lost) keep('taken', go.slice(0, 1));
    }
    // On the border of a country that is no friend of his: enough of them not to be outweighed by the troops he can see across it.
    if (go.length) {
      // (The playtest of round five, find 7: nine German corps watched Switzerland's three divisions, one in every province
      // of the border. A country that shows so little is watched by those who stand there already, wherever on that border.)
      let across = 0, edge = false;
      for (const j of r.nb) {
        const o = g.regions[j].ctrl;
        if (!o || allied(g, me, o) || atWar(g, me, o) || !g.nations[o]?.alive || watched(o)) continue;
        edge = true;
        if (seen[j] && !spared(o)) across += weigh(g.regions[j].units.filter((u) => !u.dead && u.nat === o && u.kind !== 'fort'));
      }
      while (edge && go.some(realUnit) && (!left().some(realUnit) || weigh(left()) * YIELD_ODDS < across)) keep('border', go.filter(realUnit).slice(0, 1));
      // (Find 27 of the playtest of 25 December 2026: April 1940, nobody at Sidi Barrani, four Italian divisions at Bardia
      // beside it, and the two corps at Mersa Matruh behind it were shipped to France. Matruh fell the month Italy came in.)
      // Where nobody of his stands on that border, those one province behind it are its watch.
      const past = new Set<number>();
      for (const j of edge ? [] : r.nb) if (g.regions[j].ctrl === me && !g.regions[j].units.some((u) => allied(g, u.nat, me) && realUnit(u) && !leaving.has(u))) for (const k of g.regions[j].nb) {
        const o = g.regions[k].ctrl;
        if (o && seen[k] && !allied(g, me, o) && !atWar(g, me, o) && g.nations[o]?.alive && !spared(o) && !watched(o)) past.add(k);
      }
      let beyond = 0;
      for (const k of past) beyond += weigh(g.regions[k].units.filter((u) => !u.dead && u.nat === g.regions[k].ctrl && u.kind !== 'fort'));
      while (beyond > 0 && go.some(realUnit) && weigh(left()) * YIELD_ODDS < beyond) keep('border', go.filter(realUnit).slice(0, 1));
    }
    // A harbour far from home is not emptied for the front by one press, though no enemy could land there today.
    // (America's ships, September 1943, on the whole world: the only corps at Muscat, at Colombo, at Reykjavik.) The coast
    // guns of a fortress are no corps. (Find 35 of the playtest of 25 December 2026: April 1940, the only troops in Singapore
    // were shipped to Luxembourg, and its guns alone lost it the March after Japan came in, 5 wars of 5.)
    // (Find 43 of the same playtest: once war makes a front, the only corps of Rangoon marches by road to Mergui, that of
    // Singapore to Penang. To keep them was tried three ways, Britain from December 1940, eight months, the same dice.
    // Every harbour worth more than the place its corps marched to: 393 provinces on average against 399 in four pairs,
    // Penang lost in all four, Singapore saved in one. Only where the enemy weighs more than twice as much at that place:
    // 392 against 394 in five. Only where he could then walk in as well: 389 against 392 in three. With both of these Rangoon
    // was lost by February in two wars, without them in none. Half a division holds no Rangoon: what does is the row that
    // names it and the help the page offers, arrived.ts.)
    if (go.length && r.port && fronts.length && !road[reg] && (r.overseas || r.owner !== me) && !left().some((u) => u.kind !== 'fort' && realUnit(u))) keep('harbour', go.filter(realUnit).slice(0, 1));
    // No friendly road from here to any place at the front: over the sea, or cut off. (Where the places it leads to are
    // full they wait, and the page says that: nine corps at Lwow were told they had no road once the front had filled.)
    if (go.length && fronts.length && !road[reg]) {
      // (Of these as many as the seat is short of may go there, the strongest first.)
      const called: Corps[] = [];
      if (short > 0 && seatRoad?.[reg]) for (const c of go.filter(fights).reverse()) { if (short <= 0) break; called.push(c); short -= c.divs * c.str; }
      // (The newcomer's playtest of 26 December 2026, Italy after the fall of France: ten corps in Lyon, Savoy, Piedmont and
      // Lombardy, Greece the only front, and the page said "6 corps have no friendly road to the front" and offered no ship,
      // for they stood inland. Genoa was a march away.) A harbour their road leads to is as good as one they stand at.
      keep(r.seas.length || quayByRoad(reg) ? 'sea' : 'cut', go.filter((c) => !called.includes(c)));
    }
    for (const c of go) { leaving.add(c); waiting.push(c); if (beside.includes(c) && road[reg]) short -= c.divs * c.str; }
  }
  const thin = (a: FrontPlace, b: FrontPlace): number => wants(b) - wants(a) || Number(g.regions[b.region].ctrl === me) - Number(g.regions[a.region].ctrl === me) || a.region - b.region;
  const near = waiting.length ? joined(g, me, [...new Set(waiting.map((c) => c.reg))]) : null;
  if (near) room = room.filter((f) => near[f.region]);
  let places = 0;
  if (probe) for (const f of room) { const more: Corps[] = []; while (more.length < 5 && takesOneMore(g, f, more, probe)) more.push(probe); places += more.length; }
  fronts.sort(thin);
  // (Or none near them has: those a hard pressed front keeps, RESERVE_NEAR, close up behind it.)
  const behind = near && (places < waiting.length || fronts.some(hardPressed)) ? behindOf(g, me, fronts, bound, waiting).filter((b) => near[b.region]) : [];
  let close = 0, at = 0;
  for (const b of behind) { const here = waiting.filter((c) => c.reg === b.region).length, spare = spareBehind(b); at += Math.min(here, spare); close += Math.max(0, spare - here); }
  // (The newcomer's night, 26 December 2026: Germany of June 1941, France beaten, Spain an ally, and its long campaign asks for the
  // Soviet Union, at peace. 57 corps in Germany and France "find no place: the front is full", for Gibraltar beside Spain was a front with
  // room for one corps, and with a front the border was never looked at.) Those left over go to that border, after every place in the war he has.
  let aimed: FrontPlace[] = [];
  const there: Corps[] = [];
  if (!eve && near && probe && places + close + at < waiting.length) {
    const next = aimedAt(g, me), line = new Set(fronts.map((f) => f.region)), waits = new Set(waiting);
    for (const f of next.size ? frontsOf(g, me, seen, bound, next) : []) {
      if (line.has(f.region) || !near[f.region]) continue;
      // (Of those that wait there a place nobody is seen beside wants a guard only: the others may go on.)
      const here = f.held.filter((c) => waits.has(c)), guard = f.held.filter((c) => !waits.has(c) && fights(c)).length + f.coming.length;
      const keep = f.weight > 0 ? here : here.slice(0, Math.max(0, (f.dark ? RESERVE_DARK : RESERVE_QUIET) - guard));
      there.push(...keep);
      aimed.push({ ...f, held: f.held.filter((c) => !waits.has(c) || keep.includes(c)) });
    }
    aimed = open(aimed).sort(thin);
  }
  return { waiting, fronts, room: room.sort(thin), places, behind, close, border: aimed, there, ready: Math.max(0, Math.min(at, waiting.length - places)), stays, eve, ...(homePressed ? { home: true } : {}), ...(hearth.size ? { hearth: { corps: hearth, near: new Set(hearthPlaces.map((f) => f.region)) } } : {}) };
}

/**
 * The provinces just behind these places at the front (the playtest of round five, find 2: September 1941, the front full,
 * and 22 corps left on the Saar and at Warsaw, three to five months from the ground that opened next): his side's, no
 * front themselves, a road away from one. Each is as urgent as what its place at the front is short of against the enemy
 * beside it. `held` leaves the corps that wait out: where they go is what is being asked.
 */
function behindOf(g: Game, me: string, fronts: FrontPlace[], bound: Map<number, Corps[]>, waiting: Corps[]): FrontPlace[] {
  const line = new Set(fronts.map((f) => f.region)), by = new Map<number, FrontPlace>(), waits = new Set(waiting);
  for (const f of fronts) for (const j of g.regions[f.region].nb) {
    const r = g.regions[j], had = by.get(j);
    const weight = f.weight > 0 ? Math.max(0.5, f.weight - weigh(f.held) - weigh(f.coming)) : 0;
    if (had) { had.behind!.push(f.region); had.foes = Math.max(had.foes, f.foes); had.weight = Math.max(had.weight, weight); had.dark ||= f.dark; continue; }
    if (line.has(j) || !allied(g, me, r.ctrl) || !allied(g, me, fieldCtrl(g, r)) || hostileUnits(g, r, me).length) continue;
    by.set(j, { region: j, war: f.war, foes: f.foes, weight, dark: f.dark, held: r.units.filter((u) => !u.dead && allied(g, u.nat, me) && !waits.has(u)), coming: (bound.get(j) ?? []).filter((c) => c.reg !== j), behind: [f.region] });
  }
  return [...by.values()];
}

/** One corps' way to a place: the weeks its road takes, and the months from this one (0: there this month). */
export interface ReserveWay { c: Corps; cost: number; months: number; /** By ship, where that is there so much sooner (byShip). */ sea?: SeaMarch }
/** What one press would send to one place, the nearest corps first. */
export interface ReserveGoal { front: FrontPlace; send: ReserveWay[]; /** The last of them is there in so many months (0: this month). */ months: number }
export interface ReservePlan {
  now: Reserves;
  goals: ReserveGoal[];
  /** Where those go that the front has no room for: the provinces just behind it (`front.behind`). And those that stand there already. */
  close: ReserveGoal[];
  ready: Corps[];
  /** Where those go that find no place there either: the border his campaign asks for (Reserves.border). And those of them that stand on it already. */
  border: ReserveGoal[];
  there: Corps[];
  /** Waiting corps the plan has no place for: every place full, or none within RESERVE_FAR months. */
  full: Corps[];
  far: Corps[];
  /** Waiting corps that no road gets to a place with room: every way there runs through a province full of troops that stay (wallsOf). */
  jam: Corps[];
  /** Waiting corps on wheels or tracks that the bridges down keep from a place with room, by the bridges: those that keep most of them first. */
  cut: BridgeCut[];
  /** For `jam`: the full provinces their road would run through, and the place with room beyond them; the one that keeps most of them back. */
  block?: { full: number[]; to: number };
  /** Waiting corps whose only place is an ally's front more than LONE_FAR months off, where each would stand without another of his. */
  lone: Corps[];
  /** Waiting corps that find the front full, and the nearest ground behind it with room more than LONE_FAR months off behind an ally's troops alone. */
  late: Corps[];
}

/** Corps held back by one river: its bridges, the place beyond with room that the most of them would go to, and who they are. */
export interface BridgeCut { over: Crossing; to: number; corps: Corps[] }

const monthsOf = (c: Corps, cost: number): number => (cost <= c.ap ? 0 : c.ap <= 0 ? marchMonths(c, cost) : 1 + marchMonths(c, Math.max(1, cost - c.ap)));
/** The same as the player reads it: months from this one until it is there (0: this month; 1: next month), as the note after the order counts them. (The playtest of 25 December 2026, find 32: the row said one month more than the note, and the note was right.) */
export const monthsAway = (w: ReserveWay): number => (w.sea ? w.sea.arrives : w.months > 1 && w.c.ap > 0 ? w.months - 1 : w.months);

/** What came of sharing corps out: who goes where, and why the others found no place (ReservePlan has the same four). `cut` names each corps' bridges. */
interface Shared { goals: ReserveGoal[]; full: Corps[]; far: Corps[]; jam: Corps[]; cut: { c: Corps; over: Crossing; to: number }[] }
/**
 * These corps shared out over these places: the place that wants a corps most is served first (`wants`, reckoned again
 * with each corps given it), by the corps with the shortest road to it; a place holds what it has room for, those
 * already on their way counted. Then any two of them change goals where that shortens their roads together. Guns and
 * engineers go last, and only where troops that fight stand or are sent. `pressed`: the places at the front that a corps
 * near them is not marched away from (RESERVE_NEAR). `most`: the longest march to each place, in months.
 */
export function shareOut(g: Game, pool: readonly Corps[], fronts: readonly FrontPlace[], pressed: readonly FrontPlace[] = [], hearth?: Reserves['hearth'], most: (to: number) => number = () => RESERVE_FAR): Shared {
  const grounds = new Map<string, ReturnType<typeof farGround>>(), walls = wallsOf(g, g.human!, pool);
  // (`through`: the road as it would be with no province full. 'mended': and with every bridge standing.)
  const groundOf = (c: Corps, through: boolean | 'mended'): ReturnType<typeof farGround> => {
    const key = `${c.reg}|${c.kind}|${c.nat}|${through}`;
    let ground = grounds.get(key);
    if (!ground) grounds.set(key, (ground = farGround(g, c, through ? undefined : walls, through === 'mended')));
    return ground;
  };
  const tied = new Map<Corps, boolean>(), seat = fronts.find((f) => f.seat)?.region;
  /** Whether a front near it is hard pressed. */
  const isTied = (c: Corps): boolean => {
    let t = tied.get(c);
    if (t === undefined) tied.set(c, (t = pressed.length > 0 && pressed.some((f) => { const end = groundOf(c, false).get(f.region); return !!end && monthsOf(c, end.cost) <= RESERVE_NEAR; })));
    return t;
  };
  const way = (c: Corps, to: number, through: boolean | 'mended' = false): ReserveWay | null => {
    if (c.reg === to) return { c, cost: 0, months: 0 };
    if (hearth?.corps.has(c) && !hearth.near.has(to)) return null;
    const end = groundOf(c, through).get(to);
    if (!end) return null;
    const months = monthsOf(c, end.cost);
    return months > most(to) || (months > RESERVE_NEAR && to !== seat && isTied(c)) ? null : { c, cost: end.cost, months };
  };
  const sent = new Map<FrontPlace, ReserveWay[]>(fronts.map((f) => [f, []]));
  const full: Corps[] = [], far: Corps[] = [], jam: Corps[] = [], cut: Shared['cut'] = [];
  /** The bridges that keep it from the nearest place that would take it, were they standing. */
  const shutBridges = (c: Corps, takes: (f: FrontPlace) => boolean): Shared['cut'][number] | null => {
    if (!onWheels(c.kind)) return null;
    const ways = fronts.filter(takes).map((f) => way(c, f.region, 'mended') && { to: f.region, cost: groundOf(c, 'mended').get(f.region)?.cost ?? 0 }).filter((x) => x !== null).sort((a, b) => a.cost - b.cost || a.to - b.to);
    for (const { to } of ways) { const over = bridgeInTheWay(g, c, to, groundOf(c, 'mended')); if (over) return { c, over, to }; }
    return null;
  };
  const give = (cs: Corps[], may: (f: FrontPlace) => boolean): void => {
    let left = [...cs];
    while (left.length) {
      const order = fronts.filter(may).map((f) => ({ f, w: wants(f, sent.get(f)!.map((x) => x.c)), own: g.regions[f.region].ctrl === g.human })).sort((a, b) => b.w - a.w || Number(b.own) - Number(a.own) || a.f.region - b.f.region);
      let done = false;
      for (const { f } of order) {
        const there = sent.get(f)!, had = there.map((x) => x.c);
        let best: ReserveWay | null = null;
        for (const c of left) {
          const w = way(c, f.region);
          if (!w || (best && (w.months > best.months || (w.months === best.months && w.cost >= best.cost)))) continue;
          if (takesOneMore(g, f, had, c)) best = w;
        }
        if (!best) continue;
        there.push(best);
        left = left.filter((c) => c !== best!.c);
        done = true;
        break;
      }
      if (!done) break;
    }
    for (const c of left) {
      // (One that a hard pressed front near it keeps finds that front full.)
      if (fronts.some((f) => way(c, f.region)) || isTied(c)) { full.push(c); continue; }
      const takes = (f: FrontPlace): boolean => takesOneMore(g, f, sent.get(f)!.map((x) => x.c), c), open = fronts.filter((f) => way(c, f.region, true));
      if (open.some(takes)) { jam.push(c); continue; }
      const shut = shutBridges(c, takes);
      if (shut) cut.push(shut); else (open.length ? full : far).push(c);
    }
  };
  give(pool.filter(fights), () => true);
  // (Two corps whose roads cross change goals: the one in Hanover for Riga and the one in Vienna for Odessa, not the other way about.)
  const rows = [...sent.values()];
  for (let pass = 0, moved = true; moved && pass < 4; pass++) {
    moved = false;
    for (let a = 0; a < rows.length; a++) for (let b = a + 1; b < rows.length; b++) for (let i = 0; i < rows[a].length; i++) for (let k = 0; k < rows[b].length; k++) {
      const x = rows[a][i], y = rows[b][k], fa = fronts[a], fb = fronts[b];
      const p = way(y.c, fa.region), q = way(x.c, fb.region);
      if (!p || !q || p.cost + q.cost >= x.cost + y.cost || Math.max(p.months, q.months) > Math.max(x.months, y.months)) continue;
      if (!takesOneMore(g, fa, rows[a].filter((z) => z !== x).map((z) => z.c), y.c) || !takesOneMore(g, fb, rows[b].filter((z) => z !== y).map((z) => z.c), x.c)) continue;
      rows[a][i] = p; rows[b][k] = q; moved = true;
    }
  }
  give(pool.filter((c) => !fights(c)), (f) => [...f.held, ...f.coming, ...sent.get(f)!.map((x) => x.c)].some(fights));
  const goals = fronts.filter((f) => sent.get(f)!.length).map((f) => {
    const send = sent.get(f)!.sort((a, b) => a.months - b.months || a.cost - b.cost || a.c.id - b.c.id);
    return { front: f, send, months: Math.max(...send.map((x) => x.months)) };
  });
  return { goals, full, far, jam, cut };
}

/** The plan of a reading, kept as long as the reading is: the page asks for it four times, and the chief's list once. */
const keptPlan = new WeakMap<Reserves, ReservePlan>();
/** Who would go where at one press, before anything is ordered; null where reservesOf is. */
export function planReserves(g: Game, seen?: Uint8Array, named: readonly number[] = []): ReservePlan | null {
  const now = reservesOf(g, seen, named), had = now && keptPlan.get(now);
  if (!now || had) return had || null;
  // (Those whose road leads to no place with room find none, however much there is beyond the sea.)
  const road = joined(g, g.human!, now.room.map((f) => f.region));
  let pressed = now.fronts.filter(hardPressed);
  const all = shareOut(g, now.waiting.filter((c) => road[c.reg]), now.room, pressed, now.hearth);
  // (With the troops this press brings them some of those fronts are hard pressed no longer. The corps they kept are then
  // free for the others, at the same press and not at a second one.)
  while (all.full.length) {
    const more = new Map(all.goals.map((x) => [x.front, x.send.map((w) => w.c)]));
    const with_ = (f: FrontPlace): FrontPlace => (more.has(f) ? { ...f, coming: [...f.coming, ...more.get(f)!] } : f);
    const still = pressed.filter((f) => hardPressed(with_(f)));
    if (still.length === pressed.length) break;
    pressed = still;
    const again = shareOut(g, all.full, now.room.map(with_), pressed, now.hearth);
    for (const x of again.goals) {
      const had = all.goals.find((y) => y.front.region === x.front.region);
      if (!had) { all.goals.push(x); continue; }
      had.send = [...had.send, ...x.send].sort((a, b) => a.months - b.months || a.cost - b.cost || a.c.id - b.c.id);
      had.months = Math.max(had.months, x.months);
    }
    all.full = again.full; all.far.push(...again.far); all.jam.push(...again.jam); all.cut.push(...again.cut);
  }
  const at = new Map(now.room.map((f, k) => [f.region, k]));
  all.goals.sort((a, b) => at.get(a.front.region)! - at.get(b.front.region)!);
  const ours = (f: FrontPlace): boolean => g.regions[f.region].ctrl === g.human || [...f.held, ...f.coming].some((c) => c.nat === g.human);
  const alone = all.goals.filter((x) => x.send.length === 1 && x.months > LONE_FAR && !ours(x.front)), lone = alone.map((x) => x.send[0].c);
  const plan = { ...all, goals: all.goals.filter((x) => !alone.includes(x)) };
  // (Those that guard the capital are never sent to stand behind some other place.)
  const athome = (c: Corps): boolean => !!now.hearth?.corps.has(c), back = closeUp(g, [...plan.full, ...plan.jam, ...plan.cut.map((x) => x.c), ...plan.far, ...now.waiting.filter((c) => !road[c.reg])].filter((c) => !athome(c)), now, pressed);
  // (Those that a full province or a river keeps from a place at the front are said so, also where they find one just behind it: the way can be opened, moves-jams.ts.)
  const placed = new Set([...back.ready, ...back.goals.flatMap((x) => x.send.map((y) => y.c))]), jam = [...new Set([...plan.jam, ...back.jam.filter((c) => !placed.has(c))])];
  // (Bridges next, and one whose place at the front lies too far off but that finds the ground behind a nearer one full is one of the many that find no place.)
  const cut = cutsOf([...plan.cut, ...back.cut.filter((x) => !placed.has(x.c))].filter((x) => !jam.includes(x.c))), said = new Set([...jam, ...cut.flatMap((x) => x.corps)]);
  const but = (cs: Corps[]): Corps[] => [...new Set(cs)].filter((c) => !said.has(c) && !placed.has(c)), full = but([...back.full, ...back.off.filter((c) => !plan.far.includes(c)), ...[...plan.full, ...plan.far].filter(athome)]);
  const late = but(back.late).filter((c) => !plan.far.includes(c) && !full.includes(c));
  // (Never by ship: a border at peace is no place to take the ships for.)
  const there = now.there.filter((c) => full.includes(c)), free = now.border.length ? full.filter((c) => !athome(c) && !there.includes(c)) : [], border = free.length ? shareOut(g, free, now.border).goals : [];
  const gone = new Set([...there, ...border.flatMap((x) => x.send.map((w) => w.c))]);
  const out: ReservePlan = { now, goals: plan.goals, close: back.goals, ready: back.ready, border, there, full: full.filter((c) => !gone.has(c)), far: but([...plan.far, ...back.far]).filter((c) => !full.includes(c) && !late.includes(c)), jam, cut, lone, late };
  byShip(g, out);
  if (jam.length) out.block = blockOf(g, out);
  keptPlan.set(now, out);
  return out;
}

/**
 * Of the corps of a plan by road, those that a ship brings to the same place SEA_SPARES months sooner, on no dangerous crossing, go by
 * ship as a click on the map sends them (marches.ts seaGround), as many as his ships can carry this month. (The newcomer's second night, 26 December 2026: BRING THE RESERVES UP sent
 * two American corps from Palestine to Lashio, "there in about 5 months", where a click on the map ships them there in one; and
 * a British corps from Luderitz walked five months to Sinai, in front of Cairo.)
 */
function byShip(g: Game, plan: ReservePlan): void {
  let ships = liftLeft(g, g.human!);
  for (const goal of [...plan.goals, ...plan.close]) {
    for (const x of goal.send) {
      if (ships <= 0) return;
      if (x.months <= SEA_SPARES + 1) continue;
      const by = planSeaMarch(g, x.c, goal.front.region);
      if (!by.ok || !by.way || by.way.risk >= SEA_DANGER || by.way.arrives + SEA_SPARES > monthsAway(x)) continue;
      x.sea = by.way; ships--;
    }
    goal.send.sort((a, b) => monthsAway(a) - monthsAway(b) || a.cost - b.cost || a.c.id - b.c.id);
  }
}

/**
 * What holds the corps of `jam` up: of the full provinces on each one's shortest road to a place that still takes one
 * more, the last before that place, where room must be made first. The place most of them would go to is named, with every
 * such province before it. (The playtest of 26 December 2026: Germany, February 1942, six corps behind Luxembourg with five
 * in it, one corps in Sedan beyond it, and a line that named neither.)
 */
function blockOf(g: Game, plan: ReservePlan): ReservePlan['block'] {
  const walls = wallsOf(g, g.human!, plan.now.waiting), sent = new Map([...plan.goals, ...plan.close].map((x) => [x.front.region, x.send.map((w) => w.c)]));
  const by = new Map<number, Map<number, number>>(), grounds = new Map<number, ReturnType<typeof farGround>>();
  for (const c of plan.jam) {
    const ground = grounds.get(c.reg) ?? farGround(g, c);
    grounds.set(c.reg, ground);
    const f = plan.now.room.filter((x) => ground.has(x.region) && takesOneMore(g, x, sent.get(x.region) ?? [], c)).sort((a, b) => ground.get(a.region)!.cost - ground.get(b.region)!.cost || a.region - b.region)[0];
    if (!f) continue;
    let at = ground.get(f.region)!.prev;
    while (at >= 0 && at !== c.reg && !walls(at)) at = ground.get(at)!.prev;
    if (at < 0 || at === c.reg) continue;
    const full = by.get(f.region) ?? new Map<number, number>();
    by.set(f.region, full.set(at, (full.get(at) ?? 0) + 1));
  }
  const sum = (m: Map<number, number>): number => [...m.values()].reduce((a, b) => a + b, 0);
  const most = [...by].sort((a, b) => sum(b[1]) - sum(a[1]) || a[0] - b[0])[0];
  return most && { to: most[0], full: [...most[1]].sort((a, b) => b[1] - a[1] || a[0] - b[0]).map(([id]) => id) };
}

/** Those corps by the bridges that hold them, each corps once; the place named is the one the most of them would go to. */
function cutsOf(all: Shared['cut']): BridgeCut[] {
  const by = new Map<Crossing, Shared['cut']>(), seen = new Set<Corps>();
  for (const x of all) { if (seen.has(x.c)) continue; seen.add(x.c); by.set(x.over, [...(by.get(x.over) ?? []), x]); }
  const most = (xs: Shared['cut']): number => { const n = new Map<number, number>(); for (const x of xs) n.set(x.to, (n.get(x.to) ?? 0) + 1); return [...n].sort((a, b) => b[1] - a[1] || a[0] - b[0])[0][0]; };
  return [...by].map(([over, xs]) => ({ over, to: most(xs), corps: xs.map((x) => x.c) })).sort((a, b) => b.corps.length - a.corps.length || a.to - b.to);
}

/** The corps that stay in a full province at the front when others of it go on to make room behind them. */
const STEP_LEAVES = 2;
/** Who could go on this month from a full province to the place with room beyond it, so that those held up behind find room there. */
export interface StepOn { from: number; to: number; go: Corps[] }
/**
 * The way out of a jam (ReservePlan.block): of his own corps in the first full province that has some to spare, those that
 * can be at the place beyond it this month, the fresh ones first; no more than it has room for, than can take their place
 * by next month, or than leave STEP_LEAVES that fight where they stood. Null where none can.
 */
export function stepOn(g: Game, plan: ReservePlan): StepOn | null {
  const b = plan.block, place = b && plan.now.room.find((f) => f.region === b.to);
  if (!b || !place) return null;
  for (const from of b.full) {
    const here = g.regions[from].units.filter((c) => !c.dead && c.nat === g.human && fights(c)), go: Corps[] = [];
    const next = plan.jam.filter((c) => fights(c) && monthsOf(c, farGround(g, c).get(from)?.cost ?? Infinity) <= 2).length;
    const could = here.filter((c) => canOrder(g, c) && c.town === undefined && !c.job && c.joint === undefined && marchOf(g, c) < 0 && !holdsLine(g, c) && c.ap > 0 && c.str >= RESERVE_WORN && (farGround(g, c).get(b.to)?.cost ?? Infinity) <= c.ap);
    for (const c of could.sort((x, y) => y.str - x.str || x.id - y.id)) if (go.length < next && here.length - go.length > STEP_LEAVES && takesOneMore(g, place, go, c)) go.push(c);
    if (go.length) return { from, to: b.to, go };
  }
  return null;
}

/** The corps the front has no room for, brought up close behind it: those that stand there stay, up to what a province keeps, and the rest are shared out as at the front, the most urgent place first and the shortest road to it. */
function closeUp(g: Game, pool: Corps[], now: Reserves, pressed: readonly FrontPlace[]): Shared & { ready: Corps[]; /** Those no road leads there from, and all of them where there is no such place. */ off: Corps[]; /** Of `far`, those that LONE_FAR keeps back, not RESERVE_FAR. */ late: Corps[] } {
  const behind = now.behind;
  if (!pool.length || !behind.length) return { goals: [], ready: [], full: [], far: [], jam: [], cut: [], off: pool, late: [] };
  const ready: Corps[] = [], places = behind.map((b) => {
    const here = pool.filter((c) => c.reg === b.region).slice(0, spareBehind(b));
    ready.push(...here);
    return { ...b, held: [...b.held, ...here] };
  });
  const rest = pool.filter((c) => !ready.includes(c)), road = joined(g, g.human!, behind.map((b) => b.region));
  // (Behind an ally's troops alone nobody waits who is long on the way: see LONE_FAR.)
  const his = (f: FrontPlace | undefined): boolean => !!f && (g.regions[f.region].ctrl === g.human || [...f.held, ...f.coming].some((c) => c.nat === g.human && c.kind !== 'fort'));
  const own = new Set(behind.filter((b) => his(b) || b.behind!.some((id) => his(now.fronts.find((f) => f.region === id)))).map((b) => b.region));
  const out = shareOut(g, rest.filter((c) => road[c.reg]), places, pressed, undefined, (to) => (own.has(to) ? RESERVE_FAR : LONE_FAR));
  const grounds = new Map<string, ReturnType<typeof farGround>>(), groundOf = (c: Corps): ReturnType<typeof farGround> => { const key = `${c.reg}|${c.kind}`, had = grounds.get(key) ?? farGround(g, c); grounds.set(key, had); return had; };
  const late = out.far.filter((c) => { const ground = groundOf(c); return behind.some((b) => { const end = ground.get(b.region); return !!end && monthsOf(c, end.cost) <= RESERVE_FAR; }); });
  // (The second night of whole campaigns, 26 December 2026: SEND ONE CORPS UP, and "Nobody could be sent. LXXXV Artillery
  // Corps is there already", in 5 of 54 German months.) Guns given a place beside the corps they stand with stay there: no order sends them.
  const goals = out.goals.map((x) => ({ ...x, send: x.send.filter((w) => w.c.reg !== x.front.region) })).filter((x) => x.send.length);
  ready.push(...out.goals.flatMap((x) => x.send.filter((w) => w.c.reg === x.front.region).map((w) => w.c)));
  return { goals, ready, full: out.full, far: out.far, jam: out.jam, cut: out.cut, off: rest.filter((c) => !road[c.reg]), late };
}

/** The waiting corps that the war he has finds no place for by road: those with none at all, those too far away, behind a full province, and those the plan puts on the border of a country at peace. */
export const idleOf = (p: ReservePlan): Corps[] => [...p.full, ...p.far, ...p.jam, ...p.there, ...p.border.flatMap((x) => x.send.map((w) => w.c))];
/** Orders the plan, or the part of it for one place: each corps a march by the order a click on the map gives, by ship where the plan says so (`ships` false: all by road). What came of it: who set out or arrived, and who could not. */
export function sendReserves(g: Game, plan: ReservePlan, only = -1, ships = true): { went: ReserveWay[]; goals: ReserveGoal[]; stayed: { c: Corps; why: string }[] } {
  const went: ReserveWay[] = [], stayed: { c: Corps; why: string }[] = [], goals: ReserveGoal[] = [];
  for (const goal of [...plan.goals, ...plan.close, ...plan.border]) {
    if (only >= 0 && goal.front.region !== only) continue;
    const send: ReserveWay[] = [];
    for (const x of goal.send) {
      const sea = x.sea && ships ? orderSeaMarch(g, x.c, goal.front.region) : null, by = !!sea && (sea.kept || sea.moved > 0);
      const done = by ? sea : orderMarch(g, x.c, goal.front.region, true);
      if (by && sea.kept) forTheFront(g, x.c);
      if (done.why) stayed.push({ c: x.c, why: done.why }); else send.push({ ...x, sea: by ? x.sea : undefined, months: done.kept ? Math.max(1, done.months) : 0 });
    }
    went.push(...send);
    if (send.length) goals.push({ front: goal.front, send, months: Math.max(...send.map((x) => x.months)) });
  }
  return { went, goals, stayed };
}

// ---- NEW CORPS GO TO -----------------------------------------------------------------------------------------------

const NEW_TO = 'newto';
/** Where his new corps are to go: they stay where they form (no order), the thinnest front, or a province. */
export type NewTo = { to: 'home' } | { to: 'front' } | { to: 'place'; region: number };
export function newCorpsTo(g: Game): NewTo {
  const v = g.flags[NEW_TO];
  if (v === undefined || v < 1) return { to: 'home' };
  return v >= 2 && g.regions[v - 2] ? { to: 'place', region: v - 2 } : { to: 'front' };
}
/** His standing order for new corps: 'home' takes it back, and leaves nothing in the save. True where it was given. */
export function setNewCorpsTo(g: Game, to: NewTo): boolean {
  if (!g.human || !g.nations[g.human]?.alive) return false;
  if (to.to === 'home') delete g.flags[NEW_TO];
  else if (to.to === 'front') g.flags[NEW_TO] = 1;
  else {
    const r = g.regions[to.region];
    if (!r || !allied(g, g.human, r.ctrl)) return false;
    g.flags[NEW_TO] = to.region + 2;
  }
  return true;
}

/** "2 at Lublin and 1 at Pskov": how many go to each place. */
const sharesOf = (g: Game, goals: { region: number; n: number }[]): string => {
  const said = goals.map((x) => `${x.n} to ${placeName(g.regions[x.region].name)}`);
  return said.length > 1 ? `${said.slice(0, -1).join(', ')} and ${said[said.length - 1]}` : said[0] ?? '';
};

/**
 * As his month opens, after the marches of the month (advanceMarches): each corps raised for him that became ready with
 * it (the news marks them: `ready: 'corps'`) sets out for the place he named for new corps. Where that place is no
 * longer his side's, has no room, or no road leads there, the thinnest front takes its place, and the line says why.
 * One line of news for all of them; null where he has given no such order, or no corps is ready. A corps he has given
 * an order already is left alone.
 */
export function sendNewCorps(g: Game): MarchLine | null {
  const me = g.human, order = newCorpsTo(g);
  if (!me || order.to === 'home' || !humanUp(g) || onEve(g)) return null;
  // (Where each formed, as the news of it says: one that stands elsewhere has had its order.)
  const ready = new Map<number, number | undefined>();
  for (let i = g.headlines.length - 1; i >= 0 && g.headlines[i].turn === g.turn; i--) { const h = g.headlines[i]; if (h.ready === 'corps' && h.nat === me && h.unit !== undefined) ready.set(h.unit, h.region); }
  const born = g.corps.filter((c) => ready.has(c.id) && (ready.get(c.id) ?? c.reg) === c.reg && !c.dead && c.nat === me && c.kind !== 'fort' && c.town === undefined && !c.job && canOrder(g, c) && marchOf(g, c) < 0);
  if (!born.length) return null;
  const gone: { c: Corps; region: number; months: number; close: boolean }[] = [];
  const send = (c: Corps, to: number, close = false): boolean => {
    const done = orderMarch(g, c, to, order.to !== 'place' || to !== order.region);
    if (!done.why) gone.push({ c, region: to, months: done.kept ? Math.max(1, done.months) : 0, close });
    return !done.why;
  };
  let left = born, because = '', there = 0;
  if (order.to === 'place') {
    const r = g.regions[order.region], place = placeName(r.name, true);
    there = born.filter((c) => c.reg === r.id).length;
    left = born.filter((c) => c.reg !== r.id);
    if (!allied(g, me, r.ctrl) || hostileUnits(g, r, me).length) because = `${place} is ${allied(g, me, r.ctrl) ? 'under siege' : "no longer your side's"}`;
    else {
      const bound = g.corps.filter((c) => !c.dead && c.reg !== r.id && marchOf(g, c) === r.id), rest: Corps[] = [];
      for (const c of left) {
        if (!roomForAll(g, r, [...bound, c])) { because ||= `${place} has no room for ${left.length === 1 ? 'it' : 'more'}`; rest.push(c); }
        else if (send(c, r.id)) bound.push(c);
        else { because ||= `no road leads to ${placeName(r.name)}`; rest.push(c); }
      }
      left = rest;
    }
    if (!left.length && !gone.length) return null; // (they formed in the place itself)
  }
  let why = '';
  if (left.length) {
    const now = reservesOf(g), pool = left;
    const out = now ? shareOut(g, pool, now.room.filter((f) => f.region !== (order.to === 'place' ? order.region : -1))) : null;
    for (const goal of out?.goals ?? []) for (const x of goal.send) send(x.c, goal.front.region);
    left = pool.filter((c) => !gone.some((x) => x.c === c));
    // (Where the front is full they come up close behind it, as the reserves do.)
    for (const goal of now && left.length ? closeUp(g, left, now, []).goals : []) for (const x of goal.send) send(x.c, goal.front.region, true);
    left = left.filter((c) => !gone.some((x) => x.c === c));
    why = !now?.fronts.length ? 'no enemy stands beside your ground' : !now.room.length || out!.full.some((c) => left.includes(c)) ? 'the front has no room for more' : out!.jam.some((c) => left.includes(c)) ? 'every road to the front runs through a full province' : out!.cut.some((x) => left.includes(x.c)) ? `the bridges over the ${riverName(out!.cut.find((x) => left.includes(x.c))!.over)} are down` : 'no road of a few months leads to the front';
  }
  const by = new Map<number, { region: number; n: number; months: number }>();
  for (const x of gone) { const t = by.get(x.region) ?? { region: x.region, n: 0, months: 0 }; t.n++; t.months = Math.max(t.months, x.months); by.set(x.region, t); }
  const goals = [...by.values()].sort((a, b) => b.n - a.n || a.region - b.region), last = Math.max(0, ...goals.map((x) => x.months));
  const n = gone.length, parts: string[] = [];
  if (n) {
    const who = n === 1 ? `A new corps, ${gone[0].c.name},` : `${n} new corps`, are = n === 1 && !manyName(gone[0].c.name) ? 'is' : 'are';
    const near = last === 0;
    const where = goals.length === 1 ? placeName(g.regions[goals[0].region].name) : '';
    parts.push(near ? `${who} ${n === 1 ? 'has' : 'have'} marched ${where ? `to ${where}` : `up: ${sharesOf(g, goals)}`}.`
      : `${who} ${are} on the road ${where ? `to ${where}` : `to the front, ${sharesOf(g, goals)}`}: ${aboutMonths(last)}.`);
    if (because) parts.push(`${because[0].toUpperCase()}${because.slice(1)}, so ${n === 1 ? 'it goes' : 'the others go'} to the thinnest front.`.replace('the others go', goals.some((x) => order.to === 'place' && x.region === order.region) ? 'the others go' : 'they go'));
    const close = gone.filter((x) => x.close).length;
    if (close) parts.push(`The front has no room for ${close < n ? `${close} of them` : n === 1 ? 'it' : 'them'} yet: ${close === 1 ? 'it stands' : 'they stand'} ready just behind.`);
  }
  if (left.length) {
    const at = [...new Set(left.map((c) => placeName(g.regions[c.reg].name)))];
    parts.push(`${left.length === 1 ? `A new corps, ${left[0].name},` : `${left.length} new corps`} ${left.length === 1 ? 'waits' : 'wait'} at ${at.length > 1 ? `${at.slice(0, -1).join(', ')} and ${at[at.length - 1]}` : at[0]} for your orders: ${because ? `${because}, and ` : ''}${why}.`);
  }
  if (!parts.length || (there && !n && !left.length)) return null;
  const note = parts.join(' '), region = goals[0]?.region ?? left[0].reg;
  headline(g, 'info', note, me, region);
  return { note, region, corps: born.map((c) => c.id) };
}
