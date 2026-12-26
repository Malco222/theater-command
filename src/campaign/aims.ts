// The next aim (release 2; the campaign playtest of 24 December 2026, findings 1 and 8). Greece's short goal was won in
// October 1939 and its bold one in June 1940, "then only 13 divisions by 1946"; Germany after France read "That war is
// yours to start" at the head of its list for years. Beside his campaigns (goals.ts) the player now always has one near
// thing to play for: an aim with a clock, twelve months unless the data says otherwise, laid to fit his position on the
// day. It is an offer and nothing more. One that is won is told as a campaign won is told; one that runs out "was not
// taken up", in one quiet line and no card; and another, a different one, follows as his next month opens.
//
// The aims are data (data/campaign/aims.json): a ladder of rows, each a check that only READS the war. Nothing here is
// read by a computer country, nothing is paid or taken, and a war with nobody at the controls has no aim at all: its
// save is the same to the byte with the switch on or off. A war with a player gains the aim's own flags (all 'aim:...')
// and its lines of news, and nothing else. Behind its own switch (the flag 'aim:on', the act 'nextaimrule'): off, no
// flag of it is left in the war.
//
// The sandbox binds it: nothing is decided by the calendar or by what really happened, and an aim for a country at war
// names only an enemy it is at war with already, but for one row. (The campaign playtest of 24 December 2026, third
// round, find 8: Italy with no enemy left had 21 corps with nothing to do and read "NEXT AIM: BUILD AT HOME", with
// Athens and Cairo on its own campaign's page.) The row 'goal' names a place his own campaign asks for, and says who
// holds it and who a war there would bring in. It never says that he should go to war: that stays his choice, and a
// place he lets pass is not offered again. (The playtest of whole campaigns, 26 December 2026, find 11: in Anything goes
// the first war is won in a year or two "and nothing follows".) So does 'rival', the country he could beat next: at
// peace only where he makes his own history, or once every campaign of a great power is decided.
import data from '../../data/campaign/aims.json';
import { turnToDate } from '../core/ticket';
import { km } from './air';
import { liftView, offers } from './arsenal';
import { CIVIC, civicLevel, civicOffers } from './buildings';
import { redAlarm } from './danger';
import { staffRuns } from './depth';
import { majorsOf } from './diplomacy';
import { orderDoor, townsDoor } from './doorwords';
import { BUDGET, corpsCost, income, scheduledDivisions, specOf, upkeepTotal } from './economy';
import { inExile } from './exile';
import { EASTERN, allied, atWar, bloc, callUpHeld, storesEnd, theName, theWords, theatreName } from './game';
import { cutOffPlaces, storesMonths } from './forgotten';
import { GOAL_KEYS, GOAL_NAME, fieldDivisions, goalBarred, goalChecks, goalEndsIn, goalOf, goalState, landOf, type Goal, type GoalKey } from './goals';
import { directiveOdds, gaveUp, threatOdds } from './government';
import { guarantorsOf } from './guarantees';
import { corpsKnown, sightOf } from './intel';
import { founders, invites, leagueMembers, pathOptions, small, standsWith, whyNotInvite } from './league';
import { raisable } from './manpower';
import { NAVY, canPass, crossingRisk, crossingsOf, seaPathTo, seaReading, seaSearch } from './navy';
import { noScript } from './noscript';
import { truceBars } from './parley';
import { shipsWayWords } from './shipping';
import { SEA_DANGER } from './seamarch';
import { besieged, besiegerOf } from './siege';
import { idleTeams, techOf } from './tech';
import { inOrAt, prizesInReach, townName, townSize } from './towns';
import { dealsOf, whyNoTrade } from './trade';
import { wayNow } from './wayover';
import { TOWN_WORTH, backIn, backSpan, townBooks, townGain } from './townworth';
import { declarable } from './turn';
import type { Corps, Game, Nation, Region } from './types';
import { acrossTheWater, closedCountry } from './world';

/** Where the player stands on the day an aim is laid: see the data's own words for each. */
export type AimSpot = 'peace' | 'idle' | 'defence' | 'attack' | 'sea' | 'wait';
export type AimId = 'retake' | 'hold' | 'take' | 'capital' | 'foothold' | 'research' | 'build' | 'army' | 'trade' | 'theatre' | 'road' | 'landing' | 'goal' | 'relief' | 'bulge' | 'friend' | 'lift' | 'home' | 'rival';

/**
 * A row of the ladder. `great`: asked only of a great power. `free`: the title where the ground to clear is his own
 * country's or an ally's. `short`: the title for a list's narrow row. `own`: the sentence where the place must fly his
 * own flag. `war`: the title once he is at war with whoever holds the place. `chore`: laid only where no other row of
 * the ladder has anything for him. `apart`: not on the ladder's
 * round: layAim asks it by itself.
 */
interface AimRow { n: number; id: AimId; fits: AimSpot[]; title: string; text: string; /** What the card says that tells of it won. */ done: string; months?: number; great?: boolean; free?: string; short?: string; own?: string; war?: string; chore?: boolean; apart?: boolean }

export const AIMS = data as unknown as {
  months: number; take: { odds: number }; retake: { odds: number }; defence: { threat: number }; army: { share: number; most: number };
  theatre: { most: number }; road: { marches: number }; goal: { marches: number; most: number; first: boolean; last: number }; bulge: { odds: number; round: number };
  front: { length: number; share: number }; rival: { odds: number; marches: number; land: number }; thread: AimId[]; ladder: AimRow[];
};

/** True where the player is given aims: the grand campaign, with the switch on. */
export const nextAimOn = (g: Game): boolean => g.flags.open === 1 && g.flags['aim:on'] === 1;

/**
 * Turns the aims on or off in a campaign under way. Off, every flag of them leaves the war. False outside the grand
 * campaign, and in a war nobody plays: with no seat taken there is nobody to lay an aim for, so nothing is set and the
 * war's save is the same with the switch on or off.
 */
export function setNextAim(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['aim:on'] = 1;
  else for (const k of Object.keys(g.flags)) if (k.startsWith('aim:')) delete g.flags[k];
  return true;
}

/** The newest aim as the war keeps it: its row, the place it names (-1 for none), the count it asks for (0 for none), the month it was laid and its last month (twelve months run from September to the end of August). */
interface AimKept { row: AimRow; at: number; need: number; laid: number; by: number }

function kept(g: Game): AimKept | null {
  const row = AIMS.ladder.find((r) => r.n === g.flags['aim:row']);
  if (!row) return null;
  return { row, at: g.flags['aim:at'] ?? -1, need: g.flags['aim:need'] ?? 0, laid: g.flags['aim:laid'] ?? 0, by: g.flags['aim:by'] ?? 0 };
}

const date = (turn: number): string => turnToDate(turn).label;

/** The months a row's clock runs: the data's, and for an army never less than an infantry corps takes to raise and a month to order it in, as long as that is in this game. */
const clockOf = (g: Game, row: AimRow): number => Math.max(1, row.months ?? AIMS.months, row.id === 'army' ? (specOf(g, 'inf')?.months ?? 0) + 1 : 0);

/** Money as the player reads it everywhere: a price rounded, what he holds rounded down. */
const price = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const inHand = (pp: number): string => Math.max(0, Math.floor(pp * BUDGET.scale + 1e-6)).toLocaleString('en-US');

/** What is on order and due inside the clock, so that an aim never counts what is already paid for: divisions of corps, or levels of town buildings. */
function onOrder(g: Game, nat: string, what: 'corps' | 'civic', by: number): number {
  let s = 0;
  for (const b of g.nations[nat].queue) if (b.what === what && b.eta <= by && b.kind !== 'fort') s += what === 'corps' ? b.divs ?? 0 : 1;
  return s;
}

/** The buildings standing in the provinces a nation holds, level by level (those still going up are not counted). */
function buildingsOf(g: Game, nat: string): number {
  let s = 0;
  if (g.flags['cv:any']) for (const r of g.regions) if (r.ctrl === nat) for (const l of CIVIC.lines) s += civicLevel(g, l.id, r.id);
  return s;
}

/** The cheapest building the nation could order today, money apart, that a year's building would finish. */
function cheapestBuilding(g: Game, nat: string, months: number): { label: string; town: string; cost: number } | null {
  let best: { label: string; town: string; cost: number } | null = null;
  for (const r of g.regions) {
    if (r.ctrl !== nat || r.owner !== nat) continue;
    for (const o of civicOffers(g, nat, r.id)) if ((o.why === null || o.poor) && o.months < months && (!best || o.cost < best.cost)) best = { label: o.label, town: townName(r), cost: o.cost };
  }
  return best;
}

/**
 * (The campaign playtest of 24 December 2026, third round: Italy's first four buildings were farms, a town hall, a drill
 * ground and an aid post, the cheapest each time, while a market hall at Rome earns its price back in sixteen months.)
 * The building a sentence of the aim names: the one that pays its price back soonest among those the treasury can find
 * the money for in the aim's time, and the cheapest where none pays back.
 */
function buildingWorth(g: Game, nat: string, months: number): { label: string; town: string; cost: number; back: number } | null {
  const books = townBooks(g, nat), most = purse(g, nat, Math.min(months, 3));
  let best: { label: string; town: string; cost: number; back: number } | null = null;
  for (const r of g.regions) {
    if (r.ctrl !== nat || r.owner !== nat) continue;
    for (const o of civicOffers(g, nat, r.id)) {
      if ((o.why !== null && !o.poor) || o.months >= months || o.cost > most) continue;
      const back = backIn(o.cost, townGain(g, nat, books, r, o.line));
      if (back <= TOWN_WORTH.back && (!best || back < best.back || (back === best.back && o.cost < best.cost))) best = { label: o.label, town: townName(r), cost: o.cost, back };
    }
  }
  if (best) return best;
  const site = cheapestBuilding(g, nat, months);
  return site ? { ...site, back: Infinity } : null;
}

/** What the treasury can find inside an aim's clock: what it holds, and what each later month leaves after upkeep. */
const purse = (g: Game, nat: string, months: number): number => Math.max(0, g.nations[nat].pp) + Math.max(0, income(g, nat) - upkeepTotal(g, nat)) * Math.max(0, months - 1);

/** A country that would sign a trade agreement with him today, or undefined. */
function partnerToday(g: Game, nat: string): Nation | undefined {
  const ctx = new Map();
  return Object.values(g.nations).find((b) => b.id !== nat && b.alive && whyNoTrade(g, nat, b.id, ctx) === null);
}

const finished = (g: Game, nat: string): number => techOf(g, nat)?.done.length ?? 0;

/** Home ground: a province the nation began with, not overseas. */
const homeOf = (r: Region, nat: string): boolean => (r.first ?? r.owner) === nat && !r.overseas;

/** Enemy-held provinces in reach of his front against which his attack card, with his corps in reach brought up, reads `least` or better: the richest first. One his side already stands round is about to fall, and is left out. */
export function fairTargets(g: Game, nat: string, least: number): { r: Region; capitalOf: string | null }[] {
  if (fairMemo && fairMemo.g === g && fairMemo.nat === nat && fairMemo.least === least) return fairMemo.out;
  const out: { r: Region; capitalOf: string | null }[] = [];
  for (const p of prizesInReach(g, nat, 200)) {
    const r = g.regions[p.region];
    if (besieged(g, r)) { const by = besiegerOf(g, r); if (by && (by === nat || allied(g, nat, by))) continue; }
    // (The newcomer's playtest of 26 December 2026: "Take Khartoum", where no lorry of Italy's follows and its corps would starve.)
    if (storesEnd(g, nat, r) || directiveOdds(g, nat, r.id) < least) continue;
    out.push({ r, capitalOf: p.capitalOf && atWar(g, nat, p.capitalOf) ? p.capitalOf : null });
  }
  if (fairMemo) fairMemo = { g, nat, least, out };
  return out;
}

/** Those targets, kept while one aim is being laid (layAim opens and closes it): several rows ask for them, and each is an attack card reckoned. */
let fairMemo: { g: Game | null; nat: string; least: number; out: { r: Region; capitalOf: string | null }[] } | null = null;

/** Home provinces of his own in the hands of a country he is at war with. */
const lostHome = (g: Game, nat: string): Region[] => g.regions.filter((r) => homeOf(r, nat) && r.ctrl !== nat && atWar(g, nat, r.ctrl));

/** True where an enemy's attack card would read the data's odds or better against his capital or a home city he holds. */
function threatened(g: Game, nat: string): boolean {
  for (const r of g.regions) {
    if (r.ctrl !== nat || !homeOf(r, nat)) continue;
    const size = townSize(g, r);
    if (size !== 'capital' && size !== 'city') continue;
    const t = threatOdds(g, nat, r.id);
    if (t && t.odds >= AIMS.defence.threat) return true;
  }
  return false;
}

/**
 * His capital and the home cities he holds that the war has come near: a province an enemy holds, or an enemy corps,
 * within two provinces. The capital first, then the city worth most.
 */
function toHold(g: Game, nat: string): Region[] {
  const hot = (x: Region): boolean => atWar(g, nat, x.ctrl) || x.units.some((c) => !c.dead && atWar(g, nat, c.nat));
  const out = g.regions.filter((r) => {
    if (r.ctrl !== nat || !homeOf(r, nat)) return false;
    const size = townSize(g, r);
    if (size !== 'capital' && size !== 'city') return false;
    return r.nb.some((j) => hot(g.regions[j]) || g.regions[j].nb.some((k) => hot(g.regions[k])));
  });
  const seat = g.nations[nat].capital;
  return out.sort((a, b) => Number(b.id === seat) - Number(a.id === seat) || b.vp - a.vp || a.id - b.id);
}

/** True while an aim about a place rests: a year after one that was let go or, for a place to hold, was won. */
const rests = (g: Game, id: number): boolean => (g.flags[`aim:rest:${id}`] ?? 0) > g.turn;

/**
 * The place to hold next, or undefined. (The second playtest of late wars, 26 December 2026: France of 1943, its front
 * still, was told to hold Lyon, then Marseille, then Lyon, then Marseille, 14 months on end.) One he has just held for
 * an aim is not asked of him again for a year, unless the country itself can fall next month. `not`: never this one.
 */
const nextToHold = (g: Game, nat: string, not = -1): Region | undefined => { const out = toHold(g, nat).filter((r) => r.id !== not); return out.find((r) => !rests(g, r.id)) ?? (inPeril(g, nat) ? out[0] : undefined); };

/** The worthiest city he holds that is none of his home's and has an enemy, his ground or his army, right beside it. `not`: never this one. */
function cityWonInDanger(g: Game, nat: string, not: number): Region | undefined {
  const near = (x: Region): boolean => atWar(g, nat, x.ctrl) || x.units.some((c) => !c.dead && atWar(g, nat, c.nat));
  return g.regions.filter((r) => {
    if (r.ctrl !== nat || r.id === not || homeOf(r, nat) || rests(g, r.id)) return false;
    const size = townSize(g, r);
    return (size === 'capital' || size === 'city') && r.nb.some((j) => near(g.regions[j]));
  }).sort((a, b) => b.vp - a.vp || a.id - b.id)[0];
}

// ---- A campaign on the map, for a great power at war ---------------------------------------------------------------
// (The campaign playtest of 24 December 2026, second look, finding 8: "One aim for four years. Britain January 1942 to
// 1945: 'Germany beaten' ... there is enough to do and no one says what for"; and the night the aims were built
// Germany was offered "Take Lillehammer", then "Take Nalut", single towns with no thread between them.) A great power
// at war is offered the next step of a campaign: a stretch of ground to clear, the road to a capital, a landing that
// leads somewhere. Each is read from the map as it stands in this war and from what his own side can see; none names a
// place because history fought there, and the names are the map's own.

/**
 * The map's own name for the stretch of ground a province stands on: its side theatre's where it has one ("North
 * Africa", "the Balkans"), else the country whose ground it was on the first day ("Norway"). Overseas ground that no
 * theatre covers has none. Provinces of one name are one stretch, so Italy's theatre and Italy's own north are "Italy".
 */
const stretchName = (g: Game, r: Region): string | null => theatreName(r) ?? (r.overseas ? null : g.nations[r.first ?? r.owner]?.name ?? null);

/** The stretch's name as a sentence says it: "North Africa", "the Soviet Union". */
function stretchSaid(g: Game, r: Region): string {
  const n = g.nations[r.first ?? r.owner];
  return theatreName(r) ?? (n ? theName(n) : r.name);
}

/** A shore as a sentence begins with it, by the map's own way of saying where: "The Highlands", "Calabria", "Rennes". */
const shoreSaid = (r: Region): string => { const s = inOrAt(r).replace(/^(in|at) /, ''); return s.charAt(0).toUpperCase() + s.slice(1); };

/** True where the stretch a province stands on carries a country's name, and that country is his own or an ally's: its ground is freed, not cleared. */
function toFree(g: Game, nat: string, r: Region): boolean {
  const name = stretchName(g, r);
  for (const id of Object.keys(g.nations)) if (g.nations[id].name === name) return id === nat || allied(g, nat, id);
  return false;
}

/**
 * How one stretch stands for him: the provinces his enemies hold on it; whether he has a front on it (ground of the
 * stretch that he holds, or an ally's with a field corps of his on it, beside theirs); how much of his army stands
 * at that front; and the province to take next. (An ally's front alone is no front of his: on the first day Germany
 * was offered North Africa for Italy's Libya, with Italy at peace and no German there.)
 */
interface Stretch { name: string; left: number; front: boolean; weight: number; step: number; tier: number; beside: number; vp: number }

/**
 * Every stretch on which a country he is at war with holds ground (or the one named, alone). One walk over the map:
 * the view asks it every time the screen is drawn again, so nothing here reckons odds or searches by sea.
 * The province to take next is one beside ground he holds or where his troops stand, the one with most of his
 * divisions beside it; with none, one beside an ally's ground; with none of those, the first on the map.
 */
function stretches(g: Game, nat: string, only: string | null = null): Map<string, Stretch> {
  const out = new Map<string, Stretch>();
  const foes = new Map<string, boolean>(), friends = new Map<string, boolean>();
  const foe = (id: string): boolean => { let v = foes.get(id); if (v === undefined) foes.set(id, (v = atWar(g, nat, id))); return v; };
  const friend = (id: string): boolean => { let v = friends.get(id); if (v === undefined) friends.set(id, (v = id === nat || allied(g, nat, id))); return v; };
  for (const r of g.regions) {
    if (!foe(r.ctrl)) continue;
    const name = stretchName(g, r);
    if (name === null || (only !== null && name !== only)) continue;
    let s = out.get(name);
    if (!s) out.set(name, (s = { name, left: 0, front: false, weight: 0, step: -1, tier: 9, beside: 0, vp: 0 }));
    s.left++;
    let tier = 2, beside = 0;
    for (const j of r.nb) {
      const x = g.regions[j];
      let divs = 0;
      for (const c of x.units) if (c.nat === nat && !c.dead && c.kind !== 'fort') divs += c.divs;
      beside += divs;
      if (x.ctrl === nat || divs > 0) tier = 0;
      else if (tier > 1 && friend(x.ctrl)) tier = 1;
      if (!s.front && (x.ctrl === nat || divs > 0) && stretchName(g, x) === name) s.front = true;
    }
    s.weight += beside;
    if (tier < s.tier || (tier === s.tier && (beside > s.beside || (beside === s.beside && r.vp > s.vp)))) { s.step = r.id; s.tier = tier; s.beside = beside; s.vp = r.vp; }
  }
  return out;
}

/**
 * The stretch to clear, as the province to take first on it, or null. A stretch is an aim where his enemies hold
 * `theatre.most` provinces of it or fewer and he has a front on it already (ground of it that he holds, or an ally's
 * that his troops stand on, beside theirs): so on the first day of a war across a border the first town over it is
 * the aim, and the country behind it follows. Of several, the one where most of his army stands. On the defence only his own country's ground is named. `not` is a province of the
 * stretch his last aim named; `lean`, where the aim before was won on a stretch, allows that stretch alone.
 */
function stretchFor(g: Game, nat: string, spot: AimSpot, not: number, lean: number): number | null {
  const skip = not >= 0 ? stretchName(g, g.regions[not]) : null, want = lean >= 0 ? stretchName(g, g.regions[lean]) : null;
  if (lean >= 0 && want === null) return null;
  let best: Stretch | null = null;
  for (const s of stretches(g, nat, want).values()) {
    if (s.left > AIMS.theatre.most || !s.front || s.name === skip || (spot === 'defence' && s.name !== g.nations[nat].name)) continue;
    if (!best || s.weight > best.weight || (s.weight === best.weight && s.left < best.left)) best = s;
  }
  return best ? best.step : null;
}

/** True for ground at his own front: a province he holds, or one where a field corps of his stands. */
const atFront = (x: Region, nat: string): boolean => x.ctrl === nat || x.units.some((c) => c.nat === nat && !c.dead && c.kind !== 'fort');

/**
 * The road from his front to a place in enemy hands, through ground held by countries he is at war with: how many
 * marches off it lies (1: it is beside his front) and the province to take next on the way, the one of the nearest
 * with most of his divisions beside it. Null where no such road leads there today.
 */
export function roadTo(g: Game, nat: string, to: Region): { marches: number; next: Region } | null {
  if (!atWar(g, nat, to.ctrl)) return null;
  const seen = new Uint8Array(g.regions.length);
  let ring = [to.id];
  seen[to.id] = 1;
  for (let d = 1; ring.length; d++) {
    let next: Region | null = null, most = -1;
    for (const id of ring) {
      const r = g.regions[id];
      if (!r.nb.some((j) => atFront(g.regions[j], nat))) continue;
      let beside = 0;
      for (const j of r.nb) for (const c of g.regions[j].units) if (c.nat === nat && !c.dead && c.kind !== 'fort') beside += c.divs;
      if (beside > most) { next = r; most = beside; }
    }
    if (next) return { marches: d, next };
    const out: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (!seen[j] && atWar(g, nat, g.regions[j].ctrl)) { seen[j] = 1; out.push(j); }
    ring = out;
  }
  return null;
}

/** So many provinces lost to an enemy, more than were won from it, in so many months: his is no front to march on a capital from. */
const GIVING_WAY = { net: 4, months: 3 };
/**
 * (The newcomer's night of 26 December 2026: "The road to Moscow" was laid for Germany in the month after five provinces fell to
 * the Soviet Union, Kiev among them, and 26 corps with them.) Whether his front against the holder of `r` is giving way: what
 * changed hands between the two lately and stands so today.
 */
function givingWay(g: Game, nat: string, r: Region): boolean {
  const lately = g.regions.filter((x) => x.since > g.turn - GIVING_WAY.months && x.prev);
  const lost = lately.filter((x) => x.ctrl === r.ctrl && x.prev === nat).length, won = lately.filter((x) => x.ctrl === nat && x.prev === r.ctrl).length;
  return lost - won >= GIVING_WAY.net;
}

/**
 * The capital to march on: a seat of government in the hands of a country he is at war with, `road.marches` marches
 * from his front or nearer, by a road whose first province lies on a stretch where he has a front already (as for a
 * stretch to clear: across a border not yet crossed, the first town is the aim; from Normandy the road to Brussels
 * begins in France). The nearest; of two as near, a great power's, then the
 * richer. `lean`, where the aim before was won on a stretch, puts a capital of that stretch first.
 */
function capitalFor(g: Game, nat: string, not: number, lean: number): number | null {
  const dist = new Int16Array(g.regions.length).fill(-1);
  let ring: number[] = [];
  for (const r of g.regions) if (atFront(r, nat)) { dist[r.id] = 0; ring.push(r.id); }
  const found: Region[] = [];
  for (let d = 1; d <= AIMS.road.marches && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) {
      const x = g.regions[j];
      if (dist[j] >= 0 || !atWar(g, nat, x.ctrl)) continue;
      dist[j] = d;
      next.push(j);
      if (seatOf(g, x) && (x.first ?? x.owner) !== nat && j !== not && !givingWay(g, nat, x)) found.push(x);
    }
    ring = next;
  }
  if (!found.length) return null;
  const all = stretches(g, nat), want = lean >= 0 ? stretchName(g, g.regions[lean]) : null, great = majorsOf(g);
  const inside = (r: Region): boolean => { const way = roadTo(g, nat, r), name = way ? stretchName(g, way.next) : null; return name !== null && !!all.get(name)?.front; };
  const mine = (r: Region): number => Number(want !== null && stretchName(g, r) === want);
  const fit = found.filter(inside).sort((a, b) => mine(b) - mine(a) || dist[a.id] - dist[b.id] || Number(great.includes(b.owner)) - Number(great.includes(a.owner)) || b.vp - a.vp || a.id - b.id);
  return fit.length ? fit[0].id : null;
}

/** What his own side sees on a shore today, by the sight his map is drawn with: whether anything is known, and the corps and the forts seen (a fort not identified is one more flag among the corps, as on his map). */
function seenAt(g: Game, nat: string, to: Region): { known: boolean; corps: number; forts: number } {
  const sight = sightOf(g, nat)[to.id];
  if (!sight) return { known: false, corps: 0, forts: 0 };
  const there = g.corps.filter((c) => !c.dead && c.reg === to.id && !allied(g, c.nat, nat));
  const forts = there.filter((c) => c.kind === 'fort' && sight === 2 && corpsKnown(g, c, nat).level !== 'none').length;
  return { known: true, corps: there.length - forts, forts };
}

/** The shores looked at for one laying: the crossings are a search by sea, and a laying may ask twice. */
let shoresMemo: { g: Game; turn: number; nat: string; shores: Region[] } | null = null;

/** A shore no farther than this from the enemy's capital leads into his own country, and one no farther than twice as much is on the way there. */
const SHORE_NEAR = 1500;
/** Of shores as far from every enemy capital, the one nearer his own comes first, in steps of this many kilometres. */
const SHORE_HOME = 4000;

/**
 * The friendly ground an army of his can come to: 1 where it is joined by land to one of his corps or to his capital, 2
 * where his ships must carry it to a harbour first, by crossings that are not dangerous (seamarch.ts SEA_DANGER). (The
 * playtest of whole campaigns, 26 December 2026: Germany's next aim was Qena, then Hurghada, for twelve months in two wars
 * of six: beaches on the Red Sea that only Italy's Massawa looks at, with Suez in British hands and the whole army in
 * Europe, while Alexandria lay across the water from Apulia.)
 */
function comesTo(g: Game, nat: string): Uint8Array {
  const out = new Uint8Array(g.regions.length), walk: number[] = [], waters = new Set<string>();
  const add = (id: number, how: number): void => { if (id >= 0 && !out[id] && allied(g, nat, g.regions[id].ctrl)) { out[id] = how; walk.push(id); } };
  const byLand = (from: number, how: number): void => { for (let i = from; i < walk.length; i++) for (const j of g.regions[walk[i]].nb) add(j, how); };
  add(g.nations[nat].capital, 1);
  for (const c of g.corps) if (c.nat === nat && !c.dead && c.kind !== 'fort') add(c.reg, 1);
  byLand(0, 1);
  const ports = g.regions.filter((r) => r.port && r.seas.length > 0 && allied(g, nat, r.ctrl));
  for (let i = 0; i < walk.length; i++) {
    const r = g.regions[walk[i]], water = r.seas.join(',');
    if (!r.port || !r.seas.length || waters.has(water)) continue;
    waters.add(water);
    const ways = seaSearch(g, nat, r, {}), had = walk.length;
    for (const p of ports) if (!out[p.id]) { const path = seaPathTo(ways, p); if (path && crossingRisk(g, nat, path) < SEA_DANGER) add(p.id, 2); }
    byLand(had, 2);
  }
  return out;
}

/**
 * The enemy shores his ships can reach this month, the best outlook first, by what he can see. They are the beaches his
 * own page reckons crossings to (navy.ts crossingsOf: enemy shore his army cannot march to), each by its safest
 * crossing, without those a closed sea, a lost sky or a want of ships bars today. The shores of a great power come
 * first, and among them those that lead toward its capital. (The playtest of 25 December 2026: America in the middle of
 * its war with Japan was offered a foothold in Aysen, the south of Chile, which had joined the Axis; three games of
 * eight.) Where none of them does, the one nearer his own capital: Pearl Harbor and not Douala for a Japan whose enemies
 * sit in London and Washington. A shore that leads somewhere comes before one that does not: one with enemy ground
 * behind the beach, before an island that is all there is; then one across the water from ground his army stands on, before
 * one whose harbour his ships must carry it to first. Then, as his landing card orders its warnings: a beach whose
 * sea the enemy can close behind the force comes last, a whole island that can be cut off before it; then the shore
 * where he sees no army before one he cannot see, and that before one he sees defended, the fewer corps the better; then
 * the safer crossing. One where he sees as many corps as his ships carry in a month is no better for being near.
 */
export function shoresFor(g: Game, nat: string): Region[] {
  if (shoresMemo && shoresMemo.g === g && shoresMemo.turn === g.turn && shoresMemo.nat === nat) return shoresMemo.shores;
  const rows: { to: Region; side: number; end: number; quay: number; cut: number; held: number; far: number; home: number; seen: number; risk: number }[] = [];
  const great = majorsOf(g), lift = g.nations[nat].sealift, own = g.nations[nat].capital;
  // (Each beach once, by the safest way to it.)
  const come = lift > 0 ? seaReading(g, () => comesTo(g, nat)) : null;
  for (const x of come ? crossingsOf(g, nat, { every: true }) : []) {
    if (!come![x.from.id]) continue; // (An ally's harbour that no corps of his can come to is no way there for him.)
    const s = seenAt(g, nat, x.to), hold = x.account.hold, seat = g.nations[x.to.ctrl]?.capital ?? -1;
    rows.push({
      to: x.to, side: Number(!great.includes(x.to.ctrl)), end: Number(!x.to.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))), quay: come![x.from.id], cut: hold.open ? 0 : hold.island ? 1 : 2,
      held: Number(s.known && s.corps + s.forts >= lift), far: seat < 0 ? 2 : Math.min(2, Math.floor(km(g, x.to.id, seat) / SHORE_NEAR)), home: own < 0 ? 0 : Math.floor(km(g, x.to.id, own) / SHORE_HOME),
      seen: !s.known ? 1 : s.corps + s.forts ? 1 + s.corps + s.forts : 0, risk: x.account.risk,
    });
  }
  rows.sort((a, b) => a.side - b.side || a.end - b.end || a.quay - b.quay || a.cut - b.cut || a.held - b.held || a.far - b.far || a.home - b.home || a.seen - b.seen || a.risk - b.risk || a.to.id - b.to.id);
  shoresMemo = { g, turn: g.turn, nat, shores: rows.map((x) => x.to) };
  return shoresMemo.shores;
}

// ---- The campaign first ---------------------------------------------------------------------------------------------
// (The campaign playtest of 24 December 2026, third round, find 8. Italy after France fell: "no enemy, 21 corps with
// nothing to do, 'NEXT AIM: BUILD AT HOME' ... wanted: the next town the campaign needs".) With no enemy he can reach,
// the aim is the place his own campaign names and he does not hold.

/** What a campaign of his says of a place it names: which campaign, whether his own flag must fly there, whether it does, and whether that campaign is still open. */
interface Wanted { key: GoalKey; goal: Goal; own: boolean; done: boolean; open: boolean }

/** The first open campaign of his that names a place, or else a decided one that did; null where none does. */
function wantedBy(g: Game, nat: string, at: number): Wanted | null {
  let any: Wanted | null = null;
  for (const key of GOAL_KEYS) {
    const goal = goalOf(g, nat, key);
    if (!goal || !(goal.hold ?? []).concat(goal.own ?? []).includes(g.regions[at]?.name)) continue;
    const c = goalChecks(g, nat, goal).find((x) => x.place === at && (x.kind === 'hold' || x.kind === 'own'));
    if (!c) continue;
    const w: Wanted = { key, goal, own: c.kind === 'own', done: c.done, open: goalState(g, key) === 'open' && !goalBarred(g, nat, goal) };
    if (w.open) return w;
    any = any ?? w;
  }
  return any;
}

/** The seas a landing force could cross to from his own harbours, by the rule his list of countries to declare war on is made with (turn.ts declarable). */
function seasInReach(g: Game, nat: string): Set<number> {
  const depth = new Map<number, number>(), q: number[] = [];
  if (g.nations[nat].sealift > 0) for (const r of g.regions) if (r.port && r.ctrl === nat) for (const z of r.seas) if (!depth.has(z)) { depth.set(z, 1); q.push(z); }
  for (let i = 0; i < q.length; i++) {
    const d = depth.get(q[i])!;
    if (d < NAVY.landing.range) for (const j of g.seas[q[i]].adj) if (!depth.has(j) && canPass(g, q[i], j, nat)) { depth.set(j, d + 1); q.push(j); }
  }
  return new Set(q);
}

/**
 * The way to a place in other hands, through the ground of the country that holds it or of his enemies: how many
 * marches off his side's ground it lies and where that ground begins, or, with no road within the data's marches, the
 * shore his ships could land on. Null where neither leads there.
 */
function wayTo(g: Game, nat: string, to: Region, seas: Set<number> | null, most = AIMS.goal.marches): { marches: number; from: Region; sea: boolean } | null {
  const seen = new Set<number>([to.id]);
  let ring = [to.id], shore: { marches: number; from: Region; sea: boolean } | null = null;
  for (let d = 1; d <= most && ring.length; d++) {
    for (const id of ring) for (const j of g.regions[id].nb) if (allied(g, nat, g.regions[j].ctrl)) return { marches: d, from: g.regions[j], sea: false };
    if (!shore && seas) for (const id of ring) if (g.regions[id].seas.some((z) => seas.has(z))) { shore = { marches: d, from: g.regions[id], sea: true }; break; }
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (!seen.has(j) && (g.regions[j].ctrl === to.ctrl || atWar(g, nat, g.regions[j].ctrl))) { seen.add(j); next.push(j); }
    ring = next;
  }
  return shore;
}

/**
 * The place his campaign asks for next, or null: of the first of his open campaigns that names one he does not hold and
 * has a road or a crossing to, first one held by a country he is at war with already, then the nearest. A place he let
 * pass once is never offered again, nor is the bold campaign once one of its places was; the bold campaign, an offer
 * in itself, waits until he has had a first aim, and names no country with more than `goal.most` times his divisions.
 * (A campaign that is won by an army ashore, America's, is there to free the place it names: while the country whose
 * town it is still holds it, no neutral is told of Paris.)
 */
function campaignFor(g: Game, nat: string, not: number): number | null {
  let may: Set<string> | null = null, seas: Set<number> | null = null;
  for (const key of GOAL_KEYS) {
    const goal = goalOf(g, nat, key);
    if (!goal || goalState(g, key) !== 'open' || goalBarred(g, nat, goal)) continue;
    if (key === 'bold' && (g.flags['aim:no:bold'] === 1 || g.flags['aim:row'] === undefined)) continue;
    let best: { at: number; rank: number } | null = null;
    for (const c of goalChecks(g, nat, goal)) {
      const r = c.done || (c.kind !== 'hold' && c.kind !== 'own') || c.place === undefined ? undefined : g.regions[c.place];
      if (!r || r.id === not || g.flags[`aim:no:${r.id}`] === 1 || !g.nations[r.ctrl]?.alive) continue;
      const war = atWar(g, nat, r.ctrl);
      // (The late wars' third round, 26 December 2026: Italy bought its peace from America with Benghazi and Tobruk, and read "NEXT
      // AIM: TRIPOLI ... whether it comes to a war is for you to choose" the month after.) None in the hands of a country his word binds him to.
      if (!war && ((goal.ashore && (r.first ?? r.owner) === r.ctrl) || truceBars(g, nat, r.ctrl) || !(may ?? (may = new Set(declarable(g)))).has(r.ctrl))) continue;
      if (key === 'bold' && fieldDivisions(g, r.ctrl) > AIMS.goal.most * fieldDivisions(g, nat)) continue;
      const way = wayTo(g, nat, r, seas ?? (seas = seasInReach(g, nat)));
      // (A country that ships its army across the ocean lands through its friends' ports: no coast need lie within range of its own.)
      if (!way && (war || !acrossTheWater(g, nat, majorsOf(g)).includes(r.ctrl))) continue;
      const rank = (war ? 0 : 1000) + (way ? way.marches * 2 + Number(way.sea) : 100);
      if (!best || rank < best.rank) best = { at: r.id, rank };
    }
    if (best) return best.at;
  }
  return null;
}

/**
 * (The newcomer's night playtest of 26 December 2026: "Take Khartoum" with Cairo, the town Italy's short campaign asks
 * for, beside its front and ten months left; "The bulge at Balikpapan", then "Relieve Palau", with Singapore open to
 * Japan's army in the campaign's last months; "Clear Italy" with America's army a march from Paris.) The place of his
 * short or long campaign that comes before what the map offers, though he has other fair attacks: one in enemy hands
 * beside his side's ground that his army can take at fair odds, or, in a campaign's last `goal.last` months, any that he
 * has a road or a crossing to, the nearest first (`late`: these alone). `home`: only ground of his own country, for one
 * whose cities an enemy can attack.
 */
function campaignFirst(g: Game, nat: string, not: number, home: boolean, late: boolean): number | null {
  if (!AIMS.goal.first) return null;
  let seas: Set<number> | null = null;
  for (const key of ['short', 'long'] as GoalKey[]) {
    const goal = goalOf(g, nat, key);
    if (!goal || goalState(g, key) !== 'open' || goalBarred(g, nat, goal)) continue;
    const left = goalEndsIn(g, nat, goal) - g.turn + 1;
    if (left < 2 || (late && left > AIMS.goal.last)) continue; // (in its last month it is too late to be told of it)
    let best: { at: number; rank: number } | null = null;
    for (const c of goalChecks(g, nat, goal)) {
      const r = c.done || (c.kind !== 'hold' && c.kind !== 'own') || c.place === undefined ? undefined : g.regions[c.place];
      if (!r || r.id === not || !atWar(g, nat, r.ctrl) || gaveUp(g, nat, r.id) === g.turn) continue;
      const his = (r.first ?? r.owner) === nat;
      if (home && !his) continue;
      const way = wayTo(g, nat, r, seas ?? (seas = seasInReach(g, nat)));
      if (!way) continue;
      const fair = !way.sea && way.marches === 1 && directiveOdds(g, nat, r.id) >= (his ? AIMS.retake : AIMS.take).odds;
      // (One he let pass while the sea lay between, or at peace, is offered again once his front has come to it.)
      if (!fair && (left > AIMS.goal.last || (way.sea && g.flags[`aim:no:${r.id}`] === 1))) continue;
      const rank = fair ? 0 : way.marches * 2 + Number(way.sea);
      if (!best || rank < best.rank) best = { at: r.id, rank };
    }
    if (best) return best.at;
  }
  return null;
}

/**
 * (The late wars of 26 December 2026: a Germany in Moscow, six months left to beat a Soviet Union with an eighth of its
 * will, and its next aim was "Clear North Africa".) The front of the enemy a campaign asks him to beat, in that
 * campaign's last `goal.last` months, where he is at war with it and stands beside it with a great front; else null.
 */
function foeWanted(g: Game, nat: string): { foe: string; step: number } | null {
  if (!AIMS.goal.first) return null;
  for (const key of ['short', 'long'] as GoalKey[]) {
    const goal = goalOf(g, nat, key);
    if (!goal || goalState(g, key) !== 'open' || goalBarred(g, nat, goal)) continue;
    const left = goalEndsIn(g, nat, goal) - g.turn + 1;
    if (left < 2 || left > AIMS.goal.last) continue;
    const foes = goalChecks(g, nat, goal).filter((c) => c.kind === 'beaten' && !c.done && c.who && atWar(g, nat, c.who)).map((c) => c.who!);
    const front = foes.length ? greatFronts(g, nat).find((f) => foes.includes(f.foe)) : undefined;
    if (front) return front;
  }
  return null;
}

/** Countries as a sentence lists them: "Britain", "Britain and France". */
const listed = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

/** What stands between him and a place his campaign asks for: who holds it, with how much, whether they are at war, and who a war there would bring in, by what the war card tells him and no more. */
function betweenWords(g: Game, nat: string, r: Region, w: Wanted | null, most = AIMS.goal.marches): string {
  const foe = g.nations[r.ctrl];
  if (!foe) return '';
  const them = theName(foe), way = wayTo(g, nat, r, seasInReach(g, nat), most);
  const road = !way ? '' : way.sea ? ' The way there is by sea.' : way.marches === 1 ? (atWar(g, nat, foe.id) ? ' It lies beside your front.' : ' It lies on your border.') : ` By land it is ${way.marches} marches, from ${townName(way.from)}.`;
  if (atWar(g, nat, foe.id)) return `In the hands of ${them}, and you are at war.${road}`;
  if (allied(g, nat, foe.id)) return `${theName(foe, true)} keeps it: it must be under your own flag.`;
  const divs = (id: string): number => Math.round(fieldDivisions(g, id));
  const comes = [...new Set([...guarantorsOf(g, nat, foe.id).filter((x) => x.comes).map((x) => x.nat), ...standsWith(g, nat, foe.id)])].map((id) => theName(g.nations[id]));
  const peace = ` You are at peace with ${them}: ${comes.length ? `a war there brings ${listed(comes)} in.` : 'whether it comes to a war is for you to choose.'}`;
  // (The newcomer's night of 26 December 2026: Sweden was sent to DIPLOMACY for an alliance with Finland, at war with Russia, and the League takes in no country that fights.)
  const fights = bloc(foe) ? [] : foe.atWar.filter((x) => g.nations[x]?.alive);
  const league = !w || w.own || !small(nat) || !small(foe.id) ? '' : fights.length ? ` An alliance with it would do as well, once its war with ${listed(fights.map((x) => theName(g.nations[x])))} is over: the League takes in no country that is fighting.` : ' An alliance with it would do as well: open DIPLOMACY.';
  return `In the hands of ${them}, with ${divs(foe.id)} divisions to your ${divs(nat)}.${peace}${league}${road}`;
}

// ---- Two aims the map offers in a quiet stretch -----------------------------------------------------------------------

/** His field corps in a province that no supplies reach. */
const unfedAt = (g: Game, nat: string, at: number): Corps[] => g.regions[at].units.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && !c.supplied);

/** Places where troops of his are cut off and hold on: in a besieged town of his side, or where only a ship can feed them (forgotten.ts). The most corps first. */
function toRelieve(g: Game, nat: string): number[] {
  const at = new Set<number>();
  for (const x of cutOffPlaces(g, nat, new Set())) if (x.left > 0) at.add(x.region);
  for (const r of g.regions) if (allied(g, nat, r.ctrl) && besieged(g, r)) at.add(r.id);
  return [...at].filter((id) => unfedAt(g, nat, id).length > 0 && !rests(g, id)).sort((a, b) => unfedAt(g, nat, b).length - unfedAt(g, nat, a).length || a - b);
}

/** Of the provinces round a place, those his side holds and those his enemies hold. */
function roundOf(g: Game, nat: string, r: Region): { ours: number; theirs: number } {
  let ours = 0, theirs = 0;
  for (const j of r.nb) if (allied(g, nat, g.regions[j].ctrl)) ours++; else if (atWar(g, nat, g.regions[j].ctrl)) theirs++;
  return { ours, theirs };
}

/** The one enemy province that juts into his front: `bulge.round` or more of the provinces round it are his side's, more than are the enemy's, troops of his stand beside it, and his attack card reads the data's odds or better. */
function bulgeFor(g: Game, nat: string, not: number, foe: string | null = null): number | null {
  const fit: { r: Region; round: number }[] = [];
  for (const r of g.regions) {
    if (r.id === not || !atWar(g, nat, r.ctrl) || (foe !== null && r.ctrl !== foe)) continue;
    const { ours, theirs } = roundOf(g, nat, r);
    if (ours < AIMS.bulge.round || ours <= theirs || theirs < 1 || !r.nb.some((j) => g.regions[j].units.some((c) => c.nat === nat && !c.dead && c.kind !== 'fort'))) continue;
    fit.push({ r, round: ours - theirs });
  }
  fit.sort((a, b) => b.round - a.round || b.r.vp - a.r.vp || a.r.id - b.r.id);
  for (const x of fit) if (directiveOdds(g, nat, x.r.id) >= AIMS.bulge.odds) return x.r.id;
  return null;
}

/**
 * The countries round his own: beside it, beside one of its neighbours, or on a sea of its own coast. (The small
 * countries' playtest of 25 December 2026: Yugoslavia's next aim was "A league with Ireland", whose army could never
 * come to it. A league's members go to war for one another, so a far one is a war more and no help.)
 */
function aroundOf(g: Game, nat: string): Set<string> {
  const out = new Set<string>(), seas = new Set<number>();
  for (const r of g.regions) if (r.ctrl === nat) {
    for (const z of r.seas) seas.add(z);
    for (const j of r.nb) { out.add(g.regions[j].ctrl); for (const k of g.regions[j].nb) out.add(g.regions[k].ctrl); }
  }
  for (const r of g.regions) if (r.seas.some((z) => seas.has(z))) out.add(r.ctrl);
  return out;
}

/** The country a small one could stand in one league with, by his own order this month: one that says yes today, or a member of the League whose door is open. Not one his own campaign asks for already: its own row speaks of it. */
function friendFor(g: Game, nat: string, not: number): number | null {
  const me = g.nations[nat];
  if (!small(nat) || me.atWar.length || g.flags['aim:no:friend'] === 1) return null;
  const named = new Set(GOAL_KEYS.flatMap((key) => (goalState(g, key) === 'open' ? goalOf(g, nat, key)?.league ?? [] : [])));
  let ids: string[] = [];
  if (me.league) ids = invites(g, nat).filter((x) => x.ok && whyNotInvite(g, nat, x.nat) === null).map((x) => x.nat);
  else {
    const path = pathOptions(g, nat).find((p) => p.ok && (p.id === 'found' || p.id === 'join'));
    if (path) ids = path.id === 'found' ? founders(g, nat).filter((x) => x.ok).map((x) => x.nat) : leagueMembers(g).map((n) => n.id);
  }
  const near = ids.length ? aroundOf(g, nat) : null;
  const id = ids.find((x) => x !== nat && !named.has(x) && g.nations[x].capital !== not && near!.has(x));
  return id === undefined ? null : g.nations[id].capital;
}

/**
 * The corps a month his ships are to carry, one more than they do with all he has on the stocks, or null: asked of a
 * country whose campaign wants an army ashore, or whose enemies lie over the sea, while his yards still take an order
 * for troopships that his purse can meet. (The second playtest's America: 83 corps at home in 1945 for want of ships.)
 */
function liftFor(g: Game, nat: string, spot: AimSpot, months: number): number | null {
  const me = g.nations[nat];
  if (me.sealift <= 0 || staffRuns(g, nat, 'build')) return null;
  if (spot !== 'sea' && !GOAL_KEYS.some((key) => !!goalOf(g, nat, key)?.ashore && goalState(g, key) === 'open')) return null;
  const v = liftView(g, nat), o = v.room > 0 ? offers(g, nat).find((x) => x.key === 'ship:tp') : undefined;
  return o && o.at >= 0 && o.months < months && o.cost <= purse(g, nat, months) ? me.sealift + v.building.length + 1 : null;
}

/** The capital a government in exile left, while a country it is at war with holds it; else null. */
function homeSeat(g: Game, nat: string): number | null {
  if (!inExile(g, nat)) return null;
  const home = g.regions[g.flags[`exhome:${nat}`]];
  return home && atWar(g, nat, home.ctrl) ? home.id : null;
}

/** The ground of his side nearest to a place of his home: by road where one leads there, else the harbour that lies nearest by the map. */
function groundNear(g: Game, nat: string, to: Region): { at: Region; marches: number } | null {
  const way = wayTo(g, nat, to, null);
  if (way) return { at: way.from, marches: way.marches };
  // (His own colonies lie an ocean away: a harbour near home is a friend's, or he has none.)
  const far = (r: Region): number => Math.hypot(r.x - to.x, r.y - to.y);
  const port = g.regions.filter((r) => r.port && !(r.owner === nat && r.overseas) && allied(g, nat, r.ctrl) && !besieged(g, r)).sort((a, b) => far(a) - far(b) || a.id - b.id)[0];
  return port ? { at: port, marches: 0 } : null;
}

// ---- The next rival ---------------------------------------------------------------------------------------------------
// (The playtest of whole campaigns, 26 December 2026, find 11: in Anything goes the first war is won in ten to twenty
// months "and nothing follows". Germany, all three campaigns won, read "Build at home" for ten months of peace; Poland,
// 50 divisions to Hungary's 16 and still at war with it, read "Hold Krakow" and "Hold Lwow" by turns; and in the late
// wars America, with 288 divisions and Japan alone still standing, was offered "A new trade agreement".)

/** The land provinces a country holds that are no colony over the sea: what a war on it is worth. */
const homeland = (g: Game, id: string): number => g.regions.reduce((n, r) => n + Number(r.ctrl === id && !r.overseas), 0);

/** The provinces the first of his open campaigns that counts them still lacks, with that campaign; null where none does. */
function lacking(g: Game, nat: string): { key: GoalKey; more: number } | null {
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined;
    const c = goal && !goalBarred(g, nat, goal) ? goalChecks(g, nat, goal).find((x) => x.kind === 'land' && !x.done) : undefined;
    if (c) return { key, more: Math.max(1, Math.ceil((c.need ?? 0) - (c.have ?? 0))) };
  }
  return null;
}

/** Whether a country holds the capital of one that is beaten, and none of its own open campaigns asks for a thing it hasn't got. */
function conqueror(g: Game, nat: string): boolean {
  if (!Object.values(g.nations).some((n) => n.id !== nat && !n.alive && !n.dormant && g.regions[n.capital]?.ctrl === nat)) return false;
  return GOAL_KEYS.every((key) => { const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined; return !goal || goalChecks(g, nat, goal).every((x) => x.done); });
}

/** Who a war on a country brings in on its side today: its guarantors, and those who stand with it. */
const comeFor = (g: Game, nat: string, on: string): string[] => [...new Set([...guarantorsOf(g, nat, on).filter((x) => x.comes).map((x) => x.nat), ...standsWith(g, nat, on)])].filter((x) => x !== on);

/**
 * The capital of the country he could beat next, or null. At war it is one of his enemies whose army in the field is no
 * larger than his: one his own campaigns ask him to beat first, then a great power, then the weakest for what it holds.
 * With no war on, and only where he makes his own history (Anything goes), or as a great power whose campaigns are all
 * decided, it is a neighbour he may declare war on and has the better of by `rival.odds`, with all who would come to its
 * help: one his campaigns name first, then the most ground for the least army. One he lets pass at peace is not named again.
 *
 * (A beginner's Romania, 26 December 2026: Bulgaria, Hungary and Yugoslavia beaten, the short and the bold campaign won in
 * December 1942, and "another aim follows" all through 1943 with 60,000 lying idle.) A smaller country that has beaten another
 * and holds its capital, and whose own campaigns ask no more of it than to keep what they name, is offered the next one too.
 *
 * (The late wars' third round, 26 December 2026. Turkey, Anything goes, Syria won in a year and France alone still its enemy, with
 * no ground of either beside the other's: "A new trade agreement" and "A bigger army" by turns from 1942 to 1946, 25 of its corps
 * waiting for a front, its long campaign three provinces short.) So a smaller country whose enemies are all out of its reach
 * is offered a neighbour as one at peace is.
 */
function rivalFor(g: Game, nat: string, not: number): number | null {
  const war = g.nations[nat].atWar.some((id) => g.nations[id]?.alive), at = rivalWith(g, nat, not, !war);
  return at !== null || !war || majorsOf(g).includes(nat) || prizesInReach(g, nat, 1).length || lostHome(g, nat).length || threatened(g, nat) ? at : rivalWith(g, nat, not, true);
}
/** The same, among the countries he may declare war on (`atPeace`), or among his enemies. */
function rivalWith(g: Game, nat: string, not: number, atPeace: boolean): number | null {
  const me = g.nations[nat], ours = fieldDivisions(g, nat), great = majorsOf(g);
  if (ours <= 0) return null;
  const states = GOAL_KEYS.filter((key) => goalOf(g, nat, key)).map((key) => goalState(g, key));
  if (atPeace && !(noScript(g) ? states.some((x) => x !== 'open') || lacking(g, nat) : great.includes(nat) ? states.length && states.every((x) => x !== 'open') : conqueror(g, nat))) return null;
  const named = new Set(GOAL_KEYS.flatMap((key) => (goalState(g, key) === 'open' ? goalOf(g, nat, key)?.beaten ?? [] : [])));
  const over = atPeace ? [] : acrossTheWater(g, nat, great);
  let seas: Set<number> | null = null, best: { at: number; rank: number } | null = null;
  for (const id of atPeace ? declarable(g) : me.atWar) {
    const n = g.nations[id], r = n?.alive && !n.dormant ? g.regions[n.capital] : undefined;
    if (!r || r.ctrl !== id || r.id === not || closedCountry(id) || inExile(g, id)) continue;
    if (atPeace && (g.flags[`aim:no:${r.id}`] === 1 || truceBars(g, nat, id))) continue;
    const theirs = Math.max(1, fieldDivisions(g, id) + (atPeace ? comeFor(g, nat, id).reduce((s, x) => s + fieldDivisions(g, x), 0) : 0));
    if (ours < theirs * (atPeace ? AIMS.rival.odds : 1)) continue;
    const way = wayTo(g, nat, r, seas ?? (seas = seasInReach(g, nat)), AIMS.rival.marches);
    if (atPeace ? !way : !way && !over.includes(id)) continue;
    // (A neighbour of his own home first: Germany, with Tunis in its hands, was named South Africa and Iran.)
    const near = !way ? 0.3 : (way.sea ? 0.3 : way.from.overseas ? 0.4 : 1) * (4 / (3 + way.marches));
    const worth = Math.min(AIMS.rival.land, homeland(g, id)) * Math.min(4, ours / theirs) * near;
    const rank = Number(named.has(id)) * 10000 + (atPeace ? 0 : Number(great.includes(id)) * 1000) + worth;
    if (!best || rank > best.rank || (rank === best.rank && r.id < best.at)) best = { at: r.id, rank };
  }
  return best ? best.at : null;
}

/** The country whose capital a place is, whoever holds it. */
const countryAt = (g: Game, at: number): Nation | undefined => Object.values(g.nations).find((n) => n.capital === at);

// ---- A great front opens ----------------------------------------------------------------------------------------------
// (The same find: "an aim laid in a lull gives way when a great war opens". Germany kept "A bigger army", laid in the
// quiet before, while the whole of its army went over a new border.)

/**
 * The great powers he has a great front with today, each with the province of theirs that most of his divisions stand
 * beside: `front.length` provinces of his front or more lie beside theirs, or `front.share` of his field army stands
 * there. The largest front first.
 */
function greatFronts(g: Game, nat: string): { foe: string; step: number; divs: number; len: number }[] {
  const foes = majorsOf(g).filter((m) => m !== nat && atWar(g, nat, m));
  if (!foes.length) return [];
  const all = Math.max(1, fieldDivisions(g, nat)), out: { foe: string; step: number; divs: number; len: number }[] = [];
  const at = new Map<string, { len: number; divs: number; beside: Map<number, number> }>(foes.map((m) => [m, { len: 0, divs: 0, beside: new Map() }]));
  for (const r of g.regions) {
    if (!allied(g, nat, r.ctrl)) continue;
    let divs = 0;
    for (const c of r.units) if (c.nat === nat && !c.dead && c.kind !== 'fort') divs += c.divs;
    if (r.ctrl !== nat && divs <= 0) continue;
    const told = new Set<string>();
    for (const j of r.nb) {
      const f = at.get(g.regions[j].ctrl);
      if (!f) continue;
      f.beside.set(j, (f.beside.get(j) ?? 0) + divs);
      if (!told.has(g.regions[j].ctrl)) { told.add(g.regions[j].ctrl); f.len++; f.divs += divs; }
    }
  }
  for (const [foe, f] of at) {
    if (!f.len || (f.len < AIMS.front.length && f.divs < AIMS.front.share * all)) continue;
    let step = -1;
    for (const [j, d] of f.beside) if (step < 0 || d > f.beside.get(step)! || (d === f.beside.get(step)! && j < step)) step = j;
    out.push({ foe, step, divs: f.divs, len: f.len });
  }
  return out.sort((a, b) => b.divs - a.divs || b.len - a.len || (a.foe < b.foe ? -1 : 1));
}

/**
 * The first of those fronts that has opened since an aim was last laid: a war with a great power is told of once.
 * (The newcomer's playtest, 26 December 2026: Germany, all its army on the Soviet border, and "Clear Poland", then "Clear
 * Latvia" were set aside a month apart, "the war with the United Kingdom comes first": six divisions
 * beside Gibraltar and in Libya.) One with a third of his divisions beside it, or fewer, that another front of his
 * has, a longer one, is a side show until it grows.
 */
const newFront = (g: Game, nat: string): { foe: string; step: number } | undefined => {
  const all = greatFronts(g, nat);
  return all.find((f) => g.flags[`aim:vs:${f.foe}`] !== 1 && !all.some((x) => x.divs >= 3 * f.divs && x.len > f.len));
};

/**
 * Where the player stands today, and why a defence is one: `pressed` where home ground of his is in enemy hands or his
 * capital or a home city is under threat, not where he only has no fair attack to make.
 */
function standsAt(g: Game, nat: string): { spot: AimSpot; pressed: boolean } {
  const me = g.nations[nat], great = majorsOf(g).includes(nat);
  if (!me.atWar.some((id) => g.nations[id]?.alive)) return { spot: great ? 'idle' : 'peace', pressed: false };
  // (No enemy ground beside his own, and none of his beside the enemy's: the sea, or other countries, lie between.)
  if (!prizesInReach(g, nat, 1).length && !lostHome(g, nat).length) return { spot: great ? 'sea' : 'wait', pressed: false };
  if (lostHome(g, nat).length || threatened(g, nat)) return { spot: 'defence', pressed: true };
  return { spot: fairTargets(g, nat, AIMS.take.odds).length ? 'attack' : 'defence', pressed: false };
}

/** Where the player stands today, for the aim that would be laid (the data says each position in words). */
export const aimSpot = (g: Game, nat: string): AimSpot => standsAt(g, nat).spot;

/**
 * The aim a row would give him today, or null where it cannot be done, is already true, or has nothing to name. `not`
 * is the place his last aim named when it came from this row: the next place is offered, never the same one again.
 * `spot` is where he stands today, and `lean` the place of an aim just won that the next one is to carry on from (-1
 * for none): the rows of a campaign read them.
 */
function fromRow(g: Game, nat: string, row: AimRow, not: number, spot: AimSpot, lean = -1): { at: number; need: number } | null {
  const me = g.nations[nat], months = clockOf(g, row);
  if (row.great && !majorsOf(g).includes(nat)) return null;
  switch (row.id) {
    case 'retake': {
      // Beside ground he holds, the capital first, then the province worth most.
      const back = lostHome(g, nat).filter((r) => r.id !== not && r.nb.some((j) => g.regions[j].ctrl === nat) && directiveOdds(g, nat, r.id) >= AIMS.retake.odds && gaveUp(g, nat, r.id) === undefined)
        .sort((a, b) => Number(b.cap) - Number(a.cap) || b.vp - a.vp || a.id - b.id);
      return back.length ? { at: back[0].id, need: 0 } : null;
    }
    case 'hold': { const r = nextToHold(g, nat, not); return r ? { at: r.id, need: 0 } : null; }
    case 'take': { const t = fairTargets(g, nat, AIMS.take.odds).find((x) => !x.capitalOf && x.r.id !== not); return t ? { at: t.r.id, need: 0 } : null; }
    case 'capital': { const t = fairTargets(g, nat, AIMS.take.odds).find((x) => !!x.capitalOf && x.r.id !== not); return t ? { at: t.r.id, need: 0 } : null; }
    case 'theatre': { const at = stretchFor(g, nat, spot, not, lean); return at === null ? null : { at, need: 0 }; }
    case 'road': { const at = capitalFor(g, nat, not, lean); return at === null ? null : { at, need: 0 }; }
    case 'landing': {
      // (The second playtest of late wars, 26 December 2026: MOVE THE ARMY named the way to Tokyo by Niigata and the aim
      // asked for Nagano.) Where his staff has a crossing that leads to a great enemy, the aim is its beach.
      const way = nat === g.human ? wayNow(g) : null;
      const r = (way && way.beach !== not ? g.regions[way.beach] : undefined) ?? shoresFor(g, nat).find((x) => x.id !== not);
      return r ? { at: r.id, need: 0 } : null;
    }
    case 'goal': { const at = campaignFor(g, nat, not); return at === null ? null : { at, need: 0 }; }
    case 'relief': { const at = toRelieve(g, nat).find((x) => x !== not); return at === undefined ? null : { at, need: 0 }; }
    case 'home': { const at = homeSeat(g, nat); return at === null ? null : { at, need: 0 }; }
    case 'bulge': { const at = bulgeFor(g, nat, not); return at === null ? null : { at, need: 0 }; }
    case 'lift': { const need = liftFor(g, nat, spot, months); return need === null ? null : { at: -1, need }; }
    case 'rival': { const at = rivalFor(g, nat, not); return at === null ? null : { at, need: 0 }; }
    case 'friend': { const at = friendFor(g, nat, not); return at === null ? null : { at, need: 0 }; }
    // (The playtest of 24 December 2026, second look: "one province more, anywhere" led nowhere.) A great power is
    // now offered a shore by name (the row 'landing'), and this one only while no shore can be named for it: every
    // crossing barred today, or out of his ships' reach.
    case 'foothold': return me.sealift > 0 && !(majorsOf(g).includes(nat) && shoresFor(g, nat).length) ? { at: -1, need: landOf(g, nat) + 1 } : null;
    case 'research': return techOf(g, nat) && !staffRuns(g, nat, 'research') && idleTeams(g, nat) > 0 ? { at: -1, need: finished(g, nat) + 1 } : null;
    case 'build': {
      // (The newcomer's night, 26 December 2026.) Nor where he gave the order BUILD THEM UP EVERY MONTH (every-month.ts): it wins the aim by itself.
      if (staffRuns(g, nat, 'towns') || g.flags[`plank:${nat}`] === 1) return null;
      const site = cheapestBuilding(g, nat, months);
      return site && site.cost <= purse(g, nat, months) ? { at: -1, need: buildingsOf(g, nat) + onOrder(g, nat, 'civic', g.turn + months - 1) + 1 } : null;
    }
    case 'army': {
      // A share of the army he has, and never more than his men and his money can raise inside the clock.
      const spec = specOf(g, 'inf'), cost = corpsCost(g, nat, 'inf');
      if (staffRuns(g, nat, 'build') || !spec) return null;
      // (The review of the night it was built: France's dated mobilisation won this aim in two months with no order
      // given.) An aim he wins by waiting is no aim. So the corps that history's mobilisation still brings inside the
      // clock are counted as had, like those on order; and while a standing call-up raises a wave every month (a
      // country with a plan for one, at war with a great power, the call-up not held), the aim is not offered at all.
      if (EASTERN.mobilisation[nat] && !callUpHeld(g, nat) && me.atWar.some((e) => majorsOf(g).includes(e))) return null;
      const corps = Math.min(raisable(g, nat, spec.divs), cost > 0 ? Math.floor(purse(g, nat, months) / cost) : Infinity);
      const room = Math.floor(Math.min(1000, corps) * spec.divs + 1e-9);
      if (room < 1) return null;
      const have = Math.floor(fieldDivisions(g, nat) + onOrder(g, nat, 'corps', g.turn + months - 1) + scheduledDivisions(g, nat, g.turn + months - 1) + 1e-9);
      return { at: -1, need: have + Math.min(room, AIMS.army.most, Math.max(1, Math.round(have * AIMS.army.share))) };
    }
    case 'trade': return !staffRuns(g, nat, 'towns') && partnerToday(g, nat) ? { at: -1, need: dealsOf(g, nat).length + 1 } : null;
    default: return null;
  }
}

/** How much of what a counting aim asks for he has today. */
function haveOf(g: Game, nat: string, id: AimId): number {
  return id === 'foothold' ? landOf(g, nat) : id === 'research' ? finished(g, nat) : id === 'build' ? buildingsOf(g, nat) : id === 'army' ? fieldDivisions(g, nat) : id === 'trade' ? dealsOf(g, nat).length : id === 'lift' ? g.nations[nat].sealift : 0;
}

/**
 * How an aim stands: done, still open, or void, because the place it names is now held by a country he is not at war
 * with (a peace, an armistice, an ally who keeps a province of his): there is nothing left to do for it.
 */
function standing(g: Game, nat: string, a: AimKept): 'done' | 'open' | 'void' {
  // (A place to hold is won by the clock, and only while it is his: once lost, there is nothing left to hold. It is won
  // too on the day no enemy is left: the same France was still holding Marseille a month after its war had ended.)
  if (a.row.id === 'hold') return g.regions[a.at]?.ctrl !== nat ? 'void' : g.turn > a.by || (g.flags['aim:peace'] !== 1 && !g.nations[nat].atWar.some((id) => g.nations[id]?.alive)) ? 'done' : 'open';
  if (a.row.id === 'theatre') {
    // (A stretch is clear when no country he is at war with holds a province of it, however that came about.)
    const r = g.regions[a.at], name = r ? stretchName(g, r) : null;
    if (!r || name === null) return 'void';
    if (stretches(g, nat, name).size) return 'open';
    // (The late wars' third round, 26 December 2026. Japan bought peace from the Soviet Union with Manchuria, and Italy from Britain with
    // Benghazi and Tobruk, and the month's card said NO ENEMY IS LEFT IN MANCHUKUO, "Aim won". Ground a peace left to the other side was not cleared.)
    return g.regions.some((x) => x.ctrl !== nat && truceBars(g, nat, x.ctrl) && stretchName(g, x) === name && !allied(g, nat, x.ctrl)) ? 'void' : 'done';
  }
  if (a.row.id === 'goal') {
    // (His campaign's own check, tick for tick with the objectives page. Peace with its holder ends nothing here: the
    // place is still his campaign's, until that campaign is decided or an ally keeps what his own flag must fly over.)
    const w = wantedBy(g, nat, a.at);
    // (But a truce does, for as long as it runs: no aim asks him to break his word. The late wars' third round, campaignFor.)
    return !w ? 'void' : w.done ? 'done' : !w.open || (w.own && allied(g, nat, g.regions[a.at].ctrl)) || truceBars(g, nat, g.regions[a.at].ctrl) ? 'void' : 'open';
  }
  if (a.row.id === 'relief') {
    // (Relieved when every corps of his there is fed again and no enemy stands round the town. With none left there, taken off or lost, there is nobody to relieve.)
    const r = g.regions[a.at], here = r ? r.units.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort') : [];
    return !here.length ? 'void' : here.every((c) => c.supplied) && !(allied(g, nat, r.ctrl) && besieged(g, r)) ? 'done' : 'open';
  }
  if (a.row.id === 'friend') {
    const me = g.nations[nat], n = countryAt(g, a.at);
    if (!n?.alive || (bloc(me) !== null && !me.league) || (bloc(n) !== null && !n.league) || atWar(g, nat, n.id)) return 'void';
    return me.league && n.league ? 'done' : 'open';
  }
  if (a.row.id === 'rival') {
    // (Won with its capital, or with the country out of the war for good. A treaty that makes it an ally ends the aim without a word; a peace does not: the war was his to begin.)
    const n = countryAt(g, a.at), r = g.regions[a.at];
    if (!n || !r || n.dormant || (n.alive && allied(g, nat, n.id))) return 'void';
    if (allied(g, nat, r.ctrl)) return 'done';
    return n.alive && (atWar(g, nat, r.ctrl) || (g.flags['aim:peace'] >= 1 && r.ctrl === n.id)) ? 'open' : 'void';
  }
  if (a.row.id === 'retake' || a.row.id === 'take' || a.row.id === 'capital' || a.row.id === 'road' || a.row.id === 'landing' || a.row.id === 'bulge' || a.row.id === 'home') {
    const r = g.regions[a.at];
    if (!r) return 'void';
    if (a.row.id === 'retake' ? r.ctrl === nat : allied(g, nat, r.ctrl)) return 'done';
    return atWar(g, nat, r.ctrl) ? 'open' : 'void';
  }
  return haveOf(g, nat, a.row.id) >= a.need - 1e-9 ? 'done' : 'open';
}

/** Whether no road and no ship of his side's leads to a place any more. */
const cutFrom = (g: Game, nat: string, r: Region): boolean => !r.nb.some((j) => allied(g, nat, g.regions[j].ctrl)) && !wayTo(g, nat, r, seasInReach(g, nat));

/** The nation whose seat of government a province is, or null. */
const seatOf = (g: Game, r: Region): Nation | null => { const n = g.nations[r.owner]; return r.cap && n && n.capital === r.id ? n : null; };

/** An aim's title and sentence, with its place, its count and its day filled in. */
function wordsOf(g: Game, nat: string, a: AimKept): { title: string; text: string; short: string; done: string } {
  const r = a.at >= 0 ? g.regions[a.at] : undefined;
  const place = !r ? '' : a.row.id === 'landing' ? shoreSaid(r) : a.row.id === 'retake' ? r.name : townName(r);
  const owner = r ? (a.row.id === 'friend' ? countryAt(g, r.id) : undefined) ?? seatOf(g, r) ?? g.nations[r.owner] : undefined;
  const w = r && a.row.id === 'goal' ? wantedBy(g, nat, r.id) : null;
  // ({Area}: the stretch a province stands on, by the map's own name. {In}: "in Sicily", "at Hamburg".)
  const area = r && a.row.id === 'theatre' ? stretchSaid(g, r) : '';
  const fill = (t: string): string => t.replace(/\{Place\}/g, place).replace(/\{Area\}/g, area).replace(/\{In\}/g, r ? inOrAt(r) : '').replace(/\{Owner\}/g, owner ? theName(owner) : '').replace(/\{Need\}/g, String(a.need)).replace(/\{When\}/g, date(a.by)).replace(/\{Campaign\}/g, w ? GOAL_NAME[w.key] : 'campaign');
  // ("Take Canton", but plain "Zagreb" while the country that holds it is at peace with him: that war is his to choose.)
  const waits = !!r && !atWar(g, nat, r.ctrl) && !allied(g, nat, r.ctrl);
  const title = fill(r && a.row.free && a.row.id === 'theatre' && toFree(g, nat, r) ? a.row.free : r && a.row.war && !waits ? (AIMS.ladder.find((x) => x.id === 'retake' && (r.first ?? r.owner) === nat)?.title ?? a.row.war) : a.row.title);
  // (Belgium in exile, without a corps left: "1 divisions are under arms".)
  return { title, text: fill(w?.own && a.row.own ? a.row.own : a.row.text).replace(/^1 divisions are /, 'One division is '), short: a.row.short ? fill(a.row.short) : title, done: fill(a.row.done) };
}

/**
 * The week a line of news is dated, as game.ts newsWeek reads it but without its note: an aim's line must leave
 * nothing behind in the war except itself.
 */
function weekOf(g: Game): number {
  const me = g.human, at = me ? g.order.indexOf(me) : -1, reached = g.flags.newsweek ?? 0, month = (g.turn - 1) * 4;
  if (at < 0 || g.phase <= at) return g.week;
  let floor = reached > month ? reached - month : 0;
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn === g.turn; i--) if (g.reports[i].attNat === me) floor = Math.max(floor, g.reports[i].week);
  return Math.max(g.week, floor);
}

/** The words every line of news about an aim carries: the quiet-months run and the tests know the lines by them. */
// (The campaign playtest of 24 December 2026, third round: America's lines read "The United States' next aim ...", with
// no s after the mark, so its runs of quiet months took every one of them for news of a campaign, and stopped.)
export const AIM_NEWS = ' next aim ';
const SET_ASIDE = 'is set aside: ', WAR_CAME = `${SET_ASIDE}the war has come`, COMES_FIRST = ' comes first.', TOO_STRONG = `${SET_ASIDE}the enemy there is too strong for now`;
const IN_PERIL = `${SET_ASIDE}your own country is in danger`, NO_WAY = `${SET_ASIDE}no road or ship of yours reaches it now`;
/** (The campaign playtest of 24 December 2026, third round, find 8.) The same for a new front with a great power. */
const frontFirst = (g: Game, foe: string): string => `${SET_ASIDE}the war with ${theName(g.nations[foe])}${COMES_FIRST.slice(0, -1)}`;
/** What the news says of an aim whose month went by with nothing done for it: an offer he let pass, which asks nothing of him. */
export const AIM_LEFT = 'was not taken up';
/**
 * Whether the aim's news of a month is only an offer let pass and the next one laid in its place: nothing was won,
 * and no war set an aim aside. (The campaign playtest of 24 December 2026, second look: a run of quiet months stopped
 * once a year for a country that never took an aim up, 4 of Greece's 14 stops. Such a month is told, and no more.
 * The third round: nor for one his staff sets aside for a new front. The war that opens there stops the run by itself,
 * and a front that only grew long in a war he is fighting asks nothing of him.)
 */
export const aimOnlyLeft = (lines: string[]): boolean => lines.some((t) => t.indexOf(`${AIM_NEWS}${AIM_LEFT}: `) >= 0 || t.indexOf(COMES_FIRST) >= 0 || t.indexOf(TOO_STRONG) >= 0) && !lines.some((t) => t.indexOf(`${AIM_NEWS}is won: `) >= 0 || t.indexOf(WAR_CAME) >= 0);

function tell(g: Game, nat: string, said: string, title: string, place: number): void {
  // (An aim set aside for the war is told in a sentence of its own shape: 'Greece's next aim "New research" is set aside: the war has come.')
  const words = said.indexOf(SET_ASIDE) === 0 ? `"${title}" ${said}.` : `${said}: ${title}.`;
  g.headlines.push({ turn: g.turn, week: weekOf(g), text: theWords(`${g.nations[nat].name}'s${AIM_NEWS}${words}`), kind: 'goal', nat, ...(place >= 0 ? { region: place } : {}) });
}

/** The rows of a campaign: one of them won, and the next aim carries it on (layAim). */
const THREADED: AimId[] = ['theatre', 'road', 'landing', 'foothold', 'goal', 'home'];

/** The rows whose place is not a place to take: the same province may be named by them after an aim of another kind named it. */
const NOT_TAKEN: AimId[] = ['theatre', 'hold', 'relief', 'home'];
/** The rows that name one enemy town to take. */
const TO_TAKE: AimId[] = ['retake', 'take', 'capital', 'bulge'];
/** The rows that send him out: none of them is his aim while the red alarm for his own country stands. */
const OUTWARD: AimId[] = ['take', 'capital', 'bulge', 'road', 'landing', 'foothold', 'goal', 'rival'];
/**
 * Whether the red alarm for his country stands: "Finland can fall next month" (danger.ts). (Seen on the Mac, 25 December
 * 2026: under that alarm, beside the cabinet's directive to hold Helsinki, the next aim was set: "Take Belomorsk".)
 */
const inPeril = (g: Game, nat: string): boolean => nat === g.human && redAlarm(g, nat);

/** A field corps of his. */
const his = (c: Corps, nat: string): boolean => c.nat === nat && !c.dead && c.kind !== 'fort';
/**
 * (The newcomer's playtest of 26 December 2026, find 1: "an aim is taken back just as the player carries it out", seven
 * aims of seven. Germany's "March on Warsaw" was set aside for the war with France, in five wars of five, while his army
 * lay round Warsaw; and "The road to Paris was not taken up" with Paris under siege for two months.) Whether an army of
 * his is carrying the aim out: it stands in the enemy province it names, round the town or in it, or in any enemy
 * province of the stretch it asks him to clear. Such an aim stays his aim, whatever else comes.
 */
function underWay(g: Game, nat: string, a: AimKept): boolean {
  if (a.at < 0 || !(TO_TAKE.includes(a.row.id) || OUTWARD.includes(a.row.id) || a.row.id === 'theatre')) return false;
  const in_ = (r: Region): boolean => atWar(g, nat, r.ctrl) && r.units.some((c) => his(c, nat));
  if (a.row.id !== 'theatre') return in_(g.regions[a.at]);
  const name = stretchName(g, g.regions[a.at]);
  return name !== null && g.regions.some((r) => in_(r) && stretchName(g, r) === name);
}
/** And whether his main effort lies there: `front.share` of his field army or more stands in the province it names or beside it. */
function mainEffort(g: Game, nat: string, a: AimKept): boolean {
  if (a.at < 0 || !(TO_TAKE.includes(a.row.id) || OUTWARD.includes(a.row.id) || a.row.id === 'theatre') || !atWar(g, nat, g.regions[a.at].ctrl)) return false;
  let divs = 0;
  for (const id of [a.at, ...g.regions[a.at].nb]) for (const c of g.regions[id].units) if (his(c, nat)) divs += c.divs;
  return divs > 0 && divs >= AIMS.front.share * fieldDivisions(g, nat);
}

/** The month a war that still goes on began, as declared by either (0: it stood when the game opened); -1 where they are at peace. */
const warSince = (g: Game, a: string, b: string): number => (!atWar(g, a, b) ? -1 : g.flags[`war:${a}:${b}`] ?? g.flags[`war:${b}:${a}`] ?? 0);
/**
 * (The same playtest's night round: Italy's "Athens" said "a war there brings the United Kingdom and France in", and was
 * set aside for the war with the United Kingdom the month its army stood in Salonika, two marches from the town.) Whether
 * this great enemy came in because of the war the aim is about: at war with him from the same month as the country that
 * holds the place, or the next, with an army of his in that country. He knew the price when he paid it, so the aim
 * stands until its own clock has run.
 */
function cameWith(g: Game, nat: string, a: AimKept, foe: string): boolean {
  if (a.at < 0 || !(TO_TAKE.includes(a.row.id) || OUTWARD.includes(a.row.id))) return false;
  const holder = g.regions[a.at].ctrl, mine = warSince(g, nat, holder), late = warSince(g, nat, foe) - mine;
  if (foe === holder || mine < 0 || late < 0 || late > 1) return false;
  return g.regions.some((r) => (r.owner === holder || r.ctrl === holder) && r.units.some((c) => his(c, nat)));
}

/** So many months more an aim's clock waits for an army that stands next door to the place. */
const NEXT_DOOR = 3;
/** (The same Italy: the clock ran out on "Athens" with its army a march away.) Whether an army of his stands beside the place, on ground of the country that holds it, no longer than NEXT_DOOR months past the aim's last one. */
function nextDoor(g: Game, nat: string, a: AimKept): boolean { return g.turn <= a.laid + clockOf(g, a.row) - 1 + NEXT_DOOR && atTheGate(g, nat, a); }
/** The same with no count of the months. */
function atTheGate(g: Game, nat: string, a: AimKept): boolean {
  if (a.at < 0 || !(TO_TAKE.includes(a.row.id) || OUTWARD.includes(a.row.id))) return false;
  const holder = g.regions[a.at].ctrl;
  return atWar(g, nat, holder) && g.regions[a.at].nb.some((j) => (g.regions[j].owner === holder || g.regions[j].ctrl === holder) && g.regions[j].units.some((c) => his(c, nat)));
}

/** An aim that has just been decided, for the card that tells of one won: `done` is what he has brought about, where `title` is the order. */
export interface AimEnd { won: boolean; title: string; done: string; text: string; place: number }

/**
 * Looks at the open aim and returns it if it is decided just now: won the moment what it asks for holds (what stands
 * as the month after its last one opens still counts, as for a campaign), not taken up once that month has gone by.
 * A place to hold is won when its clock has run with the place still his, or when no enemy is left. One that has become void (the place to
 * hold is lost, the place to take is now a friend's or a neutral's), or whose country has fallen, goes without a word. Safe to call as often as an interface likes.
 *
 * (The campaign playtest of 24 December 2026, second look: an aim laid at peace, "New research", stood on through an
 * attack on his country.) An aim laid at peace and not yet won is set aside once he is at war with a living country:
 * closed without blame in one line of news of its own, counted neither as won nor as left ('aim:end' 4), and the aim
 * that fits the war is laid as his month opens, the ladder tried from its head.
 *
 * (The newcomer's playtest of 26 December 2026, find 1.) One that an army of his is carrying out is not taken back, and
 * its clock waits for him: it is in its last month for as long as his army stands there (underWay).
 */
export function judgeAims(g: Game, nat: string): AimEnd | null {
  if (!nextAimOn(g) || g.flags['aim:open'] !== 1) return null;
  const me = g.nations[nat], a = kept(g);
  const close = (end: number): void => { delete g.flags['aim:open']; g.flags['aim:end'] = end; };
  if (!me || !me.alive || !a) { close(3); return null; }
  const st = standing(g, nat, a);
  if (st === 'void') { close(3); return null; }
  // (An aim his own campaign named goes on into the war for it: whoever holds the place is the enemy he chose.)
  const forIt = (a.row.id === 'goal' || a.row.id === 'rival') && atWar(g, nat, g.regions[a.at].ctrl);
  if (st !== 'done' && g.flags['aim:peace'] === 1 && !forIt && me.atWar.some((id) => g.nations[id]?.alive)) {
    close(4);
    tell(g, nat, WAR_CAME, wordsOf(g, nat, a).title, a.at);
    return null;
  }
  // (Third round, find 8: "an aim laid in a lull gives way when a great war opens".) A front with a great power that
  // was not there when the aim was laid sets it aside without blame, unless the aim is about that very front, or is
  // a few months' stand for a place of his own.
  const busy = st !== 'done' && underWay(g, nat, a);
  const front = st === 'done' || busy || mainEffort(g, nat, a) ? undefined : newFront(g, nat);
  if (front && !cameWith(g, nat, a, front.foe)) {
    const about = a.row.id === 'hold' || a.row.id === 'relief' || (a.at >= 0 && (g.regions[a.at].ctrl === front.foe || (a.row.id === 'theatre' && stretchName(g, g.regions[a.at]) === stretchName(g, g.regions[front.step]))));
    if (about) g.flags[`aim:vs:${front.foe}`] = 1;
    else if (a.at >= 0 || placeToName(g, nat)) {
      close(4);
      tell(g, nat, frontFirst(g, front.foe), wordsOf(g, nat, a).title, a.at);
      return null;
    }
  }
  // (The playtester's last look: "Next aim: take back Tarija" beside the news that the cabinet had given Tarija up.) A
  // place to take that his cabinet gives up this month as beyond his army is no aim of his either: set aside without blame.
  if (st !== 'done' && !busy && TO_TAKE.includes(a.row.id) && gaveUp(g, nat, a.at) === g.turn) {
    close(4);
    tell(g, nat, TOO_STRONG, wordsOf(g, nat, a).title, a.at);
    return null;
  }
  // (The same for one that sends him out while his own country can fall next month, and for a town to take that nothing of
  // his can reach any more: Belgium, led from the Congo, was asked for eleven months to take back Liege.)
  const lost = st === 'done' || busy ? '' : OUTWARD.includes(a.row.id) && inPeril(g, nat) ? IN_PERIL : TO_TAKE.includes(a.row.id) && cutFrom(g, nat, g.regions[a.at]) ? NO_WAY : '';
  if (lost) {
    close(4);
    tell(g, nat, lost, wordsOf(g, nat, a).title, a.at);
    return null;
  }
  const stays = busy || (st !== 'done' && g.turn > a.by && nextDoor(g, nat, a));
  if (stays && g.turn > a.by) g.flags['aim:by'] = g.turn;
  if (st !== 'done' && (stays || g.turn <= a.by)) return null;
  const won = st === 'done';
  close(won ? 1 : 2);
  // (An offer let pass is not made again: a place of his campaign, the whole of the bold one, a league.)
  // (But a town of his campaign that his army stands beside is no offer let pass: it comes round again.)
  if (!won && a.row.id === 'goal' && !atTheGate(g, nat, a)) g.flags[`aim:no:${wantedBy(g, nat, a.at)?.key === 'bold' ? 'bold' : a.at}`] = 1;
  if (!won && a.row.id === 'friend') g.flags['aim:no:friend'] = 1;
  if (!won && a.row.id === 'rival' && g.flags['aim:peace'] >= 1 && !forIt) g.flags[`aim:no:${a.at}`] = 1;
  if (!won && a.row.id === 'relief') g.flags[`aim:rest:${a.at}`] = g.turn + AIMS.months;
  if (won && a.row.id === 'hold') g.flags[`aim:rest:${a.at}`] = g.turn + AIMS.months;
  if (won) g.flags['aim:won'] = (g.flags['aim:won'] ?? 0) + 1;
  const w = wordsOf(g, nat, a);
  tell(g, nat, won ? 'is won' : AIM_LEFT, w.title, a.at);
  return { won, title: w.title, done: w.done, text: w.text, place: a.at };
}

/**
 * The aim for a front with a great power that has just opened: a capital of theirs on the road, a stretch of their
 * ground he has a front on already, their richest town at fair odds, a place where their line juts into his, or, where
 * he is pressed at home, a place of his own to hold. Null where none of them can be named there today.
 */
function frontAim(g: Game, nat: string, front: { foe: string; step: number }, pressed: boolean, notAt: (id: AimId) => number, laid: (r: AimRow, at: number, need: number) => AimKept): AimKept | null {
  const row = (id: AimId): AimRow | undefined => AIMS.ladder.find((x) => x.id === id && (!x.great || majorsOf(g).includes(nat)));
  const theirs = (at: number | null | undefined): number | null => (at !== null && at !== undefined && g.regions[at]?.ctrl === front.foe ? at : null);
  const fair = fairTargets(g, nat, AIMS.take.odds).find((t) => t.r.ctrl === front.foe && t.r.id !== notAt('take'));
  const tries: [AimId, () => number | null | undefined][] = [
    ['road', () => theirs(capitalFor(g, nat, notAt('road'), front.step))], ['theatre', () => theirs(stretchFor(g, nat, 'attack', notAt('theatre'), front.step))],
    ['capital', () => (fair?.capitalOf ? fair.r.id : null)], ['take', () => (fair && !fair.capitalOf ? fair.r.id : null)],
    ['bulge', () => bulgeFor(g, nat, notAt('bulge'), front.foe)], ['hold', () => (pressed ? nextToHold(g, nat, notAt('hold'))?.id : null)],
  ];
  for (const [id, find] of tries) { const r = row(id), at = r ? find() : null; if (r && at !== null && at !== undefined) return laid(r, at, 0); }
  return null;
}

/** The aim to lay for him today, as layAim says, or null where nothing on the ladder fits. */
function nextOf(g: Game, nat: string): AimKept | null {
  // (While his country can fall next month he is on the defence, whatever fair attack the front offers, and no row sends him out.)
  const peril = inPeril(g, nat), { spot, pressed } = peril ? { spot: 'defence' as AimSpot, pressed: true } : standsAt(g, nat), L = AIMS.ladder;
  const last = kept(g), end = g.flags['aim:end'], from = last && end !== 4 ? L.indexOf(last.row) + 1 : 0;
  const row = (id: AimId): AimRow | undefined => L.find((x) => x.id === id);
  // (A place of his campaign is wanted by that campaign's own day, where it comes sooner than the aim's clock.)
  const day = (r: AimRow, at: number): number => { const w = r.id === 'goal' ? wantedBy(g, nat, at) : null; return w?.open ? Math.max(g.turn, goalEndsIn(g, nat, w.goal)) : Infinity; };
  const laid = (r: AimRow, at: number, need: number): AimKept => ({ row: r, at, need, laid: g.turn, by: Math.min(g.turn + clockOf(g, r) - 1, day(r, at)) });
  // (The same find: "not the same aim twice running". A place just named to be taken is not named to be taken again by a row of another kind either.)
  const notAt = (id: AimId): number => (last && (last.row.id === id || !NOT_TAKEN.includes(id)) ? last.at : -1);
  const make = (r: AimRow | undefined, lean: number, as: AimSpot = spot): AimKept | null => {
    const made = r && r.fits.includes(as) && !(peril && OUTWARD.includes(r.id)) ? fromRow(g, nat, r, notAt(r.id), as, lean) : null;
    return !r || !made || (last && r === last.row && made.at < 0) ? null : laid(r, made.at, made.need);
  };
  const pick = (fit: AimSpot, chore: boolean): AimKept | null => {
    for (let i = 0; i < L.length; i++) {
      const r = L[(from + i) % L.length];
      const made = r.apart || !!r.chore !== chore || !r.fits.includes(fit) ? null : fit === spot ? make(r, -1) : waiting(r);
      if (made) return made;
    }
    return null;
  };
  /** A quiet row for a country beside the enemy that has none of its own left to offer. */
  const waiting = (r: AimRow): AimKept | null => { const made = fromRow(g, nat, r, notAt(r.id), spot, -1); return !made || (last && r === last.row && made.at < 0) ? null : laid(r, made.at, made.need); };
  const beside = spot === 'attack' || spot === 'defence';
  // The capital, or a home city the enemy is near, comes before everything while the country can fall.
  let a: AimKept | null = peril ? make(row('hold'), -1) : null;
  // The war that set the last aim aside comes first: an aim on that front, where one can be named there. So does one that
  // opened while he carried the last aim out and won it: what was left of that campaign comes after it.
  const front = last && (end === 4 || end === 1) && !peril ? newFront(g, nat) : undefined;
  if (front) a = frontAim(g, nat, front, pressed, notAt, laid);
  // A force of his cut off does not wait its turn.
  a = a ?? make(row('relief'), -1);
  // The place his campaign asks for, before what the map offers: in its last months at once; where he can take it now,
  // once he has had a first aim of the map's own, and what he won has been carried on.
  const goalRow = row('goal');
  const first = (late: boolean): AimKept | null => {
    const at = goalRow && beside && !peril ? campaignFirst(g, nat, notAt('goal'), threatened(g, nat), late) : null;
    if (!goalRow || at === null) return null;
    // (Where the map offers that very place as an enemy's capital, "March on Warsaw" stays, and leads on to the next.)
    const map = pick(spot, false);
    return map?.at === at && (map.row.id === 'capital' || map.row.id === 'road') ? map : laid(goalRow, at, 0);
  };
  a = a ?? first(true);
  // The enemy it asks him to beat, in the same months: an aim on that front before one on any other.
  const beat = !a && beside && !peril ? foeWanted(g, nat) : null;
  if (beat) a = frontAim(g, nat, beat, pressed, notAt, laid);
  if (!a && last && end === 1 && THREADED.includes(last.row.id)) {
    // (A force just ashore, or at the end of a road, often has no fair attack to make that month, and reads as on
    // the defence: where he is not pressed at home, the campaign still goes on.)
    const on: AimSpot = spot === 'defence' && !pressed ? 'attack' : spot;
    for (const id of AIMS.thread) if ((a = make(row(id), last.at, on))) break;
  }
  // (The small countries' playtest of 25 December 2026: Belgium's army sat in the Congo from 1942 on, its campaigns long
  // decided, with "New research" for an aim.) A government in exile: the way home, by turns with the rest.
  if (!a && last?.row.id !== 'home') a = make(row('home'), -1);
  if (!a && last) a = first(false);
  // The campaign first, wherever no enemy is in his reach: at peace, over the sea with no shore to name, or beside an
  // enemy he has no fair attack against and who does not press him at home.
  const calm = spot === 'sea' ? !shoresFor(g, nat).length : spot !== 'attack' && !pressed;
  if (!a && calm) a = make(row('goal'), -1);
  // Then the country he could beat next, by name. (A great power beside its enemies has a stretch of ground to clear first.)
  if (!a && calm && !(spot === 'defence' && majorsOf(g).includes(nat))) a = make(row('rival'), -1);
  // Then what the map offers; the quiet rows; and the chores of every month only where nothing else is left.
  a = a ?? pick(spot, false);
  // (The playtest of whole campaigns, 26 December 2026, find 9: "Build at home" with Helsinki under siege, and in Athens
  // with German troops next door.) Pressed at home with nothing else to name, the place to hold is his capital again.
  if (!a && pressed) { const seat = toHold(g, nat)[0], r = row('hold'); if (seat && r && (seat.id === g.nations[nat].capital || !rests(g, seat.id))) a = laid(r, seat.id, 0); }
  a = a ?? make(row('goal'), -1, 'wait') ?? (pressed ? null : make(row('rival'), -1, 'wait')) ?? (beside ? pick('wait', false) : null);
  // (Brazil in April 1942, Lima taken and an American army beside it: "Build at home".) Before the chores of every month,
  // a city he has taken that an enemy stands right beside.
  if (!a && beside) { const won = cityWonInDanger(g, nat, notAt('hold')), r = row('hold'); if (won && r) a = laid(r, won.id, 0); }
  a = a ?? pick(spot, true) ?? (beside ? pick('wait', true) : null);
  return a;
}

/** nextOf, with its shores and fair targets looked up once. */
function nextNow(g: Game, nat: string): AimKept | null {
  shoresMemo = null;
  fairMemo = { g: null, nat: '', least: 0, out: [] };
  try { return nextOf(g, nat); } finally { shoresMemo = null; fairMemo = null; }
}

/**
 * (The newcomer's playtest of 26 December 2026: France's first card said that "New research" was set, was set aside for the
 * war with Germany, and that "A bigger army" was set, all in one month, because the player had sent the corps up that his list
 * told him to send.) Whether an aim with a place of its own could be laid today if the open one, which has none, were set aside
 * for a front that has just opened. If not, the front has nothing better to offer yet, and the open aim stands.
 */
function placeToName(g: Game, nat: string): boolean {
  const open = g.flags['aim:open'], end = g.flags['aim:end'];
  delete g.flags['aim:open']; g.flags['aim:end'] = 4;
  try { return (nextNow(g, nat)?.at ?? -1) >= 0; } finally {
    g.flags['aim:open'] = open;
    if (end === undefined) delete g.flags['aim:end']; else g.flags['aim:end'] = end;
  }
}

/**
 * Lays an aim if the player has none open: the first row of the ladder, tried from the one after the last aim laid and
 * going round, that fits his position today, can be done, is not already true and is not the last aim over again (a
 * row that counts is never laid twice running; one that names a place names another). Returns its title, or null
 * where one stands already or none fits: then the next call tries again. A country beside the enemy that has no row
 * of its own left to offer takes one from the quiet rows, as a country waiting on the war does.
 *
 * (The playtest of 24 December 2026, second look, finding 8: a thread.) Where the aim before was a stretch to clear,
 * a road to a capital or a foothold, and it was WON, the next aim carries the campaign on before the ladder takes its
 * turn: the rows of `thread` are tried in their order, each where it fits his position today, a stretch to clear only
 * on the ground just fought for, a capital of that ground before any other (and a power with no fair attack to make
 * that month, but not pressed at home, is still on the attack for them). One not taken up leaves the turn to the
 * ladder. After an aim set aside for the war the ladder is tried from its head, as for a first aim. An aim laid at
 * peace is marked ('aim:peace'), so that the outbreak of war can set it aside; one on a neighbour while a war far off goes on as 2.
 *
 * (Third round, find 8: "A bigger army is the most common aim in six of eight wars", and the aim "doesn't follow the
 * campaign".) So the order of the asking is now: the front that has just opened with a great power; a force of his cut
 * off; the place his own campaign asks for, or the front of the enemy it asks him to beat, in that campaign's last
 * months; the thread; that place again, where he can take it now or where no enemy is in his reach; the rows the map and
 * his position offer; and the two chores, more divisions and one more building, only where none of these has anything.
 */
export function layAim(g: Game, nat: string): string | null {
  const me = g.nations[nat];
  if (!nextAimOn(g) || g.flags['aim:open'] === 1 || !me || !me.alive) return null;
  const a = nextNow(g, nat);
  if (!a) return null;
  for (const k of ['aim:at', 'aim:need', 'aim:end', 'aim:peace']) delete g.flags[k];
  // (The great fronts as they stand on the day: only one that opens later sets this aim aside.)
  for (const k of Object.keys(g.flags)) if (k.startsWith('aim:vs:') && !atWar(g, nat, k.slice(7))) delete g.flags[k];
  for (const f of greatFronts(g, nat)) g.flags[`aim:vs:${f.foe}`] = 1;
  if (!me.atWar.some((id) => g.nations[id]?.alive)) g.flags['aim:peace'] = 1;
  // (2: at war with others, and the country named is one he is at peace with, rivalFor. The war that is on sets nothing aside.)
  else if (a.row.id === 'rival' && !atWar(g, nat, g.regions[a.at].ctrl)) g.flags['aim:peace'] = 2;
  g.flags['aim:row'] = a.row.n;
  if (a.at >= 0) g.flags['aim:at'] = a.at;
  if (a.need > 0) g.flags['aim:need'] = a.need;
  g.flags['aim:laid'] = a.laid;
  g.flags['aim:by'] = a.by;
  g.flags['aim:open'] = 1;
  const w = wordsOf(g, nat, a);
  tell(g, nat, 'is set', w.title, a.at);
  return w.title;
}

/** The player's aim as a screen shows it. */
export interface AimView {
  /** 'open': it stands. 'won' and 'left': the last one ended so and the next is not laid yet. 'none': there is none to show. */
  state: 'open' | 'won' | 'left' | 'none';
  id: AimId | '';
  title: string;
  text: string;
  /** The one thing it asks for, as a line with a tick; whether it holds today; and how it stands, in figures. */
  label: string;
  done: boolean;
  line: string;
  /** The province it names, or -1. */
  place: number;
  laid: number;
  by: number;
  /** Months left, this one counted: 1 in its last month. */
  left: number;
  /** Aims won so far in this war. */
  won: number;
  /** What tells one aim from another: the quiet-months run stops when it changes. */
  key: string;
  /** The title for a list's narrow row where the row of the ladder has a shorter one ("To Copenhagen"), else the title. */
  short: string;
}

const NONE: AimView = { state: 'none', id: '', title: '', text: '', label: '', done: false, line: '', place: -1, laid: 0, by: 0, left: 0, won: 0, key: '', short: '' };

/** The aim as it stands today, for the objectives page, the briefing and the chief's list. Reads only. */
export function aimView(g: Game, nat: string): AimView {
  const a = nextAimOn(g) ? kept(g) : null;
  if (!a || !g.nations[nat]) return NONE;
  const open = g.flags['aim:open'] === 1, end = g.flags['aim:end'];
  if (!open && end !== 1 && end !== 2) return { ...NONE, won: g.flags['aim:won'] ?? 0 };
  const w = wordsOf(g, nat, a), id = a.row.id;
  const r = a.at >= 0 ? g.regions[a.at] : undefined;
  const done = open ? standing(g, nat, a) === 'done' : end === 1;
  const n = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
  const have = haveOf(g, nat, id), more = Math.max(0, a.need - have);
  let label = w.title, line = '', place = a.at;
  // (The rows of a campaign, the playtest of 24 December 2026, second look: each says how far it has come and names
  // the province to take next, which is also the place the screen goes to.)
  if (r && id === 'theatre') {
    const name = stretchName(g, r), s = done || name === null ? undefined : stretches(g, nat, name).get(name);
    const next = s && s.step >= 0 ? g.regions[s.step] : undefined;
    label = `No enemy province left in ${stretchSaid(g, r)}`;
    line = !s || !next ? 'No enemy holds a province there.'
      : s.left === 1 ? `One province there is still in enemy hands: ${townName(next)}.`
      : `${s.left} provinces there are still in enemy hands. ${s.tier < 2 ? `The nearest to take is ${townName(next)}` : `None of them lies beside your front today: one is ${townName(next)}`}.`;
    if (next) place = next.id;
  } else if (r && id === 'road') {
    const way = done ? null : roadTo(g, nat, r), holder = theName(g.nations[r.ctrl]);
    label = `${townName(r)} in your hands or an ally's`;
    line = done ? `Held by ${holder}.`
      : !way ? `In the hands of ${holder}. No road leads there from your front today.`
      : way.marches === 1 ? `In the hands of ${holder}, and beside your front: it is the next to take.`
      : `In the hands of ${holder}, ${way.marches} marches from your front. Next on the road: ${townName(way.next)}.`;
    if (way) place = way.next.id;
  } else if (r && id === 'landing') {
    const holder = theName(g.nations[r.ctrl]);
    label = `${shoreSaid(r)} in your hands or an ally's`;
    if (done) line = `Held by ${holder}.`;
    else {
      const s = seenAt(g, nat, r);
      const what = [s.corps ? `${s.corps} corps` : '', s.forts ? (s.forts === 1 ? 'a fort' : `${s.forts} forts`) : ''].filter(Boolean).join(' and ');
      line = `In the hands of ${holder}. When this aim was set, a landing here had the best outlook of the shores your ships could reach. ${!s.known ? 'Today you cannot see what stands there' : what ? `Today you can see ${what} there` : 'Today you can see no army there'}. Your ships carry ${g.nations[nat].sealift} corps a month.`;
    }
  } else if (r && id === 'goal') {
    const w = wantedBy(g, nat, r.id);
    label = w?.own ? `${townName(r)} under your flag` : `${townName(r)} in your hands or an ally's`;
    line = done ? (r.ctrl === nat ? 'Under your flag.' : `Held by ${theName(g.nations[r.ctrl])}.`) : betweenWords(g, nat, r, w);
  } else if (r && id === 'rival') {
    const foe = countryAt(g, r.id), theirs = foe?.alive ? Math.round(fieldDivisions(g, foe.id)) : 0, war = !!foe && atWar(g, nat, foe.id), lack = done || war ? null : lacking(g, nat);
    label = `${townName(r)} in your hands or an ally's`;
    line = done ? `Held by ${theName(g.nations[r.ctrl])}.` : betweenWords(g, nat, r, null, AIMS.rival.marches);
    if (!done && foe && war) {
      line += ` It has ${theirs} ${theirs === 1 ? 'division' : 'divisions'} to your ${Math.round(fieldDivisions(g, nat))}.`;
      if (!wayTo(g, nat, r, seasInReach(g, nat), AIMS.rival.marches)) line += ' No road or ship of yours reaches it from where you stand: MOVE THE ARMY names the harbours to gather in.';
    }
    if (lack && foe) line += ` It holds ${homeland(g, foe.id)} ${homeland(g, foe.id) === 1 ? 'province' : 'provinces'}, and your ${GOAL_NAME[lack.key]} lacks ${lack.more}.`;
    if (!done && foe && !war) line += ' DIPLOMACY says what it would cost before you choose.';
  } else if (r && id === 'home') {
    const holder = theName(g.nations[r.ctrl]), near = done ? null : groundNear(g, nat, r);
    label = `${townName(r)} in your hands or an ally's`;
    line = done ? `Held by ${holder}.` : `In the hands of ${holder}.`;
    if (!done && !near) line += " No harbour near it is on your side: an ally who holds one could open the way (DIPLOMACY).";
    if (near) {
      const own = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.leave === undefined), there = own.filter((c) => c.reg === near.at.id).length;
      line += near.marches ? ` Your side stands ${near.marches === 1 ? 'beside it' : `${near.marches} marches from it`}, ${inOrAt(near.at)}.` : ` No road leads there from your side's ground yet. The harbour nearest to it is ${townName(near.at)}, and a landing of your side's can open the way.`;
      line += !own.length ? ' You have no corps in the field: raise one first (BUILD), so that it can go home with the others.'
        : there ? ` ${there === 1 ? 'A corps of yours is' : `${there} corps of yours are`} there already.`
        : ` None of your ${own.length === 1 ? 'troops are' : `${own.length} corps is`} there yet: bring some by road${g.nations[nat].sealift > 0 ? ', by rail or BY SEA.' : ` or by rail. You have no ships to bring them by sea. ${nat === g.human ? shipsWayWords(g, nat) : ''}`.trimEnd()}`;
      place = near.at.id;
    }
  } else if (r && id === 'relief') {
    const cut = unfedAt(g, nat, r.id), left = cut.map((c) => storesMonths(g, c) ?? 0).filter((x) => x > 0), first = left.length ? Math.min(...left) : 0;
    label = `Your troops ${inOrAt(r)} are supplied again`;
    line = done ? 'They are supplied again.'
      : `${cut.length === 1 ? 'A corps of yours is' : `${cut.length} corps of yours are`} cut off there${first ? `, with stores for ${first === 1 ? 'this month' : `${first} months`}` : ''}. ${besieged(g, r) && allied(g, nat, r.ctrl) ? 'Beat the army round the town, or open a road to it.' : 'Open a road to it, or bring a fleet or an engineer corps to its harbour, and the ships can come in.'}`;
  } else if (r && id === 'bulge') {
    const x = roundOf(g, nat, r);
    label = `${townName(r)} in your hands or an ally's`;
    line = done ? `Held by ${theName(g.nations[r.ctrl])}.` : `In the hands of ${theName(g.nations[r.ctrl])}. Your side holds ${x.ours} of the ${r.nb.length} provinces round it: taken, it leaves you a shorter line to hold.`;
  } else if (r && id === 'friend') {
    const n = countryAt(g, r.id), me = g.nations[nat];
    label = `You and ${n ? theName(n) : 'your neighbour'} in one league`;
    line = done ? 'You stand together.' : me.league ? 'It says yes today: open DIPLOMACY and invite it.' : `It says yes today: open DIPLOMACY and look under YOUR COUNTRY'S PATH. A league's members go to war for one another.`;
  } else if (r && id === 'retake') { label = `${r.name} under your flag`; line = done ? 'Under your flag.' : `In the hands of ${theName(g.nations[r.ctrl])}: it must be under your own flag.`; }
  else if (r && id === 'hold') {
    const left = Math.max(1, a.by - g.turn + 1);
    label = `${townName(r)} still under your flag when ${date(a.by)} ends`;
    line = done ? 'Held.' : `Under your flag today: ${left === 1 ? 'this month' : `${left} months`} to hold it.`;
  } else if (r) { label = `${townName(r)} in your hands or an ally's`; line = done ? `Held by ${theName(g.nations[r.ctrl])}.` : `In the hands of ${theName(g.nations[r.ctrl])}.`; }
  else if (id === 'foothold') { label = `${a.need} provinces under your flag`; line = done ? `${n(have)} today.` : `${n(have)} today: ${n(more)} more to take. Your ships carry ${g.nations[nat].sealift} corps a month.`; }
  else if (id === 'research') {
    const idle = open && !done ? idleTeams(g, nat) : 0;
    label = `${a.need} research project${a.need === 1 ? '' : 's'} finished`;
    line = done ? `${n(have)} finished.` : `${n(have)} finished so far.${idle > 0 ? ` ${idle === 1 ? 'A research team of yours stands' : `${idle} of your research teams stand`} idle: open RESEARCH and give ${idle === 1 ? 'it' : 'them'} work.` : ''}`;
  } else if (id === 'build') {
    const site = open && !done ? buildingWorth(g, nat, clockOf(g, a.row)) : null;
    label = `${a.need} building${a.need === 1 ? '' : 's'} standing in your towns`;
    line = done ? `${n(have)} standing today.` : `${n(have)} standing today: ${n(more)} more to finish.${site ? (site.back < Infinity ? ` The best to order is the ${site.label.toLowerCase()} at ${site.town}: ${price(site.cost)}, and it earns that back in ${backSpan(site.back)}. Open ${townsDoor()}.` : ` The cheapest to order is the ${site.label.toLowerCase()} at ${site.town}, for ${price(site.cost)}: open ${townsDoor()}.`) : ''}`;
  } else if (id === 'army') {
    label = `${a.need} ${a.need === 1 ? 'division' : 'divisions'} under arms`;
    const cost = open && !done ? corpsCost(g, nat, 'inf') : 0;
    // (What is on its way already, by his own order or by history's mobilisation, is said apart: what is left is his to raise.)
    const coming = open && !done ? Math.min(more, Math.floor(onOrder(g, nat, 'corps', a.by) + scheduledDivisions(g, nat, a.by) + 1e-9)) : 0;
    const arsenal = `${cost > 0 ? ` An infantry corps costs ${price(cost)}, and your treasury holds ${inHand(g.nations[nat].pp)}:` : ''} ${cost > 0 ? 'open' : 'Open'} ${orderDoor()}.`;
    line = done ? `${n(have)} today, forts not counted.`
      : coming <= 0 ? `${n(have)} today, forts not counted: ${n(more)} more to raise.${arsenal}`
      : coming >= more ? `${n(have)} today, forts not counted: ${n(more)} more to come, all on ${more === 1 ? 'its' : 'their'} way already.`
      : `${n(have)} today, forts not counted: ${n(more)} more to come, ${n(coming)} of them on ${coming === 1 ? 'its' : 'their'} way already and ${n(more - coming)} still to raise.${arsenal}`;
  } else if (id === 'lift') {
    const coming = open && !done ? liftView(g, nat).building.filter((eta) => eta <= a.by).length : 0;
    label = `Ships for ${a.need} corps a month`;
    line = done ? `They carry ${have} a month.` : `They carry ${have} a month today${coming ? `, and ships for ${coming} more are on the stocks` : ''}.${coming >= more ? '' : ` Troopships are ordered in ${orderDoor()}.`}`;
  } else if (id === 'trade') {
    const partner = open && !done ? partnerToday(g, nat) : undefined;
    label = `${a.need} trade agreement${a.need === 1 ? '' : 's'} signed`;
    line = done ? `${n(have)} signed.` : `${n(have)} signed so far.${partner ? ` ${theName(partner, true)} would sign one today: open TRADE AGREEMENTS.` : ''}`;
  }
  return {
    state: open ? 'open' : end === 1 ? 'won' : 'left', id, title: w.title, text: w.text, label, done, line, place, laid: a.laid, by: a.by,
    left: Math.max(0, a.by - g.turn + 1), won: g.flags['aim:won'] ?? 0, key: open ? `${a.row.n}:${a.at}:${a.need}:${a.laid}` : '', short: w.short,
  };
}
