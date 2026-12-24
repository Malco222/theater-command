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
// Only the bridge's attack card and the red row's order of alarms (alarms.ts, which only the bridge imports) read this
// file, so nothing waits on it when the rules load.
import { YIELD_ODDS, allied, atWar, corpsBase, fights, gunsRule, hasRoom, moveCost } from './game';
import { sightOf } from './intel';
import { islandOf } from './islands';
import { armyOf } from './joint';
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
  for (const { c } of order) {
    if (c.reg === target.id) continue;
    if (lead && !fights(c) && !held) continue;
    if (out.length >= STACK || (isle && !hasRoom(g, target, c)) || (out.length > 0 && c.ap < moveCost(g, c, target)) || blocked(g, c, target)) continue;
    out.push(c);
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
}

/** Everything leftEmpty found: the provinces, the worst first, and whether losing all of them together would close the road where no one of them does. */
export interface LeftEmptyAll { places: LeftEmpty[]; cutTogether: boolean }

/** What corps weigh where they stand: divisions at their strength, as seat.ts weighs an open road; guns and engineers, which hold no ground alone under the guns' rule, weigh nothing. */
const holdWeight = (g: Game, cs: Corps[]): number => cs.reduce((sum, c) => sum + (gunsRule(g) && !fights(c) ? 0 : c.divs * c.str), 0);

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

/**
 * The provinces an attack by `going` on `target` would leave empty of his side in the field with an enemy he can see
 * beside them, the worst first: those whose loss alone closes the road behind the attack, then the heaviest enemy.
 * Empty where the attack empties nothing, where nobody he can see stands beside what it empties, and outside the
 * grand campaign, whose cards are as they were. The target itself is the attack's own business and is never counted
 * as a place the enemy stands "beside".
 */
export function leftEmpty(g: Game, nat: string, going: Corps[], target: Region, seen: Uint8Array = sightOf(g, nat)): LeftEmptyAll {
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
    for (const j of r.nb) {
      if (j === target.id) continue;
      const x = g.regions[j];
      if (!seen[j]) { if (atWar(g, nat, fieldCtrl(g, x))) atLeast = true; continue; }
      let here = 0, n = 0;
      for (const u of x.units) if (threat(u)) { n++; here += u.divs * u.str; }
      // (What his map reports there and nobody has confirmed stands on his card as on his map: a false report is not given away by being left out.)
      const ghosts = ghostAt(g, j, nat);
      const told = ghosts ? ghosts.list.filter((s) => atWar(g, s.nat, nat)) : [];
      for (const s of told) { n += s.corps; reported += s.corps; here += s.divs; }
      if (!n) continue;
      foes += n; weight += here; by.set(j, here);
    }
    if (!foes && (!siege || stay.length)) continue;
    // (Somebody stays: a warning only where the enemy beside them outweighs them, at the odds guardFor asks of a guard.)
    if (stay.length && holdWeight(g, stay) * YIELD_ODDS >= weight) continue;
    places.push({
      region: id, movers, stay, siege, garrison: (r.garr ?? []).some(ours), foes, reported, weight,
      from: [...by.keys()].sort((a, b) => by.get(b)! - by.get(a)! || a - b), atLeast, cut: false, strands: null,
    });
  }
  if (!places.length) return none;
  // The road back, asked only now that there is something to warn of: for the troops in the ground won, where they
  // have a road today, and for every other army of his own that has one today.
  let cutTogether = false;
  const side = new Uint8Array(g.regions.length);
  for (const r of g.regions) if (allied(g, nat, fieldCtrl(g, r))) side[r.id] = 1;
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
  const side = new Uint8Array(g.regions.length);
  for (const r of g.regions) if (allied(g, nat, fieldCtrl(g, r))) side[r.id] = 1;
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
 * works left out of it, so "not outweighed" is a staff's rule of thumb and no promise). One corps keeps a siege where
 * no enemy stands beside it. The corps he picked up first (`lead`) is not the one left while any guard without it
 * will do; where none will, it may stay (the card names who stays; and who stands first in a whole army taken up at
 * once is the list's order, no choice of his). Taking corps out of an
 * attack lets others go in and follow up in their place (`without` gives the attack that goes in with some held
 * back: the card's own front), so the answer is asked again of the smaller attack until it settles; where it does
 * not, or nobody is left who could take the ground, `go` is empty and there is no guard to offer.
 */
export function guardFor(g: Game, nat: string, going: Corps[], target: Region, lead: number | undefined, without: (stay: ReadonlySet<Corps>) => Corps[] = (stay) => going.filter((c) => !stay.has(c)), seen: Uint8Array = sightOf(g, nat)): GuardPlan | null {
  const first = leftEmpty(g, nat, going, target, seen);
  if (!first.places.length) return null;
  const weigh = (cs: Corps[]): number => holdWeight(g, cs);
  const pick = (p: LeftEmpty): { stay: Corps[]; short: boolean } => {
    const there = weigh(p.stay);
    // The fewest first, then the lightest: at most five corps leave a province for the ground won, so every choice of them is looked at.
    // (One corps keeps a siege nobody stands beside; guns alone keep nothing, so the one left is a corps that fights.)
    const least = (can: Corps[]): Corps[] | null => {
      let best: Corps[] | null = null, bestW = 0;
      for (let mask = 1; mask < 1 << can.length; mask++) {
        const set = can.filter((_, i) => mask & (1 << i)), w = weigh(set);
        if (w <= 0 || (there + w) * YIELD_ODDS < p.weight) continue;
        if (!best || set.length < best.length || (set.length === best.length && w < bestW)) { best = set; bestW = w; }
      }
      return best;
    };
    const best = least(p.movers.filter((c) => c.id !== lead)) ?? least(p.movers);
    return best ? { stay: best, short: false } : { stay: [], short: (there + weigh(p.movers)) * YIELD_ODDS < p.weight };
  };
  const posts = first.places.map((p) => ({ region: p.region, ...pick(p) }));
  const stay = new Set(posts.flatMap((p) => p.stay));
  if (!stay.size) return { posts, go: [] };
  // Asked again of the smaller attack: a corps that waited behind the first five may now be the one that leaves its province bare.
  for (let round = 0; round < 3; round++) {
    const go = without(stay);
    if (!go.some(fights)) break;
    // (A province with no guard to be had is emptied by the smaller attack as by the whole one: it is on the card already.)
    const again = leftEmpty(g, nat, go, target, seen).places.filter((p) => !posts.some((q) => q.region === p.region && !q.stay.length));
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
