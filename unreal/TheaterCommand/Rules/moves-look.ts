// MOVE THE ARMY, an agent sent to a shore nobody has looked at (release 2, the night playtest of 26 December 2026). America
// had eight corps in Cornwall and the page said "You cannot see what stands at 6 more shores in reach: Rennes, Brittany ...
// Aircraft based near them or agents would show you." The way there led over the SPIES page, its agents' cards and the map.
// One row now names the shore that matters most to him and the agent who can be spared, with one button.
//
// The order is the one a click on the map gives (turn.ts orderSendAgent): a month on the road, then the agent watches.

import { abroad, agentsOf, atWork } from '../../../src/campaign/intel';
import { allied, placeName } from '../../../src/campaign/game';
import { pull } from '../../../src/campaign/goodshores';
import { monthName } from '../../../src/campaign/meeting';
import { AIM_NEAR, aimAtWar, aimFar } from '../../../src/campaign/seareserves';
import { orderSendAgent, whyNotSendAgent } from '../../../src/campaign/turn';
import type { Agent, Game } from '../../../src/campaign/types';
import { NOT_UP, type PageRow } from './page-words';

const at = (g: Game, id: number): string => placeName(g.regions[id].name);

/** The enemy's place he plays for next, while that war is on and no ground of his side lies beside it: one a landing could bring nearer. */
function aimOf(g: Game): number {
  const aim = g.regions[aimAtWar(g)];
  return aim && !aim.nb.some((j) => allied(g, g.human!, g.regions[j].ctrl)) ? aim.id : -1;
}

/** Of these shores the one nearest to his next aim, where one of them is a way to it; else the one worth the most to him. */
function shoreFor(g: Game, dark: readonly number[]): { to: number; aim: number } {
  const aim = aimOf(g), none = new Set<number>(), least = (cost: (id: number) => number): number => dark.reduce((best, id) => (cost(id) < cost(best) ? id : best));
  if (aim >= 0) { const to = least((id) => aimFar(g, aim, id)); if (aimFar(g, aim, to) <= AIM_NEAR) return { to, aim }; }
  return { to: least((id) => -pull(g, g.regions[id], none)), aim: -1 };
}

/** An agent he can spare: on guard at home and free to go, the most seasoned first, while another stays. */
function spare(g: Game, to: number): Agent | null {
  const home = agentsOf(g, g.human).filter((a) => !abroad(g, a)), free = home.filter((a) => atWork(g, a) && a.mission === 'guard' && whyNotSendAgent(g, a.id, to) === null);
  return home.length > 1 ? free.sort((a, b) => b.xp - a.xp || a.id - b.id)[0] ?? null : null;
}

/** The row, or null where no shore is dark or no agent can be spared. `dark`: the shores in reach nobody has looked at. */
export function lookRow(g: Game, up: boolean, dark: readonly number[]): PageRow | null {
  if (!g.human || !dark.length) return null;
  // (One look at a time: an agent at one of them, or on the way there, shows the shores beside it too.)
  const sent = agentsOf(g, g.human).find((a) => abroad(g, a) && !atWork(g, a) && (dark.includes(a.reg) || g.regions[a.reg].nb.some((j) => dark.includes(j))));
  if (sent) return { nat: g.regions[sent.reg].ctrl, title: `${at(g, sent.reg)}  \u00B7  an agent is on the way`, lines: [`Agent ${sent.name} is at work there from ${monthName(sent.ready)}. Then this page can weigh a landing.`], tones: [''], buttons: [] };
  const { to, aim } = shoreFor(g, dark), who = spare(g, to);
  if (!who) return null;
  return {
    nat: g.regions[to].ctrl, title: `${at(g, to)}  \u00B7  nobody has looked`,
    lines: [`${aim === to ? 'Your next aim. ' : aim >= 0 ? `The nearest of them to ${at(g, aim)}, your next aim. ` : ''}Agent ${who.name} is on guard at home and could be there next month, to see what stands on the shore and beside it.`],
    tones: [''],
    buttons: [
      { label: 'SEND AN AGENT TO LOOK', act: `moves:look:${who.id}:${to}`, ok: up, tip: up ? `Agent ${who.name} travels to ${at(g, to)}: a month on the road, then at work there. It costs nothing. An agent on enemy ground can be caught.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${to}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** 'moves:look:<agent>:<province>'. */
export function lookAct(g: Game, part: string[]): { ok: boolean; note: string } {
  const id = Number(part[2]), to = Number(part[3]), who = agentsOf(g, g.human).find((a) => a.id === id), why = whyNotSendAgent(g, id, to);
  if (why !== null || !who || !orderSendAgent(g, id, to)) return { ok: false, note: why ?? 'The agent cannot go there.' };
  return { ok: true, note: `Agent ${who.name} sets out for ${at(g, to)}. The first report comes next month.` };
}
