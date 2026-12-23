// The enemy's spies serve his general (release 2; Brian, 15 December 2026 13:54Z "do all 3": the computer opponent
// plans like a general with everything December added; piece 2 of five). The numbers and the rules' words are in
// data/campaign/spystaff.json.
//
// Until now a computer country's secret service and its army staff never spoke: the saboteurs struck anywhere on the
// player's home ground by a throw of the dice, and the watchers sat wherever many divisions happened to stand. With
// this switch on the service works for the staff, as a real one did before an offensive:
//   - when the staff names a main effort against ground the player holds, one agent goes in BEHIND THAT SECTOR: a
//     saboteur for the railway on his home ground, or, in ground he occupies, an agent who calls for rifles for the
//     partisans (the player's own "Arm the resistance", at his price, turned on his supply columns);
//   - the service's watchers go to the sector the blow is to fall on;
//   - a country does not shoot a prisoner it could trade.
// Like a burglar's lookout and the man who cuts the telephone wire: they were always in the street, and now they
// work the same house on the same night.
//
// The grand campaign only, and only against the player's own country, like the rest of the secret war. The switch
// is g.flags.staffSpies: the release 2 ship list sets it, Options turns it off or on in any month. With it off
// nothing here is read, no die is thrown, and every war plays out exactly as before. This file decides WHERE and
// WHETHER; intel.ts lands the agents, lets the hunters find them and the guards stop them, as it does every other.

import data from '../../data/campaign/spystaff.json';
import { Rng, hashString } from '../core/rng';
import type { FoeAgent, Game, HeldAgent, Region } from './types';
import { allied, atWar, theName } from './game';
import { inOrAt } from './towns';
import { BUDGET } from './economy';
import { effortsOf, offensiveSince, type Effort } from './staff';
import { onNet } from './rails';
import { columnsOn } from './columns';
import { cutKnownTo, intelRules } from './intel';
import { SPYOPS, armsOn, cellsOf, occupied, swapOn } from './spyops';
import { dropReach } from './spycraft';

export const SPYSTAFF = data as unknown as { depth: number; mass: number; every: number; weights: number[]; eyes: { share: number } };

// ---- The switch -------------------------------------------------------------------------------------------

/** The enemy's spies serve his general in this campaign. */
export const staffSpiesOn = (g: Game): boolean => intelRules(g) && g.flags.staffSpies === 1;

/**
 * The Options switch. Off, no agent is sent for a staff, the watchers go where they went before, the rifles already
 * dropped against the player count for nothing and a prisoner is in danger again; on again, what still stands counts.
 */
export function setStaffSpies(g: Game, on: boolean): boolean {
  if (!intelRules(g)) return false;
  if (on) g.flags.staffSpies = 1; else delete g.flags.staffSpies;
  return staffSpiesOn(g) === on;
}

/** For measuring (tools/general, the tests): told of each thing a service does for its staff. Null in play. */
export const spyWatch: { tell: ((e: { what: 'agent' | 'drop' | 'eyes' | 'offer'; nat: string; reg: number; kind?: FoeAgent['kind'] }) => void) | null } = { tell: null };

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`spystaff:${g.seed}:${key.join(':')}`)).next();

// ---- The staff's main efforts against the player ----------------------------------------------------------

/** The main efforts this country's staff has under way against ground the player holds: the one with longest to run first. */
export function effortsOn(g: Game, nat: string, foe: string): Effort[] {
  if (!g.nations[foe]?.alive || !atWar(g, nat, foe)) return [];
  return effortsOf(g, foe).filter((e) => e.to >= g.turn && g.regions[e.target]?.ctrl === nat).sort((x, y) => y.to - x.to || x.target - y.target);
}

/**
 * Where a general offensive of this country's against the player presses hardest: the province of his beside which
 * most of its own field divisions stand, 'mass' or more of them; null with no offensive under way against him or no
 * such weight anywhere on his line.
 */
export function massedOn(g: Game, nat: string, foe: string): { target: number; divs: number } | null {
  if (!g.nations[foe]?.alive || !atWar(g, nat, foe) || offensiveSince(g, foe, nat) <= 0) return null;
  const beside = new Map<number, number>();
  for (const c of g.corps) {
    if (c.nat !== foe || c.dead || c.kind === 'fort' || c.town !== undefined || c.reg < 0 || g.regions[c.reg].ctrl === nat) continue;
    for (const j of g.regions[c.reg].nb) if (g.regions[j].ctrl === nat) beside.set(j, (beside.get(j) ?? 0) + c.divs);
  }
  let best: { target: number; divs: number } | null = null;
  for (const [target, divs] of [...beside].sort((x, y) => x[0] - y[0])) if (divs >= SPYSTAFF.mass && (!best || divs > best.divs)) best = { target, divs };
  return best;
}

/** A sector a staff means to strike on the player's ground: a named main effort's target, or where its general offensive presses hardest. */
export interface Sector { nat: string; target: number; effort: Effort | null }

/** The sectors this country's staff means to strike on the player's ground now: its named efforts first, then its general offensive's. */
export function sectorsOn(g: Game, nat: string, foe: string): Sector[] {
  const out: Sector[] = effortsOn(g, nat, foe).map((e) => ({ nat: foe, target: e.target, effort: e }));
  const m = massedOn(g, nat, foe);
  if (m && !out.some((s) => s.target === m.target)) out.push({ nat: foe, target: m.target, effort: null });
  return out;
}

/** The player's side's ground within 'depth' provinces of the target, the target among it, each with its distance. */
function behind(g: Game, nat: string, target: number): Map<number, number> {
  const out = new Map<number, number>([[target, 0]]);
  let ring = [target];
  for (let d = 1; d <= SPYSTAFF.depth; d++) {
    const next: number[] = [];
    for (const i of ring) for (const j of g.regions[i].nb) {
      const c = g.regions[j].ctrl;
      if (out.has(j) || !c || (c !== nat && !allied(g, c, nat))) continue;
      out.set(j, d);
      next.push(j);
    }
    ring = next;
  }
  return out;
}

// ---- His agent behind the sector --------------------------------------------------------------------------

const sentKey = (e: Effort): string => `ss:sent:${e.nat}:${e.first}`;
const lastKey = (foe: string): string => `ss:last:${foe}`;
const eyeKey = (foe: string): string => `ss:eyed:${foe}`;
/** True where the month's spacing lets a service act again for a general offensive: 'every' months since the flag's month. */
const spaced = (g: Game, key: string): boolean => g.turn >= (g.flags[key] ?? -99) + SPYSTAFF.every;
const armedKey = (reg: number): string => `armsv:${reg}`;

/** True where this service could arm partisans against the player in the province: his by conquest, its people no friends of his, the rules on, an airfield in reach. */
function armsFor(g: Game, foe: string, r: Region): boolean {
  return armsOn(g) && columnsOn(g) && occupied(g, foe, r) && dropReach(g, foe, r.id).from >= 0;
}

/**
 * Where this service's own staff wants an agent now, or null: a sector of its own on the player's ground (a named
 * main effort that has 'lead' months or more to run and has had no agent yet; or its general offensive's, 'every'
 * months after the last agent it sent), and a province behind it with a railway to cut (his home ground) or
 * partisans to arm (ground he occupies). Drawn by the weights, one place for an agent.
 */
export function staffAgent(g: Game, nat: string, foe: string, lead: number): { reg: number; kind: FoeAgent['kind']; sector: Sector } | null {
  if (!staffSpiesOn(g)) return null;
  for (const sector of sectorsOn(g, nat, foe)) {
    const e = sector.effort;
    if (e ? e.to < g.turn + lead || g.flags[sentKey(e)] === e.from + 1 : !spaced(g, lastKey(foe))) continue;
    const taken = new Set((g.intel.foes ?? []).filter((f) => f.kind !== 'watch').map((f) => f.reg));
    const places: { reg: number; w: number; kind: FoeAgent['kind'] }[] = [];
    for (const [id, d] of [...behind(g, nat, sector.target)].sort((x, y) => x[0] - y[0])) {
      const r = g.regions[id];
      if (r.ctrl !== nat || taken.has(id)) continue;
      const w = SPYSTAFF.weights[d] ?? 1;
      // (The enemy under your fog, release 2: a line is left out only where the service knows it to be cut, intel.ts cutKnownTo.)
      if (r.owner === nat) { if (!r.overseas && onNet(id) && !cutKnownTo(g, foe, id)) places.push({ reg: id, w, kind: 'rail' }); }
      else if ((g.flags[armedKey(id)] ?? -1) < g.turn + lead && armsFor(g, foe, r)) places.push({ reg: id, w, kind: 'arms' });
    }
    if (!places.length) continue;
    let x = draw(g, g.turn, 'agent', foe, sector.target) * places.reduce((t, p) => t + p.w, 0);
    let pick = places[places.length - 1];
    for (const p of places) { x -= p.w; if (x < 0) { pick = p; break; } }
    return { reg: pick.reg, kind: pick.kind, sector };
  }
  return null;
}

/** Notes that the sector has had its agent: one for each named effort, and the month, for the spacing of a general offensive's. */
export function staffSent(g: Game, aim: { reg: number; kind: FoeAgent['kind']; sector: Sector }): void {
  if (aim.sector.effort) g.flags[sentKey(aim.sector.effort)] = aim.sector.effort.from + 1;
  g.flags[lastKey(aim.sector.nat)] = g.turn;
  spyWatch.tell?.({ what: 'agent', nat: aim.sector.nat, reg: aim.reg, kind: aim.kind });
}

// ---- Rifles for the partisans, against the player -----------------------------------------------------------

/** What a drop of rifles costs the service, as the interface shows money. */
export const staffArmsCost = (): number => Math.round(SPYOPS.arms.cost * BUDGET.scale);

/** True where the agent can still call for the rifles in its month: the ground is still the player's by conquest, the airfield in reach, the money there. */
export function staffArmsCan(g: Game, nat: string, f: FoeAgent): boolean {
  const F = g.nations[f.nat], r = g.regions[f.reg];
  return staffSpiesOn(g) && !!F?.alive && atWar(g, nat, f.nat) && r.ctrl === nat && armsFor(g, f.nat, r) && F.pp >= SPYOPS.arms.cost;
}

/** The rifles are dropped: the service pays, and the partisans there are stronger on the player's roads for months. The words for his news. */
export function staffArmsDrop(g: Game, nat: string, f: FoeAgent): string {
  const A = SPYOPS.arms, F = g.nations[f.nat], r = g.regions[f.reg];
  F.pp -= A.cost;
  g.flags[armedKey(r.id)] = g.turn + A.months - 1;
  const people = g.nations[r.owner];
  void nat;
  spyWatch.tell?.({ what: 'drop', nat: f.nat, reg: r.id });
  return `Rifles are dropped by night to the ${people?.adj ?? 'local'} partisans ${inOrAt(r)}. Your police blame ${F.adj} agents. For ${A.months} months the partisans ambush more of your supply columns there and beside it; troops holding the ground down blunt them.`;
}

/**
 * How much stronger the partisans are on a province's roads for the player's own lorries, with rifles dropped there
 * or beside it by an enemy service: 0 with the switch off. Read by spyops.ts partisansArmed for columns.ts.
 */
export function armedAgainst(g: Game, p: number): number {
  if (!staffSpiesOn(g)) return 0;
  if ((g.flags[armedKey(p)] ?? -1) >= g.turn) return SPYOPS.arms.add;
  return g.regions[p].nb.some((j) => (g.flags[armedKey(j)] ?? -1) >= g.turn) ? SPYOPS.arms.near : 0;
}

/** The provinces where the partisans are armed against the player this month, and the last month each stays so. */
export function armedAgainstPlaces(g: Game): { reg: number; until: number }[] {
  if (!staffSpiesOn(g) || !armsOn(g)) return [];
  const out: { reg: number; until: number }[] = [];
  for (const [k, v] of Object.entries(g.flags)) if (k.startsWith('armsv:') && (v ?? -1) >= g.turn) out.push({ reg: Number(k.slice(6)), until: v as number });
  return out.sort((x, y) => x.reg - y.reg);
}

/** The month's tidying: rifles whose months are up are forgotten. Run with the enemy agents' month, with the switch on. */
export function staffSpiesMonth(g: Game): void {
  for (const k of Object.keys(g.flags)) if (k.startsWith('armsv:') && (g.flags[k] ?? 0) < g.turn) delete g.flags[k];
}

/** A line for the secret service's page: where the partisans are armed against the player, and for how long; '' with none. */
export function armedAgainstWords(g: Game): string {
  const list = armedAgainstPlaces(g);
  if (!list.length) return '';
  const left = (until: number): string => { const m = until - g.turn + 1; return m === 1 ? 'this month' : `${m} more months`; };
  return `Enemy rifles reached the partisans ${list.map((x) => `${inOrAt(g.regions[x.reg])} (${left(x.until)})`).join(', ')}: they burn more of your supply columns there and beside it. Troops holding the ground down blunt them.`;
}

/** What the secret service's page tells the player of all this, with the switch on: the rule in a few words, the warning it carries, and any rifles out against him. */
export function staffHelp(g: Game): string {
  if (!staffSpiesOn(g)) return '';
  const rule = 'An enemy staff that means to attack sends an agent in behind the sector first: a saboteur for the railway on your home ground, rifles for the partisans in ground you occupy, and a watcher on the province itself. An enemy agent uncovered just behind your front is a warning of where the blow will fall.';
  return [rule, armedAgainstWords(g)].filter(Boolean).join(' ');
}

// ---- Eyes on the sector ------------------------------------------------------------------------------------

/** The sector this service's watchers serve now: its own staff's on the player's ground, else an ally's; a named effort (with 'ready' months or more to run) before a general offensive's. */
function eyesSector(g: Game, nat: string, foe: string, ready: number): Sector | null {
  if (!staffSpiesOn(g)) return null;
  const sides = [foe, ...g.order.filter((a) => a !== foe && a !== nat && !!g.nations[a]?.alive && allied(g, a, foe))];
  for (const a of sides) {
    const e = effortsOn(g, nat, a).find((x) => x.to >= g.turn + ready);
    if (e) return { nat: a, target: e.target, effort: e };
  }
  for (const a of sides) {
    const m = massedOn(g, nat, a);
    if (m) return { nat: a, target: m.target, effort: null };
  }
  return null;
}

/**
 * The draw for a service's watcher, with the sector its side means to strike weighted so that the watcher goes there
 * 'eyes.share' of the time. The list as it was with the switch off, with no such sector, or where the sector is not
 * on the list.
 */
export function staffWeighs(g: Game, nat: string, foe: string, places: { reg: number; w: number }[], ready: number): { reg: number; w: number }[] {
  const s = eyesSector(g, nat, foe, ready);
  if (!s || !places.some((p) => p.reg === s.target)) return places;
  const share = SPYSTAFF.eyes.share;
  const rest = places.reduce((t, p) => t + (p.reg === s.target ? 0 : p.w), 0);
  return places.map((p) => (p.reg === s.target ? { reg: p.reg, w: Math.max(p.w, rest * share / (1 - share)) } : p));
}

/**
 * Where a watcher already on the player's front is sent now, or null to leave it: to the sector its side means to
 * strike, where no watcher sits there yet and this service has moved none for that effort (or, for a general
 * offensive, none in the last 'every' months). The call notes the move.
 */
export function staffRepost(g: Game, nat: string, f: FoeAgent, taken: Set<number>, ready: number): number | null {
  const s = eyesSector(g, nat, f.nat, ready);
  if (!s || f.reg === s.target || taken.has(s.target)) return null;
  const e = s.effort;
  const key = e ? `ss:eye:${f.nat}:${e.nat}:${e.first}` : eyeKey(f.nat);
  if (e ? g.flags[key] === e.from + 1 : !spaced(g, key)) return null;
  g.flags[key] = e ? e.from + 1 : g.turn;
  if (e) g.flags[eyeKey(f.nat)] = g.turn;
  spyWatch.tell?.({ what: 'eyes', nat: f.nat, reg: s.target });
  return s.target;
}

// ---- Prisoners ---------------------------------------------------------------------------------------------

/** True where the country holding an agent of the player's will not shoot it: he holds one of its agents to trade. */
export const staffSpares = (g: Game, by: string): boolean => staffSpiesOn(g) && swapOn(g) && cellsOf(g, by).length > 0;

/** The words by which the country lets the player know it would trade, the first month it could; null once told. */
export function staffOffers(g: Game, h: HeldAgent): string | null {
  if (h.asked !== undefined) return null;
  h.asked = g.turn;
  const by = g.nations[h.by];
  spyWatch.tell?.({ what: 'offer', nat: h.by, reg: h.at });
  return `${by ? upFirst(theName(by)) : 'The country holding Agent ' + h.agent.name} lets it be known that it would trade Agent ${h.agent.name} for the ${by?.adj ?? 'enemy'} agent you hold. While you hold one of theirs, they will not shoot one of yours.`;
}

const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
