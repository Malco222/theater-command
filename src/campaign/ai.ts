// The computer's generals. In Historical mode each nation follows the intentions in
// data/campaign/plan-historical.json: who to attack, when, and toward which objectives.
// The plan only sets intentions. Every region still has to be won under the same rules
// the player uses, so history can come out differently.

import { phantoms } from './spyops';
import { chartDist } from './wrap';
import plan from '../../data/campaign/plan-historical.json';
import theatreData from '../../data/campaign/theatres.json';
import { afloat, airAI, airFleetsOf, fieldRoom, homeCommand, km, rebaseAir, skyKept, skyReadingKept, whyNotBase, skyDenies } from './air';
import { aiProduction, aiTeams, armyWorn, gunsWanted, income } from './economy';
import { planSet } from './plannow';
import { staffCallsBack, staffGroups, staffLends, staffPairs, staffRefills, staffRushes } from './staffcards';
import { staffDummies } from './staffdummy';
import { noteDeterred, realShare, rubberSeen, staffProbes, strongEnough } from './staffchecks';
import { staffRetrains, staffSurplus } from './staffretools';
import { civicAI } from './buildings';
import { keepsStores } from './resources';
import { aiArsenal, aiFortify, aiProgramme, isCity } from './arsenal';
import { idleOrder } from './sandstaff';
import { blocked as groundBars, blowBridges } from './rivers';
import { groundRules, isFoot } from './ground';
import { SUPPORT } from './support';
import { aiBridges, aiEngineers } from './engineers';
import { byHand } from './depth';
import { fleetName, NAVY, canSailTo, canShip, closedTo, crossingRisk, fleetsOf, holdTo, keptByHand, landCorps, landingOpts, landingTargets, liftLeft, navalAI, onOwnShipping, planLanding, rebase, sailWay, seaKept, seaPath, seaReading, seaReadingKept, shipCount, shipsFor, useLift, whyNotLand, seaRisk } from './navy';
import { harbourShut } from './neutralports';
import { WAVE, beachOpen, waveOn } from './secondwave';
import { planShores } from './cityshore';
import { staffGrounds } from './groundstaff';
import { cratesLeft, cratesSailed } from './cratedair';
import { shoreAI } from './fleets';
import { plannedStrike } from './carriers';
import { ordersIssued } from './captured';
import { readinessMonth } from './readiness';
import { roadsBlowDay, roadsMonth, roadsTold } from './roads';
import { shoreOpen, stopOf, stormHeldBy, unitsFree } from './history';
import { OPEN, RIVALS, afterDeclaring, sailsNow, opsOf, characterOf, coastRules, coastWatch, decide, doorQuay, frontAshore, fronts, heedsCard, chanceAshore, holdsAshore, holdsOurs, homeGuard, isOpen, lostOverSea, keepsDoor, joinsOn, lodgment, mainFirst, neighbourAcrossTheWater, oceanRuns, oddsAs, builtUp, earlyDoor, earlyOn, planBeside, planGo, onTheAttack, onTheDay, opensNow, opensOn, opensSoon, ownFront, probed, probing, quayGuests, rivalRules, seaBase, seaChance, seaFoe, staffPhase, strengthAsked, temper, theatreStaff, descentAsks, freed, garrisonMonth, attackMembers, rearMonth } from './staff';
import { NEXTWAR, idleOver, nextWarOn, nextWarWarns, wonOcean } from './nextwar';
import { isleKeepOn } from './islekeep';
import { keptBack, shortIsles } from './heldisles';
import { SECONDFRONT, planOn, secondFrontOn } from './secondfront';
import { landingsOn, noteSea, noteShores, notesShores, swornShores } from './pledges';
import { hitBackWatch } from './hitback';
import { COLONYHELP, colonyHelpOn, colonyHelpWatch, forgetSent, frontsOf, groundAbout, keptCorps, markSent, spareFor, type Plea } from './colonyhelp';
import { SIDEWAR, SIDE_FIRST, homeFaces, sideArmies, sideWarOn, sideWarWatch, spareIn, type SideArmy } from './sidewar';
import { STRENGTH, followUp } from './ashore';
import { OWN, choosesOwn, stagesFor } from './ownwars';
import { HOP_AIMS, firstOnRun, hopAims, hopShores, laneOn, pacificGround } from './pacific';
import { beyondEurope, enemyAtTheDoor, farOn, oceanShares, overseasOf, shoreOf, type OverseasRules } from './world';
import { quietFrontsOn, quietFrontsWatch } from './quietfronts';
import { heldFirst } from './far';
import { countField, homeThreat, homeland, leavesHome, mayLeave, reinforceRules, theatreFront } from './middleeast';
import { foldCorps, foldRules, foldView, whyNotFold } from './fold';
import { claimShut, rivalShut } from './parley';
import { frontArmys, lineAny, lineGives, lineKeepWatch, lineKeeps, lineLeaves, lineOf, lineShut } from './line';
import { alongside, bookAttacks, bookFleets, bookKept, bookReckoning, bookSails, bookStations, bookedAhead, ceilinged, goesWith, ridersOf } from './stations';
import { byThePlan, followKey, frontsAgain, frontsClear, frontsNow, frontsTick, hopMade, hopsRead, offFront, onFront, planWaits, plansHold, plansKeep, sailedKey, walkedKey, type FollowOn, type FrontsNow } from './planfronts';
import { hashString } from '../core/rng';
import { GREAT, SIEGE, arrive, besieged, driveOut, monthsShut, storesOf, feeders, fedByBook, fieldCtrl, garrison, garrisonOf, greatCity, greatPlace, guardOf, investedOn, previewSally, ringClosed, roomIn, sally, siegeRules, storm, stormBar, stormForce, takeField, townHeld, whyNotSally, housed } from './siege';
import { townSize } from './towns';
import { KIND, STACK, TERRAIN_DEF, type Corps, type Game, type PlanPhase, type Region, type ShoreWord } from './types';
import { isTeam, TEAMS } from './teams';
import { aiRepair } from './repairs';
import { aiFieldRepair } from './fieldstate';
import { REARGUARD, rearguardOn, staffRearguard } from './rearguard';
import { SIGHT, divisionsBand, sightOf } from './intel';
import { STAFF_FOG, eyesKept, genericDiv, reckonSeen, staffEye, staffEyesKept, staffKnows, staffLooks, underFog, unseenAt, type StaffEye } from './staffknows';
import { helpAsks, helpTold, openingLanded, openingTold, standsBy } from './opening';
import {
  DEFENCE, EASTERN, aidOf, allied, assess, atWar, byLorry, collapseScore, fortRows, corpsBase, declareWar, ensureSupply, evacuate, fedNextMonth, fights, friendlyUnits, placed, roomless, frontage, gunsMayFollow, gunsRule, havensOf, headline,
  hasRoom, hostileUnits, worksAgainst, limitAttackers, moveCorps as moveTo, moveCost, nearHarbour, pastStores, probeLine, probeRules, probeWeight, putToSea, railMove, railReach, resolveBattle, sailOn, shipMove, shoreRoom, takeOut, voyagesOf, warning, weekOf, whyNoProbe, worksOf,
} from './game';
import { fitCount, fitWave, fits, islandOf, roomForDivision, roomLeft } from './islands';
import { TWO, longestWaiting, remnant, twoOceansOn } from './twooceans';
import { blunted } from './wornout';
import { waitsForStorm } from './stormwait';
import { noScript, rivalMuster } from './noscript';
import { openFrontFor } from './openfront';
import { FARQUAY, farRailFor } from './farquay';

const PLAN = plan as unknown as Record<string, PlanPhase[] | string>;

/** A computer staff's march: by the book none goes into ground the record's line shuts to it this month (line.ts). */
// (Release 2, stormwait.ts) A corps that hides and waits for a storm stays where it is, and joins no other attack: false for all with the switch off.
const waits = (g: Game, c: Corps): boolean => g.waits !== undefined && waitsForStorm(g, c);
/**
 * True where a staff's army may not go this month: beyond the book's line (line.ts), on enemy ground its stores could never
 * reach (game.ts pastStores), or, where nothing is scripted, on ground of the player's that a neighbour which marched on him
 * for one province leaves alone while its offer of peace is young (parley.ts claimShut).
 */
const shutTo = (g: Game, nat: string, r: Region): boolean => lineShut(g, nat, r) || (pastStores(g, nat, r) && atWar(g, nat, ctl(g, r))) || claimShut(g, nat, r);
/** True for a march out of ground where a corps is fed onto friendly ground where it would not be (the whole-world map; toStores brings back whoever is caught out there). */
const strays = (g: Game, c: Corps, to: Region): boolean => pastStores(g, c.nat, to) && !pastStores(g, c.nat, g.regions[c.reg]);
const moveCorps = (g: Game, c: Corps, to: Region): boolean => !shutTo(g, c.nat, to) && !strays(g, c, to) && !offFront(g, c, to) && !offHome(c, to) && !lastGuard(g, c) && !waits(g, c) && moveTo(g, c, to);
// (A row on a live front of its plan goes nowhere that takes it off that front, by road or by rail: planfronts.ts,
// rider b633 to ruling 234. No plan names fronts with the far side off.)
const blocked = (g: Game, c: Corps, to: Region, from = c.reg): boolean => groundBars(g, c, to, from) || offFront(g, c, to) || offHome(c, to) || lastGuard(g, c) || waits(g, c);
const railCorps = (g: Game, c: Corps, to: Region): boolean => !strays(g, c, to) && !offFront(g, c, to) && !offHome(c, to) && !lastGuard(g, c) && !waits(g, c) && railMove(g, c, to);
/**
 * The part of a landing force an island of the Pacific takes, in plan order, each corps that still fits in men and one
 * too large for what is left passed over (islands.ts `fitWave`), with its count; on ground that is no island the whole
 * force (the same array) and Infinity, as a landing was always counted there. Where none fits, `left` is 0 and the
 * shore reads as full (the design director, 21:37Z, 26 November 2026, 2: "a wave is the corps that fit, in plan
 * order; if none fits, the shore is full and the staff goes to the plan's next shore"; no computer splits a corps).
 */
const shoreWave = (g: Game, r: Region, nat: string, force: Corps[]): { left: number; wave: Corps[] } => {
  const left = fitCount(g, r, nat, force);
  return { left, wave: left < force.length ? fitWave(g, r, nat, force) : force };
};
/**
 * Whether a staging harbour p takes corps c brought up for a hop beside `add`, those brought before it: on an island of
 * the Pacific in men beside its side's already there (`fits`, the one body), so that no more are picked for it than
 * can stand there; on other ground, and with the far side off, by the count of those brought against the room left
 * (`space`, in corps), as it always was.
 */
export const havenTakes = (g: Game, p: Region, nat: string, add: readonly Corps[], c: Corps, space: number): boolean =>
  islandOf(g, p) ? fits(g, p, nat, [...add, c]) : add.length < space;
/** True where the whole of a wave goes ashore at r: on an island all of it fits in men; elsewhere always. */
const lands = (g: Game, r: Region, w: Corps[]): boolean => !w.length || fitCount(g, r, w[0].nat, w) >= w.length;
// (A held home row that answers a landing from the sea marches, rides and fights only on its own piece of home
// ground for the month, and never sails: rider b641 (f) to ruling 234, `answering`. A held row that answers an attack
// by land is tied the same way to its front's ground: the design director's B11 of 25 November 2026, `frontAnswering`.
// Nobody is tied where `answersHere` reads nothing.)
let tied = new Map<number, Set<number>>();
const offHome = (c: Corps, to: Region): boolean => { const on = tied.get(c.id); return on !== undefined && !on.has(to.id); };
/**
 * A corps its staff has lent to a friend's line, on its way there or standing on it (`defend`, the mark `hlp`): the
 * plan's gatherings leave it where it is. (Four whole wars followed corps by corps, 22 December 2026: three German
 * fast corps a month on their way to Bucharest were railed back for the summer's main effort, and Romania fell two
 * months later. It goes home when its own line needs it, as the player is told, not when an attack wants it.)
 * Nobody carries the mark with the rule off.
 */
export const lentOut = (g: Game, c: Corps): boolean => g.flags[`hlp:${c.id}`] !== undefined;
/** Whether a province is barred to a corps this month because it answers on its own ground (its piece of home ground, or its front's) and the province is off that ground. */
export const homeBars = (c: Corps, to: Region): boolean => offHome(c, to);
// (A main effort leaves no city or port it holds empty next to ground an enemy holds, beyond the old chart: the
// design director's ruling of 16:52Z of 19 November 2026 on Canton, from rider b642's China trace to ruling 234,
// `cityBound`. True while a main effort's own steps run with the far side on; nobody is kept with it off.)
let effort = false;
/**
 * A city or port whose town holds a garrison row of its own side is not empty: the garrison already keeps it from
 * the enemy's next walk-in, so nobody in the field there is its last (the design director, 23:18Z of 20 November
 * 2026, item 2, on the trace of ruling 216's six tests: Canton's town row stood, and the rule still held Canton's
 * one division in the field).
 */
const townKept = (g: Game, r: Region, nat: string): boolean => garrisonOf(r).some((x) => !x.dead && allied(g, x.nat, nat));
/** The last of its side in a place a main effort may not leave empty: it does not go, by road, by rail or into an attack. */
const lastGuard = (g: Game, c: Corps): boolean => effort && cityBound(g, c.nat, g.regions[c.reg]) && !townKept(g, g.regions[c.reg], c.nat) && friendlyUnits(g, g.regions[c.reg], c.nat).length <= 1;
/** Runs a step of a main effort: its attacks, its closing up to the front, its shoring up of the line afterwards. */
function inEffort<T>(g: Game, run: () => T): T {
  const was = effort;
  effort = farOn(g);
  try { return run(); } finally { effort = was; }
}

/**
 * A city or a port a country holds beyond the old chart, next to ground an enemy of its holds: a main effort does
 * not leave it empty (the design director, 16:52Z of 19 November 2026). In September 1939 Japan's free staff opened
 * its offensive against China and the main effort sent Canton's one corps at Wuchow next door; it won and went in,
 * and China walked into Canton behind it. Thirteen to fifteen of the thirty-four provinces Japan stood on were left
 * with nobody on them that month. Japan held its occupied cities through the war and its offensives went out from
 * them: one corps stays in such a place while the others go forward, read at the moment a corps would leave. It
 * binds only where an empty city would hand the enemy a walk-in, so the offensive keeps the rest: a place whose
 * town holds a garrison row of its side is not empty, and everybody in the field there may go (`townKept`). A city is a
 * province that counts for victory, or one the arsenal calls a city. The plan's own staging for a quay, a redeploy,
 * a fall-back and the sea's routines are not bound, nor is a month on the defensive. The far side's alone: the
 * general form, every staff's on the old chart, waits for after release.
 */
export function cityBound(g: Game, nat: string, r: Region): boolean {
  if (!farOn(g) || !beyondEurope(r) || !(r.vp > 0 || r.port || isCity(r)) || ctl(g, r) !== nat) return false;
  return r.nb.some((j) => atWar(g, nat, ctl(g, g.regions[j])));
}

/**
 * Of the corps that could go at a place, those a main effort may send: where everybody of its side in a bound city
 * or port is on the list, one stays. A corps on foot that fights stays before any other, and the weakest of them.
 */
function guardsStay(g: Game, nat: string, list: Corps[]): Corps[] {
  if (!effort) return list;
  const at = new Map<number, Corps[]>();
  for (const c of list) {
    const r = g.regions[c.reg];
    if (!cityBound(g, nat, r)) continue;
    const l = at.get(r.id);
    if (l) l.push(c); else at.set(r.id, [c]);
  }
  const stay = new Set<number>();
  const foot = (c: Corps): number => (fights(c) && !KIND[c.kind].mobile ? 0 : 1);
  for (const [id, l] of at) {
    if (l.length < friendlyUnits(g, g.regions[id], nat).length || townKept(g, g.regions[id], nat)) continue;
    stay.add([...l].sort((x, y) => foot(x) - foot(y) || atkPower(g, x) - atkPower(g, y) || x.id - y.id)[0].id);
  }
  return stay.size ? list.filter((c) => !stay.has(c.id)) : list;
}
/** For the tests and the measuring harness: the corps of a list a main effort may send at a place, and whether a main effort's march is refused a corps because it is its place's last. */
export const effortSends = (g: Game, nat: string, list: Corps[]): Corps[] => inEffort(g, () => guardsStay(g, nat, list));
export const effortKeeps = (g: Game, c: Corps): boolean => inEffort(g, () => lastGuard(g, c));

function phases(nat: string): PlanPhase[] {
  const p = PLAN[nat];
  return Array.isArray(p) ? p : [];
}

/** A war fought overseas to its own plan. See data/campaign/theatres.json. */
interface Theatre { name: string; regions: string[]; plans: Record<string, PlanPhase[]>; bases?: Record<string, string>; open?: boolean; opens?: number }
const THEATRE_ENTRIES = Object.entries(theatreData as unknown as Record<string, Theatre | string>).filter((e): e is [string, Theatre] => typeof e[1] !== 'string');
const THEATRES = THEATRE_ENTRIES.map((e) => e[1]);
const theatreIds = new WeakMap<Game, Set<number>[]>();

/** The regions of each theatre, by number. */
function theatreRegions(g: Game): Set<number>[] {
  let ids = theatreIds.get(g);
  if (!ids) theatreIds.set(g, (ids = THEATRES.map((t) => new Set(t.regions.map((nm) => g.byName[nm]?.id ?? -1)))));
  return ids;
}

/**
 * True where a nation's troops in a theatre are an army apart, run by that theatre's plan and not the main one.
 * In Historical mode that is wherever history gave the nation a plan there. In free play only a theatre across the
 * sea keeps an army staff of its own, for the nations with a base there: wars on the Continent are the main staff's.
 */
const apart = (g: Game, k: number, nat: string): boolean => (isOpen(g) ? !!THEATRES[k].open && !!(THEATRES[k].plans[nat] || THEATRES[k].bases?.[nat]) : !!THEATRES[k].plans[nat] && begun(g, k));
/** A theatre with an opening month ('opens') is part of the main fronts until that month comes. */
const begun = (g: Game, k: number): boolean => g.turn >= (THEATRES[k].opens ?? 0);

/** The theatre a corps is fighting in, if its nation has a plan of its own there. */
function theatreOf(g: Game, c: Corps): number {
  const ids = theatreRegions(g);
  for (let k = 0; k < THEATRES.length; k++) if (apart(g, k, c.nat) && ids[k].has(c.reg)) return k;
  return -1;
}

/** While a theatre's army is being run, the regions that are its business. Null while the main plan runs. */
let scope: Set<number> | null = null;
/** The main plan's phase this month, kept from the staff's reading for the month's last ask of the book (`blowOwes`). */
let blow: PlanPhase | null = null;
/** True while a plan has told the army being run to make no local counter-attacks. */
let quiet = false;
/** True while the plan in force allows each place one assault a month: what fails is not tried again until the next. */
let single = false;
/** How many waves the army being run may send at one place in a month: two, or more for a staff pressing a won war. */
let waves = 2;
/** Set while the army being run fights a war for a strip of frontier: only corps this many marches from the front close up to it. */
let near: number | null = null;
/** True while an army overseas is fighting its staff's main effort: the force massed opposite the target is there to attack it. */
let striking = false;
/** The ground of the country's armies that stand apart on Europe's chart (sidewar.ts), while its month is run. Null with that rule off. */
let sideNow: { g: Game; nat: string; on: Set<number> } | null = null;
/** Set while the army being run stands apart on Europe's chart (sidewar.ts): cut off or broken it is taken off by sea, as the main staff's corps are. */
let sideRun = false;
/** Set while the army being run has orders to leave the theatre once the front there has gone. */
let leaving: PlanPhase['withdraw'] | null = null;
/** Sectors the plan in force has handed over to an ally whose troops have arrived: the nation's own corps leave them, all but one. */
let entrusted = new Set<number>();
/** Enemy garrisons the theatre plan leaves to others: nobody attacks them, closes up to them or stays to watch them. */
let masked = new Set<number>();
/** Set while a plan keeps its army to the letter of its orders: the only places it may step into or win back. */
let bound: Set<string> | null = null;
/** Corps the plan in force keeps massed at a named place: the line is put in order without them. */
let massed = new Set<number>();
/** Ground the plan in force is giving up: the corps there march out and nobody is sent back in. */
let given = new Set<number>();
/** Places the staff has stepped out of this month because the ring was closing round them: no garrison is left behind there. */
let sacks = new Set<number>();
// The corps a staff is resting this month (Version 73): each is kept where it is until the month's moves are made.
let rested: Corps[] = [];
/** The corps kept beside a ringed town for its relief this month (`reliefFirst`): their hold is the month's and no row's of the record, and nothing takes it for a held row's (`landAnswers`). */
let standBy = new Set<Corps>();
/** True for the staffs that rest their worn corps (rivals.json, `relief`): the main plan of a computer nation in the grand campaign. */
const relieves = (g: Game, nat: string): boolean => !!RIVALS.relief && !scope && rivalRules(g) && nat !== g.human && RIVALS.relief.staffs.includes(nat);
/** A corps such a staff counts as worn: under `worn` of its strength, or sent to rest and neither back to `fit` nor through its months of it. */
const wornOut = (g: Game, c: Corps): boolean => {
  const R = RIVALS.relief!;
  const since = g.flags[`rl:${c.id}`];
  // (Release 2, wornout.ts, behind its switch; the design director, 17:15Z) A corps its months in the line have worn to
  // the worst counts as worn, as one under strength does: read through the battle's own edge(). Never with the switch off.
  const blunt = blunted(c);
  if (since === undefined || g.turn - since >= 2 * R.months) return c.str < R.worn || blunt;
  return (c.str < R.fit || blunt) && g.turn - since < R.months;
};
/** A worn corps its staff will rest is stormed into no town and thrown at nobody, in the hours before the relief as after it. */
const spared = (g: Game, c: Corps): boolean => relieves(g, c.nat) && wornOut(g, c);

/** True for ground in a side theatre where this nation has a plan of its own: the army there looks after it, not the main plan. */
export const aside = (g: Game, r: Region, nat: string): boolean => ofTheatre(g, r, nat) || (sideNow !== null && sideNow.nat === nat && sideNow.g === g && sideNow.on.has(r.id));
/** (A side theatre's ground alone: what the ground of an army with a staff of its own, sidewar.ts, is read beside.) */
const ofTheatre = (g: Game, r: Region, nat: string): boolean => r.theatre >= 0 && !!THEATRES[r.theatre] && apart(g, r.theatre, nat);
/**
 * The staffs a computer nation's army has in the grand campaign and the ground of each: the main one, one in every
 * theatre overseas where it has an army apart, and one for each army that stands apart on Europe's chart (sidewar.ts)
 * (staff.ts `blowsOf`; meeting.ts). Pure: those armies are read on a copy of the game's marks, for `sideArmies` keeps
 * the place it knows each by.
 */
export function staffsOf(g: Game, nat: string): { where: string; scope?: Set<number>; skip?: (r: Region) => boolean }[] {
  const sides = sideWarOn(g) ? sideArmies({ ...g, flags: { ...g.flags } }, nat, (r) => ofTheatre(g, r, nat)).filter((a) => a.slot >= 0) : [];
  const theirs = new Set(sides.flatMap((a) => [...a.ground]));
  return [
    { where: '', skip: (r) => aside(g, r, nat) || theirs.has(r.id) },
    ...THEATRES.flatMap((_, k) => (apart(g, k, nat) && g.corps.some((c) => c.nat === nat && !c.dead && theatreRegions(g)[k].has(c.reg)) ? [{ where: `:t${k}`, scope: theatreRegions(g)[k] }] : [])),
    ...sides.map((a) => ({ where: `:t${SIDE_FIRST + a.slot}`, scope: a.ground })),
  ];
}
/** An army run by a theatre's plan stays on that theatre's ground: it neither marches out of it nor takes a short cut round it. */
const within = (r: Region): boolean => !scope || scope.has(r.id);
/**
 * True for ground an army may step into or win back unbidden. A plan that keeps its army to the letter of its
 * orders was written against history's enemy: where a player holds the ground instead, the army answers him freely.
 */
const allowed = (g: Game, r: Region): boolean => !bound || bound.has(r.name) || r.ctrl === g.human;

/** Months after losing a region in which the local commanders will still counter-attack it on their own. */
const COUNTER_WINDOW = 2;

/** The phase of a theatre's plan in force this month: the first in the list whose months and conditions fit. */
function theatrePhase(g: Game, nat: string, list: PlanPhase[]): PlanPhase | null {
  const ours = (nm: string): boolean => { const r = g.byName[nm]; return !!r && allied(g, nat, r.ctrl); };
  const ph = list.find((p) => g.turn >= p.from && g.turn <= p.to && (p.ifLost ?? []).every((nm) => !ours(nm))) ?? null;
  // A phase that waits on someone else's war is no plan at all until that war has come.
  return ph?.ifAtWar && !atWar(g, ph.ifAtWar[0], ph.ifAtWar[1]) ? null : ph;
}

export function phaseFor(g: Game, nat: string): PlanPhase | null {
  // In free play there is no plan of history's: the nation's own staff has decided this month's orders.
  if (isOpen(g)) {
    // History sets the start: the campaign in Poland was already ordered when the war began, and is fought as it was planned.
    const first = phases(nat)[0];
    // (Anything goes has no script, noscript.ts: no plan of history's is fought there, the first month's neither.)
    if (!noScript(g) && first?.from === 1 && first.posture === 'attack' && g.turn <= first.to && nat !== g.human && (first.enemies ?? []).some((e) => g.nations[e]?.alive && atWar(g, nat, e))) return first;
    return staffPhase(g, nat, (r) => aside(g, r, nat));
  }
  return phases(nat).find((p) => g.turn >= p.from && g.turn <= p.to) ?? null;
}

/** What history's plan asks of a nation this month in each theatre overseas where it has troops: the phase, or null for "stand on the defensive". */
export function theatrePhases(g: Game, nat: string): { theatre: string; phase: PlanPhase | null; base: string | null }[] {
  const ids = theatreRegions(g);
  const out: { theatre: string; phase: PlanPhase | null; base: string | null }[] = [];
  if (isOpen(g)) return out;
  THEATRES.forEach((T, k) => {
    const list = T.plans[nat];
    if (!list || !begun(g, k) || !g.corps.some((c) => c.nat === nat && ids[k].has(c.reg))) return;
    const phase = theatrePhase(g, nat, list);
    // A garrison standing where a campaign will one day be fought has no orders from it yet.
    if (!phase && list.every((p) => p.from > g.turn)) return;
    out.push({ theatre: T.name, phase, base: phase?.base ?? T.bases?.[nat] ?? null });
  });
  return out;
}

/**
 * The corps the book's great blow still has to land (rider b626 to ruling 234: in the blow's month and the month
 * after, the plan's own landings are the record's, on the record's own shipping). They are no rows of the book's
 * table, so the table did not know them spoken for, and a later dated landing took one to its quay a month ahead
 * (the design director's 18:08Z of 22 November 2026) before its own landing was made: the South Seas Detachment,
 * waiting at Chichi Jima for Guam in December 1941, was put down at Truk for Rabaul's row of January with its month
 * spent, and Guam was not taken that month. Each is named to the table and waits for its landing, as a corps an
 * earlier row of the table names waits for that row (stations.ts, `claimed`). Nothing outside the book's two months.
 */
function blowOwes(g: Game, nat: string, ph: PlanPhase | null): Set<string> | undefined {
  if (!ph?.landings || !bookSails(g, nat)) return undefined;
  const out = new Set<string>();
  for (const L of ph.landings) {
    const c = g.corps.find((x) => x.nat === nat && x.name === L.corps && !x.dead);
    const from = c ? g.regions[c.reg] : undefined;
    // (A corps still waiting in port, as the landings themselves read it.)
    if (!c || !from || !from.port || !(from.owner === nat || (!!ph.quays?.includes(from.name) && from.ctrl === nat && !L.to.includes(from.name)))) continue;
    out.add(c.name);
    // (And the others the plan sends in its lift, where they stand with it on the quay.)
    for (const nm of L.with ?? []) if (g.corps.some((x) => x.nat === nat && x.name === nm && !x.dead && x.reg === c.reg)) out.add(nm);
  }
  return out;
}

/** Runs one nation's month. */
export function runAI(g: Game, nat: string): void {
  blow = null;
  // (Release 2, staffknows.ts 'The enemy under your fog') Its month opens: what its agents have in view and what its
  // aircraft photographed is identified, and reports too old to be worth anything are thrown away. Nothing with the switch off.
  staffLooks(g, nat);
  // (The far side's ship move: corps bound by sea further than a month's sailing sail their next leg first. Nothing on the old chart.)
  sailOn(g, nat);
  // (By the book its corps on a station take the record's place and posture for the month first: stations.ts. Nothing with the far side off.)
  bookStations(g, nat);
  // (Release 2, staffcards.ts 'The staff prepares') A division it lent forward comes home wherever both corps stand
  // together again out of contact, before anyone moves; then its tank corps in contact with the enemy each take a
  // division from the infantry beside them. A staff that never lent has nothing to call back; off, none is lent.
  staffCallsBack(g, nat);
  staffPairs(g, nat);
  // (Release 2, staffretools.ts 'The enemy retools') Between campaigns a great power's staff sends one seasoned infantry
  // corps to retrain as tanks while its striking arm is thin, before anyone moves: the player's rule and price.
  // Nothing with the switch off, or for the player's country.
  staffRetrains(g, nat);
  // The engineers go to their work before the staff moves anyone.
  aiEngineers(g, nat);
  campaign(g, nat);
  // (And one of the book's attacks whose corps only came up to the door in this month's marching goes in now.)
  bookAttacks(g, nat, blowOwes(g, nat, blow));
  blow = null;
  // (Release 2, staffchecks.ts 'The enemy checks your dummy armies') Where a dummy army of the player's stopped an
  // attack this staff would otherwise have made, one corps probes that line, or a patrol goes forward where nobody
  // real stands there, and the dummy army is found out. Nothing with the switch off, or in a war nobody plays.
  staffProbes(g, nat);
  // (Release 2, rearguard.ts) With the month's moves made, a small corps left facing long odds holds as a rearguard.
  aiRearguards(g, nat);
  // With the month's moves made, a defence on a river blows its bridges.
  aiBridges(g, nat, (x, from) => blowBridges(g, nat, x, from));
  // Damaged towns are repaired out of their own purse before new corps are bought (repairs.ts): a town repaired pays
  // for itself in a few months.
  aiRepair(g, nat);
  // Airfields as targets: damaged fields are repaired from the treasury (fieldstate.ts), before new builds.
  aiFieldRepair(g, nat, (x) => allied(g, nat, x));
  // (Release 2, staffcards.ts 'The staff prepares') The worn corps of its blow are sent their replacements at once,
  // before new corps are bought; and with the month's orders placed, what it has forming is rushed while the enemy
  // stands near its capital. Nothing with the switch off, or for the player's country.
  staffRefills(g, nat);
  // (Release 2, staffdummy.ts 'The enemy's dummy armies') A staff at war with the player sets out a dummy army of its
  // own, at his price: far from its own blow to hold his reserves there, or on a weak place he threatens. Nothing with
  // the switch off, in a war nobody plays, or for the player's country.
  staffDummies(g, nat);
  // (Release 2, staffretools.ts 'The enemy retools') A threatened smaller country buys older tanks or fighters from a
  // great power's stocks, as the player can. Nothing with the switch off, or for the player's country.
  staffSurplus(g, nat);
  aiProduction(g, nat);
  staffRushes(g, nat);
  // The support teams (release 2): nothing unless they are switched on.
  aiTeams(g, nat);
  aiArsenal(g, nat);
  aiFortify(g, nat, Object.keys(coastWatch(g, nat)), coastRules());
  // Its ships and aircraft come last of all (rulings 68(b) and 70(a)): after the corps, the guns and the works.
  aiProgramme(g, nat);
  // (Anything goes has no script, sandstaff.ts: no ship, wing or factory comes by the calendar there, so a staff builds them with its idle money, in peace too.)
  idleOrder(g, nat);
  civicAI(g, nat, income(g, nat), keepsStores(g, nat), gunsWanted(g, nat) || armyWorn(g, nat));
}

/**
 * Rearguards (release 2, rearguard.ts; the design director's 19:14Z and 19:22Z: the computer staffs order them by the
 * player's rule, as staff doctrine, reading the odds at their own sight). With the month's moves made, a small fighting
 * corps of the staff's ('most' divisions at most) standing in the field with no bigger corps of its side beside it, the
 * enemy it can see next door at REARGUARD.ai.odds times its side's strength there or more, and a bigger corps of its
 * side in a province next door that no enemy stands in, holds where it stands until the staff's next month: the longest
 * odds first, REARGUARD.ai.perMonth at most. The enemy is read as the staff sees it, never the truth: only provinces in
 * its sight, and their corps as a staff's estimate of divisions counted but not identified (intel.ts divisionsBand),
 * against its own side's divisions at their strength. Off, nothing.
 */
function aiRearguards(g: Game, nat: string): void {
  if (!rearguardOn(g) || nat === g.human || !g.nations[nat].alive) return;
  const picks: { c: Corps; odds: number }[] = [];
  let sight: Uint8Array | null = null;
  for (const c of g.corps) {
    if (c.nat !== nat || c.dead || c.rear || c.town !== undefined || c.divs > REARGUARD.most || !fights(c)) continue;
    const r = g.regions[c.reg];
    const side = friendlyUnits(g, r, nat).filter((u) => !u.dead && u.town === undefined);
    if (side.some((u) => u.divs > REARGUARD.most)) continue;
    sight ??= sightOf(g, nat);
    let seen = 0;
    for (const j of r.nb) {
      if (sight[j] === SIGHT.none) continue;
      const foes = hostileUnits(g, g.regions[j], nat).filter((u) => !u.dead && u.kind !== 'fort' && u.town === undefined);
      if (!foes.length) continue;
      const band = divisionsBand(g, j, nat, foes);
      seen += (band.lo + band.hi) / 2;
    }
    const own = side.reduce((t, u) => t + u.divs * u.str, 0);
    if (seen <= 0 || seen < REARGUARD.ai.odds * own) continue;
    const threat = seen;
    const behind = r.nb.some((j) => {
      const q = g.regions[j];
      return !hostileUnits(g, q, nat).length && friendlyUnits(g, q, nat).some((u) => !u.dead && u.divs > c.divs && fights(u));
    });
    if (behind) picks.push({ c, odds: threat / Math.max(1e-9, own) });
  }
  picks.sort((x, y) => y.odds - x.odds || x.c.id - y.c.id);
  let held = 0;
  for (const p of picks) {
    if (held >= REARGUARD.ai.perMonth) break;
    if (staffRearguard(g, p.c)) held++;
  }
}

function campaign(g: Game, nat: string): void {
  const n = g.nations[nat];
  if (!n.alive) return;
  // The grand campaign: two worn corps standing together are made into one before anyone marches.
  foldWorn(g, nat);
  // The grand campaign: garrisons with no enemy near come out of their towns before the month's marching begins.
  garrisons(g, nat, false);
  sacks = new Set();
  rested = [];
  // (b544: a ringed capital or great city of the staff's side is relieved before the staff moves anyone, and the
  // corps beside it stay there for the relief once half its stores are eaten.)
  const kept = reliefFirst(g, nat);
  standBy = new Set(kept);
  // (The whole-world map.) Troops beyond the reach of their stores, or about to be, go back to where they are fed.
  kept.push(...toStores(g, nat));
  try { campaignMoves(g, nat); } finally { if (n.alive) garrisons(g, nat, true); sacks = new Set(); for (const c of rested) c.hold = false; rested = []; for (const c of kept) c.hold = false; standBy = new Set(); frontsClear(); }
}

/**
 * The whole-world map: a computer staff does not leave its men past the end of their stores (cutoff.ts). A corps on
 * the far side's overseas ground that goes hungry, or will next month when a cut-off depot carries less far
 * (game.ts fedNextMonth), marches back over friendly ground to the nearest province that is still fed and has room.
 * It stays there for the month. A corps of the book's keeps its station, and one with no road back stands where it is.
 * Returns the corps that went, for the month's end to free.
 */
export function toStores(g: Game, nat: string): Corps[] {
  const went: Corps[] = [];
  if (!farOn(g) || nat === g.human || !g.nations[nat].atWar.length) return went;
  ensureSupply(g);
  const fed = fedNextMonth(g, nat);
  const out = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && !c.hold && !c.airborne && !c.town && c.joint === undefined && c.bookWorks === undefined && c.ap > 0 && !fed[c.reg] && byLorry(g.regions[c.reg], nat) > 0);
  if (!out.length) return went;
  // How far each province lies from fed ground, over ground the side holds: the nearest go first and leave the road free.
  const road = (r: Region): boolean => allied(g, nat, ctl(g, r)) && !hostileUnits(g, r, nat).length;
  const d = new Int16Array(g.regions.length).fill(-1);
  const q: number[] = [];
  for (const r of g.regions) if (fed[r.id] && byLorry(r, nat) > 0 && road(r)) { d[r.id] = 0; q.push(r.id); }
  for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (d[j] < 0 && road(g.regions[j])) { d[j] = d[q[i]] + 1; q.push(j); }
  for (const c of out.sort((a, b) => d[a.reg] - d[b.reg] || a.id - b.id)) {
    const was = c.reg;
    for (let step = 0; step < 6 && c.ap > 0 && d[c.reg] > 0; step++) {
      const next = g.regions[c.reg].nb.map((j) => g.regions[j])
        .filter((r) => d[r.id] >= 0 && d[r.id] < d[c.reg] && fits(g, r, nat, [c], { rows: placed(g, r, nat).length }) && !blocked(g, c, r))
        .sort((a, b) => friendlyUnits(g, a, nat).length - friendlyUnits(g, b, nat).length || a.id - b.id)[0];
      if (!next || !moveCorps(g, c, next)) break;
    }
    if (c.reg !== was && !c.hold) { c.hold = true; went.push(c); }
  }
  return went;
}

/**
 * The design director's b544: the relief of a besieged capital or great city comes first in a computer staff's
 * month, before the line, the reserves or the plan move anyone. (1) With the corps of its own next door that are
 * fit to attack, it goes in if the odds reach the relief bar. (2) Short of that, once the town has eaten half its
 * stores, those corps are held where they stand for the month, so the relief force gathers month on month instead
 * of being sent to other fronts. A staff's habit at every stop, for its own side's towns; a player's corps are
 * never held. Returns the corps held, for the month's end to free.
 */
export function reliefFirst(g: Game, nat: string): Corps[] {
  const kept: Corps[] = [];
  if (!siegeRules(g) || nat === g.human || !g.nations[nat].alive) return kept;
  for (const r of g.regions) {
    if (!besieged(g, r) || !allied(g, nat, r.ctrl) || !(townSize(g, r) === 'capital' || greatCity(g, r))) continue;
    if (!atWar(g, nat, fieldCtrl(g, r)) || !hostileUnits(g, r, nat).length || lineShut(g, nat, r)) continue;
    const near = g.corps.filter((c) => c.nat === nat && !c.dead && !c.hold && c.kind !== 'fort' && c.ap > 0 && !c.fought && c.org >= 0.6 && g.regions[c.reg].nb.includes(r.id));
    if (!near.length) continue;
    const cut = limitAttackers(g, near, r);
    const pool = cut.length ? footBeside(g, cut, near, r) ?? [] : [];
    if (pool.length && assessAs(g, nat, pool, r).odds >= reliefBar(g, r)) { resolveBattle(g, pool, r, {}); continue; }
    if (monthsShut(g, r) * 2 < storesOf(g, r)) continue;
    for (const c of near) if (!c.dead && !c.hold) { c.hold = true; kept.push(c); }
  }
  return kept;
}

/**
 * The grand campaign: who stands in the towns. With the month's moves made, a city or a capital the enemy has
 * reached is given a garrison from the infantry standing there, as long as a corps is left in the field; a
 * fortress town gets one too. A great city of the nation's own (ruling 139: its capital, or a city with great works)
 * takes the corps the field can spare against the enemy next door, infantry before the rest, and where the field
 * cannot be held it is filled to its room, a lone corps and all (b512(e)); a staff attacking the countries next door
 * in wars it began garrisons it as any other city until one of them strikes the province (b519(m)). At the start of the month a garrison with no enemy within two marches comes out.
 */
export function garrisons(g: Game, nat: string, post: boolean): void {
  // (The enemy under your fog, release 2: the staff's eye, opened the first time a threat is weighed. Null with the switch off.)
  let eye: StaffEye | null | undefined;
  if (!siegeRules(g)) return;
  // A row a plan has spoken for is never taken as a town's garrison, from the month it is posted, whether or not its
  // front is live: a garrison is meant to stay, and a row with a dated job is committed elsewhere (the design
  // director's ruling of 23:46Z, 20 November 2026, on Hong Kong's trace, 1, to ruling 234). As built the rule spared a
  // plan's row only once its front was live: the 230th Infantry Regiment, the smallest foot row at Canton, went into
  // Canton's town in its second month, the 21st Army's row was a free corps and marched away, and the blow took the
  // regiment out again, a day late for Hong Kong, and left Canton with nobody. The far side only.
  const plans = farOn(g) ? plansKeep(g, nat) : null;
  const spoken = (c: Corps): boolean => onFront(c) || !!plans?.has(c.name);
  if (!g.nations[nat].atWar.length) {
    // Ruling 139 as mended (b512(f)): a garrison put in for a war that has ended comes out with the peace.
    if (GREAT.on && !post) for (const r of g.regions) if (r.ctrl === nat && !besieged(g, r)) for (const c of garrisonOf(r).filter((c) => c.nat === nat && !c.fortress)) takeField(g, c);
    return;
  }
  const near = (r: Region, far: number): boolean => {
    let ring = [r.id];
    const seen = new Set(ring);
    for (let d = 0; d < far; d++) {
      const next: number[] = [];
      for (const id of ring) for (const j of g.regions[id].nb) {
        if (seen.has(j)) continue;
        seen.add(j); next.push(j);
        if (hostileUnits(g, g.regions[j], nat).length) return true;
      }
      ring = next;
    }
    return false;
  };
  const attacking = (r: Region): boolean => {
    const foes = [...new Set(r.nb.map((j) => ctl(g, g.regions[j])).filter((x) => atWar(g, nat, x)))];
    if (!foes.length || !foes.every((e) => onTheAttack(g, nat, e))) return false;
    return !foes.some((e) => {
      const since = Math.max(g.flags[`war:${nat}:${e}`] ?? 0, g.flags[`war:${e}:${nat}`] ?? 0);
      return g.reports.some((p) => p.region === r.id && p.attNat === e && p.turn >= since);
    });
  };
  for (const r of g.regions) {
    if (r.ctrl !== nat || besieged(g, r)) continue;
    let inside = garrisonOf(r).filter((c) => c.nat === nat && !roomless(g, c));
    // Ruling 232, riders b587 and b588 (the late garrison): with an enemy field army one march away, a computer staff
    // at the dial's looser stops orders into its capital, or a great city of its own, up to the town's room, its
    // worn corps: those standing in the province (the ones that fell back into it among them), and those in a
    // province next door that can march in this month, the most worn first. Fresh corps stay in the field. It is an
    // order like any garrison (232(d)), its month spent, given when the staff's month opens and again when its moves
    // are made; a beaten army's retreat still never goes inside (232(a)).
    // (Worn is read against the corps' own size, ruling 234's rider b594: a row the record keeps small is not worn at its full.)
    const LATE = SIEGE.ai.lateGarrison;
    if (LATE && driveOut(g) && LATE.stops.includes(stopOf(g)) && r.owner === nat && greatPlace(g, r) && !sacks.has(r.id) && near(r, 1)) {
      const room = roomIn(g, r);
      const worn = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && c.joint === undefined && c.leave === undefined && !plans?.has(c.name) && (c.str / (c.full ?? 1) < LATE.str || c.org < LATE.org);
      const wear = (x: Corps, y: Corps): number => x.str * x.org - y.str * y.org;
      for (const c of r.units.filter(worn).sort(wear)) {
        if (housed(g, r) >= room) break;
        garrison(g, c);
      }
      // (b588: one march wider, worn corps only.)
      const beside = r.nb.map((j) => g.regions[j]).filter((q) => allied(g, nat, ctl(g, q)) && !hostileUnits(g, q, nat).length).flatMap((q) => q.units.filter(worn)).sort(wear);
      for (const c of beside) {
        if (housed(g, r) >= room) break;
        if (moveCorps(g, c, r)) garrison(g, c);
      }
      inside = garrisonOf(r).filter((c) => c.nat === nat && !roomless(g, c));
    }
    if (!post) {
      // (A record garrison with the fortress mark stays in: rider b606.)
      if (inside.length && !near(r, 2)) for (const c of [...inside]) if (!c.fortress) takeField(g, c);
      continue;
    }
    // An attacker does not shut its attackers in (b519(m)): a staff attacking every country next door, in wars it
    // began itself, while the offensive is on, garrisons its great city as it would any other city, until one of
    // them has attacked the province.
    const great = r.owner === nat && greatCity(g, r) && !attacking(r);
    const want = great ? roomIn(g, r) : SIEGE.ai.hold[townSize(g, r)] ?? (r.fort ? 1 : 0);
    // (A place the staff stepped out of this month, because the ring was closing round it, is left no garrison.)
    if (inside.length >= want || !near(r, 1) || sacks.has(r.id)) continue;
    if (great) {
      // (A row on a live front of its plan is that front's and not the garrison rule's: planfronts.ts.)
      const all = r.units.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && c.joint === undefined && !spoken(c));
      const first = (c: Corps): number => (c.kind === 'inf' ? 0 : 1);
      // The field first (b512(e)): while the field can be held against the enemy next door, only the corps it can
      // spare go inside. Where it cannot be held, the city is filled to its room, a lone corps and all.
      let threat = 0;
      for (const j of r.nb) {
        const e = g.regions[j];
        if (!atWar(g, nat, ctl(g, e))) continue;
        if (eye === undefined) eye = eyeOf(g, nat);
        for (const p of seenAtk(g, nat, e, eye, (u) => u.kind !== 'fort').slice(0, frontage(r))) threat += p;
      }
      const need = (SIEGE.ai.great?.field ?? 0) * threat;
      let held = friendlyUnits(g, r, nat).reduce((s, u) => s + defPower(g, u, r), 0);
      const holds = held >= need;
      let have = inside.length;
      for (const c of all.sort((a, b) => first(a) - first(b) || corpsBase(g, a) - corpsBase(g, b))) {
        if (have >= want) break;
        const worth = defPower(g, c, r);
        if (holds && held - worth < need) continue;
        if (garrison(g, c)) { have++; held -= worth; }
      }
      continue;
    }
    // (A row on a live front of its plan is that front's and not the garrison rule's: the free staff garrisons with rows of its own. The director's note of 11:07Z on rider b631 (ii).)
    const foot = r.units.filter((c) => c.nat === nat && !c.dead && c.kind === 'inf' && c.joint === undefined && !spoken(c)).sort((a, b) => corpsBase(g, a) - corpsBase(g, b));
    let field = r.units.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng').length, have = inside.length;
    for (const c of foot) {
      if (have >= want || field <= 1) break;
      if (garrison(g, c)) { have++; field--; }
    }
  }
}

/**
 * The grand campaign: the towns this nation's armies stand round. A town is stormed when the odds are good
 * enough, and at shorter odds once the siege has dragged on. Before the month's marching (`after` false), an army
 * too weak to storm a garrisoned town or a city calls in the corps standing next door; and where the town is not
 * stormed, the troops round it stay to keep it shut in. Called again when the month's battles are over (`after`
 * true), it sends the troops that have just won the country round a town straight on into it, if the odds allow:
 * a garrison that has just been beaten in the field is at its weakest.
 */
export function sieges(g: Game, nat: string, after = false): void {
  if (!siegeRules(g)) return;
  const n = g.nations[nat];
  // A city or a garrisoned town whose defenders have all gone inside: the army beside it closes round it in one
  // move, and in strength enough to keep the ring against a sortie. One corps sent alone would be thrown out again.
  if (!after) {
    for (const r of g.regions) {
      if (!n.alive) return;
      if (r.units.length || !within(r) || !atWar(g, nat, r.ctrl) || !townHeld(g, r) || shutTo(g, nat, r)) continue;
      const size = townSize(g, r);
      if (!garrisonOf(r).length && size !== 'capital' && size !== 'city') continue;
      const inside = garrisonOf(r).reduce((s, c) => s + c.divs * c.str, 0) + guardOf(g, r);
      const near = r.nb.map((j) => g.regions[j])
        .filter((x) => within(x) && allied(g, nat, fieldCtrl(g, x)) && !besieged(g, x))
        .flatMap((x) => x.units.filter((c) => c.nat === nat && !c.dead && !c.hold && !spared(g, c) && c.kind !== 'fort' && c.kind !== 'eng' && c.joint === undefined && c.leave === undefined && c.org >= 0.35 && c.ap >= Math.min(moveCost(g, c, r), 4) && c.ap > 0 && !blocked(g, c, r)))
        .sort((x, y) => atkPower(g, y) - atkPower(g, x) || x.id - y.id);
      const want = SIEGE.ai.invest * inside;
      if (near.reduce((s, c) => s + c.divs * c.str, 0) < want) continue;
      let have = 0;
      for (const c of near) {
        if (have >= want || !hasRoom(g, r, c)) break;
        if (moveCorps(g, c, r)) have += c.divs * c.str;
        if (!atWar(g, nat, r.ctrl)) break; // it opened its gates
      }
    }
  }
  for (const r of g.regions) {
    if (!n.alive) return;
    if (!r.units.length || !within(r) || !besieged(g, r)) continue;
    const mine = (): Corps[] => r.units.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && atWar(g, nat, r.ctrl));
    if (!mine().length) continue;
    const sat = g.turn - investedOn(g, r);
    // Off the march it storms only what it is sure to carry; after a month round the place, what it probably will;
    // and when the siege has dragged on, it settles for less and at last for a gamble.
    // (Under the fortress rows, not while hunger would take the town's crews first: siege.ts stormBar, 13:05Z.)
    const need = stormBar(g, r, sat);
    // By the book (b509(c)): before Leningrad a computer Germany, and any computer ally round the town with it, keeps
    // the ring and does not storm; and the book feeds the town across the lake, so hunger does not take it either.
    const heldBy = stormHeldBy(g, r.name);
    const noStorm = heldBy !== null && (heldBy === nat || allied(g, nat, heldBy));
    // Allies standing round the same town go in with it: besiegers who each fall short alone storm together. The
    // player's own corps are his to order, and a corps lent to another army keeps to that army.
    const friends = (): Corps[] => r.units.filter((c) => c.nat !== nat && c.nat !== g.human && !c.dead && c.kind !== 'fort' && c.joint === undefined && c.leave === undefined && allied(g, c.nat, nat) && atWar(g, c.nat, r.ctrl));
    const pool = (): Corps[] => {
      const own = mine().filter((c) => c.org >= 0.35);
      return own.some((c) => c.kind !== 'eng') ? stormForce(g, [...own, ...friends().filter((c) => c.org >= 0.35)], r, nat) : [];
    };
    const odds = (): number => { const p = pool(); return p.length ? assess(g, p, r, { town: true }).odds : 0; };
    const inside = garrisonOf(r).reduce((s, c) => s + c.divs * c.str, 0) + guardOf(g, r);
    const size = townSize(g, r);
    const prize = garrisonOf(r).length > 0 || size === 'capital' || size === 'city';
    let now = odds();
    // Too weak to storm it, or too few to shut it in: more corps are called up, the nearest first and the strongest
    // of those, until there are enough or there is no more room. The corps next door come at once. Those up to
    // three marches off come too, unless they stand on a front of their own, and are counted while on their way.
    const outside = (): number => mine().reduce((s, c) => s + c.divs * c.str, 0);
    const shut = (): boolean => ringClosed(g, r);
    if (!after && prize && ((!noStorm && now < need) || !shut())) {
      const far = hops(g, r.id, (x) => within(x) && allied(g, nat, fieldCtrl(g, x)));
      const front = (x: Region): boolean => x.nb.some((j) => atWar(g, nat, fieldCtrl(g, g.regions[j])));
      // Under the fortress rows (the design director's 13:05Z) the staff weighs each corps it could call by the storm's
      // own odds with that corps standing round the place, so guns and engineers count for the works and walls they
      // would break (game.ts's easing), not for their worth in the line alone; engineers are called too. Off, by worth.
      const weigh = fortRows(g);
      const standing = (c: Corps): Corps => ({ ...c, reg: r.id });
      const stormOdds = (xs: Corps[]): number => { const f = stormForce(g, xs, r); return f.length ? assess(g, f, r, { town: true }).odds : 0; };
      const call = g.corps
        .filter((c) => c.nat === nat && !c.dead && !c.town && c.reg !== r.id && far[c.reg] >= 1 && far[c.reg] <= 3 && !c.hold && !spared(g, c) && c.kind !== 'fort' && (c.kind !== 'eng' || weigh) && c.joint === undefined && c.leave === undefined && c.ap > 0
          && !besieged(g, g.regions[c.reg]) && (far[c.reg] === 1 ? c.ap >= Math.min(moveCost(g, c, r), 4) : !front(g.regions[c.reg])));
      const gain = new Map<number, number>();
      if (weigh) { const here = mine(); for (const c of call) gain.set(c.id, stormOdds([...here, standing(c)])); }
      call.sort((x, y) => (weigh ? (gain.get(y.id) ?? 0) - (gain.get(x.id) ?? 0) : 0) || far[x.reg] - far[y.reg] || atkPower(g, y) - atkPower(g, x) || x.id - y.id);
      // What is on its way counts for what it will be worth when it arrives.
      const force = stormForce(g, mine(), r);
      const a0 = force.length ? assess(g, force, r, { town: true }) : null;
      let coming = 0, power = 0, men = 0;
      const onWay: Corps[] = [];
      for (const c of call) {
        const enough = (noStorm || (weigh ? Math.max(now, stormOdds([...mine(), ...onWay])) >= need : a0 && a0.D > 0 ? Math.max(now, (a0.A + power) / a0.D) >= need : now >= need)) && (shut() || outside() + men >= SIEGE.ring * inside);
        if (enough) break;
        // Five places full: off, the call ends there; under the fortress rows engineers, who take no place, still come.
        if (!fits(g, r, nat, [c], { rows: mine().filter((u) => u.kind !== 'eng' && !roomless(g, u)).length + coming, with: onWay })) { if (!weigh) break; if (c.kind !== 'eng') continue; }
        if (far[c.reg] === 1) {
          if (!hasRoom(g, r, c)) continue;
          if (moveCorps(g, c, r)) now = odds();
        } else {
          walkToward(g, c, r);
          if (c.reg === r.id) now = odds(); else { if (c.kind !== 'eng') coming++; power += atkPower(g, c); men += c.divs * c.str; onWay.push(standing(c)); }
        }
        if (!besieged(g, r)) break; // it opened its gates to the bigger army
      }
    }
    if (!besieged(g, r)) continue;
    if (!noStorm && now >= need && !lineShut(g, nat, r) && storm(g, pool(), r)?.taken) continue;
    if (!besieged(g, r) || after) continue;
    // Not stormed: the siege goes on. Round a prize every corps stays; round a small place held by its guard, enough to shut it in.
    // A port that ships can feed is not starved by waiting: after a season round one only the ring stays, and the
    // rest are free to overrun the country behind it (overrun, below) or to go where the staff wants them.
    const fed = prize && sat >= SIEGE.ai.sea.after && (feeders(g, r).length > 0 || fedByBook(g, r));
    const fast = (c: Corps): number => (KIND[c.kind].mobile ? 1 : 0);
    let have = 0;
    for (const c of mine().filter((u) => u.kind !== 'eng').sort((x, y) => fast(x) - fast(y) || atkPower(g, x) - atkPower(g, y))) {
      if ((!prize || fed) && have > 0 && have >= SIEGE.ring * inside) break;
      c.ap = 0;
      have += c.divs * c.str;
    }
  }
}

/**
 * The grand campaign: the country behind a port this nation has stood round for a season and cannot starve, because
 * ships feed it. Corps with nothing in front of them walk into its undefended ground, the richest first, a province
 * a month, until enough of the country is lost for its government to give in. Troops on a front of their own stay there.
 */
function overrun(g: Game, nat: string): void {
  if (!siegeRules(g)) return;
  const lands = new Set<string>();
  for (const r of g.regions) {
    if (!within(r) || !besieged(g, r) || !atWar(g, nat, r.ctrl) || g.turn - investedOn(g, r) < SIEGE.ai.sea.after || !feeders(g, r).length) continue;
    if (r.units.some((c) => c.nat === nat && !c.dead)) lands.add(r.ctrl);
  }
  if (!lands.size) return;
  for (const c of g.corps) {
    if (c.nat !== nat || c.dead || c.town || c.hold || spared(g, c) || c.ap <= 0 || c.kind === 'fort' || c.kind === 'eng' || c.joint !== undefined || c.leave !== undefined) continue;
    const here = g.regions[c.reg];
    if (!within(here)) continue;
    // An enemy army next door is a front: nobody leaves it to gather provinces.
    if (!besieged(g, here) && here.nb.some((j) => hostileUnits(g, g.regions[j], nat).length > 0)) continue;
    let best: Region | null = null, bv = -1;
    for (const j of here.nb) {
      const x = g.regions[j];
      if (!within(x) || !lands.has(x.ctrl) || x.owner !== x.ctrl || !atWar(g, nat, x.ctrl) || x.units.length || besieged(g, x)) continue;
      if (blocked(g, c, x) || c.ap < Math.min(moveCost(g, c, x), 4) || !hasRoom(g, x, c)) continue;
      const v = x.vp + (x.cap ? 5 : 0) + x.fac * 0.2;
      if (v > bv) { bv = v; best = x; }
    }
    if (best) moveCorps(g, c, best);
    if (!g.nations[nat].alive) return;
  }
}

/** The grand campaign: a garrison shut in by an army it can beat comes out and drives it off. */
function sorties(g: Game, nat: string): void {
  if (!siegeRules(g)) return;
  for (const r of g.regions) {
    if (!g.nations[nat].alive) return;
    if (!r.garr || !within(r) || !besieged(g, r) || whyNotSally(g, r, nat)) continue;
    const a = previewSally(g, r, nat);
    if (a && a.odds >= SIEGE.ai.sally) sally(g, r, nat);
  }
}

/** The corps of an army overseas while the main plan is carried out: on hold for that alone (`campaignMoves`). */
let abroad: ReadonlySet<number> = new Set();
/** (Help for threatened colonies, colonyhelp.ts `keptCorps`: the corps that rule shipped which the front they came for still needs, for this country's month. Null with it off.) */
let colonyKept: ReadonlySet<number> | null = null;

function campaignMoves(g: Game, nat: string): void {
  const n = g.nations[nat];
  // An army overseas fights its own war to its own plan. It stands aside while the main plan is
  // carried out, and the main army stands aside in its turn.
  // (Every front has a commander, release 2, sidewar.ts behind its switch: so does an army that stands apart on
  // Europe's chart, across the water from home and touching an enemy there. Read afresh here, before the main staff.
  // None with the switch off.)
  const all = sideArmies(g, nat, (r) => ofTheatre(g, r, nat)), sides = all.filter((a) => a.slot >= 0);
  if (sides.length) sideNow = { g, nat, on: new Set(sides.flatMap((a) => [...a.ground])) };
  try {
    const away = g.corps.filter((c) => c.nat === nat && !c.hold && (theatreOf(g, c) >= 0 || sides.some((a) => a.ground.has(c.reg))));
    // (The floor at home is measured against the whole field army, those overseas included: ruling 229, 1b.)
    countField(g, nat);
    for (const c of away) c.hold = true;
    abroad = new Set(away.map((c) => c.id));
    try { mainCampaign(g, nat); } finally { for (const c of away) c.hold = false; abroad = new Set(); }
    if (n.alive) overseas(g, nat);
    for (const a of all) sideMonth(g, nat, a);
  } finally { sideNow = null; colonyKept = null; }
}

/** One month of an army that stands apart on Europe's chart (sidewar.ts): what is needed at home sails, and the rest fights its own front to its own staff's plan. */
function sideMonth(g: Game, nat: string, a: SideArmy): void {
  const n = g.nations[nat];
  if (!n.alive || !n.atWar.length || !g.corps.some((c) => c.nat === nat && !c.dead && a.ground.has(c.reg))) return;
  const going = a.done ? comeHome(g, nat, a) : [];
  if (a.slot < 0) return;
  const k = SIDE_FIRST + a.slot;
  const ph = quayInTheatre(g, nat, theatreStaff(g, nat, a.ground, k), a.ground);
  sideWarWatch.tell?.({ turn: g.turn, nat, army: a, posture: ph?.posture ?? 'defend', name: ph?.name ?? '', home: 0 });
  // (Those on their way to the ships take no other orders this month.)
  for (const c of going) c.hold = true;
  sideRun = true;
  try { armyApart(g, nat, a.ground, k, ph, [], undefined); } finally { sideRun = false; for (const c of going) c.hold = false; }
}

/**
 * An army overseas whose own war is won is fetched home where it is needed (sidewar.ts): while the army at home is
 * the weaker on a front of its own, what the ground overseas can spare goes down to its harbours and takes ship for
 * home, as the month's shipping allows, the strongest corps first and none that has an enemy next to it. Returns the
 * corps on their way that are still overseas.
 */
function comeHome(g: Game, nat: string, a: SideArmy): Corps[] {
  const S = SIDEWAR;
  // (A front the army at home stands on by land: against an enemy whose ground touches the capital's piece. As first built
  // America's front in the Philippines fetched six tank corps from Cornwall to Norfolk within four months of one war,
  // while its ships carried others from Philadelphia to Cornwall. 26 December 2026.)
  const home = homeFaces(g, nat);
  if (!home.size || !fronts(g, nat, { skip: (r) => aside(g, r, nat) }).some((f) => f.ratio < S.need && f.enemies.some((e) => home.has(e) && g.nations[e]?.alive))) return [];
  let spare = spareIn(g, nat, eyeOf(g, nat), new Set([...a.ground].filter((id) => allied(g, nat, ctl(g, g.regions[id])))));
  const havens = g.regions.filter((r) => r.owner === nat && !r.overseas && r.port && r.ctrl === nat && !a.ground.has(r.id));
  if (spare <= 0 || !havens.length) return [];
  const quays = [...a.ground].map((id) => g.regions[id]).filter((r) => r.port && allied(g, nat, r.ctrl) && !harbourShut(g, nat, r)).sort((x, y) => x.id - y.id);
  const pool = g.corps
    .filter((c) => c.nat === nat && !c.dead && a.ground.has(c.reg) && c.kind !== 'fort' && c.kind !== 'eng' && !c.hold && !c.town && !c.garr && c.joint === undefined && c.sail === undefined && !onFront(c)
      && !g.regions[c.reg].nb.some((j) => hostileUnits(g, g.regions[j], nat).length > 0))
    .sort((x, y) => Number(!!g.regions[y.reg].port) - Number(!!g.regions[x.reg].port) || atkPower(g, y) - atkPower(g, x) || x.id - y.id);
  const going: Corps[] = [];
  let left = 0;
  for (const c of pool) {
    const d = c.divs * c.str;
    if (d > spare) continue;
    const here = g.regions[c.reg];
    if (here.port) {
      if (liftLeft(g, nat) < 1) { going.push(c); spare -= d; continue; }
      // (Home is a harbour a month's sailing reaches, by the way the convoy would take: `sailWay`, which on Europe's
      // chart alone is `seaPath` as before. As first built the nearest home harbour by any way at all counted, and
      // `shipMove` carries a corps the first leg of a way too long for one month: with Gibraltar shut and the canal
      // the Axis's, one whole war sent a German mountain corps "home" from Crete to New Caledonia on its way round
      // the world to Hamburg, where the island staff landed it on Guadalcanal, and another from Malta to Medan.
      // 26 December 2026.)
      const way = havens
        .filter((p) => fits(g, p, nat, [c], { rows: placed(g, p, nat).length }))
        .map((p) => { const path = sailWay(g, nat, here, p); return { p, far: path && crossingRisk(g, nat, path) <= S.risk ? path.length : Infinity }; })
        .filter((x) => x.far < Infinity)
        .sort((x, y) => x.far - y.far || x.p.id - y.p.id);
      if (!way.length) continue;
      spare -= d;
      if (way.some((x) => shipMove(g, c, x.p))) { delete g.flags[`sf:${c.id}`]; left++; } else going.push(c);
      continue;
    }
    const far = hops(g, here.id, (r) => a.ground.has(r.id) && allied(g, nat, ctl(g, r)));
    const quay = quays.filter((r) => far[r.id] > 0).sort((x, y) => far[x.id] - far[y.id] || x.id - y.id)[0];
    if (!quay) continue;
    spare -= d;
    walkToward(g, c, quay);
    going.push(c);
  }
  if (left) sideWarWatch.tell?.({ turn: g.turn, nat, army: a, posture: 'home', name: '', home: left });
  return going;
}

/**
 * A phase's 'release': the held corps standing on the ground it names lose their hold and go in with the rest. A
 * garrison row marked to stay keeps it (ruling 221, H): an offensive does not empty the bases behind it.
 */
export function release(g: Game, nat: string, names: string[]): void {
  // (By the book a held corps on ground its country's line gives it keeps its station: line.ts, `lineKeeps`.)
  const kept = (c: Corps): boolean => {
    if (!lineKeeps(g, c)) return false;
    lineKeepWatch.tell?.({ line: lineOf(g, g.regions[c.reg])!.id, corps: c, at: g.regions[c.reg] });
    return true;
  };
  const held = (c: Corps): boolean => c.nat === nat && c.hold && !c.stay && c.kind !== 'fort' && !planWaits(c) && names.includes(g.regions[c.reg].name) && !kept(c);
  // (A row held for the corps it goes with is let go with that corps and not before it: rider b604 to ruling 234,
  // stations.ts. The tank regiments beside a division that waits on its quay wait with it. None with the far side off.)
  const riders = g.corps.filter((c) => held(c) && goesWith(g, c) !== null);
  for (const c of g.corps) if (held(c) && !riders.includes(c)) c.hold = false;
  for (const c of riders) if (!goesWith(g, c)?.hold) c.hold = false;
}

/**
 * The held corps that answer a landing on their own home ground this month (rider b641 (f) to ruling 234, as bounded
 * at 16:00Z of 19 November 2026; the Pacific playtester's finding 4: every home corps of Japan's stood on hold while
 * Americans walked from Kushiro to Sendai). Beyond the old chart only, and only on home ground an enemy reached from
 * the sea: a piece of the homeland (the country's own ground, no colony, in one piece by land) on which an enemy
 * stands or holds ground, and which has no frontier by land with ground outside it that an enemy holds, his or that
 * of a country fighting beside him (Japan's road into China was Manchukuo's ground). A land front stays with its
 * staff: China's line is not touched. The corps on that piece answer, never a fortress, a row marked
 * to stay or a row the plan has waiting. The hold is the record's: `mainCampaign` takes it off for the month's
 * fighting and puts it back where the corps then stands, and for that month the corps marches, rides and fights
 * only on its own piece of home ground and never sails (the director, 16:17Z), so a freed division is never the
 * free staff's to ship abroad. None for the player, nor with the far side off.
 */
export function answering(g: Game, nat: string): Corps[] {
  return seaAnswers(g, nat).map((x) => x.c);
}

/** Told, as a staff's fighting opens, of each held row that answers this month and the ground it is tied to (`on`). For tests and readings: nothing in the game listens. */
export const answerWatch: { tell: ((e: { nat: string; rows: { corps: Corps; on: Set<number> }[] }) => void) | null } = { tell: null };

/**
 * Runs a staff's fighting with its answering rows off hold and tied to their own ground (a piece of home ground an
 * enemy reached from the sea, a front's ground he came to by land, or the two together), and puts the hold back on
 * each where it then stands.
 */
export function withAnswer<T>(g: Game, nat: string, run: () => T): T {
  const answer = answers(g, nat);
  if (answer.length) answerWatch.tell?.({ nat, rows: answer.map((x) => ({ corps: x.c, on: x.on })) });
  for (const x of answer) { x.c.hold = false; tied.set(x.c.id, x.on); }
  try { return run(); } finally { for (const x of answer) if (!x.c.dead) x.c.hold = true; tied = new Map(); }
}

/** Each corps that answers this month, with the ground it answers on: from the sea (`answering`), by land (`frontAnswering`), or both. */
function answers(g: Game, nat: string): { c: Corps; on: Set<number> }[] {
  const out = seaAnswers(g, nat);
  for (const x of landAnswers(g, nat)) {
    const k = out.findIndex((y) => y.c === x.c);
    if (k < 0) out.push(x); else out[k] = { c: x.c, on: new Set([...out[k].on, ...x.on]) };
  }
  return out;
}

/** Each corps that answers a landing from the sea, with the piece of home ground it answers on. */
function seaAnswers(g: Game, nat: string): { c: Corps; on: Set<number> }[] {
  if (!farOn(g) || nat === g.human) return [];
  const home = (r: Region): boolean => homeland(r, nat) && beyondEurope(r);
  const out: { c: Corps; on: Set<number> }[] = [], seen = new Set<number>();
  for (const r0 of g.regions) {
    if (seen.has(r0.id) || !home(r0)) continue;
    const piece = [r0.id];
    seen.add(r0.id);
    for (let i = 0; i < piece.length; i++) for (const j of g.regions[piece[i]].nb) if (!seen.has(j) && home(g.regions[j])) { seen.add(j); piece.push(j); }
    const on = new Set<number>(piece);
    const foe = (r: Region): boolean => atWar(g, nat, ctl(g, r));
    if (!piece.some((id) => foe(g.regions[id]) || g.regions[id].units.some((u) => !u.dead && atWar(g, nat, u.nat)))) continue;
    if (piece.some((id) => g.regions[id].nb.some((j) => !on.has(j) && foe(g.regions[j])))) continue;
    for (const c of g.corps) if (c.nat === nat && !c.dead && c.hold && !c.stay && c.kind !== 'fort' && on.has(c.reg) && !planWaits(c)) out.push({ c, on });
  }
  return out;
}

/**
 * The held corps that answer an attack by land on their front this month: the land twin of `answering` (the design
 * director's ruling B11 of 25 November 2026, design-director/pacific-japan-1125.md: "Held armies: yes, widened to
 * the front. One rule for every nation: when an enemy army enters a front's ground by land, every held row on that
 * front is freed for that front's defence (not beyond it), as b641 does from the sea. A war declared on a nation
 * frees its holds on the front that faces that enemy." The audit's finding: a player's Japan that struck north met
 * sixteen of the Soviet Far East's eighteen rows on hold, and the Dutch corps Britain keeps on Java stood still
 * while an army that had landed marched past them).
 *
 * The front is a front as the staff reads its own (staff.ts `fronts`), every province of its edge on ground the rule
 * reads (`answersHere`): the far side of the chart with the far switch on; and with Units decide on, at a stop that
 * keeps no book, the old chart's and the Americas' too (the design director's ruling of 14:15Z of 25 November 2026,
 * audit item 38: "B11's one rule on both charts"). Its edge lies on one chart, and its rows and its ground are of
 * that chart: a front with a foot on each is read by neither, as before. Otherwise the old chart's fronts and the
 * Americas' stand as they did.
 *
 * What frees a row: two triggers, one to each chart, as the design director ruled at 15:09Z of 25 November 2026
 * (design-director/pacific-japan-1125.md, "Held rows on the old chart: four readings before the gate", point 1).
 * - The far side keeps its built trigger, unchanged in every state of the two switches: a staff there has a front
 *   from the month it is at war with the country across it, its fronts split by enemy, so the war itself frees the
 *   holds on the front that faces that enemy, before he has crossed.
 * - On the old chart a row answers only when an enemy at war with its country holds ground of its side (a country of
 *   its side's, or ground its side held on the first day) on the row's own province or beside it (`entered`). The
 *   old chart's fronts are joined, as they always were (Germany has one front from Poland to France), so the war
 *   alone freed rows held against another enemy: seed 17, 138 row-answers with no enemy near, the Berlin garrison
 *   sent to Moravia in the first month, the Saar's corps freed by a war with Poland. "Holds" reads the town and the
 *   field alike: an enemy army laid round a town of its side that still holds is on that ground, as the front's
 *   ground already counts it (ground "the enemy has taken from its side or stands round"); and a town of its side
 *   the enemy holds is his, though an army of its side stands round it, as the form's count read it. The cause is read each month: the month
 *   it is gone the row does not answer and its hold stands. A row next behind the front answers by it too, once the
 *   enemy holds ground of its side beside it (the Paris garrison when Champagne is lost); one two provinces back does
 *   not.
 *
 * By land. An enemy who has only come ashore has not entered by land: where everything he holds on a front is
 * ground of this side's that he reached from the sea in that same move (`beach`), nobody answers by this rule, and
 * on the old chart a beach is no ground of its side that he holds, for the cause: a row whose only such neighbour is
 * a beach does not answer by land (15:09Z, point 4). Home
 * ground reached from the sea is `answering`'s. The month he goes on overland, into the next province or into the
 * town he stood round, the front is entered and its rows answer. Ground he took from somebody else, or held before
 * the war, is no beach: a front that faces it is a front by land from its first day.
 *
 * Its rows are the held corps that stand on the front itself: on the front's own provinces or on the friendly
 * ground next behind them, where the rule reads, as the staff's sums already read a garrison "on the front
 * itself" (staff.ts `fronts`: "one further back stays where it is"); on the old chart, of those, only a row the
 * cause above frees. A row further back stays held until the front comes to it. A corps on the ground of two
 * fronts answers on both. (The skeptic of 25 November 2026 asked for every member of the front by the staff's one
 * membership instead, staff.ts `membership`, so that the reserve at Ulan-Ude answers with the armies on the line. Tried and not kept: a corps behind the lines is a member of the front nearest
 * it however far off that is. In a war nobody played, Japan at peace with the Soviet Union, the Korea Army's two
 * held divisions stood at Kaifeng and Pengpu in China by the third month with no enemy on Japan's ground;
 * Kamchatka's garrison answered for Manchukuo's front with a hundred provinces to go to, and Sumatra's garrisons
 * for Java's. The staff's own sums count a held row toward a front only on the front itself. Put to the design
 * director as the edge left open.)
 *
 * Its ground is its side's own ground on that front, where the rule reads: of the front's own provinces and
 * the friendly ground next behind them, what is a country of its side's (its own, a client's, an ally's) or was its
 * side's on the first day (far.ts `heldFirst`: Japan's ground in China); and such ground on that front as the enemy
 * has taken from its side or stands round, which is the front's to win back. What its side has taken in an enemy's
 * country since is beyond the front: no row is sent onto it, and none goes to win it back when it is lost again. A
 * row that already stands on such ground answers where it stands. (As first built the ground was read from who held
 * a province now and who held it last, month by month, so where the staff's own offensive went forward the held rows
 * followed it: in one war the Transbaikal district's army at Chita, a held row all the while, stood at Tatung in
 * China in its fifth month. The skeptic's finding.)
 *
 * The rows come off hold for the month's fighting, tied to that ground as a home row is tied to its piece of home
 * ground: they defend, they counter-attack, they march and ride on it; they go nowhere beyond it, and they are not
 * taken off it by sea, cut off or broken as they may be (`evacuations`). The hold is back on each where it then
 * stands, so a row that answered is a held row still when the enemy is gone.
 *
 * Never a fortress, engineers (the staff leaves them to their works), a row marked to stay or kept inside its town,
 * a row somebody still waits to send somewhere (`waitsToGo`), a corps of a side theatre's own army (no province of
 * the far side lies in a side theatre today; on the old chart the side theatres' held rows are passed over, as the
 * filter was built), or one lent to the player's army. None for the player, whose corps no hold binds, nor where the
 * rule does not read (`answersHere`). The book's release by date stands as it was at every stop: this adds the
 * answer and takes nothing away (14:15Z).
 */
export function frontAnswering(g: Game, nat: string): Corps[] {
  return landAnswers(g, nat).map((x) => x.c);
}

/**
 * True of a held row somebody still waits to send somewhere: the hold is that order's, and an attack by land does not
 * take it off (B11, the bound the form was built to). The plan has it waiting for its road or a follow-on
 * (planfronts.ts); the staff's ships brought it up for a shore and keep it at its harbour (`hop`); or, by the book
 * at the stops that keep one, it stands on ground its country's line gives it (line.ts, `lineKeeps`), a dated attack
 * still to come names it or one still owed holds it (stations.ts), or it goes with another corps and is let go with
 * that corps (stations.ts, `goesWith`). A corps the book stands on a station is marked to stay, and is passed over
 * for that.
 */
const waitsToGo = (g: Game, c: Corps): boolean => planWaits(c) || g.flags[`st:hopUp:${c.id}`] !== undefined
  || lineKeeps(g, c) || bookedAhead(g, c) || g.flags[`bkl:${c.id}`] !== undefined || goesWith(g, c) !== null;

/**
 * True for ground of this nation's side that an enemy reached from the sea in the move that won it: a beach he took
 * as he landed, or the field of one whose town still holds, his army round it since the day he came ashore. A
 * landing that wins its shore leaves the month on it (navy.ts `landCorps`, `shoreWon`), and that month is the month
 * the ground changed hands or the siege was laid. A town that falls later falls to an army already ashore: by land.
 * A landing thrown back marks nothing, so the province is no beach if it falls to a march in that same month; and a
 * later wave put ashore on ground already won leaves the first wave's month standing. Ground taken by a drop from
 * the air is marked the same way and is a beach too (the design director's ruling of 13:39Z, 25 November 2026, on
 * B11's eighth point: "mark it like a beach"). The mark is written where the rule reads by land: on the far side, and
 * on the old chart under Units decide at a stop that keeps no book (history.ts `unitsFree`; 15:09Z, point 4). (A war
 * saved before the mark was kept has none:
 * its beaches read as entered by land, and their rows answer.)
 */
function beach(g: Game, nat: string, r: Region): boolean {
  const town = allied(g, nat, r.ctrl);
  if (!town && !(r.prev !== null && allied(g, nat, r.prev))) return false;
  return g.flags[`shoreWon:${r.id}`] === (town ? investedOn(g, r) : r.since);
}

/**
 * Whether a held row answers an attack by land on this province (B11, `frontAnswering`): the one gate of that rule.
 * On the far side of the chart, with the far switch on, at every stop, as first built (the design director's B11 of
 * 25 November 2026). On the old chart and the Americas' side, with Units decide on and at a stop that keeps no book
 * (stops 3 to 5): the same rule, brought there by the design director's ruling of 14:15Z of 25 November 2026 (audit
 * item 38, "B11's one rule on both charts, behind Units decide, stops 3 to 5"). At the book's stops the book's
 * release is the record's hand there, and with Units decide off the old chart is as it was: no row answers there.
 * Asked of no province, whether it answers anywhere this month.
 */
export function answersHere(g: Game, at?: Region | number): boolean {
  const old = unitsFree(g);
  if (at === undefined) return farOn(g) || old;
  return shoreOf(at) === 2 ? farOn(g) : old;
}

/** Each corps that answers an attack by land, with its front's ground. */
function landAnswers(g: Game, nat: string): { c: Corps; on: Set<number> }[] {
  if (!answersHere(g) || nat === g.human || !g.nations[nat].atWar.length) return [];
  // (Not a corps a side theatre's own staff runs, nor one whose hold is this month's only, nor a garrison the record
  // keeps inside its town, nor a corps that marches with the player's army at his asking: that one takes his orders.)
  const rows = g.corps.filter((c) => c.nat === nat && !c.dead && c.hold && !c.stay && !c.fortress && c.joint === undefined && c.kind !== 'fort' && c.kind !== 'eng' && answersHere(g, c.reg)
    && !waitsToGo(g, c) && !standBy.has(c) && theatreOf(g, c) < 0 && !aside(g, g.regions[c.reg], nat));
  if (!rows.length) return [];
  const friendly = (r: Region): boolean => allied(g, nat, ctl(g, r)) && !aside(g, r, nat);
  // (Its side's own ground, where the rule reads: a country of its side's, or ground its side held on the first day.)
  const side = (r: Region): boolean => allied(g, nat, r.owner) || allied(g, nat, heldFirst(r));
  const ours = (r: Region): boolean => answersHere(g, r) && side(r);
  // (On the old chart, what frees a row: an enemy at war with its country holds ground of its side on the row's own
  // province or beside it, and that ground is no beach, which is a landing's and no entry by land. "Holds" reads the
  // town and the field alike: an army laid round a town of its side that still holds is on that ground, as the front's
  // ground below counts it; and a town of its side the enemy holds is his, though an army of its side stands round it
  // (the form's count of the 6,108 row-months read who holds the town, and the cause is true wherever that count is).
  // The design director's ruling of 15:09Z, 25 November 2026, point 1: "a row answers
  // when an enemy holds ground of its side on its own province or beside it". The far side keeps its built trigger,
  // the war itself on the front that faces that enemy. Read each month: the month it is gone the row does not answer.)
  const entered = (c: Corps): boolean => [c.reg, ...g.regions[c.reg].nb].some((id) => {
    const r = g.regions[id];
    return (atWar(g, nat, r.ctrl) || atWar(g, nat, ctl(g, r))) && side(r) && !beach(g, nat, r);
  });
  const grounds = new Map<Corps, Set<number>>();
  for (const f of fronts(g, nat, { skip: (r) => aside(g, r, nat) })) {
    // (A front the rule reads whole, on one chart: as the staff reads its own on the far side, `ownFront`, and under
    // Units decide at a stop that keeps no book a front of the old chart too, `answersHere`. A front with a foot on
    // each chart is read by neither, as it was before, and a row answers and is tied only on its front's own chart:
    // so the far side is as it was in every state of the two switches. The skeptic's finding of 25 November 2026:
    // with both switches on, the Saharan front read whole tied France's Tunisia Command at Mareth to far-side ground
    // as far as El Fasher, and the Sudan Defence Force to Ouargla. Whether such a front is one front to both charts
    // is put to the design director.)
    const far = ownFront(g, f);
    if (!far && !(f.edge.length && f.edge.every((id) => shoreOf(id) !== 2 && answersHere(g, id)))) continue;
    const chart = (id: number): boolean => (shoreOf(id) === 2) === far;
    const his: Region[] = [];
    for (let id = 0; id < f.depth.length; id++) if (f.depth[id] >= 1) his.push(g.regions[id]);
    if (his.every((r) => beach(g, nat, r))) continue;
    // (The front itself: its own provinces and the friendly ground next behind them.)
    const line = new Set<number>(f.ours);
    for (const id of f.ours) for (const j of g.regions[id].nb) if (friendly(g.regions[j])) line.add(j);
    const here = rows.filter((c) => line.has(c.reg) && chart(c.reg) && (far || entered(c)));
    if (!here.length) continue;
    // (Its ground: of the front itself, what is its side's own; and what the enemy has taken of its side's own
    // ground there, or stands round, which is the front's to win back. Never what its side took in his country.)
    const on = new Set<number>();
    for (const id of line) if (chart(id) && ours(g.regions[id])) on.add(id);
    for (const r of his) if (chart(r.id) && ours(r) && (allied(g, nat, r.ctrl) || (r.prev !== null && allied(g, nat, r.prev)))) on.add(r.id);
    for (const c of here) {
      // (Where it stands is its ground whatever that ground is: a row is never barred from its own post.)
      let was = grounds.get(c);
      if (!was) grounds.set(c, (was = new Set([c.reg])));
      for (const id of on) was.add(id);
    }
  }
  return rows.filter((c) => grounds.has(c)).map((c) => ({ c, on: grounds.get(c)! }));
}

/** Runs a nation's corps in each overseas theatre by that theatre's plan. */
/**
 * The quay of the army abroad on a theatre's ground (the second front by the map, release 2, secondfront.ts behind
 * its switch): a staging place of the theatre's own plan too, for the landing force of open.json 'descent.force'.
 * An army in a theatre stands aside while the main plan is carried out (`campaignMoves`), and the main plan keeps
 * the quay: so the army of the Nile, eighteen corps of it in Libya with nobody left to fight, was named a quay at
 * Tobruk month after month and nobody was sent there, since the quay was the main plan's and the corps the
 * theatre's. With a phase that defends or attacks the quay is added to its staging places; with none, a phase
 * that defends and keeps the quay. The phase as it was with that rule off, with no quay named this season, and
 * where the quay lies neither on the theatre's ground nor within three marches of it over friendly ground.
 * (Those three marches are the ones the army abroad is named a quay by, staff.ts `abroad`. In a test war the army of
 * the Nile, with Libya cleared, was named Hurghada on the Red Sea for a landing behind the Italians in Eritrea, on
 * the strength of four corps at Cairo three marches off: Hurghada is no ground of the desert theatre, the corps
 * were the theatre's, and the quay stood empty for seventeen months while the staff named it afresh each season.
 * `callToQuay` lets the called corps take the road to it.)
 */
export function quayInTheatre(g: Game, nat: string, ph: PlanPhase | null, ground: Set<number>): PlanPhase | null {
  if (!secondFrontOn(g) || ph?.posture === 'redeploy') return ph;
  const q = g.regions[(g.flags[`st:quay:${nat}:o`] ?? 0) - 1];
  if (!q || !allied(g, nat, q.ctrl) || g.turn - (g.flags[`st:quayAt:${nat}:o`] ?? -99) >= 3) return ph;
  if (!ground.has(q.id) && !quayRoad(g, nat, q).some((id) => ground.has(id))) return ph;
  const want = Math.max(ph?.staging?.[q.name] ?? 0, OPEN.descent.force);
  return ph ? { ...ph, staging: { ...(ph.staging ?? {}), [q.name]: want } } : { from: g.turn, to: g.turn, posture: 'defend', staging: { [q.name]: want } };
}

/** The friendly ground within three marches of a quay: the road an army called to it from a theatre beside it may take. */
function quayRoad(g: Game, nat: string, q: Region): number[] {
  const d = hops(g, q.id, (r) => allied(g, nat, ctl(g, r)));
  const on: number[] = [];
  for (let id = 0; id < d.length; id++) if (d[id] >= 0 && d[id] <= 3) on.push(id);
  return on;
}

function overseas(g: Game, nat: string): void {
  const n = g.nations[nat];
  const ids = theatreRegions(g);
  THEATRES.forEach((T, k) => {
    const open = isOpen(g);
    const phases = open ? [] : T.plans[nat];
    if (!(open ? apart(g, k, nat) : phases && begun(g, k)) || !n.alive || !g.corps.some((c) => c.nat === nat && ids[k].has(c.reg))) return;
    // Some phases wait on someone else's war, as in the main plan, or on how the theatre's own war has gone.
    // In free play the army's own staff weighs up the theatre instead.
    const ph = quayInTheatre(g, nat, open ? theatreStaff(g, nat, ids[k], k) : theatrePhase(g, nat, phases), ids[k]);
    armyApart(g, nat, ids[k], k, ph, phases, g.byName[ph?.base ?? T.bases?.[nat] ?? '']);
  });
}

/**
 * One month of an army that is run apart from the main one, on its own ground and to its own plan: a theatre's
 * overseas (`overseas`), or one that stands apart on Europe's chart (sidewar.ts). `k` is the number its staff's
 * memory goes by, `phases` the plan the record gives it (none in free play), `base` the place it falls back on.
 */
function armyApart(g: Game, nat: string, ground: Set<number>, k: number, ph: PlanPhase | null, phases: PlanPhase[], base: Region | undefined): void {
  const n = g.nations[nat];
  if (ph?.declare) for (const e of ph.declare) declareWar(g, nat, e);
  if (!n.alive || !n.atWar.length) return;
  if (ph?.landings) landings(g, nat, ph, ground);
  if (ph?.release) release(g, nat, ph.release);
  const rest = g.corps.filter((c) => c.nat === nat && !c.hold && !ground.has(c.reg));
  for (const c of rest) c.hold = true;
  scope = ground;
  quiet = !!ph?.quiet;
  single = ph?.renew === false;
  waves = ph?.waves ?? 2;
  striking = ph?.effort !== undefined;
  leaving = ph?.withdraw ?? null;
  given = new Set((ph?.abandon ?? []).map((nm) => g.byName[nm]?.id).filter((id): id is number => id !== undefined && ground.has(id)));
  entrusted = handedOver(g, nat, ph);
  masked = new Set((ph?.mask ?? []).map((nm) => g.byName[nm]?.id).filter((id): id is number => id !== undefined));
  try {
    sorties(g, nat);
    sieges(g, nat);
    overrun(g, nat);
    // The plan's standing orders come first: the force it keeps at a place stays, and ground it gives up is left,
    // the army falling back along the road to the base that feeds it.
    hold(g, nat, ph);
    if (base) fallBack(g, nat, base.id);
    // Whoever the plan has named so far, and anyone at war with this nation who is on the theatre's ground.
    const enemies = new Set<string>();
    for (const p of phases) if (p.from <= g.turn) for (const e of p.enemies ?? []) if (n.atWar.includes(e)) enemies.add(e);
    for (const id of ground) { const r = g.regions[id]; if (n.atWar.includes(r.ctrl)) enemies.add(r.ctrl); }
    // An army overseas brings its guns up as the main army does: the guns go where the works are (the grand campaign).
    if (enemies.size) { gunsUp(g, nat, enemies, ph?.targets ? new Set(ph.targets) : null); teamsUp(g, nat, enemies, ph?.targets ? new Set(ph.targets) : null); }
    // (The support teams' reckoning reads where this theatre's plan attacks this month: plannow.ts.)
    planSet(g, nat, k, ground, { attack: ph?.posture === 'attack' && enemies.size > 0, only: ph?.targets ? new Set(ph.targets) : null });
    if (ph?.posture === 'attack' && enemies.size) {
      const only = ph.targets ? new Set(ph.targets) : null;
      // Nothing outside the theatre, and nothing the plan has not named, draws this army on.
      const halt = new Set([...(ph.siege ?? []), ...(ph.mask ?? [])]), edge = new Set(halt);
      for (const r of g.regions) {
        if (!ground.has(r.id)) { halt.add(r.name); edge.add(r.name); }
        else if (only && !only.has(r.name)) halt.add(r.name);
      }
      // (The month a main effort is named the army masses and attacks nowhere: the word of it runs ahead of the blow.)
      if (!ph.massing) {
        softenLine(g, nat, enemies, halt, only, ph.minOdds ?? 1.3, ph.oddsFor);
        offensive(g, nat, ph.objectives ?? [], enemies, ph.minOdds ?? 1.3, [], true, true, halt, only, ph.oddsFor);
      }
      // With the month's fighting done the rest of the army closes up to wherever the enemy now stands.
      if (n.alive) { inEffort(g, () => advance(g, nat, enemies, 0, null, edge)); mass(g, nat, ph); inEffort(g, () => defend(g, nat, false)); }
    } else {
      gather(g, nat, ph); mass(g, nat, ph);
      // (An army that stands apart on Europe's chart takes the weak point before it on the defensive too: sidewar.ts.)
      if (sideRun) localAttacks(g, nat);
      if (n.alive) defend(g, nat);
    }
  } finally {
    // The troops that have just won the country round a town go straight on into it, if the odds allow.
    if (n.alive) sieges(g, nat, true);
    scope = null;
    quiet = false;
    single = false;
    waves = 2;
    striking = false;
    leaving = null;
    given = new Set();
    entrusted = new Set();
    masked = new Set();
    massed = new Set();
    for (const c of rest) c.hold = false;
  }
}

function mainCampaign(g: Game, nat: string): void {
  const n = g.nations[nat];
  const open = isOpen(g);
  // (The far side: ground taken has to be held. The staff names its garrisons before it reads its fronts, and never
  // from the rows a plan keeps for itself: rider C of 20:45Z, 20 November 2026, to ruling 234. staff.ts, garrisonMonth.)
  // (And a port it has taken gets its rear garrison first, so that the staff's own garrison counts it and the corps
  // that took the port is no longer its last guard: staff.ts, rearMonth.)
  if (open) rearMonth(g, nat);
  if (open) { const plans = plansKeep(g, nat); garrisonMonth(g, nat, (c) => plans.has(c.name)); }
  // (The far side: where no book dates Japan's strike south, the readiness test names its month before the great choices are read. readiness.ts.)
  // (Japan's war plans, roads.ts: where that rule reads, its own month weighs the staff's roads in the place of the one test. False everywhere else.)
  if (open && !roadsMonth(g, nat)) readinessMonth(g, nat);
  if (open) decide(g, nat, (r) => aside(g, r, nat));
  // (The fronts of a plan taken from the record, where no book dates its rows: whose each row is this month, read
  // once the month's great choices are made. planfronts.ts, rider b633 to ruling 234. None with the far side off.)
  if (open) plansHold(g, nat);
  const FR = open ? frontsTick(g, nat) : null;
  // (A hop before is met once it is made: the staff marks the hops it finds made as its month opens and as it closes. Ruling 234, note 22:05Z of 20 November 2026; planfronts.ts.)
  if (FR) hopsRead(g, nat, FR.plan);
  const planned = phaseFor(g, nat);
  // Some phases wait on someone else's war: Germany's allies only march east if Germany does.
  const ph = planned?.ifAtWar && !atWar(g, planned.ifAtWar[0], planned.ifAtWar[1]) ? null : planned;
  // (Captured orders, release 2, captured.ts, behind its switch: the orders the army is given this month are noted
  // as they go out, for whoever takes one of its generals with his papers. Nothing with the switch off.)
  ordersIssued(g, nat, ph);
  if (ph?.declare) {
    let go = true;
    if (ph.declareWhenCollapsing) {
      const t = g.nations[ph.declareWhenCollapsing];
      go = t.alive ? collapseScore(g, t.id) >= (ph.collapseAt ?? 0.3 * t.resilience) : !!t.fellOn;
    }
    if (go) for (const e of ph.declare) declareWar(g, nat, e);
    if (open) afterDeclaring(g, nat);
    // (Japan's war plans, roads.ts: the declaration carries the road taken, in plain words. Nothing where no road was taken this month.)
    if (open) roadsTold(g, nat);
  }
  // (The corps the plan takes off hold this month: its named reserves the month it goes, its own landing forces later. staff.ts.)
  // (A row that goes with a corps the plan lets go is let go with it: rider b604 to ruling 234, stations.ts.)
  // (A row the plan has waiting, for its road or a follow-on, is not let go: planfronts.ts, rider b633. A row on a
  // live front that is let go from its quay is still its front's: it fights there and goes nowhere else.)
  if (open) for (const nm of freed(g, nat)) {
    for (const x of ridersOf(g, nat, nm)) if (x.hold && !x.stay && !planWaits(x)) x.hold = false;
    const c = g.corps.find((x) => x.nat === nat && x.name === nm && !x.dead);
    if (c && c.hold && !c.stay && !planWaits(c)) c.hold = false;
  }
  // (The strikes the plan orders of its carriers fall with the declaration, before the admirals read the month.)
  for (const s of ph?.strikes ?? []) plannedStrike(g, nat, s.fleet, s.harbour, s.home);
  // (By the book the record's covering fleets take their seas first: stations.ts. None with the far side off.)
  const cover = bookFleets(g, nat);
  navalAI(g, nat, cover.length ? [...cover, ...(ph?.fleets ?? [])] : ph?.fleets);
  shoreAI(g, nat);
  // (A landing plan holds the sky it lands under: its air staff is told the shores it still owes a landing on. Rider b631 (iv) to ruling 234.)
  airAI(g, nat, ph, planSkies(g, nat, ph, FR));
  // (Release 2, groundstaff.ts: in a month when its oil is short the groups that have had nothing to fly at since last
  // month stand down, once the rest are based and flown. Nothing with that rule's switch off.)
  staffGrounds(g, nat);
  if (open) homeAgain(g, nat);
  // A nation at peace gives its army no orders, unless its staff is bringing it up for a war of its own choosing.
  // (A rival's demand, noscript.ts rivalMuster: or it has given the player notice that it may sail for ground of his.
  // Then it brings a landing's force to the harbour it would sail from, as `mass` fills a quay, and gives no other
  // order. Nothing with that rule's switch off.)
  if (!n.atWar.length && !(open && ph?.posture === 'redeploy')) {
    const quay = open && ph ? rivalMuster(g, nat) : null;
    if (quay) { try { mass(g, nat, { ...ph!, staging: { [quay.name]: OPEN.descent.force } }); } finally { endStaffMonth(); } }
    return;
  }
  // (By the book the record's big attacks go in on their month, ahead of the plan's own landings and the staff's asks: stations.ts.)
  // (A corps the great blow's own landings still have to put ashore waits for its landing: no later row takes it. `blowOwes`.)
  blow = ph;
  bookAttacks(g, nat, blowOwes(g, nat, ph));
  // (And the landings of the book's great blow sail on the record's own shipping, as the table's do: rider b626.)
  if (ph?.landings) { if (bookSails(g, nat)) onOwnShipping(nat, () => landings(g, nat, ph)); else landings(g, nat, ph); }
  // (The plan's fronts: a landing of its own still owed when its two months are over stays the plan's while its
  // row's front lives; then the moves by land and the follow-ons by month. The ships are told what is still to come.)
  const owed = FR && !ph?.landings ? owedLandings(g, nat, FR) : null;
  if (owed) landings(g, nat, owed);
  const sea = FR ? frontsMonth(g, nat, FR, ph?.landings ? ph : owed, ph) : ph;
  // (Help for threatened colonies, release 2, colonyhelp.ts behind its switch: the corps that rule shipped to a
  // front overseas are that front's for some months, and the month's landings elsewhere do not take them. Read
  // here for the country's whole month, `campaignMoves`. Nothing with the switch off.)
  colonyKept = open && colonyHelpOn(g) && nat !== g.human && n.atWar.length ? keptCorps(g, nat, eyeOf(g, nat), abroad) : null;
  // (Release 2, nextwar.ts, behind its switch: one corps of an army whose war across the other ocean is won sails before the month's landings.)
  const gone = open && nextWarOn(g) ? toTheNextWar(g, nat, NEXTWAR.first) : 0;
  if (open) { descent(g, nat); hop(g, nat, sea); followAshore(g, nat); ferry(g, nat); reinforce(g, nat); overToTheLine(g, nat); helpColonies(g, nat); }
  if (open && nextWarOn(g)) toTheNextWar(g, nat, NEXTWAR.most - gone);
  if (ph?.release) release(g, nat, ph.release);
  const posture = ph?.posture ?? 'defend';
  entrusted = handedOver(g, nat, ph);
  given = new Set((ph?.abandon ?? []).map((nm) => g.byName[nm]?.id).filter((id): id is number => id !== undefined));
  quiet = !!ph?.quiet;
  single = ph?.renew === false;
  waves = ph?.waves ?? 2;
  bound = ph?.strict ? new Set(ph.targets ?? []) : null;
  near = ph?.near ?? null;
  // (By the book, a raid whose months are over comes back inside the record's line, before the month's fighting and after it.)
  lineHome(g, nat, g.turn);
  // (An enemy come from the sea onto the country's own home ground is answered by the corps held there, for the
  // month's fighting only: rider b641 (f) to ruling 234, `answering`. An attack by land on a front is answered the
  // same way by the corps held on that front: the design director's B11 of 25 November 2026, `frontAnswering`. None
  // where `answersHere` reads nothing.)
  try { withAnswer(g, nat, () => { fight(g, nat, ph, posture); lineHome(g, nat, g.turn + 1); }); } finally { if (FR) hopsRead(g, nat, FR.plan); endStaffMonth(); }
}

/** The staff's month is over: the corps it massed, entrusted and gave are free again, and the phase's manner is forgotten. */
export function endStaffMonth(): void { colonyKept = null; entrusted = new Set(); massed = new Set(); given = new Set(); quiet = false; single = false; waves = 2; bound = null; near = null; }

/**
 * By the book, when a raid's months are over its corps go back inside the record's line (ruling 215(c)): every corps
 * of the invader's side standing on ground the line leaves out in month `t` marches for the nearest ground of its own
 * side's inside the line. At the start of the month the ground they have left goes back (ruling 219, lineGiveBack).
 */
export function lineHome(g: Game, nat: string, t: number): void {
  if (!lineAny(g, nat)) return;
  if (t === g.turn) lineGiveBack(g, nat);
  try { lineMarch(g, nat, t); } finally {
    // (A held corps sent back inside is held again where it comes to rest, this month or a later one: line.ts,
    // `lineKeeps`. It is marked when it sets out, `lnh`, and the mark goes when it is held again or is no more.)
    for (const c of g.corps) {
      const mark = `lnh:${c.id}`;
      if (c.nat !== nat || g.flags[mark] === undefined) continue;
      if (c.dead) delete g.flags[mark];
      else if (lineKeeps(g, c, t)) { c.hold = true; delete g.flags[mark]; }
    }
  }
}

function lineMarch(g: Game, nat: string, t: number): void {
  for (const c of g.corps) {
    if (c.nat !== nat || c.dead || c.kind === 'fort' || tied.has(c.id) || !lineLeaves(g, nat, g.regions[c.reg], t)) continue;
    if (c.town !== undefined && !takeField(g, c)) continue;
    if (c.hold) g.flags[`lnh:${c.id}`] = 1;
    c.hold = false;
    const ours = (r: Region): boolean => allied(g, nat, ctl(g, r));
    const d = hops(g, c.reg, ours);
    // (The far side, the design director's 13:08Z of 22 November 2026 to ruling 234: the goal is a place the move can
    // take it, the nearest ground inside the line that has room. As built the goal was the nearest ground inside the
    // line whoever stood on it. In war 11 at the book's first stop the 23rd Army's brigades stood at Chuanhsien in
    // July 1945, the last month of its span; the 11th Army's rows had come back from Kweilin into Kukong before
    // them, Kukong held five corps and was the goal, and the brigades stood off the line in August with Lingling
    // next door open. With no ground inside the line that has room the goal is the nearest, as it was.)
    const roomy = farOn(g);
    const rooms: number[] = [];
    let goal: Region | null = null, full: Region | null = null;
    for (const r of g.regions) {
      if (d[r.id] <= 0 || !allied(g, nat, r.ctrl) || lineLeaves(g, nat, r, t)) continue;
      if (roomy && !fits(g, r, nat, [c], { rows: friendlyUnits(g, r, nat).length })) { if (!full || d[r.id] < d[full.id]) full = r; }
      else { if (!goal || d[r.id] < d[goal.id]) goal = r; if (roomy) rooms.push(r.id); }
    }
    goal ??= full;
    // (The far side, the design director's 14:55Z of 22 November 2026 to ruling 234: a corps counts its march by roads
    // that have room. It steps to the neighbour with room that is nearest any ground inside the line with room,
    // counting only through ground with room: one map, a staff sends a corps by a road it can take. As built it fixed
    // one goal, the nearest ground inside the line with room and of several as near the first on the chart's list,
    // and stepped only to a neighbour nearer that goal. In war 11 at the book's first stop three of the 11th Army's
    // rows stood at Kweilin in July 1945, the last month of its span. Five places inside the line stood two marches
    // off and the goal was Swatow, by Kukong; Kukong took its fifth corps that month, and the 34th, 58th and 68th and
    // the 3rd and 13th had no step, with Chuanhsien next door empty and Lingling beyond it open. In August the line
    // gave Chuanhsien back and they stood at Kweilin beyond the line for good. With no such road it is as it was.)
    if (rooms.length) {
      const has = (r: Region): boolean => fits(g, r, nat, [c], { rows: friendlyUnits(g, r, nat).length });
      const near = new Int16Array(g.regions.length).fill(-1);
      for (const id of rooms) near[id] = 0;
      for (let i = 0; i < rooms.length; i++) for (const j of g.regions[rooms[i]].nb) {
        if (near[j] >= 0 || !ours(g.regions[j]) || !(j === c.reg || has(g.regions[j]))) continue;
        near[j] = near[rooms[i]] + 1; rooms.push(j);
      }
      if (near[c.reg] > 0) {
        for (let step = 0; step < 6 && c.ap > 0 && near[c.reg] > 0; step++) {
          let next: Region | null = null;
          for (const j of g.regions[c.reg].nb) {
            if (near[j] < 0 || near[j] >= near[c.reg] || !has(g.regions[j])) continue;
            if (!next || near[j] < near[next.id] || (near[j] === near[next.id] && j < next.id)) next = g.regions[j];
          }
          if (!next || !moveTo(g, c, next)) break;
        }
        continue;
      }
    }
    // With no road home inside the line, it is taken out by sea (the director, 18:59Z): under F to the nearest
    // harbour its country holds there inside the line, or else home. Never stranded beyond the line.
    if (!goal) {
      const here = g.regions[c.reg];
      const to = (EASTERN.nearRefuge ? nearHarbour(g, nat, here, (r) => !lineLeaves(g, nat, r, t)) : null) ?? (g.nations[nat].capital >= 0 ? g.regions[g.nations[nat].capital] : null);
      if (to && to.id !== here.id) takeOut(g, c, to);
      continue;
    }
    const back = hops(g, goal.id, ours);
    for (let step = 0; step < 6 && c.ap > 0 && c.reg !== goal.id; step++) {
      let next: Region | null = null;
      for (const j of g.regions[c.reg].nb) {
        if (back[j] < 0 || back[j] >= back[c.reg] || !fits(g, g.regions[j], nat, [c], { rows: placed(g, g.regions[j], nat).length })) continue;
        if (!next || back[j] < back[next.id]) next = g.regions[j];
      }
      if (!next || !moveTo(g, c, next)) break;
    }
  }
}

/**
 * Raids go back (ruling 219): ground beyond the record's line this month with nobody of the invader's side left on it
 * returns to whoever held it before the raid, as the record's withdrawals did: as if his army had walked back in, so
 * the province changes hands by the rules a march into an empty province follows (siege.ts, arrive). Computer against
 * computer only. Returns the provinces that went back.
 */
export function lineGiveBack(g: Game, nat: string): Region[] {
  const back: Region[] = [];
  for (const { r, to } of lineGives(g, nat, g.turn)) if (arrive(g, r, to)) back.push(r);
  return back;
}

/**
 * The sectors of the front the plan has entrusted to an ally, where at least two of that ally's corps now stand.
 * In a theatre the allies came ashore side by side and the boundary between them was drawn before they sailed:
 * there the ally's sector is his from the day it is in friendly hands.
 */
function handedOver(g: Game, nat: string, ph: PlanPhase | null): Set<number> {
  const out = new Set<number>();
  for (const [ally, places] of Object.entries(ph?.entrust ?? {})) {
    if (!allied(g, nat, ally)) continue;
    for (const name of places) {
      const r = g.byName[name];
      if (r && allied(g, nat, r.ctrl) && (scope || r.units.filter((u) => u.nat === ally).length >= 2)) out.add(r.id);
    }
  }
  return out;
}

/** The month's operations on the main fronts, by the posture the plan calls for. */
function fight(g: Game, nat: string, ph: PlanPhase | null, posture: string): void {
  const n = g.nations[nat];
  // Towns under siege are dealt with first, while the troops round them have the whole month in hand.
  sorties(g, nat);
  sieges(g, nat);
  overrun(g, nat);
  if (!n.alive) return;
  try { fightOn(g, nat, ph, posture); } finally { if (n.alive) sieges(g, nat, true); }
}

function fightOn(g: Game, nat: string, ph: PlanPhase | null, posture: string): void {
  const n = g.nations[nat];
  hold(g, nat, ph);
  // An ally's capital on the ward has its guard before anything else is settled (ruling 233, riders b612 and b627).
  keepWards(g, nat, ph);
  // The coast watch is set before anybody marches for the front: a corps that has gone forward is not called back.
  mass(g, nat, ph, true);
  breakOut(g, nat);
  if (!n.alive) return;
  stepBack(g, nat);
  fallBack(g, nat);
  relieve(g, nat);
  if (posture === 'defend') {
    planSet(g, nat, -1, null, { attack: false, only: null });
    gather(g, nat, ph); mass(g, nat, ph);
    if (!scope && isOpen(g)) localAttacks(g, nat);
    if (n.alive) defend(g, nat);
    return;
  }
  const enemies = enemySet(g, nat);
  const follow = posture === 'attack' && !ph!.force;
  const halt = new Set([...(ph && g.turn === ph.from ? ph.haltOrder ?? [] : []), ...(ph?.siege ?? [])]);
  const only = ph?.targets ? new Set(ph.targets) : ph?.limited ? new Set(objectivesFor(g, nat)) : null;
  // (The support teams' reckoning reads where the plan attacks this month: plannow.ts.)
  planSet(g, nat, -1, null, { attack: true, only });
  gunsUp(g, nat, enemies, only);
  teamsUp(g, nat, enemies, only);
  // (The month a main effort is named the army masses and attacks nowhere: the word of it runs ahead of the blow.)
  if (!ph?.massing) {
    softenLine(g, nat, enemies, halt, only, ph?.minOdds ?? 1.3, ph?.oddsFor);
    offensive(g, nat, objectivesFor(g, nat), enemies, ph?.minOdds ?? 1.3, ph?.axis ?? [], g.turn > (ph?.from ?? 0), follow, halt, only, ph?.oddsFor);
    // (Quiet fronts keep fighting, release 2, quietfronts.ts: an offensive confined to the ground it names leaves the
    // staff's other fronts on the far side their weak points, as a quiet month does. Nothing with that switch off.)
    if (only && !scope && n.alive && quietFrontsOn(g)) {
      const pressed = new Set<string>();
      for (const name of only) { const r = g.byName[name]; if (r) pressed.add(ctl(g, r)); }
      const fights = g.reports.length, walked: string[] = [];
      localAttacks(g, nat, pressed, walked);
      quietFrontsWatch.tell?.({ turn: g.turn, nat, pressed: [...pressed], fights: g.reports.length - fights, struck: g.reports.slice(fights).map((b) => b.regionName), walked });
    }
  }
  if (!n.alive) return;
  if (posture === 'redeploy') redeploy(g, nat, ph!, enemies);
  else if (follow) {
    // (A main effort's closing up and shoring up leave no city or port empty next to the enemy, as its attacks leave none: `cityBound`.)
    inEffort(g, () => advance(g, nat, enemies, 0, null, halt));
    mass(g, nat, ph);
    // With the month's attacks made, whoever still has marching time shores up the thin places.
    inEffort(g, () => defend(g, nat, false));
    // Where the plan calls for it, troops who closed up to a great prize late in the month go straight in
    // once the line around it has been filled out, and the line is then put in order again.
    if (ph?.lastPush?.length) {
      const fights = g.reports.length;
      offensive(g, nat, ph.lastPush, enemies, ph.minOdds ?? 1.3, [], true, false, halt, new Set(ph.lastPush));
      if (n.alive && g.reports.length > fights) inEffort(g, () => defend(g, nat, false));
    }
  }
}

/** The corps of this nation at a place that a plan could keep there: the foot first, then the fast troops. */
function standing(g: Game, nat: string, r: Region): Corps[] {
  const fast = (c: Corps): number => (KIND[c.kind].mobile ? 1 : 0);
  return r.units.filter((u) => u.nat === nat && u.kind !== 'fort').sort((a, b) => fast(a) - fast(b));
}

/**
 * The quay a staff fills for a second front it holds a reading or a plan for (the second front by the map, release 2,
 * secondfront.ts behind its switch; staff.ts `earlyDoor`), or null: with that rule off, for the player, and for a
 * staff whose door quay is another business. There the landing force is counted in corps that can take a beach
 * (game.ts `fights`): a machine-gun, mortar or anti-tank brigade, guns and engineers fill no place in it. In a war
 * where Germany held out, Britain's force at Cornwall was three machine-gun brigades for a year: the staff counted
 * three of three at the quay, no brigade may land alone, and no beach was ever in reach.
 */
function invasionQuay(g: Game, nat: string): Region | null {
  if (!earlyDoor(g, nat) || !isOpen(g) || doorQuay(g, nat)) return null;
  return seaBase(g, nat);
}
/**
 * A corps a landing force is counted in at such a quay: one that can take a beach, and has the men a staff asks
 * before it sails ('plan.fit', the share the crossing itself asks of a corps). The small garrisons of the record
 * come home from a lost colony at their own establishment, a battalion or two under a corps' name (a twentieth to a
 * quarter of one), and three of them standing on the quay were a force of three for a year.
 */
const invader = (u: Corps): boolean => fights(u) && u.str >= SECONDFRONT.plan.fit;

/**
 * Marks the force the plan keeps at each of its staging places, before the month's operations begin: those corps
 * stand where they are. Tanks are only kept while fewer than two corps of infantry are there to hold the place.
 */
function hold(g: Game, nat: string, ph: PlanPhase | null): void {
  if (!ph?.staging || ph.posture === 'redeploy') return;
  const inv = invasionQuay(g, nat)?.name;
  const relief = !!inv && watchRelief(g, nat);
  for (const [name, count] of Object.entries(ph.staging)) {
    const r = g.byName[name];
    if (!r || !allied(g, nat, r.ctrl)) continue;
    const eased = relief && name !== inv && !!ph.watch?.includes(name);
    watchFirst(r, nat, standing(g, nat, r).filter((u) => watchman(ph, name, u, eased) && !commandAtHome(g, nat, r, u) && (name !== inv || invader(u))), eased).slice(0, count).forEach((u, k) => { if (!KIND[u.kind].mobile || k < 2) massed.add(u.id); });
  }
  callToQuay(g, nat, ph);
}

/**
 * The army abroad is called to its quay (the second front by the map, release 2, secondfront.ts behind its switch,
 * 'plan.reach'): with the plan's standing orders, before the month's other marches, the nearest fighting foot of
 * the plan in hand that the quay's force still wants set out for it, from as many marches as 'reach', and are kept
 * for it from the day they set out. A corps with the enemy on the ground beside it stays where it stands alone or
 * farther than three marches off, and no corps is taken from another staging place. The same corps are called
 * again each month until they stand there, the nearest first.
 * (Before, a quay was filled like any staging place, by `mass` after the month's fighting: from three marches, only
 * from places with two corps, and a corps was the quay's only once it stood there. Britain's desert army stood four
 * and five marches from Tobruk once Libya was cleared; a corps that set out stood alone on the road next month and
 * was no longer sent for, and the theatre's own marches took it back to the line. One corps reached the quay in a
 * year.) Does nothing with that rule off, with no quay named, and for a plan that does not stage there.
 */
function callToQuay(g: Game, nat: string, ph: PlanPhase): void {
  // (Conquerors keep sailing, release 2, the second switch of farquay.ts: a harbour taken on the home landmass
  // calls its force this way too, from 'sail.marches'. Never with that switch off.)
  const sails = g.flags[`st:quayTaken:${nat}`] === 1 && sailsNow(g, nat);
  if (!secondFrontOn(g) && !sails) return;
  const q = g.regions[(g.flags[`st:quay:${nat}:o`] ?? 0) - 1];
  const count = q ? ph.staging?.[q.name] ?? 0 : 0;
  if (!q || !count || !allied(g, nat, q.ctrl)) return;
  // (Counted and called as a crossing counts its force, `crossSea`: fighting corps with their men. Guns that stood
  // at the quay filled the force of three, and the crossing read two.)
  const fit = (u: Corps): boolean => fights(u) && u.str >= SECONDFRONT.plan.fit;
  let have = q.units.filter((u) => u.nat === nat && !u.dead && massed.has(u.id) && fit(u)).length;
  if (have >= count) return;
  // (A quay beside a theatre's ground, `quayInTheatre`: the road to it is the called corps' to march, and theirs only.)
  const theatre = scope;
  if (theatre && !theatre.has(q.id)) scope = new Set([...theatre, ...quayRoad(g, nat, q)]);
  try {
    const d = hops(g, q.id, (x) => allied(g, nat, ctl(g, x)) && within(x));
    const reach = Math.max(3, secondFrontOn(g) ? SECONDFRONT.plan.reach ?? 3 : 3, sails ? FARQUAY.sail.marches : 0);
    const lone = (c: Corps): boolean => g.regions[c.reg].units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort').length < 2;
    const faced = (c: Corps): boolean => g.regions[c.reg].nb.some((j) => hostileUnits(g, g.regions[j], nat).length > 0);
    const pool = g.corps
      .filter((c) => c.nat === nat && !c.dead && !c.hold && c.kind !== 'fort' && c.kind !== 'eng' && !KIND[c.kind].mobile && fit(c) && c.ap > 0 && !massed.has(c.id) && !lentOut(g, c)
        // (Help for threatened colonies, colonyhelp.ts behind its switch: nor a corps that rule shipped to a front that still needs it.)
        && !colonyKept?.has(c.id)
        && c.reg !== q.id && d[c.reg] > 0 && d[c.reg] <= reach && !(faced(c) && (lone(c) || d[c.reg] > 3)) && !(g.regions[c.reg].name in ph.staging!))
      .sort((a, b) => d[a.reg] - d[b.reg] || a.id - b.id);
    for (const c of pool) {
      if (have >= count) break;
      walkToward(g, c, q);
      massed.add(c.id);
      have++;
    }
    // (Conquerors bring up their armies, release 2, the third switch of farquay.ts: a harbour the trains named
    // (staff.ts abroad, 'st:quayRail:') sends for the nearest free foot they can carry the whole way, from beyond the marches.
    // Nobody leaves a place empty for it, and nobody with an enemy beside him goes. Never with that switch off.)
    if (have < count && sails && g.flags[`st:quayRail:${nat}`] === 1 && farRailFor(g, nat)) {
      const far = g.corps
        .filter((c) => c.nat === nat && !c.dead && !c.hold && c.kind !== 'fort' && c.kind !== 'eng' && !KIND[c.kind].mobile && fit(c) && c.ap >= 4 && c.town === undefined && !massed.has(c.id) && !lentOut(g, c)
          && !colonyKept?.has(c.id) && c.reg !== q.id && (d[c.reg] < 0 || d[c.reg] > reach) && !(g.regions[c.reg].name in ph.staging!))
        .sort((a, b) => (d[a.reg] < 0 ? 1e9 : d[a.reg]) - (d[b.reg] < 0 ? 1e9 : d[b.reg]) || a.id - b.id);
      // Whether a train runs from a place to the quay is the same for every foot corps there: asked once a piece of track.
      const line = new Map<number, boolean>();
      const runs = (c: Corps): boolean => {
        let v = line.get(c.reg);
        if (v === undefined) { const out = railReach(g, c); v = out.has(q.id); line.set(c.reg, v); for (const id of out) if (!line.has(id)) line.set(id, v); }
        return v;
      };
      const stays = (c: Corps): boolean => g.regions[c.reg].units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort' && u.kind !== 'eng' && !u.hold && u.town === undefined).length <= FARQUAY.rail.stay;
      for (const c of far) {
        if (have >= count || !hasRoom(g, q, c)) break;
        if (stays(c) || faced(c) || !runs(c) || !railCorps(g, c, q)) continue;
        massed.add(c.id);
        have++;
      }
    }
  } finally {
    scope = theatre;
  }
}

/**
 * The ward's guard (ruling 233, riders b612 and b627): the field corps a staff keeps for the capital of an ally whose
 * leaving is in play. A guard is named once (flags, 'ward:') and kept until the ward ends. Each month the trains take
 * it to that ally's home ground, as near the capital as they run; with no line open onto that ground it marches when
 * the ground is within two marches, and otherwise rides as near the capital as the trains run and marches on from the
 * end of the line. Where the capital is full of the ally's own corps it stands on the nearest ground that has room.
 * Named first is whoever of the field army already stands on that ally's home ground; then the infantry that can
 * stand on it soonest: one the trains set down on it this month or one within two marches of it, and after those
 * whoever the trains bring nearest the capital. Nobody is taken who stands alone, and of two as near the one standing
 * three or more to a place goes, so that no stretch of a front is left thin for it.
 * `held` is the month's list of corps the plan already keeps: nobody on it is taken, and the guard goes onto it.
 * (As a watched harbour's the guard was sent afresh each month, and only where a train could carry it the whole way
 * into a town with room. With Rome's five places taken by Italy's own guard, or no line open into Italy that month,
 * no German corps stood on Italian ground at the signing in 34 wars of the 86 where the ward was set.)
 */
export function keepWards(g: Game, nat: string, ph: PlanPhase | null, held: Set<number> = massed): void {
  for (const [name, count] of Object.entries(ph?.ward ?? {})) {
    const cap = g.byName[name];
    if (!cap || !allied(g, nat, cap.ctrl)) continue;
    const d = hops(g, cap.id, (r) => allied(g, nat, ctl(g, r)));
    const own = (r: Region): number => r.units.filter((u) => u.nat === nat && u.kind !== 'fort').length;
    const home = (r: Region): boolean => r.owner === cap.owner && !r.overseas;
    /** The ally's home ground is within two marches of here, over ground this side holds. */
    const near = (r: Region): boolean => r.nb.some((j) => d[j] >= 0 && (home(g.regions[j]) || g.regions[j].nb.some((k) => d[k] >= 0 && home(g.regions[k]))));
    /** Where the trains would set a corps down this month: on the ally's home ground before anywhere else, and the nearest the capital. */
    const ride = (c: Corps): Region | null => {
      let best: Region | null = null;
      if (c.ap >= 4) for (const id of railReach(g, c)) {
        const r = g.regions[id];
        if (d[id] < 0 || !hasRoom(g, r, c)) continue;
        if (!best || (home(r) !== home(best) ? home(r) : d[id] < d[best.id])) best = r;
      }
      return best;
    };
    const named = new Set<number>();
    const free = (c: Corps): boolean =>
      c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && c.divs >= 2 && !c.town && !c.hold && !c.dyle && c.joint === undefined && c.leave === undefined &&
      d[c.reg] >= 0 && !held.has(c.id) && !named.has(c.id) && !tied.has(c.id);
    for (let k = 0; k < count; k++) {
      const key = `ward:${nat}:${name}:${k}`;
      let c = g.corps.find((u) => u.id === g.flags[key] && u.nat === nat && !u.dead && d[u.reg] >= 0 && !named.has(u.id));
      if (!c) {
        c = g.corps.filter((u) => free(u) && home(g.regions[u.reg])).sort((a, b) => d[a.reg] - d[b.reg] || a.id - b.id)[0];
        if (!c) {
          // How soon each could stand on the ally's ground: this month (0) or later (1), and how near the capital its month ends.
          const rank = g.corps.filter((u) => free(u) && u.kind === 'inf' && own(g.regions[u.reg]) >= 2).map((u) => {
            const here = g.regions[u.reg], to = ride(u);
            const soon = (to && home(to)) || near(here);
            return { u, late: soon ? 0 : 1, end: to && (home(to) || !soon) ? Math.min(d[to.id], d[u.reg]) : d[u.reg], thin: own(here) >= 3 ? 0 : 1 };
          });
          c = rank.sort((a, b) => a.late - b.late || a.end - b.end || a.thin - b.thin || d[a.u.reg] - d[b.u.reg] || a.u.id - b.u.id)[0]?.u;
        }
        if (!c) continue;
        g.flags[key] = c.id;
      }
      named.add(c.id);
      held.add(c.id);
      if (c.reg === cap.id) continue;
      const here = g.regions[c.reg], to = ride(c);
      const train = !!to && (home(here) ? home(to) && d[to.id] < d[here.id] : home(to) || (!near(here) && d[to.id] < d[here.id]));
      if (train && railMove(g, c, to!)) continue;
      if (c.ap > 0) walkToward(g, c, cap);
    }
  }
}

/** True where an enemy's ground touches the land a harbour stands on, as far as the staff's own and its allies' ground runs from it. */
function frontOnLand(g: Game, nat: string, quay: Region): boolean {
  const d = hops(g, quay.id, (x) => allied(g, nat, ctl(g, x)));
  for (const r of g.regions) if (d[r.id] >= 0 && r.nb.some((j) => atWar(g, nat, ctl(g, g.regions[j])))) return true;
  return false;
}

/** A home command that holds in place, on a quay a floor binds (ruling 229, 1b): it never sails, so it fills no place in a force that would. */
const commandAtHome = (g: Game, nat: string, r: Region, u: Corps): boolean => u.hold && leavesHome(g, nat, r);

/**
 * Whether a corps counts toward the force kept at a staging place: on the coast watch, only a corps of the field army
 * of two divisions or more, and not the town's standing garrison. Under a relief (`watchRelief`) a machine-gun, mortar
 * or anti-tank brigade with its men stands the watch too.
 */
const watchman = (ph: PlanPhase, name: string, u: Corps, relief = false): boolean => !ph.watch?.includes(name) || (!u.hold && u.kind !== 'eng' && (u.divs >= 2 || (relief && isTeam(u) && u.str >= SECONDFRONT.plan.fit)));
/**
 * The watch relieved (the second front by the map, release 2, secondfront.ts behind its switch): true for a staff
 * that is filling an invasion quay (`invasionQuay`) while the home commands that hold in place, which never sail,
 * are by themselves as many fit fighting corps as the guard its staff reckons it needs at home (staff.ts
 * `homeGuard`: what covers the troops an enemy could really put ashore). A brigade then stands a watched harbour's
 * turn where one is there, before a corps does, and the corps is free for the quay. In a test war Britain's whole
 * free army at home was three corps of three divisions, each alone on the watch of its own harbour, with eleven
 * machine-gun brigades beside them: three corps never met at the quay in thirty months of a plan. False with the
 * rule off, for a staff with no guard reckoned (no floor at home), and whenever the enemy gathers more than the
 * commands cover.
 */
export function watchRelief(g: Game, nat: string): boolean {
  const guard = g.flags[`st:guard:${nat}`];
  if (guard === undefined || !invasionQuay(g, nat)) return false;
  let stay = 0;
  for (const c of g.corps) if (c.nat === nat && !c.dead && c.hold && invader(c) && homeland(g.regions[c.reg], nat)) stay++;
  return stay >= guard;
}
/** True for a harbour where a home command of two divisions or more holds in place: under a relief it stands the harbour's watch. */
const commandHolds = (r: Region, nat: string): boolean => r.units.some((u) => u.nat === nat && !u.dead && u.hold && u.divs >= 2 && u.kind !== 'eng' && u.kind !== 'fort');
/**
 * The watchmen a watched harbour keeps of those standing there. Under a relief (`watchRelief`): its brigades where
 * it has any, and nobody a landing force is counted in; with no brigade there, nobody where a home command holds
 * the place (London's watch kept a corps of three divisions beside the garrison of London, and the town was too
 * full of battalions come home from lost colonies for a brigade to be sent in); else the corps, until a brigade comes.
 */
export const watchFirst = (r: Region, nat: string, us: Corps[], relief: boolean): Corps[] => {
  if (!relief) return us;
  const teams = us.filter((u) => !invader(u));
  return teams.length ? teams : commandHolds(r, nat) ? [] : us;
};

/**
 * Brings each staging place up to the force the plan wants there: while there are too few, the nearest corps of
 * infantry that can be spared marches to join them. Nobody is taken from a place he holds alone. With `watchOnly`,
 * only the harbours on the coast watch.
 */
function mass(g: Game, nat: string, ph: PlanPhase | null, watchOnly = false): void {
  if (!ph?.staging || ph.posture === 'redeploy') return;
  const own = (r: Region): Corps[] => r.units.filter((u) => u.nat === nat && u.kind !== 'fort');
  // (The quay for an enemy on the staff's own side of the ocean: its force comes by rail, as the coast watch does. Version 81.)
  // (Anything goes with no script, ownwars.ts: a staff that picks its own wars fills the quay for a war across the sea
  // the same way. Its army at home stands a corps to a place there, nobody is marched away from a place he holds alone,
  // and so three corps never met at one harbour: Britain sat at war with Spain for two years and landed nobody.)
  // (The second front by the map, release 2, secondfront.ts behind its switch: so does a staff whose home army means to
  // cross against an enemy it holds a fresh reading on: staff.ts `earlyDoor`. False with that rule off.)
  // Its tanks come too, up to the two a landing force counts (below): the free corps of an army at home are few.
  const byEarly = !watchOnly && earlyDoor(g, nat);
  const relief = watchRelief(g, nat);
  const abroadQuay = !watchOnly && secondFrontOn(g) ? g.regions[(g.flags[`st:quay:${nat}:o`] ?? 0) - 1]?.name : undefined;
  // (A rival's demand, noscript.ts rivalMuster: so is the quay a great power gathers at in the months of its notice. Null with that rule's switch off.)
  const door = !watchOnly && isOpen(g) ? doorQuay(g, nat) ?? (choosesOwn(g, nat) || byEarly ? seaBase(g, nat) : null) ?? rivalMuster(g, nat) : null;
  // With no enemy ashore and none across a land frontier, the army at home has no front to thin: for that quay a
  // corps may leave its place empty behind it, unless the place is on the coast watch or is itself a staging place.
  const loose = !!door && (keepsDoor(g, nat) ? !enemyAtTheDoor(g, nat) : !frontOnLand(g, nat, door));
  // (Release 2, pledges.ts, behind its switch: corps promised to an ally come from places at home that no enemy is near too.)
  const pledge = (name: string): boolean => !watchOnly && !!ph.pledged?.includes(name);
  const safeAt = (r: Region): boolean => ![r, ...r.nb.map((j) => g.regions[j])].some((x) => atWar(g, nat, ctl(g, x)));
  let sworn = false;
  const spare = (c: Corps, least: number): boolean => {
    const at = g.regions[c.reg];
    return own(at).length >= least || ((loose || (sworn && at.id !== g.nations[nat].capital && safeAt(at))) && !ph.watch?.includes(at.name) && !(at.name in ph.staging!));
  };
  for (const [name, all] of Object.entries(ph.staging)) {
    if (watchOnly && !ph.watch?.includes(name)) continue;
    // The watch itself first, one harbour after another: a landing force that gathers at one of them waits its turn.
    const count = watchOnly ? Math.min(all, coastRules()?.each ?? 1) : all;
    const r = g.byName[name];
    if (!r || !allied(g, nat, r.ctrl)) continue;
    // (The invasion quay of a second front by the map, `invasionQuay`: its force is counted in corps that can take a beach.)
    const inv = byEarly && door?.name === name && !doorQuay(g, nat);
    // (The watch relieved, `watchRelief`: on a watched harbour that is not the invasion quay, a brigade before a corps,
    // and a corps of the landing force that still stands the watch there does not fill it: a brigade is sent for.)
    const eased = relief && !inv && !!ph.watch?.includes(name);
    let have = own(r).filter((u) => massed.has(u.id) && (!inv || invader(u)) && (!eased || !invader(u))).length;
    if (have >= count || (eased && commandHolds(r, nat))) continue;
    for (const u of watchFirst(r, nat, standing(g, nat, r).filter((x) => watchman(ph, name, x, eased)), eased)) if (have < count && !massed.has(u.id) && !commandAtHome(g, nat, r, u) && (!inv || invader(u)) && (!KIND[u.kind].mobile || have < 2)) { massed.add(u.id); have++; }
    // (And while the force is short of places there, the brigades, guns and unfilled corps that stand on the quay make
    // way for it: each marches to the ground of its own beside the quay that has the most room, no staging place of the plan.)
    if (inv && have < count) {
      const places = (): number => STACK - placed(g, r, nat).filter((u) => u.kind !== 'eng').length;
      for (const u of own(r).filter((x) => !invader(x) && !x.hold && x.kind !== 'eng' && x.ap > 0 && !massed.has(x.id)).sort((a, b) => a.id - b.id)) {
        if (places() >= count - have) break;
        const to = r.nb.map((j) => g.regions[j]).filter((x) => x.ctrl === nat && !(x.name in ph.staging!) && hasRoom(g, x, u)).sort((a, b) => placed(g, a, nat).length - placed(g, b, nat).length || a.id - b.id)[0];
        if (to) moveCorps(g, u, to);
      }
    }
    // (Release 2, coastheld.ts `lend`: the corps of a harbour at home that the watch has stood down for a harbour it
    // has taken goes there itself by rail, before any corps is taken from elsewhere.)
    if (have < count && ph.lent?.length && ph.watch?.includes(name) && r.owner !== nat) {
      const man = g.corps
        .filter((c) => c.nat === nat && !c.dead && !c.hold && c.kind === 'inf' && c.divs >= 2 && c.ap >= 4 && !massed.has(c.id) && !lentOut(g, c) && ph.lent!.includes(g.regions[c.reg].name))
        .sort((x, y) => x.id - y.id)
        .find((c) => fits(g, r, nat, [c], { rows: placed(g, r, nat).length }) && railCorps(g, c, r));
      if (man) { massed.add(man.id); have++; }
    }
    const d = hops(g, r.id, (x) => allied(g, nat, ctl(g, x)));
    sworn = pledge(name);
    const first = door?.name === name || sworn;
    // (Room at the invasion quay is counted as the game counts it for a march, engineers apart: London, with a home
    // command, two engineer corps, a brigade and one corps of the force, read as full here and has two places.)
    const noRoom = (c: Corps): boolean => !(inv ? hasRoom(g, r, c) : fits(g, r, nat, [c], { rows: placed(g, r, nat).length }));
    // (The quay of an army abroad with the second front by the map: its force is called with the standing orders, `callToQuay`.)
    // (A place that is also promised to an ally, pledges.ts, is filled for the promise all the same.)
    if (name === abroadQuay && !sworn) continue;
    const pool = g.corps
      // (The watch relieved, `watchRelief`: no harbour of the watch sends for a corps the quay is waiting for. A brigade may come.)
      .filter((c) => c.nat === nat && !c.hold && c.kind !== 'fort' && (!KIND[c.kind].mobile || (byEarly && first)) && (!inv || invader(c)) && (!eased || (!invader(c) && watchman(ph, name, c, true))) && c.ap > 0 && !massed.has(c.id) && !lentOut(g, c) && c.reg !== r.id && d[c.reg] > 0 && d[c.reg] <= 3 && (own(g.regions[c.reg]).length >= 2 || (first && spare(c, 2))))
      .sort((a, b) => d[a.reg] - d[b.reg] || atkPower(g, b) - atkPower(g, a));
    for (const c of pool) {
      if (have >= count) break;
      if (noRoom(c)) { if (islandOf(g, r)) continue; break; }
      if (own(g.regions[c.reg]).length < 2 && !(first && spare(c, 2))) continue;
      if (KIND[c.kind].mobile && have >= 2) continue;
      // (The invasion quay: by rail from near by too. A march goes round every place that reads as full, and the one
      // road into Cornwall runs through the West Country, where five brigades stood the watch: three corps two and
      // three marches off stood still for nine months of a test war. On foot where no train carries it.)
      if (inv && c.ap >= 4 && railCorps(g, c, r)) { massed.add(c.id); have++; continue; }
      walkToward(g, c, r);
      if (c.reg === r.id) { massed.add(c.id); have++; }
    }
    // A harbour on the coast watch with nobody near enough to march there is sent a corps by rail: the nearest
    // that stands three or more to a place (so that no stretch of a front is left thin for it) and that the trains
    // can carry the whole way. Where none can, the nearest goes as far as the line runs and marches on next month.
    if (first) {
      // The quay for the first business (Version 81) is filled by rail in the one month where the trains can do it:
      // the nearest infantry that can be spared, as many as the force still wants. Whoever the trains cannot carry
      // the whole way goes as far as the line runs and marches on.
      const far = g.corps
        .filter((c) => c.nat === nat && !c.dead && !c.hold && (c.kind === 'inf' || (byEarly && KIND[c.kind].mobile)) && (!inv || invader(c)) && c.ap >= 4 && !massed.has(c.id) && !lentOut(g, c) && d[c.reg] > 3 && spare(c, 2))
        .sort((a, b) => d[a.reg] - d[b.reg] || a.id - b.id);
      for (const c of far) {
        if (have >= count) break;
        if (noRoom(c)) { if (islandOf(g, r)) continue; break; }
        if (!spare(c, 2)) continue;
        if (KIND[c.kind].mobile && have >= 2) continue;
        if (railCorps(g, c, r)) { massed.add(c.id); have++; }
        else if (railToward(g, c, r)) have++;
      }
    } else if (have < count && !pool.length && !eased && ph.watch?.includes(name) && roomForDivision(g, r, nat, placed(g, r, nat).length)) {
      const far = g.corps
        .filter((c) => c.nat === nat && !c.dead && !c.hold && c.kind === 'inf' && c.ap >= 4 && !massed.has(c.id) && !lentOut(g, c) && d[c.reg] > 3 && own(g.regions[c.reg]).length >= 3)
        .sort((a, b) => d[a.reg] - d[b.reg] || a.id - b.id);
      const got = far.slice(0, 12).find((c) => railCorps(g, c, r));
      if (got) { massed.add(got.id); have++; }
      else if (far[0]) railToward(g, far[0], r);
    }
  }
}

/**
 * Gives up the ground the plan has written off: every corps standing on it marches toward home by the shortest
 * road over friendly country, as far as the month allows. Those nearest home go first and leave room behind them.
 */
function fallBack(g: Game, nat: string, cap = g.nations[nat].capital): void {
  if (!given.size || cap < 0 || !allied(g, nat, ctl(g, g.regions[cap]))) return;
  const home = hops(g, cap, (r) => allied(g, nat, ctl(g, r)) && within(r));
  const leaving = g.corps
    .filter((c) => c.nat === nat && c.kind !== 'fort' && !c.hold && given.has(c.reg) && home[c.reg] > 0)
    .sort((a, b) => home[a.reg] - home[b.reg]);
  // Where the one road home has no room for a division of the nation's own troops, one of them goes a stage further to make room.
  const makeRoom = (r: Region, depth = 0): boolean => {
    if (roomForDivision(g, r, nat, placed(g, r, nat).length)) return true;
    if (depth > 3) return false;
    const movers = r.units.filter((u) => u.nat === nat && !u.hold && u.kind !== 'fort' && u.ap > 0);
    const nexts = r.nb.map((j) => g.regions[j]).filter((x) => allied(g, nat, ctl(g, x)) && home[x.id] >= 0 && home[x.id] < home[r.id]).sort((a, b) => friendlyUnits(g, a, nat).length - friendlyUnits(g, b, nat).length);
    for (const x of nexts) {
      if (!movers.length || !makeRoom(x, depth + 1)) continue;
      for (const u of movers) if (u.ap >= Math.min(moveCost(g, u, x), 4) && moveCorps(g, u, x)) return true;
    }
    return false;
  };
  leaving.forEach((c, i) => {
    // An army overseas has one road home and little room on it: whoever gets off the ground being given up first
    // goes a stage further if those still coming behind would not all fit where he stands.
    for (let step = 0; step < 6 && c.ap > 0; step++) {
      if (!given.has(c.reg) && (!scope || fits(g, g.regions[c.reg], nat, leaving.slice(i + 1), { rows: placed(g, g.regions[c.reg], nat).length }))) break;
      let to: Region | null = null;
      for (const j of g.regions[c.reg].nb) {
        const r = g.regions[j];
        if (!allied(g, nat, ctl(g, r)) || home[j] < 0 || home[j] >= home[c.reg] || !fits(g, r, nat, [c], { rows: placed(g, r, nat).length }) || blocked(g, c, r)) continue;
        // Out of the ground being given up if there is a way, and by the emptier road.
        const worse = (x: Region): number => (given.has(x.id) ? 10 : 0) + friendlyUnits(g, x, nat).length;
        if (!to || worse(r) < worse(to)) to = r;
      }
      if (!to) to = g.regions[c.reg].nb.map((j) => g.regions[j]).find((r) => allied(g, nat, ctl(g, r)) && home[r.id] >= 0 && home[r.id] < home[c.reg] && makeRoom(r)) ?? null;
      if (!to || c.ap < Math.min(moveCost(g, c, to), 4) || !moveCorps(g, c, to)) break;
    }
  });
}

/**
 * A force that has been ringed tries to get back to its own lines (the grand campaign, the staffs named in
 * rivals.json under `ring`). A place with the staff's field corps in it and no road home over friendly ground is
 * cut off. Where ground that still joins the country lies within a few marches the corps make for it by the
 * shortest way. Through a province the enemy holds but has left empty one corps marches, taking it, and the road
 * is open again; where he stands on the way, the ringed corps next to him attack together with any of the army
 * outside that stand next to him, if the odds are good enough, and go through if they win. Corps deeper in the ring close up behind. Whoever the plan keeps at a place
 * stays, and so does a force with no way it can take.
 */
function breakOut(g: Game, nat: string): void {
  const R = RIVALS.ring;
  const n = g.nations[nat];
  if (!R || scope || !rivalRules(g) || nat === g.human || !R.staffs.includes(nat) || n.capital < 0) return;
  const friendly = (x: Region): boolean => allied(g, nat, ctl(g, x));
  const field = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && !c.hold && !c.dyle && c.joint === undefined && !massed.has(c.id) && c.ap > 0;
  const tried = new Set<number>();
  for (let round = 0; round < 2 * R.reach && n.alive; round++) {
    if (!friendly(g.regions[n.capital])) return;
    ensureSupply(g);
    const home = hops(g, n.capital, friendly);
    const cut = g.regions.filter((r) => home[r.id] < 0 && friendly(r) && !aside(g, r, nat) && r.units.some(field));
    if (!cut.length) return;
    // How many marches each place lies from the country, over ground that is friendly or an enemy's.
    const far = new Int16Array(g.regions.length).fill(-1);
    const q: number[] = [];
    for (const r of g.regions) if (home[r.id] >= 0) { far[r.id] = 0; q.push(r.id); }
    for (let i = 0; i < q.length; i++) {
      if (far[q[i]] >= R.reach) continue;
      for (const j of g.regions[q[i]].nb) {
        const x = g.regions[j];
        if (far[j] >= 0 || !(friendly(x) || atWar(g, nat, ctl(g, x)))) continue;
        far[j] = far[q[i]] + 1; q.push(j);
      }
    }
    let did = false;
    for (const r of cut.sort((a, b) => far[a.id] - far[b.id] || a.id - b.id)) {
      if (far[r.id] < 0) continue;
      const nexts = r.nb.map((j) => g.regions[j]).filter((x) => far[x.id] >= 0 && far[x.id] < far[r.id]);
      const corps = r.units.filter(field).sort((a, b) => b.ap - a.ap || a.id - b.id);
      // A way with nobody on it: friendly ground nearer the country, or a province the enemy has left empty.
      const open = nexts.filter((x) => !hostileUnits(g, x, nat).length).sort((a, b) => (friendly(a) ? 0 : 1) - (friendly(b) ? 0 : 1) || a.id - b.id);
      let moved = false;
      for (const x of open) {
        // One corps through an empty province opens the road, and the rest wait to see it held. Over ground still
        // friendly the whole force closes up toward the country.
        const ours = friendly(x);
        for (const c of corps) {
          if (blocked(g, c, x) || !hasRoom(g, x, c) || c.ap < Math.min(moveCost(g, c, x), 4)) continue;
          if (moveCorps(g, c, x)) { moved = true; if (!ours) break; }
        }
        if (moved) break;
      }
      if (moved) { did = true; break; }
      // The enemy stands on every way: the weakest place on the road home is attacked by everyone next to it,
      // the ringed corps from inside and whoever of the army stands next to it outside.
      let best: { x: Region; pool: Corps[]; odds: number } | null = null;
      for (const x of nexts) {
        if (tried.has(x.id) || !hostileUnits(g, x, nat).length || lineShut(g, nat, x)) continue;
        const near = x.nb.map((j) => g.regions[j]).filter((y) => friendly(y) && !aside(g, y, nat)).flatMap((y) => y.units.filter(field)).filter((c) => !blocked(g, c, x) && c.org >= 0.35 && (home[c.reg] < 0 || !spared(g, c))); // (a worn corps outside the ring, one its staff rests, is not thrown in)
        const pool = limitAttackers(g, near, x);
        if (!pool.length) continue;
        const odds = assessAs(g, nat, pool, x).odds;
        if (odds >= R.odds && (!best || odds > best.odds)) best = { x, pool, odds };
      }
      if (best) { tried.add(best.x.id); resolveBattle(g, best.pool, best.x); did = true; break; }
    }
    if (!did) return;
  }
}

/**
 * A staff that will not be ringed (the grand campaign, the staffs named in rivals.json under `ring`). Before the
 * month's operations it looks at each place of its own that faces the enemy. The ways out of a place are the
 * friendly places next door that lie no further from the capital. Where few are left and none of them is safe (no
 * enemy next to it, or held well enough against what stands there), the ring is closing: the place is given up, and
 * so is any place whose only ways out run through ground being given up. A garrison comes out of the town and the
 * field corps march out by the way with room nearest home, a stage further where they come to more ground being
 * given up. The capital is never given up, a force the plan keeps massed stays, and where no way out is left the
 * corps stand and fight where they are.
 */
function stepBack(g: Game, nat: string): void {
  const R = RIVALS.ring;
  const n = g.nations[nat];
  if (!R || scope || !rivalRules(g) || nat === g.human || !R.staffs.includes(nat) || n.capital < 0 || !allied(g, nat, ctl(g, g.regions[n.capital]))) return;
  ensureSupply(g);
  const friendly = (x: Region): boolean => allied(g, nat, ctl(g, x));
  const home = hops(g, n.capital, friendly);
  // (The enemy under your fog, release 2: null, and the true map, with the switch off.)
  const eye = eyeOf(g, nat);
  const press = (r: Region): number => {
    let t = 0;
    for (const j of r.nb) {
      const e = g.regions[j];
      if (!atWar(g, nat, ctl(g, e))) continue;
      const foes = seenAtk(g, nat, e, eye, (u) => u.kind !== 'fort');
      for (const p of foes.slice(0, frontage(r))) t += p;
    }
    return t;
  };
  const stand = (r: Region): number => friendlyUnits(g, r, nat).reduce((sum, u) => sum + defPower(g, u, r), 0);
  const ways = (r: Region): Region[] => r.nb.map((j) => g.regions[j]).filter((x) => friendly(x) && !hostileUnits(g, x, nat).length && home[x.id] >= 0 && home[x.id] <= home[r.id]);
  const safe = (x: Region): boolean => { if (given.has(x.id)) return false; const t = press(x); return t === 0 || stand(x) >= R.safe * t; };
  // The staff's own ground, and an ally's where its corps stand in the field.
  const own = g.regions.filter((r) => friendly(r) && !aside(g, r, nat) && (ctl(g, r) === nat || r.owner === nat || r.units.some((u) => u.nat === nat && u.kind !== 'fort')) && r.id !== n.capital && home[r.id] > 0 && !entrusted.has(r.id));
  const found = new Set<number>();
  for (let pass = 0; pass < 4; pass++) {
    let more = false;
    for (const r of own) {
      if (given.has(r.id)) continue;
      const w = ways(r);
      if (!w.length || w.length > R.exits || w.some(safe)) continue;
      // A place with no enemy next to it goes only when every way out of it runs through ground being given up.
      if (press(r) === 0 && !w.every((x) => given.has(x.id))) continue;
      given.add(r.id); found.add(r.id); more = true;
    }
    if (!more) break;
  }
  if (!found.size) return;
  for (const id of found) {
    sacks.add(id);
    for (const c of [...garrisonOf(g.regions[id])]) if (c.nat === nat) takeField(g, c);
  }
  // Those nearest home go first and leave room behind them.
  const leaving = g.corps
    .filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && !c.hold && !c.dyle && c.joint === undefined && !massed.has(c.id) && found.has(c.reg))
    .sort((a, b) => home[a.reg] - home[b.reg] || a.id - b.id);
  for (const c of leaving) {
    for (let step = 0; step < R.steps && c.ap > 0 && given.has(c.reg); step++) {
      let to: Region | null = null;
      const worse = (x: Region): number => (given.has(x.id) ? 1000 : 0) + 10 * home[x.id] + friendlyUnits(g, x, nat).length;
      for (const x of ways(g.regions[c.reg])) {
        if (!fits(g, x, nat, [c], { rows: placed(g, x, nat).length }) || blocked(g, c, x) || c.ap < Math.min(moveCost(g, c, x), 4)) continue;
        if (!to || worse(x) < worse(to)) to = x;
      }
      if (!to || !moveCorps(g, c, to)) break;
    }
  }
}

/**
 * A staff that rests its worn corps (the grand campaign, the staffs named in rivals.json under `relief`; a judgement
 * of the staff's, not a rule of the game). A corps under `worn` of its strength that stands in the line comes out
 * of it before the month's operations, where another corps stays to hold the place and a quiet place lies behind:
 * a friendly place with no enemy beside it, one march away or two, the one nearest home with room. A worn corps is
 * thrown into no attack that month whether it got out or not. Out of the line it rests, and the reserves leave it
 * alone, until the drafts have brought it back to `fit` or it has had `months` months of it; after that it is at
 * the staff's disposal again and is not rested a second time for as many months more.
 */
function relieve(g: Game, nat: string): void {
  const R = RIVALS.relief;
  const n = g.nations[nat];
  if (!R || !relieves(g, nat) || n.capital < 0 || !allied(g, nat, ctl(g, g.regions[n.capital]))) return;
  const friendly = (x: Region): boolean => allied(g, nat, ctl(g, x));
  const foeAt = (x: Region): boolean => hostileUnits(g, x, nat).length > 0;
  const inLine = (x: Region): boolean => x.nb.some((j) => foeAt(g.regions[j]));
  const home = hops(g, n.capital, friendly);
  const room = (x: Region, c: Corps, from: number): boolean => friendly(x) && home[x.id] >= 0 && !given.has(x.id) && !foeAt(x) && fits(g, x, nat, [c], { rows: placed(g, x, nat).length }) && !blocked(g, c, x, from);
  const quiet = (x: Region): boolean => !inLine(x);
  const field = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.town === undefined;
  const mine = (c: Corps): boolean => field(c) && !c.hold && !c.dyle && c.joint === undefined && c.leave === undefined && !massed.has(c.id) && !aside(g, g.regions[c.reg], nat);
  const key = (c: Corps): string => `rl:${c.id}`;
  // (A held row that answers on its own ground this month, `withAnswer`, rests as any worn corps does and attacks
  // nobody; its hold is the record's and is not the rest's to take off when the month is over. Nobody is tied where
  // `answersHere` reads nothing.)
  const keep = (c: Corps): void => { c.hold = true; if (!tied.has(c.id)) rested.push(c); };
  // The weakest first: where two worn corps stand together the stronger stays to hold the place.
  for (const c of g.corps.filter(mine).sort((a, b) => a.str - b.str || a.id - b.id)) {
    const since = g.flags[key(c)];
    if (since !== undefined && (c.str >= R.fit || g.turn - since >= 2 * R.months)) delete g.flags[key(c)];
    if (!wornOut(g, c)) continue; // fit to fight, or it has had its rest
    const here = g.regions[c.reg];
    if (inLine(here) && c.ap > 0 && here.units.some((u) => u !== c && field(u) && !rested.includes(u))) {
      // The quiet place nearest home, one march away or two.
      let way: Region[] | null = null;
      const better = (x: Region): boolean => !way || home[x.id] < home[way[way.length - 1].id] || (home[x.id] === home[way[way.length - 1].id] && friendlyUnits(g, x, nat).length < friendlyUnits(g, way[way.length - 1], nat).length);
      for (const j of here.nb) {
        const x = g.regions[j];
        const k1 = moveCost(g, c, x);
        if (!room(x, c, here.id) || c.ap < Math.min(k1, 4)) continue;
        if (quiet(x)) { if (!way || way.length > 1 || better(x)) way = [x]; continue; }
        if (way?.length === 1) continue;
        for (const jj of x.nb) {
          const y = g.regions[jj];
          if (y.id === here.id || !room(y, c, x.id) || !quiet(y) || c.ap - k1 < Math.min(moveCost(g, c, y, x.id), 4)) continue;
          if (better(y)) way = [x, y];
        }
      }
      if (way) for (const x of way) if (!moveCorps(g, c, x)) break;
    }
    // Out of the line its rest begins, or goes on. Wherever it stands it attacks nobody this month.
    if (!inLine(g.regions[c.reg]) && g.flags[key(c)] === undefined) g.flags[key(c)] = g.turn;
    keep(c);
  }
}

/** The corps a staff would rest this month, on their own as the judgement stands at the start of its month: their ids, and where each stands afterwards. */
export function reliefJudgement(g: Game, nat: string): { id: number; reg: number }[] {
  try { rested = []; relieve(g, nat); return rested.map((c) => ({ id: c.id, reg: c.reg })); } finally { for (const c of rested) c.hold = false; rested = []; }
}

/** The staff's two judgements against a ring, made on their own as they are at the start of its month: the places it gives up. */
export function ringJudgement(g: Game, nat: string): number[] {
  try { breakOut(g, nat); if (g.nations[nat].alive) stepBack(g, nat); return [...sacks]; } finally { given = new Set(); sacks = new Set(); }
}

/**
 * Before a great offensive the fast troops are taken out of the quiet parts of the line and brought together by
 * rail where it will open. Nobody leaves a place that would be held by fewer than two corps without him, and
 * a corps of infantry marches out to make room where the assembly area is full.
 */
function gather(g: Game, nat: string, ph: PlanPhase | null): void {
  if (!ph?.concentrate) return;
  const places = Object.keys(ph.concentrate).map((nm) => g.byName[nm]).filter((r) => r && allied(g, nat, r.ctrl));
  const at = new Set(places.map((r) => r.id));
  const fast = (r: Region): Corps[] => r.units.filter((u) => u.nat === nat && KIND[u.kind].mobile);
  const crowd = (r: Region): number => placed(g, r, nat).length;
  for (const r of places) {
    const want = ph.concentrate[r.name];
    for (let guard = 0; guard < want && fast(r).length < want; guard++) {
      if (!roomForDivision(g, r, nat, crowd(r))) {
        const foot = r.units.find((u) => u.nat === nat && !u.hold && u.kind !== 'fort' && !KIND[u.kind].mobile && u.ap > 0);
        const next = r.nb.map((j) => g.regions[j]).filter((x) => ctl(g, x) === nat && within(x) && !at.has(x.id) && !!foot && fits(g, x, nat, [foot], { rows: crowd(x) })).sort((a, b) => crowd(a) - crowd(b))[0];
        if (!foot || !next || !moveCorps(g, foot, next)) break;
      }
      const d = hops(g, r.id, (x) => allied(g, nat, ctl(g, x)));
      const spare = (c: Corps): boolean => {
        const here = g.regions[c.reg];
        return here.units.filter((u) => u.nat === nat && u.kind !== 'fort').length >= 3 || !here.nb.some((j) => hostileUnits(g, g.regions[j], nat).length > 0);
      };
      // The main army comes by rail from anywhere on its own fronts. An army overseas has no railway: its fast
      // troops march, from as far as a month's marching reaches, and only over its own theatre's ground.
      const c = g.corps
        .filter((x) => x.nat === nat && !x.hold && KIND[x.kind].mobile && !at.has(x.reg) && d[x.reg] > 0 && spare(x) && !lentOut(g, x)
          && (scope ? scope.has(x.reg) && x.ap >= d[x.reg] && d[x.reg] <= 4 : x.ap >= 4 && !aside(g, g.regions[x.reg], nat)))
        .sort((a, b) => (scope ? atkPower(g, b) - atkPower(g, a) : 0) || crowd(g.regions[b.reg]) - crowd(g.regions[a.reg]) || d[a.reg] - d[b.reg])[0];
      if (!c) break;
      if (scope) { walkToward(g, c, r); if (c.reg !== r.id) break; } else if (!railToward(g, c, r)) break;
    }
    fast(r).forEach((u) => massed.add(u.id));
  }
}

/** Enemies this nation is actively campaigning against: everyone named in its plan so far, plus any invader. */
function enemySet(g: Game, nat: string): Set<string> {
  const n = g.nations[nat];
  const s = new Set<string>();
  const named = isOpen(g) ? [phaseFor(g, nat)].filter((p): p is PlanPhase => !!p) : phases(nat).filter((p) => p.from <= g.turn);
  for (const p of named) for (const e of p.enemies ?? []) if (n.atWar.includes(e)) s.add(e);
  for (const r of g.regions) if (r.owner === nat && r.ctrl !== nat && n.atWar.includes(r.ctrl)) s.add(r.ctrl);
  return s;
}

function objectivesFor(g: Game, nat: string): string[] {
  if (isOpen(g)) return phaseFor(g, nat)?.objectives ?? [];
  const list = phases(nat).filter((p) => p.from <= g.turn).sort((a, b) => b.from - a.from);
  return list.flatMap((p) => p.objectives ?? []);
}

// ---- Across the sea --------------------------------------------------------------------

/**
 * What fights on a shore (rider b614 to ruling 234, (2): the odds count every defender): the corps in the field and,
 * where nobody stands in the field, the town itself, its garrison and its guard. An empty shore is one with nothing
 * that fights. The odds are reckoned against whichever the wave meets first.
 */
const shoreFought = (g: Game, nat: string, r: Region): boolean => hostileUnits(g, r, nat).length > 0 || townHeld(g, r);
// (The enemy under your fog, release 2: against corps in the field the odds are the ones this staff reads, `oddsAs`. A
// town's own garrison and guard are known for what they are, as its works are.)
const shoreOdds = (g: Game, nat: string, w: Corps[], r: Region): number =>
  hostileUnits(g, r, nat).length > 0 ? oddsAs(g, nat, assess(g, w, r, landingOpts(g, w, r)).odds, r) : assess(g, w, r, { town: true }).odds;
/**
 * The enemy's divisions within a march of a beach, as a staff reckons them: every corps there with the switch off;
 * under the fog what it has in sight (its reports, its estimate, its count) and, where it sees nothing, what it
 * reckons of his unseen army to stand there.
 */
function nearShore(g: Game, nat: string, r: Region, eye: StaffEye | null): number {
  let near = 0;
  if (!eye) {
    for (const j of [r.id, ...r.nb]) for (const u of hostileUnits(g, g.regions[j], nat)) if (u.kind !== 'fort') near += u.divs * u.str;
    return near;
  }
  for (const j of [r.id, ...r.nb]) {
    const x = g.regions[j];
    for (const s of reckonSeen(g, eye, x, (u) => atWar(g, u.nat, nat) && u.kind !== 'fort')) near += s.divs;
    if (eye.sight[j] === SIGHT.none && x.ctrl && atWar(g, x.ctrl, nat)) near += unseenAt(g, eye, x.ctrl, j);
  }
  return near;
}
/** True where a staff takes a beach to be defended: as it is where it reads the true map or has the beach in sight; a beach it cannot see it does not take to be empty. */
const shoreHeld = (eye: StaffEye | null, r: Region, truly: boolean): boolean => (eye && eye.sight[r.id] === SIGHT.none ? true : truly);

/**
 * A book row's later tries at a place go in at the staff's own odds (stations.ts, `made`; the design director's
 * ruling of 06:53Z, 21 November 2026): against a field, the least odds the staff asks of any attack (its temper,
 * staff.ts); on a shore where anything fights, the odds it asks of its own landings (open.json, 'descent.odds'), as
 * its hops reckon them. No number is new.
 */
bookReckoning.why = (g, nat, force, to, sea) => {
  if (sea) {
    const D = descentAsks();
    if (!D || !shoreFought(g, nat, to)) return null;
    const odds = shoreOdds(g, nat, force, to);
    return odds < D.odds ? `the staff's own odds for a landing, ${odds.toFixed(2)} of ${D.odds}` : null;
  }
  const ask = temper(g, nat).minOdds, odds = oddsAs(g, nat, assess(g, force, to).odds, to);
  return odds < ask ? `the staff's own odds, ${odds.toFixed(2)} of ${ask.toFixed(2)}` : null;
};

/**
 * After the strike's day a plan's landing reads what the staff's own hops read: one act, one reading (rider b644 (1)
 * to ruling 234; the design director's ruling of 18:53Z and her note of 20:31Z, 19 November 2026). The plan's test
 * (1.2 against the corps in the field, read on the quay, and no reading of the sea) is what the day itself must give
 * to carry the ground: over the all-in's 24 wars 109 of the plan's 238 follow-ons were thrown back (105 of the 144
 * that met a defender reading under 1.5), and none of the staff's own 94 hops. So, from the month after its plan
 * went, a plan's own landing or follow-on on the Pacific's ground sails only
 *   at the staff's own odds (open.json, 'descent.odds') on a shore where anything fights, as `hop` reckons them, and
 *   on a crossing no riskier than the staff's own figure ('descent.risk').
 * No number is new. The landings of the strike's own day stay on the plan's test, as the record's went in on the
 * first day. A shore that never reads it stays owed, and its front holds. To reach the ask a front may send the rows
 * it lists for a shore together (`landings`, `frontsMonth`). The staff's forecast of the sea behind the beach and its
 * test of strength are not asked: they are how a staff chooses a shore of its own, and the plan has named this one.
 * For the staffs whose plan names fronts (planfronts.ts: a computer's staff with the far side on, where no book dates
 * its rows); nothing is read anywhere else, and the book's landings keep the book's days.
 */
function hopsReading(g: Game, nat: string, to: Region): boolean {
  const N = frontsNow();
  // (Japan's war plans, roads.ts: the day of a second blow is a first day for the shores of the country it falls on.)
  return !!N && N.nat === nat && g.turn > N.plan.at && pacificGround(g, to) && !roadsBlowDay(g, nat, to.ctrl);
}
/** Why a plan's landing waits under the staff's own reading (`hopsReading`), or null where the force may sail. */
function plansAsk(g: Game, nat: string, w: Corps[], to: Region): string | null {
  const D = descentAsks();
  if (!D) return null;
  if (shoreFought(g, nat, to)) { const odds = shoreOdds(g, nat, w, to); if (odds < D.odds) return `the odds, ${odds.toFixed(2)}`; }
  const plan = planLanding(g, w, to);
  return !plan.why && plan.risk > D.risk ? `the crossing's risk, ${plan.risk.toFixed(2)}` : null;
}

/**
 * Sends the corps the plan names across the sea, each to the first place on its list it can get ashore.
 * The main plan sends them from a home port; a theatre's plan (within) from any port its side holds there.
 */
function landings(g: Game, nat: string, ph: PlanPhase, within?: Set<number>): void {
  // (A row that sailed in another row's wave has had its month: `plansAsk`.)
  const sailed = new Set<Corps>();
  for (const L of ph.landings ?? []) {
    const c = g.corps.find((x) => x.nat === nat && x.name === L.corps && !x.dead);
    if (!c || sailed.has(c)) continue;
    const from = g.regions[c.reg];
    // Only a corps still waiting in port: one already overseas has made its landing.
    // (The main plan may name harbours the nation holds without owning them: its quays, where the plan has any.)
    const waiting = from.port && !harbourShut(g, nat, from) && (within ? within.has(from.id) && allied(g, nat, from.ctrl) && !L.to.includes(from.name)
      : from.owner === nat || (!!ph.quays?.includes(from.name) && from.ctrl === nat && !L.to.includes(from.name)));
    if (!waiting) continue;
    // (On the Pacific's ground a corps the plan names comes out of its town to sail: the 38th Division, Canton's garrison, for Hong Kong.)
    if (c.town !== undefined) { if (!pacificGround(g, from)) continue; takeField(g, c); }
    // Others the plan sends in the same lift, if they are standing on the same quay. (No more than the floor at home
    // lets go: ruling 229, 1b.)
    const named = [c, ...(L.with ?? []).map((nm) => g.corps.find((x) => x.nat === nat && x.name === nm && !x.dead && x.reg === c.reg)).filter((x): x is Corps => !!x)];
    // (And the rows that go with a corps of the force, in its lift: its tank regiment sails with a division, where
    // it stands with it on the quay, and is the staff's own once ashore. Rider b604 to ruling 234, stations.ts.)
    let force = [...named, ...alongside(g, named)];
    if (leavesHome(g, nat, from)) force.splice(Math.min(force.length, mayLeave(g, nat)));
    if (!force.length) continue;
    // (To a friendly harbour such a row is shipped only behind its corps, and takes none of the shipping.)
    const ship = (x: Corps, to: Region): boolean => {
      const lead = goesWith(g, x);
      return lead && lead !== x && force.includes(lead) ? lead.reg === to.id && shipMove(g, x, to, true) : shipMove(g, x, to);
    };
    // (Release 2, cityshore.ts: where a shore of the plan is a city shut to landings from the sea, the shores beside it
    // follow the plan's own, the least held first. The plan's list alone with that switch off.)
    for (const name of planShores(g, nat, L.to)) {
      const to = g.byName[name];
      if (!to) continue;
      let ok = false;
      // (An island of the Pacific takes as many of the force as it has room for, the corps the plan names first; the
      // rest wait on the quay, and the whole force stands again for the plan's next shore. Rulings 173(b) and 179(s).)
      const whole = force, sw = atWar(g, nat, to.ctrl) ? shoreWave(g, to, nat, force) : { left: Infinity, wave: force };
      if (sw.left < 1) continue;
      force = sw.wave;
      if (allied(g, nat, to.ctrl)) ok = to.owner !== nat && force.map((x) => ship(x, to)).some(Boolean);
      else if (atWar(g, nat, to.ctrl)) {
        // A defended shore is only stormed at fair odds.
        // (After the strike's day, on the Pacific's ground, at what the staff's own hops read; and to reach it the
        // rows the plan lists for the shore on the same front sail together where they wait on one quay: `plansAsk`.)
        if (hopsReading(g, nat, to)) {
          let wave = force, why = plansAsk(g, nat, wave, to);
          const N = frontsNow()!, k = N.rows.get(c.id)?.k;
          if (why) for (const M of ph.landings ?? []) {
            if (M === L || !M.to.includes(to.name)) continue;
            const o = g.corps.find((x) => x.nat === nat && x.name === M.corps && !x.dead && x.reg === c.reg);
            if (!o || wave.includes(o) || o.town !== undefined || k === undefined || N.rows.get(o.id)?.k !== k || g.flags[sailedKey(o)] === g.turn) continue;
            const lot = [o, ...(M.with ?? []).map((nm) => g.corps.find((x) => x.nat === nat && x.name === nm && !x.dead && x.reg === c.reg)).filter((x): x is Corps => !!x && !wave.includes(x))];
            const more = [...wave, ...lot, ...alongside(g, lot).filter((x) => !wave.includes(x) && !lot.includes(x))];
            if ((leavesHome(g, nat, from) && mayLeave(g, nat) < more.length) || planLanding(g, more, to).why) continue;
            wave = more;
            why = plansAsk(g, nat, wave, to);
            if (!why) break;
          }
          if (why) { frontWatch.tell?.({ nat, what: 'wait', front: k === undefined ? '' : N.plan.fronts[k].id, force, to, from, why }); force = whole; continue; }
          if (wave !== force) for (const x of wave) if (!force.includes(x)) sailed.add(x);
          force = wave;
        } else if (hostileUnits(g, to, nat).length && assessAs(g, nat, force, to, landingOpts(g, force, to)).odds < (L.minOdds ?? 1.2)) { force = whole; continue; }
        const res = landCorps(g, force, to);
        ok = res.ok && !!res.taken;
        if (res.ok && !res.taken) break; // beaten off: the corps is back in port and has had its month
      }
      // Once ashore the corps stays overseas for as long as the plan's operation runs.
      // (Where the plan names fronts, the landing made is marked on the row: its follow-ons come after it. planfronts.ts.)
      if (ok) { for (const x of force) { x.hold = false; g.flags[`exp:${x.id}`] = ph.to; if (frontsNow()) g.flags[sailedKey(x)] = g.turn; } break; }
      if (sw.left < whole.length) force = whole;
    }
  }
}

/** The plan's own landings its fronts still owe: those of rows on a live front that have not sailed. Null with none. */
function owedLandings(g: Game, nat: string, N: FrontsNow): PlanPhase | null {
  const list = (N.plan.op.landings ?? []).filter((L) => {
    const c = g.corps.find((x) => x.nat === nat && x.name === L.corps && !x.dead);
    return !!c && N.rows.has(c.id) && g.flags[sailedKey(c)] === undefined;
  });
  if (!list.length) return null;
  const ph = { name: '', from: g.turn, to: g.turn + 6, posture: 'defend', landings: list } as PlanPhase;
  if (N.plan.op.quays) ph.quays = N.plan.op.quays;
  return ph;
}

/**
 * The shores a landing plan still owes a landing on this month, in the plan's order, for its air staff: the plan
 * holds the sky it lands under (air.ts, planSky; rider b631 (iv) to ruling 234, the design director's notes of
 * 12:41Z and 13:57Z, 19 November 2026).
 *   its own landings   every place still an enemy's on the list of a landing whose corps still waits in port, from
 *                      the month the plan goes;
 *   with fronts        the same of the landings its fronts still owe once the plan's two months are over, and the
 *                      first place still an enemy's of each follow-on that is due: from the month before its
 *                      date, its row's own landing made and the hop before it made. A move to a harbour is no landing.
 * For a computer's staff in the grand campaign with the far side on, where no book dates the plan's rows (stop 3 and
 * looser), as the plan's fronts are. None otherwise, and the air staff then reads nothing new.
 */
export function planSkies(g: Game, nat: string, ph: PlanPhase | null, N: FrontsNow | null): number[] {
  if (!isOpen(g) || !farOn(g) || nat === g.human || bookKept(g, nat)) return [];
  const out: number[] = [];
  const add = (r: Region | undefined): void => { if (r && atWar(g, nat, r.ctrl) && !out.includes(r.id)) out.push(r.id); };
  const corps = (nm: string): Corps | undefined => g.corps.find((x) => x.nat === nat && x.name === nm && !x.dead);
  const plans = ph?.landings ? ph : N ? owedLandings(g, nat, N) : null;
  for (const L of plans?.landings ?? []) {
    const c = corps(L.corps), from = c ? g.regions[c.reg] : undefined;
    // (A corps still waiting in port, as the landings themselves read it.)
    if (!from || !from.port || !(from.owner === nat || (!!plans!.quays?.includes(from.name) && from.ctrl === nat && !L.to.includes(from.name)))) continue;
    for (const nm of L.to) add(g.byName[nm]);
  }
  if (!N) return out;
  const P = N.plan;
  const mine = (r: Region | undefined): boolean => !!r && allied(g, nat, r.ctrl);
  for (let k = 0; k < P.fronts.length; k++) {
    if (!N.live[k]) continue;
    const T = P.fronts[k].then ?? [];
    for (let i = 0; i < T.length; i++) {
      const f = T[i];
      if (f.stage || g.flags[followKey(nat, k, i)] !== undefined || g.turn < P.at + f.month - 1) continue;
      const lead = corps(f.corps), row = lead ? N.rows.get(lead.id) : undefined;
      if (!lead || !row?.next || row.next.k !== k || row.next.i !== i) continue;
      // (Its own first landing still owed, or the hop before it still to make: not yet.)
      if ((P.op.landings ?? []).some((L) => L.corps === lead.name) && g.flags[sailedKey(lead)] === undefined) continue;
      if ((f.after ?? []).some((nm) => !hopMade(g, nat, nm))) continue;
      const places = f.to.map((nm) => g.byName[nm]).filter((r): r is Region => !!r);
      if (places.length && mine(places[0])) continue;
      add(places.find((r) => atWar(g, nat, r.ctrl)));
    }
  }
  return out;
}

/** For the measuring harness: told of what a plan's fronts do with their rows. Nothing in the game listens. */
export const frontWatch: { tell: ((e: { nat: string; what: 'walk' | 'stage' | 'land' | 'wait'; front: string; force: Corps[]; to: Region; from: Region; taken?: boolean; why?: string }) => void) | null } = { tell: null };

/**
 * The month of a plan's fronts (planfronts.ts; rider b633 to ruling 234, the director's notes of 11:17Z and 11:28Z).
 * The rows the plan has waiting are held where they stand; a row that joins its front by road walks there; and the
 * follow-ons are made by their months, in the table's order:
 *   when        from its month, counted from the month the plan went, and once every place it names in `after` has
 *               been its side's (the hop before: met once made, and a place lost again holds no row behind it;
 *               ruling 234, note 22:05Z of 20 November). Until then its row waits as the plan's.
 *   from where  where the row stands, if the shore is within a landing's reach of it. Otherwise the row is shipped,
 *               from the month before its date, to the harbour the record staged it at (`from`) or the nearest its
 *               side holds within reach of the shore, and lands a month later. A row that stands in no harbour walks
 *               to one first.
 *   how         by the landing rules as the plan's own landings are: the month's lift, the lane, the sky, and what
 *               the staff's own hops read (`plansAsk`, rider b644 (1): its odds where anything fights on the shore,
 *               and a crossing no riskier than its figure; off the Pacific's ground, the plan's odds, 1.2, on a
 *               defended shore). One landing a month for a row; a second where the table gives both the same month,
 *               sailing from where the first left it.
 *   together    to reach the ask a front sends the rows it lists for a shore together: those on the lead's quay
 *               sail in its wave, and a row listed for the shore later in the table that does not read it alone
 *               comes to the first row's quay. A shore that never reads it stays owed, and its front holds.
 * It returns the month's orders as the ships are to read them: with the landings the plan still has to make, so
 * that the fleet covers them and the staff's own hops leave their shores alone.
 */
function frontsMonth(g: Game, nat: string, N: FrontsNow, plans: PlanPhase | null, ph: PlanPhase | null): PlanPhase | null {
  const { plan } = N;
  let now = N;
  const range = NAVY.landing.range;
  const corps = (nm: string): Corps | null => g.corps.find((c) => c.nat === nat && c.name === nm && !c.dead) ?? null;
  const mine = (r: Region | undefined): r is Region => !!r && allied(g, nat, r.ctrl);
  const harbour = (r: Region): boolean => r.port && r.seas.length > 0 && allied(g, nat, r.ctrl) && !harbourShut(g, nat, r) && !hostileUnits(g, r, nat).length;
  const inReach = (p: Region, shore: Region): boolean => !!seaPath(g, nat, p, shore, { max: range, surprise: true });
  const room = (p: Region, cs: Corps[]): boolean => fits(g, p, nat, cs, { rows: friendlyUnits(g, p, nat).length });
  // The plan's rows come out of their towns, are no longer the ships' to bring up, and wait where the plan has them wait.
  for (const row of now.rows.values()) {
    const c = row.c;
    delete g.flags[`st:hopUp:${c.id}`];
    if (c.town !== undefined && pacificGround(g, g.regions[c.reg])) takeField(g, c);
    if (row.waits && !c.hold) c.hold = true;
    // (A row whose staging ground an enemy stands on is its front's in the field, for that ground: planfronts.ts, `road`.)
    else if (row.road && c.hold) c.hold = false;
  }
  // A row that stands in no harbour walks to the nearest its side holds, one the shore can be reached from if there is one.
  const toQuay = (c: Corps, front: string, shore: Region): void => {
    const d = hops(g, c.reg, (r) => allied(g, nat, ctl(g, r)));
    const near = g.regions.filter((p) => harbour(p) && d[p.id] > 0).sort((a, b) => d[a.id] - d[b.id] || a.id - b.id);
    const q = near.find((p) => inReach(p, shore)) ?? near.find((p) => !!seaPath(g, nat, p, shore)) ?? near[0];
    if (!q) return;
    const from = g.regions[c.reg];
    byThePlan(() => walkToward(g, c, q));
    frontWatch.tell?.({ nat, what: 'walk', front, force: [c], to: q, from });
  };
  // By sea to a harbour its side holds: the row's month, and a place in the month's lift.
  const sail = (cs: Corps[], p: Region, front: string): boolean => {
    const from = g.regions[cs[0].reg];
    if (!room(p, cs) || liftLeft(g, nat) < cs.length || (leavesHome(g, nat, from) && mayLeave(g, nat) < cs.length)) return false;
    const went = cs.filter((x) => shipMove(g, x, p));
    for (const x of went) g.flags[sailedKey(x)] = g.turn;
    if (went.length) frontWatch.tell?.({ nat, what: 'stage', front, force: went, to: p, from });
    return went.length > 0;
  };
  // Moves by land: to the place named. Arrived, the row is its front's in the field. The move does not wait for the
  // place to be its side's: empty enemy ground is marched into, as any army takes it (the foot first; the guns follow
  // onto ground a row has taken), and the move goes on. Ground an enemy stands on is the front's to fight for, and
  // the road waits only while that fight is open (the design director's ruling of 23:46Z, 20 November 2026, on Hong
  // Kong's trace, 2, to ruling 234: as built the move read who held the place today, as "the hop before" did, and
  // in three wars of 24 Hong Kong's rows waited at Canton to the end behind an empty Tungkun in China's hands).
  const marchIn = (r: Region | undefined): r is Region => !!r && atWar(g, nat, r.ctrl) && !hostileUnits(g, r, nat).length;
  for (let k = 0; k < plan.fronts.length; k++) {
    if (!now.live[k]) continue;
    for (const m of plan.fronts[k].land ?? []) {
      const to = g.byName[m.to];
      if (!mine(to) && !marchIn(to)) continue;
      for (const nm of [m.corps, ...(m.with ?? [])]) {
        const c = corps(nm), row = c ? now.rows.get(c.id) : undefined;
        if (!c || !row || row.k !== k || row.next || g.flags[walkedKey(c)] !== undefined) continue;
        const from = g.regions[c.reg];
        if (c.reg !== to.id) { byThePlan(() => walkToward(g, c, to)); frontWatch.tell?.({ nat, what: 'walk', front: plan.fronts[k].id, force: [c], to, from }); }
        // (Arrived, the plan has taken the row up, as its landings take theirs: a row held for the book alone is the plan's now. Rider b423 to ruling 221.)
        if (c.reg === to.id) { g.flags[walkedKey(c)] = g.turn; c.hold = false; }
      }
    }
  }
  now = frontsAgain(g) ?? now;
  // The follow-ons.
  const made = new Map<number, number>();
  const firstOwed = (c: Corps): boolean => (plan.op.landings ?? []).some((L) => L.corps === c.name) && g.flags[sailedKey(c)] === undefined;
  // The other rows a front lists for the same shore, whose turn it is as the follow-ons read it: due, their own first
  // landing made, the hop before made, and this shore the next they land on. In the table's order (rider b644 (1)).
  const listed = (k: number, i: number, shore: Region): { i: number; lead: Corps; force: Corps[] }[] => {
    const T = plan.fronts[k].then ?? [], out: { i: number; lead: Corps; force: Corps[] }[] = [];
    for (let j = 0; j < T.length; j++) {
      const f = T[j];
      if (j === i || f.stage || g.flags[followKey(nat, k, j)] !== undefined || g.turn < plan.at + f.month) continue;
      const lead = corps(f.corps), row = lead ? now.rows.get(lead.id) : undefined;
      if (!lead || !row?.next || row.next.k !== k || row.next.i !== j || firstOwed(lead)) continue;
      if ((f.after ?? []).some((nm) => !hopMade(g, nat, nm))) continue;
      const places = f.to.map((nm) => g.byName[nm]).filter((r): r is Region => !!r);
      if ((places.length && mine(places[0])) || places.find((r) => atWar(g, nat, r.ctrl)) !== shore) continue;
      const force = [lead, ...(f.with ?? []).map(corps).filter((x): x is Corps => !!x && x.reg === lead.reg && now.rows.get(x.id)?.next?.k === k && now.rows.get(x.id)?.next?.i === j)];
      out.push({ i: j, lead, force });
    }
    return out;
  };
  for (let k = 0; k < plan.fronts.length; k++) {
    if (!now.live[k]) continue;
    const F = plan.fronts[k], T = F.then ?? [];
    for (let i = 0; i < T.length; i++) {
      const f: FollowOn = T[i], key = followKey(nat, k, i);
      if (g.flags[key] !== undefined) continue;
      const lead = corps(f.corps), row = lead ? now.rows.get(lead.id) : undefined;
      // (Its turn: the row's follow-on next in the table, and its own first landing made.)
      if (!lead || !row?.next || row.next.k !== k || row.next.i !== i || firstOwed(lead)) continue;
      const done = (): void => { g.flags[key] = g.turn; now = frontsAgain(g) ?? now; };
      const here = g.regions[lead.reg];
      const places = f.to.map((nm) => g.byName[nm]).filter((r): r is Region => !!r);
      const group = [lead, ...(f.with ?? []).map(corps).filter((x): x is Corps => !!x && now.rows.get(x.id)?.next?.k === k && now.rows.get(x.id)?.next?.i === i)];
      // (A row that goes with the lead and is not with it comes to it: by road to a harbour, by sea to the lead's.)
      for (const x of group.slice(1)) {
        if (x.reg === lead.reg || g.flags[sailedKey(x)] === g.turn) continue;
        if (!g.regions[x.reg].port) toQuay(x, F.id, here);
        else if (harbour(here)) sail([x], here, F.id);
      }
      const force = group.filter((x) => x.reg === lead.reg);
      const due = g.turn >= plan.at + f.month, early = g.turn >= plan.at + f.month - 1;
      const sailed = g.flags[sailedKey(lead)] === g.turn;
      // (One landing a month for a row; a second where the table gives both the same month, as the record's force made them.)
      const again = sailed && made.get(lead.id) === f.month;
      if (sailed && !again) continue;
      if (f.stage) {
        // A move to a harbour its side holds, by its date.
        const dest = places.find(mine);
        if (!due || !dest) continue;
        // (`free`: arrived, its rows are let go: they are their front's in the field. Japan's war plans, roads.ts; no row of the record's plan carries it.)
        const arrived = (): void => { done(); if (f.free) for (const x of force) if (!x.dead && !x.stay && x.reg === dest.id) x.hold = false; };
        if (lead.reg === dest.id) { arrived(); continue; }
        if (!here.port || !here.seas.length) { for (const x of force) toQuay(x, F.id, dest); continue; }
        if (sail(force, dest, F.id) && lead.reg === dest.id) arrived();
        continue;
      }
      // A landing: on the first of its places still the enemy's; a place already its side's is a hop made.
      if (places.length && mine(places[0])) { done(); continue; }
      // (Of the row's places still the enemy's, the first whose shore takes a corps of the force: one that takes none is
      // full, and the staff goes on to the plan's next shore (the design director, 21:37Z, 26 November 2026, 2). On
      // ground that is no island every shore takes the force, and the first is taken as it always was.)
      const enemy = places.filter((r) => atWar(g, nat, r.ctrl));
      const shore = enemy.find((r) => shoreWave(g, r, nat, force).left >= 1) ?? enemy[0];
      if (!shore) continue;
      if (!here.port || !here.seas.length) { if (early) for (const x of force) toQuay(x, F.id, shore); continue; }
      if (!inReach(here, shore)) {
        if (!early || sailed) continue;
        const staged = (f.from ?? []).map((nm) => g.byName[nm]).filter((p): p is Region => !!p && harbour(p) && inReach(p, shore));
        const others = g.regions.filter((p) => harbour(p) && pacificGround(g, p) && inReach(p, shore) && !staged.includes(p))
          .map((p) => ({ p, far: seaPath(g, nat, p, shore, { max: range, surprise: true })!.length }))
          .sort((a, b) => a.far - b.far || a.p.id - b.p.id).map((x) => x.p);
        for (const p of [...staged, ...others]) if (p.id === here.id || sail(force, p, F.id)) break;
        continue;
      }
      const waits = (why: string): void => frontWatch.tell?.({ nat, what: 'wait', front: F.id, force, to: shore, from: here, why });
      if (!due) continue;
      const hop = (f.after ?? []).find((nm) => !hopMade(g, nat, nm));
      if (hop) { waits(`the hop before, ${hop}`); continue; }
      if (leavesHome(g, nat, here) && mayLeave(g, nat) < force.length) { waits('the floor at home'); continue; }
      // (After the strike's day a follow-on on the Pacific's ground reads what the staff's own hops read: `plansAsk`,
      // rider b644 (1) to ruling 234. To reach it the front sends the rows it lists for the shore together: those
      // on the lead's quay sail in its wave, in the table's order, as many as it takes. Where that is not enough the
      // force waits, and a row listed for the shore later in the table that does not read it alone either comes to
      // this quay by sea, as a row that goes with a lead comes to it: next month they read it together.)
      // (An island of the Pacific takes as many of the force as it has room for in men, the lead first, a corps too
      // large for what is left passed over: `shoreWave`, islands.ts `fitWave`.)
      // (A wave is the corps that fit, in plan order; if none fits, the shore is full and the staff goes to the plan's
      // next shore: the design director, 21:37Z, 26 November 2026, 2. The row's shore is ended, not made, so the row's
      // next follow-on is its own the same month, and nothing behind this shore reads it as a hop made.)
      const sw = shoreWave(g, shore, nat, force);
      if (sw.left < 1) { waits(`no room on the shore: ${shore.name} is full`); g.flags[key] = -g.turn; now = frontsAgain(g) ?? now; continue; }
      let wave = sw.wave;
      const joined: number[] = [];
      if (hopsReading(g, nat, shore)) {
        let why = plansAsk(g, nat, wave, shore);
        const others = why ? listed(k, i, shore) : [];
        for (const o of others) {
          if (!why) break;
          const lot = o.force.filter((x) => x.reg === lead.reg && g.flags[sailedKey(x)] !== g.turn && !wave.includes(x));
          if (!lot.includes(o.lead)) continue;
          const more = [...wave, ...lot];
          if ((leavesHome(g, nat, here) && mayLeave(g, nat) < more.length) || planLanding(g, more, shore).why) continue;
          wave = more;
          joined.push(o.i);
          why = plansAsk(g, nat, wave, shore);
        }
        if (why) {
          waits(why);
          if (harbour(here)) for (const o of others) {
            const q = g.regions[o.lead.reg];
            if (o.i < i || q.id === here.id || !q.port || !q.seas.length) continue;
            const lot = o.force.filter((x) => g.flags[sailedKey(x)] !== g.turn);
            if (!lot.includes(o.lead) || (inReach(q, shore) && !plansAsk(g, nat, lot, shore))) continue;
            sail(lot, here, F.id);
          }
          continue;
        }
      } else {
        const odds = hostileUnits(g, shore, nat).length ? assessAs(g, nat, wave, shore, landingOpts(g, wave, shore)).odds : Infinity;
        if (odds < (f.minOdds ?? 1.2)) { waits(`the odds, ${odds.toFixed(2)}`); continue; }
      }
      const spent = wave.map((x) => x.ap);
      if (again) for (const x of force) x.ap = Math.max(x.ap, Math.min(4, x.apMax));
      const res = landCorps(g, wave, shore);
      if (!res.ok) { wave.forEach((x, j) => { x.ap = spent[j]; }); waits(res.why ?? 'the landing could not sail'); continue; }
      for (const x of wave) g.flags[sailedKey(x)] = g.turn;
      made.set(lead.id, f.month);
      frontWatch.tell?.({ nat, what: 'land', front: F.id, force: wave, to: shore, from: here, taken: !!res.taken });
      if (!res.taken) continue; // beaten off: back in port, and it has had its month
      for (const x of wave) if (!x.dead) { g.flags[`exp:${x.id}`] = g.turn + 6; x.hold = false; }
      // (The rows that sailed in the wave have made their own follow-on for this shore with it.)
      for (const j of joined) g.flags[followKey(nat, k, j)] = g.turn;
      done();
      // (Ashore, the row waits there as the plan's if it has another follow-on to make.)
      for (const x of wave) if (!x.dead && now.rows.get(x.id)?.waits) x.hold = true;
    }
  }
  // What the plan still has to land, for the ships: its own landings, and the follow-ons whose rows stand in a harbour.
  const still: NonNullable<PlanPhase['landings']> = [...(plans?.landings ?? [])];
  for (const row of now.rows.values()) {
    const f = row.next?.f;
    if (!f || f.stage || g.turn < plan.at + f.month - 1 || f.corps !== row.c.name) continue;
    still.push({ corps: f.corps, to: f.to });
  }
  if (!still.length) return ph;
  return { ...(ph ?? ({ name: '', from: g.turn, to: g.turn, posture: 'defend' } as PlanPhase)), landings: still };
}

/**
 * For the measuring harness: told of every landing a staff makes, with the forecast of the sea behind the beach as
 * the staff read it that moment (`warned`: it could be closed), and whether it was a further wave to men already
 * ashore. Nothing in the game listens.
 */
/** For the measuring harness: told why a staff with ships put nobody ashore this month, or what stood in each beach's way. Nothing in the game listens. */
export const crossWatch: { tell: ((e: { nat: string; slot: number; why: string }) => void) | null } = { tell: null };
export const landingWatch: { tell: ((e: { nat: string; to: Region; force: Corps[]; warned: boolean; sea: number; wave: boolean; taken: boolean }) => void) | null } = { tell: null };

/**
 * A staff with shipping sends the force it keeps by a quay across the sea: the army at home, and an army standing
 * idle on a far shore, each in its turn.
 */
/**
 * The force that dealt with an enemy on its own side of the ocean comes home when he is beaten (Version 81). A corps
 * of a computer-led country beyond the old chart that went by sea to foreign ground on its own side of the water,
 * and now has no enemy next to it and none left standing on that side, takes ship for the nearest harbour of its own
 * country with room, and is again part of the army at home (and so of the army that sails). One that stands where
 * there is no harbour marches to the nearest first. It runs in peace as in war. One that marched in from its own
 * country's ground next door, and stands on the ground of a country now fallen, marches back to it (the Canal Zone's
 * garrison from Panama City, once a besieger kept its siege beyond Europe: b387).
 */
function homeAgain(g: Game, nat: string): void {
  const n = g.nations[nat];
  if (nat === g.human || !keepsDoor(g, nat)) return;
  const away = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && !c.town && c.joint === undefined && beyondEurope(c.reg) && g.regions[c.reg].owner !== nat && !onFront(c);
  const abroad = g.corps.filter((c) => away(c) && !!g.flags[`sf:${c.id}`]).sort((a, b) => a.id - b.id);
  const walked = g.corps
    .filter((c) => away(c) && !g.flags[`sf:${c.id}`] && !g.nations[g.regions[c.reg].owner]?.alive && g.regions[c.reg].nb.some((j) => g.regions[j].owner === nat))
    .sort((a, b) => a.id - b.id);
  if (!abroad.length && !walked.length) return;
  if (enemyAtTheDoor(g, nat) || n.atWar.some((e) => g.nations[e]?.alive && neighbourAcrossTheWater(g, nat, e))) return;
  for (const c of walked) {
    const here = g.regions[c.reg];
    if (here.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))) continue;
    const home = here.nb.map((j) => g.regions[j]).filter((r) => r.owner === nat && r.ctrl === nat && fits(g, r, nat, [c], { rows: placed(g, r, nat).length })).sort((a, b) => a.id - b.id)[0];
    if (home && moveCorps(g, c, home)) c.hold = false;
  }
  const havens = g.regions.filter((r) => r.owner === nat && !r.overseas && r.port && r.ctrl === nat);
  for (const c of abroad) {
    const here = g.regions[c.reg];
    if (here.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))) continue;
    if (!here.port) {
      const d = hops(g, here.id, (r) => allied(g, nat, ctl(g, r)));
      const quay = g.regions.filter((r) => r.port && d[r.id] > 0 && allied(g, nat, r.ctrl) && !harbourShut(g, nat, r)).sort((a, b) => d[a.id] - d[b.id] || a.id - b.id)[0];
      if (quay) { c.hold = false; walkToward(g, c, quay); }
      continue;
    }
    if (liftLeft(g, nat) < 1) break;
    const way = havens
      .filter((p) => fits(g, p, nat, [c], { rows: placed(g, p, nat).length }))
      .map((p) => ({ p, far: seaPath(g, nat, here, p)?.length ?? Infinity }))
      .filter((x) => x.far < Infinity)
      .sort((a, b) => a.far - b.far || a.p.id - b.p.id);
    if (way.some((x) => shipMove(g, c, x.p))) { c.hold = false; delete g.flags[`sf:${c.id}`]; }
  }
}

function descent(g: Game, nat: string): void {
  for (const slot of [0, 1]) crossSea(g, nat, slot);
}

/** For the measuring harness: told of every hop a staff makes (a landing, or a corps brought up to a harbour nearer its shore). Nothing in the game listens. */
export const hopWatch: { tell: ((e: { nat: string; kind: 'land' | 'bring' | 'aim' | 'aside'; to: Region; from: Region; force: Corps[]; taken?: boolean; why?: string }) => void) | null } = { tell: null };
/** How many months a corps the ships brought up waits at its harbour for its shore before the army has it back. */
const HOP_WAIT = 3;
/**
 * The queue's turn (rider b599 to ruling 234, (ii)): a shore aimed at three months running whose crossing stays over
 * the staff's risk limit gives its place to the next for three months, then comes back with its count begun again.
 */
const HOP_STUCK = 3;

/**
 * Whether a shore is the army's business and not the ships' this month, for a staff's hops (rider b599 to ruling 234,
 * (ii)). A shore its side already stands on is the army's. One beside the army is the army's only if corps of its own
 * beside it can attack it this month: they can go in this month (on their feet, in order, with the steps for it, by a
 * way they can take, inside the record's line), and against a defended shore they have the odds the staff's own
 * attacks ask (the phase's, 1.3 by default), the guns beside counted as the army's own attacks bring them: against the
 * corps in its field or, where only the town is held, against the town (rider b614, (2)). Otherwise it
 * stays the ships'. Its steps are read as its month gives them, not as the month has left them: the hops are planned
 * after the month's dated attacks and landings, and a corps that has just walked, landed or gone in beside the shore
 * is not out of the fight for it (seed 17 at stop 1: the Slim River spent the 5th Division's steps at Kuala Lumpur).
 */
export function armysShore(g: Game, nat: string, r: Region, ph: PlanPhase | null): boolean {
  if (friendlyUnits(g, r, nat).length > 0) return true;
  if (lineShut(g, nat, r)) return false;
  const goesIn = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && !c.hold && !spared(g, c) && c.joint === undefined && c.leave === undefined
    && c.org >= 0.35 && c.apMax >= Math.min(moveCost(g, c, r), 4) && !blocked(g, c, r);
  const beside = r.nb.map((j) => g.regions[j]).filter((x) => allied(g, nat, x.ctrl)).flatMap((x) => x.units.filter(goesIn));
  if (!beside.some(fights)) return false;
  // What fights there (rider b614 to ruling 234, (2)): the corps in its field or, with nobody in the field, the town
  // itself, its garrison and its guard. Only a shore with nothing that fights is the army's for the walking in.
  const field = hostileUnits(g, r, nat).length > 0;
  if (!field && !townHeld(g, r)) return true;
  const force = limitAttackers(g, beside, r);
  return force.some(fights) && assessAs(g, nat, force, r, field ? {} : { town: true }).odds >= (ph?.oddsFor?.[r.name] ?? ph?.minOdds ?? 1.3);
}

/**
 * The Pacific's hops (ruling 200, finding 2, and places 1 and 2 of the planner's paper 14, section 10; the shores
 * are pacific.ts's, `hopShores`). A computer staff at war in the Pacific lands of its own accord on the shores that
 * are open to it, with no quiet year first and no wait between islands: several in a month, up to the lift.
 *   the force    whatever of its field corps stands ready and off hold in a harbour it holds within a landing's
 *                reach of the shore, unless the ground is the army's: enemy ground the staff may fight on this
 *                month lies next door, or the army of another front stands there by the book (China's, behind the
 *                record's line). The ships leave the army's corps alone. The smallest body that will do
 *                goes: the weakest single corps that has the staff's own odds on a defended beach (open.json,
 *                'descent') and passes its test of strength; failing one, the strongest two, three, up to a wave.
 *   the army's   a shore with its own troops already next door by land, or already on it besieging, is the army's
 *                business and not the ships'.
 *   the aim      every shore it has a force for is named (up to six), a month ahead of the one it opens, and so is
 *                each landing the plan itself still has to make: the fleet then covers the crossing (navy.ts) and
 *                the fighters fight for the sky over the beach (air.ts). The landing goes in the month the shore
 *                is open, the sea is found clear and the crossing is no riskier than the staff's own figure, and
 *                the force named for a shore is kept for it.
 *   brought up   where nobody in reach will do, corps standing ready farther off are shipped to the harbour of its
 *                side's nearest the shore, as many as would make the wave: next month they are in reach. A corps
 *                brought up stays where it was put for a quarter of a year, and keeps the shore it came for as its
 *                aim for those three months: no other shore takes it, unless that shore is struck off the queue
 *                first (rider b599 to ruling 234, the Wake ruling's (b)).
 *   the plan's   the corps a great choice named for its own landings are the staff's to use once the plan's two
 *                months are over: one still waiting on its quay comes off hold (staff.ts, `freed`).
 * The player's own landings are his own; a staff with no shores to read (pacific.ts) does nothing here.
 */
export function hop(g: Game, nat: string, ph: PlanPhase | null): void {
  for (let i = 0; i < HOP_AIMS; i++) { delete g.flags[`st:hop:${nat}:${i}`]; delete g.flags[`st:hopQ:${nat}:${i}`]; }
  const n = g.nations[nat], D = descentAsks();
  if (!D || !n.alive || n.sealift <= 0 || !n.atWar.length) return;
  const S = hopShores(g, nat);
  if (!S) return;
  let aims = 0;
  const aim = (q: Region, r: Region): void => { g.flags[`st:hop:${nat}:${aims}`] = r.id + 1; g.flags[`st:hopQ:${nat}:${aims}`] = q.id + 1; aims++; };
  // The plan's own landings still to make: named for the fleet, and their corps and shores kept out of the staff's hands.
  const planned = new Set<Corps>(), plans = new Set<number>();
  for (const L of ph?.landings ?? []) {
    const c = g.corps.find((x) => x.nat === nat && x.name === L.corps && !x.dead);
    if (!c) continue;
    const q = g.regions[c.reg], to = L.to.map((nm) => g.byName[nm]).find((r) => !!r && atWar(g, nat, r.ctrl));
    if (!q.port || !allied(g, nat, q.ctrl) || !to || L.to.includes(q.name)) continue;
    planned.add(c);
    plans.add(to.id);
    if (aims < HOP_AIMS) aim(q, to);
  }
  if (!(S.open.length + S.soon.length)) return;
  const range = NAVY.landing.range;
  const cap = Math.min(n.sealift, STACK, STRENGTH?.wave ?? 3);
  // The army's ground: enemy ground the staff may fight on this month lies next door, or the army of another front
  // stands there by the book (line.ts). The ships take nobody from it and put nobody down on it.
  const armyGround = new Map<number, boolean>();
  const hasFront = (q: Region): boolean => {
    let v = armyGround.get(q.id);
    if (v === undefined) armyGround.set(q.id, (v = frontArmys(g, nat, q) || q.nb.some((j) => { const x = g.regions[j]; return atWar(g, nat, x.ctrl) && !lineShut(g, nat, x); })));
    return v;
  };
  // (A corps the ships brought up waits at its harbour for the shore it came for, three months at most: the army has no call on it meanwhile.)
  for (const c of g.corps) {
    const at = g.flags[`st:hopUp:${c.id}`];
    if (c.nat !== nat || at === undefined || g.turn - at <= HOP_WAIT) continue;
    delete g.flags[`st:hopUp:${c.id}`];
    delete g.flags[`st:hopFor:${c.id}`];
    if (!c.dead && !c.stay) c.hold = false;
  }
  const waits = (c: Corps): boolean => g.flags[`st:hopUp:${c.id}`] !== undefined;
  // (The far side, at the stops that keep the book: nor a corps the book names in a dated attack still to come. The
  // design director's ruling of 03:59Z, 22 November 2026; stations.ts, bookedAhead.)
  const booked = farOn(g);
  const fit = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !c.airborne && !c.town && c.joint === undefined && (!c.hold || waits(c))
    && c.supplied && c.str >= 0.7 * (c.full ?? 1) && c.ap >= c.apMax && !planned.has(c) && !onFront(c) && !(booked && bookedAhead(g, c));
  // The harbours it holds on the Pacific's ground, and who stands ready in each (the weakest first). Nobody is taken
  // from a harbour anywhere else: the Pacific's landings are made by the forces sent there.
  const quays = new Map<number, Corps[]>();
  for (const c of g.corps) {
    if (!fit(c)) continue;
    const q = g.regions[c.reg];
    if (!q.port || !q.seas.length || !pacificGround(g, q) || !allied(g, nat, q.ctrl) || hasFront(q)) continue;
    // (Help for threatened colonies, colonyhelp.ts behind its switch: nor a corps that rule shipped to a colony an
    // enemy has marched into, while its front still needs it.)
    if (colonyKept?.has(c.id)) continue;
    const at = quays.get(q.id);
    if (at) at.push(c); else quays.set(q.id, [c]);
  }
  for (const cs of quays.values()) cs.sort((a, b) => atkPower(g, a) - atkPower(g, b) || a.id - b.id);
  const taken = (cs: Corps[]): void => { for (const at of quays.values()) for (const c of cs) { const i = at.indexOf(c); if (i >= 0) at.splice(i, 1); } };
  // (Release 2, islekeep.ts, behind its switch: the ships take nobody from an island its side took in this war beyond
  // what leaves a guard the enemy must stop for, heldisles.ts. The landings, the aims and the bringing up all read `quays`.
  // And an island of its own that stands short of that guard is relieved before anybody lands anywhere: one corps a
  // month to each, the weakest free corps the ships can bring this month that makes up what is short or, failing one,
  // the strongest they can bring (navy.ts canShip: a way open to the troopships, a month's sailing at most), within
  // the floor at home every departure respects. `guards` names the corps kept, by harbour, for whoever tells an ally
  // why a force did not sail: empty with the switch off.)
  const guards = new Map<number, Corps[]>();
  if (isleKeepOn(g)) {
    const eye = eyeOf(g, nat);
    for (const [id, cs] of quays) {
      const kept = keptBack(g, nat, g.regions[id], cs, eye);
      if (!kept.size) continue;
      guards.set(id, [...kept]);
      quays.set(id, cs.filter((c) => !kept.has(c)));
      if (hopWatch.tell) for (const c of kept) hopWatch.tell({ nat, kind: 'aside', to: g.regions[id], from: g.regions[id], force: [c], why: 'the island\'s guard' });
    }
    const size = (c: Corps): number => c.divs * c.str;
    for (const { r, short } of shortIsles(g, nat, eye)) {
      if (liftLeft(g, nat) < 1) break;
      const free: Corps[] = [];
      for (const [id, cs] of quays) if (id !== r.id && !(leavesHome(g, nat, g.regions[id]) && mayLeave(g, nat) < 1)) for (const c of cs) if (g.flags[`st:hopUp:${c.id}`] === undefined) free.push(c);
      // (Of the corps the ships can bring this month, one that makes up what is short before one that does not: the
      // weakest that does, or the strongest that does not.)
      const does = (c: Corps): boolean => size(c) >= short - 1e-9;
      const order = free.filter((c) => canShip(g, c, r)).sort((a, b) => Number(does(b)) - Number(does(a)) || (does(a) ? size(a) - size(b) : size(b) - size(a)) || a.id - b.id);
      for (const c of order) {
        const from = g.regions[c.reg];
        if (!shipMove(g, c, r)) continue;
        taken([c]);
        hopWatch.tell?.({ nat, kind: 'bring', to: r, from, force: [c], why: 'relief' });
        break;
      }
    }
  }
  const most = (q: Region, have: number): number => Math.min(have, cap, leavesHome(g, nat, q) ? mayLeave(g, nat) : Infinity);
  // What fights on a shore (rider b614 to ruling 234, (2): the odds count every defender): the corps in the field and,
  // where nobody stands in the field, the town itself, its garrison and its guard. An empty shore is one with nothing
  // that fights. The odds are reckoned against whichever the wave meets first.
  // (`shoreFought`, `shoreOdds`: a plan's landing after the strike's day reads the same, rider b644 (1).)
  const fought = (r: Region): boolean => shoreFought(g, nat, r);
  const oddsOn = (w: Corps[], r: Region): number => shoreOdds(g, nat, w, r);
  const enough = (w: Corps[], r: Region, defended: boolean): boolean => w.some(fights) && (!defended || oddsOn(w, r) >= D.odds);
  // (A wave is one the Pacific's landing ships will carry: the Allies' count by the record, rider b614 to ruling 234, navy.ts.)
  const does = (w: Corps[], q: Region, r: Region, defended: boolean): boolean => shipsFor(g, w, r) && enough(w, r, defended) && holdsAshore(g, nat, r, w, followUp(g, nat, q, w, r));
  // (And no more than the shore has room for: an atoll takes one corps, rulings 173(b) and 179(s); game.ts shoreRoom.)
  const waveFrom = (q: Region, cs: Corps[], r: Region, defended: boolean): Corps[] | null => {
    const k = Math.min(most(q, cs.length), shoreRoom(g, r, nat, cs));
    if (k < 1) return null;
    for (const c of cs) if (lands(g, r, [c]) && does([c], q, r, defended)) return [c];
    const best = [...cs].reverse();
    for (let m = 2; m <= k; m++) { const w = best.slice(0, m); if (lands(g, r, w) && does(w, q, r, defended)) return w; }
    return null;
  };
  const worth = (r: Region): number => (2 + r.vp + r.fac + (r.cap ? 6 : 0)) * (fought(r) ? 1 : 1.5);
  const rank = S.book ? [...S.open] : [...S.open].sort((a, b) => worth(b) - worth(a) || a.id - b.id);
  // (Release 2, pledges.ts, behind its switch: a shore promised to an ally comes first and keeps its turn. Every test of a landing there stands.)
  const sworn = swornShores(g, nat), tells = notesShores(g, nat), seen = new Map<number, ShoreWord & { w: Corps[]; far: number }>();
  if (sworn.size) rank.sort((a, b) => Number(sworn.has(b.id)) - Number(sworn.has(a.id)));
  // The shores in the staff's own hands this month: not the plan's, not the army's (`armysShore`).
  const armys = (r: Region): boolean => armysShore(g, nat, r, ph);
  const mine = (r: Region, ahead: boolean): boolean => atWar(g, nat, r.ctrl) && !plans.has(r.id) && (ahead || !lineShut(g, nat, r)) && !armys(r);
  // A shore open now whose crossing has stayed over the risk limit three months running gives its place to the next
  // for three months, and the force it kept is free for them meanwhile (HOP_STUCK). It may still land if its way clears.
  const aside = (r: Region): boolean => {
    const k = `st:hopOff:${nat}:${r.id}`, t = g.flags[k];
    if (t === undefined || sworn.has(r.id)) return false;
    if (g.turn - t < HOP_STUCK) return true;
    delete g.flags[k];
    return false;
  };
  // A corps the ships brought up keeps the shore it came for as its aim while it waits at its harbour (three months,
  // HOP_WAIT, the same three as the stuck aim's): no other shore takes it (rider b599 to ruling 234, the Wake ruling's
  // (b)). Unless the shore is struck off the queue first: set aside (HOP_STUCK), taken, or no longer among its shores;
  // the corps is then free for any shore while it waits. A month the shore is the plan's or the army's (`mine`) does
  // not strike it off: the corps waits on for it.
  const cameFor = new Map<number, number>();
  const unbind = (id: number): void => { cameFor.delete(id); delete g.flags[`st:hopFor:${id}`]; };
  for (const c of g.corps) {
    const f = g.flags[`st:hopFor:${c.id}`];
    if (c.nat !== nat || f === undefined) continue;
    const r = g.regions[f - 1];
    const struck = c.dead || !waits(c) || !r || !(S.open.includes(r) || S.soon.includes(r)) || !atWar(g, nat, r.ctrl) || aside(r);
    if (struck) unbind(c.id);
    else cameFor.set(c.id, r.id);
  }
  const forShore = (c: Corps, r: Region): boolean => { const f = cameFor.get(c.id); return f === undefined || f === r.id; };
  // (Speed, the month's wait: the seas are read once between this staff's own orders, its eye made once and the air over
  // each shore counted once, not again for every shore, harbour and force. A question is asked inside the reading
  // (`ask`), an order never; each order gives up what was kept (`moved`). navy.ts seaReadingKept, staffknows.ts
  // staffEyesKept, air.ts skyReadingKept.)
  const seas = seaKept(), eyes = eyesKept(), skies = skyKept();
  const ask = <T>(f: () => T): T => seaReadingKept(g, seas, () => staffEyesKept(g, eyes, () => skyReadingKept(g, skies, f)));
  const moved = (): void => { seas.r = null; eyes.eyes.clear(); skies.over.clear(); skies.close.clear(); };
  // (What keeps a force in its harbour, for an ally to be told; and whether a force that was looked at still stands there.)
  const keptBy = (r: Region, plan: ReturnType<typeof planLanding>): Pick<ShoreWord, 'no' | 'risk' | 'zone'> | null => {
    if (plan.why) {
      const zone = plan.bar?.kind === 'sea' ? plan.bar.sea : plan.bar?.kind === 'far' ? plan.bar.round : undefined;
      return { no: plan.bar ? 'sea' : skyDenies(g, nat, r.id) ? 'air' : 'other', ...(zone === undefined ? {} : { zone }) };
    }
    if (plan.risk > D.risk) return { no: 'risk', risk: Math.round(plan.risk * 100), ...(plan.path.length ? { zone: plan.path.reduce((a, z) => (seaRisk(g, z, nat) > seaRisk(g, a, nat) ? z : a)) } : {}) };
    return heedsCard(r) && !!plan.hold && !plan.hold.open ? { no: 'cut' } : null;
  };
  const still = (s?: { quay: number; w: Corps[] }): boolean => !!s && s.w.every((c) => !c.dead && c.reg === s.quay);
  // The nearest harbour with a force that will do, and that force. With `now`, only one that can sail this month.
  const pickFor = (r: Region, now: boolean): { q: Region; w: Corps[]; far: number; warned: boolean; sea: number } | null => {
    const defended = fought(r);
    let pick: { q: Region; w: Corps[]; far: number; warned: boolean; sea: number } | null = null;
    for (const [id, all] of quays) {
      const cs = cameFor.size ? all.filter((c) => forShore(c, r)) : all;
      if (!cs.length) continue;
      const q = g.regions[id];
      const path = seaPath(g, nat, q, r, { max: range, surprise: true });
      if (!path || (pick && path.length >= pick.far)) continue;
      const w = waveFrom(q, cs, r, defended);
      if (!w) continue;
      let warned = false, sea = -1;
      if (now) {
        // (What an ally's staff could tell the player of this shore: the nearest harbour with a force that would do, and what keeps it there.)
        const note = (why: Pick<ShoreWord, 'no' | 'risk' | 'zone'> | null): void => { if (why && path.length < (seen.get(r.id)?.far ?? Infinity)) seen.set(r.id, { quay: q.id, n: w.length, ...why, w, far: path.length }); };
        if (liftLeft(g, nat) < w.length) { if (tells) note({ no: 'lift' }); continue; }
        const plan = planLanding(g, w, r);
        warned = !!plan.hold && !plan.hold.open;
        sea = plan.hold?.sea ?? -1;
        if (tells) note(keptBy(r, plan));
        if (plan.why || plan.risk > D.risk || (heedsCard(r) && warned)) continue;
      }
      pick = { q, w, far: path.length, warned, sea };
    }
    return pick;
  };
  // First the landings that can go in this month, shore by shore in order: no force waits on a closed sea while an open shore stands empty.
  const done = new Set<number>();
  for (const r of rank) {
    if (liftLeft(g, nat) < 1) break;
    if (!mine(r, false)) continue;
    const pick = ask(() => pickFor(r, true));
    if (!pick) continue;
    taken(pick.w);
    done.add(r.id);
    moved();
    const res = landCorps(g, pick.w, r);
    if (!res.ok) continue;
    for (const c of pick.w) { c.hold = false; delete g.flags[`st:hopUp:${c.id}`]; delete g.flags[`st:hopFor:${c.id}`]; }
    landingWatch.tell?.({ nat, to: r, force: pick.w, warned: pick.warned, sea: pick.sea, wave: false, taken: !!res.taken });
    hopWatch.tell?.({ nat, kind: 'land', to: r, from: pick.q, force: pick.w, taken: !!res.taken });
  }
  // (A shore kept for corps that another force has taken this month frees them at once.)
  for (const [id, rid] of cameFor) if (!atWar(g, nat, g.regions[rid].ctrl)) unbind(id);
  // Then the shores still to open are named, each with the force kept for it: the fleet and the fighters have a month to clear the way.
  const wanting: Region[] = [];
  for (const r of [...rank, ...S.soon]) {
    if (aims >= HOP_AIMS) break;
    const ahead = S.soon.includes(r);
    if (done.has(r.id) || !mine(r, ahead) || aside(r)) continue;
    const pick = ask(() => pickFor(r, false));
    if (!pick) { wanting.push(r); continue; }
    const plan = ahead ? null : ask(() => planLanding(g, pick.w, r));
    // (Told of a shore it names too, where the ships were all out, or the force it looked at first has sailed for another.)
    if (tells && plan && !still(seen.get(r.id))) seen.set(r.id, { quay: pick.q.id, n: pick.w.length, ...(liftLeft(g, nat) < pick.w.length ? { no: 'lift' as const } : ask(() => keptBy(r, plan)) ?? { no: 'other' as const }), w: pick.w, far: pick.far });
    const cnt = `st:hopStuck:${nat}:${r.id}`, at = `st:hopStuckAt:${nat}:${r.id}`;
    if (plan && !plan.why && plan.risk > D.risk) {
      const k = g.flags[at] === g.turn - 1 ? g.flags[cnt] ?? 0 : 0;
      if (k >= HOP_STUCK && !sworn.has(r.id)) {
        delete g.flags[cnt];
        delete g.flags[at];
        g.flags[`st:hopOff:${nat}:${r.id}`] = g.turn;
        hopWatch.tell?.({ nat, kind: 'aside', to: r, from: pick.q, force: pick.w, why: `risk ${plan.risk.toFixed(2)}` });
        continue;
      }
      g.flags[cnt] = k + 1;
      g.flags[at] = g.turn;
    } else { delete g.flags[cnt]; delete g.flags[at]; }
    // (Release 2, twooceans.ts, behind its switch: so does a shore whose sea the enemy's fleet keeps closed to the troopships.)
    if (twoOceansOn(g)) {
      const sk = `st:hopShut:${nat}:${r.id}`, sa = `st:hopShutAt:${nat}:${r.id}`;
      if (plan?.bar) {
        const k = g.flags[sa] === g.turn - 1 ? g.flags[sk] ?? 0 : 0;
        if (k >= TWO.shut && !sworn.has(r.id)) {
          delete g.flags[sk];
          delete g.flags[sa];
          g.flags[`st:hopOff:${nat}:${r.id}`] = g.turn;
          hopWatch.tell?.({ nat, kind: 'aside', to: r, from: pick.q, force: pick.w, why: 'closed sea' });
          continue;
        }
        g.flags[sk] = k + 1;
        g.flags[sa] = g.turn;
      } else { delete g.flags[sk]; delete g.flags[sa]; }
    }
    aim(pick.q, r);
    taken(pick.w);
    if (hopWatch.tell) {
      const p = plan ?? planLanding(g, pick.w, r);
      hopWatch.tell({ nat, kind: 'aim', to: r, from: pick.q, force: pick.w, why: liftLeft(g, nat) < pick.w.length ? 'no lift' : p.why ?? (p.risk > D.risk ? `risk ${p.risk.toFixed(2)}` : lineShut(g, nat, r) ? 'not its month' : 'the card') });
    }
  }
  // Nobody in reach will do: corps standing ready farther off are brought up to the harbour nearest the shore.
  const byWorth = (a: Corps, b: Corps): number => atkPower(g, b) - atkPower(g, a) || a.id - b.id;
  const fresh = (c: Corps): boolean => !waits(c);
  for (const r of wanting) {
    if (liftLeft(g, nat) < 1) break;
    const defended = fought(r);
    const near: Corps[] = [], far: Corps[] = [];
    // (Speed, the month's wait: what may still leave home is counted once for this shore, when a corps first needs it.
    // Nobody moves before every harbour has been looked at.)
    let leave: number | undefined;
    for (const [id, cs] of quays) {
      const q = g.regions[id];
      const inReach = !!ask(() => seaPath(g, nat, q, r, { max: range, surprise: true }));
      if (inReach) { for (const c of cs) if (forShore(c, r)) near.push(c); }
      else if (cs.some(fresh) && !(leavesHome(g, nat, q) && (leave ??= mayLeave(g, nat)) < 1)) { for (const c of cs) if (fresh(c)) far.push(c); }
    }
    if (!far.length) continue;
    near.sort(byWorth); far.sort(byWorth);
    const havens = ask(() => g.regions
      .filter((p) => p.port && p.seas.length > 0 && allied(g, nat, p.ctrl) && pacificGround(g, p) && !harbourShut(g, nat, p) && !hostileUnits(g, p, nat).length && !hasFront(p) && !lineShut(g, nat, p) && !p.nb.some((j) => hostileUnits(g, g.regions[j], nat).length > 0))
      // (Release 2, twooceans.ts, behind its switch: only to a harbour with a way to that shore open to the troopships now.)
      .map((p) => ({ p, far: seaPath(g, nat, p, r, { max: range, surprise: !twoOceansOn(g) })?.length ?? Infinity }))
      .filter((x) => x.far < Infinity)
      .sort((a, b) => a.far - b.far || a.p.id - b.p.id));
    const room = (p: Region): number => roomLeft(g, p, nat, friendlyUnits(g, p, nat).length);
    // (Speed, the month's wait: a force is put to this shore's tests once, not again for every harbour it might be
    // brought up to. The tests read the force and the shore, nothing of the harbour, and no order is given before the
    // harbours have all been tried. Kept apart by whether supply had been drawn afresh when it was asked, so that a
    // kept answer is one asked of the same supply.)
    const tried = new Map<string, boolean>();
    const will = (w: Corps[]): boolean => {
      const k = `${g.supplyDirty ? 0 : 1}:${w.map((c) => c.id).join(',')}`;
      let v = tried.get(k);
      if (v === undefined) tried.set(k, (v = ask(() => shipsFor(g, w, r) && enough(w, r, defended) && holdsAshore(g, nat, r, w))));
      return v;
    };
    // (One of them alone, the weakest that will do; failing that, as many of the strongest as make the wave with those
    // in reach that stand at one harbour with room, the nearest such: a wave sails from one harbour, `pickFor`.)
    // (Nobody is brought up for a shore the landing ships will not carry him to: `shipsFor`, as in `does`.)
    let send: Corps[] | null = [...far].reverse().filter((c) => will([c])).slice(0, 1);
    let at: Region | null = null;
    if (!send.length) {
      send = null;
      for (const { p } of havens) {
        const space = room(p);
        if (space < 1) continue;
        // (Nobody is brought up beyond the wave the shore has room for: `waveFrom`.)
        const top = Math.min(cap, shoreRoom(g, r, nat, [...near.filter((c) => c.reg === p.id), ...far]));
        const w = fitWave(g, r, nat, near.filter((c) => c.reg === p.id)).slice(0, top), add: Corps[] = [];
        for (const c of far) {
          if (w.length + add.length >= top) break;
          if (!havenTakes(g, p, nat, add, c, space)) { if (islandOf(g, p)) continue; break; }
          if (!lands(g, r, [...w, ...add, c])) continue;
          add.push(c);
          if (will([...w, ...add])) { send = add; at = p; break; }
        }
        if (send) break;
      }
    }
    if (!send) continue;
    for (const c of send) {
      if (liftLeft(g, nat) < 1) break;
      const from = g.regions[c.reg];
      const to = at ? (room(at) > 0 && shipMove(g, c, at) ? at : null) : havens.find((x) => room(x.p) > 0 && shipMove(g, c, x.p))?.p;
      moved();
      if (!to) continue;
      c.hold = true;
      g.flags[`st:hopUp:${c.id}`] = g.turn;
      g.flags[`st:hopFor:${c.id}`] = r.id + 1;
      hopWatch.tell?.({ nat, kind: 'bring', to: r, from, force: [c] });
    }
    // (Those in reach wait for them: nobody takes them for another shore meanwhile.)
    taken([...near, ...send]);
  }
  // (A promised shore that nobody in reach could sail for, because the men who would do guard an island they took: the ally is told that.)
  if (tells && guards.size) for (const id of sworn) {
    const r = g.regions[id];
    if (still(seen.get(id)) || done.has(id) || !mine(r, true)) continue;
    let far = Infinity;
    for (const [at, kept] of guards) {
      const q = g.regions[at], path = seaPath(g, nat, q, r, { max: range, surprise: true });
      if (!path || path.length >= far) continue;
      const w = waveFrom(q, [...kept, ...(quays.get(at) ?? [])].filter((c) => forShore(c, r)).sort((a, b) => atkPower(g, a) - atkPower(g, b) || a.id - b.id), r, fought(r));
      if (!w) continue;
      far = path.length;
      seen.set(id, { quay: at, n: w.length, no: 'guard', w, far });
    }
  }
  if (tells) noteShores(g, nat, Object.fromEntries([...seen].filter(([id, s]) => !done.has(id) && atWar(g, nat, g.regions[id].ctrl) && still(s)).map(([id, { w: _w, far: _far, ...s }]) => [id, s])));
}

/**
 * One force's month. On the hardest level of the grand campaign a rival goes for the player's coast, and a harbour
 * it already holds there is fed first. A second front (any level) feeds the men already ashore every month, with
 * every ship it has, for as long as they are too few for the front they hold: into a harbour in friendly hands,
 * or over the beach while the harbour town still holds out. Otherwise the staff looks for a
 * harbour of the enemy's it can take: an unguarded one, or a guarded one at good odds, with a crossing that is not
 * too dangerous and no army standing next door that would throw it straight back into the sea.
 */
function crossSea(g: Game, nat: string, slot: number): void {
  const sea = seaFoe(g, nat, slot);
  const why = (w: string): void => crossWatch.tell?.({ nat, slot, why: w });
  // (Release 2, pledges.ts, behind its switch: an ally of the player's keeps a note of how its landing stands, to answer him from. Nothing is written with it off.)
  const tells = landingsOn(g) && g.human !== null && allied(g, nat, g.human);
  if (tells) noteSea(g, nat, slot, null);
  if (!sea) { why('no enemy chosen'); return; }
  const you = sea.foe;
  const quay = seaBase(g, nat, slot);
  if (!quay) { why(`${sea.foe}: no quay`); return; }
  const sfx = slot ? ':o' : '';
  // (Conquerors keep sailing, release 2, the second switch of farquay.ts: while its war by land is done, a computer
  // country's army abroad lands the month a force stands ready, with no rest and no monthly dice. False, and
  // nothing read, with that switch off.)
  const sailing = slot === 1 && sailsNow(g, nat);
  // (Conquerors bring up their armies, release 2, the third switch of farquay.ts: a beach found hopeless for the
  // biggest wave of the test is noted and left alone for 'sail.barren' months, from whatever quay. Before, the
  // staff built up for it 'keep' months at one harbour after another: in a late test war a Soviet Union waited
  // seven months at the Falkland Islands, seven at Pointe-Noire and six at Matadi for landings in South America
  // that five corps could never have held. False with that switch off.)
  const railing = sailing && farRailFor(g, nat);
  const strongAt = (r: Region): boolean => { const t = g.flags[`st:strong:${nat}:${r.id}`]; return t !== undefined && g.turn - t < FARQUAY.sail.barren; };
  const tooStrong: Region[] = [];
  const L = sailing ? { ...sea.L, every: FARQUAY.sail.every, chance: FARQUAY.sail.sure ? 1 : sea.L.chance } : sea.L;
  // (Speed, the month's wait, fifth round, 26 December 2026. The staff keeps its eye while it weighs its harbours
  // and beaches, staffknows.ts staffEyesKept, as `hop` does: each test of strength (staff.ts holdsAshore) asked for
  // a new eye, and each new eye walked the whole chart and every corps again to reckon where the enemy's unseen
  // divisions stand; a staff with hundreds of harbours to weigh, late in a war for the world, spent a tenth of the
  // month's wait on it. Only questions are asked inside `oneEye`. The eye is given up after every order (a ship
  // move that goes one leg and answers no has moved a corps all the same), after the aim is written down and before
  // the beaches are weighed, so each answer is the one a new eye would give. TC_EYES_CHECK=1 lays every kept eye
  // beside a new one.)
  const eyes = eyesKept();
  const oneEye = <T>(f: () => T): T => staffEyesKept(g, eyes, f);
  const sailed = (c: Corps, p: Region): boolean => { const ok = shipMove(g, c, p); eyes.eyes.clear(); return ok; };
  const note = (x: { have?: number; no?: string; ashore?: number; rest?: number } = {}): void => { if (tells) noteSea(g, nat, slot, { foe: you, quay: quay.id, have: L.force, need: L.force, ...x }); };
  // (History's list picks the day, ruling 233(u): a staff that has planned for a shore of the list since the first
  // month of its lead lands on it in the shore's month without the monthly dice, where every test passes.)
  const day = sea.second && onTheDay(g, nat, you, sfx);
  // (Under a plan for a second front against him, release 2, secondfront.ts behind its switch: the force is counted
  // in corps that can take a beach, as its quay is filled, `invasionQuay`. Every corps as before with that rule off.)
  const beach = sea.second && planOn(g, nat, you);
  const ready = quay.units
    .filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort' && u.kind !== 'eng' && !u.airborne && u.supplied && u.str >= 0.7 && u.ap >= u.apMax && !onFront(u) && (!beach || fights(u)))
    // (The fighting corps take the boats first: guns land on no enemy shore by themselves, ruling 211(a).)
    .sort((a, b) => (gunsRule(g) ? Number(fights(b)) - Number(fights(a)) : 0) || atkPower(g, b) - atkPower(g, a) || a.id - b.id);
  // (From a quay at home, no more go than the floor at home lets go: ruling 229, 1b. The home commands that hold in
  // place are not counted in the floor, and never sail: three of them stand on harbours.)
  // (Kept apart: the staff's own corps at the quay before the floor is asked. One that crosses to ground of its own
  // country does not leave home, and the floor counts it at home there as here: `ours`, below.)
  const atQuay = leavesHome(g, nat, quay) ? ready.filter((u) => !u.hold) : [...ready];
  if (leavesHome(g, nat, quay)) ready.splice(0, ready.length, ...atQuay.slice(0, mayLeave(g, nat)));
  if (sea.second) {
    const ashore = lodgment(g, nat, slot);
    if (ashore?.short) note({ ashore: ashore.at.id });
    if (ashore?.short && ashore.ports.length) {
      // (The test of strength, Version 83: nobody more is fed into a harbour where, with him and all the ships can
      // still bring, the men ashore would not be expected to hold.)
      let fed = 0;
      for (const c of ready) {
        if (liftLeft(g, nat) < 1) break;
        const was = c.reg;
        if (ashore.ports.some((p) => oneEye(() => fits(g, p, nat, [c], { rows: placed(g, p, nat).length }) && holdsAshore(g, nat, p, [c], followUp(g, nat, quay, [c], p))) && sailed(c, p))) { c.hold = false; g.flags[`sf:${c.id}`] = 1; fed++; }
        // (shipMove answers false for a corps it carried one leg of the way.)
        else if (c.reg !== was) fed++;
      }
      // (Conquerors keep sailing: where a force stood ready, ships were free and nobody more could be fed in, the
      // men ashore are their own front's business from now on, and the staff looks at other beaches next month.)
      if (sailing && ready.length > 0 && !fed && liftLeft(g, nat) >= 1) delete g.flags[`st:lodged:${nat}${sfx}`];
      return;
    }
    if (ashore?.short) {
      // The harbour town still holds out and no ship can dock: the next wave goes in over the beach, beside the men ashore.
      const wave = fitWave(g, ashore.at, nat, ready).slice(0, Math.min(liftLeft(g, nat), islandOf(g, ashore.at) ? Infinity : roomLeft(g, ashore.at, nat, placed(g, ashore.at, nat).length)));
      if (wave.length) {
        const plan = planLanding(g, wave, ashore.at);
        // (Not where its own forecast says the sea behind the beach could be closed: more men would only share the trap.)
        const warned = !!plan.hold && !plan.hold.open;
        if (!plan.why && plan.risk <= L.risk && !(heedsCard(ashore.at, true) && warned) && holdsAshore(g, nat, ashore.at, wave, followUp(g, nat, quay, wave, ashore.at)) && landCorps(g, wave, ashore.at).ok) {
          landingWatch.tell?.({ nat, to: ashore.at, force: wave, warned, sea: plan.hold?.sea ?? -1, wave: true, taken: true });
          for (const c of wave) { c.hold = false; if (!c.dead) g.flags[`sf:${c.id}`] = 1; }
        }
      }
      return;
    }
  }
  // (With its men ashore on its own side of the ocean and not short, a staff lands nobody else there: the force its
  // forecast asks for and no more. Version 81, ruling 80.)
  if (sea.second && !slot && neighbourAcrossTheWater(g, nat, you) && lodgment(g, nat)) { note({ ashore: lodgment(g, nat)!.at.id }); return; }
  // (The joint crossing, ruling 233(w): where its own corps at the quay are fewer than the force, corps of its
  // computer-run allies standing ready there, with no crossing of their own staff's from that harbour, fill the
  // force up to its size and sail in it, under every test on the whole force. Torch, Sicily and Salerno were
  // Anglo-American landings under one command. Before, two British, two American and one Canadian corps filled
  // Cornwall for a season of 1943 and nobody had the three corps a landing asks.)
  if (ready.length && ready.length < L.force) ready.push(...quayGuests(g, nat, quay, you).slice(0, L.force - ready.length));
  // The test of strength (Version 83; staff.ts, `strengthAsked`): where the usual force would not be expected to
  // hold a beach, a bigger first wave is tried, as many as the ships lift and stand ready at the quay.
  const ask = strengthAsked(g, nat);
  const most = ask === null || !STRENGTH ? L.force : Math.max(L.force, Math.min(ready.length, liftLeft(g, nat), STRENGTH.wave, STACK));
  // (The smallest wave that would hold by itself; failing that the biggest, where it holds with what the ships
  // can bring in after it from the quay.)
  // (Tanks do not go ashore alone against a gunned shore either: infantry from the quay takes the last tank corps'
  // place in the boats, and with none there the wave is not made.)
  const mixed = (r: Region, w: Corps[]): Corps[] | null => {
    if (gunsRule(g) && !w.some(fights)) return null;
    if (!hostileUnits(g, r, nat).length) return w;
    const sent = notTanksAlone(g, w, ready, r);
    return !sent || sent === w ? sent : [...w.slice(0, -1), sent[sent.length - 1]];
  };
  // (No wave is bigger than the shore has room for: an island of the Pacific takes its room and no more, so the
  // force for an atoll is one corps. Rulings 173(b) and 179(s); game.ts shoreRoom. Other ground: as it always was.)
  // (Allies under one plan, the second front by the map, release 2, staff.ts `planBeside`: each reckons the other's
  // first wave ashore beside its own. Null with that rule off, and the test is the staff's own as it always was.)
  const beside = sea.second ? planBeside(g, nat, you) : null;
  const waveFor = (r: Region): Corps[] | null => {
    const pool = fitWave(g, r, nat, ready), top = Math.min(most, shoreRoom(g, r, nat, ready)), low = Math.min(L.force, top);
    if (top < 1) return null;
    const more = beside ? beside(r) : 0;
    for (let k = low; k <= top; k++) {
      const w = mixed(r, pool.slice(0, k));
      if (w && lands(g, r, w) && holdsAshore(g, nat, r, w, more)) return w;
    }
    const w = mixed(r, pool.slice(0, top));
    return w && lands(g, r, w) && holdsAshore(g, nat, r, w, followUp(g, nat, quay, w, r) + more) ? w : null;
  };
  if (sea.second) { oneEye(() => takeAim(g, nat, sfx, quay, ready.slice(0, L.force), L, you, ask === null ? null : waveFor)); eyes.eyes.clear(); }
  const force = ready.slice(0, Math.min(L.force, liftLeft(g, nat)));
  // (Its own country across the water, staff.ts `lostOverSea`: against an enemy who holds ground of the staff's own
  // nation that only ships can reach, the staff does not wait for the second front's whole force. See below.)
  const ours = sea.second && !slot && holdsOurs(g, nat, you);
  const own = ours ? atQuay.slice(0, Math.min(L.force, liftLeft(g, nat))) : [];
  if (force.length < L.force) note(ready.length >= L.force ? { no: 'ships' } : { have: ready.length });
  if (force.length < L.force && !own.length) { why(`${you}: force ${force.length} of ${L.force} at ${quay.name} (ready ${ready.length}, at quay ${atQuay.length}, may leave ${leavesHome(g, nat, quay) ? mayLeave(g, nat) : -1}, lift ${liftLeft(g, nat)})`); return; }
  const went = (k: number): void => { for (const c of force) c.hold = false; g.flags[`st:seaNext:${nat}${sfx}`] = g.turn + k; };
  if (g.turn < (g.flags[`st:seaNext:${nat}${sfx}`] ?? 0)) { if (force.length >= L.force) note({ rest: g.flags[`st:seaNext:${nat}${sfx}`] }); why(`${you}: resting`); return; }
  // The men already ashore come first: while their harbour is still a front, the next lift goes to them.
  const lodged = g.regions[(g.flags[`st:lodged:${nat}${sfx}`] ?? 0) - 1];
  // (Release 2, secondwave.ts: its beach too, for the months it takes ships. Never with that switch off.)
  if (lodged && lodged.ctrl === nat && (lodged.port || beachOpen(g, nat, lodged)) && lodged.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))) {
    let sent = 0;
    for (const c of force) if (c.nat === nat && fits(g, lodged, nat, [c], { rows: placed(g, lodged, nat).length }) && holdsAshore(g, nat, lodged, [c], followUp(g, nat, quay, [c], lodged)) && shipMove(g, c, lodged)) sent++;
    if (sent) { note({ ashore: lodged.id }); went(2); return; }
  }
  // Its own country across the water comes first (staff.ts `lostOverSea`; the campaign playtest's find of 22 December
  // 2026: one Irish division held Ulster for five years against a Britain that asked itself for three corps at the
  // quay before it would cross anywhere). The fewest of the corps ready at the quay that will do go for it, the
  // month they are ready, with no dice: one corps where one has the staff's odds on the beach (open.json,
  // 'descent'), is not outnumbered by the army within a march of it and passes its test of strength; failing one,
  // two, up to the force. Every test of a landing stands: the crossing's risk, the forecast of the sea behind the
  // beach, the tanks that do not go ashore alone. The floor at home is not asked: the ground is home.
  if (ours) {
    const eye = eyeOf(g, nat);
    for (const r of g.regions) {
      if (r.ctrl !== you || !r.port || !lostOverSea(g, nat, r)) continue;
      for (let k = 1; k <= own.length; k++) {
        const w = mixed(r, own.slice(0, k));
        if (!w) continue;
        const plan = planLanding(g, w, r);
        if (plan.why || plan.risk > L.risk) continue;
        const warned = !!plan.hold && !plan.hold.open;
        if (heedsCard(r) && warned) break;
        if (plan.defended && (!plan.assess || oddsAs(g, nat, plan.assess.odds, r) < L.odds)) continue;
        if (nearShore(g, nat, r, eye) > L.near * w.reduce((t, c) => t + c.divs * c.str, 0)) continue;
        if (!holdsAshore(g, nat, r, w) && !(k === own.length && holdsAshore(g, nat, r, w, followUp(g, nat, quay, w, r)))) continue;
        const res = landCorps(g, w, r);
        if (!res.ok) continue;
        for (const c of w) c.hold = false;
        landingWatch.tell?.({ nat, to: r, force: w, warned, sea: plan.hold?.sea ?? -1, wave: false, taken: !!res.taken });
        went(L.every);
        delete g.flags[`st:aim:${nat}${sfx}`];
        delete g.flags[`st:more:${nat}${sfx}`];
        delete g.flags[`st:moreFrom:${nat}${sfx}`];
        if (res.taken) {
          g.flags[`st:lodged:${nat}${sfx}`] = r.id + 1;
          for (const c of w) if (!c.dead) g.flags[`sf:${c.id}`] = 1;
        }
        return;
      }
    }
    // (With fewer at the quay than the second front's force there is nothing else to try this month.)
    if (force.length < L.force) return;
  }
  // (Against an enemy on the staff's own side of the ocean nobody waits for a day to be picked: he is attacked the
  // month the force stands ready. Version 81. Nor against one who holds ground of the staff's own country.)
  // (Nor does a staff that sees an opening on him across the sea throw dice for its landing: Countries take their
  // chance, release 2, staff.ts `seaChance`. Null with that switch off.)
  const chance = sea.second && !ours && !neighbourAcrossTheWater(g, nat, you) ? seaChance(g, nat, you, slot ? quay.seas : undefined) : null;
  // (Nor one whose plan for a second front against him has stood the months it takes it to mount a landing: the
  // second front by the map, release 2, staff.ts `planGo`. False with that switch off.)
  const atOnce = sea.second && (neighbourAcrossTheWater(g, nat, you) || ours || !!chance || planGo(g, nat, you));
  const diced = !atOnce && hashString(`descent:${g.seed}:${g.turn}:${nat}${sfx}`) / 4294967296 >= L.chance;
  if (diced && !day) { note(); why(`${you}: dice`); return; }
  let best: Region | null = null, bv = 0, bw = false, bz = -1, bf = force, weak = false, weakMain = false;
  // (An island taken whole, or a colony overseas: the lesser prize beside a beach on a mainland.)
  const lesser = (r: Region): boolean => r.nb.length === 0 || !!r.overseas;
  // (An island of the Pacific with room for fewer corps than the force is reckoned for as many of the force as it has
  // room for, the first of it as it stands: the staff does not pass an atoll by because its force is three corps.)
  const forceFor = (r: Region): Corps[] => shoreWave(g, r, nat, force).wave;
  const shores = landingTargets(g, force);
  if (farOn(g)) {
    for (const r of g.regions) { const f = forceFor(r); if (f !== force && f.length && r.seas.length > 0 && whyNotLand(g, f, r) === null) shores.push(r); }
    shores.sort((a, b) => a.id - b.id);
  }
  // (The enemy under your fog, release 2: the beaches are weighed on what this staff knows of them.)
  eyes.eyes.clear();
  const eye = oneEye(() => eyeOf(g, nat));
  const no: Record<string, string[]> = {};
  const not = (k: string, r: Region): void => { (no[k] ??= []).push(r.name); };
  for (const r of shores) {
    const part = forceFor(r), men = part.reduce((s, c) => s + c.divs * c.str, 0);
    // (Conquerors keep sailing: a conqueror's army abroad takes any enemy's harbour, not only its chosen enemy's.)
    if (!r.port || (r.ctrl !== you && !(sailing && !!r.ctrl && atWar(g, nat, r.ctrl)))) continue;
    if (railing && strongAt(r)) { not('too strong', r); continue; }
    // (The dice said no and the list picked the day: the list's shore of this month and no other.)
    if (diced && !opensNow(g, nat, r)) continue;
    // (A staff with history's list of shores opens its second front on those and nowhere else. A shore of the list
    // whose month comes within the lead is reckoned through like any other and not landed on: where only its
    // strength stands in the way the staff builds up for it beforehand. Ruling 233(q).)
    const soon = sea.second && opensSoon(g, nat, r);
    if (sea.second && ((!soon && !opensOn(g, nat, r)) || !builtUp(g, nat, r))) { not(!soon && !opensOn(g, nat, r) ? 'shut' : 'build-up', r); continue; }
    // (An ally's corps in the force goes only where its own staff's list lets it follow an ally ashore.)
    if (part.some((c) => c.nat !== nat && !joinsOn(g, c.nat, r, nat))) { not('guest', r); continue; }
    // (The history dial: by the book no second front is opened on a shore before history's first landing there.)
    if (!soon && !shoreOpen(g, r.owner, !!r.overseas, r.name, pacificGround(g, r), earlyOn(g, nat, r))) { not('dial', r); continue; }
    const plan = planLanding(g, part, r);
    if (plan.why || plan.risk > L.risk) { not(plan.why ? 'cannot' : 'risk', r); continue; }
    // A staff heeds its own forecast, the one a player reads on the landing card: it puts nobody on a beach where
    // the sea behind could be closed and the force cut off from its supplies. (Except to take a whole island.)
    const warned = !!plan.hold && !plan.hold.open;
    if (heedsCard(r) && warned) { not('sea behind', r); continue; }
    if (plan.defended && (!plan.assess || oddsAs(g, nat, plan.assess.odds, r) < L.odds)) { not('odds', r); continue; }
    // The army within a march of the beach.
    const near = nearShore(g, nat, r, eye);
    if (near > L.near * men) { not('army near', r); continue; }
    // And it sails only with a force it expects to be still ashore three months on: the usual one, or a bigger wave.
    const wave = oneEye(() => waveFor(r));
    if (!wave) { weak = true; if (!lesser(r)) weakMain = true; not('strength', r); tooStrong.push(r); continue; }
    if (soon) { not('soon', r); continue; }
    const v = (2 + r.vp + r.fac + (r.cap ? 6 : 0) + (r.owner !== you ? 2 : 0)) * (shoreHeld(eye, r, plan.defended) ? 1 : 1.5) - 10 * plan.risk - 0.2 * near;
    if (!best || v > bv) { best = r; bv = v; bw = warned; bz = plan.hold?.sea ?? -1; bf = wave; }
  }
  // (Where only its strength stood in the way it builds up and waits: the quay is filled, and the shipping desk
  // builds the ships to lift what stands there. staff.ts, the staging of the quay.)
  // And a beach on a mainland comes before an island or a colony that passes: for as long as it would rest after
  // a landing ('every' months) the staff builds up for the mainland sooner than spend its force on the lesser prize.
  // (Where a test refused the list's shore in its month, the dice are back the month after, as before.)
  const told = (): string => Object.entries(no).map(([k, v]) => `${k} ${v.length} (${v.slice(0, 4).join(', ')})`).join('; ');
  // (The last test its best beach failed, for an ally of the player's to tell him: the tests stand above in this order.)
  if (!best || (weakMain && lesser(best))) note({ no: ['soon', 'strength', 'army near', 'odds', 'sea behind', 'risk', 'cannot', 'build-up', 'guest', 'dial', 'shut'].find((k) => no[k]) ?? 'reach' });
  if (diced && !best) { why(`${you}: dice, no beach of the day`); return; }
  const since = `st:moreFrom:${nat}${sfx}`;
  if ((g.flags[`st:more:${nat}${sfx}`] ?? 0) < g.turn - 2) delete g.flags[since];
  const waits = !!best && weakMain && lesser(best) && g.turn - (g.flags[since] ?? g.turn) < L.every;
  if (weak && (!best || waits)) { g.flags[`st:more:${nat}${sfx}`] = g.turn; g.flags[since] ??= g.turn; }
  // (Conquerors keep sailing: a quay with no beach in reach, or one that has built up 'keep' months for a strength it
  // never had, is passed over for 'sail.barren' months, and staff.ts `abroad` names another.)
  // (Conquerors bring up their armies: the verdict on a beach comes the month the whole wave of the test stood ready
  // and none passed. A beach where even that wave, with all the ships could bring in after it, has less than
  // 'rail.hopeless' of a chance by the staff's own reckoning is noted, and no quay weighs it for 'sail.barren'
  // months; where every beach refused for strength is such a one, the quay is given up that month. A beach refused
  // by less is waited for as before: next month's force, ships or enemy may turn it. (A verdict on every refusal
  // was tried: at the stall four late wars ended within half a point of this one, so the narrower rule is kept.)
  let verdict = false;
  if (railing && weak && !best && STRENGTH && ready.length >= Math.min(STRENGTH.wave, STACK)) {
    let open = 0;
    for (const r of tooStrong) {
      const w = mixed(r, fitWave(g, r, nat, ready).slice(0, Math.min(STRENGTH.wave, STACK, shoreRoom(g, r, nat, ready))));
      const chance = w && w.length ? chanceAshore(g, nat, r, w, followUp(g, nat, quay, w, r) + (beside ? beside(r) : 0)) : 1;
      if (chance < FARQUAY.rail.hopeless) g.flags[`st:strong:${nat}:${r.id}`] = g.turn; else open++;
    }
    verdict = tooStrong.length > 0 && !open;
  }
  if (sailing && !best && (!weak || verdict || g.turn - (g.flags[since] ?? g.turn) >= FARQUAY.keep)) g.flags[`st:barren:${nat}:${quay.id}`] = g.turn;
  if (!best || waits) { why(`${you}: ${best ? 'waits for the mainland' : 'no beach'} from ${quay.name}: ${told() || 'none in reach'}`); return; }
  const res = landCorps(g, bf, best);
  if (!res.ok) { note({ no: 'cannot' }); why(`${you}: landing refused at ${best.name}`); return; }
  if (tells) noteSea(g, nat, slot, null);
  for (const c of bf) c.hold = false;
  landingWatch.tell?.({ nat, to: best, force: bf, warned: bw, sea: bz, wave: false, taken: !!res.taken });
  if (chance) openingLanded(g, nat, chance, best.id);
  went(L.every);
  delete g.flags[`st:aim:${nat}${sfx}`];
  delete g.flags[`st:more:${nat}${sfx}`];
  delete g.flags[since];
  if (res.taken) {
    g.flags[`st:lodged:${nat}${sfx}`] = best.id + 1;
    if (sea.second) for (const c of bf) if (!c.dead) g.flags[`sf:${c.id}`] = 1;
  }
  // (Conquerors keep sailing: the quay that has just sent its force is passed over for 'sail.rest' months, and the
  // staff names the next harbour where a force stands, staff.ts `abroad`; unless its men ashore face an army and
  // are short, for then this quay feeds them.)
  if (sailing && !(res.taken && sea.second && lodgment(g, nat, slot)?.short)) g.flags[`st:barren:${nat}:${quay.id}`] = g.turn - FARQUAY.sail.barren + FARQUAY.sail.rest + 1;
}

/**
 * The army sent across the ocean (the wider world; world.json 'overseas', staff.ts `oceanRuns`). A computer-run
 * country an ocean away from every enemy ships the corps it raises to a harbour of its own side's on the far shore:
 * each ocean's run has a share of the month's shipping, banked while there is nothing to carry or no ship free, and
 * a guard of so many field corps never leaves home. First, though, the corps already across that stand idle on the
 * far shore go on by sea to a second front their side is fighting on, into its harbours: no beach is stormed for
 * that. Then the month's sailings from home, the best corps first, to that front's harbours or, when they are full or
 * the way to them too dangerous, to the harbour where the army is built up; and the next to sail are brought to the quay by
 * rail. It runs after the month's landings (`descent`), which have first call on the ships.
 */
export function ferry(g: Game, nat: string): void {
  const O = overseasOf(g, nat);
  if (!O) return;
  const n = g.nations[nat];
  const fit = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !c.airborne && !c.town && c.joint === undefined && c.supplied && c.str >= 0.7 && c.ap >= c.apMax && !onFront(c);
  const byWorth = (a: Corps, b: Corps): number => atkPower(g, b) - atkPower(g, a) || a.id - b.id;
  const went = (c: Corps): void => { c.hold = false; g.flags[`sf:${c.id}`] = 1; };
  // No corps is shipped to a full harbour, or over a crossing too dangerous for its staff ('risk'). A hop over a
  // narrow sea (no further than a landing can go) into a harbour its side already holds is a reinforcement and not
  // a venture: it has a ceiling of its own ('hop').
  const sails = (c: Corps, p: Region): boolean => {
    if (!fits(g, p, nat, [c], { rows: placed(g, p, nat).length })) return false;
    const path = seaPath(g, nat, g.regions[c.reg], p);
    if (!path) return false;
    const limit = path.length <= NAVY.landing.range ? Math.max(O.risk, O.hop ?? 0) : O.risk;
    return crossingRisk(g, nat, path) <= limit && shipMove(g, c, p);
  };
  // The test of strength (Version 83, the design director's rulings 92 and 94): no corps is shipped into a harbour
  // where, against what the enemy can bring there within three months, the men of its side there would not be
  // expected to hold with it and with those the ships can bring in after it. One refused at a harbour of the front
  // is put into a harbour farther back on the same ground, out of his reach, and marches up.
  let refused = false;
  const goes = (c: Corps, p: Region, from: Region, most?: number): boolean => {
    if (!holdsAshore(g, nat, p, [c], followUp(g, nat, from, [c], p, most))) { refused = true; return false; }
    return sails(c, p);
  };
  // The far shore: idle corps go on to a front their side holds beyond a narrow sea. Into the harbours of a
  // landing first; after those, of the harbours its side holds near the enemy, the one the fewest seas away.
  const front = frontAshore(g, nat);
  const order = new Map<number, Region[]>();
  const portsFor = (c: Corps): Region[] => {
    if (!front) return [];
    let ports = order.get(c.reg);
    if (!ports) {
      // (One search from the harbour it stands in for them all: a sea reading.)
      const far = seaReading(g, () => new Map(front.ports.slice(front.lodged).map((p) => [p.id, seaPath(g, nat, g.regions[c.reg], p)?.length ?? Infinity])));
      // (For America and Canada the main front first: a harbour in France or the Low Countries before any other, ruling 98(e).)
      ports = mainFirst(nat, [...front.ports.slice(0, front.lodged), ...front.ports.slice(front.lodged).sort((a, b) => far.get(a.id)! - far.get(b.id)!)]);
      order.set(c.reg, ports);
    }
    return ports;
  };
  if (front) {
    // (A corps the staff keeps for a hop is not sent on: one the ships brought up for a shore, or one standing on the
    // quay a shore is named from this month. pacific.ts `hopAims`; none with the far side off.)
    const hopQuays = new Set(hopAims(g, nat).map((a) => a.from.id));
    for (const c of g.corps.filter(fit).sort(byWorth)) {
      if (liftLeft(g, nat) < 1) break;
      const here = g.regions[c.reg];
      if (here.owner === nat || !here.port || front.ground[here.id] || !allied(g, nat, here.ctrl)) continue;
      if (hopQuays.has(here.id) || g.flags[`st:hopUp:${c.id}`] !== undefined) continue;
      // One with the enemy next to it has a front of its own already.
      if (here.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))) continue;
      // It goes on over a narrow sea, never back across the ocean: a harbour beside an enemy on the other shore (an
      // ally's colony next to an Axis Brazil) is no place to feed the army in a corps at a time (Version 78).
      refused = false;
      // (Nor off the Pacific's lane, or on to the Pacific's ground from anywhere else: ruling 190, pacific.ts `laneOn`.)
      const onward = (p: Region): boolean => beyondEurope(p) === beyondEurope(here) && laneOn(g, nat, here, p) && goes(c, p, here);
      if (portsFor(c).some(onward)) went(c);
      else if (refused && front.rear.some(onward)) went(c);
    }
  }
  const home = (): Corps[] => g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && g.regions[c.reg].owner === nat && !g.regions[c.reg].overseas);
  // The force for an enemy on its own side of the ocean is no part of the army that sails: the corps at that quay, up
  // to the landing force, stay there (Version 81).
  const door = doorQuay(g, nat);
  // (The formation a run of the Pacific's names is that run's, never the door's: ruling 190, point 5. None with the far side off.)
  const reserved = new Set(oceanShares(g, nat, O).filter(([o, s]) => s > 0 && o !== 'atlantic').map(([o]) => firstOnRun(o)).filter((x): x is string => !!x));
  const free = (c: Corps): boolean => !c.elite || !reserved.has(c.elite);
  if (door) {
    const want = seaFoe(g, nat)?.L.force ?? 0;
    const kept = door.units.filter((x) => x.nat === nat && !x.dead && x.kind !== 'fort' && x.kind !== 'eng' && free(x)).sort(byWorth).slice(0, want);
    for (const u of kept) massed.add(u.id);
    // And it has first call on the army at home: before any corps is brought down to the ocean quay, the infantry
    // it still wants comes to its own quay by rail (never a corps that stands alone in a harbour on the coast watch).
    const watch = coastWatch(g, nat);
    const lone = (c: Corps): boolean => g.regions[c.reg].name in watch && g.regions[c.reg].units.filter((u) => u.nat === nat && u.kind !== 'fort').length < 2;
    const pool = home().filter((c) => c.kind === 'inf' && !c.hold && c.reg !== door.id && !c.airborne && !c.town && c.joint === undefined && c.str >= 0.6 && c.ap >= 4 && !massed.has(c.id) && !lentOut(g, c) && free(c)).sort(byWorth);
    let have = kept.length;
    for (const c of pool) {
      if (have >= want) break;
      if (!fits(g, door, nat, [c], { rows: placed(g, door, nat).length })) { if (islandOf(g, door)) continue; break; }
      if (!lone(c) && railToward(g, c, door)) { massed.add(c.id); have++; }
    }
  }
  // The ocean runs. (Ruling 190, point 5: the special formation a run of the Pacific's names sails on that run
  // before any other corps, and on no other run while that one is worked: the Marines. None with the far side off.)
  // (Release 2, twooceans.ts, behind its switch: the run whose ships have waited longest has the first call on the next corps.)
  const runs = twoOceansOn(g) ? longestWaiting(g, nat, oceanRuns(g, nat)) : oceanRuns(g, nat);
  const leads = new Set(runs.map((r) => firstOnRun(r.ocean)).filter((x): x is string => !!x));
  const quays = new Set(runs.map((r) => r.from.id));
  for (const run of runs) {
    const key = `fy:${nat}:${run.ocean}`, at = `fyAt:${nat}:${run.ocean}`;
    if (g.flags[at] !== g.turn) { g.flags[at] = g.turn; g.flags[key] = Math.min(O.bank, (g.flags[key] ?? 0) + run.share * n.sealift); }
    let spare = home().length - O.guard;
    // (An expeditionary force of history's size: no more than 'most' of its field corps are kept across the ocean.)
    let more = O.most === undefined ? Infinity : O.most - g.corps.reduce((s, c) => s + (c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !beyondEurope(c.reg) ? 1 : 0), 0);
    const lead = firstOnRun(run.ocean);
    const theirs = (c: Corps): boolean => !lead && !!c.elite && leads.has(c.elite);
    const inOrder = lead ? (a: Corps, b: Corps): number => Number(b.elite === lead) - Number(a.elite === lead) || byWorth(a, b) : byWorth;
    for (const c of run.from.units.filter((u) => fit(u) && !u.hold && !(door && massed.has(u.id)) && !theirs(u)).sort(inOrder)) {
      if (spare <= 0 || more <= 0 || (g.flags[key] ?? 0) < 1 || liftLeft(g, nat) < 1) break;
      // (The harbours of a front first; where the test of strength refused one of them, a harbour farther back on its
      // ground; then the harbour where the army is built up.)
      const carried = Math.ceil(((STRENGTH?.months ?? 3) - 1) * run.share * n.sealift);
      const put = (ps: Region[]): Region | undefined => ps.find((p) => goes(c, p, run.from, carried));
      refused = false;
      const to = put(mainFirst(nat, run.to.slice(0, run.ahead))) ?? (refused ? put(run.rear) : undefined) ?? put(run.to.slice(run.ahead));
      if (!to) break;
      g.flags[key] -= 1;
      spare--;
      more--;
      went(c);
      // The first to cross is news for everyone; after that, for the player whose war they have come to. (Only a crossing
      // of the Atlantic sends the fleet after the army, `follow`: one to the Pacific's lane marks itself apart.)
      const first = !g.flags[`fy:first:${nat}`] && !g.flags[`fy:pac:${nat}`];
      g.flags[run.ocean === 'atlantic' ? `fy:first:${nat}` : `fy:pac:${nat}`] = 1;
      if (first) headline(g, 'event', `The first ${n.adj} troops to cross the ocean come ashore at ${to.name}: ${c.name}. More will follow as fast as the ships can carry them.`, nat, to.id);
      else if (g.human !== null && (allied(g, g.human, nat) || atWar(g, g.human, nat)) && allied(g, g.human, to.ctrl)) headline(g, 'info', `${c.name} of the ${n.adj} army has landed at ${to.name}.`, nat, to.id);
    }
    // The next to sail come down to the quay: as many as the run will carry in the next two months, and never the guard.
    // (A corps of another run's own formation is not this quay's: it is neither counted nor kept here, and its own
    // run brings it to its quay. The formation a run of the Pacific's names comes down first, whoever already stands
    // on the quay, until one of it is there: ruling 190, point 5.)
    const want = Math.min(spare, Math.ceil(2 * run.share * n.sealift));
    // (Release 2, twooceans.ts: nor a beaten garrison's remnant, which no ship will carry. None with the switch off.)
    let have = run.from.units.filter((u) => u.nat === nat && !u.dead && !u.hold && u.kind !== 'fort' && u.kind !== 'eng' && !theirs(u) && !remnant(g, u)).length;
    for (const u of run.from.units) if (u.nat === nat && !u.hold && !theirs(u)) massed.add(u.id);
    let lacks = !!lead && !run.from.units.some((u) => u.nat === nat && !u.dead && u.elite === lead);
    if (have >= want && !lacks) continue;
    // (Nor is a corps taken from another run's quay, but for this run's own formation: one run's corps are not the other's.)
    const pool = home().filter((c) => !c.hold && c.reg !== run.from.id && (!quays.has(c.reg) || (!!lead && c.elite === lead)) && !c.airborne && !c.town && c.joint === undefined && c.str >= 0.6 && c.ap >= 4 && !massed.has(c.id) && !lentOut(g, c) && !theirs(c)).sort(inOrder);
    for (const c of pool) {
      if (have >= want && !(lacks && c.elite === lead)) break;
      if (!fits(g, run.from, nat, [c], { rows: placed(g, run.from, nat).length })) { if (islandOf(g, run.from)) continue; break; }
      if (railToward(g, c, run.from) && c.reg === run.from.id) { massed.add(c.id); have++; if (c.elite === lead) lacks = false; }
    }
  }
  if (g.flags[`fy:first:${nat}`]) follow(g, nat, O);
}

/**
 * The army of a war that is won sails on to the next (release 2, nextwar.ts; nothing with that switch off). Once a
 * staff that works two oceans has no enemy left across one of them, the corps standing idle over there put to sea for
 * the harbours its run on the other ocean fills, up to `most` of them on the troopships it has free this month, and
 * land months later by the arrival rows' own code (game.ts, putToSea and landVoyages). A corps inland is brought to
 * the nearest harbour with an open sea by rail. Returns how many sailed.
 */
function toTheNextWar(g: Game, nat: string, most: number): number {
  const won = most > 0 && liftLeft(g, nat) >= 1 ? wonOcean(g, nat) : null;
  if (!won) return 0;
  const idle = idleOver(g, nat, won).filter((c) => !c.airborne && c.ap >= c.apMax && !lentOut(g, c) && !onFront(c));
  if (!idle.length) return 0;
  // (The harbours of the other ocean's run: a front's first, then where its army is built up. Each takes what it has
  // room for, those already at sea for it counted.)
  const to = oceanRuns(g, nat).filter((r) => (r.ocean === 'atlantic') !== (won === 'atlantic')).flatMap((r) => r.to);
  const room = new Map(to.map((p) => [p.id, roomLeft(g, p, nat) - voyagesOf(g, nat).filter((v) => v.to === p.id).length]));
  const open = (r: Region): boolean => r.port && r.seas.some((z) => !closedTo(g, z, nat));
  let sent = 0, down = 0;
  for (const c of idle) {
    if (sent >= most || liftLeft(g, nat) < 1) break;
    const here = g.regions[c.reg];
    if (!open(here)) {
      // By rail to the harbour the fewest marches away, as many a month as could sail the next.
      if (down >= NEXTWAR.most) continue;
      const d = hops(g, here.id, (r) => allied(g, nat, r.ctrl));
      let quay: Region | null = null;
      for (const r of g.regions) if (d[r.id] > 0 && open(r) && allied(g, nat, r.ctrl) && hasRoom(g, r, c) && (!quay || d[r.id] < d[quay.id])) quay = r;
      if (quay && railToward(g, c, quay)) down++;
      continue;
    }
    const p = to.find((x) => (room.get(x.id) ?? 0) >= 1 && holdsAshore(g, nat, x, [c]));
    if (!p) break;
    c.hold = false;
    putToSea(g, c, p, NEXTWAR.months);
    useLift(g, nat);
    room.set(p.id, room.get(p.id)! - 1);
    sent++;
    if (g.flags[`nw:${nat}`]) continue;
    // (The first to go is news for everyone, as the first to cross an ocean was.)
    g.flags[`nw:${nat}`] = g.turn;
    const n = g.nations[nat];
    headline(g, 'event', `With the war in ${won === 'atlantic' ? 'Europe' : 'the Pacific'} won, ${n.adj} armies there board ship for ${won === 'atlantic' ? 'the Pacific' : 'Europe'}.`, nat, here.id);
    // (And a player still at war with that country gets a warning of his own, on the month's card: nextwar.ts.)
    if (g.human && g.human !== nat && atWar(g, nat, g.human)) warning(g, 'An army is on its way', nextWarWarns(g, nat, won, idle), g.human, undefined, nat);
  }
  return sent;
}

/**
 * The army sent to the Middle East (ruling 229, part 1; middle-east.json, middleeast.ts). At the looser stops of the
 * history dial a computer-run Britain sails its spare field corps from home to the first harbour of Egypt its side
 * holds, the best first, by the sailing every staff's corps take, while the desert's threat outweighs home's: the
 * desert is short of men against the enemy at its edge, and shorter than home is against what can really cross the
 * Channel. The floor at home binds every corps that goes, the sealift caps how many go in a month, and no corps sails
 * over a crossing too dangerous for its staff ('risk') or by a sea the rule does not name ('by'). Those not yet in a
 * harbour from which the way is open are brought to the best one by rail. Where no harbour at home has a way open
 * to the theatre (the Mediterranean too dangerous for the troopships), the staff sends its spare corps round the
 * Cape instead: put to sea from home, with no loss on the way, they land 'cape' months later by the arrival rows'
 * own code (game.ts, putToSea and landVoyages; the design director's b460). The floor, the weighing and the sealift
 * bind them as they bind a sailing; a corps already at sea for the theatre counts in the weighing as on its way.
 * It runs after the month's landings (`descent`), which have first call on the ships.
 */
function reinforce(g: Game, nat: string): void {
  const R = reinforceRules(g, nat);
  const n = g.nations[nat];
  if (!R || !n.alive || !n.atWar.length || liftLeft(g, nat) < 1) return;
  const k = THEATRE_ENTRIES.findIndex((e) => e[0] === R.theatre);
  if (k < 0) return;
  const ground = theatreRegions(g)[k];
  const ports = R.to.map((nm) => g.byName[nm]).filter((r): r is Region => !!r);
  const by = new Set(R.by.map((nm) => g.seas.findIndex((z) => z.name === nm || z.key === nm)).filter((z) => z >= 0));
  // (Corps already at sea for that front, on their way.)
  const coming = (): number => voyagesOf(g, nat).reduce((s, v) => s + (ports.some((p) => p.id === v.to) ? v.corps.divs * v.corps.str : 0), 0);
  // Still short there, and shorter than at home: the harbours of that front its side holds, or none.
  const short = (): Region[] => {
    const f = theatreFront(g, nat, ground, ports);
    if (!f) return [];
    const want = R.cover * f.threat - f.held - coming();
    if (want <= 0) return [];
    const h = homeThreat(g, nat, R.waves);
    return want > R.cover * h.threat - h.held ? ports.filter((p) => f.on.has(p.id)) : [];
  };
  let to = short();
  if (!to.length) return;
  // The way by sea from a harbour at home: by the seas the rule names, and not too dangerous.
  const way = (from: Region, p: Region): boolean => {
    const path = seaPath(g, nat, from, p);
    return !!path && (!by.size || path.every((z) => by.has(z))) && crossingRisk(g, nat, path) <= R.risk;
  };
  const room = (p: Region, c: Corps): boolean => fits(g, p, nat, [c], { rows: placed(g, p, nat).length });
  // Never the corps the staff keeps at its quay for a landing, nor the one that stands alone in a harbour on the coast watch.
  const quay = g.turn - (g.flags[`st:quayAt:${nat}`] ?? -99) < 6 ? (g.flags[`st:quay:${nat}`] ?? 0) - 1 : -1;
  const watch = coastWatch(g, nat);
  const lone = (c: Corps): boolean => g.regions[c.reg].name in watch && g.regions[c.reg].units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort').length < 2;
  const pool = g.corps
    .filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !c.hold && !c.airborne && !c.town && c.joint === undefined && c.supplied && c.str >= 0.7 && c.ap >= c.apMax && !onFront(c))
    .filter((c) => homeland(g.regions[c.reg], nat) && c.reg !== quay && !lone(c) && !lentOut(g, c))
    .sort((a, b) => atkPower(g, b) - atkPower(g, a) || a.id - b.id);
  // No harbour at home with a way open to the theatre: round the Cape (b460). Only while a harbour at home still
  // opens on a sea its ships can use: a homeland whose own waters are shut, or whose harbours are all lost, sends
  // nobody. (The two months at sea take in the journey to the quay.)
  const harbours = g.regions.filter((r) => homeland(r, nat) && r.port && r.ctrl === nat);
  const sails = harbours.some((r) => r.seas.some((z) => !closedTo(g, z, nat)));
  if (R.cape > 0 && sails && !to.some((p) => harbours.some((r) => way(r, p)))) {
    for (const c of pool) {
      if (!to.length || mayLeave(g, nat) < 1 || liftLeft(g, nat) < 1) break;
      // (Looked at again for each: the one the corps before it leaves alone on the coast watch stays.)
      if (lone(c)) continue;
      putToSea(g, c, to[0], R.cape);
      useLift(g, nat);
      to = short();
    }
    return;
  }
  const waiting: Corps[] = [];
  for (const c of pool) {
    if (!to.length || mayLeave(g, nat) < 1 || liftLeft(g, nat) < 1) break;
    if (lone(c)) continue;
    const here = g.regions[c.reg];
    const dest = here.port ? to.find((p) => room(p, c) && way(here, p) && shipMove(g, c, p)) : undefined;
    if (!dest) { waiting.push(c); continue; }
    if (g.human !== null && (allied(g, g.human, nat) || atWar(g, g.human, nat)) && allied(g, g.human, dest.ctrl)) headline(g, 'info', `${c.name} of the ${n.adj} army has landed at ${dest.name}.`, nat, dest.id);
    to = short();
  }
  // The next to sail are brought by rail to the best harbour at home for the way: as many as the ships could take next month.
  // (No corps at hand: the harbour asked for room for a division, the design director, 00:20Z, 27 November 2026, D6.)
  const dest = to.find((p) => roomForDivision(g, p, nat, placed(g, p, nat).length));
  if (!dest || !waiting.length) return;
  const home = g.regions.filter((r) => homeland(r, nat) && r.port && r.ctrl === nat && way(r, dest));
  if (!home.length) return;
  const risk = (r: Region): number => crossingRisk(g, nat, seaPath(g, nat, r, dest)!);
  const best = home.sort((a, b) => risk(a) - risk(b) || a.id - b.id)[0];
  let have = best.units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort' && u.kind !== 'eng' && !u.hold).length;
  const want = Math.min(mayLeave(g, nat), n.sealift);
  for (const c of waiting) {
    if (have >= want) break;
    if (!fits(g, best, nat, [c], { rows: placed(g, best, nat).length })) { if (islandOf(g, best)) continue; break; }
    if (c.reg !== best.id && railToward(g, c, best) && c.reg === best.id) have++;
  }
}

/**
 * Help for a threatened colony (release 2, colonyhelp.ts behind its switch; nothing with it off). Where ground of the
 * country's own overseas is short of men against an enemy who has come by land, its staff ships corps that fight to
 * the harbour behind it, infantry first and tanks last, until the shortage is made good. They come from an army
 * overseas that has nobody left to fight, as long as that army keeps its guard and the force at its quay for a
 * landing; and from home, as long as home keeps what covers a landing an enemy could really make there, and only while
 * the staff plans no landing of its own across the water. A corps sails the way every staff's corps does, leg by leg
 * where it is long (`shipMove`), never by a way too dangerous, and never to a harbour the men there would not hold
 * with it. The next to sail come down by rail to the nearest harbour the way there starts from. It runs after every
 * other sailing of the month.
 */
function helpColonies(g: Game, nat: string): void {
  const n = g.nations[nat];
  if (!colonyHelpOn(g) || nat === g.human || !n.alive || !n.atWar.length) return;
  forgetSent(g, nat);
  if (liftLeft(g, nat) < 1) return;
  const eye = eyeOf(g, nat), C = COLONYHELP;
  // (The corps of an army overseas are on hold for the main plan's month alone, ai.ts `abroad`: free men all the same.)
  const fronts = frontsOf(g, nat, eye, abroad);
  const short = (): Plea[] => frontsOf(g, nat, eye, abroad).filter((p) => p.short > 0);
  let pleas = fronts.filter((p) => p.short > 0);
  if (!pleas.length) return;
  const field = (c: Corps): boolean => c.nat === nat && !c.dead && fights(c) && (!c.hold || abroad.has(c.id)) && c.str >= C.fit;
  const atHome = (): number => g.corps.filter((c) => field(c) && homeland(g.regions[c.reg], nat)).length;
  // (While its staff plans a landing across the water, home sends nobody: what stands there is that force's.)
  const homeGives = C.plan === 1 || !n.atWar.some((e) => planOn(g, nat, e));
  const guard = homeGuard(g, nat);
  // Never the force at a quay named for a landing, nor the corps that stands alone in a harbour on the coast watch.
  // (An army overseas names its quay in most months and a beach in few: only while a beach is named is the force
  // at that quay a landing's. In one saved war five British divisions stood nine months at Tripoli's quay for one
  // landing on Rhodes.)
  const named = (key: string, months: number): number => (g.turn - (g.flags[`st:quayAt:${nat}${key}`] ?? -99) < months ? (g.flags[`st:quay:${nat}${key}`] ?? 0) - 1 : -1);
  const quay = named('', 6), quayAbroad = (g.flags[`st:aim:${nat}:o`] ?? 0) > 0 ? named(':o', 3) : -1;
  const watch = coastWatch(g, nat);
  const lone = (c: Corps): boolean => g.regions[c.reg].name in watch && g.regions[c.reg].units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort').length < 2;
  const onAFront = (c: Corps): number => Number(fronts.some((p) => p.ground.has(c.reg)));
  const quiet = (r: Region): boolean => homeland(r, nat) || (!!r.overseas && allied(g, nat, r.ctrl) && !hostileUnits(g, r, nat).length && !r.nb.some((j) => atWar(g, nat, g.regions[j].ctrl)));
  const pool = g.corps
    .filter((c) => field(c) && !c.airborne && !c.town && c.joint === undefined && c.sail === undefined && c.supplied && c.ap >= c.apMax && !onFront(c) && quiet(g.regions[c.reg]) && c.reg !== quay && c.reg !== quayAbroad && !massed.has(c.id) && !lentOut(g, c) && !colonyKept?.has(c.id))
    // (An army with nobody left to fight gives before a front this rule looks after gives of its surplus.)
    .sort((a, b) => onAFront(a) - onAFront(b) || Number(KIND[a.kind].mobile) - Number(KIND[b.kind].mobile) || atkPower(g, b) - atkPower(g, a) || a.id - b.id);
  const why = (c: Corps, w: string): void => colonyHelpWatch.tell?.({ turn: g.turn, nat, what: 'why', to: pleas[0]?.ports[0].name ?? '', from: g.regions[c.reg].name, corps: c.name, plea: pleas[0], why: w });
  // (For whoever listens: why a corps overseas that fights is not even asked.)
  if (colonyHelpWatch.tell) for (const c of g.corps) {
    if (c.nat !== nat || c.dead || !fights(c) || c.reg < 0 || homeland(g.regions[c.reg], nat) || pool.includes(c)) continue;
    const r = g.regions[c.reg];
    why(c, c.hold && !abroad.has(c.id) ? 'told to hold' : c.str < C.fit ? 'worn' : !quiet(r) ? 'an enemy next door' : onFront(c) ? 'in the line' : c.reg === quay || c.reg === quayAbroad ? 'at the quay of a landing' : colonyKept?.has(c.id) ? 'shipped here by this rule' : massed.has(c.id) ? 'gathered for something else' : !c.supplied ? 'unsupplied' : c.ap < c.apMax ? 'has moved' : 'other');
  }
  if (!pool.length) return;
  const way = (from: Region, p: Region): number => { const path = seaPath(g, nat, from, p); return path && crossingRisk(g, nat, path) <= C.risk ? path.length : Infinity; };
  const month = Math.max(1, Math.floor(C.share * n.sealift));
  let ships = Math.min(liftLeft(g, nat), month);
  // An army overseas gives what it can do without (colonyhelp.ts `spareFor`), less what has been told to go this
  // month: the army of a theatre from that theatre's ground, any other from the ground about it.
  const theatres = theatreRegions(g), left = new Map<string, number>();
  const armyOf = (c: Corps): string => { const k = theatres.findIndex((t) => t.has(c.reg)); return k >= 0 ? `t${k}` : `r${c.reg}`; };
  const spare = (c: Corps): number => {
    const key = armyOf(c);
    if (!left.has(key)) left.set(key, spareFor(g, nat, eye, key[0] === 't' ? theatres[Number(key.slice(1))] : groundAbout(g, nat, c.reg)));
    return left.get(key)!;
  };
  // (A corps on the ground of a front this rule looks after goes only from what that front has over its own need:
  // a front that has given is not short by it, and gets nothing back for it. Where the ground of two fronts
  // overlaps, their men are counted for both, and both must be able to do without.)
  const over = new Map<Plea, number>();
  const frontsAt = (c: Corps): Plea[] => fronts.filter((p) => p.ground.has(c.reg));
  const surplus = (p: Plea): number => { if (!over.has(p)) over.set(p, -p.short); return over.get(p)!; };
  const notNow = (c: Corps): string | null => {
    if (!homeland(g.regions[c.reg], nat)) {
      return frontsAt(c).some((f) => surplus(f) < c.divs * c.str) ? 'its front cannot spare it' : spare(c) >= c.divs * c.str ? null : 'its army cannot spare it';
    }
    return !homeGives ? 'home plans a landing' : mayLeave(g, nat) < 1 ? 'the floor at home' : atHome() <= guard ? 'the guard at home' : lone(c) ? 'the coast watch' : null;
  };
  const gone = (c: Corps, key: string, from: Plea[]): void => {
    if (left.has(key)) left.set(key, left.get(key)! - c.divs * c.str);
    for (const f of from) over.set(f, surplus(f) - c.divs * c.str);
  };
  const waiting: Corps[] = [];
  for (const c of pool) {
    if (!pleas.length || ships < 1) break;
    const no = notNow(c);
    if (no) { why(c, no); continue; }
    const here = g.regions[c.reg], key = armyOf(c), from = frontsAt(c);
    let went: Plea | null = null, at: Region | undefined;
    for (const p of here.port ? pleas : []) {
      // (The harbour nearest the enemy that a safe way leads to, with room, where the men there would hold with it: the
      // rest of the way is by rail. shipMove says yes only where the whole way is one month's: a corps gone a first
      // leg has sailed too.)
      at = p.ports.find((q) => way(here, q) < Infinity && fits(g, q, nat, [c], { rows: placed(g, q, nat).length }) && holdsAshore(g, nat, q, [c], p.coming + followUp(g, nat, here, [c], q)) && (shipMove(g, c, q) || c.reg !== here.id));
      if (at) { went = p; break; }
    }
    if (!went || !at) {
      if (here.port && colonyHelpWatch.tell) { const q = pleas[0].ports[0]; why(c, way(here, q) === Infinity ? 'no safe way by sea' : !fits(g, q, nat, [c], { rows: placed(g, q, nat).length }) ? 'no room in the harbour' : !holdsAshore(g, nat, q, [c], pleas[0].coming + followUp(g, nat, here, [c], q)) ? 'the men there would not hold' : 'no ship'); }
      waiting.push(c);
      continue;
    }
    colonyHelpWatch.tell?.({ turn: g.turn, nat, what: 'sent', to: at.name, from: here.name, corps: c.name, plea: went });
    markSent(g, c);
    gone(c, key, from);
    ships--;
    pleas = short();
  }
  // The next to sail come down to a harbour the way there starts from, the nearest over their own ground: what is
  // still short, and no more than the ships take in a month.
  if (!pleas.length || !waiting.length) return;
  const quays = g.regions.filter((r) => r.port && r.id !== quay && r.id !== quayAbroad && allied(g, nat, r.ctrl) && quiet(r) && (!homeland(r, nat) || r.ctrl === nat) && pleas[0].ports.some((p) => way(r, p) < Infinity));
  let next = month, wanting = pleas[0].short;
  for (const c of waiting) {
    if (next < 1 || wanting <= 0 || !quays.length) break;
    if (g.regions[c.reg].port && quays.some((q) => q.id === c.reg)) { next--; wanting -= c.divs * c.str; continue; }
    if (notNow(c)) continue;
    const far = hops(g, c.reg, (r) => allied(g, nat, ctl(g, r)));
    const near = quays.filter((q) => far[q.id] >= 0).sort((a, b) => far[a.id] - far[b.id] || a.id - b.id);
    const q = near.find((x) => fits(g, x, nat, [c], { rows: placed(g, x, nat).length }));
    const key = armyOf(c), from = frontsAt(c);
    if (!q || !railToward(g, c, q)) continue;
    massed.add(c.id);
    gone(c, key, from);
    next--;
    wanting -= c.divs * c.str;
    colonyHelpWatch.tell?.({ turn: g.turn, nat, what: 'rail', to: pleas[0].ports[0].name, from: q.name, corps: c.name, plea: pleas[0] });
  }
}

/**
 * Follow the first wave ashore (release 2, secondwave.ts; nothing with that switch off). A coast this staff has just
 * taken from the sea takes more of its troops for some months, port or no port. While the enemy holds ground next door
 * to it, the staff sends what stands ready in a harbour within a landing's reach: the strongest first, up to the
 * table's number a month, by a crossing no riskier than its own landings ask, and never the corps the floor at home
 * keeps. The descent's own beachhead is fed by its own row (`crossSea`, `lodged`); this one feeds the others, those of
 * the Pacific's hops above all. A corps the staff has on hold, on a quay, in a town or beside a front is not asked.
 */
function followAshore(g: Game, nat: string): void {
  if (!waveOn(g) || liftLeft(g, nat) < 1) return;
  const D = descentAsks();
  if (!D) return;
  const shores = g.regions.filter((r) => beachOpen(g, nat, r) && r.nb.some((j) => atWar(g, nat, g.regions[j].ctrl)));
  if (!shores.length) return;
  const ready = g.corps
    .filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !c.hold && !c.airborne && !c.town && c.joint === undefined && c.supplied && c.str >= 0.7 * (c.full ?? 1) && c.ap >= c.apMax && !onFront(c) && !lentOut(g, c))
    .filter((c) => { const q = g.regions[c.reg]; return q.port && !q.nb.some((j) => atWar(g, nat, g.regions[j].ctrl)); })
    .sort((a, b) => atkPower(g, b) - atkPower(g, a) || a.id - b.id);
  for (const r of shores) {
    let sent = 0;
    for (let i = 0; i < ready.length && sent < WAVE.staff && liftLeft(g, nat) >= 1;) {
      const c = ready[i], q = g.regions[c.reg];
      const path = seaPath(g, nat, q, r, { max: NAVY.landing.range });
      if (path && crossingRisk(g, nat, path) <= D.risk && !(leavesHome(g, nat, q) && mayLeave(g, nat) < 1) && shipMove(g, c, r)) { ready.splice(i, 1); sent++; } else i++;
    }
  }
}

/**
 * The army shipped to a colony's frontier (anything goes with no script, ownwars.ts `stagesFor`): a staff that is
 * bringing its army up against a neighbour of a colony close by, or is at war with one there, sends its field corps over
 * from its harbours at home, the best first, as many a month as its ships carry, all but the share it keeps at home. The
 * next to sail are brought to the harbour nearest that shore by rail. From there they march to the line like any army.
 * The force for a landing comes first: while the quay its staff keeps for one (staff.ts seaBase) is short of that force
 * no infantry is sent, and the force that stands there stays. (In a test war Britain's corps for Spain went to
 * Gibraltar one by one as they were raised, and the three a landing asks never stood together at Cornwall.)
 */
function overToTheLine(g: Game, nat: string): void {
  if (!choosesOwn(g, nat) || liftLeft(g, nat) < 1) return;
  const to = stagesFor(g, nat, opsOf(g, nat)[(g.flags[`st:op:${nat}`] ?? 0) - 1] ?? null);
  if (!to) return;
  const field = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && c.reg >= 0);
  const worth = (cs: Corps[]): number => cs.reduce((s, c) => s + c.divs * c.str, 0);
  const atHome = field.filter((c) => homeland(g.regions[c.reg], nat));
  let spare = worth(atHome) - OWN.sea.keep * worth(field);
  const watch = coastWatch(g, nat);
  const sea = seaFoe(g, nat), quay = sea ? seaBase(g, nat) : null;
  const force = quay ? quay.units.filter((u) => u.nat === nat && !u.dead && !u.hold && u.kind !== 'fort' && u.kind !== 'eng').sort((a, b) => atkPower(g, b) - atkPower(g, a) || a.id - b.id).slice(0, sea!.L.force) : [];
  const short = !!quay && force.length < sea!.L.force;
  const pool = atHome
    .filter((c) => !c.hold && !c.airborne && !c.town && c.joint === undefined && c.supplied && c.str >= 0.7 * (c.full ?? 1) && c.ap >= c.apMax && !lentOut(g, c) && !force.includes(c) && !(short && !KIND[c.kind].mobile)
      && !(g.regions[c.reg].name in watch && g.regions[c.reg].units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort').length < 2))
    .sort((a, b) => atkPower(g, b) - atkPower(g, a) || a.id - b.id);
  const way = (from: Region, p: Region): number => { const path = seaPath(g, nat, from, p); return path && crossingRisk(g, nat, path) <= OPEN.descent.risk ? path.length : Infinity; };
  const room = (p: Region, c: Corps): boolean => fits(g, p, nat, [c], { rows: placed(g, p, nat).length });
  const waiting: Corps[] = [];
  for (const c of pool) {
    if (liftLeft(g, nat) < 1 || mayLeave(g, nat) < 1) break;
    if (spare < c.divs * c.str) continue;
    const here = g.regions[c.reg];
    if (here.port && to.ports.some((p) => room(p, c) && way(here, p) < Infinity && shipMove(g, c, p))) spare -= c.divs * c.str;
    else waiting.push(c);
  }
  const dest = to.ports.find((p) => roomForDivision(g, p, nat, placed(g, p, nat).length));
  if (!dest) return;
  const quays = g.regions.filter((r) => homeland(r, nat) && r.port && r.ctrl === nat).map((r) => ({ r, far: way(r, dest) })).filter((x) => x.far < Infinity).sort((a, b) => a.far - b.far || a.r.id - b.r.id);
  let sent = 0;
  for (const c of waiting) {
    if (sent >= g.nations[nat].sealift || spare < c.divs * c.str) break;
    const q = quays.find((x) => x.r.id === c.reg || room(x.r, c))?.r;
    if (!q) break;
    if (c.reg === q.id || railToward(g, c, q)) { sent++; spare -= c.divs * c.str; }
  }
}

/**
 * Where a country's army has gone across an ocean, its fleet and its air groups go too (world.json 'overseas'). Once
 * the first corps is across: each fleet named under 'fleet' moves its base to the harbour where the army is built
 * up (or the port of its side's nearest to it that the ships can reach) and takes the sea off it for its beat, so
 * that it can cover the crossing its staff has its eye on (navalAI). And the air groups still at home, beyond the
 * 'air' kept there, are shipped one a month to the airfield of its side's nearest that harbour with room for them:
 * from there its air staff flies them as it flies any group based abroad (airAI: raids, and the sky over the beach).
 * A command marked 'home' in air.json guards its own country and never follows the army (Version 84.2: America's
 * First Air Force and the rest); the commands raised for the war overseas form at home and sail in their turn.
 */
function follow(g: Game, nat: string, O: OverseasRules): void {
  const id = Object.keys(O.oceans).map((o) => g.flags[`st:base:${nat}:${o}`] ?? 0).find((x) => x > 0);
  const base = id ? g.regions[id - 1] : null;
  if (!base || !allied(g, nat, base.ctrl)) return;
  const n = g.nations[nat];
  const far = (r: Region): number => chartDist(g, r, base);
  for (const f of fleetsOf(g, nat)) {
    // (A fleet of the player's that is his, by hand or with the navy his own, goes where he sends it: the audit, 25 November 2026.)
    if (!O.fleet?.includes(f.name) || f.base < 0 || !shipCount(f.ships) || keptByHand(g, f) || byHand(g, nat, 'navy')) continue;
    // (Held where its army has gone while this order stands, so the admirals' next month does not stand it forward away:
    // navy.ts holdTo, the design director's ruling of 19:13Z, 2 and 3. Nothing is written while that rule is held.)
    if (!beyondEurope(f.base)) { holdTo(g, f, 1); continue; }
    let to: Region | null = null;
    for (const r of g.regions) {
      if (beyondEurope(r) || !r.port || !r.seas.length || !allied(g, nat, r.ctrl) || hostileUnits(g, r, nat).length || !canSailTo(g, f, r)) continue;
      if (!to || far(r) < far(to)) to = r;
    }
    if (!to || !rebase(g, f, to)) continue;
    f.station = to.seas[0];
    holdTo(g, f, 1);
    headline(g, 'event', `${fleetName(f).replace(/^the /, 'The ')} crosses the ocean to ${to.name}: the ${n.adj} fleet goes where its army has gone, to cover the crossings still to come.`, nat, to.id);
  }
  // (Release 2, cratedair.ts: with that switch on more groups follow the first in what shipping the army has left over
  // this month, never one more than stand at home beyond those kept there. Off: one, as before.)
  if (O.air === undefined || (g.flags[`fy:air:${nat}`] === g.turn && !cratesLeft(g, nat))) return;
  const home = airFleetsOf(g, nat).filter((f) => !afloat(f) && beyondEurope(f.base) && !homeCommand(f)).sort((a, b) => b.ftr + b.bmr - (a.ftr + a.bmr) || a.id - b.id);
  let spare = home.length - O.air;
  if (spare <= 0) return;
  for (const f of home) {
    let to: Region | null = null, bd = Infinity;
    for (const r of g.regions) {
      if (beyondEurope(r) || whyNotBase(g, f, r, true) !== null || !fieldRoom(g, r.id, f)) continue;
      const d = km(g, base.id, r.id);
      if (d < bd) { bd = d; to = r; }
    }
    if (!to || !rebaseAir(g, f, to, true)) continue;
    cratesSailed(g, nat);
    if (g.human !== null && (allied(g, g.human, nat) || atWar(g, g.human, nat))) headline(g, 'info', `${f.name} of the ${n.adj} air force has crossed the ocean with the army, to the airfields of ${to.name}.`, nat, to.id);
    if (--spare <= 0 || !cratesLeft(g, nat)) break;
  }
}

/**
 * The beach a staff opening a second front has its eye on: the harbour of the enemy's within a landing's range of
 * the quay that its force could take and hold (unguarded or guarded at fair odds, no army next door too strong
 * for it), whatever still bars the way by sea or in the air. Its fleet then covers the crossing (navalAI) and its
 * fighters fight for the sky over the beach (airAI), and the landing goes in the month the way is open. A beach
 * the fleet and the fighters cannot open in half a year is given up for a year, and the staff looks at the next.
 */
function takeAim(g: Game, nat: string, sfx: string, quay: Region, force: Corps[], L: { odds: number; near: number }, you: string, waveFor: ((r: Region) => Corps[] | null) | null = null): void {
  const key = `st:aim:${nat}${sfx}`, at = `st:aimAt:${nat}${sfx}`;
  if (!force.length) return;
  const all = force;
  let best: Region | null = null, bv = 0;
  const eye = eyeOf(g, nat);
  for (const r of g.regions) {
    if (r.ctrl !== you || !r.port || !r.seas.length || g.turn < (g.flags[`st:aimNo:${nat}:${r.id}`] ?? 0)) continue;
    // (A rival's demand: the beach it has its eye on is the ground it named, while its offer of peace is young.)
    if (rivalShut(g, nat, r)) continue;
    // (An island of the Pacific is reckoned for as many of the force as it has room for in men: `shoreWave`.)
    const sw = shoreWave(g, r, nat, all);
    if (sw.left < 1) continue;
    const force = sw.wave, men = force.reduce((s, c) => s + c.divs * c.str, 0);
    // (A beach of the list whose month comes within the lead is named beforehand, so that the fleets stand off it: ruling 233(q).)
    const soon = opensSoon(g, nat, r);
    if ((!soon && !opensOn(g, nat, r)) || !builtUp(g, nat, r) || (!soon && !shoreOpen(g, r.owner, !!r.overseas, r.name, pacificGround(g, r), earlyOn(g, nat, r)))) continue;
    if (force.some((c) => c.nat !== nat && !joinsOn(g, c.nat, r, nat))) continue;
    // The way there over the water, whoever holds it now.
    if (!seaPath(g, nat, quay, r, { max: NAVY.landing.range, surprise: true })) continue;
    const defended = hostileUnits(g, r, nat).length > 0;
    if (defended && oddsAs(g, nat, assess(g, force, r, landingOpts(g, force, r)).odds, r) < L.odds) continue;
    const near = nearShore(g, nat, r, eye);
    if (near > L.near * men) continue;
    // (No beach is named that the staff's own test of strength would keep its force from: Version 83.)
    if (waveFor && !waveFor(r)) continue;
    const v = (2 + r.vp + r.fac + (r.cap ? 6 : 0) + (r.owner !== you ? 2 : 0)) * (shoreHeld(eye, r, defended) ? 1 : 1.5) - 0.2 * near;
    if (!best || v > bv) { best = r; bv = v; }
  }
  if (!best) { delete g.flags[key]; delete g.flags[at]; return; }
  // (The half year a beach stays named runs from the month it may be landed on, not from the lead before it.)
  if (g.flags[key] !== best.id + 1 || opensSoon(g, nat, best)) { g.flags[key] = best.id + 1; g.flags[at] = g.turn; return; }
  if (g.turn - (g.flags[at] ?? g.turn) >= 6) { g.flags[`st:aimNo:${nat}:${best.id}`] = g.turn + 12; delete g.flags[key]; delete g.flags[at]; }
}

// ---- Attack ---------------------------------------------------------------------------

function hops(g: Game, from: number, pass: (r: Region) => boolean): Int16Array {
  const d = new Int16Array(g.regions.length).fill(-1);
  d[from] = 0;
  const q = [from];
  for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (d[j] < 0 && pass(g.regions[j])) { d[j] = d[q[i]] + 1; q.push(j); }
  return d;
}

/** How strongly each region pulls the offensive: objectives pull hardest, and the ground on the way to them pulls too. */
function objectivePull(g: Game, nat: string, objs: string[]): Float32Array {
  const pull = new Float32Array(g.regions.length);
  objs.forEach((name, k) => {
    const o = g.byName[name];
    if (!o || allied(g, nat, o.ctrl)) return;
    const w = Math.max(3, 14 - 0.5 * k);
    // (Speed, the far map: 24 November 2026. Only the ground within four steps of an objective is pulled, so the
    // search stops there; it walked the whole chart, 2,067 provinces on the far side, for every objective of every
    // offensive. The same steps and the same pull, province by province.)
    const near = hopsWithin(g, o.id, 4);
    for (let n = 0; n < near.length; n += 2) pull[near[n]] = Math.max(pull[near[n]], w * Math.pow(0.6, near[n + 1]));
  });
  return pull;
}

/** The provinces within `most` steps of `from` over any ground, with their steps, as [province, steps, ...]: hops' first `most` rings. */
function hopsWithin(g: Game, from: number, most: number): number[] {
  const out = [from, 0];
  const seen = new Set<number>([from]);
  for (let i = 0; i < out.length; i += 2) {
    const d = out[i + 1];
    if (d >= most) continue;
    for (const j of g.regions[out[i]].nb) if (!seen.has(j)) { seen.add(j); out.push(j, d + 1); }
  }
  return out;
}

export const atkPower = (g: Game, c: Corps): number => corpsBase(g, c) * KIND[c.kind].atk;

// ---- The enemy under your fog (release 2, staffknows.ts) -----------------------------------------------------
// With its switch on a computer staff weighs an attack and a threat by what its side can see and has identified, as
// the player does from his own cards. With it off every function here gives the true figure, as before.

/** The staff's eye for this country's choices, or null where it reads the true map. */
const eyeOf = (g: Game, nat: string): StaffEye | null => staffEye(g, nat, characterOf(g, nat));

export { oddsAs };

/** assess() with the odds as this staff reads them (staff.ts oddsAs): the same object, untouched, where it reads the truth. */
function assessAs(g: Game, nat: string, force: Corps[], target: Region, opts?: Parameters<typeof assess>[3]): ReturnType<typeof assess> {
  const a = assess(g, force, target, opts);
  const odds = oddsAs(g, nat, a.odds, target);
  return odds === a.odds ? a : { ...a, odds };
}

/**
 * The attack strength of each enemy corps a staff reckons with in one province, strongest first: every corps at its
 * true figure with the switch off; under the fog a corps it has a report of at that report's figure, the rest of an
 * army in full sight as so many corps of infantry of the staff's estimate, an army two provinces off by its count, and
 * in ground it cannot see whatever it reckons his unseen divisions there to be, as one force.
 */
function seenAtk(g: Game, nat: string, e: Region, eye: StaffEye | null, keep: (u: Corps) => boolean): number[] {
  if (!eye) return hostileUnits(g, e, nat).filter(keep).map((u) => atkPower(g, u)).sort((a, b) => b - a);
  const out: number[] = [];
  for (const x of reckonSeen(g, eye, e, (u) => atWar(g, u.nat, nat) && u.kind !== 'fort')) {
    // (An order to hold is known only of a corps identified this month: nobody reads it off a count.)
    if (x.corps) { if (x.how === 'exact' ? keep(x.corps) : x.corps.kind !== 'fort') out.push(atkPower(g, x.corps) * x.mul); continue; }
    const each = x.divs / Math.max(1, x.n) * genericDiv(g, x.nat) * KIND.inf.atk;
    for (let i = 0; i < x.n; i++) out.push(each);
  }
  if (eye.sight[e.id] === SIGHT.none && e.ctrl && atWar(g, e.ctrl, nat)) {
    const divs = unseenAt(g, eye, e.ctrl, e.id);
    if (divs > 0) out.push(divs * genericDiv(g, e.ctrl) * KIND.inf.atk);
  }
  return out.sort((a, b) => b - a);
}

/**
 * The real defenders' share of what a staff thinks stands in a province with a dummy army of the player's
 * (staffchecks.ts realShare): under the fog the real ones are those it reckons with itself, not the true corps.
 */
function shareAs(g: Game, nat: string, target: Region, rubber: number): number {
  const eye = eyeOf(g, nat);
  return realShare(g, hostileUnits(g, target, nat), rubber, eye ? seenAtk(g, nat, target, eye, () => true).reduce((s, p) => s + p, 0) : undefined);
}

/** A corps that may go onto this enemy-held ground: guns and engineers follow a fighting corps there, they never lead (ruling 211(a), the grand campaign). */
const mayEnter = (g: Game, c: Corps, to: Region): boolean => !gunsRule(g) || fights(c) || gunsMayFollow(g, c, to);

/**
 * Tanks are not sent alone at a gunned line (ruling 152(g), the grand campaign). Where the pick is tanks with no men
 * on foot and the defence's anti-tank strength is 'gunned' or more, the strongest infantry to hand goes in with them;
 * at 'never' or more with no infantry to send, the attack is not made. Gives the force to send, or null.
 */
export function notTanksAlone(g: Game, pick: Corps[], pool: Corps[], target: Region): Corps[] | null {
  // (And guns never go forward alone, ruling 211(a): a pick with no fighting corps in it takes the strongest one to
  // hand, and with none to hand the attack is not made.)
  if (gunsRule(g) && pick.length && !pick.some(fights)) {
    const lead = pool.filter((c) => fights(c) && !pick.includes(c)).sort((a, b) => atkPower(g, b) - atkPower(g, a))[0];
    return lead ? notTanksAlone(g, [...pick, lead], pool, target) : null;
  }
  if (g.flags.open !== 1 || !pick.some((c) => c.kind === 'arm') || pick.some((c) => isFoot(c))) return pick;
  // (The enemy under your fog, release 2, staffknows.ts: what guns an army has is known only of corps the staff has a
  // report of. Against one it has not identified the strongest infantry to hand goes in with the tanks, in case.)
  const nat = pick[0].nat;
  if (underFog(g, nat) && hostileUnits(g, target, nat).some((u) => u.kind !== 'fort' && staffKnows(g, nat, u).level === 'none')) {
    const men = pool.filter((c) => isFoot(c) && !pick.includes(c)).sort((a, b) => atkPower(g, b) - atkPower(g, a))[0];
    return men ? [...pick, men] : pick;
  }
  const at = assess(g, pick, target).faced?.antiTank;
  if (!at) return pick;
  // (The marks are met at their printed value: 0.58 less 0.08 is a half, whatever the machine's arithmetic makes of it.)
  const strength = Math.round(at.strength * 1e6) / 1e6;
  if (strength < SUPPORT.staff.gunned) return pick;
  const foot = pool.filter((c) => isFoot(c) && !pick.includes(c)).sort((a, b) => atkPower(g, b) - atkPower(g, a))[0];
  if (foot) return [...pick, foot];
  return strength >= SUPPORT.staff.never ? null : pick;
}

/**
 * The same rule for a force already cut to the roads (a counter-stroke, a relief, a first wave): the infantry next
 * door goes in beside the tanks, in the place of the weakest tank corps where the roads are full. Null where the
 * rule says the attack is not made.
 */
export function footBeside(g: Game, force: Corps[], near: Corps[], target: Region): Corps[] | null {
  const sent = notTanksAlone(g, force, near, target);
  if (!sent || sent === force) return sent;
  const fits = (cs: Corps[]): boolean => limitAttackers(g, cs, target).length === cs.length;
  if (fits(sent)) return sent;
  const foot = sent[sent.length - 1];
  for (const t of [...force].sort((a, b) => atkPower(g, a) - atkPower(g, b))) {
    const swap = [...force.filter((c) => c !== t), foot];
    if (fits(swap)) return swap;
  }
  return notTanksAlone(g, force, [], target);
}

/** Whose army holds the country of a province: in the grand campaign an army round a town it has not taken holds the roads there. Armies march and are counted by this. */
const ctl = (g: Game, r: Region): string => fieldCtrl(g, r);

/** Steps through friendly ground from every region to the nearest one that borders the goal. */
function doorstep(g: Game, nat: string, goal: Region | null): Int16Array | null {
  if (!goal) return null;
  const d = new Int16Array(g.regions.length).fill(-1);
  const q: number[] = [];
  for (const j of goal.nb) if (allied(g, nat, ctl(g, g.regions[j]))) { d[j] = 0; q.push(j); }
  if (!q.length) return null;
  for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (d[j] < 0 && allied(g, nat, ctl(g, g.regions[j]))) { d[j] = d[q[i]] + 1; q.push(j); }
  return d;
}

/**
 * The support teams (release 2, src/campaign/teams.ts): a machine-gun or mortar brigade that stands beside no enemy
 * goes to the nearest sector of its army's front, the sectors opposite the staff's targets first (and for mortars,
 * those facing works), where a fighting corps of its own stands and the sector has not its teams already. Nothing
 * where none was ever raised. Brigades raised before the player turned the teams off (release 2's switch, act
 * 'teamsrule:off') keep going to the front: off stops new ones, it does not leave the ones he faces standing idle.
 */
export function teamsUp(g: Game, nat: string, enemies: Set<string>, targets: Set<string> | null): void {
  const teams = g.corps.filter((c) => c.nat === nat && !c.dead && isTeam(c) && !c.hold && !c.town && c.ap > 0 && c.joint === undefined && c.leave === undefined && !massed.has(c.id));
  if (!teams.length) return;
  const foe = (x: Region): boolean => enemies.has(ctl(g, x)) && atWar(g, nat, ctl(g, x));
  const works = (x: Region): boolean => !!x.fort || hostileUnits(g, x, nat).some((u) => u.dug);
  const facing = (r: Region, c: Corps): number => {
    let best = 0;
    for (const j of r.nb) {
      const x = g.regions[j];
      if (!foe(x)) continue;
      best = Math.max(best, (!targets || targets.has(x.name) ? 2 : 1) + (c.kind === 'mor' && works(x) ? 1 : 0));
    }
    return best;
  };
  const teamsAt = (r: Region): number => r.units.filter((u) => u.nat === nat && !u.dead && isTeam(u)).length;
  for (const c of teams) {
    const here = g.regions[c.reg];
    const now = facing(here, c);
    if (now >= 2) continue;
    const far = hops(g, c.reg, (x) => within(x) && allied(g, nat, ctl(g, x)));
    let best: Region | null = null, bv = now ? now * 10 : 0;
    for (const r of g.regions) {
      const d = far[r.id];
      if (d < 1 || d > 4) continue;
      const f = facing(r, c);
      if (!f || teamsAt(r) >= TEAMS.frontage || !fits(g, r, nat, [c], { rows: friendlyUnits(g, r, nat).length }) || !r.units.some((u) => u.nat === nat && !u.dead && fights(u))) continue;
      const v = f * 10 - d;
      if (v > bv) { bv = v; best = r; }
    }
    if (best) walkToward(g, c, best);
  }
}

/**
 * The grand campaign: the guns go where the works are. Before the month's attacks an artillery corps that stands
 * beside no dug-in enemy and no fortress is sent to the nearest sector of its army's front that does, the sectors
 * opposite the staff's targets first, as long as other troops stand there and the sector has not its guns already.
 */
export function gunsUp(g: Game, nat: string, enemies: Set<string>, targets: Set<string> | null): void {
  if (g.flags.open !== 1) return;
  const guns = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind === 'art' && !c.hold && !c.town && c.ap > 0 && c.joint === undefined && c.leave === undefined && !massed.has(c.id));
  if (!guns.length) return;
  const works = (x: Region): boolean => enemies.has(ctl(g, x)) && atWar(g, nat, ctl(g, x)) && (worksAgainst(g, x, nat) || hostileUnits(g, x, nat).some((u) => u.dug));
  const facing = (r: Region): number => {
    let best = 0;
    for (const j of r.nb) { const x = g.regions[j]; if (works(x)) best = Math.max(best, !targets || targets.has(x.name) ? 2 : 1); }
    return best;
  };
  const gunsAt = (r: Region): number => r.units.filter((u) => u.nat === nat && u.kind === 'art').length;
  for (const c of guns) {
    const here = g.regions[c.reg];
    const now = facing(here);
    if (now === 2) continue;
    const far = hops(g, c.reg, (x) => within(x) && allied(g, nat, ctl(g, x)));
    let best: Region | null = null, bv = now ? 10 : 0;
    for (const r of g.regions) {
      const d = far[r.id];
      if (d < 1 || d > 4) continue;
      const f = facing(r);
      if (!f || gunsAt(r) >= DEFENCE.frontage.guns || !r.units.some((u) => u.nat === nat && u.kind !== 'art' && u.kind !== 'eng' && !isTeam(u))) continue;
      const v = f * 10 - d;
      if (v > bv) { bv = v; best = r; }
    }
    if (!best) continue;
    // An army overseas has one road, and the sector at the end of it has no room for a division. Its weakest corps on foot, one the
    // road would not carry into the attack in any case, steps back to where the guns stood and they take its place.
    if (scope && here.nb.includes(best.id) && !roomForDivision(g, best, nat, placed(g, best, nat).length)) {
      const out = best.units
        .filter((u) => u.nat === nat && !u.dead && u.kind === 'inf' && !u.hold && !u.town && u.ap > 0 && u.joint === undefined && u.leave === undefined && !massed.has(u.id))
        .sort((a, b) => atkPower(g, a) - atkPower(g, b) || a.id - b.id)[0];
      if (out) moveCorps(g, out, here);
    }
    walkToward(g, c, best);
  }
}

/**
 * The two-wave attack (the grand campaign). Where the whole force the roads will carry cannot take a place at the
 * odds the staff asks, but more corps stand ready behind it than the roads carry at once, the staff sends those in
 * first, to wear the works and tire the men in them, and the main body after them the same month. Returns the first
 * wave and the odds the main body will then have, or null where two waves would not do it either.
 */
export function twoWaves(g: Game, avail: Corps[], pool: Corps[], target: Region, need: number): { corps: Corps[]; then: number } | null {
  if (g.flags.open !== 1) return null;
  const H = DEFENCE.hammer;
  const spare = avail.filter((c) => c.org >= 0.35 && !pool.includes(c));
  const cut = limitAttackers(g, spare, target);
  // (A first wave of tanks alone is not thrown at a gunned line either: infantry goes in with it, or there is no first wave.)
  const first = cut.length ? footBeside(g, cut, spare, target) : null;
  if (!first?.length) return null;
  const nat = (pool[0] ?? first[0]).nat;
  const a1 = assessAs(g, nat, first, target);
  if (a1.odds < H.first) return null;
  const a2 = assessAs(g, nat, pool, target, { after: { blows: a1.weight, wear: a1.wear } });
  return a2.odds >= need * H.second ? { corps: first, then: a2.odds } : null;
}

/**
 * For the measuring harness: told as a staff's month of attacks opens (`open`: what it asks and where it may go), and of
 * every defended place it weighs, with the odds its force reads and the odds it asks (`sent`: it goes in). Nothing in
 * the game listens.
 */
export const attackWatch: { tell: ((e: { nat: string; open?: { minOdds: number; only: string[] | null; halt: string[]; oddsFor: Record<string, number>; theatre: boolean }; target?: Region; pool?: Corps[]; odds?: number; need?: number; sent?: boolean; waves?: boolean }) => void) | null } = { tell: null };

function offensive(g: Game, nat: string, objs: string[], enemies: Set<string>, minOdds: number, axisList: string[], axisOpen: boolean, follow: boolean, halt: Set<string>, only: Set<string> | null, oddsFor: Record<string, number> = {}): void {
  inEffort(g, () => attacks(g, nat, objs, enemies, minOdds, axisList, axisOpen, follow, halt, only, oddsFor));
}

function attacks(g: Game, nat: string, objs: string[], enemies: Set<string>, minOdds: number, axisList: string[], axisOpen: boolean, follow: boolean, halt: Set<string>, only: Set<string> | null, oddsFor: Record<string, number>): void {
  const failed = new Set<number>();
  attackWatch.tell?.({ nat, open: { minOdds, only: only ? [...only] : null, halt: [...halt], oddsFor, theatre: !!scope } });
  // Places a first wave has gone in at this month, and how many: the main body follows, and nobody sends a third
  // (a staff pressing a won war sends one more where it has the corps).
  const waved = new Map<number, number>();
  const axis = new Set(axisList);
  // In the first month the armoured thrust takes its objectives in order; after that the whole line is open.
  const notYet = (name: string): boolean => {
    if (axisOpen || !axis.has(name)) return false;
    for (const a of axisList) {
      if (a === name) return false;
      const r = g.byName[a];
      if (r && !allied(g, nat, ctl(g, r))) return true;
    }
    return false;
  };
  const axisGoal = (): Region | null => {
    for (const a of axisList) {
      const r = g.byName[a];
      if (r && !allied(g, nat, ctl(g, r))) return enemies.has(r.ctrl) && atWar(g, nat, r.ctrl) && !failed.has(r.id) ? r : null;
    }
    return null;
  };
  // Week by week, so that the first day's attacks all happen before anyone's second bound.
  for (let wave = 1; wave <= 4; wave++) {
   for (let pass = 0; pass < 3; pass++) {
    for (let iter = 0; iter < 200; iter++) {
      if (!g.nations[nat].alive) return;
      ensureSupply(g);
      const pull = objectivePull(g, nat, objs);
      const door = doorstep(g, nat, axisGoal());
      // (Release 2, staffchecks.ts) What this staff thinks stands where the player's dummy armies stand. Empty with the switch off.
      const rubber = rubberSeen(g, nat);
      const cand = new Map<number, Corps[]>();
      for (const c of g.corps) {
        if (c.nat !== nat || c.hold || c.kind === 'fort' || c.ap <= 0 || weekOf(c, 1) > wave) continue;
        // An army overseas has no reserves to spare: the force its plan keeps at a place holds it, and joins no attack elsewhere.
        // (In a main effort the force massed opposite the target is the attack.)
        if (scope && massed.has(c.id) && !striking) continue;
        // Early in the month the fast troops are kept for the main thrust if they can get to it.
        const kept = door !== null && wave <= 2 && KIND[c.kind].mobile && !massed.has(c.id) && door[c.reg] >= 0 && door[c.reg] <= c.ap;
        for (const j of g.regions[c.reg].nb) {
          const r = g.regions[j];
          if (failed.has(j) || halt.has(r.name) || (only && !only.has(r.name)) || !enemies.has(ctl(g, r)) || !atWar(g, nat, ctl(g, r)) || notYet(r.name) || shutTo(g, nat, r)) continue;
          if (kept && !axis.has(r.name)) continue;
          if (blocked(g, c, r)) continue; // no tanks up the steepest ground
          let list = cand.get(j);
          if (!list) cand.set(j, (list = []));
          list.push(c);
        }
      }
      let best: { score: number; target: Region; corps: Corps[]; battle: boolean; wave?: boolean; groups?: [number, number][] } | null = null;
      for (const [j, avail] of cand) {
        const target = g.regions[j];
        const value = target.vp * 2 + (target.cap ? 8 : 0) + pull[j];
        if (!hostileUnits(g, target, nat).length) {
          const movers = avail
            .filter((c) => c.ap >= Math.min(moveCost(g, c, target), 4) && mayEnter(g, c, target))
            .sort((a, b) => KIND[a.kind].move - KIND[b.kind].move || b.ap - a.ap);
          if (!movers.length || value < 2.5) continue;
          // (Release 2, staffchecks.ts) Nobody real is there, but a dummy army of the player's is: one corps does not
          // walk into what the staff takes for an army. It goes only with the odds it asks against that army.
          if (rubber.has(j) && !strongEnough(g, limitAttackers(g, avail.filter((c) => c.org >= 0.35), target), rubber.get(j)!, oddsFor[target.name] ?? minOdds)) { noteDeterred(g, nat, j); continue; }
          if (!axis.has(target.name)) movers.sort((a, b) => (KIND[a.kind].mobile ? 1 : 0) - (KIND[b.kind].mobile ? 1 : 0) || b.ap - a.ap);
          const score = value + 2;
          if (!best || score > best.score) best = { score, target, corps: [movers[0]], battle: false };
        } else {
          // (Where everybody in a city or port next to the enemy could go, one stays: `cityBound`. All may go with the far side off.)
          const free = guardsStay(g, nat, avail.filter((c) => c.org >= 0.35));
          const pool = limitAttackers(g, free, target);
          if (!pool.length) continue;
          // The tanks go in together along the main axis; elsewhere the infantry does the work.
          const main = axis.has(target.name);
          const fast = (c: Corps): number => (KIND[c.kind].mobile ? 1 : 0);
          // Against works the guns are brought into the attack first (the grand campaign): they are what breaks a dug-in line.
          const works = g.flags.open === 1 && (worksAgainst(g, target, nat) || hostileUnits(g, target, nat).some((u) => u.dug));
          const gun = (c: Corps): number => (works && c.kind === 'art' ? 1 : 0);
          pool.sort((a, b) => gun(b) - gun(a) || (main ? fast(b) - fast(a) : fast(a) - fast(b)) || atkPower(g, b) - atkPower(g, a));
          const least = main ? Math.max(1, pool.filter((c) => fast(c)).length) : 1;
          // (Release 2, staffchecks.ts) With a dummy army of the player's there, the odds are taken against the army the
          // staff thinks it faces: the real defenders' share of it. 1 with none, and with the switch off.
          const share = rubber.has(j) ? shareAs(g, nat, target, rubber.get(j)!) : 1;
          let pick: Corps[] | null = null, odds = 0, ready = 0;
          for (let k = least; k <= pool.length; k++) {
            const a = assessAs(g, nat, pool.slice(0, k), target);
            odds = a.odds * share; ready = a.prepared;
            if (odds >= 2.6) { pick = pool.slice(0, k); break; }
          }
          // Against a line that is dug in and fed the staff asks for longer odds (the grand campaign), and it does
          // not come straight back at a town whose siege has just been raised unless it has much the stronger force.
          let wave = false;
          let groups: [number, number][] | undefined;
          if (!pick) {
            const sore = g.flags.open === 1 && g.turn - (g.flags[`relieved:${j}`] ?? -99) <= SIEGE.ai.relieved.months ? SIEGE.ai.relieved.odds : 0;
            const need = (oddsFor[target.name] ?? minOdds) + DEFENCE.staff.odds * ready + sore;
            // (Release 2, staffcards.ts 'The staff prepares') Short of the odds with all the roads carry: corps left with
            // no room on them send a division forward with a corps of the other arm that has, where that makes the odds.
            // Only weighed here; the battle groups form as the attack goes in. Null with the switch off.
            const grouped = odds >= need ? null : staffGroups(g, nat, pool, free, target, need / share);
            if (odds >= need) pick = pool;
            else if (grouped) { pick = pool; odds = grouped.odds * share; groups = grouped.pairs; }
            else {
              // Not at these odds in one blow: in two, if there are the corps for it.
              const two = single || (waved.get(j) ?? 0) >= waves - 1 ? null : twoWaves(g, free, pool, target, need / share);
              if (!two) {
                // (It would have gone in but for the dummy army: the staff notes the place, to check the report.)
                if (share < 1 && odds >= need * share) noteDeterred(g, nat, j);
                attackWatch.tell?.({ nat, target, pool, odds, need, sent: false });
                continue;
              }
              pick = two.corps; odds = two.then * share; wave = true;
            }
          }
          // Tanks do not go alone at a gunned line: infantry goes in with them, or they do not go.
          if (!wave) {
            const sent = notTanksAlone(g, pick, pool, target);
            if (!sent) continue;
            if (sent !== pick) { pick = sent; odds = assessAs(g, nat, pick, target).odds * share; }
          }
          // (A place that needs two waves is a dearer prize than one that falls to one.)
          const score = value + Math.min(odds, 4) - (wave ? 0.5 : 0);
          if (!best || score > best.score) best = { score, target, corps: pick, battle: true, wave, ...(groups ? { groups } : {}) };
        }
      }
      if (!best) break;
      let taken: boolean;
      if (best.battle) {
        if (best.groups) staffLends(g, nat, best.groups);
        attackWatch.tell?.({ nat, target: best.target, pool: best.corps, sent: true, waves: !!best.wave });
        taken = resolveBattle(g, best.corps, best.target).taken;
        // A slow command does not get a second assault organised in the same month, and some plans allow only one.
        // (Two waves laid on beforehand are one operation: the main body goes in behind the first wave.)
        if (best.wave) waved.set(best.target.id, (waved.get(best.target.id) ?? 0) + 1);
        else if (!taken && (g.nations[nat].slowCommand || single)) failed.add(best.target.id);
      }
      else { taken = moveCorps(g, best.corps[0], best.target); if (!taken) failed.add(best.target.id); }
      if (taken && g.nations[nat].alive) support(g, nat, best.target);
    }
    // Nothing left to hit this week: close up to the front, then look again.
    if (!follow || !g.nations[nat].alive || !advance(g, nat, enemies, wave, doorstep(g, nat, axisGoal()), halt)) break;
   }
  }
}

/**
 * A quiet front is not a truce. A staff standing on the defensive still takes a weak point when it sees one: a
 * province next to its line that nobody holds, or one where a single attack has good odds. A few a month and no
 * more, with no pursuit: the line is put in order again afterwards.
 * With `pressed` (quietfronts.ts) they are made beside an offensive that names its ground: on the far side of the
 * world only, into an enemy's own country only, and against nobody the offensive is pressed against. `walked` is
 * given the empty provinces entered.
 */
function localAttacks(g: Game, nat: string, pressed?: ReadonlySet<string>, walked?: string[]): void {
  // (An army with a staff of its own does not wait for its front to go quiet: sidewar.ts.)
  const P = probing(g, nat) ?? (sideRun && OPEN.impatience?.local ? { enemies: new Set<string>(), odds: OPEN.impatience.local[0], most: OPEN.impatience.locals, step: 1 } : null);
  if (!P) return;
  if (sideRun && scope) for (const id of scope) if (atWar(g, nat, g.regions[id].ctrl)) P.enemies.add(g.regions[id].ctrl);
  const failed = new Set<number>();
  for (let made = 0; made < P.most && g.nations[nat].alive; made++) {
    ensureSupply(g);
    // (Release 2, staffchecks.ts) What this staff thinks stands where the player's dummy armies stand. Empty with the switch off.
    const rubber = rubberSeen(g, nat);
    const cand = new Map<number, Corps[]>();
    for (const c of g.corps) {
      if (c.nat !== nat || c.dead || c.hold || c.kind === 'fort' || c.ap <= 0 || c.org < 0.35) continue;
      for (const j of g.regions[c.reg].nb) {
        const r = g.regions[j];
        const lord = ctl(g, r);
        if (failed.has(j) || !P.enemies.has(lord) || !atWar(g, nat, lord) || (sideRun ? !within(r) : aside(g, r, nat)) || blocked(g, c, r) || shutTo(g, nat, r)) continue;
        // (Beside an offensive, quietfronts.ts: only into an enemy's own country on the far side, never his colonies or
        // islands, and never against anybody the offensive names.)
        if (pressed && (pressed.has(lord) || shoreOf(r) !== 2 || r.overseas || r.owner !== lord)) continue;
        let list = cand.get(j);
        if (!list) cand.set(j, (list = []));
        list.push(c);
      }
    }
    let best: { score: number; target: Region; corps: Corps[]; battle: boolean } | null = null;
    for (const [j, avail] of cand) {
      const target = g.regions[j];
      const value = target.vp + (target.cap ? 4 : 0);
      if (!hostileUnits(g, target, nat).length) {
        // (Release 2, staffchecks.ts) A quiet front does not walk into what it takes for an army: a dummy army of the player's holds it.
        if (rubber.has(j)) { noteDeterred(g, nat, j); continue; }
        // Nobody there: one corps walks in, if it leaves somebody behind where it stood.
        const mover = avail.filter((c) => c.ap >= Math.min(moveCost(g, c, target), 4) && mayEnter(g, c, target) && friendlyUnits(g, g.regions[c.reg], nat).length > 1).sort((a, b) => b.ap - a.ap)[0];
        if (mover && (!best || 5 + value > best.score)) best = { score: 5 + value, target, corps: [mover], battle: false };
        continue;
      }
      const pool = limitAttackers(g, avail, target).sort((a, b) => atkPower(g, b) - atkPower(g, a));
      if (!pool.length) continue;
      // (Release 2, staffchecks.ts) The odds against the army the staff thinks it faces: 1 with no dummy army there.
      const share = rubber.has(j) ? shareAs(g, nat, target, rubber.get(j)!) : 1;
      let pick: Corps[] = pool, odds = 0;
      for (let k = 1; k <= pool.length; k++) {
        odds = assessAs(g, nat, pool.slice(0, k), target).odds * share;
        if (odds >= 2.6) { pick = pool.slice(0, k); break; }
      }
      if (odds < P.odds) { if (share < 1 && odds >= P.odds * share) noteDeterred(g, nat, j); continue; }
      const sent = notTanksAlone(g, pick, pool, target);
      if (!sent) continue;
      if (sent !== pick) { pick = sent; odds = assessAs(g, nat, pick, target).odds * share; }
      const score = Math.min(odds, 4) + value;
      if (!best || score > best.score) best = { score, target, corps: pick, battle: true };
    }
    if (!best) break;
    const foe = ctl(g, best.target);
    const taken = best.battle ? resolveBattle(g, best.corps, best.target).taken : moveCorps(g, best.corps[0], best.target);
    if (!taken) failed.add(best.target.id);
    else if (!best.battle) walked?.push(best.target.name);
    probed(g, nat, foe, P.step);
    // (Armies under attack hit back, release 2, hitback.ts: for whoever measures. Nothing with that switch off.)
    if (P.hit?.has(foe)) hitBackWatch.tell?.({ turn: g.turn, nat, what: 'local', enemy: foe });
    // (Countries take their chance, release 2, opening.ts: the player is told why his quiet front is struck. Nothing with that switch off.)
    if (P.seen?.has(foe)) openingTold(g, nat, P.seen.get(foe)!, best.target.id);
    if (taken && g.nations[nat].alive) support(g, nat, best.target);
  }
}

/**
 * A staff softens a prepared line before it attacks it (the grand campaign), as the player can. Where the defenders
 * stand in fieldworks and the attack the staff means to make falls short of the odds it asks, though not by far,
 * one corps that is not going in with the main body probes the line first: the defenders are named, their works
 * are a month the worse, and they meet the attack already pressed. A few probes a month and no more.
 */
export function softenLine(g: Game, nat: string, enemies: Set<string>, halt: Set<string>, only: Set<string> | null, minOdds: number, oddsFor: Record<string, number> = {}): void {
  if (!rivalRules(g) || !probeRules(g) || nat === g.human) return;
  const S = RIVALS.soften;
  const cand = new Map<number, Corps[]>();
  for (const c of g.corps) {
    if (c.nat !== nat || c.dead || c.hold || c.kind === 'fort' || c.ap <= 0 || c.town !== undefined) continue;
    if (scope && !scope.has(c.reg)) continue;
    for (const j of g.regions[c.reg].nb) {
      const r = g.regions[j];
      if (halt.has(r.name) || (only && !only.has(r.name)) || !enemies.has(ctl(g, r)) || !atWar(g, nat, ctl(g, r)) || blocked(g, c, r) || shutTo(g, nat, r)) continue;
      let list = cand.get(j);
      if (!list) cand.set(j, (list = []));
      list.push(c);
    }
  }
  const wants: { target: Region; prober: Corps; gap: number }[] = [];
  for (const [j, avail] of cand) {
    const target = g.regions[j];
    const foes = hostileUnits(g, target, nat);
    if (!foes.length || Math.max(...foes.map(worksOf)) < S.works) continue;
    const pool = limitAttackers(g, avail.filter((c) => c.org >= 0.35), target);
    if (!pool.length) continue;
    const odds = assessAs(g, nat, pool, target).odds;
    const need = oddsFor[target.name] ?? minOdds;
    if (odds >= need || odds < S.from * need) continue;
    // Who probes: a corps beside the line that is not going in with the main body, or one of them where everyone is:
    // the one with the weight for a full probe, and of those the weakest in the attack.
    const free = avail.filter((c) => whyNoProbe(g, c, target) === null);
    const spare = free.filter((c) => !pool.includes(c));
    const prober = [...(spare.length ? spare : free.length > 1 ? free : [])].sort((a, b) => probeWeight(b) - probeWeight(a) || atkPower(g, a) - atkPower(g, b) || a.id - b.id)[0];
    if (prober) wants.push({ target, prober, gap: need - odds });
  }
  wants.sort((a, b) => a.gap - b.gap || a.target.id - b.target.id);
  const used = new Set<number>();
  let made = 0;
  for (const w of wants) {
    if (made >= S.most) break;
    if (used.has(w.prober.id) || whyNoProbe(g, w.prober, w.target) !== null) continue;
    if (probeLine(g, w.prober, w.target)) { used.add(w.prober.id); made++; }
  }
}

/**
 * A computer staff folds its worn corps together (the grand campaign), as the player can: where two of its corps
 * of a kind stand in one province, both well under strength, the men of both fill one and the other goes home as
 * a cadre, to be raised again when the treasury allows (economy.ts, aiProduction). Nobody is folded where men
 * would be left over.
 */
export function foldWorn(g: Game, nat: string): void {
  if (!rivalRules(g) || !foldRules(g) || nat === g.human) return;
  const worn = RIVALS.fold.worn;
  const seen = new Set<number>();
  // (Worn is read against a corps' own establishment, as the fold itself reads it: fold.ts, rider b594 to ruling 234.)
  const thin = (c: Corps): boolean => c.str < worn * (c.full ?? 1);
  for (const c of [...g.corps]) {
    if (c.nat !== nat || c.dead || !thin(c) || seen.has(c.reg)) continue;
    seen.add(c.reg);
    const here = g.regions[c.reg].units.filter((u) => u.nat === nat && !u.dead && thin(u));
    let best: { keep: Corps; gone: Corps; str: number } | null = null;
    for (const keep of here) for (const gone of here) {
      if (keep === gone || whyNotFold(g, keep, gone) !== null) continue;
      // (A corps whose strength the book sets is folded into no other while the book is open: stations.ts, rider b579.)
      if (ceilinged(g, gone)) continue;
      const v = foldView(g, keep, gone);
      if (v.back > 0) continue;
      if (!best || v.str > best.str || (v.str === best.str && (keep.xp > best.keep.xp || (keep.xp === best.keep.xp && keep.id < best.keep.id)))) best = { keep, gone, str: v.str };
    }
    if (best) foldCorps(g, best.keep, best.gone);
  }
}

/** A spearhead alone is a spearhead lost: bring a second corps up behind it when the enemy is close. */
function support(g: Game, nat: string, at: Region): void {
  if (!allied(g, nat, ctl(g, at))) return;
  const danger = at.nb.some((j) => hostileUnits(g, g.regions[j], nat).length > 0);
  const want = danger ? 2 : 1;
  let have = friendlyUnits(g, at, nat).length;
  if (have >= want) return;
  const pool = g.corps
    .filter((c) => c.nat === nat && !c.hold && c.kind !== 'fort' && g.regions[c.reg].nb.includes(at.id) && c.ap >= Math.min(moveCost(g, c, at), 4))
    .sort((a, b) => (a.kind === 'arm' ? 1 : 0) - (b.kind === 'arm' ? 1 : 0) || b.ap - a.ap);
  for (const c of pool) {
    if (have >= want) break;
    if (moveCorps(g, c, at)) have++;
  }
}

/** Brings the rest of the army up to the front. With a week given, only as far as that week allows. Returns how many moves were made. */
function advance(g: Game, nat: string, enemies: Set<string>, wave: number, door: Int16Array | null, halt: Set<string>): number {
  let made = 0;
  const N = g.regions.length;
  const dist = new Float32Array(N).fill(1e9);
  const atFront = new Uint8Array(N);
  const noRoomForDivision = (r: Region): boolean => !roomForDivision(g, r, nat, placed(g, r, nat).length);
  const q: number[] = [];
  const movesOnly = openFrontFor(g, nat);
  // (Release 2, staffchecks.ts: a dummy army of the player's that this staff takes for an army faces it as an army does.)
  const dummies = movesOnly ? rubberSeen(g, nat) : null;
  for (const r of g.regions) {
    // An army closes up to its own front, not to an ally's. Overseas the allies share one front.
    // A side theatre where the nation has a plan of its own is no front of the main army's: nobody is railed there.
    if (scope ? !scope.has(r.id) || !allied(g, nat, ctl(g, r)) : ctl(g, r) !== nat || aside(g, r, nat)) continue;
    if (entrusted.has(r.id) || given.has(r.id)) continue; // an ally holds this stretch now, or the plan has written it off
    let open = false, walled = false;
    for (const j of r.nb) {
      const t = g.regions[j];
      if (!enemies.has(ctl(g, t)) || !atWar(g, nat, ctl(g, t)) || halt.has(t.name)) continue; // a sector under a halt order draws no one
      // (Armies go where they can advance, release 2, openfront.ts: nor does empty ground beyond the army's stores, which it
      // may not enter. Where enemy troops stand on such ground the army faces them as before. Nothing with that switch off.)
      if (movesOnly && pastStores(g, nat, t) && !hostileUnits(g, t, nat).length && !dummies!.has(j)) continue;
      if (t.fort && t.fort.vs.includes(r.owner) && t.fort.lv >= 2 && worksAgainst(g, t, nat)) walled = true; else open = true;
    }
    if (open) atFront[r.id] = 1;
    // A stretch of front already packed with troops needs no more: the columns behind look further along.
    if ((open || walled) && !noRoomForDivision(r)) { dist[r.id] = open ? 0 : 4; q.push(r.id); }
  }
  for (let i = 0; i < q.length; i++) {
    const a = q[i];
    // A region packed with troops cannot be marched through: the columns behind it go round.
    if (noRoomForDivision(g.regions[a])) continue;
    for (const j of g.regions[a].nb) {
      if (!allied(g, nat, ctl(g, g.regions[j])) || !within(g.regions[j])) continue;
      if (dist[a] + 1 < dist[j]) { dist[j] = dist[a] + 1; q.push(j); }
    }
  }
  const movers = g.corps
    .filter((c) => c.nat === nat && !c.hold && c.kind !== 'fort' && c.ap > 0)
    .sort((a, b) => KIND[a.kind].move - KIND[b.kind].move);
  // Two corps stay to screen any place that faces the enemy, even where the plan has called a halt.
  const screen = (c: Corps): boolean => {
    const here = g.regions[c.reg];
    return friendlyUnits(g, here, nat).length <= 2 && here.nb.some((j) => !masked.has(j) && hostileUnits(g, g.regions[j], nat).length > 0);
  };
  for (const c of movers) {
    if (screen(c) || massed.has(c.id) || lentOut(g, c)) continue;
    // (A war for a strip of frontier is fought by the troops near it: the rest of the army stays where it stands.)
    if (near !== null && !(dist[c.reg] <= near)) continue;
    if (door && KIND[c.kind].mobile && door[c.reg] > 0) {
      // Fast troops close up on the main thrust's next objective.
      for (let step = 0; step < 6 && c.ap > 0 && door[c.reg] > 0; step++) {
        let to: Region | null = null;
        for (const j of g.regions[c.reg].nb) {
          const r = g.regions[j];
          if (door[j] < 0 || door[j] >= door[c.reg] || !fits(g, r, nat, [c], { rows: placed(g, r, nat).length }) || blocked(g, c, r)) continue;
          if (!to || door[j] < door[to.id]) to = r;
        }
        if (!to || (wave > 0 && weekOf(c, moveCost(g, c, to)) > wave) || !moveCorps(g, c, to)) break;
        made++;
      }
      continue;
    }
    if (!scope && wave <= 1 && c.ap >= 4 && dist[c.reg] >= 3 && dist[c.reg] < 1e9) {
      // Far behind the front: go by rail to the nearest railhead that has been in friendly hands a while.
      // Only a railhead the trains can actually reach: a front across the sea is no use to a corps on this shore.
      const byRail = hops(g, c.reg, (r) => allied(g, nat, r.ctrl));
      let to: Region | null = null, bd = dist[c.reg] - 1, bu = 99;
      for (const r of g.regions) {
        if (r.since >= g.turn || dist[r.id] > bd || byRail[r.id] < 0 || !allied(g, nat, r.ctrl)) continue;
        const u = placed(g, r, nat).length;
        if (!fits(g, r, nat, [c], { rows: u }) || blocked(g, c, r)) continue;
        if (dist[r.id] < bd || u < bu) { to = r; bd = dist[r.id]; bu = u; }
      }
      if (to && railToward(g, c, to)) { made++; continue; }
    }
    for (let step = 0; step < 6 && c.ap > 0; step++) {
      const here = c.reg;
      if (atFront[here] || dist[here] >= 1e9) break;
      let to: Region | null = null, bd = dist[here], bu = 99;
      for (const j of g.regions[here].nb) {
        const r = g.regions[j];
        if (!allied(g, nat, ctl(g, r)) || dist[j] >= bd + (to ? 0.001 : 0)) continue;
        const u = placed(g, r, nat).length;
        if (!fits(g, r, nat, [c], { rows: u }) || blocked(g, c, r)) continue;
        if (dist[j] < bd || u < bu) { to = r; bd = dist[j]; bu = u; }
      }
      if (!to || (wave > 0 && weekOf(c, moveCost(g, c, to)) > wave) || !moveCorps(g, c, to)) break;
      made++;
    }
  }
  return made;
}

// ---- Redeploy -------------------------------------------------------------------------

function redeploy(g: Game, nat: string, ph: PlanPhase, enemies: Set<string>): void {
  const engaged = (c: Corps): boolean => g.regions[c.reg].nb.some((j) => enemies.has(ctl(g, g.regions[j])) && atWar(g, nat, ctl(g, g.regions[j])));
  const free = (): Corps[] => g.corps.filter((c) => c.nat === nat && !c.hold && c.kind !== 'fort' && c.ap >= 4 && !engaged(c) && !lentOut(g, c));
  const room = (r: Region, c: Corps): boolean => allied(g, nat, ctl(g, r)) && fits(g, r, nat, [c], { rows: placed(g, r, nat).length });
  const nearest = (list: Corps[], to: Region): Corps | null => {
    const d = hops(g, to.id, (r) => allied(g, nat, ctl(g, r)));
    let best: Corps | null = null, bd = 1e9;
    for (const c of list) if (d[c.reg] >= 0 && d[c.reg] < bd) { bd = d[c.reg]; best = c; }
    return best;
  };

  // Occupation troops for what has been taken.
  for (const name of ph.garrison ?? []) {
    const r = g.byName[name];
    if (!r || r.ctrl !== nat || r.units.some((u) => u.nat === nat && u.hold)) continue;
    const c = nearest(free().filter((c) => c.kind === 'inf'), r);
    if (!c) continue;
    if (c.reg !== r.id && (!railToward(g, c, r) || c.reg !== r.id)) continue;
    c.hold = true;
  }
  // Small forces kept at a jumping-off point for a later operation.
  const staged = new Set<number>();
  // (The grand campaign: whoever already stands at one of these places stays there. The watch in one harbour is
  // not put on a train to make up the force wanted at the next.)
  if (isOpen(g)) for (const name of Object.keys(ph.staging ?? {})) {
    const r = g.byName[name];
    if (r && allied(g, nat, r.ctrl)) for (const u of r.units) if (u.nat === nat && !u.hold) staged.add(u.id);
  }
  for (const [name, count] of Object.entries(ph.staging ?? {})) {
    const r = g.byName[name];
    if (!r || !allied(g, nat, r.ctrl)) continue;
    const there = r.units.filter((u) => u.nat === nat && !u.hold);
    there.forEach((u) => staged.add(u.id));
    for (let k = there.length; k < count; k++) {
      const c = nearest(free().filter((c) => c.kind === 'inf' && !staged.has(c.id)), r);
      if (!c || !railToward(g, c, r)) break;
      staged.add(c.id);
    }
  }
  const armour = new Set(ph.armour ?? []);
  const assembly = ph.assembly ?? [];
  for (const c of free()) {
    if (staged.has(c.id)) continue;
    const here = g.regions[c.reg].name;
    const mobile = KIND[c.kind].mobile;
    if (mobile && armour.has(here)) continue;
    if (!mobile && assembly.includes(here) && !armour.has(here)) continue;
    let to: Region | null = null;
    if (mobile) to = (ph.armour ?? []).map((nm) => g.byName[nm]).find((r) => r && room(r, c)) ?? null;
    if (!to) {
      // Infantry leaves the armour's assembly areas free while there is room elsewhere.
      const open = assembly.map((nm) => g.byName[nm]).filter((r) => r && room(r, c));
      const pref = mobile ? open : open.filter((r) => !armour.has(r.name)).concat(open.filter((r) => armour.has(r.name)));
      if (!mobile && assembly.includes(here)) continue;
      let bu = 99;
      for (const r of pref) {
        const u = friendlyUnits(g, r, nat).length + (!mobile && armour.has(r.name) ? 10 : 0);
        if (u < bu) { bu = u; to = r; }
      }
    }
    if (to) railToward(g, c, to);
  }
}

// ---- Defend ---------------------------------------------------------------------------

export function defPower(g: Game, c: Corps, r: Region): number {
  return corpsBase(g, c) * KIND[c.kind].def * TERRAIN_DEF[r.terrain];
}

/** Told of each corps the defence's reserve rule finds spare and a place for (`to`): sent there, or `kept` where it stands because a front on the attack counts it. For tests and readings. */
export const reserveWatch: { tell: ((e: { nat: string; corps: Corps; from: Region; to: Region; kept: boolean }) => void) | null } = { tell: null };

function defend(g: Game, nat: string, line = true): void {
  ensureSupply(g);
  const n = g.nations[nat];
  if (n.seaSupply && (!scope || leaving || sideRun)) evacuations(g, nat);

  // Where is the danger, and how well is each place held?
  const N = g.regions.length;
  const threat = new Float32Array(N), held = new Float32Array(N);
  // (The far side: an enemy corps held in its place is no threat, as the staff's own front sums read it (staff.ts
  // `fronts`): the design director's ruling of 05:55Z, 21 November 2026, on Mergui's trace. As built the defence
  // counted a held garrison next door in full: in war 22 Thailand's garrison of Bangkok stood beside an empty Mergui,
  // and Britain's reserve rule marched Burma's whole army out of Rangoon into that strip's end. One staff does not
  // weigh a neighbour two ways. With the far side off the sum is as it was.)
  // (Far-side ground only, the design director's ruling of 08:40Z, 22 November 2026, on Tripoli's trace: the reading
  // applies where the province defended stands on the far side, as the front sums it follows are the far side's
  // (staff.ts `fronts`, form (a)); the old chart's defence, and the Americas', read with the switch on as they do
  // with it off. As built it reached every chart: in war 11 at the book's first stop France's garrison of Tunisia,
  // held at Mareth, no longer read as a threat to an empty Tripoli, so Italy's reserve rule left the Libyan Group at
  // Sidi Barrani where with the switch off it marched for Tripoli; Britain's counter-attack at the frontier read
  // 1.44 for 2.12 and never went, and the war in the desert took another road from its thirteenth month.)
  const far = farOn(g);
  const menace = (u: Corps, defended: Region): boolean => u.kind !== 'fort' && !(far && u.hold && shoreOf(defended) === 2);
  // What this nation has to hold: its own country, and whatever it has taken and occupies.
  // Overseas, the allies hold one front between them and each looks to all of it.
  // A side theatre where the nation has a plan of its own is that army's business, and no concern of the main plan.
  const mine = (r: Region): boolean => (scope ? scope.has(r.id) && allied(g, nat, ctl(g, r)) : !aside(g, r, nat) && (ctl(g, r) === nat || (r.owner === nat && allied(g, nat, ctl(g, r)))));
  // (The enemy under your fog, release 2, staffknows.ts: the threat is what the staff's side can see and has
  // identified next door, and within three marches of the capital what it sees and what it reckons. Null, and the
  // true map, with the switch off.)
  const eye = eyeOf(g, nat);
  // (Countries take their chance, release 2; Brian, 16 December 2026: "I want you to really work well and try and
  // support your allies"; opening.ts `standsBy`.) A friend's own country, where that friend is at war with an enemy
  // of this staff's and still holds the ground: the staff's reserves may go there too, at the weight its loyalty and
  // the friend's need give that ground beside its own. Measured before it was built, over three whole wars: Hungary
  // fell with forty German divisions standing idle within twelve provinces and none on its soil; Romania, Finland,
  // Slovakia and Italy fell with no friend's soldier on theirs. A side theatre's army is its own plan's and stands by
  // nobody. Nothing with the switch off: no province is weighed that was not, and nobody is sent.
  const stood = scope ? null : standsBy(g, nat);
  const friendly = stood ? new Float32Array(N) : null;
  if (stood && friendly) for (const r of g.regions) {
    const w = r.owner !== nat ? stood.get(r.owner) : undefined;
    if (w && ctl(g, r) === r.owner && !aside(g, r, nat)) friendly[r.id] = w;
  }
  const helped = (r: Region): boolean => !!friendly && friendly[r.id] > 0;
  /** A corps this staff sent to stand on a friend's ground: still its own to move, there and home again. */
  const guest = (c: Corps): boolean => g.flags[`hlp:${c.id}`] !== undefined;
  /**
   * The friend's province a lent corps is bound for, while it is still on its way there (`hlpTo`). (Four whole wars
   * followed corps by corps, 22 December 2026: of 98 sent 25 ever stood on the friend's ground. Where no train ran
   * nearer the corps was marked and stayed where it was, an Italian army on the Riviera for 21 months; and a corps
   * that did set off lost its mark on its own ground and was called to another place the month after. So a corps
   * sent keeps on to that friend, and nobody is promised who cannot get there.)
   */
  const boundFor = (c: Corps): Region | null => { const v = g.flags[`hlpTo:${c.id}`]; return v === undefined ? null : g.regions[v] ?? null; };
  const calledOff = (c: Corps): void => { delete g.flags[`hlpTo:${c.id}`]; };
  for (const r of g.regions) {
    if (!mine(r) && !helped(r)) continue;
    for (const j of r.nb) {
      const e = g.regions[j];
      if (!atWar(g, nat, ctl(g, e)) || masked.has(j)) continue; // a garrison the plan leaves to others threatens nobody
      const foes = seenAtk(g, nat, e, eye, (u) => menace(u, r));
      for (const p of foes.slice(0, frontage(r))) threat[r.id] += p;
    }
    for (const u of friendlyUnits(g, r, nat)) held[r.id] += defPower(g, u, r);
  }
  // (Secret operations, release 2; Brian, 9 December 2026: yes to Dummy armies, spyops.ts.) A staff at war with the
  // player weighs a dummy army of his as an army standing beside its ground, and its reserves go that way, until it sees
  // through it. Nothing with the switch off: no province's danger changes.
  const ghosts = phantoms(g, nat);
  for (const [j, p] of ghosts) {
    if (masked.has(j)) continue;
    for (const k of g.regions[j].nb) if (mine(g.regions[k])) threat[k] += p;
  }
  // In free play a staff does not wait for the enemy to reach the gates: the capital is covered against the
  // strongest force he has within three marches of it, as if that force already stood next door.
  if (!scope && isOpen(g) && n.capital >= 0 && mine(g.regions[n.capital]) && threat[n.capital] === 0) {
    const cap = g.regions[n.capital];
    const seen = new Set([cap.id]);
    let ring = [cap.id], worst = 0;
    for (let d = 0; d < 3; d++) {
      const next: number[] = [];
      for (const id of ring) for (const j of g.regions[id].nb) {
        if (seen.has(j)) continue;
        seen.add(j); next.push(j);
        const foes = seenAtk(g, nat, g.regions[j], eye, (u) => menace(u, cap));
        worst = Math.max(worst, foes.slice(0, frontage(cap)).reduce((sum, p) => sum + p, 0));
      }
      ring = next;
    }
    threat[cap.id] = worst;
  }
  const importance = (r: Region): number => 1 + 0.5 * r.vp + (r.cap ? 4 : 0);
  // A sector handed over to an ally is his to hold: no reserves go there.
  // Nor into ground the plan is giving up.
  const need = (r: Region): number => (entrusted.has(r.id) || given.has(r.id) ? 0 : importance(r) * Math.max(0, 1.3 * threat[r.id] - held[r.id]));

  // Ground worth fighting to get back: the nation's own, its allies', and what it held until the enemy took it.
  const lost = (r: Region): boolean => allied(g, nat, r.owner) || r.prev === nat;
  // A slow command needs a month to organise any answer to ground it has just lost.
  const late = (r: Region): boolean => n.slowCommand && r.since >= g.turn;
  // (The far side: a corps that a front on the attack counts is no reserve, the design director's 21:18Z of
  // 21 November 2026. A staff weighs a front by its members, and its word for the main front in China in June 1944
  // was "pushed"; but the reserve rule knew a threat next door and a need elsewhere and nothing of the front, so at
  // the book's stop, once a garrison row was the third corps at Changsha, it marched the push's centre (the 34th,
  // 58th and 68th Divisions) two provinces back to Shasi the month before Hengyang opened, and the one corps left
  // beside Hengyang read one to one for six months. A staff never weighs by one map and fights by another: the
  // members of a far-side front whose offensive is on are not spare, whoever arrives beside them. The steps into
  // empty ground and the open door, above the rule, are as they were. A side theatre's army is its own staff's.)
  let onAttack: ((c: Corps) => boolean) | null | undefined;
  const counted = (c: Corps): boolean => {
    if (!far || scope) return false;
    if (onAttack === undefined) onAttack = attackMembers(g, nat, (r) => aside(g, r, nat));
    return !!onAttack?.(c);
  };
  const movers = g.corps.filter((c) => c.nat === nat && !c.hold && !c.dyle && c.kind !== 'fort' && c.ap > 0);
  // (What the staff has on friends' ground already, and the most it may have there: asked only where a friend is stood by.)
  let lent = -1, most = 0;
  const asks = helpAsks();
  // (A corps back on its staff's own ground is lent to nobody: it is a reserve like any other again. One still on
  // its way out to a friend is not back. With nobody stood by any more, nobody is on his way.)
  // (The mark holds the month of its last step toward him: a corps on its way that made none last month, held in the
  // line or taken for an attack, is on its way no more. A side theatre's staff stands by nobody and calls nobody
  // off: the journeys are the main staff's, and a country with an army in Africa has them like any other.)
  for (const c of g.corps) {
    if (c.nat !== nat || c.reg < 0 || !guest(c)) continue;
    if (!scope && boundFor(c) && (!friendly || g.turn - g.flags[`hlp:${c.id}`] > 1)) calledOff(c);
    if (!boundFor(c) && mine(g.regions[c.reg])) delete g.flags[`hlp:${c.id}`];
  }
  const mayHelp = (): boolean => {
    if (lent < 0) {
      lent = 0;
      let field = 0;
      for (const c of g.corps) if (c.nat === nat && !c.dead && c.kind !== 'fort') { field++; if (guest(c)) lent++; }
      most = Math.floor(asks.most * field);
    }
    return lent < most;
  };
  for (const c of movers) {
    if (c.dead || c.ap <= 0 || massed.has(c.id)) continue;
    const here = g.regions[c.reg];
    // Abroad on an ally's ground: stand where the plan put it. A corps the staff itself sent to stand by a friend is
    // still its own to move.
    const away = !mine(here);
    if (away && !guest(c)) continue;

    // Step back into ground the enemy has left empty behind his spearheads. An army overseas that its plan
    // has told to stand quiet stays where it is: it is being saved for a set-piece battle, not a scramble.
    if (!(scope && quiet)) {
      const others = friendlyUnits(g, here, nat).length > 1 || threat[here.id] === 0;
      const gap = here.nb.map((j) => g.regions[j]).find((r) => atWar(g, nat, ctl(g, r)) && lost(r) && !late(r) && !hostileUnits(g, r, nat).length && c.ap >= Math.min(moveCost(g, c, r), 4) && (allowed(g, r) || forsaken(g, nat, r)));
      if (gap && others && moveCorps(g, c, gap)) continue;
    }
    // An army standing on the defensive keeps a continuous line: an empty place in it is an open door, and a
    // neighbour with three corps or more sends one to shut it. A slow command does not see the gap in time,
    // and an army on the attack accepts gaps behind its spearheads.
    if (line && !n.slowCommand && friendlyUnits(g, here, nat).length >= 3) {
      const door = here.nb.map((j) => g.regions[j]).find((r) => mine(r) && !given.has(r.id) && threat[r.id] > 0 && !friendlyUnits(g, r, nat).length && c.ap >= Math.min(moveCost(g, c, r), 4));
      if (door) {
        const was = defPower(g, c, here);
        if (moveCorps(g, c, door)) { held[here.id] -= was; held[door.id] += defPower(g, c, door); continue; }
      }
    }
    let spared = 0;
    if (entrusted.has(here.id)) {
      // An ally has taken this stretch over: one corps stays to stiffen him, the rest are free for the plan's own business.
      // In a theatre nobody stays: the army goes back inside its own boundary.
      if (!scope && here.units.filter((u) => u.nat === nat && u.kind !== 'fort').length <= 1) continue;
      spared = defPower(g, c, here);
    } else if (threat[here.id] > 0) {
      // In the line. It can be spared only if the place stays well held without it.
      spared = defPower(g, c, here);
      if (friendlyUnits(g, here, nat).length <= 2 || held[here.id] - spared < 1.6 * threat[here.id]) continue;
    }

    // A reserve: go where the line is thinnest for what it protects.
    const d = hops(g, here.id, (r) => allied(g, nat, ctl(g, r)) && within(r));
    // (On a province of the player's no place is taken that he would miss.)
    const roomOn = (r: Region): boolean => fits(g, r, nat, [c], { rows: placed(g, r, nat).length, slack: r.owner === g.human && !mine(r) ? -asks.room : 0 });
    // (Where it can get to: within a month's march of where it stands, or of where one train ride can set it down,
    // by ways its march could take, round a province packed full or closed to it. `railToward`, `walkToward`.)
    let near: Int16Array | null = null;
    const gets = (r: Region): boolean => {
      if (!near) {
        near = new Int16Array(N).fill(-1);
        const q = [here.id];
        near[here.id] = 0;
        if (!scope && !n.slowCommand && c.ap >= 4) for (const id of railReach(g, c)) if (near[id] < 0 && hasRoom(g, g.regions[id], c)) { near[id] = 0; q.push(id); }
        for (let i = 0; i < q.length; i++) {
          if (near[q[i]] >= asks.march) continue;
          for (const j of g.regions[q[i]].nb) {
            const x = g.regions[j];
            if (near[j] >= 0 || !allied(g, nat, ctl(g, x)) || !within(x) || !fits(g, x, nat, [c], { rows: placed(g, x, nat).length }) || blocked(g, c, x)) continue;
            near[j] = near[q[i]] + 1;
            q.push(j);
          }
        }
      }
      return near[r.id] >= 0;
    };
    /** The place that calls loudest: anywhere the staff may send it, or on one friend's ground alone; `sure`, a friend's ground only where the corps can get to it. */
    const pick = (only: string | null, sure: boolean): Region | null => {
      let to: Region | null = null, bs = 0;
      for (const r of g.regions) {
        // (A held row that answers on its own ground this month is a reserve for that ground and no other: it does not
        // leave its post for a place it may not go. `withAnswer`. Nobody is tied where `answersHere` reads nothing.)
        const own = mine(r);
        if ((!own && !(friendly && friendly[r.id] > 0)) || d[r.id] <= 0 || !fits(g, r, nat, [c], { rows: placed(g, r, nat).length }) || offHome(c, r)) continue;
        if (only !== null && (own || r.owner !== only)) continue;
        // (A friend's ground at its weight beside the staff's own, and no further off than a neighbour's line; no more
        // corps abroad than the staff may spare; and on a province of the player's no place taken that he would miss.)
        if (!own && (d[r.id] > asks.reach || (!guest(c) && !mayHelp()) || !roomOn(r))) continue;
        const s = (own ? 1 : friendly![r.id]) * need(r) / (1 + 0.5 * d[r.id]);
        if (s > bs && (own || !sure || gets(r))) { bs = s; to = r; }
      }
      return to;
    };
    // (A corps on its way to a friend keeps on to him: a staff that sends a corps and calls it elsewhere the month
    // after helps nobody. Arrived on his ground it is on its way no more. While he is stood by and holds ground it
    // can get to, it goes where his line is thinnest now, or on to the province it was sent for; else it is called off.)
    let aim = guest(c) ? boundFor(c) : null;
    if (aim && helped(here) && here.owner === aim.owner) { calledOff(c); aim = null; }
    let to: Region | null = null;
    if (aim) {
      to = pick(aim.owner, true) ?? (helped(aim) && d[aim.id] > 0 && roomOn(aim) && !offHome(c, aim) && gets(aim) ? aim : null);
      if (!to) { calledOff(c); aim = null; }
    }
    // (Nobody is sent to a friend he cannot get to. A corps that stands on a friend's ground moves along his line as it did.)
    if (!aim) to = pick(null, !helped(here));
    if (!to) {
      // Nothing calls for it: a corps lent to a friend who has fallen, made peace or is no longer stood by goes home.
      if (away && !helped(here) && n.capital >= 0 && d[n.capital] > 0) {
        if (!railToward(g, c, g.regions[n.capital])) walkToward(g, c, g.regions[n.capital]);
      }
      // (On its own ground with nowhere to go it is lent to nobody.)
      if (guest(c) && mine(g.regions[c.reg])) { delete g.flags[`hlp:${c.id}`]; calledOff(c); lent = -1; }
      continue;
    }
    // (The far side: what a front on the attack counts stays with its front.)
    const kept = counted(c);
    reserveWatch.tell?.({ nat, corps: c, from: here, to, kept });
    if (kept) continue;
    const before = c.reg;
    // There are no railways in the desert: overseas, everything marches.
    // (For a friend's ground a corps no train takes nearer marches, where the place is within a few days' march.)
    const abroad = !mine(to);
    if (!scope && !n.slowCommand && d[to.id] > 2 && c.ap >= 4) { if (!railToward(g, c, to) && abroad && d[to.id] <= asks.march) walkToward(g, c, to); }
    else if (!abroad || d[to.id] <= asks.march) walkToward(g, c, to);
    if (c.reg !== before) { held[here.id] -= spared; held[to.id] += defPower(g, c, to); }
    // (Sent to stand by a friend it is marked as lent, and counted against what the staff may spare, once it has set
    // off: a corps that no train and no road took a step nearer is promised to nobody, and one on its way that makes
    // no step in a whole month is called off: not one the staff looks at a second time in the month of its step.
    // Until it stands on the friend's ground the mark keeps where it is bound. Home again, it is lent to nobody.)
    if (abroad) {
      const now = g.regions[c.reg];
      if (c.reg === before) {
        if (g.flags[`hlp:${c.id}`] !== g.turn) {
          calledOff(c);
          // (Stopped on the way, on ground that is neither its own country's nor the friend's, it turns for home.)
          if (away && !helped(here) && n.capital >= 0 && d[n.capital] > 0 && !railToward(g, c, g.regions[n.capital])) walkToward(g, c, g.regions[n.capital]);
        }
      }
      else {
        if (!guest(c)) { lent++; helpTold(g, nat, c.name, to); }
        g.flags[`hlp:${c.id}`] = g.turn;
        if (helped(now) && now.owner === to.owner) calledOff(c); else g.flags[`hlpTo:${c.id}`] = to.id;
      }
    } else if (guest(c) && mine(g.regions[c.reg])) { delete g.flags[`hlp:${c.id}`]; calledOff(c); lent = -1; }
  }

  // Counter-attack where the odds are clearly good. A counter-attack answers a fresh loss: ground
  // the enemy has held for months is a matter for a planned offensive, not for the local commander.
  for (const r of g.regions) {
    if (!n.alive || quiet) return;
    if (scope && !scope.has(r.id)) continue;
    // (A town of the nation's own side under siege is relieved whenever the odds allow, however long the siege has lasted.)
    const shut = besieged(g, r) && allied(g, nat, r.ctrl);
    if (!atWar(g, nat, ctl(g, r)) || !lost(r) || (!shut && (late(r) || g.turn - r.since > COUNTER_WINDOW)) || !hostileUnits(g, r, nat).length || !allowed(g, r) || shutTo(g, nat, r)) continue;
    // Troops that have already fought this month are in no state to be thrown straight into another attack.
    // In free play the force a staff keeps at a place stays there: it is not thrown into a counter-attack next door.
    const kept = isOpen(g) ? massed : null;
    const near = g.corps.filter((c) => c.nat === nat && !c.hold && c.kind !== 'fort' && c.ap > 0 && !c.fought && c.org >= 0.6 && !kept?.has(c.id) && g.regions[c.reg].nb.includes(r.id) && !offFront(g, c, r) && !offHome(c, r));
    // (In a main effort's month one corps stays in a city or port next to the enemy, here as in the attacks: `cityBound`. All may go with the far side off.)
    const free = guardsStay(g, nat, near);
    const cut = limitAttackers(g, free, r);
    // (The local commander's tanks do not go alone at a gunned line any more than the army's: the infantry next door goes in with them, or he waits.)
    const pool = cut.length ? footBeside(g, cut, free, r) ?? [] : [];
    // Overseas a local counter-stroke sends two corps in to hold what it wins: the rest keep the door open behind them.
    // (The grand campaign: an army goes to the relief of a town at shorter odds than it would counter-attack, and of its capital at shorter still.)
    const bar = shut && siegeRules(g) ? reliefBar(g, r) : 1.8;
    if (pool.length && assessAs(g, nat, pool, r).odds >= bar) resolveBattle(g, pool, r, scope ? { occupy: 2 } : {});
  }
}

/**
 * The grand campaign: the odds at which a staff goes to the relief of a besieged town of its own side, the garrison's
 * sortie counted in them: a capital's, and a great city's like a capital's (ruling 139), are the shorter.
 */
export const reliefBar = (g: Game, r: Region): number => (townSize(g, r) === 'capital' || greatCity(g, r) ? SIEGE.ai.relief.capital : SIEGE.ai.relief.other);

/**
 * True for ground the enemy has abandoned altogether: an island of his behind the front with none of his troops
 * anywhere on it. An army kept strictly to its orders may still walk in and take such a place back.
 */
function forsaken(g: Game, nat: string, r: Region): boolean {
  const seen = new Set([r.id]);
  const q = [r.id];
  for (let i = 0; i < q.length; i++) {
    if (q.length > 12) return false; // too big to be an island: this is the enemy's country, not a pocket he left
    const x = g.regions[q[i]];
    if (hostileUnits(g, x, nat).length) return false;
    for (const j of x.nb) if (!seen.has(j) && atWar(g, nat, g.regions[j].ctrl)) { seen.add(j); q.push(j); }
  }
  return true;
}

/**
 * By rail to a region. In the grand campaign, where the line may be cut on the way, as near to it as the trains
 * still run: the corps marches on from the end of the line next month.
 */
function railToward(g: Game, c: Corps, to: Region): boolean {
  if (railCorps(g, c, to)) return true;
  if (!groundRules(g) || c.ap < 4) return false;
  const reach = railReach(g, c);
  if (!reach.size) return false;
  const d = hops(g, to.id, (r) => allied(g, c.nat, ctl(g, r)));
  let best: Region | null = null, bd = d[c.reg] < 0 ? 1e9 : d[c.reg];
  for (const id of reach) {
    const r = g.regions[id];
    if (d[id] < 0 || d[id] >= bd || !hasRoom(g, r, c)) continue;
    best = r; bd = d[id];
  }
  return !!best && railCorps(g, c, best);
}

function walkToward(g: Game, c: Corps, to: Region): void {
  // The way there, going round any region too packed with troops to march through.
  const d = hops(g, to.id, (r) => allied(g, c.nat, ctl(g, r)) && within(r) && (r.id === c.reg || fits(g, r, c.nat, [c], { rows: placed(g, r, c.nat).length })));
  for (let step = 0; step < 6 && c.ap > 0 && c.reg !== to.id; step++) {
    let next: Region | null = null;
    for (const j of g.regions[c.reg].nb) {
      if (d[j] < 0 || d[j] >= d[c.reg]) continue;
      const r = g.regions[j];
      if (!fits(g, r, c.nat, [c], { rows: placed(g, r, c.nat).length }) || blocked(g, c, r)) continue;
      if (!next || d[j] < d[next.id]) next = r;
    }
    if (!next || !moveCorps(g, c, next)) return;
  }
}

/** An expeditionary corps goes home when it is cut off, broken, or its host is collapsing. */
export function wantsOut(g: Game, c: Corps): boolean {
  if (g.regions[c.reg].owner === c.nat || c.dead || onFront(c)) return false;
  // On the far side a corps the book stands on a station is the book's and not the staff's (stations.ts, `put`): its
  // withdrawals are the table's own steps, and the staff does not lift it off between them, cut off or broken as it
  // may be. The book acts before the staff, as it does for the corps of a dated attack still to come (hop, below).
  // (The design director's ruling of 08:20Z, 22 November 2026: the 2/15th Punjab, on its march through Dutch Borneo
  // by the book, stood at Sintang in February 1942 with its order at 0.19; its staff walked it to Bandjermasin and
  // sailed it to London, and in March the book stood it at Sampit again, from London.) Nobody is on a station at a
  // stop that keeps no book, or once the book lets go.
  if (farOn(g) && c.bookWorks !== undefined) return false;
  // The men of a second front went ashore to stay: they come off only when cut off or broken.
  if (g.flags[`sf:${c.id}`]) return !c.supplied || c.org < 0.3;
  if (theatreOf(g, c) >= 0) {
    // An army with a plan of its own in a side theatre is there to stay, unless that plan is to get out once the
    // front has gone: then it leaves when the enemy holds one of the places the plan names, when it is cut off,
    // or when the country it stands in has fallen. Whoever is already in one of the theatre's havens stays there.
    if (!scope || !leaving || !scope.has(c.reg) || havensOf(g.regions[c.reg]).includes(g.regions[c.reg].name)) return false;
    return !c.supplied || !g.nations[g.regions[c.reg].owner].alive || leaving.when.some((nm) => !!g.byName[nm] && atWar(g, c.nat, g.byName[nm].ctrl));
  }
  // Beyond Europe, an army on ground it has taken from a country it is still at war with, or in the field round one of
  // that country's towns it besieges, is nobody's guest: it holds its conquest or keeps its siege, and comes off only
  // when cut off or broken. (Japan in China has no ally on the continent to be its host, and without this its whole
  // army sailed home in September 1939; reading the province's holder alone, a besieger sailed home while the town
  // held: ruling 224, b387. Reading the field's alone, a garrison besieged in a town it took would.) Europe keeps the
  // host rule below.
  const here = g.regions[c.reg];
  if (beyondEurope(here) && (here.ctrl === c.nat || fieldCtrl(g, here) === c.nat) && atWar(g, c.nat, here.owner)) return !c.supplied || c.org < 0.3;
  // On the far side of the world nobody is the Continent's guest. The host rule below asks for the biggest ally on a
  // continent and a road to his capital: Japan's army in Manchukuo found Germany there the month Japan fought beside
  // the Axis, no road from Mukden to Berlin, and sailed home in December 1941; the Dutch garrison of Java, kept at
  // its post under Britain's colours (ruling 199(b)), sailed for England in June 1940; the Australians in Malaya would
  // have followed. A corps on ground beyond the old chart's far shore stays where its staff put it, and comes off
  // only when cut off or broken. (None stands there while the far side's switch is off.)
  if (shoreOf(here) === 2) return !c.supplied || c.org < 0.3;
  // Nor is a corps of a country beyond Europe on an ally's ground in the Americas (the Pacific playtester's finding
  // 5, 19 November 2026): an American corps that marched into Canada found its host in Moscow, no road there, and was
  // lifted off the beaches of Prince Rupert month after month at a quarter of its strength each time. With the far
  // side on, the armies of the Americas and of the far side's countries stand on friendly ground of their own
  // hemisphere as on the far side's. Britain's, whose capital is on the old chart, keep the host rule.
  if (farOn(g) && shoreOf(here) === 1 && beyondEurope(g.nations[c.nat].capital) && allied(g, c.nat, ctl(g, here))) return !c.supplied || c.org < 0.3;
  // A corps a dated row sent to fight beside a country (its row's war names it: Creforce and W Force, for Greece) is that
  // country's guest on its ground. It comes off when cut off or broken, or when that country has fallen or is collapsing,
  // and on one of the theatre's havens it holds on through the collapse, as Creforce did on Crete. (Read against the
  // biggest ally alone, the expedition took fallen France for its host and sailed home the month it landed: playtest
  // war 17, Creforce in London from November 1940.)
  const guest = g.nations[here.owner];
  if (guest && aidOf(c).includes(here.owner) && allied(g, c.nat, here.owner) && guest.alive) {
    if (!c.supplied || c.org < 0.3) return true;
    return !havensOf(here).includes(here.name) && collapseScore(g, here.owner) >= 0.7 * guest.resilience;
  }

  // The host is the biggest continental ally. If it has fallen, there is nothing left to stay for.
  let host: string | null = null, size = 0;
  for (const n of Object.values(g.nations)) {
    if (n.id === c.nat || n.dormant || !allied(g, c.nat, n.id) || n.capital < 0 || n.seaSupply) continue;
    if (n.armyPeak > size) { size = n.armyPeak; host = n.id; }
  }
  // A corps the plan sent overseas stays for the length of the operation, unless it is cut off,
  // broken, or the country it came to help, or the main ally on the Continent, has fallen.
  const until = g.flags[`exp:${c.id}`];
  if (until !== undefined && g.turn <= until) return !c.supplied || c.org < 0.3 || !host || !g.nations[host].alive || !g.nations[g.regions[c.reg].owner].alive;
  if (!c.supplied || c.org < 0.45 || !host || !g.nations[host].alive) return true;
  const H = g.nations[host];
  const d = hops(g, c.reg, (r) => allied(g, c.nat, ctl(g, r)));
  return d[H.capital] < 0 || collapseScore(g, host) >= 0.7 * H.resilience;
}

function evacuations(g: Game, nat: string): void {
  ensureSupply(g);
  // (A held row that answers on its own ground this month is not taken off it by sea, cut off or broken as it may be:
  // it was freed for that ground's defence and no further (`withAnswer`; the design director's B11 of 25 November
  // 2026, "not beyond it", as a home row that answers never sails). As first built the tie barred its marches and
  // its trains and not this step: Japan's 6th Army, a held row answering in Manchukuo, was lifted off the quay at
  // Chinchow and ended its month in Tokyo, a held row there. The skeptic's finding. This step reads no hold, so a
  // held row that does not answer is lifted off as it always was. Nobody is tied where `answersHere` reads nothing.)
  const out = g.corps.filter((c) => c.nat === nat && (!scope || scope.has(c.reg)) && !tied.has(c.id) && wantsOut(g, c));
  if (!out.length) return;
  const stuck: Corps[] = [];
  for (const c of out) {
    if (!g.regions[c.reg].port) {
      const d = hops(g, c.reg, (r) => allied(g, c.nat, ctl(g, r)) && within(r));
      let port: Region | null = null;
      for (const r of g.regions) {
        if (!r.port || r.owner === c.nat || d[r.id] < 0 || !fits(g, r, c.nat, [c], { rows: placed(g, r, c.nat).length })) continue;
        if (!port || d[r.id] < d[port.id]) port = r;
      }
      if (port) walkToward(g, c, port);
    }
    if (g.regions[c.reg].port) evacuate(g, c); else stuck.push(c);
  }
  // No way to the sea: fight a way through to the nearest port.
  for (let tries = 0; tries < 3; tries++) {
    const trapped = stuck.filter((c) => !c.dead && c.ap > 0 && g.regions[c.reg].owner !== nat);
    if (!trapped.length) return;
    let goal: Region | null = null, most = 0;
    for (const r of g.regions) {
      if (!r.port || !atWar(g, nat, r.ctrl) || lineShut(g, nat, r)) continue;
      const k = trapped.filter((c) => g.regions[c.reg].nb.includes(r.id)).length;
      if (k > most) { most = k; goal = r; }
    }
    if (!goal) return;
    const force = limitAttackers(g, trapped.filter((c) => g.regions[c.reg].nb.includes(goal!.id)), goal);
    // Nobody who can get at the port (tanks below a mountain, a river with its bridges down): there is no way out this month.
    if (!force.length) return;
    if (hostileUnits(g, goal, nat).length) {
      if (assessAs(g, nat, force, goal).odds < 1) return;
      if (!resolveBattle(g, force, goal).taken) return;
    } else if (!moveCorps(g, force.find((c) => mayEnter(g, c, goal!)) ?? force[0], goal)) return;
    for (const c of trapped) {
      if (c.dead) continue;
      if (c.reg !== goal.id && g.regions[c.reg].nb.includes(goal.id)) moveCorps(g, c, goal);
      if (c.reg === goal.id) evacuate(g, c);
    }
  }
}
