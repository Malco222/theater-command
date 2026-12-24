/**
 * Three more ideas for a town (release 2; Brian 10 December 2026 13:27Z, "yes to all"; each ON with its own Options
 * switch). The numbers and the rule in words are in data/campaign/buildings.json ('_rail', 'rail', 'evac', 'raise').
 *
 * RAIL TOWNS: a town whose own railway works gets its bricks and steel by train, so its town buildings cost less, and
 * at a junction they go up a month sooner. Where the line is cut, building there slows: new orders take half again as
 * long, and what is going up slips a month in each month the line stays cut, two at most.
 *
 * EVACUATE THE WORKS: with the enemy in a home town or next door, one of its working factories can go by train to the
 * safest home town its working lines reach. It earns nothing on the way and starts work where it arrives; it is lost
 * if that town has fallen by then. The computer does it only when it is outnumbered there.
 *
 * BUILDERS OR SOLDIERS: a town where two corps or more are ordered raised in one month loses the men off its building
 * sites, and every town building going up there slips a month.
 *
 * Off, nothing of any of them is read.
 */
import { CIVIC } from './buildings';
import { allied, atWar, headline } from './game';
import { onNet, railCut, railsAt, workingFactories } from './rails';
import { isTeam } from './teams';
import { townName, townSize } from './towns';
import type { Build, Game, Region } from './types';

export const railTownsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.railTowns === 1;
export function setRailTowns(g: Game, on: boolean): void { if (on) g.flags.railTowns = 1; else delete g.flags.railTowns; }
export const evacWorksOn = (g: Game): boolean => g.flags.open === 1 && g.flags.evacWorks === 1;
export function setEvacWorks(g: Game, on: boolean): void { if (on) g.flags.evacWorks = 1; else delete g.flags.evacWorks; }
export const buildersSoldiersOn = (g: Game): boolean => g.flags.open === 1 && g.flags.buildersSoldiers === 1;
export function setBuildersSoldiers(g: Game, on: boolean): void { if (on) g.flags.buildersSoldiers = 1; else delete g.flags.buildersSoldiers; }

// ---- Rail towns -------------------------------------------------------------------------------

export type RailTown = 'junction' | 'station' | 'cut';

/** What the railway does for a town's building: a junction, a station, a cut line; null off the net or with the switch off. */
export function railTownOf(g: Game, r: Region | undefined): RailTown | null {
  if (!r || !railTownsOn(g) || !onNet(r.id)) return null;
  if (railCut(g, r.id)) return 'cut';
  return railsAt(r.id).length >= CIVIC.rail.junction.lines ? 'junction' : 'station';
}

/** A town building's price and months at this town, the railway counted. */
export function railTerms(g: Game, region: number, cost: number, months: number): { cost: number; months: number } {
  const R = CIVIC.rail, kind = railTownOf(g, g.regions[region]);
  if (kind === 'junction') return { cost: Math.round(cost * R.junction.price * 10) / 10, months: months >= 2 ? Math.max(1, months - R.junction.sooner) : months };
  if (kind === 'station') return { cost: Math.round(cost * R.station.price * 10) / 10, months };
  if (kind === 'cut') return { cost, months: Math.ceil(months * R.cut.slow - 1e-9) };
  return { cost, months };
}

/** The railway at a town in words, for its board: a badge and a sentence; null where it does nothing. */
export function railWords(g: Game, r: Region): { word: string; line: string } | null {
  const kind = railTownOf(g, r);
  if (!kind) return null;
  const R = CIVIC.rail, town = townName(r);
  const off = (p: number): number => Math.round((1 - p) * 100);
  if (kind === 'junction') return { word: 'RAIL JUNCTION', line: `${railsAt(r.id).length} railway lines meet at ${town}: materials come by train, so its town buildings cost ${off(R.junction.price)}% less and go up a month sooner.` };
  if (kind === 'station') return { word: 'ON THE RAILWAY', line: `Materials come to ${town} by train: its town buildings cost ${off(R.station.price)}% less.` };
  return { word: 'LINE CUT', line: `${town}'s railway is cut: no materials come by train. New buildings take half again as long, and those going up slip a month each month it stays cut, until engineers relay it.` };
}

// ---- Evacuate the works -----------------------------------------------------------------------

/** True where the enemy stands in this province or next door to it. */
export function threatened(g: Game, r: Region, nat: string): boolean {
  const foe = (x: Region): boolean => x.units.some((u) => !u.dead && atWar(g, u.nat, nat));
  return foe(r) || r.nb.some((j) => foe(g.regions[j]));
}

/** Provinces of land from the nearest enemy-held ground or enemy troops, for every province (a large number where none is near). */
function frontDistance(g: Game, nat: string): Int16Array {
  const d = new Int16Array(g.regions.length).fill(-1);
  const q: number[] = [];
  for (const x of g.regions) if ((x.ctrl !== nat && atWar(g, x.ctrl, nat)) || x.units.some((u) => !u.dead && atWar(g, u.nat, nat))) { d[x.id] = 0; q.push(x.id); }
  for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (d[j] < 0) { d[j] = d[q[i]] + 1; q.push(j); }
  for (let i = 0; i < d.length; i++) if (d[i] < 0) d[i] = 999;
  return d;
}

/** The safest home town a factory from this town can reach by train over its country's working lines, or null. */
export function evacTarget(g: Game, nat: string, from: number): Region | null {
  const a = g.regions[from];
  if (!a || !onNet(from) || railCut(g, from)) return null;
  const seen = new Set<number>([from]), q = [from], reach: number[] = [];
  for (let i = 0; i < q.length; i++) {
    for (const j of railsAt(q[i])) {
      if (seen.has(j)) continue;
      seen.add(j);
      const x = g.regions[j];
      if (!x || x.ctrl !== nat || railCut(g, j)) continue;
      q.push(j);
      if (x.owner === nat && !x.overseas && !threatened(g, x, nat)) reach.push(j);
    }
  }
  if (!reach.length) return null;
  const front = frontDistance(g, nat);
  const worth = (x: Region): number => Math.min(front[x.id], 30) * 2 + (x.fac > 0 ? 3 : 0) + (['city', 'capital'].includes(townSize(g, x)) ? 2 : 0);
  let best: Region | null = null;
  for (const j of reach) { const x = g.regions[j]; if (!best || worth(x) > worth(best) || (worth(x) === worth(best) && x.id < best.id)) best = x; }
  return best;
}

const evacKey = (region: number): string => `evt:${region}`;
/** The factories a province has lost (negative) or gained by evacuation: the map's own count is the start, so a save keeps the difference. */
const movedKey = (region: number): string => `evf:${region}`;
function moveFactory(g: Game, r: Region, by: number): void {
  r.fac += by;
  const k = movedKey(r.id), now = (g.flags[k] ?? 0) + by;
  if (now === 0) delete g.flags[k]; else g.flags[k] = now;
}

/** On loading a save: the factories moved by evacuation go back where they were sent (as restoreWorks does for those built). */
export function restoreEvacs(g: Game): void {
  for (const k in g.flags) if (k.startsWith('evf:')) { const r = g.regions[+k.slice(4)]; if (r) r.fac += g.flags[k]; }
}

/** The factories on the trains now, for a country or for all. */
export const evacsOf = (g: Game, nat?: string): { nat: string; from: number; to: number; due: number }[] => (g.evacs ?? []).filter((e) => !nat || e.nat === nat);

/** Why this country cannot send one of this town's factories to the rear now; null when it can. */
export function whyNotEvacuate(g: Game, nat: string, region: number): string | null {
  const r = g.regions[region], n = g.nations[nat];
  if (!evacWorksOn(g)) return 'Evacuating the works is switched off. It can be switched on in OPTIONS.';
  if (!r || !n?.alive) return 'There is no such town.';
  if (r.ctrl !== nat || r.owner !== nat) return `${r.name} is not your own ground.`;
  if (workingFactories(g, r) <= 0) return `${townName(r)} has no factory at work to send away.`;
  if (!threatened(g, r, nat)) return `The enemy is not at ${townName(r)}'s door: its factories stay where they are.`;
  if (g.flags[evacKey(region)] === g.turn) return `A factory has already left ${townName(r)} this month: the trains take one a month.`;
  if (!onNet(region)) return `No railway runs to ${townName(r)}.`;
  if (railCut(g, region)) return `${townName(r)}'s railway is cut: no train can take the works away.`;
  if (!evacTarget(g, nat, region)) return `No town of yours out of the enemy's reach can be reached by train from ${townName(r)}.`;
  return null;
}

/** Puts one of the town's factories on the trains to the safest town its lines reach. Returns where it goes, or null. */
export function evacuateWorks(g: Game, nat: string, region: number): Region | null {
  if (whyNotEvacuate(g, nat, region) !== null) return null;
  const r = g.regions[region], to = evacTarget(g, nat, region)!;
  moveFactory(g, r, -1);
  g.flags[evacKey(region)] = g.turn;
  (g.evacs ??= []).push({ nat, from: region, to: to.id, due: g.turn + CIVIC.evac.months });
  return to;
}

/** True where the enemy in and next to a town outnumbers the country's own and its allies' troops there by evac.outnumbered to 1. */
export function outnumberedAt(g: Game, nat: string, r: Region): boolean {
  const divs = (x: Region, mine: boolean): number => x.units.reduce((t, u) => t + (!u.dead && (mine ? allied(g, u.nat, nat) : atWar(g, u.nat, nat)) ? u.divs : 0), 0);
  const near = [r, ...r.nb.map((j) => g.regions[j])];
  const foe = near.reduce((t, x) => t + divs(x, false), 0), own = near.reduce((t, x) => t + divs(x, true), 0);
  return foe > 0 && foe >= CIVIC.evac.outnumbered * Math.max(1, own);
}

/** The computer sends a factory away only where the enemy next door outnumbers its troops in and around the town. */
function evacAI(g: Game, nat: string): void {
  let pick: Region | null = null;
  for (const r of g.regions) {
    if (r.ctrl !== nat || r.owner !== nat || workingFactories(g, r) <= 0 || !threatened(g, r, nat)) continue;
    if (!outnumberedAt(g, nat, r)) continue;
    if (whyNotEvacuate(g, nat, r.id) !== null) continue;
    if (!pick || workingFactories(g, r) > workingFactories(g, pick)) pick = r;
  }
  if (pick) evacuateWorks(g, nat, pick.id);
}

// ---- Builders or soldiers ---------------------------------------------------------------------

/** The corps (support teams apart) a country has ordered raised at this town in this month. */
export function raisedAt(g: Game, nat: string, region: number, turn = g.turn): number {
  return (g.nations[nat]?.queue ?? []).filter((b) => b.what === 'corps' && b.region === region && b.ordered === turn && !isTeam({ kind: b.kind ?? '' })).length;
}

/** The warning a town's board gives about raising corps there this month, or ''. */
export function raiseWords(g: Game, nat: string, r: Region): string {
  if (!buildersSoldiersOn(g)) return '';
  const n = raisedAt(g, nat, r.id), many = CIVIC.raise.many, town = townName(r);
  if (n >= many) return `${n} corps are being raised at ${town} this month: the men come off its building sites, and what is going up here will be a month later.`;
  if (n === many - 1) return `One more corps raised at ${town} this month and the men come off its building sites: what is going up here would be a month later.`;
  return '';
}

// ---- A country's month ------------------------------------------------------------------------

const going = (g: Game, nat: string, region?: number): Build[] => (g.nations[nat]?.queue ?? []).filter((b) => b.what === 'civic' && (region === undefined || b.region === region));
const listOf = (bs: Build[]): string => {
  const names = bs.map((b) => b.name.split(' at ')[0].toLowerCase());
  return names.length === 1 ? `the ${names[0]}` : `the ${names.slice(0, -1).join(', the ')} and the ${names[names.length - 1]}`;
};

/**
 * (Called at the opening of a country's month, before what is due is delivered.) Factories arriving from the front;
 * town buildings slipping where the railway is cut and where last month's raising took the builders. Says it to
 * the player.
 */
export function railTownsMonth(g: Game, nat: string): void {
  const n = g.nations[nat];
  if (!n?.alive) return;
  const say = (text: string, region: number): void => { if (nat === g.human) headline(g, 'info', text, nat, region); };
  // Factories off the trains.
  if (g.evacs?.length) {
    const due = g.evacs.filter((e) => e.nat === nat && e.due <= g.turn);
    if (due.length) {
      g.evacs = g.evacs.filter((e) => !(e.nat === nat && e.due <= g.turn));
      if (!g.evacs.length) delete g.evacs;
      for (const e of due) {
        const to = g.regions[e.to], from = g.regions[e.from];
        if (to.ctrl === nat) { moveFactory(g, to, 1); say(`The factory evacuated from ${townName(from)} is at work again at ${townName(to)}.`, to.id); }
        else say(`The factory evacuated from ${townName(from)} was lost: ${townName(to)} fell before it arrived.`, to.id);
      }
    }
  }
  // Rail towns: no trains, no materials.
  if (railTownsOn(g)) {
    const slipped = new Map<number, Build[]>();
    for (const b of going(g, nat)) {
      if (!railCut(g, b.region) || (b.slip ?? 0) >= CIVIC.rail.cut.slip) continue;
      b.eta += 1;
      b.slip = (b.slip ?? 0) + 1;
      slipped.set(b.region, [...(slipped.get(b.region) ?? []), b]);
    }
    for (const [region, bs] of slipped) say(`No trains reach ${townName(g.regions[region])}: ${listOf(bs)} there ${bs.length === 1 && !/s$/.test(bs[0].name.split(' at ')[0]) ? 'slips' : 'slip'} a month.`, region);
  }
  // Builders or soldiers: last month's raising took the men off the building sites.
  if (buildersSoldiersOn(g)) {
    const raised = new Map<number, number>();
    for (const b of n.queue) if (b.what === 'corps' && b.ordered === g.turn - 1 && !isTeam({ kind: b.kind ?? '' })) raised.set(b.region, (raised.get(b.region) ?? 0) + 1);
    for (const [region, count] of raised) {
      if (count < CIVIC.raise.many) continue;
      const bs = going(g, nat, region);
      if (!bs.length) continue;
      for (const b of bs) b.eta += CIVIC.raise.months;
      say(`Raising ${count} corps at ${townName(g.regions[region])} took the men off its building sites: ${listOf(bs)} will be a month later.`, region);
    }
  }
  // Evacuate the works: the computer, where it is outnumbered; a word to the player the first time a factory town is threatened.
  if (evacWorksOn(g)) {
    if (nat !== g.human) evacAI(g, nat);
    else {
      for (const r of g.regions) {
        if (r.ctrl !== nat || r.owner !== nat || workingFactories(g, r) <= 0 || g.flags[`evh:${r.id}`] !== undefined) continue;
        if (!outnumberedAt(g, nat, r) || whyNotEvacuate(g, nat, r.id) !== null) continue;
        g.flags[`evh:${r.id}`] = 1;
        say(`The enemy outnumbers your troops at ${townName(r)}'s door. Its factories can be sent by train to ${townName(evacTarget(g, nat, r.id)!)}: press EVACUATE on its BUILD board.`, r.id);
      }
    }
  }
}
