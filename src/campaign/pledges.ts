// What a computer staff has promised an ally, as its own orders read it (release 2, behind g.flags.warmeeting; the
// promises themselves are made, weighed and judged in meeting.ts).
//
// A leaf: staff.ts and ai.ts read it, and meeting.ts reads them. A promise says where and when, never whether:
//   - `pledgesDue`: the attacks promised for the coming month. staff.ts mainEffort asks it before it names a main effort of
//     its own; the front's strength, the odds as the staff reads them, the supplies and the works are weighed after it as
//     for any other effort, so a promise the staff's own tests refuse is not carried out (and the ally hears why).
//   - `pledgeOrders`: the corps promised to stand at a place join the month's staging, and a place promised to be attacked is
//     among the objectives where a general offensive already runs on its front.
//   - `keepsPlan`: a landing promised against an enemy keeps the staff's plan for a second front against him alive
//     (secondfront.ts planFor), and that is all it does: its quay fills, its allies' forces are counted beside its own, and
//     it sails the month every test of a landing passes. `noteSea` is what the staff tells the promise of it, and
//     `landedFor` where a landing is entered as made. All of it only while second fronts go by the map.
//   - `swornShores`: in the Pacific a staff has a list of shores and lands on the richest it can reach (ai.ts hop), so there a
//     landing is promised at one shore. The promise puts that shore first in the staff's own list and keeps its turn there;
//     the force, the ships, the sky and the danger of the crossing are asked as for any other. `noteShores` is what the staff
//     tells the promise of its shores.
// The player's own word is read here too, by the pages that order many armies at one press (moves-attacks.ts and its like):
// `troopsOwed` is where corps of his have to stay, `attacksOwed` the attacks that count only from a month on.
// With the switch off nothing here answers and nothing is written.

import type { Game, Pledge, PlanPhase, SeaWord, ShoreWord } from './types';
import { allied } from './game';
import { planFor, secondFrontOn } from './secondfront';

/** True where promises between allies are kept in this game: the grand campaign, with the switch on. */
export const meetingOn = (g: Game): boolean => g.flags.open === 1 && g.flags.warmeeting === 1;

/** The promises a country has open. */
export const openPledges = (g: Game, by: string): Pledge[] => (meetingOn(g) ? (g.council?.pledges ?? []).filter((v) => v.by === by && !v.end) : []);

/** True where an ally can promise a landing from the sea: with second fronts by the map switched on too. */
export const landingsOn = (g: Game): boolean => meetingOn(g) && secondFrontOn(g);

/** Before a staff moves: the landings it has promised keep its plans for them. */
export function keepsPlan(g: Game, nat: string): void {
  if (landingsOn(g)) for (const v of openPledges(g, nat)) if (v.kind === 'land' && !v.named && !v.met) planFor(g, nat, v.enemy!);
}
/** What an ally's staff notes of its landing as it looks at it, each month: `slot` is its army at home (0) or overseas (1). Null: it has none in hand. */
export function noteSea(g: Game, nat: string, slot: number, x: Omit<SeaWord, 'turn'> | null): void {
  if (!landingsOn(g)) return;
  const k = slot ? `${nat}:o` : nat;
  if (x) ((g.council ??= { next: 1, pledges: [], word: {}, mine: {} }).sea ??= {})[k] = { turn: g.turn, ...x };
  else if (g.council?.sea) delete g.council.sea[k];
}
/** True where a staff notes how the Pacific's shores stand to it: an ally of the player's, with the meetings on. */
export const notesShores = (g: Game, nat: string): boolean => meetingOn(g) && g.human !== null && nat !== g.human && allied(g, nat, g.human);
/** What an ally's staff notes of the Pacific's shores as it looks at them, each month: those a force of its could sail for. */
export function noteShores(g: Game, nat: string, at: Record<number, ShoreWord>): void {
  if (Object.keys(at).length) ((g.council ??= { next: 1, pledges: [], word: {}, mine: {} }).shores ??= {})[nat] = { turn: g.turn, at };
  else if (g.council?.shores) { delete g.council.shores[nat]; if (!Object.keys(g.council.shores).length) delete g.council.shores; }
}
/** The shores of the Pacific a staff has promised to land on, and has not yet. */
export const swornShores = (g: Game, nat: string): Set<number> => new Set(openPledges(g, nat).filter((v) => v.kind === 'land' && v.named && !v.met).map((v) => v.at!));

/** Troops have come ashore from the sea at a place held by one of these: whoever promised a landing on him, or an attack, has made it. */
export function landedFor(g: Game, nats: string[], foes: string[], at: number, taken: boolean): void {
  if (!meetingOn(g)) return;
  for (const v of g.council?.pledges ?? []) {
    if (v.end || v.met || (v.kind !== 'land' && v.kind !== 'busy') || !nats.includes(v.by) || g.turn < countsFrom(v)) continue;
    // (A named shore is that shore, whoever of the enemy's side stands on it by then.)
    if (v.named ? v.at !== at : !foes.includes(v.enemy!)) continue;
    v.met = 1; v.at = at;
    if (!taken) v.lost = 1;
  }
}

/** An attack promised for the coming month: on whom, and where if a place was named. */
export interface PledgeDue { enemy: string; at?: number }

/**
 * The attacks a staff has promised that are to be prepared now, or null. A main effort masses for a month before its
 * first blow, so it is named the month before the one promised, and as long as a blow could still fall in time.
 */
export function pledgesDue(g: Game, nat: string): PledgeDue[] | null {
  if (nat === g.human) return null;
  const out = openPledges(g, nat).filter((v) => (v.kind === 'strike' || v.kind === 'busy') && v.enemy !== undefined && g.turn >= v.first - 1 && g.turn < v.last)
    .map((v): PledgeDue => (v.at === undefined ? { enemy: v.enemy! } : { enemy: v.enemy!, at: v.at }));
  return out.length ? out : null;
}

/**
 * Adds what a staff has promised to its month's orders, and gives them back. `attacked` says whether a province lies on
 * the edge of a front with a general offensive under way; `scope` is the ground of a staff overseas.
 */
export function pledgeOrders(g: Game, nat: string, phase: PlanPhase, attacked: (id: number) => boolean, scope?: Set<number>): PlanPhase {
  for (const v of openPledges(g, nat)) {
    if (v.at === undefined || (scope && !scope.has(v.at)) || g.turn > v.last) continue;
    const name = g.regions[v.at].name;
    if ((v.kind === 'hold' || v.kind === 'lend') && v.n) {
      phase.staging = { ...(phase.staging ?? {}), [name]: Math.max(phase.staging?.[name] ?? 0, v.n) };
      phase.pledged = [...(phase.pledged ?? []), name];
    } else if (v.kind === 'strike' && g.turn >= v.first - 1 && phase.posture === 'attack' && attacked(v.at)) {
      phase.objectives = [name, ...(phase.objectives ?? []).filter((x) => x !== name)];
      if (phase.targets && !phase.targets.includes(name)) phase.targets = [name, ...phase.targets];
    }
  }
  return phase;
}

/** Troops the player has promised at a place: how many corps, to whom, until when, and whether they stood there at a month's end already. */
export interface TroopsOwed { at: number; n: number; to: string[]; first: number; last: number; met: boolean }
/**
 * The player's open promises of troops, by province. The same corps answer for every promise at a place, so the largest
 * number counts and the latest month. Troops brought to an ally's side are free to march again once they have stood there
 * at the end of a month (judge() asks no more of them), so such a promise is no longer among these.
 */
export function troopsOwed(g: Game): Map<number, TroopsOwed> {
  const out = new Map<number, TroopsOwed>();
  if (g.human === null) return out;
  for (const v of openPledges(g, g.human)) {
    if ((v.kind !== 'hold' && v.kind !== 'lend') || v.at === undefined || !v.n || (v.kind === 'lend' && v.met)) continue;
    const o = out.get(v.at);
    if (!o) { out.set(v.at, { at: v.at, n: v.n, to: [v.to], first: v.first, last: v.last, met: !!v.met }); continue; }
    o.n = Math.max(o.n, v.n); o.first = Math.min(o.first, v.first); o.last = Math.max(o.last, v.last); o.met &&= !!v.met;
    if (!o.to.includes(v.to)) o.to.push(v.to);
  }
  return out;
}

/** The first month in which an attack counts as the one promised: the month before the one named. */
export const countsFrom = (v: Pledge): number => Math.max(v.made, v.first - 1);

/** An attack the player has promised on a place: to whom, for which month, the last that will do, and the first in which it counts. */
export interface AttackOwed { at: number; to: string[]; from: number; first: number; last: number }
/**
 * The player's open promises to attack a named place, by province. An attack before `from` that is thrown back leaves the
 * promise as it was; one that takes the place keeps it in any month. With two allies waiting, the later `from` is the
 * month that serves both.
 */
export function attacksOwed(g: Game): Map<number, AttackOwed> {
  const out = new Map<number, AttackOwed>();
  if (g.human === null) return out;
  for (const v of openPledges(g, g.human)) {
    if (v.kind !== 'strike' || v.at === undefined) continue;
    const o = out.get(v.at), from = countsFrom(v);
    if (!o) { out.set(v.at, { at: v.at, to: [v.to], from, first: v.first, last: v.last }); continue; }
    // (Never later than the first of the last months: past it one of them has been let down.)
    o.last = Math.min(o.last, v.last); o.from = Math.min(Math.max(o.from, from), o.last); o.first = Math.max(o.first, v.first);
    if (!o.to.includes(v.to)) o.to.push(v.to);
  }
  return out;
}
