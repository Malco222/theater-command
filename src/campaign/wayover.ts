// The way to an enemy overseas (release 2, behind g.flags.wayover; the find, the switch and the numbers: wayoverrule.ts).
//
//   waysOver    for each great enemy his army cannot march to: the crossing his staff would take to get at it. The beach is
//               a shore joined by land to that enemy's capital (or, where no harbour of his side has one in reach, a harbour
//               of the enemy's from which one is: the next step toward it); the quay is the harbour of his side from which
//               the crossing is safest and at which a landing force stands soonest. With it: who would go and by when, what
//               is seen on the beach, the chance his staff gives the landing, and what still bars the way.
//   takeWay     the one press: the crossing is named as his plan (navy.ts planCrossing: his admirals, his air staff and his
//               yards work for it where he has handed them those desks), and the corps are ordered to the quay, each by
//               the order a click on the map gives (marches.ts).
//   wayNow      the first of them in a few words, for the chief's list and the page's other halves.
//
// It reads the war and what his map shows: a beach he cannot see is named as that and never judged. It lands nobody: the
// landing is always his own order. The player's own; no computer country asks anything here, and with the switch off
// nothing is read.
import { beachFields, skyDenies, skyKept, skyNeed, skyReadingKept, type BeachField } from './air';
import { STRENGTH, ashoreSays, playersEye, reckon, type PlayersEye, type Told } from './ashore';
import { byHand } from './depth';
import { majorsOf } from './diplomacy';
import { flagName } from './flagnames';
import { allied, assess, atWar, ensureSupply, fights, hostileUnits, placeName, roomForAll } from './game';
import { attacksNow } from './goodattacks';
import { sightOf } from './intel';
import { islandOf } from './islands';
import { whatIf } from './look';
import { farGround, marchMonths, marchOf, marchState, orderMarch, orderSeaMarch } from './marches';
import { NAVY, coverWaits, foeShores, hisReach, landingOpts, liftLeft, lookAcross, ownFronts, planCrossing, plannedCrossing, seaKept, seaPath, seaReadingKept, skyBar, skyDenied, wayWeights } from './navy';
import { harbourShut } from './neutralports';
import { boundBy } from './promised';
import { planReserves, reservesOf } from './reserves';
import { inWords } from './rifles';
import { seaLook, type SeaLook } from './seamarch';
import { fieldCtrl } from './siege';
import { humanUp, onEve, outlookOf } from './turn';
import type { Corps, Game, Region } from './types';
import { setShipsNext } from './shipsnext';
import { WAYOVER, wayOverOn } from './wayoverrule';

/**
 * A second wave (the late wars' playtest of 26 December 2026: with 643 divisions to 51 a Soviet Union put five corps
 * ashore in Kent, took Dover, stood before London, and was driven out two months later by twice its number, for a province
 * holds five corps and nobody was on the way to the shore beside it): the shore beside the first where the next corps
 * would land the month after, the quay they gather at, and what his staff expects three months on with both ashore.
 */
export interface SecondWave { beach: number; quay: number; force: WayCorps[]; months: number; after: 'holds' | 'even' }

/**
 * The enemy's fighters over a beach, where they bar it, or bar it whenever the sky is open (the same playtest, on other
 * dice: the one crossing one march from Tokyo was open in July 1944 and barred on the next throw, with the same armies,
 * for cloud alone; the page said neither, nor that not one of 4,861 American fighters had a field near enough to go up).
 */
export interface BeachSky {
  /** The sky over it is closed this month (weather.ts), so they stay down and the crossing is open. */
  closed: boolean;
  /** The ground of his side's his fighters reach it from, nearest first; whether he has carriers; how many fighters win that sky. */
  fields: BeachField[]; decks: boolean; need: number;
}

/**
 * A beach without a harbour (the same playtest: five corps put ashore on twelve such beaches in saved wars were all
 * gone within three months, beaten or out of supplies, those the staff called an even thing among them; of eighteen that
 * landed at a harbour eleven still stood there whole). A force is fed through a port or from supplied ground beside it: the
 * harbour next door that it would have to take before its stores are gone (-1: there is none), and the chance his staff
 * gives it of that (null: he cannot see who holds it).
 */
export interface NoHarbour { next: number; chance: number | null }

/** One corps of the force: how it comes to the quay, and in how many months it stands there (0: it stands there now). */
export interface WayCorps { c: Corps; by: 'there' | 'road' | 'sea'; months: number }

export interface WayOver {
  /** The enemy it leads to, and whether the beach is joined by land to his capital ('home') or is a harbour from which such a shore is in reach ('step'). */
  foe: string; kind: 'home' | 'step';
  quay: number; beach: number; path: number[];
  /** Marches from the beach to his capital by land ('home'), or seas from it to the nearest such shore ('step'). */
  hops: number;
  /** What bars the crossing today, and the game's own sentence for it; null: it is open. */
  barred: 'lift' | 'sea' | 'sky' | null; bar: string | null;
  /** True where the fleets that cover it keep off it until the sky over the beach lets a landing go (navy.ts coverWaits): the sea on the way stands open to the enemy meanwhile. */
  waits: boolean;
  /** The enemy's fighters over the beach; null where too few would come up to bar it. */
  sky: BeachSky | null;
  /** The share of the men caught at sea, as things stand. */
  risk: number;
  /** Whether he can see the beach; the enemy corps seen there and their weight in divisions. */
  seen: boolean; foes: number; weight: number;
  /** The chance his staff gives the landing with this force once the crossing has taken its share; null where he cannot see the beach. 1 where nobody is seen. */
  chance: number | null;
  /** Three months on, as the landing card has it; null where it was not reckoned. */
  after: 'holds' | 'even' | 'lost' | null;
  /** Where his staff expects it to be thrown back: his divisions there three months on, and about how many it would take to stay (an even thing: `ashoreSays`); null elsewhere. */
  hold: { has: number; need: number } | null;
  /** Where nothing would feed the force ashore: the harbour it would have to take next. Null where the beach has one, supplied ground of his side's lies beside it, or the second wave lands at one. */
  dry: NoHarbour | null;
  /** The second wave that turns a landing his staff expects to be thrown back into one it would make; null where the first needs none, or none would do. */
  second: SecondWave | null;
  /** His own corps ashore already in that enemy's country, with the sea at their backs; 0: none. */
  ashore: number;
  /** Where he has named a crossing his staff would not make today, or a step he no longer needs, and it knows a better one to the same enemy: that one. */
  better: WayOver | null;
  /** A step on the way that is one no longer: harbours of his side have the enemy's home shores in reach by now. */
  past: boolean;
  /** Who would go, the soonest first, and the months until all of them stand on the quay (as the month opened: `standing` reads the map). */
  force: WayCorps[]; months: number;
  /** Corps his ships carry in a month. */
  lift: number;
  /** This crossing is the one he has named as his plan. */
  planned: boolean;
  /** His surface fleets together outweigh what he reckons of the enemy on the way as his admirals ask before they clear it (WAYOVER.cover.odds). */
  clear: boolean;
  /** His staff would take it: the sea does not take too many (WAYOVER.risk) or his fleets could clear it, and where the beach is seen the landing has a fair chance, is not expected to be thrown back into the sea, and is fed there or can take a harbour next. */
  fair: boolean;
}

const strength = (c: Corps): number => c.divs * c.str;
/** The answer as it was last worked out: what it turned on, the trenches left behind by then, who could go, from which harbours, and how far each corps was found to come. */
const kept = new WeakMap<Game, { mark: string; works: number; who: string; from: string; seen: Seen; ways: WayOver[] }>();

/**
 * What the answer turns on. It is his staff's advice for the month: worked out once as the month opens and again when a
 * war begins or ends, a battle is fought, a report comes in, a corps is raised or lost, or he names or drops a plan. A
 * march he orders by hand does not ask for it again (who stands on the quay is read from the map each time: `standing`).
 *
 * The trenches a dug-in corps leaves behind it (`works`: game.ts leaveWorks, three flags of the province) are counted
 * apart. (Speed, 26 December 2026: among the other flags they made nearly every march out of a line ask for the whole
 * crossing again, a third of what an order cost America in March 1942. They ask who could go and from which
 * harbours, and the crossing is worked out again only where that has changed.)
 */
function markOf(g: Game, me: string, told: Told[]): { mark: string; works: number } {
  let n = 0;
  for (const c of g.corps) if (!c.dead && c.nat === me) n++;
  let held = 7, works = 0;
  for (const r of g.regions) {
    held = (Math.imul(held, 31) + r.ctrl.charCodeAt(0) + (r.ctrl.charCodeAt(1) || 0) * 7) | 0;
    if (g.flags[flagName('fwn:', r.id)] !== undefined) works++;
  }
  const mark = [g.turn, n, held, g.reports.length, g.nations[me].atWar.join(), g.nations[me].sealift, Object.keys(g.flags).length - 3 * works, g.flags[`st:aim:${me}`] ?? 0, g.flags[`st:quay:${me}`] ?? 0, told.length].join('|');
  return { mark, works };
}

/** The ground of either side in one piece with a place. */
function landRound(g: Game, me: string, at: number): Set<number> {
  const out = new Set([at]);
  for (const id of out) for (const j of g.regions[id].nb) if (!out.has(j) && (atWar(g, me, g.regions[j].ctrl) || allied(g, me, g.regions[j].ctrl))) out.add(j);
  return out;
}

/** The enemy a named beach leads to: the one whose capital is the fewest marches on, or its holder where a road leads to none. */
function foeBehind(g: Game, me: string, beach: Region): string {
  let best = beach.ctrl, top = Infinity;
  for (const x of g.nations[me].atWar) {
    const n = g.nations[x];
    if (!n?.alive || n.capital < 0 || g.regions[n.capital].ctrl !== x) continue;
    const d = joinedTo(g, me, x).get(beach.id) ?? Infinity;
    if (d < top) { top = d; best = x; }
  }
  return best;
}

/**
 * His field corps ashore in an enemy's country with the sea at their backs: those on a front of his own (`own`, navy.ts
 * ownFronts) or on the enemy's ground, near the enemy ground joined to that capital (WAYOVER.lent.near marches). 0 where
 * none stands there, Infinity where it is his own country's front. (Corps lent to an ally's line are no beachhead, and
 * those in India are none against Germany, whatever roads there are between.)
 */
function ashoreIn(g: Game, me: string, foe: string, own: Uint8Array): number {
  const piece = landRound(g, me, g.nations[foe].capital);
  if (piece.has(g.nations[me].capital)) return Infinity;
  const near = new Set(joinedTo(g, me, foe).keys());
  for (let d = 0, ring = [...near]; d < WAYOVER.lent.near; d++) { const next: number[] = []; for (const id of ring) for (const j of g.regions[id].nb) if (piece.has(j) && !near.has(j)) { near.add(j); next.push(j); } ring = next; }
  let n = 0;
  for (const id of near) if (own[id] || !allied(g, me, g.regions[id].ctrl)) for (const u of g.regions[id].units) if (!u.dead && u.nat === me && fights(u) && u.kind !== 'fort') n++;
  return n;
}

/** His field corps on an enemy's own home ground that is in one piece with its capital, wherever the front runs (the Kuriles are not Japan's threshold, Hokkaido is). */
function onSoil(g: Game, me: string, foe: string): number {
  let n = 0;
  for (const id of landRound(g, me, g.nations[foe].capital)) if (g.regions[id].owner === foe && !g.regions[id].overseas) for (const u of g.regions[id].units) if (!u.dead && u.nat === me && fights(u) && u.kind !== 'fort') n++;
  return n;
}

/** The enemies with a capital that his army cannot march to, or only from a beachhead still too small to do it alone (WAYOVER.foothold), those where his troops are ashore first, then the great powers, then those that hold most. */
function farFoes(g: Game, me: string, own: Uint8Array): string[] {
  const byLand = hisReach(g, me, false), great = new Set(majorsOf(g));
  const held = (x: string): number => g.regions.reduce((n, r) => n + (r.ctrl === x ? 1 : 0), 0);
  const cap = (x: string): number => g.nations[x].capital, here = new Map(g.nations[me].atWar.filter((x) => g.nations[x]?.alive && cap(x) >= 0 && g.regions[cap(x)].ctrl === x).map((x) => [x, ashoreIn(g, me, x, own)]));
  // (An army ashore in force against one of them is a front against each its roads lead to: America with 24 corps in
  // France in July 1943 was shown a way to Italy by Rotterdam.)
  const front = [...here].filter(([x, n]) => byLand[cap(x)] === 1 && n >= WAYOVER.foothold).map(([x]) => landRound(g, me, cap(x)));
  const small = (x: string): boolean => here.get(x)! > 0 && far(x);
  const far = (x: string): boolean => !byLand[cap(x)] || (great.has(x) && here.get(x)! < WAYOVER.foothold && !front.some((l) => l.has(cap(x))));
  const all = [...here.keys()].filter(far);
  // (With a great power to get at, the small ones wait: Germany of February 1941 was shown a way to Australia by one corps
  // from Mogadishu under its way to Britain.)
  return (all.some((x) => great.has(x)) ? all.filter((x) => great.has(x)) : all)
    .sort((a, b) => Number(small(b)) - Number(small(a)) || Number(great.has(b)) - Number(great.has(a)) || held(b) - held(a) || (a < b ? -1 : 1));
}

/** Marches by land from an enemy's capital over ground his enemies hold, for every province so joined to it. */
function joinedTo(g: Game, me: string, foe: string): Map<number, number> {
  const out = new Map<number, number>([[g.nations[foe].capital, 0]]), q = [g.nations[foe].capital];
  for (const id of q) for (const j of g.regions[id].nb) if (!out.has(j) && atWar(g, me, g.regions[j].ctrl)) { out.set(j, out.get(id)! + 1); q.push(j); }
  return out;
}

/**
 * The ways over, the one he has named first, then the greatest enemy's: at most one for each enemy, and two in all. Empty
 * with the switch off, outside the grand campaign, at peace, when it is not his month, and where his army can march to
 * every enemy that has a capital. `told`: the reports he has not checked, as his landing card counts them.
 */
export function waysOver(g: Game, told: Told[] = []): WayOver[] {
  const me = g.human;
  if (!me || !wayOverOn(g) || g.flags.open !== 1 || !g.nations[me]?.alive || !g.nations[me].atWar.length || !humanUp(g) || onEve(g)) return [];
  const { mark, works } = markOf(g, me, told), had = kept.get(g);
  if (had?.mark === mark && had.works === works) return had.ways;
  // (Nothing moves while it reads: the seas and the air over each shore are reckoned once.)
  const who = whoCouldGo(g, me), names = who ? whoNames(g, me, who) : '';
  if (had?.mark === mark && had.who === names && (!who || had.from === quayNames(quaysOf(g, me, who, had.seen)))) { had.works = works; return had.ways; }
  const seen: Seen = { looks: new Map(), sails: new Map() };
  let from = '', ways: WayOver[] = [];
  if (who) seaReadingKept(g, seaKept(), () => skyReadingKept(g, skyKept(), () => { const at = quaysOf(g, me, who, seen); from = quayNames(at); ways = read(g, me, told, who, at); }));
  kept.set(g, { mark, works, who: names, from, seen, ways });
  return ways;
}

/** Whom a way over is sought to, and with whom: the first part of the answer, and the smallest. */
interface Who {
  plan: ReturnType<typeof plannedCrossing>; his: string | null; own: Uint8Array; far: string[]; foes: string[]; sight: Uint8Array;
  /** The corps that could go, the strongest first, and by its harbour each force that is on its way to one. */
  pool: Corps[]; bound: Map<number, WayCorps[]>;
  /** Whether a corps of his is one that could be sent over the water at all. */
  fit: (c: Corps) => boolean;
}
/** Where a corps can be, and in how many months, by its place and kind; and the ways over the water from each place. */
type Reach = (id: number) => { by: 'road' | 'sea'; months: number } | null;
interface Seen { looks: Map<string, Reach>; sails: Map<string, SeaLook> }
/** The harbours of his side with the force that would gather at each, one for each stretch of water; and the force for any other. */
interface Quay { q: Region; force: WayCorps[]; months: number }
interface Quays { quays: Quay[]; forceAt: (q: Region, not?: ReadonlySet<Corps>) => WayCorps[] }

const forceNames = (l: WayCorps[]): string => l.map((x) => `${x.c.id}@${x.c.reg}${x.by}${x.months}`).join();
/** With the corps ashore in each enemy's country, whom no harbour of his names. */
const whoNames = (g: Game, me: string, w: Who): string => [w.foes.map((x) => `${x}${ashoreIn(g, me, x, w.own)}.${onSoil(g, me, x)}`).join(), w.pool.map((c) => `${c.id}@${c.reg}`).join(), ...[...w.bound].map(([to, l]) => `${to}:${forceNames(l)}`)].join('|');
const quayNames = (w: Quays): string => w.quays.map((q) => `${q.q.id}:${forceNames(q.force)}`).join('|');

/** Null where no enemy is out of his army's reach, and where nobody could go and he has named no plan. */
function whoCouldGo(g: Game, me: string): Who | null {
  // (What he has named himself stays on the page whatever his staff would name today: in the wars of 26 December 2026 the
  // page had lost sight of the player's own plan in 14 positions of 39, its corps at the quay and no way to drop it.)
  const plan = plannedCrossing(g, me), his = plan ? foeBehind(g, me, plan.to) : null;
  const own = ownFronts(g, me), far = farFoes(g, me, own), foes = his && !far.includes(his) ? [...far, his] : far;
  if (!foes.length) return null;
  ensureSupply(g);
  const sight = sightOf(g, me);
  // Who could go: the corps no road leads from to a front, those that stand on the quay of his plan, and, where no enemy
  // stands beside any ground his corps could march to, every corps that waits in the rear.
  const sworn = boundBy(g), spare = new Set<Corps>(), res = reservesOf(g, sight);
  for (const s of res?.stays ?? []) if (s.why === 'sea' || s.why === 'cut' || s.why === 'plan' || s.why === 'camp') for (const c of s.corps) spare.add(c);
  if (res?.eve) for (const c of res.waiting) spare.add(c);
  // (A guard post or the leftovers of a beaten corps are no landing force: WAYOVER.corps.)
  const fit = (c: Corps): boolean => !c.dead && c.nat === me && fights(c) && c.kind !== 'fort' && c.town === undefined && c.joint === undefined && !c.airborne && !sworn.has(c.id) && strength(c) >= WAYOVER.corps;
  const pool = [...spare].filter(fit);
  // (Those an order has already sent to a harbour count for that harbour: the force he has set going is the force.)
  const bound = new Map<number, WayCorps[]>();
  for (const c of g.corps) {
    if (!fit(c)) continue;
    const to = marchOf(g, c);
    if (to < 0 || !g.regions[to]?.port) continue;
    const list = bound.get(to) ?? [];
    list.push({ c, by: 'road', months: Math.max(1, marchState(g, c)?.months ?? 1) });
    bound.set(to, list);
  }
  // (Corps ashore in the enemy's own country, in a harbour there, for whom the front beside them has no place, are the
  // soonest of all: America of July 1945 had eleven corps on Hokkaido, one strait wide, and its staff named five from
  // Alaska, two months off, for a beach nobody held.)
  const fore = new Set<Corps>();
  if (far.some((x) => onSoil(g, me, x) > 0)) {
    const idle = planReserves(g, sight);
    for (const c of idle ? [...idle.full, ...idle.far, ...idle.jam] : []) if (g.regions[c.reg].port && far.includes(g.regions[c.reg].owner) && !g.regions[c.reg].overseas && fit(c)) { fore.add(c); if (!spare.has(c)) pool.push(c); }
  }
  // (The strongest few are looked at: a landing force is WAYOVER.force corps.)
  pool.sort((a, b) => Number(fore.has(b)) - Number(fore.has(a)) || strength(b) - strength(a) || a.id - b.id);
  // (And from a few places: the ways over the water are read once for each.)
  const places = new Set<number>();
  for (let i = 0; i < pool.length; i++) {
    if (places.size >= WAYOVER.places && !places.has(pool[i].reg)) { pool.splice(i--, 1); continue; }
    places.add(pool[i].reg);
  }
  pool.length = Math.min(pool.length, WAYOVER.force * 3);
  // (Fewer than a landing force so far: then those his fronts have no use for as well, every place there full or none
  // within reach of them. The late wars' playtest of 26 December 2026: a Soviet Union that held 59 per cent of the world
  // had 58 corps "more than six months' march from a place that wants them", some at Bordeaux, and for London its staff
  // named one corps, "no chance against them", every month for two years.)
  // (Twice that: a landing force and the second wave behind it.)
  if (new Set([...pool, ...(bound.get(plan?.from.id ?? -1) ?? []).map((w) => w.c)]).size < WAYOVER.force * 2) {
    const idle = planReserves(g, sight), had = new Set(pool);
    const more = idle ? [...new Set([...idle.full, ...idle.far, ...idle.jam])].filter((c) => fit(c) && !had.has(c)).sort((a, b) => strength(b) - strength(a) || a.id - b.id) : [];
    const from = new Set<number>();
    for (const c of more) {
      if (pool.length >= WAYOVER.force * 3) break;
      if (from.size >= WAYOVER.places && !from.has(c.reg)) continue;
      from.add(c.reg); pool.push(c);
    }
  }
  return pool.length || bound.size || plan ? { plan, his, own, far, foes, sight, pool, bound, fit } : null;
}

function quaysOf(g: Game, me: string, { plan, pool, bound }: Who, { looks, sails }: Seen): Quays {
  const lift = g.nations[me].sealift;
  // (One look at the map for corps of one kind in one place: where it can be, and in how many months. The ways over the
  // water are read once for each place, for the first corps found there: a corps of another kind may take a month more or
  // less to its harbour, and the order itself says the true count.)
  const reachOf = (c: Corps): Reach => {
    const key = `${c.reg}|${c.kind}|${c.ap}|${c.apMax}`;
    let l = looks.get(key);
    if (!l) {
      const ground = farGround(g, c), at = `${c.reg}|${c.ap > 0}`;
      let over = lift > 0 ? sails.get(at) : undefined;
      if (lift > 0 && !over) sails.set(at, over = seaLook(g, c, ground));
      looks.set(key, l = (id) => {
        const w = id !== c.reg ? ground.get(id) : undefined;
        if (w) return { by: 'road', months: w.cost <= Math.max(0, c.ap) ? 1 : marchMonths(c, w.cost) };
        const n = over?.months(id);
        return n === undefined ? null : { by: 'sea', months: n };
      });
    }
    return l;
  };
  /** The force for a quay: those there, then the soonest, the strongest first among equals, while the harbour has room. */
  const forceAt = (q: Region, not?: ReadonlySet<Corps>): WayCorps[] => {
    const all: WayCorps[] = [...(bound.get(q.id) ?? [])].filter((w) => !not?.has(w.c)), sent = all.length;
    for (const c of pool) {
      if (not?.has(c)) continue;
      if (c.reg === q.id) all.push({ c, by: 'there', months: 0 });
      else if (marchOf(g, c) >= 0) continue;
      else { const w = reachOf(c)(q.id); if (w && w.months <= WAYOVER.gather) all.push({ c, ...w }); }
    }
    // (Those there, then those on their way, then the soonest of the others, the strongest first among equals.)
    const rank = (w: WayCorps, i: number): number => (w.by === 'there' ? 0 : i < sent ? 1 : 2);
    const order = all.map((w, i) => ({ w, k: rank(w, i) })).sort((a, b) => a.k - b.k || a.w.months - b.w.months || strength(b.w.c) - strength(a.w.c) || a.w.c.id - b.w.c.id);
    all.length = 0;
    for (const x of order) all.push(x.w);
    const out: WayCorps[] = [], others = q.units.filter((u) => !u.dead && !pool.includes(u));
    let bySea = 0;
    for (const w of all) {
      if (out.length >= WAYOVER.force) break;
      if (w.by !== 'there' && !roomForAll(g, q, [...others.filter((u) => allied(g, u.nat, me)), ...out.map((x) => x.c), w.c])) continue;
      // (His ships carry so many corps a month: those past that sail a month later.)
      out.push(w.by === 'sea' ? { ...w, months: Math.max(w.months, Math.ceil(++bySea / Math.max(1, lift))) } : w);
    }
    return out;
  };
  // The harbours of his side, one for each stretch of water: the one at which a force stands soonest, his own before an ally's.
  const quays = new Map<string, Quay>();
  for (const r of g.regions) {
    if (!r.port || !r.seas.length || !allied(g, me, r.ctrl) || harbourShut(g, me, r) || hostileUnits(g, r, me).length) continue;
    const force = forceAt(r);
    // (Germany of September 1940, Paris still French, was shown a way to London by the one corps on its way to Rouen.)
    if (force.length < WAYOVER.few && r.id !== plan?.from.id) continue;
    const months = force.length >= WAYOVER.force ? Math.max(...force.map((w) => w.months)) : WAYOVER.gather + 1 + (WAYOVER.force - force.length);
    const k = r.seas.join(), had = quays.get(k);
    // (The harbour of his plan stands for its stretch of water, whoever could gather sooner elsewhere.)
    if (!had || r.id === plan?.from.id || (had.q.id !== plan?.from.id && (months < had.months || (months === had.months && Number(r.ctrl === me) > Number(had.q.ctrl === me))))) quays.set(k, { q: r, force, months });
  }
  return { quays: [...quays.values()], forceAt };
}

/** The ways themselves, from those harbours. */
function read(g: Game, me: string, told: Told[], { plan, his, own, far, foes, sight, fit }: Who, { quays, forceAt }: Quays): WayOver[] {
  if (!quays.length) return [];
  const shores = foeShores(g, me), lift = g.nations[me].sealift;
  const decks = g.airFleets.some((f) => f.nat === me && f.ship !== undefined && f.ftr > 0), skies = new Map<number, BeachSky | null>();
  let ours: Region[] | null = null;
  const skyOf = (b: Region): BeachSky | null => {
    let sky = skies.get(b.id);
    if (sky === undefined) skies.set(b.id, sky = skyDenies(g, me, b.id, true) ? { closed: !skyDenied(g, me, b.id), fields: beachFields(g, me, b.id, (ours ??= g.regions.filter((r) => allied(g, me, r.ctrl)))), decks, need: Math.ceil(skyNeed(g, me, b.id, WAYOVER.sky.over)) } : null);
    return sky;
  };
  // (What his staff knows of the enemy is one picture for every beach he can see, so it is drawn once for all that are weighed.)
  let picture: PlayersEye | null | undefined;
  const eyeAt = (b: Region): PlayersEye | null => (sight[b.id] > 0 ? (picture === undefined ? (picture = playersEye(g, me, b, told)) : picture) : playersEye(g, me, b, told));
  // (The second night of whole campaigns, 26 December 2026: Japan, at war with Britain in Burma, was told to gather five corps
  // at Stettin for a landing in the Highlands, and its carriers went down in the North Sea.) An ally's harbour that his men
  // reach only by a voyage of months is no way to an enemy whose ground his army already stands beside.
  const roundTheWorld = (q: { q: Region; force: WayCorps[] }): boolean => q.q.ctrl !== me && q.q.id !== plan?.from.id && q.force.length > 0 && q.force.every((w) => w.by === 'sea' && w.months >= WAYOVER.voyage);
  const met = new Map<string, boolean>();
  const meets = (foe: string): boolean => { let v = met.get(foe); if (v === undefined) met.set(foe, v = g.corps.some((c) => fit(c) && g.regions[c.reg].nb.some((j) => g.regions[j].ctrl === foe))); return v; };
  // (The places his armies can take this month by land with an attack his staff calls sure, goodattacks.ts: read once,
  // and only where a shore lies beside his own troops. The newcomer's playtest of 26 December 2026: America of February
  // 1946 was shown "Aomori to Sendai" with five corps to bring up, while four of its corps at Akita, next door to Sendai,
  // had the town at 99 in 100 on the same page under ATTACKS WORTH MAKING. The player waited for ships he did not need.)
  let sure: Set<number> | null = null;
  const byLand = (b: Region): boolean => (sure ??= new Set(attacksNow(g, sight).filter((x) => x.what === 'attack' && x.sure).map((x) => x.at))).has(b.id);
  const out: WayOver[] = [];
  for (const foe of foes) {
    if (out.length >= 2 && foe !== his) continue;
    const land = joinedTo(g, me, foe);
    let ashore = ashoreIn(g, me, foe, own);
    if (ashore === Infinity) ashore = 0;
    // (Ashore there already: the shores beside his own troops, which his army could march to and his ships can land a second force on.)
    const mine = (r: Region): boolean => r.units.some((u) => !u.dead && u.nat === me && fights(u) && u.kind !== 'fort');
    const beside = (r: Region): boolean => r.nb.some((j) => mine(g.regions[j]));
    const near = ashore ? g.regions.filter((r) => r.seas.length > 0 && land.has(r.id) && atWar(g, me, r.ctrl) && (beside(r) || r.nb.some((j) => beside(g.regions[j])))) : [];
    type Row = { kind: 'home' | 'step'; q: Quay; b: Region; hops: number; look: NonNullable<ReturnType<typeof lookAcross>>; s: number };
    const rowsFor = (kind: 'home' | 'step', beaches: { b: Region; hops: number }[]): Row[] => {
      const rows: Row[] = [];
      for (const q of quays) if (!(roundTheWorld(q) && meets(foe))) for (const { b, hops } of beaches) {
        // (A shore his army next door can take by land this month is no beach to wait for ships at; his own named plan stays.)
        if (beside(b) && byLand(b) && !(plan?.from.id === q.q.id && plan.to.id === b.id)) continue;
        // (Of two harbours the one with the stronger force: seven divisions at Kuskokwim had no fair chance at Sendai in January 1944, twelve at Adak had.)
        const heavy = Math.min(1, q.force.reduce((n, w) => n + strength(w.c), 0) / (2 * WAYOVER.force));
        const look = lookAcross(g, me, q.q, b, null);
        if (!look) continue;
        const seen = sight[b.id] > 0, weight = seen ? hostileUnits(g, b, me).reduce((n, u) => n + (fights(u) || u.kind === 'fort' ? strength(u) : 0.2), 0) : 1.5;
        // (A sky the enemy holds: one his fighters can win from a field they have, from one still to be laid out or
        // mended, from carriers alone, or not at all. Closed today it is open to a force that stands on the quay today.)
        const sky = skyOf(b), won = !sky ? 1 : sky.fields.some((f) => f.state === 'open') ? 0.6 : sky.fields.length ? 0.5 : sky.decks ? 0.4 : 0.25;
        const open = look.barred === 'sea' ? 0.4 : look.barred === 'lift' ? 0.3 : sky?.closed && q.months === 0 ? 1 : won;
        const s = open * (1 - look.account.risk) ** 2 / (1 + weight / 3) / (1 + 0.1 * hops) / (1 + 0.15 * q.months) * (b.port ? 1.15 : kind === 'home' && !fedAt(g, me, b) ? WAYOVER.harbour.look : 1) * (islandOf(g, q.q) ? 0.7 : 1) * (q.q.ctrl === me ? 1 : 0.9) * (0.4 + 0.6 * heavy) * (ashore && beside(b) ? 1.5 : 1);
        rows.push({ kind, q, b, hops, look, s });
      }
      return rows;
    };
    const of = (bs: Region[]): Row[] => rowsFor('home', bs.map((b) => ({ b, hops: land.get(b.id)! })));
    // (An enemy his army can march to is here for his plan alone.)
    const seeks = far.includes(foe);
    let rows = seeks ? of(near) : [];
    // (Nobody ashore, or no shore beside them that his ships could reach: two American corps at Bergen in September 1943
    // are no front, and the way to Germany is the one it would be without them.)
    const home = shores.filter((r) => land.has(r.id));
    // (Corps on his own soil are told all the same: "Your army cannot march to Japan", with eleven on Hokkaido.)
    if (!rows.length) { ashore = onSoil(g, me, foe); rows = seeks ? of(home) : []; }
    /** How many seas the enemy's nearest home shore lies from a harbour. */
    const seasOff = (r: Region): number => {
      let near = Infinity;
      for (const h of home) { const p = seaPath(g, me, r, h, { max: NAVY.landing.range, surprise: true }); if (p && p.length < near) near = p.length; }
      return near;
    };
    if (!rows.length && seeks && home.length) {
      // No harbour of his side has such a shore in reach: the enemy's harbours from which one is, the nearest to it first.
      const steps: { b: Region; hops: number }[] = [];
      for (const r of shores) {
        if (!r.port || land.has(r.id)) continue;
        const near = seasOff(r);
        if (near < Infinity) steps.push({ b: r, hops: near });
      }
      rows = rowsFor('step', steps);
    }
    const ofPlan = (r: Row): boolean => r.q.q.id === plan!.from.id && r.b.id === plan!.to.id;
    const named = foe === his ? rows.find(ofPlan) ?? rowsFor(land.has(plan!.to.id) ? 'home' : 'step', [{ b: plan!.to, hops: land.get(plan!.to.id) ?? (rows.some((r) => r.kind === 'home') ? 0 : Math.min(seasOff(plan!.to), NAVY.landing.range)) }]).find(ofPlan) ?? null : null;
    if (!rows.length && !named) continue;
    const reached = rows.some((r) => r.kind === 'home');
    rows.sort((a, b) => b.s - a.s || a.b.id - b.b.id || a.q.q.id - b.q.q.id);
    // The few best by the look at the map are weighed as a landing card would weigh them.
    let best: { w: WayOver; s: number } | null = null, next: { w: WayOver; s: number } | null = null;
    // (Where none of those is a landing his staff would make, the next few he can see are weighed as well: the nearest to
    // one is what the page names, with what it would take. America of July 1943 was shown Jutland, where nobody holds.)
    // (Each beach once, from the harbour that serves it best: in July 1944 the first ten looks were Jutland from seven
    // harbours and Antwerp from three, and Normandy with Rennes beside it, the landing to make, was never weighed.)
    const each = rows.filter((r, i) => rows.findIndex((x) => x.b === r.b) === i);
    const looks = each.slice(0, 4), more = each.slice(4).filter((r) => r !== named && sight[r.b.id] > 0).slice(0, WAYOVER.again);
    if (named && !looks.includes(named)) looks.push(named);
    for (let i = 0; i < looks.length || (more.length && !best?.w.fair && !next?.w.fair); i++) {
      if (i >= looks.length) looks.push(more.shift()!);
      const r = looks[i];
      // (His own plan, its sky shut and his fleets out of the bombers' reach until it opens: the sky is what bars it.)
      const waits = r === named && r.look.barred !== 'lift' && coverWaits(g, me);
      const w = weigh(g, me, foe, r.kind, r.q.q, r.b, r.hops, r.look, r.q.force, sight, lift, told, eyeAt, waits);
      w.ashore = ashore; w.sky = skyOf(r.b); w.past = r.kind === 'step' && reached;
      if ((w.after === 'lost' || ((w.chance ?? 0) >= WAYOVER.win && starves(w.dry))) && (w.risk < WAYOVER.risk || w.clear)) {
        const x = secondWave(g, me, w, rows, forceAt, sight, eyeAt(r.b));
        if (x) { w.second = x.wave; w.dry = x.dry; w.fair = !starves(x.dry); }
      }
      const s = r.s * (w.dry ? Math.max(WAYOVER.harbour.none, w.dry.chance ?? WAYOVER.harbour.unseen) : 1) * (w.chance ?? 0.6) * (w.second ? 0.6 : w.after === 'lost' ? Math.max(0.15, 0.6 * ((w.hold?.has ?? 0) / (w.hold?.need ?? 1)) ** 2) : w.after === 'even' ? 0.6 : 1) * (w.fair ? 1 : 0.2);
      if (r === named) { w.planned = true; best = { w, s: Infinity }; continue; }
      if (!next || s > next.s) next = { w, s };
      if (!best || s > best.s) best = { w, s };
    }
    if (best?.w.planned && (!best.w.fair || best.w.past) && next?.w.fair && next.w.chance !== null) best.w.better = next.w;
    if (best) out.push(best.w);
  }
  // (One harbour gathers one force. Where the ways to two enemies start from the same quay they are the same corps on the
  // same ships, and the second is the first again under another name: America of September 1943 was shown THE WAY TO
  // ITALY under THE WAY TO GERMANY, by Friesland and nine marches on to Rome. The way he has named stays, then the
  // greater enemy's. A beach from which roads lead to two enemies names both ways as his plan: Canada of May 1941, played by
  // hand, had one crossing on the page twice, with the same presses, "11 marches from Rome" the second time.)
  const ways = out.sort((a, b) => Number(b.planned) - Number(a.planned) || Number(b.ashore > 0) - Number(a.ashore > 0));
  // (And corps already gathering for his plan are no force for another enemy: where the staff would not send them there
  // either, the same Canada read that three corps from Cornwall would be thrown back out of Flanders on the way to Italy.)
  const plans = new Set(ways.filter((w) => w.planned).flatMap((w) => w.force.map((x) => x.c)));
  return ways.filter((w, i) => !ways.slice(0, i).some((v) => v.quay === w.quay) && (w.planned || w.fair || w.force.filter((x) => plans.has(x.c)).length * 2 <= w.force.length));
}

/**
 * The second wave for a landing his staff expects to be thrown back: of the shores within its reckoning's marches of the
 * first beach, by land, the best that a landing force from another harbour on the same water could take the month after;
 * with both ashore his staff reckons the three months again (ashore.ts, `reckon` with the rows that land beside).
 */
function secondWave(g: Game, me: string, w: WayOver, rows: { b: Region; look: NonNullable<ReturnType<typeof lookAcross>>; s: number }[], forceAt: (q: Region, not?: ReadonlySet<Corps>) => WayCorps[], sight: Uint8Array, eye: PlayersEye | null): { wave: SecondWave; dry: NoHarbour | null } | null {
  const S = STRENGTH;
  if (!S || w.kind !== 'home') return null;
  const q = g.regions[w.quay], b = g.regions[w.beach], first = new Set(w.force.map((x) => x.c));
  let from: { q: Region; force: WayCorps[]; months: number } | null = null;
  for (const r of g.regions) {
    if (r.id === q.id || !r.port || !r.seas.some((z) => w.path.includes(z)) || !allied(g, me, r.ctrl) || harbourShut(g, me, r) || hostileUnits(g, r, me).length) continue;
    const force = forceAt(r, first), months = Math.max(0, ...force.map((x) => x.months));
    if (force.length >= WAYOVER.force - 1 && (!from || force.length > from.force.length || (force.length === from.force.length && months < from.months))) from = { q: r, force, months };
  }
  if (!from) return null;
  // (The shores a march or two from the first, the best of them by the same look at the map; those he can see held too strongly are left.)
  const near = new Set([b.id]);
  for (let d = 0, ring = [b.id]; d < 2; d++) { const next: number[] = []; for (const id of ring) for (const j of g.regions[id].nb) if (!near.has(j)) { near.add(j); next.push(j); } ring = next; }
  const at = [...new Set(rows.filter((r) => r.b.id !== b.id && near.has(r.b.id) && r.b.id !== g.nations[w.foe].capital).sort((x, y) => y.s - x.s).map((r) => r.b))].slice(0, 2);
  const one = w.force.map((x) => ({ ...x.c, reg: q.id })), two = from;
  let best: { wave: SecondWave; dry: NoHarbour | null } | null = null, top = 0;
  for (const b2 of at) {
    const landing = two.force.map((x) => ({ ...x.c, reg: two.q.id, str: x.c.str * (1 - w.risk) }));
    const said = whatIf(() => {
      const held = sight[b2.id] > 0 ? hostileUnits(g, b2, me) : [];
      if (held.length) { const o = outlookOf(g, assess(g, landing, b2, landingOpts(g, landing, b2)), b2, landing); if ((o.exact ? o.chance : o.guess) < WAYOVER.win) return 0; }
      return reckon(g, me, b, one, 0, undefined, undefined, landing.map((c) => ({ c, at: b2 })), eye)?.chance ?? 0;
    });
    if (said < S.even) continue;
    // (Fed through a harbour at either beach, or through one beside them that both waves together could take.)
    const dry = fedAt(g, me, b) || fedAt(g, me, b2) ? null : whatIf(() => nextHarbour(g, me, [...one.map((c) => ({ ...c, reg: b.id })), ...landing.map((c) => ({ ...c, reg: b2.id }))], sight));
    const worth = said * (starves(dry) ? 0.1 : 1);
    if (worth > top) { top = worth; best = { dry, wave: { beach: b2.id, quay: two.q.id, force: two.force, months: two.months, after: said >= S.sure ? 'holds' : 'even' } }; }
  }
  return best;
}

/** Whether a force ashore there would be fed: through a harbour of its own, or from ground of his side's beside it that is supplied. */
export const fedAt = (g: Game, me: string, b: Region): boolean => b.port || b.nb.some((j) => allied(g, me, fieldCtrl(g, g.regions[j])) && !!g.supply[me]?.[j]);

/** The harbour next door that these corps, as they would stand ashore, are likeliest to take. */
function nextHarbour(g: Game, me: string, ashore: Corps[], sight: Uint8Array): NoHarbour {
  let best: NoHarbour = { next: -1, chance: 0 };
  for (const j of new Set(ashore.flatMap((c) => g.regions[c.reg].nb))) {
    const r = g.regions[j], go = ashore.filter((c) => r.nb.includes(c.reg));
    if (!r.port || !atWar(g, me, r.ctrl)) continue;
    let chance: number | null = null;
    if (sight[j] > 0) {
      const o = hostileUnits(g, r, me).length ? outlookOf(g, assess(g, go, r), r, go) : null;
      chance = !o ? 1 : o.exact ? o.chance : o.guess;
    }
    if (best.next < 0 || (chance ?? WAYOVER.harbour.unseen) > (best.chance ?? WAYOVER.harbour.unseen)) best = { next: j, chance };
  }
  return best;
}
/** No harbour there, and none beside it that the force would be likely to take before its stores are gone. */
export const starves = (dry: NoHarbour | null): boolean => !!dry && (dry.next < 0 || (dry.chance !== null && dry.chance < WAYOVER.harbour.take));

/** One crossing as his landing card would have it, for a force that is not on the quay yet. */
function weigh(g: Game, me: string, foe: string, kind: 'home' | 'step', q: Region, b: Region, hops: number, look: NonNullable<ReturnType<typeof lookAcross>>, force: WayCorps[], sight: Uint8Array, lift: number, told: Told[], eyeAt: (b: Region) => PlayersEye | null, waits = false): WayOver {
  const seen = sight[b.id] > 0;
  // (The corps as they would stand on the quay with their month before them: nothing in the war is moved to ask.)
  const there = force.map((w) => ({ ...w.c, reg: q.id, ap: Math.max(w.c.ap, w.c.apMax ?? 4) }));
  // (His ships carry so many corps a month: the strongest of them go first, and the beach is won or lost by those.)
  const first = lift > 0 && lift < there.length ? [...there].sort((x, y) => strength(y) - strength(x) || x.id - y.id).slice(0, lift) : there;
  const risk = look.account.risk, held = seen ? hostileUnits(g, b, me) : [];
  const navy = wayWeights(g, me, look.path), clear = navy.own > 0 && navy.own >= WAYOVER.cover.odds * navy.theirs;
  // (Asked of corps that stand elsewhere today, so asked afresh: nothing a look at the war has kept is read for them, look.ts.)
  const [chance, said, dry] = whatIf((): [number | null, ReturnType<typeof ashoreSays>, NoHarbour | null] => {
    let chance: number | null = seen ? 1 : null;
    const dry = kind === 'home' && !fedAt(g, me, b) ? nextHarbour(g, me, first.map((c) => ({ ...c, reg: b.id, str: c.str * (1 - Math.min(risk, WAYOVER.risk)) })), sight) : null;
    if (!there.length || !seen) return [chance, null, dry];
    if (held.length) {
      // (Fleets that wait for the sky clear the sea first: no landing sails at a dearer price than his staff would pay.)
      const caught = waits ? Math.min(risk, WAYOVER.risk) : risk, going = first.map((c) => ({ ...c, str: c.str * (1 - caught) }));
      const o = outlookOf(g, assess(g, going, b, landingOpts(g, first, b)), b, going);
      chance = o.exact ? o.chance : o.guess;
    }
    return [chance, (chance ?? 0) >= WAYOVER.win ? ashoreSays(g, first, b, me, told, eyeAt(b)) : null, dry];
  });
  const after = said?.tone ?? null;
  // (The chance is ours / (ours + theirs): as many of these divisions as are even with what the enemy can bring.)
  const hold = said && after === 'lost' && said.chance > 0 ? { has: said.divs.ours, need: Math.max(said.divs.ours + 1, Math.ceil(said.divs.ours * (1 - said.chance) / said.chance)) } : null;
  return {
    foe, kind, quay: q.id, beach: b.id, path: look.path, hops, barred: waits ? 'sky' : look.barred, bar: waits ? skyBar(g, b) : look.bar, waits, sky: null, risk, seen, foes: held.length,
    weight: held.reduce((n, u) => n + strength(u), 0), chance, after, hold, dry, force,
    months: Math.max(0, ...force.map((w) => w.months)), lift, planned: false, second: null, ashore: 0, better: null, past: false,
    clear, fair: (risk < WAYOVER.risk || clear) && there.length > 0 && (chance === null || chance >= WAYOVER.win) && after !== 'lost' && !starves(dry),
  };
}

/** The first of the ways his staff would take (or the one he has named) in a few words: the harbour, the beach, who goes, the months until they stand there, and what is still wanting. Null where there is none. */
export function wayNow(g: Game, told: Told[] = []): { foe: string; harbour: number; beach: number; corps: Corps[]; months: number; wanting: string[]; planned: boolean } | null {
  const w = waysOver(g, told).find((x) => x.fair || x.planned);
  return w ? { foe: w.foe, harbour: w.quay, beach: w.beach, corps: w.force.map((x) => x.c), months: w.months, wanting: wanting(g, w), planned: w.planned } : null;
}

/** Where the force stands now, read from the map: on the quay, on its way there, and those no order has yet sent. */
export function standing(g: Game, w: WayOver): { there: Corps[]; coming: Corps[]; rest: Corps[] } {
  const there: Corps[] = [], coming: Corps[] = [], rest: Corps[] = [];
  for (const x of w.force) {
    if (x.c.dead) continue;
    (x.c.reg === w.quay ? there : marchOf(g, x.c) === w.quay ? coming : rest).push(x.c);
  }
  return { there, coming, rest };
}

/** From this many corps on the quay a landing can go without waiting for the last. */
export const ENOUGH = 3;

/**
 * Whether the landing he has named could sail this month, his ships apart: enough of the force on the quay, the sea and the
 * sky open to it, a beach his staff would take, and where it would be thrown back alone, the second wave standing at its own
 * quay (as many of it as his ships carry in a month), to land beside it the month after.
 */
export function wayReady(g: Game, w: WayOver): boolean {
  const { there, coming } = standing(g, w);
  if (!w.planned || w.lift <= 0 || !there.length || (coming.length && there.length < ENOUGH)) return false;
  if (w.barred || (w.risk >= WAYOVER.risk && !w.clear)) return false;
  if ((w.chance !== null && w.chance < WAYOVER.win) || (w.after === 'lost' && !w.second)) return false;
  return !w.second || secondStands(w);
}
/** Whether as much of the second wave as his ships carry in a month stands at its quay. */
export const secondStands = (w: WayOver): boolean => !!w.second && w.second.force.filter((x) => !x.c.dead && x.c.reg === w.second!.quay).length >= Math.min(Math.max(1, w.lift), w.second.force.length);

/**
 * The ships that stay in port as his month opens, for the landing he has named and that is ready to sail: one for each corps
 * of it on the quay; 0 without one. (The second night of whole campaigns, 26 December 2026. America, December 1942 to March
 * 1943: "THE LANDING AT RENNES IS READY", four corps in Wales, a beach nobody was seen on, and no button to sail them by.
 * The corps on their way over the ocean, the plan's own second wave among them, had taken every ship on the first day of
 * each month, before he could give an order. On other dice Kushiro stood ready for ten months.) The corps on a march of
 * months wait for the next ship (marches.ts advanceMarches); an order he gives himself takes any ship that is there.
 * `opens`: asked before the month's marches go, so what is read of the war after them is worked out anew.
 */
export function shipsKept(g: Game, told: Told[] = [], opens = false): number {
  const me = g.human;
  if (!me || !wayOverOn(g) || !plannedCrossing(g, me)) return 0;
  const w = waysOver(g, told).find((x) => x.planned);
  if (opens) kept.delete(g);
  return w && wayReady(g, w) ? Math.min(standing(g, w).there.length, liftLeft(g, me)) : 0;
}

/** What is still wanting before the landing can sail, each as the end of "Still wanting: ...". */
export function wanting(g: Game, w: WayOver): string[] {
  const out: string[] = [], quay = placeName(g.regions[w.quay].name), short = Math.min(WAYOVER.force, w.force.length) - standing(g, w).there.length;
  if (w.barred === 'sky') out.push(`the sky over ${placeName(g.regions[w.beach].name)}, which enemy fighters hold`);
  else if (w.barred === 'sea') out.push('a sea on the way, which the enemy closes to your troopships');
  if (w.lift <= 0) out.push('troopships: you have none');
  if (short > 0) out.push(`${short} more corps on the quay at ${quay}`);
  return out;
}

/** The one press: the crossing named as his plan, and the corps of its force that are not on the quay ordered there. */
export function takeWay(g: Game, quay: number, beach: number, told: Told[] = []): { ok: boolean; note: string; went: number } {
  const me = g.human, w = waysOver(g, told).flatMap((x) => (x.better ? [x, x.better] : [x])).find((x) => x.quay === quay && x.beach === beach);
  if (!me || !w) return { ok: false, note: 'The war has changed since that way was worked out. Look at the page again.', went: 0 };
  const q = g.regions[quay], b = g.regions[beach];
  if (!planCrossing(g, me, q, b)) return { ok: false, note: `No landing can be planned from ${placeName(q.name)} to ${placeName(b.name)} now.`, went: 0 };
  let went = 0, last = 0, why = '';
  for (const x of w.force) {
    if (x.by === 'there' || marchOf(g, x.c) === quay) continue;
    const did = x.by === 'road' ? orderMarch(g, x.c, quay) : orderSeaMarch(g, x.c, quay);
    if (did.why || (!did.kept && !did.moved)) { why ||= did.why || 'the way is closed'; continue; }
    went++;
    if (did.kept) last = Math.max(last, did.months);
  }
  kept.delete(g);
  const helps = [...(byHand(g, me, 'navy') ? [] : ['your admirals clear the sea for it']), ...(byHand(g, me, 'air') ? [] : ['your air staff fights for the sky over the beach'])];
  const hands = [...(byHand(g, me, 'navy') ? ['put a fleet off the beach'] : []), ...(byHand(g, me, 'air') ? ['win the sky over it'] : [])];
  const who = went ? ` ${went === 1 ? 'One corps goes' : `${inWords(went).charAt(0).toUpperCase()}${inWords(went).slice(1)} corps go`} to ${placeName(q.name)}${last > 0 ? `, ${went === 1 ? 'there' : 'the last there'} in about ${last === 1 ? 'a month' : `${inWords(last)} months`}` : ''}.` : '';
  return {
    ok: true, went,
    note: `The crossing from ${placeName(q.name)} to ${placeName(b.name)} is your plan now.${who}${why && !went ? ` Nobody could be sent: ${why}.` : ''}${helps.length ? ` From next month ${helps.join(', and ')}.` : ''}${hands.length ? ` It is for you to ${hands.join(' and ')}.` : ''} The landing itself stays your own order.`,
  };
}

/** The second wave of his plan ordered to its quay, each corps by the order a click on the map gives. */
export function sendSecond(g: Game, told: Told[] = []): { ok: boolean; note: string } {
  const me = g.human, w = waysOver(g, told).find((x) => x.planned && x.second);
  if (!me || !w?.second) return { ok: false, note: 'The war has changed since that wave was worked out. Look at the page again.' };
  const x = w.second, q = placeName(g.regions[x.quay].name);
  let went = 0, last = 0, why = '';
  for (const c of x.force) {
    if (c.c.reg === x.quay || marchOf(g, c.c) === x.quay) continue;
    const did = c.by === 'road' ? orderMarch(g, c.c, x.quay) : orderSeaMarch(g, c.c, x.quay);
    if (did.why || (!did.kept && !did.moved)) { why ||= did.why || 'the way is closed'; continue; }
    went++;
    if (did.kept) last = Math.max(last, did.months);
  }
  if (!went) return { ok: false, note: why ? `Nobody could be sent: ${why}.` : `The second wave has its orders already.` };
  return { ok: true, note: `The second wave goes to ${q}: ${went === 1 ? 'one corps' : `${inWords(went)} corps`}, ${went === 1 ? 'there' : 'the last there'} in about ${last <= 1 ? 'a month' : `${inWords(last)} months`}. Once the first wave is ashore, name ${placeName(g.regions[x.beach].name)} as your plan and land them beside it.` };
}

/** The plan dropped: nothing more is prepared for it. The corps keep the orders they have. */
export function dropWay(g: Game): { ok: boolean; note: string } {
  const me = g.human;
  if (!me || !plannedCrossing(g, me)) return { ok: false, note: 'No crossing is named as your plan.' };
  planCrossing(g, me, null, null);
  setShipsNext(g, 0);
  kept.delete(g);
  return { ok: true, note: 'The plan is dropped. Your admirals and your air staff go back to their own work; the corps on their way to the quay march on.' };
}
