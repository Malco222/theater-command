// Under the storm (release 2; Brian, 23 December 2026 03:45Z, "keep going" to five ideas, this one: "an army waits to
// attack until a storm grounds the enemy's planes"). The numbers are in data/campaign/stormwait.json.
//
// Each month every part of the world has a clear sky, cloud or a closed one, under which nothing flies (weather.ts). A
// country may tell the army in one province to wait for the closed sky over an enemy province next door. It hides, and
// every month it makes readier. When the storm comes over the target the army can go in: neither side's aircraft fly
// anyway, and the blow falls on a line that did not see it coming. It takes part of the worth out of a prepared defence
// and adds a little to the attack (game.ts assess), the more the longer it hid.
//
// The price is the army itself: it stands where it is while the months go by, no storm is promised, and every month the
// enemy may notice (most under a clear sky, or where he has an agent). Then the hiding starts again from nothing. An
// order to march, a battle, or the order taken back ends it.
//
// The player is told as his month opens under the storm, and leads the attack himself or lets it go in as he ends the
// month (turn.ts stormGoesIn). The computer's staffs do the same on what they know (stormstaff.ts). The draws are the
// campaign's seed's own, never the game's dice. The whole of it is behind the flag 'stormwait' (the Options row 'Attack
// under a storm') and needs the weather. Off, nobody waits and every war is the war without it.

import data from '../../data/campaign/stormwait.json';
import { Rng, hashString } from '../core/rng';
import { allied, atWar, corpsBase, fights, headline, hostileUnits, placeName, theName } from './game';
import { silenceFound, silenceSought } from './radiosilence';
import { oddsOf, skyAt, weatherOn, zoneName, zoneOfRegion } from './weather';
import { skyTold } from './wxstations';
import type { Corps, Game, Region, StormWait } from './types';

export const STORM = data as unknown as {
  most: number; ready: number[]; surprise: number; attack: number;
  seen: { clear: number; cloud: number; closed: number; agent: number };
  hold: number; ahead: number;
  ai: { at: number; least: number; most: number; plain: number; sure: number; go: number; strike: number; gain: number; storm: number; months: number };
};

/** The switch as he set it, whether or not there is any weather for it. */
export const stormWaitSet = (g: Game): boolean => g.flags.open === 1 && g.flags.stormwait === 1;
/** Armies can wait for a storm: the switch is on, and so is the weather. */
export const stormWaitOn = (g: Game): boolean => stormWaitSet(g) && weatherOn(g);

/** The Options switch. Off, every army that waits is free again. */
export function setStormWait(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.stormwait = 1;
  else { delete g.flags.stormwait; delete g.waits; }
  return stormWaitSet(g) === on;
}

/** A draw of the campaign's seed's own for this rule. */
export const waitDraw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`stormwait:${g.seed}:${key.join(':')}`)).next();
const listOf = (g: Game): StormWait[] => (g.waits && stormWaitOn(g) ? g.waits : []);
const corpsOf = (g: Game, id: number): Corps | undefined => g.corps.find((c) => c.id === id);

// ---- Who waits, and how ready he is -------------------------------------------------------------------------------

/** Every army of a country that waits for a storm. */
export const waitsOf = (g: Game, nat: string): StormWait[] => listOf(g).filter((w) => w.nat === nat);
/** The corps of an army that still wait with it: alive, in the field, and where they were told. */
export const waitingCorps = (g: Game, w: StormWait): Corps[] => w.corps.map((id) => corpsOf(g, id)).filter((c): c is Corps => !!c && !c.dead && c.reg === w.from && c.town === undefined);
/** The order a corps waits under, or undefined. */
export function waitOf(g: Game, c: Corps): StormWait | undefined {
  if (!g.waits) return undefined;
  return listOf(g).find((w) => w.from === c.reg && w.corps.includes(c.id));
}
export const waitsForStorm = (g: Game, c: Corps): boolean => waitOf(g, c) !== undefined;

/** The months an army has been hiding. */
export const monthsHid = (g: Game, w: StormWait): number => Math.max(0, g.turn - w.since);
/** How ready so many months of hiding make an army, 0 to 1. */
export const readyAfter = (months: number): number => (months <= 0 ? STORM.ready[0] : STORM.ready[Math.min(months, STORM.ready.length - 1)]);

/** How much of an attack comes out of the storm unseen, 0 to 1: the share of it that waited for this target, by how ready it is. 0 under any other sky. */
export function outOfTheStorm(g: Game, attackers: Corps[], target: Region): number {
  if (!g.waits?.length || !stormWaitOn(g) || skyAt(g, target.id) !== 'closed') return 0;
  let all = 0, hid = 0;
  for (const c of attackers) {
    const weight = corpsBase(g, c), w = waitOf(g, c);
    all += weight;
    if (w && w.to === target.id && !c.fought) hid += weight * readyAfter(monthsHid(g, w));
  }
  return all > 0 ? hid / all : 0;
}

// ---- The storm to come --------------------------------------------------------------------------------------------

/** The chance of a closed sky over a province in the month so many ahead, as this country's forecast has it: known where its stations tell it, the season's odds where not. */
export function stormChance(g: Game, nat: string, reg: number, ahead: number): number {
  const zone = zoneOfRegion(g, reg);
  if (zone < 0) return 0;
  const told = ahead === 1 ? skyTold(g, nat, zone) : null;
  return told ? (told === 'closed' ? 1 : 0) : oddsOf(zone, g.turn + ahead)[2] / 10;
}
/** The chance of at least one storm there in the coming months. */
export function stormWithin(g: Game, nat: string, reg: number, months = STORM.ahead): number {
  let none = 1;
  for (let k = 1; k <= months; k++) none *= 1 - stormChance(g, nat, reg, k);
  return 1 - none;
}

/** The chance this month that the enemy next door notices an army making ready. One of the player's that is off the air as well (radiosilence.ts) is looked for once, at the larger of the two chances. */
export function seenChance(g: Game, w: StormWait): number {
  const own = Math.min(1, STORM.seen[skyAt(g, w.from)] + (agentThere(g, w) ? STORM.seen.agent : 0));
  return w.nat === g.human ? Math.max(own, silenceSought(g, w.from)) : own;
}
/** True where somebody at war with the army's country has an agent in the province it hides in. */
const agentThere = (g: Game, w: StormWait): boolean =>
  (!!g.human && atWar(g, g.human, w.nat) && g.intel.agents.some((a) => a.reg === w.from && a.ready <= g.turn))
  || !!g.intel.foes?.some((f) => f.reg === w.from && f.found === undefined && atWar(g, f.nat, w.nat));

// ---- The orders ----------------------------------------------------------------------------------------------------

/** A corps this country could tell to wait: in the field and under its command. */
export const inHand = (c: Corps, nat: string): boolean => !c.dead && (c.nat === nat || c.joint === nat) && c.kind !== 'fort' && c.town === undefined && c.leave === undefined;

/** Why these corps cannot be told to wait for a storm over a province, or null. */
export function whyNotWait(g: Game, nat: string, corps: Corps[], to: number): string | null {
  if (!stormWaitSet(g)) return 'Attacking under a storm is switched off in Options.';
  if (!weatherOn(g)) return 'Armies wait for a storm only with the weather on.';
  const target = g.regions[to], able = corps.filter((c) => inHand(c, nat));
  if (!target || !able.length) return 'Pick the army that is to wait first.';
  const from = able[0].reg, name = placeName(target.name);
  if (able.some((c) => c.reg !== from)) return 'One army waits at a time: pick corps that stand together.';
  if (!g.regions[from].nb.includes(to)) return `${name} is not next to your army.`;
  if (!able.some(fights)) return 'Guns and engineers do not attack alone: a fighting corps has to wait with them.';
  // (The campaign playtest of 24 December 2026, second look: at Brussels, a friend's town with the enemy round it, this
  // read "You are not at war with whoever holds Brussels". The order is given only against ground the enemy holds, and
  // it is forgotten where he does not (settleWaits); the army round a friend's town is attacked in the ordinary way.)
  if (!atWar(g, nat, target.ctrl)) {
    if (allied(g, nat, target.ctrl) && hostileUnits(g, target, nat).length) return `The enemy besieges ${name}, and the town is still ${target.ctrl === nat ? 'yours' : "your ally's"}. An army waits for a storm only against ground the enemy holds: to raise the siege, attack without waiting.`;
    return target.ctrl === nat ? `You are not at war at ${name}: it is your own ground.` : `You are not at war with ${theName(g.nations[target.ctrl])}, which holds ${name}.`;
  }
  if (!hostileUnits(g, target, nat).length) return `No enemy troops stand at ${name}: march in to take it.`;
  const mine = waitsOf(g, nat), here = mine.find((w) => w.from === from && w.to === to);
  if (here && able.every((c) => here.corps.includes(c.id))) return `This army already waits for a storm over ${name}.`;
  if (skyAt(g, to) === 'closed') return `The storm is over ${name} now: attack this month.`;
  if (stormWithin(g, nat, to, 6) <= 0) return `No storm closes the sky over ${name} in the next six months.`;
  if (!here && mine.filter((w) => w.from !== from).length >= STORM.most) return `${STORM.most} of your armies wait for a storm already, and your staff can hide no more.`;
  return null;
}

/** Tells an army to wait for a storm over an enemy province next door. Returns why not, or null when it is done. */
export function waitForStorm(g: Game, nat: string, corps: Corps[], to: number): string | null {
  const why = whyNotWait(g, nat, corps, to);
  if (why) return why;
  const able = corps.filter((c) => inHand(c, nat)), from = able[0].reg;
  const here = waitsOf(g, nat).find((w) => w.from === from && w.to === to);
  // (An army waits for one place: whoever waited for another from here now waits for this.)
  for (const c of able) leave(g, c);
  const ids = [...new Set([...(here?.corps ?? []), ...able.map((c) => c.id)])].sort((a, b) => a - b);
  // (Corps that join an army in hiding are hidden from the day they come, and the whole is as ready as its newest part.)
  const w: StormWait = { nat, from, to, since: g.turn, told: g.turn, corps: ids };
  (g.waits ??= []).push(w);
  g.waits = g.waits.filter((x) => x === w || !(x.nat === nat && x.from === from && x.to === to));
  return null;
}

/** Takes the order back from the army in a province. */
export function endWait(g: Game, nat: string, from: number): string | null {
  const had = waitsOf(g, nat).filter((w) => w.from === from);
  if (!had.length) return 'No army of yours waits for a storm there.';
  dropWaits(g, had);
  return null;
}

export function dropWaits(g: Game, gone: StormWait[]): void {
  g.waits = (g.waits ?? []).filter((w) => !gone.includes(w));
  if (!g.waits.length) delete g.waits;
}
function leave(g: Game, c: Corps): void {
  for (const w of g.waits ?? []) if (w.corps.includes(c.id)) w.corps = w.corps.filter((id) => id !== c.id);
  dropWaits(g, (g.waits ?? []).filter((w) => !w.corps.length));
}

/** Orders that no longer hold are forgotten: the army has marched, fought or fallen, or the place it waited for is no longer the enemy's. */
export function settleWaits(g: Game, nat?: string): void {
  if (!g.waits) return;
  if (!stormWaitOn(g)) { if (!stormWaitSet(g)) delete g.waits; return; }
  for (const w of g.waits) if (nat === undefined || w.nat === nat) w.corps = waitingCorps(g, w).map((c) => c.id);
  dropWaits(g, g.waits.filter((w) => !w.corps.length || !g.nations[w.nat]?.alive || !atWar(g, w.nat, g.regions[w.to].ctrl) || !waitingCorps(g, w).some(fights)));
}

/** After a battle (game.ts resolveBattle): whoever waited and attacked is done waiting, and an army attacked where it hid has been found. */
export function waitFought(g: Game, attackers: Corps[], defenders: Corps[]): void {
  if (!g.waits) return;
  for (const c of attackers) leave(g, c);
  for (const w of g.waits ?? []) if (defenders.some((c) => w.corps.includes(c.id))) w.since = g.turn + 1;
}

// ---- The month ------------------------------------------------------------------------------------------------------

/** The armies of a country over whose target the storm has come. */
export const stormsHere = (g: Game, nat: string): StormWait[] => waitsOf(g, nat).filter((w) => skyAt(g, w.to) === 'closed' && waitingCorps(g, w).length > 0);

/** As the month turns (turn.ts): whoever hides may be noticed by the enemy he hides from. */
export function waitsMonth(g: Game): void {
  if (!g.waits || !stormWaitOn(g)) return;
  settleWaits(g);
  for (const w of g.waits ?? []) {
    if (waitDraw(g, g.turn, 'seen', w.nat, w.from) >= seenChance(g, w)) continue;
    const hid = readyAfter(g.turn + 1 - w.since);
    w.since = g.turn + 1;
    if (!g.human || hid <= 0) continue;
    const place = placeName(g.regions[w.from].name), target = placeName(g.regions[w.to].name);
    // (Radio silence, release 2, radiosilence.ts: the same army off the air is found as well.)
    if (w.nat === g.human) headline(g, 'event', `The enemy has noticed your army hiding at ${place}. The surprise is gone, ${silenceFound(g, w.from) ? 'its radios are back on the air, ' : ''}and it starts to hide again. It still waits for a storm over ${target}.`, g.human, w.from);
    else if (allied(g, g.human, g.regions[w.to].ctrl) && atWar(g, g.human, w.nat)) headline(g, 'event', `Patrols at ${target} have found ${theName(g.nations[w.nat])}'s army at ${place} hiding its guns under nets and branches. It is waiting for a storm to attack under.`, g.human, w.to);
  }
}

/** As the player's month opens: the storm his army waited for has come. */
export function stormNews(g: Game): void {
  if (!g.human || !g.waits) return;
  for (const w of stormsHere(g, g.human)) {
    headline(g, 'event', `The storm is over ${placeName(g.regions[w.to].name)}: the enemy's aircraft are grounded. Your army at ${placeName(g.regions[w.from].name)} attacks this month. Lead it yourself, or it goes in as you end the month.`, g.human, w.to);
  }
}

// ---- The words ------------------------------------------------------------------------------------------------------

/** The words of an army's order, for the player's cards: "waits for a storm over Sedan, hidden for 2 months". */
export function waitWords(g: Game, w: StormWait): string {
  const m = monthsHid(g, w), over = placeName(g.regions[w.to].name);
  if (skyAt(g, w.to) === 'closed') return `The storm is over ${over}: this army attacks this month.`;
  return `Waits for a storm over ${over}${m > 0 ? `, hidden for ${m === 1 ? 'a month' : `${m} months`}` : ''}.`;
}
/** How likely the storm is, in words: "About 6 chances in 10 of a storm over North-west Europe within 3 months." */
export function stormWords(g: Game, nat: string, reg: number): string {
  const zone = zoneOfRegion(g, reg), told = zone >= 0 ? skyTold(g, nat, zone) : null;
  if (told === 'closed') return `Your weather stations tell of a storm over ${zoneName(zone)} next month.`;
  const p = Math.round(stormWithin(g, nat, reg) * 10);
  return `${p >= 10 ? 'A storm is all but certain' : p <= 0 ? 'Hardly any chance of a storm' : `About ${p} ${p === 1 ? 'chance' : 'chances'} in 10 of a storm`} over ${zoneName(zone)} within ${STORM.ahead} months.${told ? ' None next month, your weather stations say.' : ''}`;
}
