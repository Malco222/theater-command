// Trouble away from home (release 2; the campaign playtest of 24 December 2026, find 7).
//
// The home alarms stop at the player's frontier (danger.ts homeAlarms, alarms.ts). In April 1940 three British corps
// thrown out of Brussels stood at Calais at 55% of their strength, and the chief's list said "47 TOWNS CAN BUILD"; Cairo,
// a town Britain's campaign asks for, had Italians two marches off and no word. Two readings for that list:
//   cornered     his corps abroad, beaten or under half strength, with the enemy beside them and nowhere to fall back;
//   goalThreats  the towns his campaign's goals name, away from home, that an enemy army besieges or can come to.
// Both are the map as it stands and only what his own side can see (his sightOf). Nothing is written, no dice are thrown
// and no computer country reads it: only the bridge imports this file.
import { corpsWord, threatTo } from './alarms';
import { enemyWords, helpTo } from './danger';
import { abroad } from './exile';
import { allied } from './game';
import { GOAL_KEYS, GOAL_NAME, goalOf, goalState } from './goals';
import { sightOf } from './intel';
import { armyOf } from './joint';
import { liftLeft, seaReading, whyNotShip } from './navy';
import { openRoadTo, type OpenRoad } from './seat';
import { besieged, besiegerOf, fieldCtrl } from './siege';
import { townName } from './towns';
import type { Corps, Game, Region } from './types';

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
  for (const x of out) {
    const from = g.regions[x.region], room = from.port ? liftLeft(g, nat) : 0;
    if (room < 1) continue;
    const ports = g.regions.filter((r) => r.port && home(r) && r.ctrl === nat).sort((a, b) => Math.hypot(a.x - from.x, a.y - from.y) - Math.hypot(b.x - from.x, b.y - from.y)).slice(0, 4);
    seaReading(g, () => {
      for (const p of ports) {
        const can = x.corps.filter((c) => whyNotShip(g, c, p) === null).length;
        if (can) { x.ships = Math.min(can, room); x.port = p.id; break; }
      }
    });
  }
  return out;
}

/** A town his campaign asks for, away from his home ground, with an enemy army at it or able to come to it. */
export interface GoalThreat {
  region: number;
  town: string;
  /** 'siege': the enemy is round it. 'beside': in a province next to it. 'road': two marches off, and stronger than all on the road. */
  how: 'siege' | 'beside' | 'road';
  by: string;
  from: number;
  road: OpenRoad | null;
  /** It is under his own flag (else an ally's). */
  mine: boolean;
  /** The goal that asks for it: "your short campaign, Alone". */
  goal: string;
}

/**
 * (Find 7.) The towns the goals still open to him name, held by his side, that an enemy army he can see besieges, stands
 * beside, or could reach in two marches with the road open (seat.ts, the capital's own reading). His home ground is the
 * home alarms'. The besieged first, then the nearest enemy.
 */
export function goalThreats(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat)): GoalThreat[] {
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  const foe = threatTo(g, nat), out: GoalThreat[] = [];
  for (const key of GOAL_KEYS) {
    const goal = goalState(g, key) === 'open' ? goalOf(g, nat, key) : undefined;
    for (const name of [...(goal?.hold ?? []), ...(goal?.own ?? [])]) {
      const r = g.byName[name];
      if (!goal || !r || out.some((x) => x.region === r.id) || (r.owner === nat && !abroad(g, nat, r)) || !allied(g, nat, r.ctrl)) continue;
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
      if (road) out.push({ ...base, how: 'road', by: road.by, from: road.from, road });
    }
  }
  const order = { siege: 0, beside: 1, road: 2 };
  return out.sort((a, b) => order[a.how] - order[b.how]);
}

/** What a threat to a goal town says: who and how far, which goal asks for it, and what of his can come. */
export function goalThreatWords(g: Game, nat: string, x: GoalThreat, seen?: Uint8Array): string {
  const { who, many } = enemyWords(g, x.from, x.by, nat, false, seen), at = g.regions[x.from].name, it = many ? 'they' : 'it';
  const where = x.how === 'siege' ? `${who} ${many ? 'are' : 'is'} round ${x.town}.`
    : x.how === 'beside' ? `${who} ${many ? 'stand' : 'stands'} at ${at}, beside ${x.town}, and can attack it next month.`
    : `${who} ${many ? 'stand' : 'stands'} at ${at}, two marches from ${x.town}. Next month ${it} can reach the town: ${x.road!.bare ? 'nobody stands in it' : `${it} ${many ? 'are' : 'is'} stronger than all your side has on the road and in the town`}.`;
  const r = g.regions[x.region], there = [...r.units, ...(r.garr ?? [])].filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort').length;
  // (Never the troops already on that road, whose leaving would open it wider: danger.ts says the same of the capital's.)
  const help = helpTo(g, nat, x.region, x.road ? [x.region, x.road.via] : [x.region], seen);
  const can = !help ? `No ${there ? 'other ' : ''}army of yours can come by road or rail.` : `Nearest ${there ? 'other ' : ''}help: ${help.name}, ${help.months === 0 ? 'in reach this month' : `${help.months} ${help.months === 1 ? 'month' : 'months'} by ${help.rail ? 'rail' : 'road'}`}.`;
  return `${where} ${x.town} is a town ${x.goal}, asks for. ${there ? `You have ${corpsWord(there)} in it.` : 'You have no corps in it.'} ${can}`;
}
