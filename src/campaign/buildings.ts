// The buildings of a town, in the grand campaign. Every province has a chief place; its size sets how many building
// plots it has, and each plot takes one line of building raised in three levels: commerce, farming, learning,
// training, medicine, administration. They are apart from the military works of the arsenal.
//
// A level is kept as a mark on the game ('cv:market:17' = 2), so a save carries it and a game that never builds
// carries nothing. Every number is in data/campaign/buildings.json. None of it touches the history campaigns.

import { aAn } from './articles';
import { byHand } from './depth';
import data from '../../data/campaign/buildings.json';
import budgetData from '../../data/campaign/budget.json';
import { lookAt, whatIf } from './look';
import { townName, townSize, type TownSize } from './towns';
import { quickTurns } from './quickbuild';
import type { Build, Corps, Game, Nation, Region, Terrain } from './types';
import { keepOf, lastHit } from './citydamage';
import commandersData from '../../data/campaign/commanders.json';
import { flagName } from './flagnames';
import { Rng, hashString } from '../core/rng';
import { railTerms } from './railtowns';

export interface CivicLine {
  id: string;
  /** The line as a whole ('Commerce') and its three levels by name. */
  name: string;
  levels: string[];
  cost: number[];
  months: number[];
  blurb: string;
  /** The smallest place that can hold it, and the only ground it can stand on. */
  size?: TownSize;
  ground?: Terrain[];
  /** True when it can be built on conquered ground as well as at home. */
  occupied?: boolean;
  money?: number; trade?: number; house?: number;
  sup?: number; moneyElse?: number;
  research?: number;
  xp?: number; drafts?: number;
  rest?: number; org?: number;
  tax?: number; occupiedShare?: number; pc?: number;
}

export const CIVIC = data as unknown as {
  plots: Record<TownSize, number>;
  place: { base: number; per: number };
  lines: CivicLine[];
  caps: { research: number; drafts: number; trade: number; pc: number; houses: number };
  ai: { share: number; reserve: number; gang: number; mix: Record<string, number> };
  /** Conquered towns settle (release 2): months a conquered town must be held before every line can go up there. */
  settle: { months: number };
  /** (Release 2, Brian 9 December 2026) A second builders' yard, town titles and bombed buildings: see '_three' in the data. */
  yard: { cost: number; size: TownSize };
  titles: { level: number; bonus: number; names: Record<string, string>; city: Record<string, string> };
  bombed: { full: number; most: number; price: number; time: number };
  /** (Release 2, Brian 9 December 2026 23:02Z) Towns that grow, town governors, air-raid shelters: see '_next' in the data. */
  grow: { months: number; most: number; levels: number; ruin: number };
  governors: { cost: number; least: number; per: number; builder: { time: number }; merchant: { money: number }; hard: { morale: number; occupied: number }; names?: Record<string, { first: string[]; last: string[] }> };
  shelters: { cost: number; size: TownSize; cut: number; recent: number };
  rail: { station: { price: number }; junction: { lines: number; price: number; sooner: number }; cut: { slow: number; slip: number } };
  evac: { months: number; outnumbered: number };
  raise: { many: number; months: number };
};

const LAND = (budgetData as unknown as { land: Record<Terrain, number>; occupied: number }).land;
const OCCUPIED = (budgetData as unknown as { occupied: number }).occupied;
const SIZES: TownSize[] = ['village', 'town', 'city', 'capital'];
const TOP = 3;
const lineOf = (id: string): CivicLine | undefined => CIVIC.lines.find((l) => l.id === id);
// (Speed, the far map: the same names, made once and kept; civicSum reads every line of every province: flagnames.ts.)
const key = (line: string, region: number): string => flagName(`cv:${line}:`, region);

/** True when towns can be built up: the grand campaign. */
export const civicRules = (g: Game): boolean => g.flags.open === 1;

// ---- Conquered towns settle (release 2; Brian 24 November 2026 18:13Z) ----------------------------------------
// With the switch 'settledTowns', a town its holder took from another country can put up every line of building and
// the military works once it has been held CIVIC.settle.months since it last changed hands; its buildings then serve
// the holder as at home. One rule for every country, read from the ground alone. Off: nothing of it is read.

/** True where conquered towns settle: a grand campaign carrying the flag 'settledTowns' (stage.json). */
export const settledTownsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.settledTowns === 1;

/** Turns the settling of conquered towns on or off. What was built stays built either way. */
export function setSettledTowns(g: Game, on: boolean): void {
  if (!on) { delete g.flags.settledTowns; return; }
  // Turned on in a campaign under way: ground already held by another than its owner starts settling now, since a
  // country's fall while the switch was off left no record of the month it changed hands (handedOver).
  if (g.flags.settledTowns !== 1) for (const r of g.regions) if (r.ctrl !== r.owner) g.flags[`hand:${r.id}`] = g.turn;
  g.flags.settledTowns = 1;
}

/**
 * Who holds each province, taken before ground is handed over without a battle (a country's fall, a pact's line,
 * the last act's handing on): those hand-overs do not move Region.since, which other rules read. Null with the switch
 * off, so that nothing is written.
 */
export const holdersNow = (g: Game): string[] | null => (settledTownsOn(g) ? g.regions.map((r) => r.ctrl) : null);

/** Ground handed over since holdersNow was taken starts settling this month (flag 'hand:<id>', read by settleLeft alone). */
export function handedOver(g: Game, was: string[] | null): void {
  if (was) for (const r of g.regions) if (r.ctrl !== was[r.id]) g.flags[`hand:${r.id}`] = g.turn;
}

/** Months before a conquered town this nation holds has settled: 0 once it has (or where it is not conquered ground). */
export function settleLeft(g: Game, nat: string, r: Region): number {
  if (r.ctrl !== nat || r.owner === nat) return 0;
  const hand = g.flags[`hand:${r.id}`];
  const from = hand === undefined ? r.since ?? 0 : Math.max(r.since ?? 0, hand);
  return Math.max(0, CIVIC.settle.months - (g.turn - from));
}

/** True for conquered ground this nation holds that has settled, with the switch on. */
export const settledFor = (g: Game, nat: string, r: Region): boolean => settledTownsOn(g) && r.ctrl === nat && r.owner !== nat && settleLeft(g, nat, r) === 0;

/**
 * Why the military works that go only on a country's own ground (factories, shipyards, fortifications) cannot go up
 * here, or null when they can: at home, or in a conquered town that has settled. 'home' is what is said without the switch.
 */
export function whyNotWorksHere(g: Game, nat: string, r: Region, home: string, never: string | null = null): string | null {
  if ((r.owner === nat && r.ctrl === nat) || settledFor(g, nat, r)) return null;
  if (!settledTownsOn(g) || r.ctrl !== nat) return home;
  // (A reason the wait will not clear, such as a town with no harbour, is said first.)
  if (never) return never;
  const left = settleLeft(g, nat, r);
  return `${townName(r)} is still settling after it was taken: works can go up there in ${left} ${left === 1 ? 'month' : 'months'}.`;
}

// ---- Three ideas for a town's buildings (release 2; Brian 9 December 2026 18:14Z, "yes to 1 and 2") -----------------
// Each ON in release 2 with its own Options switch; the numbers and the whole of each rule are in buildings.json '_three'.
// A SECOND BUILDERS' YARD lets a city put up two buildings at once; TOWN TITLES give a town whose line stands at its third
// level a name and a fifth more from that line; BOMBED BUILDINGS let a raid bring a building down a level into rubble,
// rebuilt at half the price. Off: nothing of any of them is read, and a war is the war without them.

/** True where a city can be given a second builders' yard: a grand campaign carrying the flag 'secondYard'. */
export const yardsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.secondYard === 1;
/** Turns second builders' yards on or off. A yard already paid for stays with its town, and works again once it is back on. */
export function setYards(g: Game, on: boolean): void { if (on) g.flags.secondYard = 1; else delete g.flags.secondYard; }
/** True where towns earn titles: a grand campaign carrying the flag 'townTitles'. */
export const titlesOn = (g: Game): boolean => g.flags.open === 1 && g.flags.townTitles === 1;
export function setTitles(g: Game, on: boolean): void { if (on) g.flags.townTitles = 1; else delete g.flags.townTitles; }
/** True where bombs bring town buildings down: a grand campaign carrying the flag 'bombedBuildings' (damaged cities decide whether a raid hurts a town at all). */
export const bombedOn = (g: Game): boolean => g.flags.open === 1 && g.flags.bombedBuildings === 1;
export function setBombed(g: Game, on: boolean): void { if (on) g.flags.bombedBuildings = 1; else delete g.flags.bombedBuildings; }

const yardKey = (region: number): string => flagName('cvy:', region);
const rubbleKey = (line: string, region: number): string => flagName(`cvr:${line}:`, region);

/** True where a town has a second builders' yard standing (whatever the switch says: gangsAt reads the switch). */
export const hasYard = (g: Game, region: number): boolean => g.flags[yardKey(region)] === 1;

/** How many buildings can go up at once in a town: one, and two with a second builders' yard there and the switch on. */
export const gangsAt = (g: Game, region: number): number => (yardsOn(g) && hasYard(g, region) ? 2 : 1);

/** The levels of a line lying in rubble in a province (bombed buildings, switch on), 0 for none. */
export const rubbleOf = (g: Game, line: string, region: number): number => (bombedOn(g) ? g.flags[rubbleKey(line, region)] ?? 0 : 0);

/** How much more a line does in a town that carries its title: 1, or 1 and the bonus at the title's level with the switch on. */
const titled = (g: Game, lv: number): number => (lv >= CIVIC.titles.level && titlesOn(g) ? lv * (1 + CIVIC.titles.bonus) : lv);

/** True for a city or a capital: a place too large to be called a town. */
const cityOf = (g: Game, r: Region): boolean => { const size = townSize(g, r); return size === 'city' || size === 'capital'; };
/**
 * The title a line gives the chief place of a province ('Market town'; 'Trading city' for a city or a capital), or ''.
 * (The campaign playtest of 24 December 2026: "The exchange at Berlin is finished. Berlin is now a market town.", and Rome,
 * Vienna, Athens after it: every place took a town's title, whatever its size.)
 */
export const titleOf = (g: Game, line: string, r: Region): string => (cityOf(g, r) ? CIVIC.titles.city : CIVIC.titles.names)[line] ?? '';

/** The titles a town carries now ('Market town', 'College town'), in the order of the lines; none with the switch off. */
export function townTitles(g: Game, region: number): { line: string; title: string }[] {
  if (!titlesOn(g) || !g.flags['cv:any']) return [];
  const out: { line: string; title: string }[] = [];
  for (const l of CIVIC.lines) if ((g.flags[key(l.id, region)] ?? 0) >= CIVIC.titles.level && titleOf(g, l.id, g.regions[region])) out.push({ line: l.id, title: titleOf(g, l.id, g.regions[region]) });
  return out;
}

/** The price and months of a level of a line in a province: a level in rubble is rebuilt for less, and sooner. */
export function civicPrice(g: Game, l: CivicLine, region: number, level: number): { cost: number; months: number; repair: boolean } {
  let cost = l.cost[level - 1], months = l.months[level - 1];
  const repair = rubbleOf(g, l.id, region) > 0;
  if (repair) {
    const B = CIVIC.bombed;
    cost = Math.round(cost * B.price * 10) / 10;
    months = Math.max(1, Math.ceil(months * B.time));
  }
  // (A builder governor puts the town's buildings up sooner.)
  const r = g.regions[region];
  if (r && governorOf(g, r) === 'builder') months = Math.max(1, Math.round(months * CIVIC.governors.builder.time));
  // (Rail towns: materials by train make it cheaper, and sooner at a junction; a cut line makes it slower.)
  ({ cost, months } = railTerms(g, region, cost, months));
  // (Release 2, quickbuild.ts, behind its switch: no building takes more than three turns.)
  months = quickTurns(g, 'civic', months);
  return { cost, months, repair };
}

/** Why this nation cannot give this town a second builders' yard now, apart from money; null when it can. */
export function whyNotYard(g: Game, nat: string, region: number): string | null {
  const r = g.regions[region], n = g.nations[nat];
  if (!yardsOn(g)) return 'Second builders\' yards are switched off. They can be switched on in OPTIONS.';
  if (!r || !n?.alive) return 'There is no such town.';
  if (r.ctrl !== nat) return `${r.name} is not yours.`;
  if (hasYard(g, region)) return `${townName(r)} has its second builders' yard.`;
  const size = townSize(g, r);
  if (SIZES.indexOf(size) < SIZES.indexOf(CIVIC.yard.size)) return `Only a city or a capital can keep two gangs of builders: ${townName(r)} is a ${size}.`;
  return null;
}

/** Pays for a second builders' yard in one of this nation's towns. It works from this month. */
export function buyYard(g: Game, nat: string, region: number): boolean {
  const n = g.nations[nat];
  if (!n || whyNotYard(g, nat, region) !== null || n.pp < CIVIC.yard.cost) return false;
  n.pp -= CIVIC.yard.cost;
  g.flags[yardKey(region)] = 1;
  return true;
}

/** The plots taken in a town: a building standing, a building's first level going up, or a line in rubble. */
function plotsTaken(g: Game, nat: string, r: Region): number {
  const L = lookAt(g);
  return L ? L.onceOf(r, `plots:${nat}`, () => takenNow(g, nat, r)) : takenNow(g, nat, r);
}
function takenNow(g: Game, nat: string, r: Region): number {
  let k = 0;
  for (const l of CIVIC.lines) if ((g.flags['cv:any'] && (g.flags[key(l.id, r.id)] ?? 0) > 0) || rubbleOf(g, l.id, r.id) > 0) k++;
  for (const b of building(g, nat, r.id)) if (b.item && civicLevel(g, b.item, r.id) === 0 && rubbleOf(g, b.item, r.id) === 0) k++;
  return k;
}

/**
 * (Bombed buildings) A bombing raid that left `added` points of ruin on a town may bring one of its buildings down a
 * level, the bigger ones likelier: a sentence for the raid's report, or '' where none came down. Never the farms,
 * which lie outside the town. Rolled on the war's own seed, the month and the town, so a replay brings down the same.
 */
export function bombBuildings(g: Game, r: Region, added: number): string {
  if (!bombedOn(g) || !g.flags['cv:any'] || !(added > 0)) return '';
  const B = CIVIC.bombed;
  const standing = CIVIC.lines.filter((l) => l.id !== 'farm' && (g.flags[key(l.id, r.id)] ?? 0) > 0);
  if (!standing.length) return '';
  const rng = new Rng(hashString(`bombed:${g.seed}:${g.turn}:${r.id}:${Math.round(added * 10)}`));
  // (Air-raid shelters: the town's people and its works go below, and fewer buildings come down.)
  if (!rng.chance(B.most * Math.min(1, added / B.full) * (hasShelter(g, r.id) ? CIVIC.shelters.cut : 1))) return '';
  let roll = rng.next() * standing.reduce((t, l) => t + (g.flags[key(l.id, r.id)] ?? 0), 0);
  let hit = standing[standing.length - 1];
  for (const l of standing) { roll -= g.flags[key(l.id, r.id)] ?? 0; if (roll < 0) { hit = l; break; } }
  const lv = g.flags[key(hit.id, r.id)] ?? 0;
  if (lv <= 1) delete g.flags[key(hit.id, r.id)]; else g.flags[key(hit.id, r.id)] = lv - 1;
  g.flags[rubbleKey(hit.id, r.id)] = (g.flags[rubbleKey(hit.id, r.id)] ?? 0) + 1;
  const name = hit.levels[lv - 1].toLowerCase(), town = townName(r);
  return lv <= 1
    ? `The bombs flattened the ${name} at ${town}: its plot lies in rubble until it is rebuilt, at half the price.`
    : `The bombs brought down the ${name} at ${town}: it stands as ${aAn(hit.levels[lv - 2])} ${hit.levels[lv - 2].toLowerCase()} until it is rebuilt, at half the price.`;
}

// ---- Three more ideas for a town (release 2; Brian 9 December 2026 20:49Z "yes to add", confirmed 23:02Z) -------------
// Each ON in release 2 with its own Options switch; the numbers and the whole of each rule are in buildings.json '_next'.
// TOWNS THAT GROW: a home town built up on every plot gains a plot every few months, up to two. TOWN GOVERNORS: a builder,
// a merchant or a hard-liner named to a town, paid once. AIR-RAID SHELTERS: dug once in a town, they halve the chance
// that a raid brings one of its buildings down. Off: nothing of any of them is read.

export const townsGrowOn = (g: Game): boolean => g.flags.open === 1 && g.flags.townsGrow === 1;
export function setTownsGrow(g: Game, on: boolean): void { if (on) g.flags.townsGrow = 1; else delete g.flags.townsGrow; }
export const governorsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.governors === 1;
export function setGovernors(g: Game, on: boolean): void { if (on) g.flags.governors = 1; else delete g.flags.governors; }
export const sheltersOn = (g: Game): boolean => g.flags.open === 1 && g.flags.shelters === 1;
export function setShelters(g: Game, on: boolean): void { if (on) g.flags.shelters = 1; else delete g.flags.shelters; }

const grownKey = (region: number): string => flagName('cvg:', region);
const growingKey = (region: number): string => flagName('cvgm:', region);
const govKey = (region: number): string => flagName('gov:', region);
const govWhenKey = (region: number): string => flagName('govt:', region);
const govWhoKey = (region: number): string => flagName('govn:', region);
const shelterKey = (region: number): string => flagName('cvs:', region);

/** The plots a town has gained by growing (0 with the switch off). */
export const grownAt = (g: Game, region: number): number => (townsGrowOn(g) ? g.flags[grownKey(region)] ?? 0 : 0);

/** True where a town has dug its air-raid shelters, with the switch on. */
export const hasShelter = (g: Game, region: number): boolean => sheltersOn(g) && g.flags[shelterKey(region)] === 1;

export type GovernorKind = 'builder' | 'merchant' | 'hard';
export const GOVERNOR_KINDS: GovernorKind[] = ['builder', 'merchant', 'hard'];
const KIND_WORD: Record<GovernorKind, string> = { builder: 'builder', merchant: 'merchant', hard: 'hard-liner' };
/** A kind of governor in a word ('hard-liner'). */
export const governorWord = (k: GovernorKind): string => KIND_WORD[k];

/**
 * The governor of a town, or null: only with the switch on, and only while the country that named him holds it (a
 * governor goes when the town changes hands).
 */
export function governorOf(g: Game, r: Region): GovernorKind | null {
  if (!governorsOn(g)) return null;
  const k = g.flags[govKey(r.id)];
  if (!k) return null;
  const who = Object.keys(g.nations)[(g.flags[govWhoKey(r.id)] ?? 0) - 1];
  return who === r.ctrl ? GOVERNOR_KINDS[k - 1] ?? null : null;
}

/** A governor's name, where the country has a list of names to draw from (commanders.json), else ''. Drawn from the war's seed, the town and the month he was named. */
export function governorName(g: Game, r: Region): string {
  const pool = (commandersData as unknown as { names: Record<string, { first: string[]; last: string[] }> }).names[r.ctrl] ?? CIVIC.governors.names?.[r.ctrl];
  if (!pool || !governorOf(g, r)) return '';
  const rng = new Rng(hashString(`gov:${g.seed}:${r.id}:${g.flags[govWhenKey(r.id)] ?? 0}`));
  return `${rng.pick(pool.first)} ${rng.pick(pool.last)}`;
}

/** How many governors a country may keep: one, and one more for every few home towns. */
export function governorsMost(g: Game, nat: string): number {
  const G = CIVIC.governors;
  let home = 0;
  for (const r of g.regions) if (r.ctrl === nat && r.owner === nat) home++;
  return G.least + Math.floor(home / G.per);
}

/** The towns a country has governors in now. */
export function governorsOf(g: Game, nat: string): number[] {
  if (!governorsOn(g)) return [];
  const out: number[] = [];
  for (const r of g.regions) if (r.ctrl === nat && g.flags[govKey(r.id)] && governorOf(g, r)) out.push(r.id);
  return out;
}

/** Why this country cannot name a governor of this kind to this town now, apart from money; null when it can. */
export function whyNotGovernor(g: Game, nat: string, region: number, kind: GovernorKind): string | null {
  const r = g.regions[region], n = g.nations[nat];
  if (!governorsOn(g)) return 'Town governors are switched off. They can be switched on in OPTIONS.';
  if (!r || !n?.alive || !GOVERNOR_KINDS.includes(kind)) return 'There is no such town.';
  if (r.ctrl !== nat) return `${r.name} is not yours.`;
  const now = governorOf(g, r);
  if (now === kind) return `A ${governorWord(kind)} already governs ${townName(r)}.`;
  const most = governorsMost(g, nat);
  if (!now && governorsOf(g, nat).length >= most) return `Every governor your country can keep is named: ${most}, one for every ${CIVIC.governors.per} home towns and one more.`;
  return null;
}

/** Names a governor to one of this country's towns, paid once; one already there is replaced. */
export function appointGovernor(g: Game, nat: string, region: number, kind: GovernorKind): boolean {
  const n = g.nations[nat];
  if (!n || whyNotGovernor(g, nat, region, kind) !== null || n.pp < CIVIC.governors.cost) return false;
  n.pp -= CIVIC.governors.cost;
  g.flags[govKey(region)] = GOVERNOR_KINDS.indexOf(kind) + 1;
  g.flags[govWhenKey(region)] = g.turn;
  g.flags[govWhoKey(region)] = Object.keys(g.nations).indexOf(nat) + 1;
  return true;
}

/** (A merchant governor) What the town's shops and taxes are worth, as a multiplier: 1 without one. */
const merchantLift = (g: Game, r: Region): number => (governorOf(g, r) === 'merchant' ? 1 + CIVIC.governors.merchant.money : 1);

/** (A hard-liner governor) True where one governs this province for the country that holds it: morale.ts reads it. */
export function hardLinerAt(g: Game, r: Region): boolean {
  return governorOf(g, r) === 'hard';
}

/** Why this country cannot dig air-raid shelters in this town now, apart from money; null when it can. */
export function whyNotShelter(g: Game, nat: string, region: number): string | null {
  const r = g.regions[region], n = g.nations[nat];
  if (!sheltersOn(g)) return 'Air-raid shelters are switched off. They can be switched on in OPTIONS.';
  if (!bombedOn(g)) return 'Bombs bring no town buildings down in this war, so shelters would do nothing. (Bombed buildings is off in OPTIONS.)';
  if (!r || !n?.alive) return 'There is no such town.';
  if (r.ctrl !== nat) return `${r.name} is not yours.`;
  if (hasShelter(g, region)) return `${townName(r)} has its shelters.`;
  const size = townSize(g, r);
  if (SIZES.indexOf(size) < SIZES.indexOf(CIVIC.shelters.size)) return `A ${size} has too few buildings for shelters to be worth digging.`;
  return null;
}

/** Digs air-raid shelters in one of this country's towns, paid once. */
export function buyShelter(g: Game, nat: string, region: number): boolean {
  const n = g.nations[nat];
  if (!n || whyNotShelter(g, nat, region) !== null || n.pp < CIVIC.shelters.cost) return false;
  n.pp -= CIVIC.shelters.cost;
  g.flags[shelterKey(region)] = 1;
  return true;
}

/** (Towns that grow) Where a town stands: plots grown, whether it is counting, and the months it has counted. */
export function growthOf(g: Game, region: number): { grown: number; counting: boolean; counted: number; left: number; full: boolean } | null {
  const r = g.regions[region];
  if (!townsGrowOn(g) || !r) return null;
  const G = CIVIC.grow, grown = grownAt(g, region), counted = g.flags[growingKey(region)] ?? 0;
  return { grown, counting: busyTown(g, r), counted, left: Math.max(1, G.months - counted), full: grown >= G.most };
}

/** A town busy enough to grow: home ground, every plot built, the buildings at the levels asked on average, and not in ruins. */
function busyTown(g: Game, r: Region): boolean {
  if (r.owner !== r.ctrl || !g.flags['cv:any']) return false;
  const G = CIVIC.grow;
  let lines = 0, levels = 0;
  for (const l of CIVIC.lines) { const lv = g.flags[key(l.id, r.id)] ?? 0; if (lv > 0) { lines++; levels += lv; } }
  const plots = plotsOf(g, r);
  return lines >= plots && levels >= plots * G.levels && keepOf(g, r) > 1 - G.ruin;
}

/**
 * (Towns that grow) A country's month: each of its home towns busy enough counts a month, and one that has counted
 * enough gains a plot. Returns the towns that grew, with a sentence each, for the news.
 */
export function growTowns(g: Game, nat: string): { region: number; words: string }[] {
  if (!townsGrowOn(g) || !g.flags['cv:any']) return [];
  const G = CIVIC.grow, out: { region: number; words: string }[] = [];
  for (const r of g.regions) {
    if (r.ctrl !== nat || r.owner !== nat) continue;
    const grown = g.flags[grownKey(r.id)] ?? 0;
    if (grown >= G.most || !busyTown(g, r)) continue;
    const counted = (g.flags[growingKey(r.id)] ?? 0) + 1;
    if (counted < G.months) { g.flags[growingKey(r.id)] = counted; continue; }
    delete g.flags[growingKey(r.id)];
    g.flags[grownKey(r.id)] = grown + 1;
    out.push({ region: r.id, words: `${townName(r)} has grown: a new building plot is open there.` });
  }
  return out;
}

/** The level of one line of building in a province, 0 when there is none. */
export const civicLevel = (g: Game, line: string, region: number): number => (g.flags['cv:any'] ? g.flags[key(line, region)] ?? 0 : 0);

/** The buildings that stand in a province. */
export function civicAt(g: Game, region: number): { line: CivicLine; level: number }[] {
  if (!g.flags['cv:any']) return [];
  const out: { line: CivicLine; level: number }[] = [];
  for (const l of CIVIC.lines) { const lv = g.flags[key(l.id, region)] ?? 0; if (lv > 0) out.push({ line: l, level: lv }); }
  return out;
}

/** How many building plots the chief place of a province has. */
export const plotsOf = (g: Game, r: Region): number => CIVIC.plots[townSize(g, r)] + grownAt(g, r.id);

const building = (g: Game, nat: string, region: number): Build[] => g.nations[nat]?.queue.filter((b) => b.what === 'civic' && b.region === region) ?? [];

/** How much more a building pays in a rich place than a poor one. */
const placeWorth = (r: Region): number => CIVIC.place.base + LAND[r.terrain] / CIVIC.place.per;

/** What one more level of a line would do here, in a sentence. */
function effectOf(g: Game, l: CivicLine, r: Region, nat: string, keeps: boolean, next = 1): string {
  const own = r.owner === nat;
  const bits: string[] = [];
  // (Town titles: the level that earns the title adds its own and the title's share of all three.)
  const step = titled(g, next) - titled(g, next - 1);
  const cash = (x: number): string => `${Math.round(x * step * 100)}`;
  const pct = (x: number): string => `${Math.round(x * step * 1000) / 10}%`;
  // (A damaged town's shops and offices take less until it is repaired: citydamage.ts.)
  // (A merchant governor makes the town's shops and taxes pay more.)
  const keep = keepOf(g, r) * merchantLift(g, r);
  if (l.money) bits.push(`${cash(l.money * placeWorth(r) * (own ? 1 : OCCUPIED) * keep)} more a month`);
  if (l.trade) bits.push(`trade agreements worth ${pct(l.trade)} more`);
  if (l.sup) bits.push(keeps ? `${(l.sup * step).toFixed(1)} more supplies a month` : `${cash(l.moneyElse ?? 0)} more a month`);
  if (l.research) bits.push(`research ${pct(l.research)} faster`);
  // (Corps are raised on home ground only: a training ground in a conquered town speeds replacements, nothing more.)
  if (l.xp && (own || !settledTownsOn(g))) bits.push('corps raised here start more experienced');
  if (l.drafts) bits.push(`replacements ${pct(l.drafts)} faster`);
  if (l.rest) bits.push(`corps resting here or beside it recover ${pct(l.rest)} faster`);
  if (own && l.tax) bits.push(`${cash(l.tax * keep)} more tax a month`);
  if (own && l.pc) bits.push(`${(l.pc * step).toFixed(2)} political capital a month`);
  if (!own && l.occupiedShare) bits.push(`the province pays ${pct(l.occupiedShare)} more of its worth`);
  const s = bits.join(', ');
  const title = step > 1 && titleOf(g, l.id, r) ? ` It makes ${townName(r)} ${aAn(titleOf(g, l.id, r))} ${titleOf(g, l.id, r).toLowerCase()}: the whole line does a ${CIVIC.titles.bonus === 0.2 ? 'fifth' : `${Math.round(CIVIC.titles.bonus * 100)}%`} more there.` : '';
  return s ? `${s[0].toUpperCase()}${s.slice(1)}.${title}` : title.trim();
}

/** What the levels of a line that stand in a province do for whoever holds it now, in a sentence. */
function doesOf(g: Game, l: CivicLine, r: Region, lv: number, keeps: boolean): string {
  const own = r.owner === r.ctrl;
  // (Town titles) A line at its title's level does the bonus more; the words name the title.
  const named = titled(g, lv) > lv ? titleOf(g, l.id, r) : '';
  lv = titled(g, lv);
  // A conquered town that has settled serves its holder as at home; its pay stays at the conquered share (release 2).
  const serve = own || settledFor(g, r.ctrl, r);
  const share = own ? 1 : OCCUPIED;
  const bits: string[] = [];
  const cash = (x: number): string => `${Math.round(x * 100)}`;
  const pct = (x: number): string => `${Math.round(x * 1000) / 10}%`;
  const keep = keepOf(g, r) * merchantLift(g, r);
  if (l.money) bits.push(`pays ${cash(l.money * lv * placeWorth(r) * share * keep)} a month`);
  if (serve && l.trade) bits.push(`trade agreements worth ${pct(l.trade * lv)} more`);
  if (l.sup) bits.push(keeps ? `sends ${(l.sup * lv * share).toFixed(1)} supplies a month` : `pays ${cash((l.moneyElse ?? 0) * lv * share)} a month`);
  if (serve && l.research) bits.push(`research ${pct(l.research * lv)} faster`);
  if (own && l.xp) bits.push('corps raised here start more experienced');
  if (serve && l.drafts) bits.push(`replacements ${pct(l.drafts * lv)} faster`);
  if (l.rest) bits.push(`corps resting here or beside it recover ${pct(l.rest * lv)} faster`);
  if (own && l.tax) bits.push(`${cash(l.tax * lv * keep)} tax a month`);
  if (own && l.pc) bits.push(`${(l.pc * lv).toFixed(2)} political capital a month`);
  if (!own && l.occupiedShare) bits.push(`the province pays ${pct(l.occupiedShare * lv)} more of its worth`);
  if (!bits.length) return 'Stands idle under occupation.';
  const s = bits.join(', ');
  return `${s[0].toUpperCase()}${s.slice(1)}.${named ? ` As ${aAn(named)} ${named.toLowerCase()} the ${cityOf(g, r) ? 'city' : 'town'} has from it a ${CIVIC.titles.bonus === 0.2 ? 'fifth' : `${Math.round(CIVIC.titles.bonus * 100)}%`} more.` : ''}`;
}

/**
 * (Release 2, a queue for a town: townqueue.ts) What is spoken for in a town beyond what stands there: the level each
 * line will have reached once what is going up and what is queued are built, and the plots they will take.
 */
export interface CivicAhead { level: Record<string, number>; plots: number }

/**
 * Why this nation cannot build the next level of this line here, apart from money; null when it can. Asked with what is
 * spoken for (`ahead`), it answers for a queue: the builders at work there are no reason, and the level and the plots
 * are counted as they will stand once everything ahead of it is built.
 */
export function whyNotCivic(g: Game, nat: string, r: Region | undefined, line: string, ahead?: CivicAhead): string | null {
  const n = g.nations[nat], l = lineOf(line);
  if (!civicRules(g)) return 'Towns are built up in the grand campaign.';
  if (!n?.alive || !r || !l) return 'Nothing can be built there.';
  if (r.ctrl !== nat) return `${r.name} is not yours.`;
  const own = r.owner === nat;
  if (!own && !l.occupied && !settledFor(g, nat, r)) {
    const left = settledTownsOn(g) ? settleLeft(g, nat, r) : 0;
    if (left <= 0) return 'Only administration and medicine can be set up on conquered ground.';
    return `${townName(r)} is still settling after it was taken: every kind of building can go up there in ${left} ${left === 1 ? 'month' : 'months'}. Administration and medicine can be set up now.`;
  }
  const lv = ahead ? Math.max(civicLevel(g, line, r.id), ahead.level[line] ?? 0) : civicLevel(g, line, r.id);
  if (lv >= TOP) return `The ${l.levels[TOP - 1].toLowerCase()} is as far as this goes.`;
  const size = townSize(g, r);
  if (l.size && SIZES.indexOf(size) < SIZES.indexOf(l.size)) return `Needs a ${l.size}: ${townName(r)} is a ${size}.`;
  if (l.ground && !l.ground.includes(r.terrain)) return 'The ground here will not carry it.';
  // (A line in rubble keeps its plot: rebuilding it takes no other.)
  const rubble = rubbleOf(g, line, r.id) > 0;
  if (ahead) return lv === 0 && !rubble && ahead.plots >= plotsOf(g, r) ? `Every building plot at ${townName(r)} is taken or spoken for. A bigger place has more.` : null;
  const busy = building(g, nat, r.id);
  if (busy.length >= gangsAt(g, r.id)) return `The builders at ${townName(r)} are busy with the ${busy[0].name.split(' at ')[0].toLowerCase()}${busy.length > 1 ? ` and the ${busy[1].name.split(' at ')[0].toLowerCase()}` : ''}.`;
  // (A second builders' yard puts up two buildings at once, never two levels of one line.)
  const same = busy.find((b) => b.item === line);
  if (same) return `The builders at ${townName(r)} are already at work on the ${same.name.split(' at ')[0].toLowerCase()}: one level at a time.`;
  if (lv === 0 && !rubble && plotsTaken(g, nat, r) >= plotsOf(g, r)) return `Every building plot at ${townName(r)} is taken. A bigger place has more.`;
  return null;
}

/** (Release 2, townqueue.ts) The building going up in a province for this nation, or null when the builders there are free. */
export const civicGoing = (g: Game, nat: string, region: number): Build | null => building(g, nat, region)[0] ?? null;

/** (A second builders' yard) Every building going up in a province for this nation: one, or two with a yard. */
export const civicGoingAll = (g: Game, nat: string, region: number): Build[] => building(g, nat, region);

/** (A second builders' yard) True while every gang of builders in a town is at work, so that nothing more can start there. */
export const buildersFull = (g: Game, nat: string, region: number): boolean => building(g, nat, region).length >= gangsAt(g, region);

/** (Release 2, townqueue.ts) A line of building by its id ('market'), or undefined. */
export const civicLine = (id: string): CivicLine | undefined => lineOf(id);

export interface CivicOffer {
  /** (Bombed buildings) True where this level lies in rubble and is rebuilt for less; (town titles) the title it earns the town, or ''. */
  repair?: boolean;
  title?: string;
  /** The line ('market'), its name ('Commerce') and the level this order would raise ('Merchant quarter', 2). */
  line: string;
  name: string;
  label: string;
  level: number;
  /** The level that stands now, 0 for none, and its name. */
  has: number;
  hasLabel: string;
  cost: number;
  months: number;
  /** What the next level would do here, and what the line is, each in a sentence. */
  effect: string;
  blurb: string;
  /** Why it cannot be ordered now, or null. 'poor' is true when money is the only thing in the way. */
  why: string | null;
  poor: boolean;
}

/** Every line of building, as an offer for this province: what the next level is, costs and does, or why not. */
export function civicOffers(g: Game, nat: string, region: number, keeps = false): CivicOffer[] {
  const r = g.regions[region], n = g.nations[nat];
  if (!r || !n) return [];
  return CIVIC.lines.map((l) => {
    const has = civicLevel(g, l.id, region);
    const next = Math.min(TOP, has + 1);
    const { cost, months, repair } = civicPrice(g, l, region, next);
    let why = whyNotCivic(g, nat, r, l.id);
    const poor = why === null && n.pp < cost;
    if (poor) why = 'The treasury cannot cover it.';
    const title = titlesOn(g) && has < CIVIC.titles.level && next >= CIVIC.titles.level ? titleOf(g, l.id, r) : '';
    const out: CivicOffer = { line: l.id, name: l.name, label: l.levels[next - 1], level: next, has, hasLabel: has ? l.levels[has - 1] : '', cost, months, effect: effectOf(g, l, r, nat, keeps, next), blurb: l.blurb, why, poor };
    // (The three ideas' marks only where they apply, so that an offer without them is the offer it always was.)
    if (repair) out.repair = true;
    if (title) out.title = title;
    return out;
  });
}

export interface PlotView {
  /** The line that stands on the plot, or null for a free plot. */
  line: string | null;
  name: string;
  label: string;
  level: number;
  /** True while the next level (or the first) is being built, and the month it is due. */
  building: boolean;
  due: number;
  /** What the levels that stand do for the holder now, in a sentence; empty for a free plot or a first level still building. */
  does: string;
  /** (Bombed buildings) The levels of it lying in rubble, to be rebuilt; set only where there are any. */
  rubble?: number;
}

/** A province's building plots in order: what stands, what is being built, and the free ones. */
export function plotsAt(g: Game, region: number, keeps = false): PlotView[] {
  const r = g.regions[region];
  if (!r || !civicRules(g)) return [];
  const busy = building(g, r.ctrl, region);
  const out: PlotView[] = civicAt(g, region).map(({ line, level }) => {
    const b = busy.find((x) => x.item === line.id);
    const p: PlotView = { line: line.id, name: line.name, label: line.levels[level - 1], level, building: !!b, due: b?.eta ?? -1, does: doesOf(g, line, r, level, keeps) };
    const rubble = rubbleOf(g, line.id, region);
    if (rubble > 0) p.rubble = rubble;
    return p;
  });
  // (Bombed buildings) A line flattened to its plot keeps the plot, in rubble, until it is rebuilt.
  if (bombedOn(g)) for (const l of CIVIC.lines) {
    const rubble = rubbleOf(g, l.id, region);
    if (rubble <= 0 || out.some((p) => p.line === l.id)) continue;
    const b = busy.find((x) => x.item === l.id);
    out.push({ line: l.id, name: l.name, label: l.levels[0], level: 0, building: !!b, due: b?.eta ?? -1, does: '', rubble });
  }
  for (const b of busy) {
    if (out.some((p) => p.line === b.item)) continue;
    const l = lineOf(b.item ?? '');
    if (l) out.push({ line: l.id, name: l.name, label: l.levels[0], level: 0, building: true, due: b.eta, does: '' });
  }
  const plots = Math.max(plotsOf(g, r), out.length);
  while (out.length < plots) out.push({ line: null, name: '', label: '', level: 0, building: false, due: -1, does: '' });
  return out;
}

/** Orders the next level of a line of building in a province. The price is paid now. */
export function orderCivic(g: Game, nat: string, region: number, line: string): Build | null {
  const n = g.nations[nat], r = g.regions[region], l = lineOf(line);
  if (!n || !r || !l || whyNotCivic(g, nat, r, line) !== null) return null;
  const next = civicLevel(g, line, region) + 1;
  const { cost, months } = civicPrice(g, l, region, next);
  if (n.pp < cost) return null;
  n.pp -= cost;
  const b: Build = { id: g.nextBuild++, what: 'civic', item: line, name: `${l.levels[next - 1]} at ${townName(r)}`, region, ordered: g.turn, eta: g.turn + months, cost };
  n.queue.push(b);
  return b;
}

/** Hands over a building that is finished. Returns the news of it, or null if the ground was lost meanwhile. */
export function deliverCivic(g: Game, nat: string, b: Build): string | null {
  const r = g.regions[b.region], l = lineOf(b.item ?? '');
  if (!r || !l || r.ctrl !== nat) return null;
  const lv = Math.min(TOP, civicLevel(g, l.id, r.id) + 1);
  g.flags['cv:any'] = 1;
  g.flags[key(l.id, r.id)] = lv;
  // (Bombed buildings) A level rebuilt out of the rubble clears that much of it.
  const rubble = rubbleOf(g, l.id, r.id);
  if (rubble > 0) { if (rubble <= 1) delete g.flags[rubbleKey(l.id, r.id)]; else g.flags[rubbleKey(l.id, r.id)] = rubble - 1; }
  // (Town titles) The level that earns the town its title says so.
  const title = titlesOn(g) && lv === CIVIC.titles.level && titleOf(g, l.id, r) ? ` ${townName(r)} is now ${aAn(titleOf(g, l.id, r))} ${titleOf(g, l.id, r).toLowerCase()}.` : '';
  // (The campaign playtest of 22 December 2026: "The cooperative farms at Craiova is finished." A name in the plural takes
  // "are": the cooperative farms, the granaries, the food works, the barracks.)
  const what = l.levels[lv - 1].toLowerCase();
  return `The ${what} at ${townName(r)} ${what.endsWith('s') ? 'are' : 'is'} ${rubble > 0 ? 'rebuilt' : 'finished'}.${title}`;
}

// ---- What the buildings are worth ---------------------------------------------------------------------

export interface CivicSum {
  /** Money a month from commerce, from farming (a country that keeps no stocks) and from taxes. */
  commerce: number; farms: number; tax: number;
  /** Supplies a month, for a power that keeps stocks. */
  sup: number;
  /** Shares added to research speed, replacements and the worth of trade agreements; political capital a month; trading houses. */
  research: number; drafts: number; trade: number; pc: number; houses: number;
  count: number;
}

const ZERO: CivicSum = { commerce: 0, farms: 0, tax: 0, sup: 0, research: 0, drafts: 0, trade: 0, pc: 0, houses: 0, count: 0 };

/** One line's money in one town for civicSum's 'each': its province, whether it is shops or taxes, and what it pays before the town's damage and its governor. */
export type CivicPay = (r: Region, kind: 'commerce' | 'tax', pays: number) => void;

/** What a town's damage leaves of its shops' and offices' pay, with its governor's lift. */
export const civicKeep = (g: Game, r: Region): number => keepOf(g, r) * merchantLift(g, r);

/**
 * Everything a nation's buildings add up to this month. 'keeps' says whether it is a power that keeps stocks of supplies.
 * 'each' is told every sum of money as it is added, in the order it is added (economy.ts, incomeBook).
 */
export function civicSum(g: Game, nat: string, keeps = false, each?: CivicPay): CivicSum {
  const L = each ? null : lookAt(g);
  return L ? L.once(`civic:${nat}:${keeps}`, () => sumNow(g, nat, keeps)) : sumNow(g, nat, keeps, each);
}
function sumNow(g: Game, nat: string, keeps: boolean, each?: CivicPay): CivicSum {
  if (!g.flags['cv:any'] || !civicRules(g)) return ZERO;
  const s: CivicSum = { ...ZERO };
  const C = CIVIC.caps;
  for (const r of g.regions) {
    if (r.ctrl !== nat) continue;
    const own = r.owner === nat;
    // A damaged town's shops and offices take that much less until it is repaired (citydamage.ts); farms lie outside it.
    // (A merchant governor: the shops and the taxes pay more.)
    // (Asked where a line stands that pays: most of a great power's provinces have none.)
    let keep = -1;
    for (const l of CIVIC.lines) {
      const at = g.flags[key(l.id, r.id)] ?? 0;
      if (at <= 0) continue;
      s.count++;
      // (Town titles: a line at its title's level does the bonus more; the trading house still opens at its own level.)
      const lv = at >= TOP ? titled(g, at) : at;
      if (l.money) {
        const pays = l.money * lv * placeWorth(r) * (own ? 1 : OCCUPIED);
        if (keep < 0) keep = civicKeep(g, r);
        s.commerce += pays * keep;
        each?.(r, 'commerce', pays);
      }
      if (l.sup) { if (keeps) s.sup += l.sup * lv * (own ? 1 : OCCUPIED); else s.farms += (l.moneyElse ?? 0) * lv * (own ? 1 : OCCUPIED); }
      // A conquered town that has settled serves its holder as at home (release 2): its learning, training and trade
      // houses count. Its taxes and political capital stay with home ground: there its administration adds the
      // conquered share instead (economy.ts), so each is counted once.
      if (!own && !settledFor(g, nat, r)) continue;
      if (l.trade) s.trade += l.trade * lv;
      if (l.house && at >= l.house && (r.port || g.nations[nat].capital === r.id)) s.houses++;
      if (l.research) s.research += l.research * lv;
      if (l.drafts) s.drafts += l.drafts * lv;
      if (!own) continue;
      if (l.tax) {
        const pays = l.tax * lv;
        if (keep < 0) keep = civicKeep(g, r);
        s.tax += pays * keep;
        each?.(r, 'tax', pays);
      }
      if (l.pc) s.pc += l.pc * lv;
    }
  }
  s.research = Math.min(C.research, s.research);
  s.drafts = Math.min(C.drafts, s.drafts);
  s.trade = Math.min(C.trade, s.trade);
  s.pc = Math.min(C.pc, s.pc);
  s.houses = Math.min(C.houses, s.houses);
  return s;
}

/**
 * What a town's buildings pay in money each month to the nation that holds it, as they would standing whole: its
 * commerce and its taxes (damaged cities, repairs.ts, price a repair by what the damage takes from them).
 */
export function townMoney(g: Game, r: Region, nat: string = r.ctrl): number {
  if (!g.flags['cv:any'] || !civicRules(g)) return 0;
  const own = r.owner === nat;
  let m = 0;
  for (const l of CIVIC.lines) {
    const lv = titled(g, g.flags[key(l.id, r.id)] ?? 0);
    if (lv <= 0) continue;
    if (l.money) m += l.money * lv * placeWorth(r) * (own ? 1 : OCCUPIED);
    if (own && l.tax) m += l.tax * lv;
  }
  return m * merchantLift(g, r);
}

/**
 * civicSum's houses alone (the trading houses a nation's buildings open), without adding up the rest: asked of every
 * country in turn whenever trade is weighed. Counted as civicSum counts them.
 */
export function civicHouses(g: Game, nat: string): number {
  if (!g.flags['cv:any'] || !civicRules(g)) return 0;
  let houses = 0;
  const cap = g.nations[nat]?.capital;
  for (const r of g.regions) {
    // Only a harbour town or the capital opens one.
    if (!(r.port || cap === r.id) || r.ctrl !== nat || (r.owner !== nat && !settledFor(g, nat, r))) continue;
    for (const l of CIVIC.lines) {
      if (!l.house) continue;
      const lv = g.flags[key(l.id, r.id)] ?? 0;
      if (lv > 0 && lv >= l.house) houses++;
    }
  }
  return Math.min(CIVIC.caps.houses, houses);
}

/** How fast a nation's research teams work: 1 with no schools. */
export const researchSpeed = (g: Game, nat: string): number => 1 + civicSum(g, nat).research;

/** How much faster replacements reach a nation's army for its training grounds: 1 with none. */
export const civicDrafts = (g: Game, nat: string): number => 1 + civicSum(g, nat).drafts;

/** The experience a training ground adds to a corps raised in this province. */
export function campXp(g: Game, region: number): number {
  const l = lineOf('camp');
  return l?.xp ? l.xp * titled(g, civicLevel(g, 'camp', region)) : 0;
}

/** The best hospital within reach of a corps: in its own province or a neighbouring one its side holds. */
export function hospitalNear(g: Game, c: Corps, friendly: (holder: string) => boolean): number {
  if (!g.flags['cv:any'] || !civicRules(g)) return 0;
  const r = g.regions[c.reg];
  let best = friendly(r.ctrl) ? civicLevel(g, 'hospital', r.id) : 0;
  for (const j of r.nb) if (friendly(g.regions[j].ctrl)) best = Math.max(best, civicLevel(g, 'hospital', j));
  // (Town titles: a hospital town's wards do the bonus more.)
  return titled(g, best);
}

/** What a hospital of this level adds to the drafts that reach a resting corps (a multiplier) and to the rest it gets back. */
export function hospitalWorth(level: number): { drafts: number; org: number } {
  const l = lineOf('hospital');
  return { drafts: 1 + (l?.rest ?? 0) * level, org: (l?.org ?? 0) * level };
}

/** The share of a conquered province's worth that an administration adds to what reaches the treasury. */
export function hallShare(g: Game, r: Region): number {
  const l = lineOf('hall');
  // (A hard-liner governor keeps order on conquered ground: the province pays more of its worth.)
  const hard = r.owner !== r.ctrl && governorOf(g, r) === 'hard' ? CIVIC.governors.hard.occupied : 0;
  return (l?.occupiedShare ? l.occupiedShare * titled(g, civicLevel(g, 'hall', r.id)) : 0) + hard;
}

// ---- The staff's advice, read without ordering (release 2, the home front board) ---------------------------

/**
 * (Release 2; Brian, 25 November 2026: "easy to manage the cities"; the design director the same day: "the best
 * building for each town is the staff's own pick, so the player sees the same advice the computer acts on".) The lines
 * of building in the order a staff would take them up next for this nation (the line furthest behind its weight in
 * the mix first; a line the mix leaves out last), and its home provinces as the staff ranks them, richest first. It is
 * the working-out civicAI makes each month, and it orders nothing and writes nothing.
 */
export function civicAdvice(g: Game, nat: string): { lines: string[]; home: number[] } {
  const n = g.nations[nat];
  if (!civicRules(g) || !n?.alive) return { lines: [], home: [] };
  const A = CIVIC.ai;
  const worth = (r: Region): number => (n.capital === r.id ? 100 : 0) + r.vp * 3 + r.fac * 2 + LAND[r.terrain] * 10 + (r.port ? 1 : 0);
  const home = g.regions.filter((r) => r.ctrl === nat && r.owner === nat).sort((a, b) => worth(b) - worth(a) || a.id - b.id);
  const built = levelsBuilt(g, n, home);
  const lines = Object.keys(A.mix).sort((x, y) => (built[x] ?? 0) / A.mix[x] - (built[y] ?? 0) / A.mix[y] || A.mix[y] - A.mix[x]);
  for (const l of CIVIC.lines) if (!lines.includes(l.id)) lines.push(l.id);
  return { lines, home: home.map((r) => r.id) };
}

/** (Release 2, the home front board's chip.) How many of the provinces this nation holds could be given a building now: the builders free, a line open there and the treasury able to pay for it. It orders nothing and writes nothing. */
export function civicReady(g: Game, nat: string): number {
  const n = g.nations[nat];
  if (!civicRules(g) || !n?.alive) return 0;
  let count = 0;
  for (const r of g.regions) {
    if (r.ctrl !== nat) continue;
    if (CIVIC.lines.some((l) => { const lv = civicLevel(g, l.id, r.id); return lv < TOP && l.cost[lv] <= n.pp && whyNotCivic(g, nat, r, l.id) === null; })) count++;
  }
  return count;
}

/**
 * (Release 2; the Pacific playtest of 24 December 2026, find A2: "231 TOWNS CAN BUILD" stood on America's list while the
 * treasury paid for one.) `ready` counts every province that could be given a building if it were the only one, at the
 * price its board shows; `pays` is how many of them the treasury could give one this month, the cheapest building of
 * each, cheapest first, until the money is spent. It orders nothing and writes nothing.
 */
export function civicReach(g: Game, nat: string): { ready: number; pays: number } {
  const n = g.nations[nat];
  if (!civicRules(g) || !n?.alive) return { ready: 0, pays: 0 };
  const least: number[] = [];
  for (const r of g.regions) {
    if (r.ctrl !== nat) continue;
    // (Cheapest first, so that the first line the ground takes is the province's cheapest and the rest are not asked.)
    const lines = CIVIC.lines.map((l) => { const lv = civicLevel(g, l.id, r.id); return { id: l.id, cost: lv < TOP ? civicPrice(g, l, r.id, lv + 1).cost : Infinity }; }).filter((l) => l.cost <= n.pp).sort((a, b) => a.cost - b.cost);
    const l = lines.find((x) => whyNotCivic(g, nat, r, x.id) === null);
    if (l) least.push(l.cost);
  }
  least.sort((a, b) => a - b);
  let left = n.pp, pays = 0;
  while (pays < least.length && least[pays] <= left + 1e-9) left -= least[pays++];
  return { ready: least.length, pays };
}

// ---- The computer's builders --------------------------------------------------------------------------

/** How many levels of each line these home provinces have, counting what is on order. */
function levelsBuilt(g: Game, n: Nation, home: Region[]): Record<string, number> {
  const built: Record<string, number> = {};
  for (const r of home) for (const { line, level } of civicAt(g, r.id)) built[line.id] = (built[line.id] ?? 0) + level;
  for (const b of n.queue) if (b.what === 'civic' && b.item) built[b.item] = (built[b.item] ?? 0) + 1;
  return built;
}

/** (Release 2, townqueue.ts) These towns less the ones the player has queued buildings for: those are his, and nobody builds there for him. */
function notSpoken(g: Game, nat: string, home: Region[]): Region[] {
  const spoken = g.townQueue?.[nat];
  return spoken?.length ? home.filter((r) => !spoken.some((q) => q.region === r.id)) : home;
}

/**
 * What a country's builders put up next, and where: the one chooser, for the computer's countries and the player's
 * staff (civicAI) and for the staff's building plan he orders by hand (civicPlan). The line furthest behind its weight
 * in the mix (`built`, the levels it has already), in the first of these towns (richest first) that can take it.
 * Money apart; null when nothing can go up anywhere.
 */
function civicNext(g: Game, nat: string, towns: Region[], built: Record<string, number>, keeps: boolean): { r: Region; o: CivicOffer } | null {
  const mix = CIVIC.ai.mix;
  const lines = Object.keys(mix).sort((x, y) => (built[x] ?? 0) / mix[x] - (built[y] ?? 0) / mix[y] || mix[y] - mix[x]);
  // (Bombed buildings) What the bombs brought down is rebuilt first: it is cheaper than anything new.
  if (bombedOn(g)) {
    for (const r of towns) {
      if (!CIVIC.lines.some((l) => rubbleOf(g, l.id, r.id) > 0)) continue;
      const o = civicOffers(g, nat, r.id, keeps).find((x) => x.repair && (x.why === null || x.poor));
      if (o) return { r, o };
    }
  }
  for (const line of lines) {
    for (const r of towns) {
      // (the plain question first: an offer writes out what every line would do there, and is asked of a town that can take this one)
      if (whyNotCivic(g, nat, r, line) !== null) continue;
      const o = civicOffers(g, nat, r.id, keeps).find((x) => x.line === line);
      if (o && (o.why === null || o.poor)) return { r, o };
    }
  }
  return null;
}

/** One order of the staff's building plan: the building, its town, its price and its months. */
export interface CivicOrder { region: number; line: string; label: string; town: string; cost: number; months: number; repair: boolean }

/**
 * (Release 2; the campaign playtest of 24 December 2026, find 9: "27,548 in hand in May 1941; 71 to 87 towns 'can
 * build', one press each".) THE STAFF'S BUILDING PLAN: what this country's builders would order one after another with
 * the treasury it has, down to `leave`, by the chooser every computer country builds by (civicNext), asked of all its
 * home towns and not only the richest 30. A smaller budget is the same list cut short. Each is truly ordered here,
 * through orderCivic, so that the next is chosen as it would be after it, and all of it is taken back before this
 * returns: the war is left as it was. `shut`: a town where nothing should be begun now, by its province.
 */
export const civicPlan = (g: Game, nat: string, leave: number, keeps = false, shut?: (region: number) => boolean): CivicOrder[] => whatIf(() => planNow(g, nat, leave, keeps, shut));
function planNow(g: Game, nat: string, leave: number, keeps: boolean, shut?: (region: number) => boolean): CivicOrder[] {
  const n = g.nations[nat], out: CivicOrder[] = [];
  if (!civicRules(g) || !n?.alive || n.capital < 0) return out;
  const home = civicAdvice(g, nat).home.map((id) => g.regions[id]);
  const built = levelsBuilt(g, n, home);
  let open = notSpoken(g, nat, home);
  if (shut) open = open.filter((r) => !shut(r.id));
  const pp = n.pp, queued = n.queue.length, next = g.nextBuild;
  try {
    for (;;) {
      const pick = civicNext(g, nat, open, built, keeps);
      if (!pick || n.pp < pick.o.cost + leave || !orderCivic(g, nat, pick.r.id, pick.o.line)) break;
      out.push({ region: pick.r.id, line: pick.o.line, label: pick.o.label, town: townName(pick.r), cost: pick.o.cost, months: pick.o.months, repair: !!pick.o.repair });
      built[pick.o.line] = (built[pick.o.line] ?? 0) + 1;
      // (its builders all at work, nothing more can be chosen there: it is not asked again)
      if (buildersFull(g, nat, pick.r.id)) open = open.filter((r) => r !== pick.r);
    }
  } finally { n.pp = pp; n.queue.length = queued; g.nextBuild = next; }
  return out;
}

/**
 * A computer-run nation's building for the month. It sets aside a share of what it earned, and when that covers
 * the best building on offer and the treasury can spare it, orders it: one at a time, richest places first.
 */
export function civicAI(g: Game, nat: string, earned: number, keeps = false, wait = false): void {
  const n = g.nations[nat];
  if (!civicRules(g) || byHand(g, nat, 'towns') || !n?.alive || n.capital < 0) return;
  const A = CIVIC.ai, purse = `cvb:${nat}`;
  g.flags[purse] = (g.flags[purse] ?? 0) + Math.max(0, earned) * A.share;
  // Guns before town halls: while the staff is saving for the artillery its front is asking for, the builders wait.
  if (wait) return;
  const worth = (r: Region): number => (g.nations[nat].capital === r.id ? 100 : 0) + r.vp * 3 + r.fac * 2 + LAND[r.terrain] * 10 + (r.port ? 1 : 0);
  const home = g.regions.filter((r) => r.ctrl === nat && r.owner === nat).sort((a, b) => worth(b) - worth(a) || a.id - b.id);
  // (Release 2, Brian 9 December 2026) Shelters first where the bombs have been falling, then a governor: each paid
  // from the builders' purse, one a month, never below the reserve.
  const spare = (cost: number): boolean => (g.flags[purse] ?? 0) >= cost && n.pp >= cost + A.reserve;
  if (sheltersOn(g) && bombedOn(g) && spare(CIVIC.shelters.cost)) {
    const hit = home.slice(0, 30).find((r) => {
      const when = lastHit(g, r);
      if (when === undefined || g.turn - when > CIVIC.shelters.recent) return false;
      const levels = civicAt(g, r.id).reduce((t, x) => t + x.level, 0);
      return levels >= 2 && whyNotShelter(g, nat, r.id) === null;
    });
    if (hit && buyShelter(g, nat, hit.id)) g.flags[purse] -= CIVIC.shelters.cost;
  }
  if (governorsOn(g) && spare(CIVIC.governors.cost) && governorsOf(g, nat).length < governorsMost(g, nat)) {
    const town = home.slice(0, 30).find((r) => !governorOf(g, r) && civicAt(g, r.id).length > 0);
    if (town) {
      const kind: GovernorKind = civicLevel(g, 'market', town.id) > 0 ? 'merchant' : 'builder';
      if (appointGovernor(g, nat, town.id, kind)) g.flags[purse] -= CIVIC.governors.cost;
    }
  }
  // A big country has more builders: one gang at work for every 'gang' home provinces, and always one.
  const gangs = 1 + Math.floor(home.length / A.gang);
  // How many levels of each line it has already, counting what is on order: the line furthest behind its weight in the mix comes next.
  const built = levelsBuilt(g, n, home);
  // (Release 2, townqueue.ts) A town the player has queued buildings for is his: the staff builds only where nothing is queued.
  const open = notSpoken(g, nat, home);
  for (let k = n.queue.filter((b) => b.what === 'civic').length; k < gangs; k++) {
    const have = g.flags[purse];
    const pick = civicNext(g, nat, open.slice(0, 30), built, keeps);
    if (!pick || have < pick.o.cost || n.pp < pick.o.cost + A.reserve) return;
    if (!orderCivic(g, nat, pick.r.id, pick.o.line)) return;
    g.flags[purse] = have - pick.o.cost;
    built[pick.o.line] = (built[pick.o.line] ?? 0) + 1;
  }
}
