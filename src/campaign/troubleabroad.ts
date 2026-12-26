// Trouble away from home (release 2; the campaign playtest of 24 December 2026, find 7).
//
// The home alarms stop at the player's frontier (danger.ts homeAlarms, alarms.ts). In April 1940 three British corps
// thrown out of Brussels stood at Calais at 55% of their strength, and the chief's list said "47 TOWNS CAN BUILD"; Cairo,
// a town Britain's campaign asks for, had Italians two marches off and no word. Two readings for that list:
//   cornered     his corps abroad, beaten or under half strength, with the enemy beside them and nowhere to fall back;
//   goalThreats  the towns his campaign's goals name, away from home, that an enemy army besieges or can come to;
//   homeGoalThreats  those of them on his home ground that an enemy army stands beside.
//   cityThreats  (25 December 2026) his own cities overseas that no goal names, read the same way by land.
// Both are the map as it stands and only what his own side can see (his sightOf). Nothing is written, no dice are thrown
// and no computer country reads it: only the bridge imports this file.
import { turnToDate } from '../core/ticket';
import { corpsWord, threatTo } from './alarms';
import { SIZE_FEW, fleetKnown } from './carriers';
import { armyCard } from './armies';
import { aAn } from './articles';
import { enemyWords, helpTo } from './danger';
import { abroad } from './exile';
import { allied, atWar, men, placed, placeName, theName } from './game';
import { GOAL_KEYS, GOAL_NAME, goalOf, goalState } from './goals';
import { sightOf } from './intel';
import { fits, islandOf } from './islands';
import { armyOf } from './joint';
import { fleetToHold, foesFound, seaHold } from './lanesea';
import { NAVY, atSea, canShip, closedTo, fleetName, fleetReach, inPassage, liftLeft, sailWay, seaReading, seasBetween, surfaceShips, whyNotQuay, whyNotShip } from './navy';
import { seaWhat, seaWhere } from './sea-words';
import { emptyRoadTo, openRoadTo, type OpenRoad } from './seat';
import { besieged, besiegerOf, fieldCtrl } from './siege';
import { townName } from './towns';
import type { Corps, Fleet, Game, Region } from './types';

/** A corps' strength as a share of what it can hold: a detachment at its full quarter of a division is at 1. */
export const ofFull = (c: Corps): number => c.str / Math.max(0.01, c.full ?? 1);
const weight = (cs: Corps[]): number => cs.reduce((sum, c) => sum + c.divs * c.str, 0);

/** Friendly ground of this many provinces or fewer, with no road home and the enemy beside it, is nowhere to fall back to. */
const POCKET = 3;

/** His corps in one province abroad with nowhere to fall back to. */
export interface Cornered {
  region: number;
  corps: Corps[];
  /** The province has a coast: their backs are to the sea. */
  sea: boolean;
  /** How many of them his ships can take off this month, and to which port of his (none: 0 and -1). */
  ships: number;
  port: number;
}

/**
 * A corps under this share of its strength, with no ship to take it off, is past any order of his: it has no row. (The
 * campaign playtest of 25 December 2026: the same three garrisons at Palu, at 3 to 10% of their strength, stood on the
 * chief's list twenty months running with "No ship of yours can take them off".)
 */
const BEYOND_HELP = 0.15;

/**
 * (Find 7.) His corps outside his home ground that were beaten since his last month opened, or stand under half strength,
 * with an enemy army he can see in their province or beside it, and no friendly land behind them: all they can walk to is
 * three provinces or fewer, none of them his home. The province with the most of them first.
 *
 * (The Pacific playtest by hand of 25 December 2026, mend 6: "7, then 11 CORPS WITH BACKS TO THE SEA ... take them off
 * by sea" stood on Japan's list while that army, landed at Lingayen as the landing card advised, was besieging Manila.
 * Two things were misread. Half strength is half of what the formation can hold, `full`: a detachment whose whole
 * strength is a quarter of a division stood "at 24% of its strength" at full strength, `ofFull`. And an army that
 * outweighs every enemy army he can see in its province and beside it is not cornered, beaten in its last attack or
 * not: it is the one attacking. All his side's corps in the field there are weighed against all of those.)
 */
export function cornered(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): Cornered[] {
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  // (Beaten: on the side that lost a battle of this month or the last. The report keeps the corps' names.)
  const beaten = new Set<string>();
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn >= g.turn - 1; i--) {
    const b = g.reports[i];
    for (const u of b.taken || b.siege ? b.defenders : b.attackers) if (u.nat === nat && !u.guard && u.fate !== 'yielded') beaten.add(u.name);
  }
  const home = (r: Region): boolean => r.owner === nat && !abroad(g, nat, r);
  const at = new Map<number, Corps[]>();
  for (const c of g.corps) {
    if (c.dead || c.nat !== nat || c.kind === 'fort' || c.leave !== undefined || home(g.regions[c.reg]) || (ofFull(c) >= 0.5 && !beaten.has(c.name))) continue;
    const r = g.regions[c.reg];
    if (r.units.includes(c) || r.garr?.includes(c)) at.set(c.reg, [...(at.get(c.reg) ?? []), c]);
  }
  const foe = threatTo(g, nat), out: Cornered[] = [];
  for (const [id, corps] of at) {
    const r = g.regions[id];
    if (!r.units.some(foe) && !r.nb.some((j) => seen[j] && g.regions[j].units.some(foe))) continue;
    const ours = weight(r.units.filter((c) => !c.dead && c.kind !== 'fort' && allied(g, nat, c.nat)));
    const theirs = weight(r.units.filter(foe)) + r.nb.reduce((sum, j) => sum + (seen[j] ? weight(g.regions[j].units.filter(foe)) : 0), 0);
    if (ours > theirs) continue;
    const walk = [id];
    for (let i = 0; i < walk.length && walk.length <= POCKET; i++) for (const j of g.regions[walk[i]].nb) if (!walk.includes(j) && allied(g, nat, fieldCtrl(g, g.regions[j]))) walk.push(j);
    if (walk.length > POCKET || walk.some((j) => home(g.regions[j]))) continue;
    out.push({ region: id, corps, sea: r.seas.length > 0, ships: 0, port: -1 });
  }
  out.sort((a, b) => b.corps.length - a.corps.length || a.region - b.region);
  // The way out over the sea, by the rules the BY SEA order goes by: to the nearest of his home ports that will take them.
  for (const x of out) { const off = shipsOff(g, nat, g.regions[x.region], x.corps, (r) => home(r) && r.ctrl === nat); x.ships = off.ships; x.port = off.port; }
  return out.filter((x) => x.ships > 0 || x.corps.some((c) => c.str >= BEYOND_HELP));
}

/**
 * How many of these corps of his, standing in one place, his ships can take off it this month, and to which port: the
 * nearest that `may` name and that will take them, by the rules the BY SEA order goes by. None: 0 and -1.
 */
export function shipsOff(g: Game, nat: string, from: Region, corps: Corps[], may: (r: Region) => boolean): { ships: number; port: number } {
  const room = from.port ? liftLeft(g, nat) : 0;
  if (room < 1) return { ships: 0, port: -1 };
  const far = (r: Region): number => Math.hypot(r.x - from.x, r.y - from.y);
  const ports = g.regions.filter((r) => r.port && may(r)).sort((a, b) => far(a) - far(b)).slice(0, 4);
  return seaReading(g, () => {
    for (const p of ports) {
      const can = corps.filter((c) => canShip(g, c, p)).length;
      if (can) return { ships: Math.min(can, room), port: p.id };
    }
    return { ships: 0, port: -1 };
  });
}

/** A town his campaign asks for, away from his home ground, with an enemy army at it or able to come to it. */
export interface GoalThreat {
  region: number;
  town: string;
  /** 'siege': the enemy is round it. 'beside': in a province next to it. 'road': two marches off, and stronger than all on the road. 'far': three, and nobody on the road. 'sea': he can come to it over the sea (seaThreat). */
  how: 'siege' | 'beside' | 'road' | 'far' | 'sea';
  by: string;
  from: number;
  road: OpenRoad | null;
  /** It is under his own flag (else an ally's). */
  mine: boolean;
  /** The goal that asks for it: "your short campaign, Alone". */
  goal: string;
  /** From the sea: the enemy fleet seen off it (its id), or -1 where the sign is the island he took, which `from` names. */
  fleet?: number;
  /** 'beside': the other enemy armies he can see beside it, the heavier first (`by` at `from` is the heaviest of all). */
  also?: { by: string; from: number }[];
}

/** An island the enemy took within this many months is a sign that he is coming on over the sea. */
const TAKEN_LATELY = 3;

/**
 * (The Pacific playtest of 24 December 2026, find J41: Saipan, one of the four towns of Japan's long campaign, fell with
 * no warning, since no road leads to an island.) How an enemy can come to a coast over the sea, by what his own side
 * sees: a fleet of more than a few ships seen at sea off it, with fewer of his side's there to meet it; or an island one
 * sea away at most, with a harbour to sail from, that the enemy has taken lately. Null for neither. What a fleet carries
 * is not seen, so nothing here says that troops are aboard.
 */
function seaThreat(g: Game, nat: string, r: Region): { by: string; from: number; fleet: number } | null {
  let fleet: Fleet | null = null;
  for (const z of r.seas) {
    let ours = 0;
    for (const f of g.fleets) if (f.zone === z && atSea(f) && !inPassage(f) && allied(g, nat, f.nat)) ours += surfaceShips(f);
    for (const f of g.fleets) {
      if (f.zone !== z || !atSea(f) || inPassage(f) || !atWar(g, nat, f.nat)) continue;
      const n = surfaceShips(f);
      if (n > SIZE_FEW && n > ours && (!fleet || n > surfaceShips(fleet)) && fleetKnown(g, f, nat) !== 'none') fleet = f;
    }
  }
  if (fleet) return { by: fleet.nat, from: r.id, fleet: fleet.id };
  const near = new Set(r.seas.flatMap((z) => [z, ...g.seas[z].adj.filter((j) => g.gates.every((x) => !((x.a === z && x.b === j) || (x.a === j && x.b === z))))]));
  let isle: Region | null = null;
  for (const j of g.regions) if (j.port && j.prev && j.since >= g.turn - TAKEN_LATELY && j.id !== r.id && atWar(g, nat, j.ctrl) && (!j.nb.length || islandOf(g, j)) && j.seas.some((z) => near.has(z)) && (!isle || j.since > isle.since)) isle = j;
  return isle ? { by: isle.ctrl, from: isle.id, fleet: -1 } : null;
}

/**
 * (Find 7.) The towns the goals still open to him name, held by his side, that an enemy army he can see besieges, stands
 * beside, or could reach in two marches with the road open (seat.ts, the capital's own reading), in three with nobody on it, or can come to over
 * the sea (seaThreat). His home ground is the home alarms', but for an island of it that no road leads to: those read
 * the roads alone. The besieged first, then the nearest enemy, and those threatened from the sea last.
 */
export function goalThreats(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): GoalThreat[] {
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  const foe = threatTo(g, nat), out: GoalThreat[] = [];
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined;
    for (const name of [...(goal?.hold ?? []), ...(goal?.own ?? [])]) {
      const r = g.byName[name];
      if (!goal || !r || out.some((x) => x.region === r.id) || (r.owner === nat && !abroad(g, nat, r) && r.nb.length > 0) || !allied(g, nat, r.ctrl)) continue;
      const base = { region: r.id, town: townName(r), mine: r.ctrl === nat, goal: `your ${GOAL_NAME[key]}, ${goal.title}` };
      const land = landThreat(g, nat, r, seen, foe);
      if (land) { out.push({ ...base, ...land }); continue; }
      const far = emptyRoadTo(g, nat, r, seen);
      if (far) { out.push({ ...base, how: 'far', by: far.by, from: far.from, road: far }); continue; }
      const sea = seaThreat(g, nat, r);
      if (sea) out.push({ ...base, how: 'sea', ...sea, road: null });
    }
  }
  return out.sort((a, b) => HOW_ORDER[a.how] - HOW_ORDER[b.how]);
}

/**
 * (The newcomer's night of 26 December 2026, a player's China: Changsha, one of the three towns of its short campaign, stood
 * with a third of a division beside 2.7 Japanese ones, five Chinese corps next door at Nanchang, and fell in April 1941 without a
 * word: the tray's alarms name three places, and the reading above leaves his home ground to them.) The towns on his home
 * ground that his open goals name, with an enemy army he can see beside them. The capital has warnings of its own, and a
 * town under siege the sieges' row.
 */
export function homeGoalThreats(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): GoalThreat[] {
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  const foe = threatTo(g, nat), out: GoalThreat[] = [];
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined;
    for (const name of [...(goal?.hold ?? []), ...(goal?.own ?? [])]) {
      const r = g.byName[name];
      if (!goal || !r || r.id === n.capital || out.some((x) => x.region === r.id) || r.owner !== nat || r.ctrl !== nat || abroad(g, nat, r) || !r.nb.length) continue;
      const land = landThreat(g, nat, r, seen, foe);
      if (land?.how === 'beside') out.push({ region: r.id, town: townName(r), mine: true, goal: `your ${GOAL_NAME[key]}, ${goal.title}`, ...land });
    }
  }
  return out;
}

const HOW_ORDER = { siege: 0, beside: 1, road: 2, far: 3, sea: 4 };

/**
 * How an enemy army he can see threatens a town by land: round it, beside it, or two marches off with the road open.
 * Null for none. Beside it, every army is kept, the heaviest first (the Pacific playtest of 25 December 2026, on this
 * row: "2 Japanese corps stand at Bataan" with six beside the city, the four at Lingayen unsaid, two months before
 * Manila fell).
 */
function landThreat(g: Game, nat: string, r: Region, seen: Uint8Array, foe: (u: Corps) => boolean): Pick<GoalThreat, 'how' | 'by' | 'from' | 'road' | 'also'> | null {
  const ring = seen[r.id] && besieged(g, r) ? besiegerOf(g, r) : null;
  if (ring) return { how: 'siege', by: ring, from: r.id, road: null };
  const beside: { by: string; from: number; weight: number }[] = [];
  for (const j of r.nb) {
    if (!seen[j]) continue;
    const w = new Map<string, number>();
    for (const u of g.regions[j].units) if (foe(u)) w.set(armyOf(u), (w.get(armyOf(u)) ?? 0) + u.divs * u.str);
    for (const [who, weight] of w) if (weight > 0) beside.push({ by: who, from: j, weight });
  }
  if (beside.length) {
    // (the heaviest first, as the row always named it; a tie as the provinces are listed, as before)
    const [first, ...rest] = beside.map((x, i) => ({ ...x, i })).sort((a, b) => b.weight - a.weight || a.i - b.i);
    return { how: 'beside', by: first.by, from: first.from, road: null, ...(rest.length ? { also: rest.map((x) => ({ by: x.by, from: x.from })) } : {}) };
  }
  const road = openRoadTo(g, nat, r, seen);
  return road ? { how: 'road', by: road.by, from: road.from, road } : null;
}

/**
 * (The Pacific playtest by hand of 25 December 2026, mend 3: America's chair, Japan ashore at Lingayen since January
 * 1941 with eight corps beside Manila, and for two months no row said so; the list led with an objective in France.
 * The home alarms leave out ground overseas, and Manila is no goal's town.) His own cities overseas, held by his side,
 * that an enemy army he can see besieges, stands beside, or could reach in two marches with the road open: the same
 * three readings as for a goal's town, of the same map. A city an open goal names is that reading's and is not said
 * twice; a coming over the sea is the coast watch's. `goal` is empty. The besieged first, then the nearest enemy.
 */
export function cityThreats(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): GoalThreat[] {
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  const asked = new Set<number>();
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined;
    for (const name of [...(goal?.hold ?? []), ...(goal?.own ?? [])]) { const r = g.byName[name]; if (r) asked.add(r.id); }
  }
  const foe = threatTo(g, nat), out: GoalThreat[] = [];
  for (const r of g.regions) {
    if (r.owner !== nat || !r.overseas || r.terrain !== 'urban' || asked.has(r.id) || !allied(g, nat, r.ctrl)) continue;
    const land = landThreat(g, nat, r, seen, foe);
    if (land) out.push({ region: r.id, town: townName(r), mine: r.ctrl === nat, goal: '', ...land });
  }
  return out.sort((a, b) => HOW_ORDER[a.how] - HOW_ORDER[b.how] || a.region - b.region);
}

/** Why a threatened town matters to him: the goal that asks for it, or that it is a city of his own overseas (`cityThreats`). */
export const threatWhy = (x: GoalThreat): string => (x.goal ? `${x.town} is a town ${x.goal}, asks for.` : `${x.town} is one of your own cities overseas.`);

/** The nearest army that can come to a threatened town, as a row says it (helpTo); "best", where a nearer one would lay its own place open. `more`: troops of his stand in the town already. */
export function helpWords(help: ReturnType<typeof helpTo>, more: boolean): string {
  if (!help) return `No ${more ? 'other ' : ''}army of yours can come by road or rail.`;
  return `${help.past ? 'Best' : 'Nearest'} ${more ? 'other ' : ''}help: ${help.name}, ${help.months === 0 ? 'in reach this month' : `${help.months} ${help.months === 1 ? 'month' : 'months'} by ${help.rail ? 'rail' : 'road'}`}.`;
}

/** What a threat to a goal town says: who and how far, which goal asks for it, and what of his can come. */
export function goalThreatWords(g: Game, nat: string, x: GoalThreat, seen?: Uint8Array): string {
  if (x.how === 'sea') return seaThreatWords(g, nat, x, seen);
  const { who, many } = enemyWords(g, x.from, x.by, nat, false, seen), at = g.regions[x.from].name, it = many ? 'they' : 'it';
  const where = x.how === 'siege' ? `${who} ${many ? 'are' : 'is'} round ${x.town}.`
    : x.how === 'beside' && x.also?.length ? besideAll(g, nat, x, seen)
    : x.how === 'beside' ? `${who} ${many ? 'stand' : 'stands'} at ${at}, beside ${x.town}, and can attack it next month.`
    : x.how === 'far' ? `${who} ${many ? 'stand' : 'stands'} at ${at}, three marches from ${x.town}, and nobody of your side stands on the road between. ${many ? 'They' : 'It'} could be at the town next month${x.road!.bare ? ', and nobody stands in it' : ''}.`
    : `${who} ${many ? 'stand' : 'stands'} at ${at}, two marches from ${x.town}. Next month ${it} can reach the town: ${x.road!.bare ? 'nobody stands in it' : `${it} ${many ? 'are' : 'is'} stronger than all your side has on the road and in the town`}.`;
  const r = g.regions[x.region], own = [...r.units, ...(r.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort'), there = own.length;
  // (Changsha, April 1941: "You have 2 corps in it", which were a third of a division between them.)
  const thin = own.reduce((sum, c) => sum + c.divs * c.str, 0) < 0.75 ? ', less than one division in all' : '';
  // (Never the troops already on that road, whose leaving would open it wider: danger.ts says the same of the capital's.)
  const help = helpTo(g, nat, x.region, x.road ? [x.region, x.road.via] : [x.region], seen);
  const can = helpWords(help, there > 0);
  // (Where no army of his can march or ride there within the month, the sea is said: it is the way to a city overseas.
  // And his allies next door, who are then all the help at hand.)
  const lone = !help || help.months > 1;
  const sea = lone ? seaHelpWords(g, nat, r) : '', friends = lone ? friendsBeside(g, nat, r) : '';
  return `${where} ${threatWhy(x)} ${there ? `You have ${corpsWord(there)} in it${thin}.` : 'You have no corps in it.'}${friends ? ` ${friends}` : ''} ${can}${sea ? ` ${sea}` : ''}`;
}

const listed = (xs: string[], last = 'and'): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} ${last} ${xs[xs.length - 1]}`);
/** "A Japanese corps" as it stands inside a sentence. */
const inside = (who: string): string => who.replace(/^An? /, (m) => m.toLowerCase());

/**
 * Every enemy army he can see beside a town, where there is more than one: each as far as the fog shows it (enemyWords),
 * with the count of them all where each one's is seen.
 */
function besideAll(g: Game, nat: string, x: GoalThreat, seen?: Uint8Array): string {
  const all = [{ by: x.by, from: x.from }, ...(x.also ?? [])];
  const said = all.map((a) => `${inside(enemyWords(g, a.from, a.by, nat, false, seen).who)} at ${g.regions[a.from].name}`);
  const counts = all.map((a) => armyCard(g, a.from, a.by, nat, false, seen)?.corpsCount ?? 0), sum = counts.reduce((n, c) => n + c, 0);
  return `Beside ${x.town} stand ${listed(said)}${counts.every((c) => c > 0) ? `: ${sum} corps in all` : ''}. They can attack it next month.`;
}

/** His allies' corps in the field of the provinces beside a town, on ground his side holds: "On your side next door: a New Zealand corps at Legaspi." Empty for none. */
function friendsBeside(g: Game, nat: string, r: Region): string {
  const said: string[] = [];
  for (const j of r.nb) {
    const p = g.regions[j];
    if (!allied(g, nat, p.ctrl)) continue;
    const by = new Map<string, number>();
    for (const c of p.units) { const a = armyOf(c); if (!c.dead && c.kind !== 'fort' && a !== nat && allied(g, nat, a)) by.set(a, (by.get(a) ?? 0) + 1); }
    for (const [a, n] of by) { const adj = g.nations[a]?.adj; if (adj) said.push(`${n === 1 ? `${aAn(adj)} ${adj} corps` : `${n} ${adj} corps`} at ${p.name}`); }
  }
  return said.length ? `On your side next door: ${listed(said)}.` : '';
}

/** A harbour from which corps of his can sail to a town this month: which of them, the one with the most men first, and how many seas off. */
export interface SeaHelper { port: Region; corps: Corps[]; seas: number }
/**
 * Those harbours, the one whose strongest corps has the most men first, then the shortest way; and, where there is none,
 * whether his corps at a harbour stand too far off or behind a sea the enemy holds. Asked as if shipping were left,
 * which is counted once for them all (liftLeft).
 */
export function seaHelpers(g: Game, nat: string, r: Region): { from: SeaHelper[]; far: boolean; between: boolean } {
  return seaReading(g, () => {
    const ports = new Map<number, Corps[]>();
    for (const c of g.corps) {
      const p = g.regions[c.reg];
      if (c.dead || c.nat !== nat || c.kind === 'fort' || c.town !== undefined || c.reg === r.id || !p?.port || !p.units.includes(c)) continue;
      const cs = ports.get(p.id);
      if (cs) cs.push(c); else ports.set(p.id, [c]);
    }
    let far = false, between = false;
    const from: SeaHelper[] = [];
    for (const [id, cs] of ports) {
      const p = g.regions[id], way = sailWay(g, nat, p, r);
      if (!way) { if (seasBetween(g, nat, p, r)) far = true; else between = true; continue; }
      let can = cs.filter((c) => whyNotQuay(g, c, r, true) === null).sort((a, b) => men(b) - men(a) || a.id - b.id);
      // (Played on 25 December 2026: the row named Guam, whose corps "is the island's only corps, at 5% strength",
      // before San Francisco's armour at 88%. An island keeps its last corps: the weakest there is not offered.)
      const holds = islandOf(g, p) ? [...p.units, ...(p.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort').length : Infinity;
      if (can.length >= holds) can = can.slice(0, Math.max(0, holds - 1));
      if (can.length) from.push({ port: p, corps: can, seas: way.length });
    }
    // (the harbours whose strongest corps has the most men first, then the shortest way: the same playtest)
    from.sort((a, b) => men(b.corps[0]) - men(a.corps[0]) || a.seas - b.seas || b.corps.length - a.corps.length);
    return { from, far, between };
  });
}

/** Whether these corps find room on that quay together: whyNotQuay asks it of one corps at a time (islands.ts `fits`, five of a side, or an island's own room in men). */
export const seaRoom = (g: Game, nat: string, r: Region, going: readonly Corps[]): boolean => fits(g, r, nat, going, { rows: placed(g, r, nat).length });

/**
 * Whether more of his troops can come to a harbour town by sea this month (the Pacific playtest of 25 December 2026, on
 * the row of a city overseas: "the sea decides Manila, and the row says only: No other army of yours can come by road
 * or rail"; by hand, corps shipped from San Francisco and Pearl Harbor held the city). Asked of the ship move's own
 * rules (navy.ts whyNotQuay, sailWay), so the row and the order agree: how many of his corps that stand ready at a
 * harbour within a month's sailing his shipping can still bring, and from where; or why none comes. Where the enemy
 * holds every sea off the town, a fleet of his that could open one is named only if every ship there is identified
 * (lanesea.ts), as on the OIL page. Empty for a town with no port.
 */
export function seaHelpWords(g: Game, nat: string, r: Region): string {
  if (!r.port || (g.nations[nat]?.sealift ?? 0) <= 0) return '';
  return seaReading(g, () => {
    const town = townName(r), lift = liftLeft(g, nat);
    const shut = r.seas.length > 0 && r.seas.every((z) => closedTo(g, z, nat));
    if (shut) {
      // (the sea off it that takes the least to open)
      const z = [...r.seas].sort((a, b) => seaHold(g, a, nat).foe - seaHold(g, b, nat).foe)[0], sea = seaWhat(g.seas[z].name);
      const f = foesFound(g, z, nat).whole ? fleetToHold(g, nat, z, seaHold(g, z, nat))?.fleet ?? null : null;
      // (Played on 25 December 2026, America, Manila: "a fleet on patrol in it counts" is true, "but no fleet of
      // America's reaches the Luzon Sea from Pearl Harbor. What opens it is moving a fleet's base to Manila, which the
      // game allows while the sea is closed". Where none of his fleets reaches that sea from its base, that is said.)
      const reaches = g.fleets.some((x) => x.nat === nat && surfaceShips(x) > 0 && !inPassage(x) && fleetReach(g, x).includes(z));
      return `The enemy holds ${sea}, off ${town}: no troops reach it by ship until that sea is opened. ${f ? `${fleetName(f).replace(/^t/, 'T')} at ${placeName(f.port)} is strong enough to open it on patrol there` : `It opens when the enemy there is less than ${NAVY.closed.ratio === 2 ? 'twice' : `${NAVY.closed.ratio} times`} as strong as your ships and aircraft over it: ${reaches ? 'a fleet on patrol in it counts, and will have to fight for it' : `none of your fleets reaches it from its base, and one based at ${town} would`}`}.`;
    }
    const { from, far, between } = seaHelpers(g, nat, r);
    const could = from.reduce((n, x) => n + x.corps.length, 0);
    if (could && lift < 1) return `All your shipping is in use this month, so no more comes by sea.`;
    if (could) {
      const going: Corps[] = [];
      for (const c of from.flatMap((x) => x.corps)) if (going.length < lift && seaRoom(g, nat, r, [...going, c])) going.push(c);
      const n = Math.max(1, going.length), names = from.slice(0, 2).map((x) => placeName(x.port.name));
      return `By sea, your ships can bring ${corpsWord(n)} more this month, from ${listed(names, 'or')}${from.length > 2 ? ' among others' : ''}.`;
    }
    return far ? `No corps of yours stands ready at a harbour within a month's sailing of it.`
      : between ? `The enemy holds the sea between it and your corps that stand ready at a harbour.`
      : `No corps of yours stands ready at a harbour to sail for it this month.`;
  });
}

/** The same for a town he can come to over the sea: what was seen, which goal asks for the town, who is in it, and how more can get there. */
function seaThreatWords(g: Game, nat: string, x: GoalThreat, seen?: Uint8Array): string {
  const r = g.regions[x.region], isle = g.regions[x.from], f = g.fleets.find((y) => y.id === x.fleet);
  const known = !!f && fleetKnown(g, f, nat) === 'exact';
  const sign = f ? `${known ? `The ${f.name}, ${surfaceShips(f)} ${g.nations[f.nat].adj} ships,` : `An enemy fleet, ${g.nations[f.nat].adj},`} stands ${seaWhere(g.seas[f.zone].name)}, off ${x.town}, and your side has fewer ships there to meet it.`
    : `${theName(g.nations[x.by], true)} took ${placeName(isle.name)} in ${turnToDate(isle.since).label}, ${isle.seas.some((z) => r.seas.includes(z)) ? 'on the same sea as' : 'one sea from'} ${x.town}.`;
  const there = [...r.units, ...(r.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort').length, lift = liftLeft(g, nat);
  const help = r.nb.length ? helpTo(g, nat, x.region, [x.region], seen) : null;
  const can = help ? helpWords(help, there > 0)
    : r.port ? `More can come only by sea: ${lift ? `your ships can still carry ${lift} corps this month` : 'all your shipping is in use this month'}.` : 'No army of yours can come by road or rail.';
  return `${sign} Troops can come ashore there from the sea. ${x.town} is a town ${x.goal}, asks for. ${there ? `You have ${corpsWord(there)} in it.` : 'You have no corps in it.'} ${can}`;
}
