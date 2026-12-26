// What the research chart and YOUR STAFF say of the goals his research teams work toward (src/campaign/labgoals.ts;
// release 2, 25 December 2026, behind the switch 'labgoals'). With the switch off nothing here is asked.

import { goalMonths, labGoals, labGoalsOn, roadTo, whyNoGoal } from '../../../src/campaign/labgoals';
import { TECH, techById, techOf, whyNotResearch } from '../../../src/campaign/tech';
import type { Game } from '../../../src/campaign/types';
import { listed, type PageRow } from './page-words';

/** What the chart changes on one card: the words on the brass button (none: the button's own), its tag, a first sentence, and whether the button can be pressed or why not. */
export interface GoalMark { go?: string; tag?: string; lead?: string; can?: boolean; why?: string }

const name = (id: string): string => techById(id)?.name ?? id;
const months = (n: number): string => `${n} month${n === 1 ? '' : 's'}`;
/** The steps before a goal, three by name: the card has one line for them and for what the technology is. */
const way3 = (ids: string[]): string => (ids.length > 4 ? listed([...ids.slice(0, 3).map(name), `${ids.length - 3} more`]) : listed(ids.map(name)));

/** The marks by technology, for every card that is neither done nor free to be begun this month. */
export function goalMarks(g: Game, up: boolean): Map<string, GoalMark> {
  const out = new Map<string, GoalMark>(), nat = g.human, s = nat && labGoalsOn(g) ? techOf(g, nat) : null;
  if (!s || !nat) return out;
  const goals = labGoals(g), done = new Set(s.done), at = goalMonths(g, goals);
  const way = new Set(goals.flatMap((x) => roadTo(done, x)));
  for (const t of TECH.techs) {
    if (done.has(t.id)) continue;
    if (goals.includes(t.id)) {
      const before = roadTo(done, t.id).slice(0, -1), n = at.get(t.id), work = s.work.some((w) => w.id === t.id);
      out.set(t.id, {
        tag: 'YOUR GOAL', ...(work ? {} : { go: 'DROP THIS GOAL', can: up }),
        lead: `Your goal${n ? `, about ${months(n)} from now` : ''}${before.length ? `, by way of ${way3(before)}` : ''}.`,
      });
      continue;
    }
    const mark: GoalMark = way.has(t.id) ? { tag: 'ON THE WAY' } : {};
    if (whyNotResearch(g, nat, t.id) !== null && !s.work.some((w) => w.id === t.id)) {
      const why = whyNoGoal(g, t.id), locked = t.needs.some((x) => !done.has(x));
      if (why === null) {
        const n = goalMonths(g, [...goals, t.id]).get(t.id);
        mark.go = `${locked ? 'WORK TOWARD IT' : goals.length ? 'PUT IT IN LINE' : 'DO IT NEXT'}${n ? `  \u00B7  ${months(n).toUpperCase()}` : ''}`;
        mark.can = up;
      } else if (locked) mark.why = why;
    }
    if (Object.keys(mark).length) out.set(t.id, mark);
  }
  return out;
}

/** The goals as a row of EVERY MONTH on YOUR STAFF; none while he has set none. */
export function goalRows(g: Game): PageRow[] {
  const goals = labGoals(g);
  if (!goals.length) return [];
  const at = goalMonths(g, goals);
  return [{
    nat: g.human!, title: `Your research teams work toward ${listed(goals.map(name))}`,
    lines: [`${goals.map((x) => { const n = at.get(x); return `${name(x)}: ${n ? `about ${months(n)} from now` : 'a long way off'}.`; }).join(' ')} Each free team takes the next step by itself.`],
    buttons: [{ label: 'OPEN RESEARCH', act: 'open:research', ok: true, tip: 'The research chart: a goal is dropped there on its own card, and another chosen.' }],
  }];
}
