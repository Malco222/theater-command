// The country in danger (the design director's rulings 117(d) and 133(a); the Playtester's find on Version 82.3: a
// player's Germany fell with no red band on the card before). No campaign ends on the player without a red band at
// least a month before, saying what ends it and what would stop it. A stake that ends a campaign by an event has its
// band already (diplomacy.ts, stakeWarning). This is the other way a campaign ends: defeat in the field.
//
// The rule is older than this file and is not changed by it (game.ts: collapseScore, checkCollapse). A country gives
// in when its capital, its home country and its army lost, weighed together, pass what it will bear. Here the rules
// hand both interfaces one reading of that for the player's own country, made from the position as his month opens:
// how near its limit, its three parts in plain words, and whether it can give in before he next gives orders. Four
// things are said from it (ruling 133(a)):
//   1. a red band every month it can give in next month: "Germany can fall next month";
//   2. once, earlier, when an enemy army first stands beside the capital's province or the reckoning passes two
//      thirds of its limit: "The enemy is within reach of Berlin";
//   3. where the siege's own clock has carried it over: the LAST MONTH frame, "Germany gives in as October opens
//      unless the siege of Berlin is broken.";
//   4. a besieged capital's lead adds "It is your capital: the country will not long outlast it." (monthcard.ts).
// Under the yield form (yield.ts) a fifth: the month its field army is beaten with no relief in reach, "the
// Netherlands yields next month".
// (Release 2; the campaign playtest of 22 December 2026: a player's Romania fell in March 1941 and his Greece that
// February with no band the month before. In each an enemy army stood two provinces from the capital, and one month
// was enough to break through the province between and march in.) The reading also looks two marches out: an enemy
// army he can see that outweighs all of his side on its road is within reach of the capital, and is weighed as one
// beside it (openRoad). The same reading leads the alarms of his home ground with the help that can come.
// Nothing is written and no dice are thrown.
import { AAn } from './articles';
import { clamp } from '../core/math';
import { turnToDate } from '../core/ticket';
import { armyCard } from './armies';
import { specOf } from './economy';
import { COLLAPSE, allied, armySize, atWar, capitalLost, exhausted, fights, gunsRule, hasRoom, homeLost, homeTaken, limitAttackers, railReachFor, termsOf, theName, victorOf } from './game';
import { armyOf } from './joint';
import { sightOf } from './intel';
import { openRoad, type OpenRoad } from './seat';
import { abroad, endWords, inExile, newHomeWorth, seatAfter } from './exile';
import { seaThreat, type SeaThreat } from './lastseat';
import { standsFreed } from './liberation';
import { farGround, planMarch, type GroundOf } from './marches';
import { RES, willLost } from './resources';
import { inWords } from './rifles';
import { insideOf } from './leftempty';
import { openRoadTo as roadTo } from './seat';
import { GOAL_KEYS, goalOf, goalState } from './goals';
import { SIEGE, besieged, besiegerOf, investedOn, ringClosed, siegeRules, siegeView, whyNotStorm } from './siege';
import { townName, townSize } from './towns';
import { noScript } from './noscript';
import { PARLEY, claimShut } from './parley';
import { vowKey } from './promised';
import { postedByHim } from './round';
import { yieldBand } from './yield';
import { chanceWords, threatOdds } from './government';
import { attackOutlook, current, openingForce, reach, verdictOf, type Outlook, type Reach } from './turn';
import type { Corps, Game, Region } from './types';

/** The title of the warning: the band's own name on the card. */
export const IN_DANGER = 'The country in danger';
/** What the lead of a besieged capital of his own adds (ruling 133(a), point 4). */
export const CAPITAL_BESIEGED = 'It is your capital: the country will not long outlast it.';
/** The share of its limit at which a country is told the enemy is within reach, wherever the enemy stands. */
export const REACH_AT = 2 / 3;
/** What a month's fighting may add to the count besides what is named: a warning is given this far short of the line. */
const NEAR = 0.05;
/**
 * (The newcomer's playtest of 26 December 2026, find B1: "Hungary can fall next month" stood red on twelve cards of
 * twelve, first for two Slovak divisions beside five to six of his own in Budapest, and nobody ever came. The reading
 * counted any enemy army beside the capital and weighed none.) An army beside a free capital can take it next month
 * only where its attack card would read these odds or better, with its corps in reach brought up: in five whole wars
 * without a player, 114 months with an enemy army beside a free capital, none fell within the month below 3.7 to 1, and
 * a staff attacks on less than even odds nowhere (rivals.json, the floor of a front that has long stood still). A
 * capital under siege keeps its warning whatever the odds. What the warning is then worth: more troops put it out.
 */
export const WEAK_ODDS = 1;

/**
 * (The newcomer's night playtest of 26 December 2026: France, July 1940. One corps of tanks beside the six in Paris, less
 * than even odds, so no alarm; and 37 divisions behind it. The month took 32 provinces and Paris with them.) The army beside
 * a capital is only the point of what comes on: in one month a staff clears the province between and attacks again from
 * there. So an army beside it is no weak one where all he can see of that enemy's within three provinces outweighs what
 * stands in the capital this many times. Fifteen such months replayed four to eight times each: from 5.1 to one on, all
 * seven capitals fell, mostly every time; at 4.1 to 4.5 two of five, in 13 replays of 16; under 4, none that no attack
 * card had called in danger.
 */
export const MASS_ODDS = 4;
const MASS_REACH = 3;

const pct = (x: number): string => `${Math.round(clamp(x, 0, 1) * 100)}%`;

/**
 * What a nation has lost as its country reckons it: the capital (0 to 1), the home country by worth, the army still
 * standing against its greatest strength, and what hunger and a long war add. `score` is collapseScore's own sum.
 */
export interface Standing { capital: number; home: number; army: number; more: number; score: number }

const weigh = (capital: number, home: number, army: number, more: number): number => COLLAPSE.capital * capital + COLLAPSE.home * home + COLLAPSE.army * (1 - army) + more;

export function standing(g: Game, nat: string, ahead = 0): Standing {
  const n = g.nations[nat];
  const capital = n.capital < 0 ? 0 : capitalLost(g, nat, ahead);
  const home = homeLost(g, nat);
  const army = n.armyPeak > 0 ? clamp(armySize(g, nat) / n.armyPeak, 0, 1) : 1;
  const more = exhausted(g, nat) + willLost(g, nat);
  return { capital, home, army, more, score: weigh(capital, home, army, more) };
}

const SHARES: [number, string][] = [[0.9, 'nine tenths of'], [0.75, 'three quarters of'], [2 / 3, 'two thirds of'], [0.5, 'half'], [1 / 3, 'a third of'], [0.25, 'a quarter of'], [0.2, 'a fifth of'], [0.1, 'a tenth of']];

/** The army against its greatest strength, in plain words: 'the army is at a third of its strength'. */
export function armyWords(share: number): string {
  if (share >= 0.95) return 'the army is at full strength';
  if (share < 0.07) return 'the army is all but gone';
  let best = SHARES[0];
  for (const s of SHARES) if (Math.abs(s[0] - share) < Math.abs(best[0] - share)) best = s;
  return `the army is at ${best[1]} its strength`;
}

/**
 * The enemy army nearest the capital: in its province, or in one next to it. Forts march nowhere and do not count.
 * With `invaded`, only an army that stands on the country's own home ground: one massed across a frontier has
 * not come within reach yet (Polish troops in Poznan are beside Berlin's province in September 1939).
 */
function atTheGates(g: Game, nat: string, seat: number, invaded = false): { by: string; from: number } | null {
  let best: { by: string; from: number; w: number } | null = null;
  for (const id of [seat, ...g.regions[seat].nb]) {
    if (invaded && id !== seat && (g.regions[id].owner !== nat || abroad(g, nat, g.regions[id]))) continue;
    const w: Record<string, number> = {};
    for (const u of g.regions[id].units) if (!u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat)) w[u.nat] = (w[u.nat] ?? 0) + u.divs * u.str;
    for (const by of Object.keys(w).sort()) {
      // (An army already in the capital's own province outweighs any beside it.)
      const weight = w[by] + (id === seat ? 1e6 : 0);
      if (!best || weight > best.w) best = { by, from: id, w: weight };
    }
  }
  return best ? { by: best.by, from: best.from } : null;
}

/** What he can see of one enemy's army within three provinces of the capital by land, and all his side has in it, in divisions at their strength; null where that is no mass (MASS_ODDS). Another enemy's troops, on another front of his, are none of it. */
function massBefore(g: Game, nat: string, seat: Region, by: string, seen: Uint8Array): { foe: number; own: number; by: string } | null {
  const been = new Set<number>([seat.id]), weight = (u: Corps): number => u.divs * u.str;
  let ring = [seat.id], foe = 0;
  for (let step = 0; step < MASS_REACH; step++) {
    ring = ring.flatMap((id) => g.regions[id].nb).filter((id) => !been.has(id) && !!been.add(id));
    for (const id of ring) if (seen[id]) for (const u of g.regions[id].units) if (!u.dead && fights(u) && armyOf(u) === by && atWar(g, u.nat, nat)) foe += weight(u);
  }
  const own = [...seat.units, ...(seat.garr ?? [])].reduce((sum, u) => (!u.dead && allied(g, u.nat, nat) ? sum + weight(u) : sum), 0);
  return foe > 0 && foe >= MASS_ODDS * own ? { foe, own, by } : null;
}

// (The capital lies open: openRoad and its OpenRoad live in seat.ts, which turn.ts can read too; given out again here.)
export { openRoad, type OpenRoad } from './seat';

/** What bars an open road, as a clause: "only one corps at Oltenia stands on its road". `they` where the enemy is said in the plural. */
function roadBars(g: Game, road: OpenRoad, they: boolean): string {
  const its = they ? 'their' : 'its', it = they ? 'they' : 'it', is = they ? 'are' : 'is';
  const via = g.regions[road.via].name;
  if (road.bare) return road.barred ? `only ${road.barred === 1 ? 'one corps' : `${road.barred} corps`} at ${via} ${road.barred === 1 ? 'stands' : 'stand'} on ${its} road` : `nothing of yours stands on ${its} road`;
  return road.barred ? `${it} ${is} stronger than your troops at ${via} and in the city together` : `nothing stands on ${its} road, and ${it} ${is} stronger than your troops in the city`;
}

/** Who could land at the last seat of a government in exile: "Japanese troops at Palembang can land at Batavia next month". */
export const landingWords = (g: Game, sea: SeaThreat, city: string): string => {
  const adj = g.nations[sea.nat]?.adj ?? 'Enemy';
  return sea.at >= 0 ? `${adj} troops at ${g.regions[sea.at].name} can land at ${city} next month` : `${adj} ships can bring troops to ${city} next month`;
};
/** What is left after it. */
const lastPort = (sea: SeaThreat): string => (sea.last === 'sure' ? 'No other port is left to lead from' : 'Too little else is left to lead from');
/** What the seat's fall would mean: "No other port is left to lead from: if Batavia falls, your campaign ends". */
export const seatEnds = (sea: SeaThreat, city: string): string => `${lastPort(sea)}: if ${city} falls, your campaign ${sea.last === 'sure' ? 'ends' : 'can end with it'}`;
/** And who holds it. */
const seatHeld = (sea: SeaThreat): string => (sea.corps === 0 ? 'nobody holds it' : `${sea.open ? 'only ' : ''}${sea.corps === 1 ? 'one corps holds' : `${sea.corps} corps hold`} it`);

/** The one reading of the player's own country that both interfaces are handed. */
export interface Reading {
  nat: string;
  /** Its capital: the place SHOW ON MAP shows. */
  region: number;
  /** The reckoning, the limit it is weighed against (the country's resilience), and how near: the one over the other. */
  score: number;
  limit: number;
  near: number;
  parts: Standing;
  /** The capital as it stands: free, an enemy army beside its province, besieged, or lost. */
  seat: 'free' | 'reach' | 'besieged' | 'lost';
  /** The enemy army in the capital's province or beside it, and the province it stands in. */
  by: string | null;
  from: number | null;
  /** With an enemy army beside a free capital: the best odds any of them could attack it at next month (threatOdds), and whose; else null. */
  threat: { odds: number; chance: number; by: string } | null;
  /** Where that army is too weak alone: the mass of the enemy behind it that makes it a danger all the same, and all his side has in the capital, in divisions (massBefore); else null. */
  mass: { foe: number; own: number; by: string } | null;
  /** The same of an army that stands on the country's own home ground: the enemy within reach. */
  reachBy: string | null;
  reachFrom: number | null;
  /** The home provinces in enemy hands, and of how many. */
  lost: number;
  of: number;
  /** The three parts in plain words: 'Berlin is besieged', '15 of 34 home provinces are lost', 'the army is at a third of its strength'. */
  capital: string;
  home: string;
  army: string;
  /**
   * Whether it can give in before he next gives orders, and by what: 'taken' the capital's loss; 'clock' the months
   * of the siege alone, next month; 'more' a little more ground or army; 'reached' an enemy army before a capital
   * that alone keeps it in the war; 'now' it is over the line already and gives in as his month closes.
   */
  canFall: boolean;
  how: 'taken' | 'clock' | 'more' | 'reached' | 'now' | null;
  /** With 'taken': true when the capital's loss alone ends it as the count stands. */
  sure: boolean;
  /** The siege's own clock has carried it over: it gives in as this month closes unless the siege is broken. */
  lastMonth: boolean;
  /** An enemy army stands in the capital's province, beside it on the country's own home ground, or two marches off with its road open; and the reckoning is past two thirds of its limit. */
  within: boolean;
  twoThirds: boolean;
  /** With no enemy army beside the capital yet: one two marches off that outweighs all on its road (openRoad), or null. */
  open: OpenRoad | null;
  /** Led from its colonies, with no other port left to lead from: a landing that could come to the seat over the sea (lastseat.ts), or null. */
  sea: SeaThreat | null;
}

/**
 * The reading of a country as its player's month opens; null for nobody, a country at peace or out of the war, and
 * one that stands by its capital alone (a country freed).
 */
export function reading(g: Game, viewer: string | null = g.human, seen?: Uint8Array): Reading | null {
  if (!viewer) return null;
  const n = g.nations[viewer];
  if (!n?.alive || n.capital < 0 || standsFreed(g, n)) return null;
  if (!n.atWar.some((e) => g.nations[e]?.alive)) return null;
  const seat = g.regions[n.capital];
  const open = g.flags.open === 1;
  const now = standing(g, viewer);
  const limit = n.resilience;
  const held = allied(g, viewer, seat.ctrl);
  const gates = held ? atTheGates(g, viewer, seat.id) : null;
  const invader = held ? atTheGates(g, viewer, seat.id, true) : null;
  const sieged = held && besieged(g, seat);
  const shut = sieged && siegeRules(g) && ringClosed(g, seat);
  const state: Reading['seat'] = !held ? 'lost' : sieged ? 'besieged' : gates ? 'reach' : 'free';
  // (Release 2.) A free capital with no enemy army beside it: is one two marches off, with its road open?
  const road = state === 'free' ? openRoad(g, viewer, seen) : null;
  // (The small countries' playtest of 25 December 2026, find 16.) The last seat of a government in exile, and a landing on it.
  const sea = state === 'free' && !road ? seaThreat(g, viewer, seen) : null;

  // The home country: by province for the words, by worth for the reckoning (as the rule weighs it).
  // (Or the colonies, for a country led from them: exile.ts.)
  let of = 0, lost = 0, vp = 0, vpLost = 0, vpSieged = 0, vpFront = 0;
  const away = inExile(g, viewer), worth = (r: Region): number => (away ? newHomeWorth(r) : r.vp);
  const foeIn = (id: number): boolean => g.regions[id].units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, viewer));
  for (const r of g.regions) {
    if (r.owner !== viewer || (away ? !r.overseas : r.overseas)) continue;
    const w = worth(r);
    of++; vp += w;
    if (!allied(g, viewer, r.ctrl)) { lost++; vpLost += w; }
    else if (r.id !== seat.id) {
      // (Under siege today; and in the front line: an enemy army in the province or in one beside it.)
      if (besieged(g, r)) vpSieged += w;
      if (besieged(g, r) || r.nb.some(foeIn)) vpFront += w;
    }
  }
  const share = (x: number): number => (vp ? x / vp : 0);
  const city = seat.name;
  const byAdj = gates && g.nations[gates.by] ? g.nations[gates.by].adj : 'Enemy';
  const roadAdj = road && g.nations[road.by] ? g.nations[road.by].adj : 'Enemy';
  const capital = state === 'lost' ? `${city} is lost` : state === 'besieged' ? `${city} is besieged` : state === 'reach' ? `${byAdj} troops are a march from ${city}`
    : road ? `${city} ${road.bare ? 'stands empty' : 'lies open'}, two marches from ${roadAdj} troops at ${g.regions[road.from].name}` : sea?.open ? `${city} lies open to a landing` : `${city} is free`;
  const home = lost === 0 ? `no ${away ? 'other' : 'home'} province is lost` : `${lost} of ${of} ${away ? '' : 'home '}provinces ${lost === 1 ? 'is' : 'are'} lost`;

  // What the month to come can do. With the capital go its province and the troops inside it; the home ground under
  // siege today may go too, and a little besides (NEAR). A country that fights on without its capital, or with most
  // of its home ground gone, can lose its whole front line in a month.
  let how: Reading['how'] = null, sure = false;
  // (An army beside a free capital is weighed: one too weak to attack it does not take it next month. WEAK_ODDS.)
  const threat = state === 'reach' ? threatOdds(g, viewer, seat.id) : null;
  const mass = threat && threat.odds < WEAK_ODDS && open ? massBefore(g, viewer, seat, threat.by, seen ?? sightOf(g, viewer)) : null;
  const weak = !!threat && threat.odds < WEAK_ODDS && !mass;
  const next = shut ? standing(g, viewer, 1) : now;
  if (shut && (now.score >= limit || next.score >= limit)) { how = 'clock'; sure = true; }
  if (!how && ((gates && !weak) || road || sea?.open)) {
    const inside = g.corps.reduce((s, c) => (c.nat === viewer && !c.dead && c.reg === seat.id ? s + c.divs * c.str : s), 0);
    const army = n.armyPeak > 0 ? clamp((armySize(g, viewer) - inside) / n.armyPeak, 0, 1) : 1;
    const own = seat.owner === viewer && (away || !seat.overseas) ? worth(seat) : 0;
    const alone = weigh(1, share(vpLost + own), army, now.more);
    const withMore = weigh(1, share(vpLost + own + vpSieged), army, now.more) + NEAR;
    if (alone >= limit) { how = 'taken'; sure = !sea || sea.last === 'sure'; }
    else if (withMore >= limit) how = 'taken';
  }
  if (!how && held && !sieged && open && siegeRules(g) && now.home < SIEGE.stand) {
    // (The grand campaign: a country whose capital is neither taken nor under siege stands until most of its home
    // ground is gone. Over the line already, only that keeps it in the war.)
    if (now.score >= limit && victorOf(g, viewer)) { how = 'reached'; sure = true; }
  } else if (!how) {
    if (!open && now.score >= limit) { how = 'now'; sure = true; }
    else if (weigh(now.capital, share(vpLost + vpFront), now.army, now.more) + NEAR >= limit && (!open || victorOf(g, viewer))) how = 'more';
  }
  return {
    nat: viewer, region: seat.id, score: now.score, limit, near: limit > 0 ? now.score / limit : 0, parts: now,
    seat: state, by: gates?.by ?? null, from: gates?.from ?? null, threat: threat && { odds: threat.odds, chance: threat.chance, by: threat.by }, mass, reachBy: invader?.by ?? null, reachFrom: invader?.from ?? null, lost, of, capital, home, army: armyWords(now.army),
    canFall: how !== null, how, sure, lastMonth: shut && now.score >= limit,
    within: !!invader || !!road || !!sea, twoThirds: limit > 0 && now.score >= REACH_AT * limit, open: road, sea,
  };
}

/** The mass before a capital as a clause: "about 39 German divisions stand within three provinces of Paris, against 6 in the city". */
export const massWords = (m: NonNullable<Reading['mass']>, adj: string, city: string): string =>
  `about ${Math.round(m.foe)} ${adj} divisions stand within three provinces of ${city}, against ${m.own < 0.1 ? 'nobody' : m.own < 1 ? 'less than 1' : Math.round(m.own)} in the city`;

/** What the card says of the country in danger: a band, or in a siege's last month the lead's frame. */
export interface FallWarning {
  title: string;
  /** 'fall': it can give in next month (a band every such month). 'reach': the enemy is within reach (a band, once). 'last': the siege's clock has run out (the LAST MONTH frame, and no band). */
  level: 'fall' | 'reach' | 'last';
  /** The headline, of about eight words: 'Germany can fall next month'. */
  head: string;
  /** The whole warning: what is lost, what ends the campaign, what would stop it. */
  text: string;
  /**
   * The line under the headline on its band, printed in full (ruling 133(a): the band says what is lost and that the
   * campaign ends with it): 'Berlin is besieged, 15 of 34 home provinces are lost and the army is at a third of its
   * strength. If Berlin is taken, Germany gives in and your campaign ends.' What would stop it is `note`.
   */
  sub: string;
  /** What to do, in one short sentence, for the band's small line: 'Break the siege of Berlin, or win back home ground.' */
  note: string;
  /** The country, and its capital for SHOW ON MAP. */
  nat: string;
  region: number;
  reading: Reading;
  /**
   * With 'last', for the frame: its headline ('Berlin is shut in'), one short line under it, the sentence beneath
   * (the ruling's own: 'Germany gives in as October opens unless the siege of Berlin is broken.'), two figures, and
   * the month it gives in as a name ('October').
   */
  frame?: { head: string; sub: string; sentence: string; figures: { n: string; label: string }[]; month: string };
  /**
   * The first alarm of his home ground (homeAlarms, ruling 211(c)), whose third sentence, the help, ends the warning
   * (words, section 2): SHOW ON MAP does what a press on the tray's red row does.
   */
  alarm?: HomeAlarm;
}

/**
 * The warning to the player's own country as it stands when he reads the card, or null. `told` is whether the enemy
 * was within reach when his last month closed (the card's mark keeps it): 'reach' is said once, the month it becomes
 * true, and on a card that opens a campaign.
 */
export function fallWarning(g: Game, viewer: string | null = g.human, told = false): FallWarning | null {
  const r = reading(g, viewer);
  if (!r) return null;
  const n = g.nations[r.nat];
  const seat = g.regions[r.region];
  const name = theName(n, true), mid = theName(n), city = seat.name;
  const parts = `${r.capital[0].toUpperCase()}${r.capital.slice(1)}, ${r.home} and ${r.army}`;
  // The nearest alarm of his home ground: its help ends the warning (ruling 211(c); words, section 2). An enemy army's
  // only: the empty ground of b385 keeps to its own row, as its "take it back" would not say which ground.
  const alarm = homeAlarms(g, r.nat).find((a) => a.case !== 'empty');
  const help = alarm ? alarm.lines[2] : '';
  // (`sub` is the band's second line; `tail` closes the whole text with what would stop it, and the help comes last.)
  const made = (level: FallWarning['level'], head: string, sub: string, tail: string, note: string, more: Partial<FallWarning> = {}): FallWarning =>
    level !== 'last' && help
      ? { title: IN_DANGER, level, head, text: `${head}. ${sub} ${tail} ${help}`, sub: `${sub} ${help}`, note, nat: r.nat, region: r.region, reading: r, alarm, ...more }
      : { title: IN_DANGER, level, head, text: `${head}. ${sub} ${tail}`, sub, note, nat: r.nat, region: r.region, reading: r, ...more };
  // (Where his government would sail to his colonies and fight on, the warning says so in place of the campaign's end: exile.ts.)
  const make: typeof made = (level, head, sub, tail, note, more = {}) => {
    const w = made(level, head, sub, tail, note, more), say = (t: string): string => endWords(g, r.nat, t);
    return { ...w, text: say(w.text), sub: say(w.sub), ...(w.frame ? { frame: { ...w.frame, sentence: say(w.frame.sentence) } } : {}) };
  };
  const stop = r.seat === 'besieged' ? `Break the siege of ${city}, or win back home ground.` : r.seat === 'reach' ? `Hold ${city}, or win back home ground.`
    : r.seat === 'lost' ? `Take back ${city} or other home ground.` : r.sea?.open ? `Bring more troops to ${city} this month.` : r.open ? (allied(g, r.nat, g.regions[r.open.via].ctrl) ? `Put an army into ${city}, or bar the road at ${g.regions[r.open.via].name}.` : `Put an army into ${city}.`)
    : 'Win back home ground, and keep the army in being.';

  // 3. The siege's own clock has carried it over: his last month.
  if (r.lastMonth) {
    const month = turnToDate(g.turn + 1).label.split(' ')[0];
    const on = investedOn(g, seat);
    const ring = besiegerOf(g, seat);
    const head = `${name} gives in as ${month} opens unless the siege of ${city} is broken`;
    const sub = `Besieged${on > 0 ? ` since ${turnToDate(on).label}` : ''}${ring && g.nations[ring] ? ` by ${g.nations[ring].adj} troops` : ''}`;
    return make('last', head, `${parts}. A government shut in its capital loses its hold on the country month by month, and the siege has now lasted too long. Your campaign ends with it.`, 'Break the siege this month, or win back home ground.', `Break the siege of ${city} this month.`, {
      frame: { head: `${city} is shut in`, sub, sentence: `${head}. Your campaign ends with it.`, figures: [{ n: '1', label: 'month left' }, { n: String(r.lost), label: `of ${r.of} home provinces lost` }], month },
    });
  }

  // The yield form (yield.ts, behind its switch): the cause was met as his month opened. His field army is beaten and no
  // ally's relief can reach the country; if that still holds as next month opens, it yields. A band that month.
  if (yieldBand(g, r.nat)) {
    const to = victorOf(g, r.nat);
    const whom = to && g.nations[to] ? ` to ${theName(g.nations[to])}` : '';
    const note = 'Put a corps of yours in supply into the field, or bring an ally within reach of the enemy on your ground.';
    return make('fall', `${name} yields next month`, `${parts}. The field army is beaten, and no ally can come to ${mid} in time: if that still holds as next month opens, ${mid} yields${whom} and your campaign ends.`, note, note);
  }

  // 1. It can give in next month.
  if (r.canFall) {
    const ends = r.how === 'taken' ? (r.sure ? `If ${city} is taken, ${mid} gives in and your campaign ends.` : `If ${city} is taken and the month goes badly besides, ${mid} gives in and your campaign ends.`)
      : r.how === 'clock' ? `A government shut in its capital loses its hold on the country month by month: as things stand ${mid} gives in next month, and at once if ${city} is taken. Your campaign ends with it.`
      : r.how === 'reached' ? `That is more than the country will bear, and only a free capital keeps it in the war: ${mid} gives in, and your campaign ends, the month an enemy army stands before ${city}.`
      : r.how === 'now' ? `That is more than the country will bear: as things stand ${mid} gives in when this month closes, and your campaign ends.`
      : `With a little more lost, ${mid} gives in and your campaign ends.`;
    if (r.sea?.open) return make('fall', `${name} can fall next month`, `${landingWords(g, r.sea, city)}, and ${seatHeld(r.sea)}. ${seatEnds(r.sea, city)}.`, `${r.home[0].toUpperCase()}${r.home.slice(1)} and ${r.army}.`, stop);
    // (Weighed, the warning says how near the danger is and what puts it out: the player's own troops in the city.)
    const weighed = r.how === 'taken' && r.mass ? `Bring more troops there: ${massWords(r.mass, g.nations[r.mass.by]?.adj ?? 'enemy', city)}.` : r.how === 'taken' && r.threat && r.threat.chance >= 0.005 ? `Bring more troops to ${city}: the enemy would have ${chanceWords(r.threat.chance)} against it.` : '';
    const note = r.how === 'reached' ? `Keep the enemy from ${city}, and win back home ground.` : r.how === 'now' ? 'Win back home ground this month.' : weighed || stop;
    return make('fall', `${name} can fall next month`, `${parts}. ${ends}`, note, note);
  }

  // 2. Once, earlier: the enemy within reach.
  if ((r.within || r.twoThirds) && !told) {
    // (The last seat of a government in exile, well held as yet: that its loss ends the war is said before it is in danger.)
    if (r.sea && !r.reachBy) {
      return make('reach', `If ${city} falls, your campaign ${r.sea.last === 'sure' ? 'ends' : 'can end'}`, `${landingWords(g, r.sea, city)}, and ${seatHeld(r.sea)}. ${lastPort(r.sea)}.`, `${r.home[0].toUpperCase()}${r.home.slice(1)} and ${r.army}.`, `Keep your best troops at ${city}.`);
    }
    const way = `${name} gives in when the capital, the home provinces and the army lost together pass what the country will bear, and your campaign ends with it: it is ${pct(r.near)} of the way there.`;
    if (r.open && !r.reachBy) {
      // (Release 2.) Two marches off with the road open: who, from where, and what bars the way.
      const adj = g.nations[r.open.by] ? g.nations[r.open.by].adj : 'Enemy';
      const where = `${adj} troops at ${g.regions[r.open.from].name} can reach ${city} next month: ${roadBars(g, r.open, true)}${r.open.bare ? `, and ${city} stands empty` : ''}`;
      return make('reach', `The enemy is within reach of ${city}`, `${where}. ${r.home[0].toUpperCase()}${r.home.slice(1)} and ${r.army}. ${way}`, stop, stop);
    }
    if (r.within) {
      const adj = r.reachBy && g.nations[r.reachBy] ? g.nations[r.reachBy].adj : 'Enemy';
      const where = r.reachFrom === r.region ? `${adj} troops are at the gates of ${city}` : `${adj} troops stand in ${g.regions[r.reachFrom!].name}, beside the capital`;
      const note = r.seat === 'besieged' ? `Break the siege of ${city}, and win back home ground.` : `Hold ${city}, and win back home ground.`;
      // (Where the capital's own words say again that the enemy is a march from it, they go: the same fact twice running.)
      const rest = r.seat === 'reach' ? `${r.home[0].toUpperCase()}${r.home.slice(1)} and ${r.army}` : parts;
      return make('reach', `The enemy is within reach of ${city}`, `${where}. ${rest}. ${way}`, note, note);
    }
    return make('reach', `${name} has lost two thirds of what it will bear`, `${parts}. ${way}`, stop, stop);
  }
  return null;
}

/**
 * Whether the red alarm for the country stands: the months `fallWarning` says "can fall next month", "yields next month"
 * or that this is its last. The player's war cabinet asks him for no enemy town while it does (government.ts, cabinetAlarmOn).
 */
export function redAlarm(g: Game, viewer: string | null = g.human): boolean {
  const r = reading(g, viewer);
  return !!r && (r.lastMonth || r.canFall || !!yieldBand(g, r.nat));
}

/** Whether the enemy was within reach as the mark was taken: what `fallWarning` is told, so that it says so once. */
export function withinReach(g: Game, viewer: string | null = g.human): boolean {
  const r = reading(g, viewer);
  return !!r && (r.within || r.twoThirds || r.canFall);
}

// ---- The alarm: an enemy army on his home ground (ruling 211(c)) ----------------------------------------------------
//
// From the Playtester's trace of Brian's own American campaign of 17 November 2026: one Canadian corps of guns walked
// through his empty north-east in December 1940 while the tray said nothing, and one order (the army round Vancouver,
// by rail) would have cured it. One reading that both games draw: every enemy army that stands on his home ground,
// what it can reach next month, and the nearest army of his that can come. Words: the UI director's
// words-ruling-211.md, section 1. Nothing is written and no dice are thrown.

/** One alarm: an enemy army on his home ground, in three sentences for the tray's red row. */
export interface HomeAlarm {
  /**
   * 'stands' on his ground; 'taken' a town of his since he last ended a month; round a town of his that it can
   * 'storm' this month, or whose 'stores' it counts; 'empty', his ground still in enemy hands with no troops of
   * theirs in it (the design director's b385), whose row names the cure and stands until the ground is his again.
   * (Release 2) 'open': an army off his home ground, two marches from his capital with its road open (openRoad).
   */
  case: 'stands' | 'taken' | 'storm' | 'stores' | 'empty' | 'open';
  /** The province, and the enemy army's flag (the heaviest there; for 'empty', its holder's). */
  region: number;
  by: string;
  /** His own towns it can reach next month, the capital first; empty where it has no corps that fights. */
  reach: number[];
  /** The nearest army of his that can come: where it stands, the months the game counts to bring it there, by rail or by road, and its corps (what a press picks up). Null where none can. */
  help: { region: number; months: number; rail: boolean; corps: number[]; name: string; to: number } | null;
  /** The months a new corps of infantry takes, for where no army can come. */
  raise: number;
  /** The row's three sentences: the enemy and where, what it can reach next month ('' where nothing), the help. */
  lines: [string, string, string];
  /**
   * What the paper says once a press has picked up the help, '' where none can come: "The army at Chicago is in hand.
   * Right-click Pittsburgh to send it.", "Right-click Cleveland to send it on towards Pittsburgh." where the road
   * passes through his own ground first, or "It can march into Buffalo next month." ("storm" where only a garrison holds
   * the town, "attack" where an enemy army stands) where it already stands beside it.
   */
  hand: string;
  /**
   * (Release 2) On the row of an army that stands on his home ground and to which his capital also lies open
   * (openRoad): the sentence that says so, read after the second. The row's own sentences, reach and help stand.
   */
  capital?: string;
}

/** The kinds of corps as the row names them. */
const KIND_WORDS: Record<string, string> = { inf: 'infantry', mot: 'motorized infantry', arm: 'tanks', cav: 'cavalry', mtn: 'mountain troops', art: 'guns', eng: 'engineers' };

const monthsWord = (m: number): string => `${m} ${m === 1 ? 'month' : 'months'}`;

/**
 * The enemy army as far as the fog shows, exactly as the map's hover box has it that month: "A Canadian corps of
 * guns" where its kind is known, "A Canadian corps", "2 Canadian corps", "A Canadian army of 3 corps" by its count,
 * "A Canadian army" where not even that is seen. `many` for a plural verb.
 */
export function enemyWords(g: Game, region: number, by: string, viewer: string, town: boolean, seen?: Uint8Array): { who: string; many: boolean } {
  const adj = g.nations[by]?.adj ?? 'Enemy';
  const card = armyCard(g, region, by, viewer, town, seen);
  if (!card) return { who: `${AAn(adj)} ${adj} army`, many: false };
  const n = card.corpsCount;
  if (n === 1) {
    const r = g.regions[region];
    const c = (town ? r.garr ?? [] : r.units).find((u) => !u.dead && armyOf(u) === by);
    const kind = card.known === 'full' && c ? KIND_WORDS[c.kind] : undefined;
    return { who: kind ? `${AAn(adj)} ${adj} corps of ${kind}` : `${AAn(adj)} ${adj} corps`, many: false };
  }
  return n === 2 ? { who: `2 ${adj} corps`, many: true } : { who: `${AAn(adj)} ${adj} army of ${n} corps`, many: false };
}

/** An army of his that might come: his corps in the field of one province that can march (no forts, none inside a town, none on leave). */
interface Helper { region: number; corps: Corps[]; fighters: Corps[]; hops: number; /** Some of the army there, for the rest stays (spared). */ part?: true }

function helpers(g: Game, nat: string): Helper[] {
  const by = new Map<number, Corps[]>();
  for (const c of g.corps) {
    if (c.dead || armyOf(c) !== nat || c.kind === 'fort' || c.town !== undefined || c.leave !== undefined) continue;
    if (!g.regions[c.reg]?.units.includes(c)) continue;
    const list = by.get(c.reg) ?? [];
    list.push(c);
    by.set(c.reg, list);
  }
  const out: Helper[] = [];
  for (const [region, corps] of by) {
    const fighters = gunsRule(g) ? corps.filter(fights) : corps;
    if (fighters.length) out.push({ region, corps, fighters, hops: 0 });
  }
  return out;
}

/** How the help is named: "the army round Vancouver" on enemy-held ground ("3rd Army from the siege of Belgrade" where the rest stays), a lone corps by its name, else "the army at New York". */
function helperName(g: Game, nat: string, h: Helper): string {
  const r = g.regions[h.region];
  if (!allied(g, nat, r.ctrl)) return h.part ? `${h.corps.length === 1 ? h.corps[0].name : `${inWords(h.corps.length)} corps`} from the siege of ${townName(r)}` : `the army round ${townName(r)}`;
  return h.corps.length === 1 ? (h.corps[0].name.includes(r.name) ? h.corps[0].name : `${h.corps[0].name} at ${r.name}`) : `${h.part ? `${inWords(h.corps.length)} corps of ` : ''}the army at ${r.name}`;
}

/**
 * The nearest army of his that can come to a province: one that can attack it this month (0 months); one a train
 * takes this month to his ground beside it (1 month by rail); else the march the game plans to his ground beside it,
 * in its own count of months. Ties go to the train, then to the nearer.
 */
/**
 * Each corps' reach this month and its ground for a kept march (farGround), and what the player can see (sightOf), as
 * the war stands: worked out once while the home ground's alarms are read, since nothing in the war moves meanwhile,
 * and only for what is asked about.
 */
interface Kept { reach: (c: Corps) => () => Map<number, Reach>; ground: (c: Corps) => GroundOf; sight: (viewer: string) => Uint8Array }
function keptNow(g: Game, nat?: string, seen?: Uint8Array): Kept {
  const reaches = new Map<Corps, Map<number, Reach>>(), grounds = new Map<Corps, ReturnType<GroundOf>>(), sights = new Map<string, Uint8Array>();
  if (nat && seen) sights.set(nat, seen);
  return {
    sight: (viewer) => { let m = sights.get(viewer); if (!m) { m = sightOf(g, viewer); sights.set(viewer, m); } return m; },
    reach: (c) => () => { let m = reaches.get(c); if (!m) { m = reach(g, c); reaches.set(c, m); } return m; },
    ground: (c) => () => { let m = grounds.get(c); if (!m) { m = farGround(g, c); grounds.set(c, m); } return m; },
  };
}

/** How many provinces lie between a place and every other over the land, up to HELP_HOPS of them; -1 for one further off. */
const HELP_HOPS = 24;
function hopsAbout(g: Game, target: number): Int8Array {
  const hops = new Int8Array(g.regions.length).fill(-1), q = [target];
  hops[target] = 0;
  for (let i = 0; i < q.length; i++) {
    const d = hops[q[i]];
    if (d >= HELP_HOPS) break;
    for (const j of g.regions[q[i]].nb) if (hops[j] < 0) { hops[j] = d + 1; q.push(j); }
  }
  return hops;
}

function nearestHelp(g: Game, nat: string, target: number, all: Helper[], rails: Map<number, Set<number>>, walkIn = false, kept: Kept = keptNow(g), bares?: (h: Helper) => number): TownHelp | null {
  const t = g.regions[target];
  const mine = (id: number): boolean => allied(g, nat, g.regions[id].ctrl) && !g.regions[id].units.some((u) => !u.dead && atWar(g, u.nat, nat));
  const goals = [...(mine(target) ? [target] : []), ...t.nb.filter(mine)];
  if (!all.length) return null;
  // Hops over the land from the province, for the nearest armies by road. (24 since the cities version: the chart of
  // the Americas with its cities takes about twice the steps over the same ground, and the help from across the
  // continent, the army round Vancouver for Pittsburgh in Brian's December 1940, lies 14 steps off.)
  const hops = hopsAbout(g, target);
  for (const h of all) h.hops = hops[h.region] < 0 ? 99 : hops[h.region];
  const near = [...all].sort((a, b) => a.hops - b.hops || a.region - b.region);
  type Best = { h: Helper; months: number; rail: boolean; to: number };
  let best: Best | null = null;
  // (`bares`, helpTo's alone: of those that come as soon, this month by rail as this month on foot, first one that lays no place of
  // its own open, and where each would, the one whose enemy is furthest off. Asked once for each army.)
  const open = new Map<Helper, number>(), lays = (h: Helper): number => { let y = open.get(h); if (y === undefined) { y = bares?.(h) ?? 0; open.set(h, y); } return y; };
  const calm = (h: Helper): number => lays(h) || Infinity;
  const better = (h: Helper, months: number, rail: boolean): boolean => {
    if (!best) return true;
    if (bares) {
      const soon = (rail ? 0 : months) - (best.rail ? 0 : best.months);
      if (soon) return soon < 0;
      if (calm(h) !== calm(best.h)) return calm(h) > calm(best.h);
    }
    return months < best.months || (months === best.months && ((rail && !best.rail) || (rail === best.rail && h.hops < best.h.hops)));
  };
  const turnOf = current(g) === nat;
  for (const h of near) {
    // (Help in reach this month is the best there is, and the nearest first: none further off can be better.)
    // (But for one that lays its own place open: then on a little, for one that does not.)
    if (best?.months === 0 && (!lays(best.h) || h.hops > best.h.hops + BESIDE_HELP)) break;
    // This month: a fighting corps beside it with a move in hand (or, onto empty ground, the moves to walk in).
    if (turnOf && h.fighters.some((c) => { const e = kept.reach(c)().get(target); return !!e && (e.attack || (walkIn && c.reg !== target)); })) { if (better(h, 0, false)) best = { h, months: 0, rail: false, to: target }; continue; }
    // By rail, this month, to his ground beside it.
    let r = rails.get(h.region);
    if (!r) { r = railReachFor(g, h.corps); rails.set(h.region, r); }
    const by = goals.find((id) => r!.has(id));
    if (by !== undefined && better(h, 1, true)) best = { h, months: 1, rail: true, to: by };
  }
  // By road: the three nearest armies, each to the nearest of his provinces beside it.
  for (const h of bares ? near.filter((x, i) => i < 3 || (i < 12 && !lays(x))).slice(0, 5) : near.slice(0, 3)) {
    if (h.hops >= 99 || best?.months === 0) break;
    let months = Infinity, to = -1, steps = Infinity;
    // (The newcomer's night of 26 December 2026: "Nearest help: the army at Lublin ... Right-click Warsaw to send it", and Warsaw was full.
    // Where the town has no room for one more it goes to the ground beside it, as long as that has some.)
    const roomy = goals.filter((id) => id === h.region || hasRoom(g, g.regions[id], h.corps[0]));
    for (const goal of roomy.length ? roomy : goals) {
      if (h.region === goal) { months = 1; to = goal; break; }
      let worst = 0, road = 0;
      for (const c of h.corps) {
        const p = planMarch(g, c, goal, { ground: kept.ground(c), reach: kept.reach(c) });
        if (!p.ok) { worst = Infinity; break; }
        worst = Math.max(worst, Math.max(1, p.months));
        road = Math.max(road, p.road.length);
      }
      // (The quickest of his provinces beside it, and of two as quick the one with the shorter road.)
      if (worst < months || (worst === months && road < steps)) { months = worst; to = goal; steps = road; }
    }
    if (Number.isFinite(months) && better(h, months, false)) best = { h, months, rail: false, to };
  }
  if (!best) return null;
  const b: Best = best;
  const past = !!bares && near.some((h) => h.hops < b.h.hops && !!open.get(h) && calm(h) < calm(b.h));
  return { region: b.h.region, months: b.months, rail: b.rail, corps: b.h.corps.map((c) => c.id), name: helperName(g, nat, b.h), to: b.to, ...(past ? { past } : {}) };
}

/** The help for a town. `past`: a nearer army was passed over, since its own place would lie open to the enemy without it. */
export type TownHelp = NonNullable<HomeAlarm['help']> & { past?: boolean };

/** So many marches beyond the nearest help, one that lays its own place open, another is looked for. */
const BESIDE_HELP = 6;

/** An enemy so many marches off, with none of his side's troops on the road between, finds a place open once its army is gone (as seat.ts emptyRoadTo reads it). */
const OPEN_ROAD = 3;

/**
 * (The campaign playtest of 25 December 2026, find 41: "Nearest help: 1st South African Division at Alexandria, in reach this
 * month". Sent to Cairo it saved Cairo in four games of four, and Alexandria behind it was besieged in four and lost in two; the
 * garrison of Palestine, with no enemy near it, could have come the same month.) True where an enemy he can see could walk into
 * a place once these corps are gone from it to `to`: within three marches of it, with none of his side's field troops on the road.
 */
export const laysOpen = (g: Game, nat: string, region: number, gone: ReadonlySet<Corps>, to: number, seen: Uint8Array): boolean => openRoadTo(g, nat, region, gone, to, seen) > 0;

/**
 * How many marches off that enemy stands, 1 for next door; 0 where none could walk in. (The playtest of the same day, find 44:
 * in November 1940 every army that could reach Cairo left its own place open, and of them the one at Bahariya went, beside the
 * enemy; Faiyum fell at once and Port Said from the fourth month in four games of four. Palestine's enemy was three marches off,
 * and with its corps sent neither fell.)
 */
export function openRoadTo(g: Game, nat: string, region: number, gone: ReadonlySet<Corps>, to: number, seen: Uint8Array): number {
  const held = (j: number): boolean => j === to || g.regions[j].units.some((u) => !u.dead && u.kind !== 'fort' && allied(g, u.nat, nat) && !gone.has(u));
  if (held(region)) return 0;
  let edge = [region];
  const been = new Set(edge);
  for (let d = 0; d < OPEN_ROAD; d++) {
    const next: number[] = [];
    for (const i of edge) for (const j of g.regions[i].nb) {
      if (been.has(j)) continue;
      been.add(j);
      if (seen[j] && g.regions[j].units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat))) return d + 1;
      if (!held(j)) next.push(j);
    }
    edge = next;
  }
  return 0;
}

/** What a place is worth to him, for the help it may give and get: his capital, a town his open goals name, a city, a town, open country. */
const TOWN_RANK = { seat: 4, goal: 3, capital: 2, city: 2, town: 1, village: 0 };
function rankOf(g: Game, nat: string, r: Region): number {
  if (r.id === g.nations[nat]?.capital) return TOWN_RANK.seat;
  const named = GOAL_KEYS.some((k) => { const goal = goalState(g, k) === 'open' ? goalOf(g, nat, k) : undefined; return !!goal && [...(goal.hold ?? []), ...(goal.own ?? [])].includes(r.name); });
  return named ? TOWN_RANK.goal : TOWN_RANK[townSize(g, r)];
}
/**
 * (The newcomer's night of 26 December 2026, a player's Germany with the British ashore in Brittany.) SEND THIS ONE beside
 * "Rouen is threatened" took II Corps from Paris; now Paris stood on the list, and its button sent the corps back from Rouen.
 * The next month the same with the Somme: two presses a month that did nothing. An army in a place worth as much as the town
 * in danger, or more, sends only what its own can spare: the lightest corps stay, as many as weigh what the enemy next
 * door does, or the strongest two marches off from his capital and the towns of his goals. Null where it can spare none. So help goes
 * whole only up the ranks (with the capital goes the country), and never back. (Romania round Belgrade, July 1942: of an army that
 * stands round an enemy town, as many stay as weigh what is shut in there too, or the siege is broken: leftempty.ts insideOf.)
 */
function spared(g: Game, nat: string, h: Helper, seen: Uint8Array, worth: number): Helper | null {
  const r = g.regions[h.region], rank = rankOf(g, nat, r);
  if (rank < worth) return h;
  const weight = (cs: readonly Corps[]): number => cs.reduce((sum, u) => sum + u.divs * u.str, 0), gone = new Set(h.corps);
  const next = weight(r.nb.flatMap((j) => (seen[j] ? g.regions[j].units.filter((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat)) : []))), needs = Math.max(next, insideOf(g, nat, r));
  const held = (): boolean => weight([...r.units, ...(r.garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, nat) && !gone.has(u))) >= needs && !(rank >= TOWN_RANK.goal && roadTo(g, nat, r, seen, { gone }));
  for (const c of [...h.corps].sort((a, b) => weight([a]) - weight([b]) || a.id - b.id)) { if (held()) break; gone.delete(c); }
  if (gone.size === h.corps.length) return h;
  const corps = h.corps.filter((c) => gone.has(c)), fighters = h.fighters.filter((c) => gone.has(c));
  return fighters.length ? { ...h, corps, fighters, part: true } : null;
}

/** Fewer divisions than this are no help to a town while more can come: Changsha in April 1941 was named a tenth of one at Yochow, with five corps next door at Nanchang. */
const HELP_LEAST = 0.5;

/**
 * (troubleabroad.ts; the campaign playtest of 24 December 2026, find 7.) The nearest army of his that can come to a town of his
 * side's, his goal, as a row names it: the armies at `not` are left out, those in the town already. Of those that can come as
 * soon, one that lays no place of its own open goes before the nearest, and where all would, the one whose enemy is furthest off
 * (openRoadTo). What a place worth as much needs itself is none (spared), and an army that can send
 * a part goes after one that can come whole.
 */
export function helpTo(g: Game, nat: string, target: number, not: number[], seen?: Uint8Array): TownHelp | null {
  const kept = keptNow(g, nat, seen);
  const sight = kept.sight(nat), worth = rankOf(g, nat, g.regions[target]);
  const all = helpers(g, nat).filter((h) => !not.includes(h.region)).map((h) => spared(g, nat, h, sight, worth)).filter((h): h is Helper => !!h), real = all.filter((h) => h.corps.reduce((sum, c) => sum + c.divs * c.str, 0) >= HELP_LEAST);
  const pick = (from: typeof all): TownHelp | null => (from.length ? nearestHelp(g, nat, target, from, new Map(), true, kept, (h) => (h.part ? OPEN_ROAD + 1 : openRoadTo(g, nat, h.region, new Set(h.corps), target, sight))) : null);
  return pick(real) ?? (real.length < all.length ? pick(all) : null);
}

/**
 * (The newcomer's night playtest of 26 December 2026.) Whom to send into a capital with a mass of the enemy before it
 * (MASS_ODDS): the heaviest corps that can be there this month, as many as bring him under that measure and find room; none
 * with the enemy next door. (That its own place may lie open to him then the row says: with the capital goes the country.)
 * Paris, July 1940: with the Army of the Alps from Savoy, three divisions, the city stood in 16 replays of 16; with the
 * nearest help, one division from Bordeaux, in 2 of 8, as with nobody. In two other such months the same press saved it in
 * 3 of 16, against 1 of 14 without: it helps, and it promises nothing.
 */
export function seatGuard(g: Game, nat: string, m: { foe: number; own: number }, seen: Uint8Array): Corps[] {
  const seat = g.regions[g.nations[nat].capital], at = { ...seat, units: [...seat.units] }, weight = (c: Corps): number => c.divs * c.str, out: Corps[] = [];
  const foe = (id: number): boolean => !!seen[id] && g.regions[id].units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat));
  const can = g.corps.filter((c) => !c.dead && c.nat === nat && (c.joint ?? nat) === nat && c.reg !== seat.id && fights(c) && weight(c) >= HELP_LEAST && g.regions[c.reg]?.units.includes(c) && ![c.reg, ...g.regions[c.reg].nb].some(foe));
  let own = m.own;
  for (const c of can.sort((a, b) => weight(b) - weight(a) || a.id - b.id)) {
    if (m.foe < MASS_ODDS * own) break;
    if (!hasRoom(g, at, c)) continue;
    const way = planMarch(g, c, seat.id);
    if (!way.ok || !way.now) continue;
    out.push(c); at.units.push(c); own += weight(c);
  }
  return out;
}

/**
 * The paper's line once the help is in hand (the Playtester's and the UI director's 84.3 checks). The right-click goes
 * to the town itself where the help can reach it; to the province of his on the way, named as on the way; and where
 * the help already stands beside the town with no moves left, the line says when it can go in. A lone corps is in
 * hand by its name alone: "First Army is in hand", not "First Army at New York".
 */
function handLine(g: Game, help: NonNullable<HomeAlarm['help']>, r: Region, cure: 'empty' | 'storm' | 'attack'): string {
  const held = heldName(g, help);
  if (help.to === r.id) return `${held} is in hand. Right-click ${r.name} to ${cure === 'empty' ? 'march in' : 'send it'}.`;
  // (One verb a case, as the hint line has them: the UI director.)
  if (help.to === help.region) return `${held} is in hand. It can ${cure === 'empty' ? 'march into' : cure} ${r.name} next month.`;
  return `${held} is in hand. Right-click ${g.regions[help.to].name} to send it on towards ${r.name}.`;
}

/** How many times its own weight the army that holds the capital must have over an enemy before a row sends it out against him. */
export const SEAT_SORTIE = 3;

/**
 * (Release 2; the campaign playtest of 22 December 2026: Greece, March 1941, "Nearest help: the army at Athens ...
 * Right-click Thessaly", with two more German corps at Patras. It won at Thessaly and Athens fell that month; kept
 * where it was, the city held another month. Of 13 such months, following the row lost the country sooner in 3 and
 * later in 1, where the enemy was a seventh of the army.) True where the help a row would name is the army that
 * holds the capital and sending it out is no help: another enemy army he can see stands beside the city, an army two
 * marches off outweighs the road to it (openRoad), or the army it would be sent against is not far the weaker
 * (SEAT_SORTIE times its weight, in divisions at their strength). The row then names the next nearest, or says to
 * keep it there.
 */
function holdsTheSeat(g: Game, nat: string, help: NonNullable<HomeAlarm['help']>, target: Region, foes: Corps[], seen: Uint8Array, open: boolean): boolean {
  const cap = g.nations[nat]?.capital ?? -1;
  if (cap < 0 || help.region !== cap || target.id === cap) return false;
  if (open) return true;
  const threat = (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u));
  if (g.regions[cap].nb.some((j) => j !== target.id && !!seen[j] && g.regions[j].units.some(threat))) return true;
  const weight = (cs: Corps[]): number => cs.reduce((sum, u) => sum + u.divs * u.str, 0);
  const mine = g.regions[cap].units.filter((c) => help.corps.includes(c.id) && (!gunsRule(g) || fights(c)));
  return weight(foes.filter(threat)) * SEAT_SORTIE > weight(mine);
}

/** (Release 2) The attack card's forecast of the attack a row would ask for, kept through a month while the troops on both sides of it are the same. */
const lookKept = new WeakMap<Game, { turn: number; by: Map<string, Outlook | null> }>();

/**
 * (The campaign playtest of 24 December 2026, find 3: of 41 rows "Right-click X to send it" 16 read under an even chance
 * on the card.) What the reading knew of a row whose help is in reach of the enemy this month, for the rows the player
 * is shown (alarms.ts): the attack card's forecast, and where that army is of more use, its own town or another the enemy
 * can come to next (-1 where there is none). Kept beside the row, not on it: the row itself is as it was.
 */
export interface AlarmLook { look: Outlook; stand: number }
const looked = new WeakMap<HomeAlarm, AlarmLook>();
export const alarmLook = (a: HomeAlarm): AlarmLook | undefined => looked.get(a);

/**
 * (Release 2; the campaign playtest of 22 December 2026, with the card read as the 3D game opens it: of 88 rows of
 * saved wars that ended "Right-click X to send it" at an enemy army in reach, the attack card on that very order was
 * red in 43, and none of those 43 was won when fought; of the 30 it called good, 25 were. In 40 of the 43 the army
 * named already stood in a town the enemy could reach next. Its first count, 65 of 86, had read the card with the
 * named army alone.) The forecast of the attack a row would ask for, null where there is none to have: the row does not
 * ask where its card calls the attack lost. The corps a press picks up, widened as the card
 * widens them to everyone the roads will carry where that is the better attack (openingForce), forecast as the card
 * forecasts it (attackOutlook, with what the fog hides), and the verdict's tone 'loss'. The row then says so, and what
 * the army can do instead. Reckoned once for the same troops, as well known to him and under the same aircraft (since the
 * row prints the card's figure, 24 December 2026, it must move when a flight finds a corps or a group is sent over):
 * nothing is written and no dice are thrown.
 */
function attackLook(g: Game, nat: string, picked: Corps[], r: Region): Outlook | null {
  // (The card is the player's: its fog and the corps it brings in are his alone. And a forecast draws the supply
  // picture afresh where it is stale, which a row may not do: the alarms read the position and write nothing. Both
  // games make supply fresh before they draw anything, so a row on the screen always has the card's answer.)
  if (!picked.length || nat !== g.human || g.supplyDirty) return null;
  let memo = lookKept.get(g);
  if (!memo || memo.turn !== g.turn) { memo = { turn: g.turn, by: new Map() }; lookKept.set(g, memo); }
  const mark = (u: Corps): string => `${u.id}:${u.divs}:${Math.round(u.str * 100)}:${u.ap > 0 ? 1 : 0}:${u.general ?? ''}:${u.dug ? 1 : 0}:${g.intel.known?.[u.id] ?? ''}:${postedByHim(g, u) ? 1 : 0}`;
  const beside: string[] = [];
  for (const j of r.nb) for (const u of g.regions[j].units) if (!u.dead && allied(g, u.nat, nat)) beside.push(mark(u));
  let sky = g.airReports.length;
  for (const f of g.airFleets) if (f.nat === nat) sky = (sky * 31 + f.id * 7 + f.base * 5 + f.target * 3 + f.mission.length + Math.round(f.ftr + f.bmr)) % 1000000007;
  const key = `${r.id}|${sky}|${vowKey(g)}|${picked.map((c) => c.id).join(',')}|${beside.join(',')}|${r.units.filter((u) => !u.dead).map(mark).join(',')}`;
  const known = memo.by.get(key);
  if (known !== undefined) return known;
  let look: Outlook | null = null;
  // (The front is counted before the forecast as the card counts it: with 13 corps in reach of Tikhvin the row's own
  // reckoning gave 79% where the card said 71%, and the row now prints the figure.)
  try { look = attackOutlook(g, limitAttackers(g, openingForce(g, picked, r).corps, r), r); } catch { look = null; }
  memo.by.set(key, look);
  return look;
}

/** The help as the paper names it once it is in hand: "The army at Chicago", or a lone corps by its name alone. */
export const heldName = (g: Game, help: NonNullable<HomeAlarm['help']>): string =>
  help.name.startsWith('the army ') ? `The${help.name.slice(3)}` : g.corps.find((c) => c.id === help.corps[0])?.name ?? help.name;

/**
 * (Anything goes has no script, noscript.ts; the playtester's Bolivia of 24 December 2026: "Next month it can reach Potosi
 * and 2 more towns" in the months the peace offer promised the army stood still.) True where the army named, standing
 * at 'from', is bound to leave this ground of the player's alone this month: its country marched on him for a claim and
 * its offer waits for his answer (parley.ts claimShut, the gate ai.ts shutTo keeps).
 */
function boundOff(g: Game, nat: string, from: number, by: string, x: Region): boolean {
  if (nat !== g.human || !noScript(g)) return false;
  const at = g.regions[from];
  const y = [...at.units, ...(at.garr ?? [])].find((u) => !u.dead && armyOf(u) === by)?.nat;
  return !!y && claimShut(g, y, x);
}

/**
 * The alarms of a nation's home ground (its own provinces, not those overseas): every province of it where an enemy
 * army stands, nearest the capital first; then every province of it still in enemy hands with no troops of theirs in
 * it, nearest the capital first (b385: such a row stands until the ground is his again, and names the cure). Empty
 * for a nation at peace. 'seen' is the nation's sightOf where the caller has it already (the 3D table works it out
 * once a picture); the same answer either way.
 */
export function homeAlarms(g: Game, nat: string | null = g.human, seen?: Uint8Array): HomeAlarm[] {
  if (!nat) return [];
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  // (The small countries' playtest of 25 December 2026.) A government that leads the war from its colonies has no home
  // ground left to be alarmed for while its side holds none of it: the Netherlands of April 1940 had four red rows for
  // Holland and Rotterdam every month of the war, and not one quiet month could be skipped. Its first province freed
  // brings them back.
  // (Its seat keeps its row: an army with an open road to it, or a landing that could take it.)
  const exiled = inExile(g, nat), homeless = exiled && !g.regions.some((r) => r.owner === nat && !r.overseas && allied(g, nat, r.ctrl));
  // (A war as France, August 1940 to September 1941: Corsica never fell, so Paris, Lyon, Lille and "33 more places" stood
  // red for the whole of the exile, and no quiet month could be skipped.) Lost ground of an exile's is an alarm again only
  // where his side holds ground beside it: there an army can go in, or the enemy come out.
  const farGone = (r: Region): boolean => exiled && !allied(g, nat, r.ctrl) && !r.nb.some((j) => allied(g, nat, g.regions[j].ctrl));
  const raise = specOf(g, 'inf')?.months ?? 5;
  const myIndex = g.order.indexOf(nat);
  const cap = n.capital;
  const dist = g.capDist?.[nat];
  const far = (id: number): number => (dist ? dist[id] : 0);
  const foe = (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat);
  let all: Helper[] | null = null;
  const rails = new Map<number, Set<number>>();
  const kept = keptNow(g, nat, seen);
  const out: HomeAlarm[] = [], empty: Region[] = [];
  // (Whether an army two marches off outweighs the road to the capital: asked once, and only where a row needs it.)
  let roadKnown: boolean | null = null;
  const roadOpen = (): boolean => { if (roadKnown === null) { try { roadKnown = !!openRoad(g, nat, kept.sight(nat)); } catch { roadKnown = false; } } return roadKnown; };
  for (const r of g.regions) {
    if (homeless || r.owner !== nat || r.overseas || farGone(r)) continue;
    const held = allied(g, nat, r.ctrl);
    let foes = r.units.filter(foe), inTown = false;
    if (!foes.length && !held) { foes = (r.garr ?? []).filter(foe); inTown = foes.length > 0; }
    if (!foes.length) {
      // (Still in the hands of an enemy, with nobody of theirs in it: its row comes after every enemy army's.)
      if (!held && atWar(g, r.ctrl, nat)) empty.push(r);
      continue;
    }
    // The heaviest army there.
    const w = new Map<string, number>();
    for (const u of foes) w.set(armyOf(u), (w.get(armyOf(u)) ?? 0) + u.divs * u.str);
    const by = [...w.keys()].sort((a, b) => w.get(b)! - w.get(a)! || (a < b ? -1 : 1))[0];
    // Fell since he last ended a month (the design director's ruling b340, by the order of play): this month, before
    // his turn or as it opened; or last month in a turn after his own (Buffalo, stormed in Canada's November after his
    // November had ended). The turn it fell in is kept as it falls; a save from before has the holder's place in the order.
    const fellIn = g.flags[`fellP:${r.id}`] ?? g.order.indexOf(r.ctrl);
    const taken = !held && (r.since === g.turn || (r.since === g.turn - 1 && fellIn > myIndex));
    const ring = held && besieged(g, r);
    const kase: HomeAlarm['case'] = !held ? (taken ? 'taken' : 'stands') : ring ? (whyNotStorm(g, r, by) === null ? 'storm' : 'stores') : 'stands';
    // His towns it can reach next month: his own ground beside it, held by his side; none for guns alone.
    const fighting = foes.some((u) => armyOf(u) === by && (!gunsRule(g) || fights(u)));
    const nearIds = fighting ? r.nb.filter((j) => { const x = g.regions[j]; return x.owner === nat && !x.overseas && allied(g, nat, x.ctrl); }) : [];
    // (Not what it is bound to leave alone while its offer of peace waits for his answer: boundOff.)
    const reachIds = nearIds.filter((j) => !boundOff(g, nat, r.id, by, g.regions[j]));
    const waits = nearIds.length > 0 && !reachIds.length;
    reachIds.sort((a, b) => Number(b === cap) - Number(a === cap) || far(a) - far(b) || a - b);
    if (!all) all = helpers(g, nat);
    let help = nearestHelp(g, nat, r.id, all, rails, false, kept);
    // (Release 2) The army that holds the capital is not sent out where that leaves the city in danger: the next
    // nearest is named, or the row says to keep it there.
    let stay = '';
    if (help && holdsTheSeat(g, nat, help, r, foes, kept.sight(nat), roadOpen())) {
      stay = help.name;
      help = nearestHelp(g, nat, r.id, all.filter((h) => h.region !== cap), rails, false, kept);
    }
    // The words.
    const { who, many } = enemyWords(g, r.id, by, nat, inTown, kept.sight(nat));
    const town = townName(r);
    let s1: string;
    if (kase === 'stands') s1 = `${who} ${many ? 'stand' : 'stands'} at ${r.name}, on your home ground.`;
    else if (kase === 'taken') s1 = `${who} ${many ? 'have' : 'has'} taken ${town}.`;
    else if (kase === 'storm') s1 = `${who} ${many ? 'are' : 'is'} round ${town} and can storm it this month.`;
    else {
      const v = siegeView(g, r.id);
      const left = v?.left ?? 0;
      s1 = `${who} ${many ? 'are' : 'is'} round ${town}, ${v?.bySea ? 'which ships still feed' : v?.byBook ? 'which is fed across the lake' : left > 0 ? `which has stores for ${monthsWord(left)}` : 'whose stores are gone'}.`;
    }
    const named = reachIds.map((id) => (id === cap ? `${g.regions[id].name}, your capital` : g.regions[id].name));
    const s2 = !named.length ? (waits ? PARLEY.says.claimWaits : '') : named.length === 1 ? `Next month ${many ? 'they' : 'it'} can reach ${named[0]}.`
      : named.length === 2 ? `Next month ${many ? 'they' : 'it'} can reach ${named[0]} or ${named[1]}.`
      : `Next month ${many ? 'they' : 'it'} can reach ${named[0]}${named[0].includes(',') ? ',' : ''} and ${named.length - 1} more towns of yours.`;
    let s3 = !help ? (stay ? `No other army of yours can come: ${stay} must hold your capital. A new corps takes ${monthsWord(raise)}.` : `No army of yours can come. A new corps takes ${monthsWord(raise)}.`)
      : help.months === 0 ? `Nearest help: ${help.name}, in reach this month.`
      : `Nearest help: ${help.name}, ${monthsWord(help.months)} by ${help.rail ? 'rail' : 'road'}.`;
    let hand = help ? handLine(g, help, r, inTown ? 'storm' : 'attack') : '';
    let known: AlarmLook | null = null;
    // (Release 2) The help is in reach, and the press the row asks for is an attack on the army there. Where the
    // attack card itself would call that attack lost, the row does not ask for it: the army keeps the town it stands
    // in where the enemy can come there next, or goes to one he can, or waits for more.
    if (help && help.months === 0 && !help.rail && help.to === r.id && !inTown) {
      const from = help.region;
      const sent = (all.find((h) => h.region === from)?.fighters ?? []).filter((c) => help!.corps.includes(c.id) && !!kept.reach(c)().get(r.id)?.attack);
      const look = attackLook(g, nat, sent, r);
      const walks = (id: number): boolean => id !== from && sent.every((c) => { const e = kept.reach(c)().get(id); return !!e && !e.attack; });
      const next = !look ? -1 : reachIds.includes(from) ? from : reachIds.find(walks) ?? -1;
      if (look) known = { look, stand: next };
      if (look && verdictOf(look).tone === 'loss') {
        const name = heldName(g, help);
        const weak = `Nearest help: ${help.name}, in reach this month but too weak to win there.`;
        if (next === from) {
          s3 = `${weak} Keep it at ${g.regions[from].name}, where the enemy can come next month.`;
          hand = `${name} is in hand. An attack on ${r.name} would fail: keep it at ${g.regions[from].name}.`;
          help = { ...help, to: from };
        } else if (next >= 0) {
          s3 = `${weak} Send it to ${g.regions[next].name} instead, where the enemy can come next month.`;
          hand = `${name} is in hand. An attack on ${r.name} would fail: right-click ${g.regions[next].name} to hold that instead.`;
          help = { ...help, to: next };
        } else {
          s3 = `${weak} Bring up more troops before you attack.`;
          hand = `${name} is in hand. An attack on ${r.name} would fail as things stand: bring up more troops first.`;
        }
      }
    }
    out.push({ case: kase, region: r.id, by, reach: reachIds, help, raise, lines: [s1, s2, s3], hand });
    if (known) looked.set(out[out.length - 1], known);
  }
  out.sort((a, b) => far(a.region) - far(b.region) || a.region - b.region);
  // (Release 2; the campaign playtest of 22 December 2026.) The capital lies open to an army two marches off: said
  // first. Where that army has a row already, standing on his home ground, the row is the one: its own sentences and
  // reach stand, and a sentence after the second names the capital. Else it has a row of its own, 'open'. Either way
  // the help is the help that can come to the capital, and the city is what a press sends it to.
  try {
    const now = reading(g, nat, kept.sight(nat));
    const open = now?.open ?? null;
    // (Nor is the capital said to lie open to an army bound to leave it alone this month: boundOff.)
    const road = now && open && boundOff(g, nat, open.from, open.by, g.regions[now.region]) ? null : open;
    if (now && road) {
      const seat = g.regions[now.region], city = seat.name;
      const { who, many } = enemyWords(g, road.from, road.by, nat, false, kept.sight(nat));
      const it = many ? 'they' : 'it';
      // (Italy led from Obbia, July 1945: the row said the country was out of the war, and the card beside it that the
      // government sails for Bender Cassim and fights on. Where another seat could take it, the row says so too: exile.ts.)
      const ends = now.how === 'taken' && now.sure ? ` If ${city} falls, ${endWords(g, nat, seatAfter(g, nat) ? 'your campaign ends' : `${theName(n)} is out of the war`)}.` : '';
      const old = out.findIndex((a) => a.region === road.from && a.by === road.by);
      // (The help that can come to the capital: never the troops already on that road, whose leaving would open it wider.)
      if (!all) all = helpers(g, nat);
      const help = nearestHelp(g, nat, seat.id, all.filter((h) => h.region !== seat.id && h.region !== road.via), rails, true, kept);
      const helpLine = !help ? '' : help.months === 0 ? `Nearest help for ${city}: ${help.name}, in reach this month.`
        : `Nearest help for ${city}: ${help.name}, ${monthsWord(help.months)} by ${help.rail ? 'rail' : 'road'}.`;
      if (old >= 0) {
        const row: HomeAlarm = { ...out[old], capital: `In the same month ${it} can go on to ${city}, your capital${road.bare ? ', which stands empty' : ''}: ${roadBars(g, road, many)}.${ends}` };
        // (The playtest's Greece, February 1941: the row's own help was five corps and "Right-click Salonika", an
        // attack on the army that had taken it, which lost and left Athens open; the same five sent to Athens held
        // it. So where help can come to the capital, the row's help and its press are for the capital. Where none
        // can, its own stands, to fight that army where it is, unless that help is the troops on the road
        // themselves, in the capital or the province between: the row never sends those away.)
        if (help) { row.help = help; row.lines = [row.lines[0], row.lines[1], helpLine]; row.hand = handLine(g, help, seat, 'empty'); }
        else if (looked.has(out[old]) && row.help && row.help.region !== seat.id && row.help.region !== road.via) looked.set(row, looked.get(out[old])!);
        else if (row.help && (row.help.region === seat.id || row.help.region === road.via)) { row.help = null; row.lines = [row.lines[0], row.lines[1], `No other army of yours can come in time. A new corps takes ${monthsWord(raise)}.`]; row.hand = ''; }
        out.splice(old, 1);
        out.unshift(row);
      } else {
        const whom = /^An? /.test(who) ? `${who[0].toLowerCase()}${who.slice(1)}` : who;
        const s1 = road.bare ? `${city} stands empty, two marches from ${whom} at ${g.regions[road.from].name}.` : `${city} lies open to ${whom} at ${g.regions[road.from].name}, two marches off.`;
        const s2 = `Next month ${it} can reach the city: ${roadBars(g, road, many)}.${ends}`;
        const s3 = help ? helpLine : `No other army of yours can come in time. A new corps takes ${monthsWord(raise)}.`;
        out.unshift({ case: 'open', region: road.from, by: road.by, reach: [seat.id], help, raise, lines: [s1, s2, s3], hand: help ? handLine(g, help, seat, 'empty') : '' });
      }
    }
    const sea = now?.sea;
    if (now && sea?.open) {
      const seat = g.regions[now.region], city = seat.name;
      if (!all) all = helpers(g, nat);
      const help = nearestHelp(g, nat, seat.id, all.filter((h) => h.region !== seat.id), rails, true, kept);
      const s3 = !help ? `No army of yours can come by land. Ship troops there, or leave none away. A new corps takes ${monthsWord(raise)}.`
        : help.months === 0 ? `Nearest help for ${city}: ${help.name}, in reach this month.` : `Nearest help for ${city}: ${help.name}, ${monthsWord(help.months)} by ${help.rail ? 'rail' : 'road'}.`;
      out.unshift({ case: 'open', region: seat.id, by: sea.nat, reach: [seat.id], help, raise, lines: [`${landingWords(g, sea, city)}, and ${seatHeld(sea)}.`, `${seatEnds(sea, city)}.`, s3], hand: help ? handLine(g, help, seat, 'empty') : '' });
    }
  } catch { /* a campaign whose rules give no such reading */ }
  // Home ground still in enemy hands with no troops in it (b385; the UI director's words, section 1): two sentences,
  // the first bold, and the cure: "Buffalo, on your home ground, is still in Canadian hands, with no troops in it.
  // First Army at Pittsburgh can march in and take it back this month."
  empty.sort((a, b) => far(a.id) - far(b.id) || a.id - b.id);
  for (const r of empty) {
    if (!all) all = helpers(g, nat);
    let help = nearestHelp(g, nat, r.id, all, rails, true, kept);
    // (Release 2: nor is the army that holds the capital sent to take back empty ground while the city is in danger.)
    let stay = '';
    if (help && holdsTheSeat(g, nat, help, r, [], kept.sight(nat), roadOpen())) {
      stay = help.name;
      help = nearestHelp(g, nat, r.id, all.filter((h) => h.region !== cap), rails, true, kept);
    }
    const adj = g.nations[r.ctrl]?.adj ?? 'enemy';
    const s1 = `${r.name}, on your home ground, is still in ${adj} hands, with no troops in it.`;
    const who = help ? `${help.name[0].toUpperCase()}${help.name.slice(1)}` : '';
    const s3 = !help ? (stay ? `No other army of yours can reach it: ${stay} must hold your capital. A new corps takes ${monthsWord(raise)}.` : `No army of yours can reach it. A new corps takes ${monthsWord(raise)}.`)
      : help.months === 0 ? `${who} can march in and take it back this month.`
      : `${who} can march in and take it back in ${monthsWord(help.months)}, by ${help.rail ? 'rail' : 'road'}.`;
    const hand = help ? handLine(g, help, r, 'empty') : '';
    out.push({ case: 'empty', region: r.id, by: r.ctrl, reach: [], help, raise, lines: [s1, '', s3], hand });
  }
  return out;
}

/** One town of an enemy's where his own guns and engineers are left alone round it (ruling 211(a); the tray's row, 84.2.6). */
export interface GunsAlone {
  region: number;
  /** 'guns', 'engineers' or 'guns and engineers'. */
  what: string;
  /** Whether infantry or tanks of his can reach them this month: the row is red only then. */
  red: boolean;
  /** The fighting corps of his that can reach them this month, the nearest army's first (what a press picks up), and where they stand. */
  help: number[];
  from: number;
  line: string;
}

/**
 * The towns of an enemy's round which his own corps are guns and engineers alone: the siege is raised at the
 * holder's next month unless a fighting corps joins them. The row is red while infantry or tanks of his can reach
 * them this month, and plain where none can (the design director's ruling of 17 November 2026; the UI director's words).
 */
export function gunsAlone(g: Game, nat: string | null = g.human): GunsAlone[] {
  if (!nat || !gunsRule(g) || !siegeRules(g)) return [];
  const out: GunsAlone[] = [];
  let fighters: Corps[] | null = null;
  for (const r of g.regions) {
    if (allied(g, nat, r.ctrl) || !besieged(g, r)) continue;
    const round = r.units.filter((c) => !c.dead && c.kind !== 'fort' && allied(g, c.nat, nat));
    if (!round.length || round.some(fights) || !round.some((c) => armyOf(c) === nat)) continue;
    const what = round.every((c) => c.kind === 'eng') ? 'engineers' : round.some((c) => c.kind === 'eng') ? 'guns and engineers' : 'guns';
    if (!fighters) fighters = g.corps.filter((c) => !c.dead && armyOf(c) === nat && fights(c) && !c.hold && c.town === undefined && c.leave === undefined && c.ap > 0);
    const can = current(g) === nat ? fighters.filter((c) => reach(g, c).has(r.id)) : [];
    const red = can.length > 0;
    // (A press picks up the corps of one army: the one that stands nearest, and of two as near the larger.)
    const at = can.length ? [...new Set(can.map((c) => c.reg))].sort((a, b) => Number(!r.nb.includes(a)) - Number(!r.nb.includes(b)) || can.filter((c) => c.reg === b).length - can.filter((c) => c.reg === a).length || a - b)[0] : -1;
    const town = townName(r);
    out.push({ region: r.id, what, red, help: can.filter((c) => c.reg === at).map((c) => c.id), from: at, line: red ? `Only ${what} are left round ${town}: send infantry or tanks this month, or the siege is raised.`
      : `Only ${what} are left round ${town}. No infantry or tanks of yours can reach them this month: the siege will be raised.` });
  }
  return out;
}

// ---- How near a country is to asking for terms (ruling 196(h); the UI director's sheet 25, box 5) -----------------

/** One condition of a country's terms as a card says it: met or not, and no figure. */
export interface TermsRow { text: string; met: boolean }
export interface TermsCard { label: string; rows: TermsRow[]; then: string | null }

/**
 * The two conditions on which a country with a row of terms asks for them (game.ts termsOf), as both interfaces say
 * them under the bar that shows how much fight it has left: a label, a line for each condition, and what follows.
 * A condition is met or not yet: no share of the home ground and no count of privation is printed, so the lines
 * give away nothing the bar does not. To another country's player, the month both hold: "Japan asks for terms as
 * next month opens." Its own player is spared the rule and reads them as the measure of his war: the label says
 * what the country would do led by the computer, and the last line that he decides when he is beaten. Null for a
 * country with no row, and for one at peace or fallen.
 */
export function termsCard(g: Game, nat: string, reader: string | null = g.human): TermsCard | null {
  const n = g.nations[nat], t = n?.alive && n.atWar.length ? termsOf(g, nat) : null;
  if (!t) return null;
  const own = reader === nat;
  return {
    label: own ? `Led by the computer, ${theName(n)} would ask for terms when both hold` : 'It asks for terms when both hold',
    rows: [
      { text: `The war has reached ${own ? 'your' : 'its'} home ground`, met: t.ground },
      { text: `${own ? 'Your' : 'Its'} people can bear no more`, met: t.privation },
    ],
    then: own ? 'You decide when you are beaten.' : t.ground && t.privation ? `${theName(n, true)} asks for terms as next month opens.` : null,
  };
}

/**
 * The landing card's row for a place whose holding would bring the war to a country's home ground (ruling 196, the
 * planner's third line; sheet 25, box 5, point 7): a row of ONCE IT IS YOURS under the key "Holding it", shown only
 * where holding the place would make the first condition hold (Okinawa; not Iwo Jima alone, and Iwo Jima once
 * Karafuto is held). Its bracket says what is still wanted, or that nothing is. Null anywhere else, once the
 * condition holds already, and against a player's own country, which asks for no terms.
 */
export function warHome(g: Game, by: string, r: Region): { nat: string; key: string; text: string; note: string } | null {
  const nat = r.owner, n = g.nations[nat];
  if (!RES.will.terms?.[nat] || !n?.alive || nat === g.human || r.overseas || !atWar(g, by, nat) || atWar(g, nat, r.ctrl)) return null;
  const t = termsOf(g, nat);
  if (!t || t.ground || homeTaken(g, nat, r) < t.share - 1e-9) return null;
  return { nat, key: 'Holding it', text: `brings the war to ${theName(n)}'s home ground`, note: `${theName(n, true)} asks for terms ${t.privation ? 'as the next month opens' : 'when its people can bear no more'}` };
}
