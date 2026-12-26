// Trouble away from home (release 2; the campaign playtest of 24 December 2026, find 7).
//
// The home alarms stop at the player's frontier (danger.ts homeAlarms, alarms.ts). In April 1940 three British corps
// thrown out of Brussels stood at Calais at 55% of their strength, and the chief's list said "47 TOWNS CAN BUILD"; Cairo,
// a town Britain's campaign asks for, had Italians two marches off and no word. Two readings for that list:
//   cornered     his corps abroad, beaten or under half strength, with the enemy beside them and nowhere to fall back;
//   goalThreats  the towns his campaign's goals name, away from home, that an enemy army besieges or can come to.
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
import { emptyRoadTo, openRoadTo, type OpenRoad } from './seat';
import { besieged, besiegerOf, fieldCtrl } from './siege';
import { townName } from './towns';
import type { Corps, Fleet, Game, Region } from './types';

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
    if (c.dead || c.nat !== nat || c.kind === 'fort' || c.leave !== undefined || home(g.regions[c.reg]) || (c.str >= 0.5 && !beaten.has(c.name))) continue;
    const r = g.regions[c.reg];
    if (r.units.includes(c) || r.garr?.includes(c)) at.set(c.reg, [...(at.get(c.reg) ?? []), c]);
  }
  const foe = threatTo(g, nat), out: Cornered[] = [];
  for (const [id, corps] of at) {
    const r = g.regions[id];
    if (!r.units.some(foe) && !r.nb.some((j) => seen[j] && g.regions[j].units.some(foe))) continue;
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
      const ring = seen[r.id] && besieged(g, r) ? besiegerOf(g, r) : null;
      if (ring) { out.push({ ...base, how: 'siege', by: ring, from: r.id, road: null }); continue; }
      let by = '', from = -1, most = 0;
      for (const j of r.nb) {
        if (!seen[j]) continue;
        const w = new Map<string, number>();
        for (const u of g.regions[j].units) if (foe(u)) w.set(armyOf(u), (w.get(armyOf(u)) ?? 0) + u.divs * u.str);
        for (const [who, weight] of w) if (weight > most) { most = weight; by = who; from = j; }
      }
      if (from >= 0) { out.push({ ...base, how: 'beside', by, from, road: null }); continue; }
      const road = openRoadTo(g, nat, r, seen);
      if (road) { out.push({ ...base, how: 'road', by: road.by, from: road.from, road }); continue; }
      const far = emptyRoadTo(g, nat, r, seen);
      if (far) { out.push({ ...base, how: 'far', by: far.by, from: far.from, road: far }); continue; }
      const sea = seaThreat(g, nat, r);
      if (sea) out.push({ ...base, how: 'sea', ...sea, road: null });
    }
  }
  const order = { siege: 0, beside: 1, road: 2, far: 3, sea: 4 };
  return out.sort((a, b) => order[a.how] - order[b.how]);
}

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
    : x.how === 'beside' ? `${who} ${many ? 'stand' : 'stands'} at ${at}, beside ${x.town}, and can attack it next month.`
    : x.how === 'far' ? `${who} ${many ? 'stand' : 'stands'} at ${at}, three marches from ${x.town}, and nobody of your side stands on the road between. ${many ? 'They' : 'It'} could be at the town next month${x.road!.bare ? ', and nobody stands in it' : ''}.`
    : `${who} ${many ? 'stand' : 'stands'} at ${at}, two marches from ${x.town}. Next month ${it} can reach the town: ${x.road!.bare ? 'nobody stands in it' : `${it} ${many ? 'are' : 'is'} stronger than all your side has on the road and in the town`}.`;
  const r = g.regions[x.region], there = [...r.units, ...(r.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort').length;
  // (Never the troops already on that road, whose leaving would open it wider: danger.ts says the same of the capital's.)
  const help = helpTo(g, nat, x.region, x.road ? [x.region, x.road.via] : [x.region], seen);
  return `${where} ${x.town} is a town ${x.goal}, asks for. ${there ? `You have ${corpsWord(there)} in it.` : 'You have no corps in it.'} ${helpWords(help, there > 0)}`;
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
