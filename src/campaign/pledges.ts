// What a computer staff has promised an ally, as its own orders read it (release 2, behind g.flags.warmeeting; the
// promises themselves are made, weighed and judged in meeting.ts).
//
// A leaf: staff.ts and ai.ts read it, and meeting.ts reads them. A promise says where and when, never whether:
//   - `pledgesDue`: the attacks promised for the coming month. staff.ts mainEffort asks it before it names a main effort of
//     its own; the front's strength, the odds as the staff reads them, the supplies and the works are weighed after it as
//     for any other effort, so a promise the staff's own tests refuse is not carried out (and the ally hears why).
//   - `pledgeOrders`: the corps promised to stand at a place join the month's staging, and a place promised to be attacked is
//     among the objectives where a general offensive already runs on its front.
// With the switch off nothing here answers and nothing is written.

import type { Game, Pledge, PlanPhase } from './types';

/** True where promises between allies are kept in this game: the grand campaign, with the switch on. */
export const meetingOn = (g: Game): boolean => g.flags.open === 1 && g.flags.warmeeting === 1;

/** The promises a country has open. */
export const openPledges = (g: Game, by: string): Pledge[] => (meetingOn(g) ? (g.council?.pledges ?? []).filter((v) => v.by === by && !v.end) : []);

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
      if (v.kind === 'lend') phase.pledged = [...(phase.pledged ?? []), name];
    } else if (v.kind === 'strike' && g.turn >= v.first - 1 && phase.posture === 'attack' && attacked(v.at)) {
      phase.objectives = [name, ...(phase.objectives ?? []).filter((x) => x !== name)];
      if (phase.targets && !phase.targets.includes(name)) phase.targets = [name, ...phase.targets];
    }
  }
  return phase;
}
