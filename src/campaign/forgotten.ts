// Forces forgotten overseas (release 2; the Pacific playtest of 24 December 2026, finds J34, J64 and A37, and the third
// of the landings' notes of the same day).
//
// Japan's main battle fleet lay in harbour at Aomori for thirty months because of one order given by hand in 1941, and
// no row of the chief of staff's list said that it waited; three American corps on Wake ran out of stores with no word;
// and a force ashore whose harbour was blown up as it fell starved in its second month. Three readings for that list:
//   fleetRow      his fleets that he keeps under his own orders, in harbour with no order for two months or more;
//   cutOffRows    his corps cut off from supply on ground only a ship can reach, a row a place, with what ends it;
//   harbourRows   a force on a shore he took from the sea whose only harbour is wrecked, with no engineers there.
// Each is the war as it stands and only what his own side can see (fleetKnown for the enemy's ships). Nothing is written,
// no dice are thrown, no order is given for him, and no computer country reads it: only the bridge imports this file.
import { turnToDate } from '../core/ticket';
import { fleetKnown } from './carriers';
import { abroad } from './exile';
import { storesLeft } from './fortrows';
import { allied, atWar, enemyAshore, fortRow, monthsUnfed, placeName, theWords } from './game';
import { NAVY, atSea, canPass, closedTo, fleetReach, numberWord, openSeas, seaReading, shipCount, surfaceShips } from './navy';
import { PRIZES, harbourOpen, prizeOut } from './prizes';
import { seaWhat, seaWhere } from './sea-words';
import { fieldCtrl, pocketNat, pocketView } from './siege';
import { inOrAt, townName } from './towns';
import { shipsOff } from './troubleabroad';
import type { Corps, Fleet, Game, Region } from './types';
import { voyageOn } from './voyage';
import { floorWords, witherAt, witherStores } from './wither';

/** A row of the chief's list as this file makes it, for the bridge's own (TodoRow): `sort` tells the quiet run which of two rows of one title it is. */
export interface ForgottenRow { k: string; t: string; tip: string; tone?: number; cls?: string; n?: number; said?: string; sort?: string }

/** The longest title the 3D game draws on one line of the list, as the list's other rows keep it. */
const FITS = 34;
const fit = (...titles: string[]): string => titles.find((t) => t.length <= FITS) ?? titles[titles.length - 1];
const listed = (xs: string[]): string => (xs.length < 2 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
/** Where a place is, in running text: "on Wake" for one with no land beside it, else as every line says it. */
const where = (r: Region): string => (r.nb.length ? inOrAt(r) : `on ${placeName(r.name)}`);
const monthsOf = (n: number): string => (n === 1 ? 'one month' : `${numberWord(n)} months`);

// ---- A fleet that waits for him ---------------------------------------------------------------------------------

/** A fleet of his is said to wait once it has lain this many months in harbour with no order of his. */
const FLEET_WAITS = 2;

/** One fleet that waits: the months it has lain in harbour with no order, and the month it began, where that is known. */
export interface FleetWaiting { fleet: Fleet; months: number; since: number | null; /** The enemy ships seen in a sea it can reach. */ sea: number }

/** One of his own fleets, kept under his own orders, that lies in harbour fit for sea with no standing job: it does nothing until he orders it. */
const idles = (g: Game, nat: string, f: Fleet): boolean => f.nat === nat && f.ordered === true && f.stance === 'port' && shipCount(f.ships) > 0
  && !f.task && f.shadow === undefined && f.ready >= NAVY.ready.sortieAt;

/**
 * The month from which its voyage log (voyage.ts) has it in the harbour it lies in, month after month up to the last;
 * later where it did something for him from there (shelled a coast, laid mines, was sent at an enemy). Null where the
 * log is not kept, or not up to last month.
 */
function inHarbourSince(g: Game, f: Fleet): number | null {
  const log = f.voyage ?? [];
  let i = log.length - 1, t = g.turn - 1, since: number | null = null;
  if (log[i]?.t === g.turn) i--;
  if (!voyageOn(g) || log[i]?.t !== t) return null;
  for (; i >= 0 && log[i].t === t && log[i].s === 'port' && log[i].p === f.port; i--, t--) since = t;
  return Math.max(since ?? g.turn, handedSince(f), ...[f.shelled, f.attacked, f.mined].map((x) => (x ?? -1) + 1));
}

/**
 * The first month a fleet can have waited for him: the month after his admirals last ordered it (fleetwhy.ts writes
 * the month, where that is switched on; 0 where it is not known). A fleet they sailed and brought in again inside one
 * month lies in harbour in every line of its voyage log, and it was not waiting for him then (the Pacific playtest of
 * 25 December 2026: "the Mobile Fleet at Guam (since December 1942, six months)", which the admirals had sailed in
 * April and brought in during May 1943).
 */
const handedSince = (f: Fleet): number => (f.why?.[0] ?? -1) + 1;

/** His idle fleets whose months the voyage log does not tell: the bridge counts those itself, month by month, as it counts the list's standing jobs. */
export const fleetsUncounted = (g: Game, nat: string): number[] => g.fleets.filter((f) => idles(g, nat, f) && inHarbourSince(g, f) === null).map((f) => f.id);

/**
 * The fleets that wait for him, the largest first. `counted` is the bridge's own count for a fleet the log does not tell
 * of. `spared`: a fleet that is in harbour by his own choice for a reason that still holds, which is not asked about
 * (one he sent in from the OIL page while the oil is short: laidup.ts).
 */
export function fleetsWaiting(g: Game, nat: string, counted: (id: number) => number, spared?: (f: Fleet) => boolean): FleetWaiting[] {
  if (!g.nations[nat]?.atWar.some((id) => g.nations[id]?.alive)) return [];
  const out: FleetWaiting[] = [];
  for (const f of g.fleets) {
    if (!idles(g, nat, f) || spared?.(f)) continue;
    const since = inHarbourSince(g, f), months = since === null ? Math.min(counted(f.id), g.turn - handedSince(f)) : g.turn - since;
    if (months < FLEET_WAITS) continue;
    const reach = new Set(fleetReach(g, f));
    const foe = g.fleets.find((x) => reach.has(x.zone) && atSea(x) && surfaceShips(x) > 0 && atWar(g, x.nat, nat) && fleetKnown(g, x, nat) !== 'none');
    out.push({ fleet: f, months, since, sea: foe ? foe.zone : -1 });
  }
  return out.sort((a, b) => shipCount(b.fleet.ships) - shipCount(a.fleet.ships) || a.fleet.id - b.fleet.id);
}

/**
 * The row for them, or null. Amber while the enemy is about: ships of his seen in a sea such a fleet can reach, or an
 * island or a coast of the player's lost as this month opened. Otherwise a standing job like the rest. `staff` says that
 * his admirals run the navy, so that HAND BACK TO YOUR ADMIRALS stands on the fleet's page.
 */
export function fleetRow(g: Game, nat: string, staff: boolean, counted: (id: number) => number, spared?: (f: Fleet) => boolean): ForgottenRow | null {
  const all = fleetsWaiting(g, nat, counted, spared), x = all[0];
  if (!x) return null;
  const lost = g.regions.filter((r) => r.prev === nat && r.since >= g.turn - 1 && r.seas.length > 0 && atWar(g, nat, r.ctrl));
  const near = all.filter((y) => y.sea >= 0), hot = near.length > 0 || lost.length > 0, one = all.length === 1;
  // (The log keeps three years: a wait as long as all of it is told as at least that.)
  const long = (y: FleetWaiting): string => `at ${y.fleet.port} (${y.since === null ? monthsOf(y.months) : y.since > 1 && y.since === y.fleet.voyage?.[0]?.t ? `${y.months} months or more` : `since ${turnToDate(y.since).label}, ${monthsOf(y.months)}`})`;
  const told = all.slice(0, 4).map((y) => `the ${y.fleet.name} ${long(y)}`), rest = all.length - told.length;
  const why = [
    near.length ? `Enemy ships have been seen ${seaWhere(g.seas[near[0].sea].name)}, within ${one ? 'its' : `the ${near[0].fleet.name}'s`} reach.` : '',
    lost.length ? `The enemy has just taken ${listed(lost.slice(0, 3).map((r) => placeName(r.name)))} from you.` : '',
  ].filter(Boolean).join(' ');
  const name = x.fleet.name.toUpperCase();
  return {
    k: `page:fleet:${x.fleet.id}`, t: one ? fit(`THE ${name} AWAITS YOUR ORDER`, `${name} AWAITS YOUR ORDER`, 'A FLEET AWAITS YOUR ORDER') : `${all.length} FLEETS AWAIT YOUR ORDER`,
    ...(hot ? { tone: 1, sort: 'near' } : { cls: 'fleets', n: all.length, said: `${one ? 'a fleet awaits' : `${all.length} fleets await`} your order` }),
    tip: `Under your own orders and with none to carry out, ${one ? 'this fleet lies' : 'these fleets lie'} in harbour: ${listed(rest ? [...told, `${numberWord(rest)} more`] : told)}.${why ? ` ${why}` : ''}`
      + `${staff ? ` Your admirals leave ${one ? 'it' : 'them'} to you.` : ''} Give ${one ? 'it an order' : 'each an order'}${staff ? `, or press HAND BACK TO YOUR ADMIRALS on its page and they sail it again from next month` : ''}. A press opens ${one ? 'its page' : `the page of the ${x.fleet.name}`}.`,
  };
}

// ---- Corps cut off where only a ship can reach them -------------------------------------------------------------

/** Supplied ground of his within this many provinces by land is a road he can open: such corps are the row's for corps with no supplies. */
const ROAD_NEAR = 3;
/** A stretch of land of this many provinces or fewer is an island: with no supplied ground of his on it, only a ship reaches it. */
const ISLAND_MOST = 40;
/** Friendly ground joined to a place is looked over as far as this many provinces, for its harbours and its shore. */
const FRIENDLY_MOST = 12;
/** The row stands from the month its stores last this many months more, this month counted: the same notice as the row for corps with no supplies. */
export const STORES_TOLD = 2;
/** So many places have a row of their own; the rest are one row that counts them. */
const PLACES_TOLD = 3;

/** His corps cut off in one place that only a ship can reach. */
export interface CutOff {
  region: number;
  corps: Corps[];
  /** The months until the first of them is out of stores, this month counted; 0 where all are out already, and hold on withered (wither.ts). */
  left: number;
}

/**
 * The months a corps' stores last, this month counted, as its own card says them (morale.ts corpsMood): a fortress
 * crew's own, an island garrison's count (wither.ts), or what a corps carries. 0 once an island garrison has withered.
 * Null for one that is fed.
 */
export function storesMonths(g: Game, c: Corps): number | null {
  if (c.supplied) return null;
  const isle = witherAt(g, c, enemyAshore(g, c)), kept = isle ? witherStores(g, c) : undefined;
  if (kept === 0) return 0;
  const works = fortRow(g, c) ? storesLeft(g, c) : null;
  return works !== null ? Math.max(1, works) : kept ?? monthsUnfed(c.org);
}

/** The friendly ground joined to a province by land, itself first. */
function friendlyRound(g: Game, nat: string, from: number): Region[] {
  const out = [from];
  for (let i = 0; i < out.length && out.length < FRIENDLY_MOST; i++) for (const j of g.regions[out[i]].nb) if (!out.includes(j) && allied(g, nat, fieldCtrl(g, g.regions[j]))) out.push(j);
  return out.map((id) => g.regions[id]);
}

/**
 * Whether only a ship can feed his troops in a province: an island with none of his supplied ground on it; or a foothold
 * on a greater shore, cut off by the rules' own count (siege.ts, a pocket) or with no harbour at all, and no supplied
 * ground of his near by land.
 */
function onlyByShip(g: Game, nat: string, r: Region): boolean {
  const fed = g.supply[nat], step = new Map<number, number>([[r.id, 0]]), walk = [r.id];
  let road = false;
  for (let i = 0; i < walk.length && walk.length <= ISLAND_MOST; i++) for (const j of g.regions[walk[i]].nb) {
    if (step.has(j)) continue;
    const d = step.get(walk[i])! + 1;
    if (fed?.[j]) { road = true; if (d <= ROAD_NEAR) return false; }
    step.set(j, d); walk.push(j);
  }
  if (walk.length <= ISLAND_MOST) return !road;
  const ours = friendlyRound(g, nat, r.id);
  return ours.some((x) => x.seas.length > 0) && (pocketNat(g, r) === nat || !ours.some((x) => x.port));
}

/** His corps cut off where only a ship can reach them, by place, those whose stores give out first at the head. `shut`: his besieged towns, whose own row speaks for the corps in them. */
export function cutOffPlaces(g: Game, nat: string, shut: Set<number>): CutOff[] {
  const at = new Map<number, Corps[]>();
  for (const c of g.corps) if (!c.dead && c.nat === nat && !c.supplied && !shut.has(c.reg)) { const had = at.get(c.reg); if (had) had.push(c); else at.set(c.reg, [c]); }
  const out: CutOff[] = [];
  for (const [region, corps] of at) {
    const months = corps.map((c) => storesMonths(g, c) ?? 0), live = months.filter((n) => n > 0);
    if (onlyByShip(g, nat, g.regions[region])) out.push({ region, corps, left: live.length ? Math.min(...live) : 0 });
  }
  return out.sort((a, b) => (a.left || 99) - (b.left || 99) || b.corps.length - a.corps.length || a.region - b.region);
}

/**
 * What brings a supply ship to a place, by the rules' own lanes (navy.ts openSeas): a harbour where it has none, the
 * months a wrecked one is out of use, or the seas on the shortest way there that the enemy holds. '' where the lanes
 * are open, and the ships come with the next month.
 */
export function shipWords(g: Game, nat: string, r: Region): string {
  if (!g.nations[nat].seaSupply && g.nations[nat].sealift <= 0) return 'Your country has no ships to bring them stores.';
  // (By the ground, not the town: ships land the stores of an army round a town it has not taken as well, game.ts computeSupply.)
  const ports = friendlyRound(g, nat, r.id).filter((x) => x.port && x.seas.length > 0);
  if (!ports.length) {
    const beside = [...new Set(friendlyRound(g, nat, r.id).flatMap((x) => x.nb))].map((j) => g.regions[j]).filter((x) => x.port && !allied(g, nat, x.ctrl));
    return `There is no harbour there for a supply ship: take one${beside.length ? `, as ${listed(beside.slice(0, 2).map((x) => townName(x)))} beside it` : ' near by'}, and the ships can come.`;
  }
  const wrecked = ports.filter((x) => prizeOut(g, x, 'harbour') > 0);
  if (wrecked.length === ports.length && pocketNat(g, r) === nat) return wreckWords(g, wrecked[0]);
  // The way from the seas its own ships reach to the harbour, through as few seas the enemy holds as there are.
  return seaReading(g, () => {
    const open = openSeas(g, nat), cost = new Map<number, number>(), from = new Map<number, number>();
    const near: number[] = [];
    for (const x of ports) for (const z of x.seas) if (!cost.has(z)) { cost.set(z, closedTo(g, z, nat) ? 1 : 0); near.push(z); }
    let end = -1;
    while (near.length) {
      near.sort((a, b) => cost.get(a)! - cost.get(b)!);
      const z = near.shift()!;
      if (open[z]) { end = z; break; }
      for (const j of g.seas[z].adj) if (!cost.has(j) && canPass(g, z, j, nat)) { cost.set(j, cost.get(z)! + (closedTo(g, j, nat) ? 1 : 0)); from.set(j, z); near.push(j); }
    }
    if (end < 0) return 'No way by sea is open to your supply ships: a strait on it is shut to them.';
    const held: string[] = [];
    for (let z: number | undefined = end; z !== undefined; z = from.get(z)) if (closedTo(g, z, nat)) held.push(seaWhat(g.seas[z].name));
    if (!held.length) return '';
    return `The enemy's ships and aircraft hold ${listed(held.slice(0, 3))} against your supply ships: a fleet of yours there, strong enough to drive them off, brings the stores in.`;
  });
}

/** The seas his supply ships could come to if no enemy held one: from those they reach today, over every sea between, and through no strait that is shut to them. */
export function seasUnbarred(g: Game, nat: string): Uint8Array {
  return seaReading(g, () => {
    const out = Uint8Array.from(openSeas(g, nat)), q = [...out.keys()].filter((z) => out[z]);
    for (let i = 0; i < q.length; i++) for (const j of g.seas[q[i]].adj) if (!out[j] && canPass(g, q[i], j, nat)) { out[j] = 1; q.push(j); }
    return out;
  });
}

/** A wrecked harbour's months, and an engineer corps' (prizes.ts mendPrizes: beside the month that passes, it takes PRIZES.mend more off each month). */
function wreckWords(g: Game, h: Region): string {
  const out = prizeOut(g, h, 'harbour'), sooner = Math.max(1, Math.ceil(out / (1 + Math.max(0, PRIZES.mend))));
  const word = (n: number): string => (n === 1 ? 'a month' : monthsOf(n));
  return `The harbour of ${townName(h)} is wrecked, and no ship can use it for ${word(out)} more.${sooner < out ? ` An engineer corps standing there would have the quays working in ${word(sooner)}.` : ''}`;
}

/** The rows for these places (cutOffPlaces): one a place, red where stores give out this month and amber the month before, at most PLACES_TOLD; one that counts the other places; and one, plain, for garrisons that have withered and hold on. */
export function cutOffRows(g: Game, nat: string, all: CutOff[]): ForgottenRow[] {
  const live = all.filter((x) => x.left > 0 && x.left <= STORES_TOLD), gone = all.filter((x) => x.left === 0);
  const names = (cs: Corps[]): string => theWords(listed(cs.length > 4 ? [...cs.slice(0, 3).map((c) => c.name), `${numberWord(cs.length - 3)} more corps`] : cs.map((c) => c.name)));
  const count = (xs: CutOff[]): number => xs.reduce((n, x) => n + x.corps.length, 0);
  const corps = (n: number): string => (n === 1 ? 'A CORPS' : `${n} CORPS`);
  const out: ForgottenRow[] = live.slice(0, PLACES_TOLD).map((x) => {
    const r = g.regions[x.region], one = x.corps.length === 1, them = one ? 'it' : 'them';
    const first = x.corps.filter((c) => storesMonths(g, c) === x.left), all1 = first.length === x.corps.length;
    const isle = witherAt(g, first[0], enemyAshore(g, first[0])), it = first.length === 1;
    const their = it ? 'its' : 'their', they = it ? 'it' : 'they';
    const whose = all1 ? upFirst(their) : `${upFirst(names(first))} ${it ? 'has' : 'have'} the least left: ${their}`;
    const then = isle ? `${they} ${it ? 'withers' : 'wither'} to ${floorWords(isle)} of ${their} strength: ${they} ${it ? 'holds' : 'hold'} on but cannot attack` : `${they} ${it ? 'lays' : 'lay'} down ${their} arms`;
    const way = shipWords(g, nat, r);
    const off = shipsOff(g, nat, r, x.corps, (p) => p.ctrl === nat && p.id !== r.id && !!g.supply[nat]?.[p.id]);
    return {
      k: `siege:${x.region}`, tone: x.left <= 1 ? 2 : 1, ...(x.left <= 1 ? { sort: 'last' } : {}),
      t: fit(`${corps(x.corps.length)} CUT OFF ${where(r).toUpperCase()}`, `${corps(x.corps.length)} CUT OFF OVERSEAS`),
      // (A detachment named for its island says where it is in its own name: "299th Infantry, on Maui", not "on Maui on Maui".)
      tip: `${upFirst(names(x.corps))}${names(x.corps).endsWith(where(r)) ? '' : ` ${where(r)}`} ${one ? 'is' : 'are'} cut off from supply. ${whose} stores run out ${x.left === 1 ? 'this month' : 'next month'}, and then ${then}.`
        + `${way ? ` ${way}` : ` The way by sea is open again: your supply ships reach ${them} as next month opens.`}`
        + ` ${off.ships ? `Or your ships can take ${off.ships < x.corps.length ? `${numberWord(off.ships)} of them` : them} off to ${placeName(g.regions[off.port].name)} this month: BY SEA on the army's tray.` : `No ship of yours can take ${them} off this month.`} A press takes ${them} in hand.`,
    };
  });
  const more = live.slice(PLACES_TOLD);
  if (more.length) {
    const red = more[0].left <= 1, one = more.length === 1;
    out.push({
      k: `siege:${more[0].region}`, tone: red ? 2 : 1, ...(red ? { sort: 'last' } : {}), t: fit(`${count(more)} MORE CUT OFF ${one ? where(g.regions[more[0].region]).toUpperCase() : `AT ${more.length} PLACES`}`, 'MORE CORPS ARE CUT OFF OVERSEAS'),
      tip: `Cut off from supply where only a ship can reach them, beside the places named above: ${listed(more.map((x) => `${x.corps.length} corps ${where(g.regions[x.region])}, with stores until ${x.left === 1 ? 'this month' : 'next month'} ends`))}. A press takes ${one ? 'them' : 'the first'} in hand.`,
    });
  }
  if (gone.length) {
    const n = count(gone), one = n === 1, place = gone.length === 1 ? where(g.regions[gone[0].region]) : '';
    const at = gone.slice(0, 4).map((x) => `${x.corps.length === 1 ? 'one' : x.corps.length} ${where(g.regions[x.region])}`), rest = gone.length - at.length;
    const way = gone.length === 1 ? shipWords(g, nat, g.regions[gone[0].region]) : '';
    out.push({
      k: `siege:${gone[0].region}`, cls: 'withered', n, said: `${one ? 'a corps holds' : `${n} corps hold`} out with no stores ${place || 'overseas'}`,
      t: fit(`${corps(n)} HOLD${one ? 'S' : ''} OUT UNFED ${place.toUpperCase()}`.trimEnd(), `${corps(n)} HOLD${one ? 'S' : ''} OUT UNFED`),
      tip: `Cut off and out of stores, ${one ? 'a corps of yours holds' : `${n} of your corps hold`} out${place ? ` ${place}` : `: ${listed(rest ? [...at, `the rest at ${numberWord(rest)} more ${rest === 1 ? 'place' : 'places'}`] : at)}`}. ${one ? 'It has' : 'They have'} withered as far as ${one ? 'it' : 'they'} will, cannot attack and ${one ? 'gets' : 'get'} no drafts until stores reach ${one ? 'it' : 'them'} by sea.${way ? ` ${way}` : ''} A press takes ${gone.length === 1 ? (one ? 'it' : 'them') : 'the first'} in hand.`,
    });
  }
  return out;
}

// ---- Ashore with no harbour -------------------------------------------------------------------------------------

/**
 * A force of his on a shore he came to by sea, cut off by the rules' own count (siege.ts, a pocket: no road home and no
 * ship can come in), whose harbours are all wrecked with no engineers at work on them. It lives on the town's stores;
 * a row a harbour, amber. `told`: the places that have a row for corps cut off already, which says the same and the wreck too.
 */
export function harbourRows(g: Game, nat: string, told: Set<number>): ForgottenRow[] {
  const out: ForgottenRow[] = [], done = new Set<number>();
  for (const c of g.corps) {
    if (c.dead || c.nat !== nat || c.kind === 'fort' || done.has(c.reg)) continue;
    done.add(c.reg);
    if (g.flags[`pkt:${c.reg}`] === undefined || pocketNat(g, g.regions[c.reg]) !== nat) continue;
    const ground = friendlyRound(g, nat, c.reg), ports = ground.filter((x) => x.port && x.seas.length > 0 && allied(g, nat, x.ctrl));
    for (const x of ground) done.add(x.id);
    if (!ports.length || ground.some((x) => told.has(x.id)) || ports.some((x) => harbourOpen(g, x))) continue;
    const h = ports.filter((x) => prizeOut(g, x, 'harbour') > 0 && (x.owner !== nat || abroad(g, nat, x))).sort((a, b) => prizeOut(g, a, 'harbour') - prizeOut(g, b, 'harbour') || a.id - b.id)[0];
    if (!h || ports.some((x) => x.units.some((u) => !u.dead && u.kind === 'eng' && u.leave === undefined && allied(g, nat, u.nat)))) continue;
    const force = g.corps.filter((u) => !u.dead && u.nat === nat && u.kind !== 'fort' && ground.some((x) => x.id === u.reg)).length;
    const v = pocketView(g, c.reg), town = townName(h), one = force === 1;
    out.push({
      k: `goto:${h.id}`, tone: 1, t: fit(`NO HARBOUR AT ${town.toUpperCase()}`, 'A FORCE ASHORE HAS NO HARBOUR'),
      tip: `${wreckWords(g, h)} None is there now. Until a ship can come in, ${one ? 'your corps ashore lives' : `your ${numberWord(force)} corps ashore live`} on ${v && !v.spent ? `the stores of ${v.town}, enough for ${monthsOf(v.left)} more, and then on what ${one ? 'it carries' : 'they carry'}` : `what ${one ? 'it carries' : 'they carry'}: the stores of ${v?.town ?? town} are spent`}. Another harbour taken beside it would feed ${one ? 'it' : 'them'} too.`,
    });
  }
  return out;
}
