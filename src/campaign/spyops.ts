// Secret operations (release 2; Brian, 9 December 2026 20:49Z "yes to add", confirmed 23:02Z: yes to three spy ideas,
// "Dummy armies", "Arm the resistance" and "Prisoner swaps"). The numbers and their rules' words are in
// data/campaign/spyops.json.
//
// DUMMY ARMIES: rubber tanks, empty tents and a radio unit playing an army's traffic make a province of the player's
// on the front look like a big army gathering there. The computer's staffs at war with him weigh it as real and send
// their reserves toward it (ai.ts defend), until one of them sees through it. Like a scarecrow: the crows stay off the
// field it stands in, and the more of them that land near it, the sooner one notices it never moves.
// ARM THE RESISTANCE: an agent in occupied ground calls for rifles to be dropped to the partisans by night. They burn
// more of the occupier's supply columns there for months (columns.ts partisansAt); the drop brings the agent into the
// open for a month.
// PRISONER SWAPS: an agent caught abroad is held, not lost; an enemy agent his hunters arrest is held by him. One for
// one, his comes home with all its experience. At war a prisoner may be shot; at peace it is sent home after its term.
//
// The grand campaign only, and only ever for or against the player's own service, like the rest of the secret war.
// Each part has its own switch in g.flags, 'ops:dummy', 'ops:arms', 'ops:swap': the release 2 ship list sets them,
// Options turns them off or on in any month. With all three off nothing here is read, no die is thrown, and every war
// plays out exactly as before. The hooks: intel.ts (caught, arrested, the month, the chance of being caught), ai.ts
// (the defence's danger), columns.ts (the partisans).

import data from '../../data/campaign/spyops.json';
import { Rng, hashString } from '../core/rng';
import { KIND, type Agent, type DummyArmy, type FoeAgent, type Game, type HeldAgent, type HeldFoe, type Region } from './types';
import { allied, atWar, headline, placeName, theName } from './game';
import { inOrAt } from './towns';
import { BUDGET } from './economy';
import { atkPower } from './ai';
import { columnsOn } from './columns';
import { INTEL, SIGHT, abroad, agentById, agentsOf, atWork, homeBase, intelRules, mostAgents, note } from './intel';
import { countWorth, staffEye } from './staffknows';
import { dropReach } from './spycraft';
import { armedAgainst, staffOffers, staffSpares } from './spystaff';
import { checksBar, checksBitten, checksHelp } from './staffchecks';

export const SPYOPS = data as unknown as {
  dummy: { cost: number; months: number; most: number; corps: number; blown: number; watcher: number };
  arms: { cost: number; months: number; add: number; near: number; risk: number };
  swap: { shot: number; sentence: number };
};
const D = SPYOPS.dummy, A = SPYOPS.arms, S = SPYOPS.swap;

// ---- The switches ---------------------------------------------------------------------------------------

/** Dummy armies are in this campaign. */
export const dummyOn = (g: Game): boolean => intelRules(g) && g.flags['ops:dummy'] === 1;
/** Arming the resistance is in this campaign. */
export const armsOn = (g: Game): boolean => intelRules(g) && g.flags['ops:arms'] === 1;
/** Prisoner swaps are in this campaign. */
export const swapOn = (g: Game): boolean => intelRules(g) && g.flags['ops:swap'] === 1;

const setFlag = (g: Game, key: string, on: boolean): boolean => {
  if (!intelRules(g)) return false;
  if (on) g.flags[key] = 1; else delete g.flags[key];
  return true;
};
/** The Options switch for dummy armies. Off, the enemy weighs none of them; on again, those still standing count. */
export const setDummyRule = (g: Game, on: boolean): boolean => setFlag(g, 'ops:dummy', on) && dummyOn(g) === on;
/** The Options switch for arming the resistance. Off, no rifles are dropped and the partisans fight as before. */
export const setArmsRule = (g: Game, on: boolean): boolean => setFlag(g, 'ops:arms', on) && armsOn(g) === on;
/** The Options switch for prisoner swaps. Off, an agent caught is lost and one arrested is ended, as before. */
export const setSwapRule = (g: Game, on: boolean): boolean => setFlag(g, 'ops:swap', on) && swapOn(g) === on;

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`spyops:${g.seed}:${key.join(':')}`)).next();

// ---- Dummy armies ---------------------------------------------------------------------------------------

/** What a dummy army costs, as the interface shows money. */
export const dummyCost = (): number => Math.round(D.cost * BUDGET.scale);

/** The countries at war with this one whose ground borders the province. */
function foesBeside(g: Game, nat: string, r: Region): string[] {
  const out = new Set<string>();
  for (const j of r.nb) { const c = g.regions[j].ctrl; if (c && atWar(g, nat, c)) out.add(c); }
  return [...out].sort();
}

/** The enemy divisions standing in the provinces beside this one: what a dummy army there is meant to draw. */
export function facing(g: Game, nat: string, reg: number): number {
  let n = 0;
  for (const j of g.regions[reg].nb) for (const c of g.regions[j].units) if (!c.dead && c.kind !== 'fort' && atWar(g, nat, c.nat)) n += c.divs;
  return Math.round(n);
}

/** The player's dummy armies still standing. */
export const dummiesOf = (g: Game, nat: string | null = g.human): DummyArmy[] =>
  nat && dummyOn(g) ? (g.intel.dummies ?? []).filter((d) => d.nat === nat && d.until >= g.turn) : [];

/** Why a dummy army cannot be set out on this province now, or null. */
export function whyNotDummy(g: Game, nat: string, reg: number): string | null {
  if (!dummyOn(g)) return 'Dummy armies are switched off in Options.';
  const r = g.regions[reg];
  if (!r) return 'Click a province of yours on the front first.';
  if (r.ctrl !== nat && !allied(g, r.ctrl, nat)) return `${placeName(r.name, true)} is not your ground: a dummy army stands on a province you hold.`;
  if (!foesBeside(g, nat, r).length) return `${placeName(r.name, true)} is not on a front: no enemy holds ground beside it, so nobody would see the dummy army.`;
  const mine = dummiesOf(g, nat);
  if (mine.some((d) => d.reg === reg)) return `A dummy army already stands ${inOrAt(r)}.`;
  // (The enemy checks your dummy armies, release 2, staffchecks.ts: once bitten. Null with its switch off.)
  const bitten = checksBar(g, reg);
  if (bitten) return bitten;
  if (mine.length >= D.most) return `You have ${D.most === 1 ? 'a dummy army' : `${D.most} dummy armies`} out already: the radio units and the rubber tanks are all in use.`;
  if ((g.nations[nat]?.pp ?? 0) < D.cost) return `A dummy army costs ${dummyCost().toLocaleString('en-US')}. The treasury does not have it.`;
  return null;
}

/** Sets out a dummy army on the province: from now on the enemy beside it weighs it as an army, for the months it stands. */
export function buildDummy(g: Game, nat: string, reg: number): DummyArmy | null {
  if (whyNotDummy(g, nat, reg)) return null;
  const r = g.regions[reg];
  g.nations[nat].pp -= D.cost;
  const id = g.intel.dummyNext ?? 1;
  g.intel.dummyNext = id + 1;
  const d: DummyArmy = { id, nat, reg, built: g.turn, until: g.turn + D.months - 1, faced: facing(g, nat, reg) };
  (g.intel.dummies ??= []).push(d);
  note(g, { name: '', nat }, reg, 'dummy', `Rubber tanks, empty tents and a radio unit playing an army's traffic are set out ${inOrAt(r)}. ${upFirst(listWords(foesBeside(g, nat, r).map((f) => theName(g.nations[f]))))} will see an army gathering there.`, true);
  return d;
}

/** How strong a typical corps of this country is in attack, as the computer's staffs weigh one: 0 where it has none. */
function typicalCorps(g: Game, nat: string): number {
  let sum = 0, n = 0;
  for (const c of g.corps) if (c.nat === nat && !c.dead && c.kind !== 'fort') { sum += atkPower(g, c); n++; }
  return n ? sum / n : 0;
}

/**
 * What the computer's staff of this country believes stands in each province of the player's where a dummy army of his
 * stands, in its own measure of attack power: the dummy armies of countries at war with it on ground they still hold.
 * Empty for the player's own country, and with the switch off. Read by ai.ts defend.
 *
 * (The enemy under your fog, release 2, staffknows.ts.) Under the fog a dummy army is believed only where the staff's
 * side can see the province, as the enemy's own is shown to the player by his forward posts; and it is taken for so
 * many corps of the staff's own guess (staffknows.ts countWorth), not for his army's true average.
 */
export function phantoms(g: Game, viewer: string): Map<number, number> {
  const out = new Map<number, number>();
  if (!dummyOn(g) || viewer === g.human || !g.intel.dummies?.length) return out;
  const eye = staffEye(g, viewer, 'cautious');
  for (const d of g.intel.dummies ?? []) {
    if (d.until < g.turn || !atWar(g, viewer, d.nat)) continue;
    const c = g.regions[d.reg]?.ctrl;
    if (c !== d.nat && !allied(g, c, d.nat)) continue;
    if (eye && eye.sight[d.reg] === SIGHT.none) continue;
    const p = eye ? countWorth(g, eye, d.nat, D.corps) * KIND.inf.atk : D.corps * typicalCorps(g, d.nat);
    if (p > 0) out.set(d.reg, (out.get(d.reg) ?? 0) + p);
  }
  return out;
}

/** The month of the player's dummy armies: those whose time is up are packed away, those lost go, and any may be seen through. */
function dummyMonth(g: Game, nat: string): void {
  const list = g.intel.dummies;
  if (!list?.length) return;
  const watched = new Set((g.intel.foes ?? []).filter((f: FoeAgent) => f.kind === 'watch' && f.strike <= g.turn).map((f) => f.reg));
  for (const d of [...list].sort((x, y) => x.id - y.id)) {
    if (d.nat !== nat) continue;
    const r = g.regions[d.reg];
    if (r.ctrl !== nat && !allied(g, r.ctrl, nat)) {
      list.splice(list.indexOf(d), 1);
      note(g, { name: '', nat }, d.reg, 'dummy', `The dummy army ${inOrAt(r)} is lost with the province.`, false);
      continue;
    }
    if (d.until < g.turn) {
      list.splice(list.indexOf(d), 1);
      note(g, { name: '', nat }, d.reg, 'dummy', `The dummy army ${inOrAt(r)} is packed away. ${drawnWords(g, d)}`, true);
      continue;
    }
    if (d.built === g.turn) continue;
    const eyes = watched.has(d.reg) || r.nb.some((j) => watched.has(j));
    if (draw(g, g.turn, 'blown', d.id) < (eyes ? D.watcher : D.blown)) {
      list.splice(list.indexOf(d), 1);
      // (The enemy checks your dummy armies, release 2, staffchecks.ts: once bitten. '' with its switch off.)
      const bitten = checksBitten(g, d.reg);
      const text = `The enemy has seen through the dummy army ${inOrAt(r)}${eyes ? ': one of its agents watches that ground' : ''}. The rubber tanks are packed away.${bitten}`;
      note(g, { name: '', nat }, d.reg, 'dummy', text, false);
      // (With that rule working the line has a title of its own, as its own checks' line has: the month's card carries it.)
      headline(g, 'info', text, nat, d.reg, bitten ? { head: `Your dummy army ${inOrAt(r)} is seen through` } : undefined);
    }
  }
}

/**
 * The enemy divisions beside a dummy army now and when it was set out, in a sentence. (The Mac's pictures, 9 December
 * 2026: the count is not all the dummy's doing, since the enemy brings troops up for its own reasons too, so the line
 * says what stands there and claims nothing.)
 */
export function drawnWords(g: Game, d: DummyArmy): string {
  const now = facing(g, d.nat, d.reg);
  const word = (n: number): string => `${n} division${n === 1 ? '' : 's'}`;
  return now === d.faced ? `The enemy beside it has ${word(now)}, as when it was set out.` : `The enemy beside it has ${word(now)} now; it had ${d.faced} when it was set out.`;
}

// ---- Arm the resistance ----------------------------------------------------------------------------------

/** What a drop of rifles costs, as the interface shows money. */
export const armsCost = (): number => Math.round(A.cost * BUDGET.scale);

/** True where the province is occupied ground the agent's country could raise partisans in: held by an enemy, its people not the occupier's. */
export function occupied(g: Game, nat: string, r: Region): boolean {
  return !!r.owner && r.owner !== r.ctrl && atWar(g, nat, r.ctrl) && !allied(g, r.owner, r.ctrl);
}

/** Why the agent cannot call for rifles for the partisans now, or null. */
export function whyNotArm(g: Game, nat: string, id: number): string | null {
  if (!armsOn(g)) return 'Arming the resistance is switched off in Options.';
  const a = agentById(g, nat, id);
  if (!a) return 'There is no such agent.';
  if (!atWork(g, a)) return `${a.name} is not yet at work.`;
  const r = g.regions[a.reg];
  if (!abroad(g, a) || !occupied(g, nat, r)) return 'Partisans are armed in occupied ground: a province an enemy holds whose people are not its own. Send the agent to one.';
  if (!columnsOn(g)) return 'The supply columns are switched off in Options: the partisans would have no enemy columns to ambush.';
  if (a.armed === g.turn) return `${a.name} has already called for a drop this month.`;
  const reach = dropReach(g, nat, r.id);
  if (reach.from < 0) return reach.km < 0 ? 'Your country holds no airfield to fly the rifles from.' : `No airfield of yours is within a bomber's reach of ${placeName(r.name)}: the nearest is ${reach.km.toLocaleString('en-US')} km away, and your bombers reach ${reach.range.toLocaleString('en-US')} km.`;
  if ((g.nations[nat]?.pp ?? 0) < A.cost) return `A drop of rifles costs ${armsCost().toLocaleString('en-US')}. The treasury does not have it.`;
  return null;
}

/** Rifles are dropped to the partisans where the agent stands: stronger for months, and the agent more exposed this month and next. */
export function armPartisans(g: Game, nat: string, id: number): boolean {
  if (whyNotArm(g, nat, id)) return false;
  const a = agentById(g, nat, id)!;
  const r = g.regions[a.reg];
  g.nations[nat].pp -= A.cost;
  g.flags[`arms:${r.id}`] = g.turn + A.months - 1;
  a.armed = g.turn;
  const people = g.nations[r.owner];
  note(g, a, r.id, 'arms', `Rifles are dropped by night to the ${people?.adj ?? 'local'} partisans ${inOrAt(r)}, as Agent ${a.name} asked. For ${A.months} months they ambush more of ${theName(g.nations[r.ctrl])}'s supply columns there and beside it. Meeting them brings the agent into the open: ${Math.round(A.risk * 100)}% more chance of being caught this month and next.`, true);
  return true;
}

/** The agent's added chance of being caught after calling for rifles: this month and the next. */
export const armsRisk = (g: Game, a: Agent): number => (armsOn(g) && a.armed !== undefined && g.turn <= a.armed + 1 ? A.risk : 0);

/** The provinces where the partisans are armed this month, and the last month each stays so. */
export function armedPlaces(g: Game): { reg: number; until: number }[] {
  if (!armsOn(g)) return [];
  const out: { reg: number; until: number }[] = [];
  for (const [k, v] of Object.entries(g.flags)) if (k.startsWith('arms:') && (v ?? -1) >= g.turn) out.push({ reg: Number(k.slice(5)), until: v as number });
  return out.sort((x, y) => x.reg - y.reg);
}

/**
 * How much stronger the partisans are on a province's roads for one nation's lorries, with rifles dropped there or
 * beside it by the player (only against a country at war with him): 0 with the switch off. Read by columns.ts.
 */
export function partisansArmed(g: Game, nat: string, p: number): number {
  if (!armsOn(g) || !g.human) return 0;
  // (The enemy's spies serve his general, release 2, spystaff.ts: rifles an enemy service dropped in ground the player
  // occupies count against his own lorries. Nothing with that switch off.)
  if (nat === g.human) return armedAgainst(g, p);
  if (!atWar(g, nat, g.human)) return 0;
  if ((g.flags[`arms:${p}`] ?? -1) >= g.turn) return A.add;
  return g.regions[p].nb.some((j) => (g.flags[`arms:${j}`] ?? -1) >= g.turn) ? A.near : 0;
}

/** The lorries the partisans burned last month on the occupier's roads in armed ground and beside it. */
export function armsBurned(g: Game, reg: number): number {
  const r = g.regions[reg];
  const near = new Set([reg, ...r.nb]);
  let n = 0;
  for (const run of g.columns?.[r.ctrl] ?? []) for (const [p, who, lost] of run.hits) if (who === 'partisans' && near.has(p)) n += lost;
  return Math.round(n);
}

function armsMonth(g: Game, nat: string): void {
  for (const k of Object.keys(g.flags)) if (k.startsWith('arms:') && (g.flags[k] ?? 0) < g.turn) delete g.flags[k];
  void nat;
}

// ---- Prisoner swaps -------------------------------------------------------------------------------------

/** The player's agents held prisoner abroad. */
export const heldOf = (g: Game, nat: string | null = g.human): HeldAgent[] =>
  nat && swapOn(g) ? (g.intel.held ?? []).filter((h) => h.agent.nat === nat) : [];
/** The enemy agents the player holds, of one country or all. */
export const cellsOf = (g: Game, of?: string): HeldFoe[] =>
  swapOn(g) ? (g.intel.cells ?? []).filter((c) => of === undefined || c.nat === of) : [];

/** An agent of the player's caught abroad is held by the country that caught it: off the map, out of the service. */
export function holdAgent(g: Game, a: Agent, by: string, text: string): void {
  g.intel.agents.splice(g.intel.agents.indexOf(a), 1);
  (g.intel.held ??= []).push({ agent: a, by, at: a.reg, since: g.turn });
  note(g, a, a.reg, 'caught', text, false);
  headline(g, 'event', text, a.nat, a.reg);
}

/** An enemy agent the player's hunters arrest is held by him, for a trade. */
export function holdFoe(g: Game, f: FoeAgent): void {
  (g.intel.cells ??= []).push({ id: f.id, nat: f.nat, reg: f.reg, since: g.turn });
}

/** Why this agent of the player's cannot be traded home now, or null. */
export function whyNotSwap(g: Game, nat: string, id: number): string | null {
  if (!swapOn(g)) return 'Prisoner swaps are switched off in Options.';
  const h = heldOf(g, nat).find((x) => x.agent.id === id);
  if (!h) return 'That agent is not held by anyone.';
  const by = g.nations[h.by];
  if (!cellsOf(g, h.by).length) return `You hold no ${by?.adj ?? 'enemy'} agent to trade. Your hunters at home can arrest one.`;
  if (agentsOf(g, nat).length >= mostAgents(nat, g)) return 'Your service is full: retire an agent to make room for this one.';
  return null;
}

/** The agent comes home: on the road, with all the experience it had. */
function homeAgain(g: Game, h: HeldAgent): Agent {
  g.intel.held!.splice(g.intel.held!.indexOf(h), 1);
  const a = h.agent;
  const home = homeBase(g, a.nat);
  a.reg = home >= 0 ? home : a.reg;
  a.ready = g.turn + INTEL.agents.travel;
  a.mission = 'guard';
  delete a.drop; delete a.came; delete a.recover; delete a.armed; delete a.line; delete a.rest;
  g.intel.agents.push(a);
  return a;
}

/** Trades one enemy agent the player holds for this agent of his, held by that agent's country. */
export function swapAgent(g: Game, nat: string, id: number): boolean {
  if (whyNotSwap(g, nat, id)) return false;
  const h = heldOf(g, nat).find((x) => x.agent.id === id)!;
  const cells = g.intel.cells!;
  const c = cells.filter((x) => x.nat === h.by).sort((x, y) => x.since - y.since || x.id - y.id)[0];
  cells.splice(cells.indexOf(c), 1);
  const by = g.nations[h.by];
  const a = homeAgain(g, h);
  const text = `Agent ${a.name} is traded for ${aAn(by?.adj ?? 'enemy')} ${by?.adj ?? 'enemy'} agent your hunters arrested, and is on the way home, with every lesson learned.`;
  note(g, a, h.at, 'swapped', text, true);
  headline(g, 'info', text, nat, a.reg);
  return true;
}

/** The month of the player's prisoners: freed where the country holding them is gone or a friend, shot or sent home after the term. */
function prisonMonth(g: Game, nat: string): void {
  const list = g.intel.held;
  if (list?.length) for (const h of [...list].sort((x, y) => x.agent.id - y.agent.id)) {
    if (h.agent.nat !== nat) continue;
    const by = g.nations[h.by];
    const r = g.regions[h.at];
    if (!by?.alive || allied(g, h.by, nat)) {
      const a = homeAgain(g, h);
      const text = `Agent ${a.name} is free: ${by?.alive ? `${theName(by)} is your ally now` : `${by ? theName(by) : 'the country that held the agent'} has fallen`}. The agent is on the way home.`;
      note(g, a, h.at, 'freed', text, true);
      headline(g, 'info', text, nat, a.reg);
    } else if (atWar(g, nat, h.by)) {
      // (The enemy's spies serve his general, release 2, spystaff.ts: a country does not shoot a prisoner it could
      // trade, and lets him know once that it would.)
      if (staffSpares(g, h.by)) {
        const offer = staffOffers(g, h);
        if (offer) { note(g, h.agent, h.at, 'offer', offer, true); headline(g, 'info', offer, nat, h.at); }
        continue;
      }
      if (draw(g, g.turn, 'shot', h.agent.id) < S.shot) {
        list.splice(list.indexOf(h), 1);
        const text = `Agent ${h.agent.name}, caught ${inOrAt(r)}, has been shot by the ${by.adj} authorities.`;
        note(g, h.agent, h.at, 'shot', text, false);
        headline(g, 'event', text, nat, h.at);
      }
    } else if (g.turn - h.since >= S.sentence) {
      const a = homeAgain(g, h);
      const text = `${theName(by)} has served Agent ${a.name}'s term and sends the agent home.`;
      note(g, a, h.at, 'freed', text, true);
      headline(g, 'info', text, nat, a.reg);
    }
  }
  const cells = g.intel.cells;
  if (cells?.length) for (const c of [...cells]) if (!g.nations[c.nat]?.alive) cells.splice(cells.indexOf(c), 1);
}

// ---- The month, and the secret service's view ---------------------------------------------------------------

/** The secret operations' month, run with the player's (intel.ts intelTick). Nothing with every switch off. */
export function opsMonth(g: Game, nat: string): void {
  if (dummyOn(g)) dummyMonth(g, nat);
  if (armsOn(g)) armsMonth(g, nat);
  if (swapOn(g)) prisonMonth(g, nat);
}

export interface OpsView {
  dummy: { on: boolean; cost: number; text: string; why: string | null; place: string; list: { reg: number; name: string; left: number; text: string }[] } | null;
  arms: { on: boolean; cost: number; text: string; list: { reg: number; name: string; left: number; burned: number }[] } | null;
  swap: {
    text: string;
    held: { id: number; name: string; by: string; byName: string; at: number; since: number; danger: string; why: string | null }[];
    cells: { nat: string; adj: string; at: number; since: number }[];
  } | null;
}

/** What the secret service shows of the three: the dummy armies, the armed partisans, the prisoners both ways. */
export function opsView(g: Game, nat: string, here: number): OpsView {
  const r = g.regions[here];
  const left = (until: number): number => until - g.turn + 1;
  return {
    dummy: dummyOn(g) ? {
      on: true, cost: dummyCost(), why: whyNotDummy(g, nat, here), place: r ? r.name : '',
      text: `Rubber tanks, empty tents and a radio unit playing an army's traffic, on a province of yours on the front: for ${D.months} months the enemy beside it weighs it as ${D.corps} corps and sends its reserves that way, unless it sees through it (likelier where one of its agents watches). At most ${D.most} at a time.${checksHelp(g)}`,
      list: dummiesOf(g, nat).map((d) => ({ reg: d.reg, name: g.regions[d.reg].name, left: left(d.until), text: drawnWords(g, d) })),
    } : null,
    arms: armsOn(g) ? {
      on: true, cost: armsCost(),
      text: `An agent in occupied ground can call for rifles for the partisans, flown in by night from an airfield within a bomber's reach. For ${A.months} months they burn more of the occupier's supply columns there and beside it; meeting them adds ${Math.round(A.risk * 100)}% to the agent's chance of being caught this month and next.`,
      list: armedPlaces(g).map((x) => ({ reg: x.reg, name: g.regions[x.reg].name, left: left(x.until), burned: armsBurned(g, x.reg) })),
    } : null,
    swap: swapOn(g) ? {
      text: `An agent of yours caught abroad is held, not lost, and an enemy agent your hunters arrest is held by you. Trade one for one: yours comes home with all its experience. A country at war with you may shoot a prisoner (${Math.round(S.shot * 100)}% a month); one at peace sends the agent home after ${S.sentence} months.`,
      held: heldOf(g, nat).map((h) => ({
        id: h.agent.id, name: h.agent.name, by: h.by, byName: theName(g.nations[h.by]), at: h.at, since: h.since,
        danger: atWar(g, nat, h.by) ? `At war: ${Math.round(S.shot * 100)}% a month that the agent is shot.` : `At peace: home after ${Math.max(0, S.sentence - (g.turn - h.since))} more months.`,
        why: whyNotSwap(g, nat, h.agent.id),
      })),
      cells: cellsOf(g).map((c) => ({ nat: c.nat, adj: g.nations[c.nat]?.adj ?? 'Enemy', at: c.reg, since: c.since })),
    } : null,
  };
}

// ---- Words ----------------------------------------------------------------------------------------------

const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const aAn = (w: string): string => (/^[AEIOU]/i.test(w) ? 'an' : 'a');
function listWords(xs: string[]): string {
  if (xs.length <= 1) return xs[0] ?? '';
  return `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`;
}
