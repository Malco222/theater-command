// The enemy checks your dummy armies (release 2; Brian, 15 December 2026 13:54Z "do all 3": the computer opponent
// plans like a general with everything December added, "like spies, dummy armies and battle groups"; piece 4 of
// five). The numbers and the rules' words are in data/campaign/staffchecks.json.
//
// Until now a computer staff believed a dummy army of the player's in one way only: its reserves went toward it
// (ai.ts defend, spyops.ts phantoms). Its attacks never counted it, so rubber tanks could not make it think twice;
// and it never went to look, so only a throw of the dice ever saw through them. With this switch on:
//   - HE BELIEVES IT IN ATTACK TOO: an attack on the province is reckoned against the army he thinks is there, so one
//     he would have made at the odds he asks is not made, and an empty province with a dummy army is not walked into;
//   - HE CHECKS IT, as a general checks a report that stands in his way: a probe by one corps (a patrol where nobody
//     real stands there), any battle at that province or out of it, a watcher sent to that ground, a reconnaissance
//     flight over it. Each finds it out; the probe and the patrol cost him a month, since the attack follows after;
//   - ONCE BITTEN: where he has seen through one, by a check or by chance, no enemy staff believes another in that province for half a year,
//     and the order for one there is refused with the reason. Without this a new dummy army each month would hold a
//     staff off for ever at the price of a few rubber tanks.
// Like a poker player facing a big bet: he does not call blind, and he does not fold for ever; he pays a little to
// see one card.
//
// The grand campaign only, and only about the player's own dummy armies. The switch is g.flags.staffChecks: the
// release 2 ship list sets it, Options turns it off or on in any month; it works only while his Dummy armies rule
// is on. With it off nothing here is read, no die is thrown, and every war plays out exactly as before.

import data from '../../data/campaign/staffchecks.json';
import { aAn } from './articles';
import type { Corps, DummyArmy, FoeAgent, Game, Region } from './types';
import { DEFENCE, allied, atWar, fights, headline, hostileUnits, probeLine, probeWeight, whyNoProbe } from './game';
import { inOrAt } from './towns';
import { atkPower } from './ai';
import { blocked } from './rivers';
import { intelRules, note } from './intel';
import { SPYOPS, dummiesOf, dummyOn, phantoms } from './spyops';
import { usualDivs } from './spyreport';

export const STAFF_CHECKS = data as unknown as { probes: number; eyes: number; wise: number };

// ---- The switch -------------------------------------------------------------------------------------------

/** The enemy checks the player's dummy armies in this campaign. */
export const staffChecksOn = (g: Game): boolean => intelRules(g) && g.flags.staffChecks === 1;

/** The Options switch. Off, a staff's attacks ignore his dummy armies again and nobody goes to look at one. */
export function setStaffChecks(g: Game, on: boolean): boolean {
  if (!intelRules(g)) return false;
  if (on) g.flags.staffChecks = 1;
  else {
    delete g.flags.staffChecks;
    for (const k of Object.keys(g.flags)) if (k.startsWith('sc:eye:') || k.startsWith('sc:wise:')) delete g.flags[k];
  }
  return staffChecksOn(g) === on;
}

/** True while the rule works: this switch and the player's own Dummy armies rule, both on, with a player at the table. */
export const checksLive = (g: Game): boolean => staffChecksOn(g) && dummyOn(g) && !!g.human;

/**
 * For measuring (tools/general, the tests): told of each attack a dummy army stopped ('deterred'), and of each way a
 * staff found one out ('probe', 'patrol', 'battle', 'air'), and of each watcher sent to look ('eyes'). Null in play.
 */
export const checkWatch: { tell: ((e: { what: 'deterred' | 'probe' | 'patrol' | 'battle' | 'air' | 'orders' | 'eyes'; nat: string; reg: number }) => void) | null } = { tell: null };

// ---- He believes it in attack ----------------------------------------------------------------------------

const NONE: Map<number, number> = new Map();

/**
 * What this staff believes stands in the provinces where the player's dummy armies stand, in its own measure of
 * attack power (spyops.ts phantoms); empty with the rule not working, and for the player's own country.
 */
export function rubberSeen(g: Game, nat: string): Map<number, number> {
  return checksLive(g) && nat !== g.human ? phantoms(g, nat) : NONE;
}

/**
 * The share of the defence of a province that is real, as this staff reckons it: its attack odds are taken against
 * the real defenders and the dummy army together, so they are multiplied by this. 1 with no dummy army there; 0 where
 * nobody real stands with it.
 */
export function realShare(g: Game, defenders: Corps[], rubber: number, reckoned?: number): number {
  if (!(rubber > 0)) return 1;
  // (The enemy under your fog, release 2: `reckoned` is the real defenders as the staff itself reads them, ai.ts seenAtk.)
  const real = reckoned ?? defenders.reduce((s, u) => s + atkPower(g, u), 0);
  return real > 0 ? real / (real + rubber) : 0;
}

/** True where the corps that could go at an empty province have the odds the staff asks against the dummy army it thinks holds it. */
export function strongEnough(g: Game, corps: Corps[], rubber: number, need: number): boolean {
  return corps.reduce((s, c) => s + atkPower(g, c), 0) >= need * rubber;
}

// (The attacks a dummy army stopped this month, by staff: kept for the month's probes only, never with the save. The
// staff's month sets them and reads them in one run of its orders.)
const stopped = new WeakMap<Game, Map<string, Set<number>>>();

/** A staff's attack on this province was not made because of the dummy army there: it would have gone in without it. */
export function noteDeterred(g: Game, nat: string, reg: number): void {
  let by = stopped.get(g);
  if (!by) stopped.set(g, (by = new Map()));
  let set = by.get(nat);
  if (!set) by.set(nat, (set = new Set()));
  if (!set.has(reg)) checkWatch.tell?.({ what: 'deterred', nat, reg });
  set.add(reg);
}

// ---- He checks it ------------------------------------------------------------------------------------------

/** The player's dummy army standing on a province, that a staff at war with him could still believe. */
function standingAt(g: Game, nat: string, reg: number): DummyArmy | undefined {
  const me = g.human;
  if (!me || nat === me) return undefined;
  return dummiesOf(g, me).find((d) => d.reg === reg && atWar(g, nat, d.nat) && (g.regions[reg].ctrl === d.nat || allied(g, g.regions[reg].ctrl, d.nat)));
}

type How = 'probe' | 'patrol' | 'battle' | 'air' | 'orders';

const wiseKey = (reg: number): string => `sc:wise:${reg}`;

/** How many more months no enemy staff will believe a dummy army in this province: 0 where one may be set out. */
export function wiseFor(g: Game, reg: number): number {
  if (!checksLive(g)) return 0;
  const at = g.flags[wiseKey(reg)];
  return at === undefined ? 0 : Math.max(0, at + STAFF_CHECKS.wise - g.turn);
}

/**
 * Once bitten: an enemy has just seen through a dummy army in this province, his own staff's check or the Dummy armies
 * rule's monthly chance (spyops.ts dummyMonth). The province is remembered, marks whose time is up are swept, and the
 * words that tell the player so come back; '' and nothing kept with the rule not working.
 */
export function checksBitten(g: Game, reg: number): string {
  if (!checksLive(g)) return '';
  for (const k of Object.keys(g.flags)) if (k.startsWith('sc:wise:') && g.flags[k] + STAFF_CHECKS.wise <= g.turn) delete g.flags[k];
  g.flags[wiseKey(reg)] = g.turn;
  return ` No staff of his will believe another there for ${STAFF_CHECKS.wise} months.`;
}

/** Why no dummy army can be set out on this province under this rule (spyops.ts whyNotDummy); null where it can. */
export function checksBar(g: Game, reg: number): string | null {
  const left = wiseFor(g, reg);
  if (left <= 0) return null;
  return `The enemy found out a dummy army ${inOrAt(g.regions[reg])} too lately: no staff of his will believe another there for ${left === 1 ? 'another month' : `${left} more months`}.`;
}

/** A staff has found a dummy army out: it is packed away, and the player is told how. */
function foundOut(g: Game, d: DummyArmy, by: string, how: How): void {
  const list = g.intel.dummies;
  if (!list || !list.includes(d)) return;
  list.splice(list.indexOf(d), 1);
  const r = g.regions[d.reg], adj = g.nations[by]?.adj ?? 'enemy';
  const why = how === 'probe' ? `${adj} troops probed your line there in strength and met only your real corps`
    : how === 'patrol' ? `${aAn(adj)} ${adj} patrol in strength found nobody behind the rubber tanks`
    : how === 'air' ? `${adj} aircraft photographed it, and tanks that cast no shadow fool no camera`
    : how === 'orders' ? `the orders the ${adj} staff captured name every corps you have there, and none of these`
    : `the fighting there showed the ${adj} staff what really stands in that province`;
  const text = `The enemy has seen through the dummy army ${inOrAt(r)}: ${why}. The rubber tanks are packed away.${checksBitten(g, d.reg)}`;
  note(g, { name: '', nat: d.nat }, d.reg, 'dummy', text, false);
  headline(g, 'info', text, d.nat, d.reg, { head: `Your dummy army ${inOrAt(r)} is seen through` });
  checkWatch.tell?.({ what: how, nat: by, reg: d.reg });
}

/**
 * (Captured orders, release 2, captured.ts.) A staff has taken the orders of one of the player's generals: they name
 * the corps that really stand in these provinces, so a dummy army of his in one of them is seen through. Returns how
 * many were. Nothing unless this rule works.
 */
export function staffReadOrders(g: Game, by: string, regs: number[]): number {
  if (!checksLive(g) || by === g.human) return 0;
  let n = 0;
  for (const d of [...(g.intel.dummies ?? [])]) if (regs.includes(d.reg) && atWar(g, by, d.nat)) { foundOut(g, d, by, 'orders'); n++; }
  return n;
}

// (Set while a staff's own probe at a dummy army is under way, so that what the probe meets is told as a probe.)
let probing = false;

/**
 * A battle or a probe has just named these corps to a country (intel.ts identify, before it asks who is looking): where
 * they are the player's side's and stand in a province with a dummy army of his, a staff at war with him that fought
 * them there, or was attacked out of there, has seen what really stands in it.
 */
export function staffFought(g: Game, corps: Corps[], by: string | null): void {
  if (!by || !checksLive(g) || !g.intel.dummies?.length) return;
  const me = g.human!;
  if (by === me || allied(g, by, me)) return;
  for (const d of [...dummiesOf(g, me)]) {
    if (!atWar(g, by, d.nat) || !corps.some((c) => !c.dead && c.reg === d.reg && (c.nat === d.nat || allied(g, c.nat, d.nat)))) continue;
    foundOut(g, d, by, probing ? 'probe' : 'battle');
  }
}

/** A reconnaissance flight of a computer staff's has photographed this province (airwar.ts): a dummy army there is found out. */
export function staffPhotographed(g: Game, by: string, reg: number): void {
  if (!checksLive(g)) return;
  const d = standingAt(g, by, reg);
  if (d) foundOut(g, d, by, 'air');
}

/**
 * A staff's month, with its attacks made (ai.ts runAI): where a dummy army stopped an attack it would otherwise have
 * made, one corps beside that province probes the line, by the probe rule and at its cost; where nobody real stands
 * there, a patrol in strength goes forward at the probe's cost in moves. Either finds the dummy army out. A few a
 * month and no more ('probes'). Returns how many were made. Nothing with the switch off.
 */
export function staffProbes(g: Game, nat: string): number {
  const set = stopped.get(g)?.get(nat);
  stopped.get(g)?.delete(nat);
  if (!set?.size || !checksLive(g) || !g.nations[nat]?.alive) return 0;
  const P = DEFENCE.probe;
  let made = 0;
  for (const reg of [...set].sort((a, b) => a - b)) {
    if (made >= STAFF_CHECKS.probes) break;
    const d = standingAt(g, nat, reg);
    if (!d) continue;
    const target: Region = g.regions[reg];
    const beside = g.corps.filter((c) => c.nat === nat && !c.dead && c.reg >= 0 && target.nb.includes(c.reg));
    if (hostileUnits(g, target, nat).length) {
      const prober = beside.filter((c) => whyNoProbe(g, c, target) === null).sort((a, b) => probeWeight(b) - probeWeight(a) || atkPower(g, a) - atkPower(g, b) || a.id - b.id)[0];
      if (!prober) continue;
      probing = true;
      try { if (!probeLine(g, prober, target)) continue; } finally { probing = false; }
      // (The probe named the defenders to the staff, and staffFought packed the dummy army away; where it still
      // stands, the probe met none of the player's side there after all, and the staff has seen as much.)
      if (g.intel.dummies?.includes(d)) foundOut(g, d, nat, 'probe');
      made++;
    } else {
      const ap = P?.ap ?? 2;
      const patrol = beside.filter((c) => fights(c) && c.town === undefined && c.leave === undefined && c.ap >= ap && !blocked(g, c, target)).sort((a, b) => b.ap - a.ap || atkPower(g, a) - atkPower(g, b) || a.id - b.id)[0];
      if (!patrol) continue;
      patrol.ap = Math.max(0, patrol.ap - ap);
      foundOut(g, d, nat, 'patrol');
      made++;
    }
  }
  return made;
}

// ---- His watchers go to look -------------------------------------------------------------------------------

/**
 * Where a service's new watcher may sit (intel.ts watchPlaces, the service's own draw only): a province of the
 * player's front where a dummy army of his stands draws it as the army it is taken for would.
 */
export function checksWeigh(g: Game, nat: string, foe: string, places: { reg: number; w: number }[]): { reg: number; w: number }[] {
  if (!checksLive(g) || nat !== g.human || !places.length) return places;
  const at = new Set(dummiesOf(g, nat).filter((d) => atWar(g, foe, d.nat)).map((d) => d.reg));
  if (!at.size) return places;
  const bonus = STAFF_CHECKS.eyes * SPYOPS.dummy.corps * usualDivs(g, nat);
  return places.map((p) => (at.has(p.reg) ? { reg: p.reg, w: p.w + bonus } : p));
}

const eyeKey = (d: DummyArmy): string => `sc:eye:${d.id}`;

/**
 * Where a watcher already on the player's front is sent now, or null to leave it: to a province of this service's
 * front where a dummy army of his stands with no watcher there or beside it yet, once for each dummy army. The call
 * notes the move.
 */
export function checksRepost(g: Game, nat: string, f: FoeAgent, places: { reg: number; w: number }[], taken: Set<number>): number | null {
  if (!checksLive(g) || nat !== g.human) return null;
  const mine = dummiesOf(g, nat);
  // (A dummy army gone is forgotten.)
  for (const k of Object.keys(g.flags)) if (k.startsWith('sc:eye:') && !mine.some((d) => eyeKey(d) === k)) delete g.flags[k];
  for (const d of [...mine].sort((x, y) => x.id - y.id)) {
    if (g.flags[eyeKey(d)] !== undefined || !atWar(g, f.nat, d.nat) || !places.some((p) => p.reg === d.reg)) continue;
    if (taken.has(d.reg) || g.regions[d.reg].nb.some((j) => taken.has(j))) continue;
    g.flags[eyeKey(d)] = g.turn;
    checkWatch.tell?.({ what: 'eyes', nat: f.nat, reg: d.reg });
    return d.reg;
  }
  return null;
}

// ---- Words ------------------------------------------------------------------------------------------------

/** The secret service's lines on what an enemy staff does about a dummy army; '' with the rule not working. */
export function checksHelp(g: Game): string {
  if (!checksLive(g)) return '';
  return ` While it believes it, an enemy staff will not attack that province at odds it would otherwise have taken, and will not walk into it. A staff that wants that ground checks first: a probe or a patrol, a watcher sent there, a photograph from the air, or a battle there finds the dummy army out, and then none is believed in that province for ${STAFF_CHECKS.wise} months.`;
}
