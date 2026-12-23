// Spycraft (release 2; Brian, 9 December 2026 17:59Z: yes to three spy ideas, "Night drop", "Cover stories" and
// "Radio hunters"). The numbers and their rules' words are in data/campaign/spycraft.json.
//
// NIGHT DROP: an agent is parachuted by night onto foreign ground within a bomber's reach of one of his country's
// airfields. At work there the same month instead of a month later, for money, and the landing is the danger: the
// first month's chance of being caught is higher.
// COVER STORIES: each agent works under a cover. A diplomat is safe (caught half as often, and expelled rather than lost
// when caught at peace) but keeps his hands clean; a journalist travels openly to countries at peace and is at work the
// same month, but asks questions; a businessman reads a government's books in any of its towns with industry, but at
// war his trade is suspect.
// RADIO HUNTERS: an agent abroad reports often (fresh news) or rarely (safer, last month's news). A country can build
// radio-detection vans, which find the agents who report often, and help its own hunters.
//
// The grand campaign only, and only ever for or against the player's own agents, like the rest of the secret war (the
// computer's services keep no agents). Each part has its own switch in g.flags, 'spy:drop', 'spy:cover', 'spy:radio':
// the release 2 ship list sets them, Options turns them off or on in any month. With all three off nothing here is
// read, and every war plays out exactly as before. The hooks are in intel.ts (the chance of being caught, sending, the
// books, the month, the hunt) and the views in intel.ts's spy room.

import data from '../../data/campaign/spycraft.json';
import type { Agent, Game, Region } from './types';
import { allied, atWar, headline, placeName, theName } from './game';
import { inOrAt } from './towns';
import { airRange, hasAirfield, km } from './air';
import { BUDGET } from './economy';
import { abroad, agentById, agentsOf, atWork, intelRules, note, whyNotSend } from './intel';
import { underFog } from './staffknows';

export type Cover = 'plain' | 'diplomat' | 'journalist' | 'business';
export type Radio = 'often' | 'rarely';
export const COVERS: Cover[] = ['plain', 'diplomat', 'journalist', 'business'];
export const RADIOS: Radio[] = ['often', 'rarely'];

export const SPYCRAFT = data as unknown as {
  drop: { cost: number; risk: number };
  cover: { settle: number; diplomat: { caught: number }; journalist: { caught: number }; business: { war: number } };
  radio: { rarely: number; vans: { cost: number; often: number; rarely: number; hunt: number } };
};
const D = SPYCRAFT.drop, C = SPYCRAFT.cover, R = SPYCRAFT.radio;

// ---- The switches ---------------------------------------------------------------------------------------

/** Night drops are in this campaign. */
export const dropOn = (g: Game): boolean => intelRules(g) && g.flags['spy:drop'] === 1;
/** Cover stories are in this campaign. */
export const coverOn = (g: Game): boolean => intelRules(g) && g.flags['spy:cover'] === 1;
/** Radio hunters are in this campaign. */
export const radioOn = (g: Game): boolean => intelRules(g) && g.flags['spy:radio'] === 1;

const setFlag = (g: Game, key: string, on: boolean): boolean => {
  if (!intelRules(g)) return false;
  if (on) g.flags[key] = 1; else delete g.flags[key];
  return on;
};
/** The Options switch for night drops. Off, no agent can be dropped; one dropped already lands as if on foot. */
export const setDropRule = (g: Game, on: boolean): boolean => setFlag(g, 'spy:drop', on) === on && dropOn(g) === on;
/** The Options switch for cover stories. Off, every agent works plain; on again, each takes up the cover it had. */
export const setCoverRule = (g: Game, on: boolean): boolean => setFlag(g, 'spy:cover', on) === on && coverOn(g) === on;
/** The Options switch for radio hunters. Off, every agent reports as before and no country's vans are on the roads. */
export const setRadioRule = (g: Game, on: boolean): boolean => setFlag(g, 'spy:radio', on) === on && radioOn(g) === on;

// ---- Words ----------------------------------------------------------------------------------------------

export const COVER_WORDS: Record<Cover, { label: string; as: string; text: string }> = {
  plain: { label: 'Plain', as: 'a face in the crowd', text: 'No cover story: a face in the crowd, as every agent was before.' },
  diplomat: {
    label: 'Diplomat', as: 'a diplomat',
    text: `Works from an embassy: caught ${C.diplomat.caught === 0.5 ? 'half as often' : `${Math.round(C.diplomat.caught * 100)}% as often`}, and caught in a country at peace with yours, expelled and sent home rather than lost. Watches and reads the books, never sabotage or theft. At war the embassies are shut and the cover counts for nothing.`,
  },
  journalist: {
    label: 'Journalist', as: 'a journalist',
    text: `Travels openly on a press pass: sent to a country at peace with yours, at work the same month. Asks questions, and is caught ${Math.round((C.journalist.caught - 1) * 100)}% more often everywhere.`,
  },
  business: {
    label: 'Businessman', as: 'a businessman',
    text: `Reads a government's books in any of its towns with industry, not only in its capital. At war the trade is suspect: caught ${Math.round((C.business.war - 1) * 100)}% more often in a country at war with yours.`,
  },
};

export const RADIO_WORDS: Record<Radio, { label: string; text: string }> = {
  often: { label: 'Often', text: 'Reports by wireless often: the news is fresh, but radio-detection vans find a busy transmitter.' },
  rarely: {
    label: 'Rarely',
    text: `Reports rarely: caught ${Math.round(R.rarely * 100)}% as often, but the armies the agent watches are known only as last month's report, never fresh.`,
  },
};

/** What radio-detection vans do, in a sentence for the secret service. */
export const VANS_TEXT = `Radio-detection vans listen for enemy wireless on your ground: your agents hunting enemy agents at home find them ${R.vans.hunt === 1.5 ? 'half as often again' : `${Math.round((R.vans.hunt - 1) * 100)}% more often`}. A country at war with you builds its own once it has met your agents: there, an agent who reports often is caught ${Math.round((R.vans.often - 1) * 100)}% more often, one who reports rarely ${Math.round((R.vans.rarely - 1) * 100)}% more.`;

// ---- What a cover and a wireless do ---------------------------------------------------------------------

/** The cover an agent works under, as the switch has it: plain with the switch off. */
export const coverOf = (g: Game, a: Agent): Cover => (coverOn(g) ? a.cover ?? 'plain' : 'plain');
/** How often an agent reports, as the switch has it: often with the switch off. */
export const radioOf = (g: Game, a: Agent): Radio => (radioOn(g) && a.radio === 'rarely' ? 'rarely' : 'often');
/** True where a country's radio-detection vans are on the roads (with the switch on). */
export const hasVans = (g: Game, nat: string): boolean => radioOn(g) && g.flags[`vans:${nat}`] !== undefined;

/** A diplomat's cover where the agent stands: it counts only in a country at peace with his own (at war the embassies are shut). */
const embassy = (g: Game, a: Agent): boolean => coverOf(g, a) === 'diplomat' && !atWar(g, a.nat, g.regions[a.reg].ctrl);

/** What the agent's cover and wireless do to the chance of being caught where he stands abroad: 1 with every switch off. */
export function craftRisk(g: Game, a: Agent): number {
  const host = g.regions[a.reg].ctrl;
  let k = 1;
  const c = coverOf(g, a);
  if (c === 'diplomat' && embassy(g, a)) k *= C.diplomat.caught;
  else if (c === 'journalist') k *= C.journalist.caught;
  else if (c === 'business' && atWar(g, a.nat, host)) k *= C.business.war;
  if (radioOn(g)) {
    const vans = hasVans(g, host);
    k *= radioOf(g, a) === 'rarely' ? R.rarely * (vans ? R.vans.rarely : 1) : vans ? R.vans.often : 1;
  }
  return k;
}

/** The landing's added chance of being caught, in the month of a night drop and the month after (when it is drawn). */
export const dropRisk = (g: Game, a: Agent): number => (dropOn(g) && a.drop !== undefined && g.turn <= a.drop + 1 ? D.risk : 0);

/** True where a caught agent is expelled and comes home rather than being lost: a diplomat in a country at peace with his own. */
export const expelled = (g: Game, a: Agent): boolean => embassy(g, a);

/** True where an agent with a businessman's cover reads this government's books here: one of its own towns with industry. */
export const businessBooks = (g: Game, a: Agent, r: Region): boolean => coverOf(g, a) === 'business' && r.fac > 0 && r.owner === r.ctrl;

/** Why the agent's cover forbids this work, or null: a diplomat at peace watches and reads the books, nothing more. */
export function coverBar(g: Game, a: Agent, work: string): string | null {
  if (work === 'watch' || work === 'books' || !embassy(g, a)) return null;
  return 'A diplomat keeps clean hands: watching and the books only. Give the agent another cover for this.';
}

/** True where a journalist's press pass takes the agent there at once: foreign ground at peace with his country. */
export function pressPass(g: Game, a: Agent, to: number): boolean {
  const r = g.regions[to];
  return !!r && coverOf(g, a) === 'journalist' && !allied(g, r.ctrl, a.nat) && !atWar(g, a.nat, r.ctrl);
}

/** What a country's vans do for its own hunters at home: 1 without. */
export const huntBoost = (g: Game, nat: string): number => (hasVans(g, nat) ? R.vans.hunt : 1);

/** True where the agent's corps in view are known only as last month's report: an agent abroad who reports rarely. */
export const lateNews = (g: Game, a: Agent): boolean => radioOf(g, a) === 'rarely' && abroad(g, a);

// ---- Night drop ---------------------------------------------------------------------------------------

/** What a night drop costs, as the interface shows money. */
export const dropCost = (): number => Math.round(D.cost * BUDGET.scale);
/** The added chance of being caught in the first month, in percent. */
export const dropRiskPct = (): number => Math.round(D.risk * 100);

/** The nearest airfield of the country to a province, how far it is, and how far its bombers reach. from is -1 where none is in reach. */
export function dropReach(g: Game, nat: string, to: number): { from: number; km: number; range: number } {
  const range = airRange({ nat, name: '' }, g).bmr;
  let best = -1, d = Infinity;
  for (const r of g.regions) {
    if (r.ctrl !== nat || !hasAirfield(g, r.id)) continue;
    const k = km(g, r.id, to);
    if (k < d) { d = k; best = r.id; }
  }
  return { from: d <= range ? best : -1, km: Number.isFinite(d) ? Math.round(d) : -1, range: Math.round(range) };
}

/** Why the agent cannot be dropped by night on this province, or null where he can. The road's refusals come first. */
export function whyNotDrop(g: Game, nat: string, id: number, to: number): string | null {
  if (!dropOn(g)) return 'Night drops are switched off in Options.';
  const road = whyNotSend(g, nat, id, to);
  if (road) return road;
  const r = g.regions[to];
  if (allied(g, r.ctrl, nat)) return `${placeName(r.name, true)} is your own side's ground: the agent goes there by road.`;
  const reach = dropReach(g, nat, to);
  if (reach.from < 0) return reach.km < 0 ? 'Your country holds no airfield to fly from.' : `No airfield of yours is within a bomber's reach of ${placeName(r.name)}: the nearest is ${reach.km.toLocaleString('en-US')} km away, and your bombers reach ${reach.range.toLocaleString('en-US')} km.`;
  if ((g.nations[nat]?.pp ?? 0) < D.cost) return `A night drop costs ${dropCost().toLocaleString('en-US')}. The treasury does not have it.`;
  return null;
}

/** Parachutes the agent in by night: at work there this month, for the price, with the landing's risk in the first month. */
export function dropAgent(g: Game, nat: string, id: number, to: number): boolean {
  if (whyNotDrop(g, nat, id, to)) return false;
  const a = agentById(g, nat, id)!;
  const r = g.regions[to];
  g.nations[nat].pp -= D.cost;
  a.reg = to;
  a.ready = g.turn;
  a.drop = g.turn;
  a.came = g.turn;
  a.mission = 'watch';
  delete a.recover;
  note(g, a, to, 'dropped', `Agent ${a.name} is dropped by parachute ${inOrAt(r)} tonight and is at work at once. The landing is the danger: ${dropRiskPct()}% more chance of being caught this first month.`, true);
  return true;
}

// ---- Cover stories ---------------------------------------------------------------------------------------

/** Why the agent cannot take up this cover now, or null. */
export function whyNotCover(g: Game, nat: string, id: number, c: Cover): string | null {
  if (!coverOn(g)) return 'Cover stories are switched off in Options.';
  const a = agentById(g, nat, id);
  if (!a) return 'There is no such agent.';
  if (!COVERS.includes(c)) return 'There is no such cover.';
  if ((a.cover ?? 'plain') === c) return `${a.name} already works as ${COVER_WORDS[c].as}.`;
  if (a.recover === g.turn) return `${a.name} is still settling into the last cover: try again next month.`;
  return null;
}

/** The agent takes up a new cover: at once at home or on the road; abroad at work, quiet for a month while it takes. */
export function takeCover(g: Game, nat: string, id: number, c: Cover): boolean {
  if (whyNotCover(g, nat, id, c)) return false;
  const a = agentById(g, nat, id)!;
  if (c === 'plain') delete a.cover; else a.cover = c;
  const r = g.regions[a.reg];
  if (abroad(g, a) && atWork(g, a)) {
    a.ready = g.turn + C.settle;
    a.recover = g.turn;
    note(g, a, a.reg, 'cover', `Agent ${a.name} becomes ${COVER_WORDS[c].as} ${inOrAt(r)}, and keeps quiet while the new identity takes: at work again next month.`, true);
  }
  // (Work the new cover forbids is dropped: the agent watches instead.)
  if (coverBar(g, a, a.mission)) a.mission = 'watch';
  return true;
}

// ---- Radio hunters -------------------------------------------------------------------------------------

/** Why the agent cannot change how often it reports, or null. */
export function whyNotRadio(g: Game, nat: string, id: number, r: Radio): string | null {
  if (!radioOn(g)) return 'Radio hunters are switched off in Options.';
  const a = agentById(g, nat, id);
  if (!a) return 'There is no such agent.';
  if (!RADIOS.includes(r)) return 'Often or rarely.';
  if (radioOf(g, a) === r) return `${a.name} already reports ${r}.`;
  return null;
}

/** Sets how often the agent reports: from this month on. */
export function setRadio(g: Game, nat: string, id: number, r: Radio): boolean {
  if (whyNotRadio(g, nat, id, r)) return false;
  const a = agentById(g, nat, id)!;
  if (r === 'rarely') a.radio = 'rarely'; else delete a.radio;
  return true;
}

/** What the vans cost, as the interface shows money. */
export const vansCost = (): number => Math.round(R.vans.cost * BUDGET.scale);

/** Why this country cannot build radio-detection vans now, or null. */
export function whyNotVans(g: Game, nat: string): string | null {
  if (!radioOn(g)) return 'Radio hunters are switched off in Options.';
  const n = g.nations[nat];
  if (!n?.alive) return 'There is no government left to build them.';
  if (hasVans(g, nat)) return 'Your radio-detection vans are already on the roads.';
  if (n.pp < R.vans.cost) return `The vans cost ${vansCost().toLocaleString('en-US')}. The treasury does not have it.`;
  return null;
}

/** Builds the country's radio-detection vans, once. */
export function buildVans(g: Game, nat: string): boolean {
  if (whyNotVans(g, nat)) return false;
  g.nations[nat].pp -= R.vans.cost;
  g.flags[`vans:${nat}`] = g.turn;
  return true;
}

/**
 * The computer's countries at war with the player build their vans as soon as they can pay, once one of his agents is
 * at work on their ground or they have caught one (g.flags 'spycaught:<nat>'). Where one of his agents works there, he
 * hears of it. Run with his month (intel.ts intelTick).
 *
 * (The enemy under your fog, release 2, staffknows.ts.) Under the fog a country does not know of an agent it has never
 * met: it builds them once it has caught one, or once an attempt of his agents has raised the alarm on its ground
 * (intel.ts attempt, g.intel.heat; remembered as g.flags 'spymet:<nat>'), as he learns of theirs from an arrest or from
 * what they blow up.
 */
export function computerVans(g: Game, human: string): void {
  if (!radioOn(g)) return;
  const mine = agentsOf(g, human).filter((a) => atWork(g, a) && abroad(g, a));
  for (const n of Object.values(g.nations).sort((x, y) => (x.id < y.id ? -1 : 1))) {
    if (n.id === human || !n.alive || hasVans(g, n.id) || !atWar(g, human, n.id)) continue;
    const there = mine.filter((a) => g.regions[a.reg].ctrl === n.id);
    if (underFog(g, n.id)) {
      if (g.flags[`spymet:${n.id}`] === undefined && Object.keys(g.intel.heat).some((k) => g.intel.heat[+k] > g.turn && g.regions[+k]?.ctrl === n.id)) g.flags[`spymet:${n.id}`] = g.turn;
      if (g.flags[`spycaught:${n.id}`] === undefined && g.flags[`spymet:${n.id}`] === undefined) continue;
    } else if (!there.length && g.flags[`spycaught:${n.id}`] === undefined) continue;
    if (n.pp < R.vans.cost) continue;
    n.pp -= R.vans.cost;
    g.flags[`vans:${n.id}`] = g.turn;
    if (there.length) {
      const text = `Your agents in ${theName(n)} report radio-detection vans on the roads: an agent there who reports often is in more danger now.`;
      note(g, there[0], there[0].reg, 'vans', text, false);
      headline(g, 'info', text, human, there[0].reg);
    }
  }
}
