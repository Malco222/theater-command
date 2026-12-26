// A goal for the research teams (release 2; 25 December 2026, the thread "Keep the campaign fixes coming").
//
// Brian, 24 December 2026: the campaign should not feel "slow and repetitive". Sweden, Turkey and Romania were played 24
// months at peace with everything handed over that can be said once: what still stopped a run of quiet months most was a
// research team with nothing to do, eight months of 24, each for the same three presses (the list, the chart, the next
// step of a road he had chosen long before). Here he chooses where the road leads, even a technology that is still
// locked, and the teams take its steps one after another. It is still his choice what is researched: a staff that chooses
// for him is the desk Research.
//
// How it works. A goal is a technology he pressed on the chart while it could not be begun: locked behind others, or with
// every team busy. Three at most, or one for each team where he has more; the first has the first call on a free team. At the press, and then as each month of
// his opens (turn.ts beginHuman, before the desks of his staff), every free team takes up the first step it may begin on
// the road to a goal: the same order he would give (tech.ts startResearch), with the same checks. A goal reached is
// struck off, and one word of the month's news says what the team went on with. Taking a team off a step of the road
// drops the goals behind it.
//
// MAKE IT HAPPEN (wish.ts) comes first: its units have the first call on a free team, it may take a team off a step here,
// and that step is taken up again before any goal's next one.
//
// It is the player's alone: no computer country has a goal here. Its own switch, the flag 'labgoals' (row "labgoalsrule"):
// off, nothing of it is read or written. Its one saved field, TechState.goals, stands only while there is a goal.

import { asideOf, spyTeamsOf, monthsFor, idleTeams, outOfTree, startResearch, stopResearch, teamsOf, techById, techOf, techRules, whyNotResearch, workOf } from './tech';
import { whyNoTechPlans } from './plans';
import type { Game } from './types';

/** How many goals he can set at once: three, or one for each of his teams where he has more. */
const LEAST = 3;
export const goalRoom = (g: Game): number => Math.max(LEAST, teamsOf(g, g.human!) + spyTeamsOf(g, g.human!));
/** The furthest ahead a goal's months are reckoned. */
const FAR = 120;

export const labGoalsSet = (g: Game): boolean => g.flags.labgoals === 1;
/** Whether goals can be set: the switch is on, the tree is there and somebody plays. */
export const labGoalsOn = (g: Game): boolean => labGoalsSet(g) && techRules(g) && !!g.human && !!g.nations[g.human]?.alive;
/** The switch, in any month. Off, every goal is forgotten; what is being worked on goes on. */
export function setLabGoals(g: Game, on: boolean): void {
  if (on) { g.flags.labgoals = 1; return; }
  delete g.flags.labgoals;
  for (const n of Object.values(g.nations)) if (n.tech?.goals) delete n.tech.goals;
}

/** The goals he has set, the first with the first call on a free team. */
export function labGoals(g: Game): string[] {
  return labGoalsOn(g) ? techOf(g, g.human!)?.goals ?? [] : [];
}

/** What is still to be researched on the way to a technology, in an order it can be done in, the technology itself last. */
export function roadTo(done: { has(id: string): boolean }, id: string): string[] {
  const out: string[] = [];
  const walk = (x: string): void => {
    const t = techById(x);
    if (!t || done.has(x) || out.includes(x)) return;
    for (const need of t.needs) walk(need);
    out.push(x);
  };
  walk(id);
  return out;
}

const name = (id: string): string => techById(id)?.name ?? id;

/** Why he cannot make this technology a goal, or null when he can. Asked of one that cannot be begun this month. */
export function whyNoGoal(g: Game, id: string): string | null {
  const nat = g.human ?? '', s = labGoalsOn(g) ? techOf(g, nat) : null, t = techById(id);
  if (!s || !t || outOfTree(g, t)) return 'There is no such technology.';
  if (s.done.includes(id)) return 'Already researched.';
  if (s.work.some((w) => w.id === id)) return 'A team is already at work on it.';
  if (s.goals?.includes(id)) return 'It is one of your goals.';
  if (asideOf(g, s).some((w) => w.id === id)) return 'A team goes back to it by itself when one is free.'; // (wish.ts took its team for a unit)
  for (const x of roadTo(new Set(s.done), id)) {
    const step = techById(x)!;
    if (outOfTree(g, step)) return `Nothing leads to it in this war: it needs ${step.name}.`;
    const held = whyNoTechPlans(g, nat, x);
    if (held) return held;
    if (teamsOf(g, nat) < 1 && (step.branch !== 'intel' || spyTeamsOf(g, nat) < 1)) return 'You have no research team for it.';
  }
  const room = goalRoom(g);
  if ((s.goals?.length ?? 0) >= room) return `Your teams have ${room === LEAST ? 'three' : room} goals already. Drop one first, on its card.`;
  return null;
}

/**
 * In how many months each technology on the way to these goals is done, the teams at work as they are now and every free
 * one put to the first step it may begin, goal by goal. At a team's plain pace, as the chart counts its months.
 */
export function goalMonths(g: Game, goals: readonly string[]): Map<string, number> {
  const nat = g.human!, s = techOf(g, nat)!, done = new Set(s.done), at = new Map<string, number>();
  const work = workOf(s).map((w) => ({ id: w.id, left: w.left, spy: !!w.spy }));
  const spies = spyTeamsOf(g, nat), kept = new Map(asideOf(g, s).map((w) => [w.id, w.left]));
  let teams = teamsOf(g, nat);
  for (let t = 0; t < FAR && goals.some((x) => !done.has(x)); t++) {
    // (Work that was put aside for a unit he asked for is taken up first, with what the team had learned.)
    for (const [id, left] of kept) if (!done.has(id) && !work.some((w) => w.id === id) && work.filter((w) => !w.spy).length < teams) work.push({ id, left, spy: false });
    for (const goal of goals) for (const id of roadTo(done, goal)) {
      const x = techById(id)!;
      if (work.some((w) => w.id === id) || x.needs.some((n) => !done.has(n))) continue;
      const spy = x.branch === 'intel' && work.filter((w) => w.spy).length < spies;
      if (!spy && work.filter((w) => !w.spy).length >= teams) continue;
      work.push({ id, left: kept.get(id) ?? monthsFor(x, g.turn + t, g), spy });
    }
    for (let k = work.length - 1; k >= 0; k--) {
      if ((work[k].left -= 1) > 1e-9) continue;
      const [w] = work.splice(k, 1);
      done.add(w.id); at.set(w.id, t + 1); teams += techById(w.id)?.slots ?? 0;
    }
  }
  return at;
}

/** Every free team takes up the first step it may begin on the way to a goal, goal by goal. Returns what was begun, and for which goal. */
function takeSteps(g: Game): { id: string; goal: string }[] {
  const nat = g.human!, s = techOf(g, nat)!, begun: { id: string; goal: string }[] = [];
  for (const goal of s.goals ?? []) for (const id of roadTo(new Set(s.done), goal)) {
    if (whyNotResearch(g, nat, id) === null && startResearch(g, nat, id)) begun.push({ id, goal });
  }
  return begun;
}

const inMonths = (n: number | undefined): string => (n ? `, in about ${n} month${n === 1 ? '' : 's'}` : '');

/** He presses a technology that cannot be begun this month: it becomes a goal, or is one no longer. */
export function pressGoal(g: Game, id: string): { ok: boolean; note: string } {
  const s = labGoalsOn(g) ? techOf(g, g.human!) : null;
  if (s?.goals?.includes(id)) {
    s.goals = s.goals.filter((x) => x !== id);
    if (!s.goals.length) delete s.goals;
    return { ok: true, note: `${name(id)} is no goal any more. What your teams are at work on goes on.` };
  }
  const why = whyNoGoal(g, id);
  if (why !== null || !s) return { ok: false, note: why ?? '' };
  (s.goals ??= []).push(id);
  const begun = takeSteps(g).filter((x) => x.goal === id), when = inMonths(goalMonths(g, s.goals).get(id));
  if (begun.length) return { ok: true, note: `Your goal is ${name(id)}${when}. A team begins with ${name(begun[0].id)} and goes on by itself, step by step.` };
  const far = roadTo(new Set(s.done), id).length > 1, first = s.goals.slice(0, -1).map(name);
  if (first.length) return { ok: true, note: `${far ? `Your goal is ${name(id)}` : `${name(id)} is in line`}${when}. ${first.join(' and ')} ${first.length === 1 ? 'has' : 'have'} the first call on a free team.` };
  return { ok: true, note: far ? `Your goal is ${name(id)}${when}. The next free team works toward it, step by step.` : `${name(id)} is next${when}: the first team that is free takes it up.` };
}

/** He takes a team off a step: the goals behind it are dropped with it, or a team would begin it again next month. */
export function dropGoalsBehind(g: Game, id: string): void {
  const s = labGoalsOn(g) ? techOf(g, g.human!) : null;
  if (!s?.goals) return;
  s.goals = s.goals.filter((x) => !roadTo(new Set(s.done), x).includes(id));
  if (!s.goals.length) delete s.goals;
}

const FREE = ' A research team is free for new work.';
/** As his month opens: goals reached are struck off, free teams take their next steps, and the news of what was finished says what the team went on with. */
export function labGoalsMonth(g: Game): void {
  const s = labGoalsOn(g) ? techOf(g, g.human!) : null;
  if (!s?.goals) return;
  const nat = g.human!, reached = s.goals.filter((x) => s.done.includes(x));
  s.goals = s.goals.filter((x) => !reached.includes(x) && !outOfTree(g, techById(x)));
  const begun = takeSteps(g);
  if (!s.goals.length) delete s.goals;
  let idle = idleTeams(g, nat);
  for (const h of g.headlines) {
    if (h.turn !== g.turn || h.nat !== nat || h.kind !== 'info' || !h.text.startsWith('Research complete: ')) continue;
    const next = begun.shift(), free = h.text.endsWith(FREE), text = free ? h.text.slice(0, -FREE.length) : h.text;
    const won = reached.some((x) => h.text.startsWith(`Research complete: ${name(x)}. `)) ? ' It was a goal of yours.' : '';
    const on = next ? ` The team goes on with ${name(next.id)}${next.goal === next.id ? '' : `, on the way to ${name(next.goal)}`}.` : free && idle-- > 0 ? FREE : '';
    h.text = `${text}${won}${on}`;
  }
}

/** Takes the player's team off a technology, with the goals behind it. */
export function stopStep(g: Game, id: string): boolean {
  if (!g.human || !stopResearch(g, g.human, id)) return false;
  dropGoalsBehind(g, id);
  return true;
}
