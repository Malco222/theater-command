// What an attack leaves empty behind it (release 2; the campaign playtest's find of 24 December 2026).
//
// The attack card said whether an attack would WIN, never what winning would leave. Germany, April 1940: four corps
// stood in Antwerp, taken that month, with seven Allied corps beside them in Brussels. The card for Flanders read
// "about 90%". The attack won, every corps that fought followed up into Flanders, Antwerp stood empty, the French
// walked into it the same month, and the British took Flanders back from an army with no road behind it: 157,879 men
// cut off, 145,218 of them lost. The province card knew a pocket once it had closed (siege.ts pocketView); nothing
// told him before the order.
//
// So, for an attack as it stands on the card, this says three things, and changes nothing:
//   followers  which of the attackers would move into the ground won, as game.ts moveIn takes them;
//   leftEmpty  which provinces that would leave with nobody of his side in the field, while enemy corps he can see
//              stand beside them (or while his army there is all that keeps a siege), and whether losing them would
//              leave the troops in the ground won, or another army of his, with no road back to their country;
//              and, so that the warning does not go quiet the moment one corps is left where five stand against it
//              (in the replay Antwerp fell with one, with two and with three of the four left in it), a province
//              the attack takes the greater part of the army from, where what stays is outweighed by what stands
//              beside it;
//   guardFor   the fewest of those corps, the lightest that will do, that would have to stay for each such province
//              not to be outweighed by what stands beside it.
// It reads the map and writes nothing: no rule of battle asks it, no computer country reads it, and an attack is
// fought exactly as before. Only an enemy the viewer can see is counted (his sightOf, and the reports on his map,
// true or false, as his map shows them): the card never tells him of an army the fog hides.
//
// Only the bridge's cards and the red row's order of alarms (alarms.ts, which only the bridge imports) read this
// file, so nothing waits on it when the rules load.
import { fleetKnown } from './carriers';
import { YIELD_ODDS, allied, atWar, corpsBase, fights, gunsRule, moveCost } from './game';
import { GOAL_KEYS, GOAL_NAME, goalOf, goalState } from './goals';
import { sightOf } from './intel';
import { fits, islandOf } from './islands';
import { armyOf } from './joint';
import { lookAt } from './look';
import { NAVY, airOver, atSea, canPass, fleetPower, inPassage, seaSide, surfaceShips } from './navy';
import { fieldYield, lanesTo } from './resources';
import { blocked } from './rivers';
import { fieldCtrl } from './siege';
import { ghostAt } from './spyreport';
import { KIND, STACK, type Corps, type Game, type Region } from './types';

/**
 * The attackers that would move into the ground if the attack won: game.ts moveIn's own order and its own bars, read
 * from the map as it stands and moving nobody. The fighting corps go first, the fastest of them first; five at most
 * go in; after the first, one that has not the moves left for the road stays; guns and engineers follow only onto
 * ground a fighting corps of their side stands on; nothing crosses where its way is barred. The rest stay where they
 * attacked from. (An attack over land. A landing puts its whole force ashore, and its card is another.)
 */
export function followers(g: Game, attackers: Corps[], target: Region): Corps[] {
  if (!attackers.length) return [];
  const lead = gunsRule(g);
  const order = attackers.map((c, i) => ({ c, i })).sort((x, y) => (lead ? Number(fights(y.c)) - Number(fights(x.c)) : 0) || KIND[x.c.kind].move - KIND[y.c.kind].move || corpsBase(g, y.c) - corpsBase(g, x.c));
  const isle = islandOf(g, target) !== null;
  const side = armyOf(attackers[0]);
  // (Guns may follow onto ground a fighting corps of theirs holds: one already there, as after a storm from the lines, or one that has just gone in.)
  let held = target.units.some((u) => !u.dead && fights(u) && allied(g, u.nat, side));
  const out: Corps[] = [];
  let moved = 0;
  for (const { c } of order) {
    if (c.reg === target.id) continue;
    if (lead && !fights(c) && !held) continue;
    // (An island's room is islands.ts `fits`'s to say, those who went in before this one counted as there already.)
    if (moved >= STACK || (isle && !fits(g, target, c.nat, [c], { with: out })) || (moved > 0 && c.ap < moveCost(g, c, target)) || blocked(g, c, target)) continue;
    out.push(c);
    moved++;
    if (fights(c)) held = true;
  }
  return out;
}

/** A province an attack would leave with nobody of his side in the field. */
export interface LeftEmpty {
  /** The province. */
  region: number;
  /** His corps that would leave it for the ground won. */
  movers: Corps[];
  /** His corps that stay in the field there: none where the attack empties it; some where it only thins it below what stands beside it. */
  stay: Corps[];
  /** His army there only stands round a town it has not taken: with nobody left the siege is raised, and the ground is the town's holder's again at once. */
  siege: boolean;
  /** Of a siege: what those shut in the town weigh, in divisions counted as rested: somebody stays, and is outweighed by them (nothing where they do not weigh the most). */
  inside?: number;
  /** Corps of his side are inside its town: the town is held, the country round it is not. */
  garrison: boolean;
  /** Enemy corps that can march, standing beside it where he can see them, with those his map only reports; and of them, how many are only reported. */
  foes: number;
  reported: number;
  /** Their weight, in divisions at their strength (a reported corps at the strength reported). */
  weight: number;
  /** Where they stand, the heaviest first. */
  from: number[];
  /** Enemy ground beside it that he cannot see at all: the count is the least there can be. */
  atLeast: boolean;
  /** With this province lost, and no other, the troops in the ground won would have no road back to their country, where they have one today. */
  cut: boolean;
  /** With this province lost, and no other, another army of his own would have no road back where it has one today: where the most of his corps stand so, and how many (null where none). */
  strands: { region: number; corps: number } | null;
  /**
   * (The small countries' playtest of 25 December 2026.) Nobody stands beside it but the army under attack, and that army,
   * beaten, can fall back onto ground beside this place, a town that counts: where, and `foes`, `from` and `weight` are its own.
   */
  beaten?: number[];
}

/** Everything leftEmpty found: the provinces, the worst first, and whether losing all of them together would close the road where no one of them does. */
export interface LeftEmptyAll { places: LeftEmpty[]; cutTogether: boolean }

/** What corps weigh where they stand: divisions at their strength, as seat.ts weighs an open road; guns and engineers, which hold no ground alone under the guns' rule, weigh nothing. */
const holdWeight = (g: Game, cs: Corps[]): number => cs.reduce((sum, c) => sum + (gunsRule(g) && !fights(c) ? 0 : c.divs * c.str), 0);

/**
 * What the enemy corps shut in a town weigh against those who keep the ring round it, in divisions. (The newcomer's night of
 * 26 December 2026: two tank corps stood round Helsinki, whose stores had two months to last. TAKE 1 OPEN PROVINCE left the
 * lighter one to keep the siege, one division, and the three inside drove it off: in 8 of 8 replays, in 2 of 8 with the
 * heavier one there, in none with both.) They count as if rested: in the town they soon are.
 */
export const insideOf = (g: Game, nat: string, r: Region): number => (r.garr ?? []).reduce((n, u) => n + (u.dead || !fights(u) || !atWar(g, u.nat, nat) ? 0 : u.divs), 0);

/** What is left to walk into an empty town of an army just beaten, as a share of what it was: a staff's rule of thumb. */
const BEATEN_LEFT = 0.5;

/** A province his army is fed from by right, as the supply rules have it: a capital, a great industrial province or a depot on its owner's own ground, held by his side. */
const home = (g: Game, nat: string, r: Region): boolean => r.ctrl === r.owner && allied(g, nat, r.ctrl) && (r.cap || r.fac >= 3 || !!g.flags[`depot:${r.id}`]);

/**
 * The provinces a road runs from to his country over ground his side holds in the field (1 each), the provinces in
 * `lost` counted as the enemy's and `won` as his: one walk outward from every province his army is fed from by
 * right. A country fed by sea (its nation's `seaSupply`) is at home in any port its side holds too. `side` is whose
 * the field is, province by province, asked once (1 his side's, 0 not). This is the staff's reading of the map, not
 * the supply rule itself, which also counts sea lanes and how far a line can run: it says "no road back", and that
 * is what it has looked at.
 */
function roads(g: Game, nat: string, side: Uint8Array, won: number, lost: ReadonlySet<number>): Uint8Array {
  // (Speed: the list of good attacks asks of one attack with several forces, and its road back is the same for all of them.)
  const L = lookAt(g), now = (): Uint8Array => roadsNow(g, nat, side, won, lost);
  return L ? L.once(`left:roads:${nat}:${won}:${[...lost].sort((a, b) => a - b).join(',')}`, now) : now();
}
function roadsNow(g: Game, nat: string, side: Uint8Array, won: number, lost: ReadonlySet<number>): Uint8Array {
  const bySea = !!g.nations[nat]?.seaSupply;
  const out = new Uint8Array(g.regions.length);
  const walk: number[] = [];
  // (The ground won is no home, though a capital or a harbour stand on it: it was the enemy's this morning.)
  for (const r of g.regions) if (r.id !== won && !lost.has(r.id) && side[r.id] && (home(g, nat, r) || (bySea && r.port))) { out[r.id] = 1; walk.push(r.id); }
  for (let i = 0; i < walk.length; i++) {
    for (const j of g.regions[walk[i]].nb) {
      if (out[j] || lost.has(j) || (j !== won && !side[j])) continue;
      out[j] = 1;
      walk.push(j);
    }
  }
  return out;
}

/** Whose the field is, province by province: 1 where his side holds it, 0 elsewhere. Handed out shared: nobody writes into it. */
function fieldOf(g: Game, nat: string): Uint8Array {
  const now = (): Uint8Array => Uint8Array.from(g.regions, (r) => (allied(g, nat, fieldCtrl(g, r)) ? 1 : 0)), L = lookAt(g);
  return L ? L.once(`left:field:${nat}`, now) : now();
}

/**
 * The provinces an attack by `going` on `target` would leave empty of his side in the field with an enemy he can see
 * beside them, the worst first: those whose loss alone closes the road behind the attack, then the heaviest enemy.
 * Empty where the attack empties nothing, where nobody he can see stands beside what it empties, and outside the
 * grand campaign, whose cards are as they were. The target itself is the attack's own business and is never counted
 * as a place the enemy stands "beside".
 *
 * `beaten` (the attack card asks so) names one thing more. (Yugoslavia, October 1942: the attack on Vojvodina, 68%, took
 * both corps out of Zagreb. It won, and the two Italian corps just beaten there fell back beside Zagreb and walked into
 * it the same month; four corps in Slovenia were cut off.) A town that counts, left with nobody and with no other enemy
 * beside it, where the army under attack can fall back onto ground that borders it.
 */
export function leftEmpty(g: Game, nat: string, going: Corps[], target: Region, seen: Uint8Array = sightOf(g, nat), beaten = false): LeftEmptyAll {
  const none: LeftEmptyAll = { places: [], cutTogether: false };
  if (g.flags.open !== 1 || !going.length) return none;
  const gone = new Set(followers(g, going, target));
  if (!gone.size) return none;
  const ours = (u: Corps): boolean => !u.dead && allied(g, u.nat, nat);
  const threat = (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u));
  const places: LeftEmpty[] = [];
  for (const id of new Set([...gone].map((c) => c.reg))) {
    const r = g.regions[id];
    const stay = r.units.filter((u) => ours(u) && !gone.has(u));
    const movers = [...gone].filter((c) => c.reg === id);
    // (A province the attack takes the lesser part from is as it was: the warning is for what THIS attack does.)
    if (stay.length && holdWeight(g, movers) < holdWeight(g, stay)) continue;
    // (Ground his side does not hold and does not besiege is nobody's to lose: an army passing through.)
    const siege = !allied(g, nat, r.ctrl);
    if (siege && !atWar(g, nat, r.ctrl)) continue;
    let foes = 0, reported = 0, weight = 0, atLeast = false;
    const by = new Map<number, number>();
    const count = (j: number): void => {
      const x = g.regions[j];
      if (!seen[j]) { if (atWar(g, nat, fieldCtrl(g, x))) atLeast = true; return; }
      let here = 0, n = 0;
      for (const u of x.units) if (threat(u)) { n++; here += u.divs * u.str; }
      // (What his map reports there and nobody has confirmed stands on his card as on his map: a false report is not given away by being left out.)
      const ghosts = ghostAt(g, j, nat);
      const told = ghosts ? ghosts.list.filter((s) => atWar(g, s.nat, nat)) : [];
      for (const s of told) { n += s.corps; reported += s.corps; here += s.divs; }
      if (!n) return;
      foes += n; weight += here; by.set(j, here);
    };
    for (const j of r.nb) if (j !== target.id) count(j);
    // (Nobody else beside it: the army under attack itself, where it can come round.)
    let round: number[] | undefined;
    if (beaten && !foes && !siege && !stay.length && seen[target.id] && (r.vp > 0 || r.cap || r.fac > 0)) {
      const back = target.nb.filter((j) => r.nb.includes(j) && target.units.some((u) => threat(u) && allied(g, u.nat, fieldCtrl(g, g.regions[j]))) && !g.regions[j].units.some(ours));
      if (back.length) { count(target.id); if (foes) { round = back; weight *= BEATEN_LEFT; atLeast = false; } }
    }
    // (The newcomer's playtest of 26 December 2026: Romania, November 1941, five corps round Budapest with a month's stores left
    // inside. ATTACKS WORTH MAKING sent four of them on to Transdanubia, "one stays behind". No other enemy stood beside
    // the lines, so nothing was said of the five divisions in the town: they broke out, and ten divisions were cut off.)
    const inner = siege && stay.length ? insideOf(g, nat, r) : 0;
    if (!foes && (!siege || (stay.length && !inner))) continue;
    // (Somebody stays: a warning only where the enemy beside them, or shut in by them, outweighs them, at the odds guardFor asks of a guard.)
    if (stay.length && holdWeight(g, stay) * YIELD_ODDS >= Math.max(weight, inner)) continue;
    places.push({
      region: id, movers, stay, siege, garrison: (r.garr ?? []).some(ours), foes, reported, weight,
      from: [...by.keys()].sort((a, b) => by.get(b)! - by.get(a)! || a - b), atLeast, cut: false, strands: null, ...(round ? { beaten: round } : {}), ...(inner > weight ? { inside: inner } : {}),
    });
  }
  if (!places.length) return none;
  // The road back, asked only now that there is something to warn of: for the troops in the ground won, where they
  // have a road today, and for every other army of his own that has one today.
  let cutTogether = false;
  const side = fieldOf(g, nat);
  const today = roads(g, nat, side, -1, new Set());
  const hadRoad = [...gone].some((c) => today[c.reg] === 1);
  // (His own corps that stay where they are, province by province: the armies a lost province could leave behind the enemy.)
  const armies = new Map<number, number>();
  for (const c of g.corps) if (!c.dead && c.nat === nat && !gone.has(c) && today[c.reg] === 1 && c.reg !== target.id) armies.set(c.reg, (armies.get(c.reg) ?? 0) + 1);
  for (const p of places) {
    const then = roads(g, nat, side, target.id, new Set([p.region]));
    p.cut = hadRoad && !then[target.id];
    for (const [id, n] of armies) if (id !== p.region && !then[id] && (!p.strands || n > p.strands.corps)) p.strands = { region: id, corps: n };
  }
  if (hadRoad && places.length > 1 && !places.some((p) => p.cut)) cutTogether = !roads(g, nat, side, target.id, new Set(places.map((p) => p.region)))[target.id];
  const bad = (p: LeftEmpty): number => Number(p.cut || !!p.strands);
  places.sort((a, b) => bad(b) - bad(a) || Number(!b.stay.length) - Number(!a.stay.length) || Number(b.siege && !b.foes) - Number(a.siege && !a.foes) || b.weight - a.weight || a.region - b.region);
  return { places, cutTogether };
}

/**
 * (The campaign playtest of 24 December 2026, find 3.) Of these provinces of his side's, those whose loss, each alone,
 * would leave an army of his own with no road back to his country where it has one today: the province, and where the
 * most of his corps would stand so, and how many. The same walk as the attack card's own warning above.
 */
export function roadsClosedBy(g: Game, nat: string, ids: Iterable<number>): Map<number, { region: number; corps: number }> {
  const out = new Map<number, { region: number; corps: number }>();
  const side = fieldOf(g, nat);
  const today = roads(g, nat, side, -1, new Set());
  const armies = new Map<number, number>();
  for (const c of g.corps) if (!c.dead && c.nat === nat && c.kind !== 'fort' && today[c.reg] === 1) armies.set(c.reg, (armies.get(c.reg) ?? 0) + 1);
  for (const id of new Set(ids)) {
    if (!side[id]) continue;
    const then = roads(g, nat, side, -1, new Set([id]));
    for (const [at, n] of armies) if (at !== id && !then[at] && n > (out.get(id)?.corps ?? 0)) out.set(id, { region: at, corps: n });
  }
  return out;
}

/** What would have to stay behind: for each province, the corps (none where nothing he sends from it would do), and why none. */
export interface GuardPlan {
  /** The corps that stay, province by province, in leftEmpty's order. `short`: everything he has there together is outweighed, and nobody is named. */
  posts: { region: number; stay: Corps[]; short: boolean }[];
  /** The attack without them, or empty where no guard is to be had, or where none of the corps left could take the ground. */
  go: Corps[];
}

/**
 * The guard an attack could leave: for each province it would empty, the fewest of the corps leaving it, and of
 * those the lightest, that the enemy standing beside it does not outweigh at the odds that carry a position (1.2 to
 * 1, game.ts YIELD_ODDS, weighed as seat.ts weighs an open road: divisions at their strength, the ground and its
 * works left out of it, so "not outweighed" is a staff's rule of thumb and no promise). A siege is kept by as many as
 * those inside the town do not outweigh, or by everyone he has there where they do. The corps he picked up first (`lead`) is not the one left while any guard without it
 * will do; where none will, it may stay (the card names who stays; and who stands first in a whole army taken up at
 * once is the list's order, no choice of his). Taking corps out of an
 * attack lets others go in and follow up in their place (`without` gives the attack that goes in with some held
 * back: the card's own front), so the answer is asked again of the smaller attack until it settles; where it does
 * not, or nobody is left who could take the ground, `go` is empty and there is no guard to offer.
 */
export function guardFor(g: Game, nat: string, going: Corps[], target: Region, lead: number | undefined, without: (stay: ReadonlySet<Corps>) => Corps[] = (stay) => going.filter((c) => !stay.has(c)), seen: Uint8Array = sightOf(g, nat), beaten = false): GuardPlan | null {
  const first = leftEmpty(g, nat, going, target, seen, beaten);
  if (!first.places.length) return null;
  const weigh = (cs: Corps[]): number => holdWeight(g, cs);
  const pick = (p: LeftEmpty): { stay: Corps[]; short: boolean } => {
    const there = weigh(p.stay);
    const need = p.siege ? Math.max(p.weight, insideOf(g, nat, g.regions[p.region])) : p.weight;
    // The fewest first, then the lightest: at most five corps leave a province for the ground won, so every choice of them is looked at.
    // (Guns alone keep nothing, so a siege is kept by a corps that fights.)
    const least = (can: Corps[]): Corps[] | null => {
      let best: Corps[] | null = null, bestW = 0;
      for (let mask = 1; mask < 1 << can.length; mask++) {
        const set = can.filter((_, i) => mask & (1 << i)), w = weigh(set);
        if (w <= 0 || (there + w) * YIELD_ODDS < need) continue;
        if (!best || set.length < best.length || (set.length === best.length && w < bestW)) { best = set; bestW = w; }
      }
      return best;
    };
    const best = least(p.movers.filter((c) => c.id !== lead)) ?? least(p.movers);
    if (best) return { stay: best, short: false };
    const short = (there + weigh(p.movers)) * YIELD_ODDS < p.weight;
    return need > p.weight && !short && weigh(p.movers) > 0 ? { stay: p.movers, short } : { stay: [], short };
  };
  const posts = first.places.map((p) => ({ region: p.region, ...pick(p) }));
  const stay = new Set(posts.flatMap((p) => p.stay));
  if (!stay.size) return { posts, go: [] };
  // Asked again of the smaller attack: a corps that waited behind the first five may now be the one that leaves its province bare.
  for (let round = 0; round < 3; round++) {
    const go = without(stay);
    if (!go.some(fights)) break;
    // (A province with no guard to be had is emptied by the smaller attack as by the whole one: it is on the card already.)
    const again = leftEmpty(g, nat, go, target, seen, beaten).places.filter((p) => !posts.some((q) => q.region === p.region && !q.stay.length));
    if (!again.length) return { posts, go };
    for (const p of again) {
      const add = pick(p).stay;
      if (!add.length) return { posts, go: [] };
      for (const c of add) stay.add(c);
      const q = posts.find((x) => x.region === p.region);
      if (q) q.stay = [...q.stay, ...add]; else posts.push({ region: p.region, stay: add, short: false });
    }
  }
  return { posts, go: [] };
}

// ---- A sailing, a landing, a march of months ------------------------------------------------------------------------
//
// (Release 2; the Pacific playtest of 24 December 2026, its finds A53, J19 and J32.) "Nothing warns when the last real
// unit leaves an island: Guam fell four months after I took its infantry for Marcus Island. Guam kept a guard post of
// 750 men." The attack card's warning above asks who stands beside the emptied province by land, and nobody ever stands
// beside an island. So for corps that go away over the water, or on a march of months, a second reading: what stays,
// what the place is to him, and who could come for it, by land or over the sea. It is said only where all three hold.
// It reads the map and writes nothing, and only what his own side can see: enemy troops in a harbour nobody watches are
// "you cannot see what stands there", and an enemy fleet nobody has found is not there.

/** The most a unit can have, in divisions at their strength, and still be only a post: a fifth of a division, 3,000 men. Every post the game itself leaves on an atoll or a colonial harbour is under it. */
export const POST_MOST = 0.2;
/** Whether a corps left alone somewhere could be asked to hold it: troops that fight, or a fortress crew, and more of them than a post. (Guns and engineers hold no ground alone.) */
export const realUnit = (c: Corps): boolean => !c.dead && (fights(c) || c.kind === 'fort') && c.divs * c.str > POST_MOST + 1e-6;

/** Who could come for a place, as his side can see. */
export type Comer =
  /** Enemy corps in the field beside it by land. */
  | { how: 'land'; nat: string; at: number; corps: number }
  /** An enemy harbour within a landing's range: the seas between, and the enemy corps he can see on it (none, and `dark`, where he cannot see it). */
  | { how: 'port'; nat: string; at: number; seas: number; corps: number; dark: boolean }
  /** Enemy warships found within that range, at sea or in harbour. */
  | { how: 'ships'; nat: string; sea: number; seas: number }
  /** An enemy landed on it, or shelled it, within three months. */
  | { how: 'landed' | 'shelled'; nat: string; months: number };

export interface LeftBehind {
  /** The place, the real units leaving it, and the posts that stay. */
  region: number;
  movers: Corps[];
  posts: Corps[];
  /** What it is to him, the weightiest first. */
  worth: Worth;
  comer: Comer;
}
/** What a place is to him. */
export type Worth = { what: 'capital' | 'oil' | 'harbour' } | { what: 'goal'; goal: string } | { what: 'air'; groups: number } | { what: 'fleet'; name: string } | { what: 'lane'; lane: string };

/** What a place is to this country, the weightiest thing first; null for ground that is none of them. */
function placeWorth(g: Game, nat: string, r: Region): Worth | null {
  if (g.nations[nat]?.capital === r.id) return { what: 'capital' };
  if (nat === g.human) {
    for (const key of GOAL_KEYS) {
      const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined;
      if (goal && [...(goal.hold ?? []), ...(goal.own ?? [])].includes(r.name)) return { what: 'goal', goal: `your ${GOAL_NAME[key]}, ${goal.title},` };
    }
  }
  if (r.oil && fieldYield(g, r) > 0) return { what: 'oil' };
  const groups = g.airFleets.filter((f) => f.nat === nat && f.base === r.id && f.ship === undefined && f.ftr + f.bmr > 0).length;
  if (groups) return { what: 'air', groups };
  const fleet = g.fleets.find((f) => f.nat === nat && f.base === r.id && surfaceShips(f) > 0);
  if (fleet) return { what: 'fleet', name: fleet.name };
  if (!r.port) return null;
  const lane = r.overseas || !r.nb.length ? lanesTo(g, nat).find((l) => l.zones.some((z) => r.seas.includes(z))) : undefined;
  return lane ? { what: 'lane', lane: lane.name } : { what: 'harbour' };
}

/**
 * Who could come for a place left to its posts. By land, enemy corps he can see in the field beside it. By sea, within
 * the landing rules' own range (navy.json landing.range, troopships cross so many seas at most), through straits that
 * let that enemy's ships pass and over seas his own side does not close (navy.ts closedTo's own measure, with only the
 * enemy ships he has found counted): an enemy harbour with troops in it, or one he cannot see into; or enemy warships.
 * A place his own troops stand next to by land is not at a landing's mercy, and is asked about the land only (`alone`:
 * those next door are not counted, since the one who asks reckons with them himself).
 */
function comersFor(g: Game, nat: string, r: Region, gone: ReadonlySet<Corps>, seen: Uint8Array, to = -1, alone = false): Comer | null {
  const foe = (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u));
  let land: Comer | null = null;
  for (const j of r.nb) {
    if (!seen[j] || j === to) continue;
    const there = g.regions[j].units.filter(foe);
    if (there.length && (!land || there.length > (land as { corps: number }).corps)) land = { how: 'land', nat: there[0].nat, at: j, corps: there.length };
  }
  if (land) return land;
  if (!r.seas.length || (!alone && r.nb.some((j) => g.regions[j].units.some((u) => !gone.has(u) && allied(g, u.nat, nat) && realUnit(u))))) return null;
  // (A landing there, won or thrown back, or its shelling by an enemy fleet: the game's own marks and reports.)
  for (const n of g.nations[nat].atWar) {
    const at = g.flags[`landedAt:${r.id}:${n}`];
    if (at !== undefined && g.turn - at <= 3) return { how: 'landed', nat: n, months: g.turn - at };
  }
  for (let i = g.shoreReports.length - 1; i >= 0 && g.turn - g.shoreReports[i].turn <= 3; i--) {
    const b = g.shoreReports[i];
    if (b.region === r.id && atWar(g, b.nat, nat)) return { how: 'shelled', nat: b.nat, months: g.turn - b.turn };
  }
  const { ports, ships } = seaComers(g, nat, r, seen, to);
  let port: Extract<Comer, { how: 'port' }> | null = null;
  for (const { nat: n, at, seas, troops: { length: corps }, dark } of ports) {
    // (Troops he can see before a harbour he cannot see into; then the nearer; then the more of them.)
    if (!port || Number(dark) - Number(port.dark) < 0 || (dark === port.dark && (seas < port.seas || (seas === port.seas && corps > port.corps)))) port = { how: 'port', nat: n, at, seas, corps, dark };
  }
  return port && !port.dark ? port : ships ?? port;
}

/** An enemy harbour from which a landing could come: the seas between, and the enemy corps he can see on it (none, and `dark`, where he cannot see it). */
export interface SeaPort { nat: string; at: number; seas: number; troops: Corps[]; dark: boolean }

/**
 * Where a landing on this place could come from, as his side can see: every enemy harbour within the landing rules' own
 * range with troops in it or that he cannot see into, and the nearest enemy warships he has found within that range.
 * `to` is a shore that does not count as a harbour (the one a landing of his own goes to). `bars` false leaves the
 * seas his side closes open: his fleet holds them today against the ships he has found, and nobody knows of the rest.
 */
export function seaComers(g: Game, nat: string, r: Region, seen: Uint8Array, to = -1, bars = true): { ports: SeaPort[]; ships: Extract<Comer, { how: 'ships' }> | null } {
  const foe = (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u));
  // The seas his side closes to an enemy's troopships, each asked once.
  const shut = new Map<number, boolean>();
  const closes = (z: number): boolean => {
    if (!bars) return false;
    let v = shut.get(z);
    if (v === undefined) {
      const ours = seaSide(g, z, nat, false).total;
      let theirs = 0;
      if (ours >= NAVY.closed.min) {
        theirs = airOver(g, z, nat, true, null) * NAVY.air.weight;
        for (const f of g.fleets) if (f.zone === z && atSea(f) && !inPassage(f) && atWar(g, f.nat, nat) && fleetKnown(g, f, nat) !== 'none') theirs += fleetPower(g, f);
      }
      shut.set(z, (v = ours >= NAVY.closed.min && ours >= NAVY.closed.ratio * theirs));
    }
    return v;
  };
  const ports: SeaPort[] = [];
  let ships: Extract<Comer, { how: 'ships' }> | null = null;
  for (const n of g.nations[nat].atWar) {
    const N = g.nations[n];
    if (!N?.alive || N.sealift <= 0) continue; // (a country with no shipping lands nobody)
    const d = new Int16Array(g.seas.length).fill(-1), q: number[] = [];
    for (const z of r.seas) if (!closes(z)) { d[z] = 1; q.push(z); }
    for (let i = 0; i < q.length; i++) {
      if (d[q[i]] >= NAVY.landing.range) continue;
      for (const j of g.seas[q[i]].adj) if (d[j] < 0 && !closes(j) && canPass(g, j, q[i], n)) { d[j] = d[q[i]] + 1; q.push(j); }
    }
    if (!q.length) continue;
    for (const p of g.regions) {
      if (p.ctrl !== n || !p.port || p.id === r.id || p.id === to) continue; // (`to`: the shore he lands on is met there, not behind him)
      let seas = 0;
      for (const z of p.seas) if (d[z] > 0 && (!seas || d[z] < seas)) seas = d[z];
      if (!seas) continue;
      const dark = !seen[p.id], troops = dark ? [] : p.units.filter(foe);
      if (troops.length || dark) ports.push({ nat: n, at: p.id, seas, troops, dark });
    }
    for (const f of g.fleets) {
      if (f.nat !== n || surfaceShips(f) <= 0 || inPassage(f) || !(d[f.zone] > 0) || fleetKnown(g, f, nat) === 'none') continue;
      if (!ships || d[f.zone] < ships.seas) ships = { how: 'ships', nat: n, sea: f.zone, seas: d[f.zone] };
    }
  }
  return { ports, ships };
}

/**
 * What corps that go away over the water, or on a march of months, leave behind: the province the last real unit of his
 * side leaves (the weightiest, where they come from several), what stays there, what it is to him and who could come for
 * it. Null where a real unit stays, where none was there, where the place is nothing to him, where nobody could come, and
 * outside the grand campaign. `to` is the enemy shore a landing goes to: the troops there are the ones he goes to meet.
 * `alone`: his troops next door are left out of the reckoning (comersFor).
 */
export function leftBehind(g: Game, nat: string, going: Corps[], to = -1, seen?: Uint8Array, alone = false): LeftBehind | null {
  if (g.flags.open !== 1 || !going.length || !g.nations[nat]?.atWar.length) return null;
  const gone = new Set(going);
  let best: LeftBehind | null = null, eyes = seen; // (his sight is asked for only once a place is left bare: most hands leave none)
  const order: Worth['what'][] = ['capital', 'goal', 'oil', 'air', 'fleet', 'lane', 'harbour'];
  for (const id of new Set(going.map((c) => c.reg))) {
    const r = g.regions[id];
    if (!allied(g, nat, r.ctrl)) continue;
    const movers = going.filter((c) => c.reg === id && realUnit(c));
    const stay = [...r.units, ...(r.garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, nat) && !gone.has(u));
    if (!movers.length || stay.some(realUnit)) continue;
    const worth = placeWorth(g, nat, r);
    if (!worth || (best && order.indexOf(best.worth.what) <= order.indexOf(worth.what))) continue;
    const comer = comersFor(g, nat, r, gone, (eyes ??= sightOf(g, nat)), to, alone);
    if (comer) best = { region: id, movers, posts: stay, worth, comer };
  }
  return best;
}
