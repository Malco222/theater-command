// Trouble away from home (release 2; the campaign playtest of 24 December 2026, find 7).
//
// The home alarms stop at the player's frontier (danger.ts homeAlarms, alarms.ts). In April 1940 three British corps
// thrown out of Brussels stood at Calais at 55% of their strength, and the chief's list said "47 TOWNS CAN BUILD"; Cairo,
// a town Britain's campaign asks for, had Italians two marches off and no word. Two readings for that list:
//   cornered     his corps abroad, beaten or under half strength, with the enemy beside them and nowhere to fall back;
//   goalThreats  the towns his campaign's goals name, away from home, that an enemy army besieges or can come to.
//   cityThreats  (25 December 2026) his own cities overseas that no goal names, read the same way by land.
// Both are the map as it stands and only what his own side can see (his sightOf). Nothing is written, no dice are thrown
// and no computer country reads it: only the bridge imports this file.
import { turnToDate } from '../core/ticket';
import { corpsWord, threatTo } from './alarms';
import { SIZE_FEW, fleetKnown } from './carriers';
import { enemyWords, helpTo } from './danger';
import { abroad } from './exile';
import { allied, atWar, placeName, theName } from './game';
import { GOAL_KEYS, GOAL_NAME, goalOf, goalState } from './goals';
import { sightOf } from './intel';
import { islandOf } from './islands';
import { armyOf } from './joint';
import { atSea, inPassage, liftLeft, seaReading, surfaceShips, whyNotShip } from './navy';
import { seaWhere } from './sea-words';
import { openRoadTo, type OpenRoad } from './seat';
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
  return out;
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
      const can = corps.filter((c) => whyNotShip(g, c, p) === null).length;
      if (can) return { ships: Math.min(can, room), port: p.id };
    }
    return { ships: 0, port: -1 };
  });
}

/** A town his campaign asks for, away from his home ground, with an enemy army at it or able to come to it. */
export interface GoalThreat {
  region: number;
  town: string;
  /** 'siege': the enemy is round it. 'beside': in a province next to it. 'road': two marches off, and stronger than all on the road. 'sea': he can come to it over the sea (seaThreat). */
  how: 'siege' | 'beside' | 'road' | 'sea';
  by: string;
  from: number;
  road: OpenRoad | null;
  /** It is under his own flag (else an ally's). */
  mine: boolean;
  /** The goal that asks for it: "your short campaign, Alone". */
  goal: string;
  /** From the sea: the enemy fleet seen off it (its id), or -1 where the sign is the island he took, which `from` names. */
  fleet?: number;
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
 * beside, or could reach in two marches with the road open (seat.ts, the capital's own reading), or can come to over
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
      const sea = seaThreat(g, nat, r);
      if (sea) out.push({ ...base, how: 'sea', ...sea, road: null });
    }
  }
  return out.sort((a, b) => HOW_ORDER[a.how] - HOW_ORDER[b.how]);
}

const HOW_ORDER = { siege: 0, beside: 1, road: 2, sea: 3 };

/** How an enemy army he can see threatens a town by land: round it, beside it (the heaviest there), or two marches off with the road open. Null for none. */
function landThreat(g: Game, nat: string, r: Region, seen: Uint8Array, foe: (u: Corps) => boolean): Pick<GoalThreat, 'how' | 'by' | 'from' | 'road'> | null {
  const ring = seen[r.id] && besieged(g, r) ? besiegerOf(g, r) : null;
  if (ring) return { how: 'siege', by: ring, from: r.id, road: null };
  let by = '', from = -1, most = 0;
  for (const j of r.nb) {
    if (!seen[j]) continue;
    const w = new Map<string, number>();
    for (const u of g.regions[j].units) if (foe(u)) w.set(armyOf(u), (w.get(armyOf(u)) ?? 0) + u.divs * u.str);
    for (const [who, weight] of w) if (weight > most) { most = weight; by = who; from = j; }
  }
  if (from >= 0) return { how: 'beside', by, from, road: null };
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

/** What a threat to a goal town says: who and how far, which goal asks for it, and what of his can come. */
export function goalThreatWords(g: Game, nat: string, x: GoalThreat, seen?: Uint8Array): string {
  if (x.how === 'sea') return seaThreatWords(g, nat, x, seen);
  const { who, many } = enemyWords(g, x.from, x.by, nat, false, seen), at = g.regions[x.from].name, it = many ? 'they' : 'it';
  const where = x.how === 'siege' ? `${who} ${many ? 'are' : 'is'} round ${x.town}.`
    : x.how === 'beside' ? `${who} ${many ? 'stand' : 'stands'} at ${at}, beside ${x.town}, and can attack it next month.`
    : `${who} ${many ? 'stand' : 'stands'} at ${at}, two marches from ${x.town}. Next month ${it} can reach the town: ${x.road!.bare ? 'nobody stands in it' : `${it} ${many ? 'are' : 'is'} stronger than all your side has on the road and in the town`}.`;
  const r = g.regions[x.region], there = [...r.units, ...(r.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort').length;
  // (Never the troops already on that road, whose leaving would open it wider: danger.ts says the same of the capital's.)
  const help = helpTo(g, nat, x.region, x.road ? [x.region, x.road.via] : [x.region], seen);
  const can = !help ? `No ${there ? 'other ' : ''}army of yours can come by road or rail.` : `Nearest ${there ? 'other ' : ''}help: ${help.name}, ${help.months === 0 ? 'in reach this month' : `${help.months} ${help.months === 1 ? 'month' : 'months'} by ${help.rail ? 'rail' : 'road'}`}.`;
  return `${where} ${threatWhy(x)} ${there ? `You have ${corpsWord(there)} in it.` : 'You have no corps in it.'} ${can}`;
}

/** The same for a town he can come to over the sea: what was seen, which goal asks for the town, who is in it, and how more can get there. */
function seaThreatWords(g: Game, nat: string, x: GoalThreat, seen?: Uint8Array): string {
  const r = g.regions[x.region], isle = g.regions[x.from], f = g.fleets.find((y) => y.id === x.fleet);
  const known = !!f && fleetKnown(g, f, nat) === 'exact';
  const sign = f ? `${known ? `The ${f.name}, ${surfaceShips(f)} ${g.nations[f.nat].adj} ships,` : `An enemy fleet, ${g.nations[f.nat].adj},`} stands ${seaWhere(g.seas[f.zone].name)}, off ${x.town}, and your side has fewer ships there to meet it.`
    : `${theName(g.nations[x.by], true)} took ${placeName(isle.name)} in ${turnToDate(isle.since).label}, ${isle.seas.some((z) => r.seas.includes(z)) ? 'on the same sea as' : 'one sea from'} ${x.town}.`;
  const there = [...r.units, ...(r.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort').length, lift = liftLeft(g, nat);
  const help = r.nb.length ? helpTo(g, nat, x.region, [x.region], seen) : null;
  const can = help ? `Nearest ${there ? 'other ' : ''}help: ${help.name}, ${help.months === 0 ? 'in reach this month' : `${help.months} ${help.months === 1 ? 'month' : 'months'} by ${help.rail ? 'rail' : 'road'}`}.`
    : r.port ? `More can come only by sea: ${lift ? `your ships can still carry ${lift} corps this month` : 'all your shipping is in use this month'}.` : 'No army of yours can come by road or rail.';
  return `${sign} Troops can come ashore there from the sea. ${x.town} is a town ${x.goal}, asks for. ${there ? `You have ${corpsWord(there)} in it.` : 'You have no corps in it.'} ${can}`;
}
