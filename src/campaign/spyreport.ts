// The intelligence report (release 2; Brian, 9 December 2026 23:04Z: "How do we have the spy intel show in a report?
// Some of it is real and some is fake. Depending on your spy's skills as well as the counter spy's putting fake info
// out there." On 10 December 13:00Z he picked "Ghosts on map and in odds"). The numbers and their rules' words are in
// data/campaign/spyreport.json.
//
// Until now nothing the player's service told him was ever false: every band of his staff's estimates held the truth.
// With this switch on, each country at war with him plants false news on his agents in its ground, as he can plant a
// dummy army on it (spyops.ts): more corps reported where it has troops. Like a conjurer's patter: the better the
// conjurer, the more of the audience sees the dove appear; the sharper the eye in the front row, the likelier it
// catches the sleeve. A plant his agent swallows is a ghost: it stands on his map with the army it was reported with,
// and his attack odds count it, until he checks it (an air photograph, a second agent standing there, or a battle).
// The report grades every line by what his service can know of its source (rank, the enemy's counter-intelligence,
// seen there or heard next door, fresh or a month old, a second agent agreeing), never by whether it is true: a sure
// line can still be false, and a doubtful one true, at the odds the grade says.
//
// The grand campaign only, and only ever against the player's own service. One switch in g.flags, 'spy:lies': the
// release 2 ship list sets it, Options turns it off or on in any month. Off, nothing here is read, no die is thrown,
// and every war plays out exactly as before. The hooks: intel.ts (identify: where he fought; reconnoitre: what is
// checked; the month: plants and second agents), turn.ts (the attack card's odds), the 3D bridge (the map's ghosts,
// the report page).

import { aAn } from './articles';
import data from '../../data/campaign/spyreport.json';
import { Rng, hashString } from '../core/rng';
import type { Agent, Corps, Game, Ghost } from './types';
import type { TicketLine } from '../core/ticket';
import { allied, atWar, headline } from './game';
import { inOrAt, townName } from './towns';
import { garrisonOf } from './siege';
import { INTEL, SIGHT, abroad, agentAt, agentsOf, atWork, corpsKnown, intelRules, note, rankOf, sightOf, skillOf } from './intel';
import { hasVans, lateNews } from './spycraft';
import { enemyDummiesLive } from './staffdummy';
import { toldOf } from './spychecks';

export const LIES = data as unknown as {
  ci: { base: number; vans: number; great: number; most: number; strong: number; fair: number };
  plant: { chance: number; near: number; front: number; most: number; fooled: number; memory: number };
  see: number[];
  seeCi: number;
  keep: number;
  trust: { start: number; rank: number; ci: number; eyes: number; near: number; late: number; fooled: number; agree: number };
  grades: { sure: number; likely: number; possible: number };
  card: { apart: number; wide: number };
};
const P = LIES.plant, T = LIES.trust;

// ---- The switch ---------------------------------------------------------------------------------------

/** False reports are in this campaign. */
export const liesOn = (g: Game): boolean => intelRules(g) && g.flags['spy:lies'] === 1;

/** The Options switch. Off, every report is true again and the ghosts leave the map; on again, those still reported come back. */
export function setLiesRule(g: Game, on: boolean): boolean {
  if (!intelRules(g)) return false;
  if (on) g.flags['spy:lies'] = 1; else delete g.flags['spy:lies'];
  return liesOn(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`spyreport:${g.seed}:${key.join(':')}`)).next();

// ---- Counter-intelligence -------------------------------------------------------------------------------

/** A great power's service: the countries with a number of agents of their own in intel.json. */
const greatPower = (nat: string): boolean => INTEL.agents.most[nat] !== undefined && nat !== '_default';

/** How hard a country's counter-intelligence works to feed his agents false news: 0 to ci.most. */
export function ciOf(g: Game, nat: string): number {
  const C = LIES.ci;
  return Math.min(C.most, C.base + (hasVans(g, nat) ? C.vans : 0) + (greatPower(nat) ? C.great : 0));
}

/** STRONG, FAIR or WEAK. */
export function ciWord(g: Game, nat: string): 'STRONG' | 'FAIR' | 'WEAK' {
  const v = ciOf(g, nat);
  return v >= LIES.ci.strong ? 'STRONG' : v >= LIES.ci.fair ? 'FAIR' : 'WEAK';
}

// ---- Grades ------------------------------------------------------------------------------------------

export type Grade = 'SURE' | 'LIKELY' | 'POSSIBLE' | 'DOUBTFUL';
export const GRADE_PIPS: Record<Grade, number> = { SURE: 4, LIKELY: 3, POSSIBLE: 2, DOUBTFUL: 1 };

/** An agent fooled by a plant found out in the last few months. */
const fooledLately = (g: Game, a: Agent): boolean => (g.intel.fooled?.[a.id] ?? -99) > g.turn - P.memory;

/**
 * How far the service trusts a line, from what it can know of the source alone: the agent's rank, the country's
 * counter-intelligence, seen there or heard next door, fresh or a month old, fooled lately, a second agent agreeing.
 */
export function trustOf(g: Game, a: Agent | undefined, host: string, eyes: boolean, late: boolean, agree: boolean): number {
  const skill = a ? skillOf(a) : 1;
  return T.start + T.rank * (skill - 1) - T.ci * ciOf(g, host) + (eyes ? T.eyes : -T.near) - (late ? T.late : 0) - (a && fooledLately(g, a) ? T.fooled : 0) + (agree ? T.agree : 0);
}

export function gradeOf(trust: number): Grade {
  const G = LIES.grades;
  return trust >= G.sure ? 'SURE' : trust >= G.likely ? 'LIKELY' : trust >= G.possible ? 'POSSIBLE' : 'DOUBTFUL';
}

// ---- Ghosts -------------------------------------------------------------------------------------------

/** The provinces an agent at work has in view: its own, and those around it (intel.json sight.full rings). */
function viewOf(g: Game, a: Agent): number[] {
  const out = new Set<number>([a.reg]);
  let ring = [a.reg];
  for (let d = 1; d <= INTEL.sight.full && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (!out.has(j)) { out.add(j); next.push(j); }
    ring = next;
  }
  return [...out].sort((x, y) => x - y);
}

/** A country's troops in the field in a province (not fortress troops, not a town's garrison). */
export const troopsOf = (g: Game, nat: string, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort');

/**
 * " outside Saarbrucken", where the player's map shows him this enemy's troops inside the town, or nothing. A check
 * counts the army in the field: without the word, "3 corps and no more" stood beside a map that showed a fourth, in the
 * town (the Mac's pictures of 22 December 2026). It tells him of no garrison his map does not (the glance's own rule).
 */
export function outside(g: Game, nat: string, reg: number): string {
  const r = g.regions[reg], me = g.human, inside = garrisonOf(r).filter((c) => !c.dead && c.nat === nat);
  if (!me || !inside.length) return '';
  if (!agentAt(g, reg, me) && (sightOf(g, me)[reg] !== SIGHT.full || !inside.some((c) => corpsKnown(g, c, me).level !== 'none'))) return '';
  return townName(r) === r.name ? ' outside the town' : ` outside ${townName(r)}`;
}

/** How many divisions a usual corps of this country has, at least 1. */
export function usualDivs(g: Game, nat: string): number {
  let sum = 0, n = 0;
  for (const c of g.corps) if (!c.dead && c.nat === nat && c.kind !== 'fort') { sum += c.divs; n++; }
  return Math.max(1, Math.round(n ? sum / n : 3));
}

/** True where the province borders ground of the player's side. */
const onHisFront = (g: Game, me: string, reg: number): boolean => g.regions[reg].nb.some((j) => { const c = g.regions[j].ctrl; return c === me || (!!c && allied(g, c, me)); });

/** Why a ghost no longer stands, worked out from the war as it is now: '' where it still does. */
function goneNow(g: Game, x: Ghost): string {
  const me = g.human;
  if (!me) return 'gone';
  // (The enemy's dummy armies, staffdummy.ts: packed away with their switch off; they stand their own rule's months.)
  if (x.dummy !== undefined && !enemyDummiesLive(g)) return 'gone';
  const r = g.regions[x.reg];
  if (r.ctrl === me || allied(g, r.ctrl, me) || !troopsOf(g, x.nat, x.reg).length) return 'gone';
  if (x.dummy !== undefined ? x.dummy < g.turn : x.turn + LIES.keep <= g.turn) return 'old';
  return '';
}

/** The ghosts the player believes in now: reported, not found out, with the army they were reported with still there. */
export function ghostsOf(g: Game, viewer: string | null = g.human): Ghost[] {
  if (!liesOn(g) || viewer === null || viewer !== g.human) return [];
  return (g.intel.ghosts ?? []).filter((x) => !x.out && !goneNow(g, x));
}

/** The live ghosts of one province, of countries at war with the viewer: corps and divisions they add, and their lines. */
export function ghostAt(g: Game, reg: number, viewer: string | null = g.human): { corps: number; divs: number; list: Ghost[] } | null {
  const list = ghostsOf(g, viewer).filter((x) => x.reg === reg);
  if (!list.length) return null;
  return { corps: list.reduce((s, x) => s + x.corps, 0), divs: list.reduce((s, x) => s + x.divs, 0), list };
}

/** The agent of his a plant was fed to: none for a dummy army, which his forward posts report (staffdummy.ts). */
const agentOf = (g: Game, x: Ghost): Agent | undefined => (x.dummy !== undefined ? undefined : g.intel.agents.find((a) => a.id === x.by && a.nat === g.human));

/** Who reported a ghost, and how they knew, for the map's tag and the report: an agent of his, or his forward posts. */
export function ghostSource(g: Game, x: Ghost): { from: string; how: string } {
  if (x.dummy !== undefined) return { from: 'Your forward posts', how: 'seen across the line, heard on the radio' };
  const by = agentOf(g, x);
  return { from: by ? `Agent ${by.name}` : 'An agent', how: `${x.eyes ? 'seen with own eyes' : 'heard next door'}${x.late ? ", last month's news" : ''}` };
}

/** "Agent Thimble reported", "your forward posts reported", or "reported" where the agent is gone. */
export const reportedBy = (g: Game, x: Ghost): string => {
  if (x.dummy !== undefined) return 'your forward posts reported';
  const by = agentOf(g, x);
  return by ? `Agent ${by.name} reported` : 'reported';
};

/** What a ghost found out turns out to have been: a plant on an agent, or a dummy army. */
export const falseWord = (g: Game, x: Ghost): string => `${aAn(g.nations[x.nat].adj)} ${g.nations[x.nat].adj} ${x.dummy !== undefined ? 'dummy army' : 'plant'}`;

/** The grade the service gives a ghost: the same as a true line from the same source would get. */
export function ghostGrade(g: Game, x: Ghost): Grade {
  return gradeOf(trustOf(g, agentOf(g, x), x.nat, x.eyes, !!x.late, x.agree !== undefined));
}

/** What a ghost claims, in words: "2 armoured corps, about 8 divisions". */
export function ghostWords(x: Pick<Ghost, 'corps' | 'divs' | 'kind'>): string {
  const kind = x.kind === 'arm' ? 'armoured ' : '';
  return `${x.corps} ${kind}corps, about ${x.divs} division${x.divs === 1 ? '' : 's'}`;
}
/** What a ghost claimed beyond the troops that stand there, to open a sentence's second half: "the further 3 corps, about 9 divisions", "the further corps, about 2 divisions". */
export const furtherWords = (x: Pick<Ghost, 'corps' | 'divs' | 'kind'>): string => `the further ${ghostWords(x).replace(/^1 /, '')}`;
/**
 * Whether what turned out false is told as the further corps it was: a dummy army always, and a plant fed to an agent where
 * as many corps or more stood there. (The newcomer's playtest of 26 December 2026: "The battle at Kassala met 2 corps, 2
 * divisions, not the 2 corps, about 2 divisions Agent Gimlet reported there: a British plant." Both had said two: two were
 * there, and the plant had put two more beside them.)
 */
const besides = (x: Ghost, real: Corps[]): boolean => x.dummy !== undefined || real.length >= x.corps;
/** Troops that stand somewhere, in words: "2 corps, 7 divisions", "1 corps, 1 division", or none at all. */
const troopWords = (xs: Corps[]): string => {
  const d = Math.round(xs.reduce((s, c) => s + c.divs, 0));
  return xs.length ? `${xs.length} corps, ${d} division${d === 1 ? '' : 's'}` : 'no troops at all';
};
/** "were" for the corps a ghost claimed, "was" for a single one. */
export const wereWord = (x: Pick<Ghost, 'corps'>): string => (x.corps === 1 ? 'was' : 'were');

function record(g: Game, a: Agent | undefined, field: 'wrong' | 'saw'): void {
  if (!a) return;
  const r = ((g.intel.records ??= {})[a.id] ??= { wrong: 0, saw: 0 });
  r[field]++;
}

/** An agent of his who saw through a plant or a dummy army has it on its record. */
export function creditSaw(g: Game, a: Agent): void {
  record(g, a, 'saw');
}

/** The title of the news that one of the enemy's dummy armies is found out, as foundOut words it. */
export const SHAM_SEEN = /^The .+ dummy army ((?:in|at|on) .+) is seen through$/;

/** Stamps a ghost false: found out by an air photograph, a second agent, a battle there, or by taking the ground. */
export function foundOut(g: Game, x: Ghost, how: NonNullable<Ghost['out']>['how'], text: string): void {
  x.out = { turn: g.turn, how, text };
  const a = agentOf(g, x);
  record(g, a, 'wrong');
  if (a) (g.intel.fooled ??= {})[a.id] = g.turn;
  const me = g.human;
  // (The enemy's dummy armies, release 2: one of those found out is news with a title of its own, so that the month's
  // card carries it. A plant fed to an agent is told as before.)
  if (me) headline(g, 'info', text, me, x.reg, x.dummy !== undefined && g.regions[x.reg] ? { head: `The ${g.nations[x.nat]?.adj ?? 'enemy'} dummy army ${inOrAt(g.regions[x.reg])} is seen through` } : undefined);
}

/**
 * The month's plants, for the player's month: each country at war with him may feed a plant to each agent of his at
 * work in its ground. A plant the agent sees through is noted as such; one it swallows becomes a ghost. Then every
 * live ghost meets the player's other agents standing where it stands: one who sees through it finds it out, one who
 * does not agrees with it. Ghosts gone stale or with their army gone are let go.
 */
export function liesMonth(g: Game, nat: string): void {
  if (!liesOn(g) || nat !== g.human) return;
  const me = nat;
  const all = g.intel.ghosts ??= [];
  // Reports of armies that have moved on, or gone stale, are let go: the ghosts found out stay one more month for the report.
  for (const x of [...all]) {
    if (x.out ? x.out.turn < g.turn - 1 : !!goneNow(g, x)) all.splice(all.indexOf(x), 1);
  }
  const mine = agentsOf(g, me).filter((a) => atWork(g, a) && abroad(g, a) && a.turned === undefined).sort((x, y) => x.id - y.id);
  for (const a of mine) {
    const host = g.regions[a.reg].ctrl;
    if (!host || !atWar(g, me, host)) continue;
    const ci = ciOf(g, host);
    if (draw(g, g.turn, a.id, 'plant') >= ci * P.chance * (fooledLately(g, a) ? P.fooled : 1)) continue;
    // Where: a province in the agent's view where the host's troops stand, beside the agent likelier than its own,
    // and one on the player's front likelier still.
    // (One plant at a time on an army: a province already carrying a live ghost of this country's is passed over.)
    const places = viewOf(g, a).filter((reg) => troopsOf(g, host, reg).length > 0 && !all.some((y) => !y.out && y.reg === reg && y.nat === host && !goneNow(g, y))).map((reg) => ({ reg, w: (reg === a.reg ? 1 : P.near) * (onHisFront(g, me, reg) ? P.front : 1) }));
    if (!places.length) continue;
    let roll = draw(g, g.turn, a.id, 'where') * places.reduce((s, p) => s + p.w, 0), reg = places[places.length - 1].reg;
    for (const p of places) { roll -= p.w; if (roll < 0) { reg = p.reg; break; } }
    const corps = 1 + Math.min(P.most - 1, Math.floor(draw(g, g.turn, a.id, 'size') * P.most));
    const x: Ghost = {
      id: g.intel.ghostNext ?? 1, nat: host, reg, corps, divs: corps * usualDivs(g, host), kind: draw(g, g.turn, a.id, 'kind') < 0.4 ? 'arm' : 'inf',
      by: a.id, turn: g.turn, eyes: reg === a.reg, ...(lateNews(g, a) ? { late: true } : {}),
    };
    g.intel.ghostNext = x.id + 1;
    const see = (LIES.see[skillOf(a) - 1] ?? LIES.see[0]) * (1 - LIES.seeCi * ci);
    const F = g.nations[host];
    if (draw(g, g.turn, a.id, 'see') < see) {
      x.out = { turn: g.turn, how: 'seen', text: `Agent ${a.name} saw through a plant ${inOrAt(g.regions[reg])}: ${F.adj} counter-intelligence put out news of ${ghostWords(x)} there, but no trains had come in to carry them.` };
      record(g, a, 'saw');
      note(g, a, reg, 'plant', x.out.text, true);
    }
    all.push(x);
  }
  // A second agent standing where a live ghost stands looks for it: found out, or agreed with.
  // (A dummy army is no plant on an agent: it is seen through at its own odds, staffdummy.ts enemyDummyMonth.)
  for (const x of all) {
    if (x.out || x.dummy !== undefined || goneNow(g, x)) continue;
    for (const b of mine) {
      if (b.id === x.by || b.reg !== x.reg || x.agree === b.id) continue;
      const ci = ciOf(g, x.nat);
      const see = (LIES.see[skillOf(b) - 1] ?? LIES.see[0]) * (1 - LIES.seeCi * ci);
      const by = agentOf(g, x);
      if (draw(g, g.turn, x.id, b.id, 'second') < see) {
        record(g, b, 'saw');
        foundOut(g, x, 'agent', `Agent ${b.name}, there in person, found no sign of the ${ghostWords(x)} ${by ? `Agent ${by.name} reported` : 'reported'} ${inOrAt(g.regions[x.reg])}: ${aAn(g.nations[x.nat].adj)} ${g.nations[x.nat].adj} plant.`);
        break;
      }
      x.agree = b.id;
    }
  }
  if (!all.length) delete g.intel.ghosts;
}

/**
 * A battle: identify() hands over the corps each side met, where they stood. A live ghost reported with an army his
 * side has just fought is found out there and then: the battle met what was there, and no more.
 */
export function noteFought(g: Game, corps: Corps[]): void {
  if (!liesOn(g) || !g.intel.ghosts?.length) return;
  for (const x of g.intel.ghosts) {
    if (x.out || goneNow(g, x) || !corps.some((c) => c.reg === x.reg && c.nat === x.nat)) continue;
    const real = troopsOf(g, x.nat, x.reg);
    // (The enemy's dummy armies, release 2: a dummy army is reported BESIDE the real corps, and "met 5 corps, not the 3
    // reported" read as if the report had been too small. Its sentence says the further corps were the dummy army.)
    foundOut(g, x, 'battle', besides(x, real)
      ? `The battle ${inOrAt(g.regions[x.reg])} met ${troopWords(real)}${outside(g, x.nat, x.reg)} and no more: ${furtherWords(x)} ${reportedBy(g, x)} there ${wereWord(x)} ${falseWord(g, x)}.`
      : `The battle ${inOrAt(g.regions[x.reg])} met ${troopWords(real)}, not the ${ghostWords(x)} ${reportedBy(g, x)} there: ${falseWord(g, x)}.`);
  }
}

/** The checks of the moment, as reports come in (reconnoitre): every live ghost in a province photographed this month is found out. */
export function checkLies(g: Game, photographed: Set<number>): void {
  if (!liesOn(g) || !g.intel.ghosts?.length) return;
  for (const x of g.intel.ghosts) {
    if (x.out || goneNow(g, x) || !photographed.has(x.reg)) continue;
    const real = troopsOf(g, x.nat, x.reg);
    foundOut(g, x, 'air', besides(x, real)
      ? `An air photograph ${inOrAt(g.regions[x.reg])} found ${troopWords(real)}${outside(g, x.nat, x.reg)}${real.length ? ' and no more' : ''}: ${furtherWords(x)} ${reportedBy(g, x)} ${wereWord(x)} rubber tanks and empty tents, ${falseWord(g, x)}.`
      : `An air photograph ${inOrAt(g.regions[x.reg])} found ${troopWords(real)}, not the ${ghostWords(x)} ${reportedBy(g, x)}: the rest were rubber tanks and empty tents, ${falseWord(g, x)}.`);
  }
}

/** A dummy army's source in the report's words: his forward posts, never an agent. */
const POSTS = 'Your forward posts \u00B7 seen across the line, heard on the radio';

/** A ghost's record for the report: how sure, and the words of its source. */
export function sourceWords(g: Game, a: Agent | undefined, eyes: boolean, late: boolean): string {
  // (The Mac's pictures of 10 December: the first rank is itself called "Agent", which read "Agent Thimble, Agent".)
  const who = a ? `Agent ${a.name}, ${skillOf(a) <= 1 ? 'new to the work' : rankOf(a)}` : 'An agent no longer in your service';
  return `${who} · ${eyes ? 'seen with its own eyes' : 'heard next door'} · ${late ? "last month's news" : 'this month'}`;
}

/** The odds a ghost puts on an attack: the share of the defence that is real, 1 with none. */
export function ghostShare(g: Game, reg: number, defenders: Corps[], viewer: string | null = g.human): { share: number; corps: number; divs: number; list: Ghost[] } | null {
  const at = ghostAt(g, reg, viewer);
  if (!at) return null;
  const list = at.list.filter((x) => defenders.some((c) => c.nat === x.nat));
  if (!list.length) return null;
  const real = defenders.reduce((s, c) => s + c.divs * Math.max(0.05, c.str), 0);
  const divs = list.reduce((s, x) => s + x.divs, 0);
  return { share: real > 0 ? real / (real + divs) : 1, corps: list.reduce((s, x) => s + x.corps, 0), divs, list };
}

/** The chance of taking the ground, from the low end of the staff's band to the high: one figure where they agree. */
export interface ChanceBand { lo: number; hi: number }

/** True where a band is so wide that its ends say nothing: from a long shot to a near certainty. */
export const anyonesGuess = (c: ChanceBand): boolean => c.hi - c.lo > LIES.card.wide;

/** A chance in the card's words: "no chance", "about 45%", "20 to 60%", "certain", and "anyone's guess" where the band says nothing. */
export function bandWords(c: ChanceBand): string {
  const pct = (p: number): number => (p >= 0.9995 ? 100 : p <= 0.0005 ? 0 : Math.min(99, Math.max(1, Math.round(p * 100))));
  const lo = pct(c.lo), hi = pct(c.hi);
  if (anyonesGuess(c)) return "anyone's guess";
  return lo !== hi ? `${lo} to ${hi}%` : lo === 0 ? 'no chance' : lo === 100 ? 'certain' : `about ${lo}%`;
}

/**
 * The attack card's line for a ghost counted in its odds. `chance` is the attack's chance with the reported corps there
 * and without them. (The campaign playtest, 22 December 2026: one report nobody had checked read "no chance" at Bern,
 * and a probe turned it into 43%. A card that gives only the first figure is believed, and the front stands still.)
 */
export function ghostTicket(g: Game, gh: { corps: number; divs: number; list: Ghost[] }, chance?: { there: ChanceBand; gone: ChanceBand }): TicketLine {
  const x = gh.list[0], a = agentOf(g, x);
  const posts = gh.list.filter((y) => y.dummy !== undefined).length;
  const who = posts === gh.list.length ? 'Your forward posts report' : posts ? 'Your agents and your forward posts report' : gh.list.length > 1 ? 'Your agents report' : a ? `Agent ${a.name} reports` : 'A report says';
  const grade = gh.list.map((y) => ghostGrade(g, y)).sort((p, q) => GRADE_PIPS[q] - GRADE_PIPS[p])[0];
  const there = chance ? bandWords(chance.there) : '', gone = chance ? bandWords(chance.gone) : '';
  const counted = there === gone ? 'Counted in these odds.' : `Counted in these odds: ${there} with them there, ${gone} without them.`;
  return {
    label: 'Reported',
    value: `${who} ${ghostWords({ corps: gh.corps, divs: gh.divs, kind: gh.list.every((y) => y.kind === 'arm') ? 'arm' : 'inf' })} more here: ${grade.toLowerCase()}, not checked`,
    effect: posts === gh.list.length ? `${counted} An air photograph, an agent of yours at work there or a probe would show whether they are there.` : `${counted} An air photograph, a second agent there or a probe would show whether they are there.`,
  };
}

// ---- The report ---------------------------------------------------------------------------------------

/** One line of the intelligence report: where, what was reported, by whom and how, how sure, and whether it is checked. */
export interface ReportLine {
  reg: number;
  place: string;
  nat: string;
  what: string;
  source: string;
  grade: Grade;
  checked: 'NOT YET' | 'CONFIRMED' | 'FALSE';
  /** For a line checked: what found it out or bore it out. For one not checked and doubtful: why the service doubts it. */
  why: string;
  /** Not checked, on ground at war with him: an air photograph would check it. */
  open: boolean;
}

/** The report's head: each country at war with him whose ground his agents work in, and how hard it plants false news. */
export interface CiLine { nat: string; word: 'STRONG' | 'FAIR' | 'WEAK'; text: string; agents: number }

export interface ReportView { lines: ReportLine[]; ci: CiLine[]; records: { name: string; saw: number; wrong: number }[]; seen: number }

/** The best agent of his reporting on a province: one standing there before one next door, the higher rank first. */
function sourceFor(g: Game, mine: Agent[], reg: number): Agent | undefined {
  const here = mine.filter((a) => a.reg === reg), near = mine.filter((a) => a.reg !== reg && g.regions[a.reg].nb.includes(reg));
  const best = (xs: Agent[]): Agent | undefined => [...xs].sort((p, q) => skillOf(q) - skillOf(p) || p.id - q.id)[0];
  return best(here) ?? best(near);
}

/** What a force is, in the report's words: "3 corps (1 armoured), 9 divisions". */
function forceWords(corps: number, armoured: number, divs: number): string {
  return `${corps} corps${armoured > 0 && armoured < corps ? ` (${armoured} armoured)` : armoured === corps && corps > 0 ? ', armoured' : ''}, ${divs} division${divs === 1 ? '' : 's'}`;
}

/**
 * The intelligence report: every foreign army his agents at work have in view, as reported (the plants they swallowed
 * counted in), graded by its source; the lines found out this month and last, stamped FALSE; the lines borne out by
 * an air photograph or a battle this month, CONFIRMED. Null with the switch off.
 */
export function reportView(g: Game, photographed: Set<number>): ReportView | null {
  const me = g.human;
  if (!liesOn(g) || !me) return null;
  const mine = agentsOf(g, me).filter((a) => atWork(g, a) && abroad(g, a));
  const view = new Set<number>();
  for (const a of mine) for (const reg of viewOf(g, a)) view.add(reg);
  const live = ghostsOf(g, me);
  const lines: ReportLine[] = [];
  const lineFor = (reg: number, nat: string): void => {
    const r = g.regions[reg];
    const real = troopsOf(g, nat, reg);
    const ghosts = live.filter((x) => x.reg === reg && x.nat === nat);
    const x = ghosts[0];
    // (A dummy army comes from his forward posts, staffdummy.ts: no agent's name is on it.)
    const posts = !!x && x.dummy !== undefined;
    const a = x ? agentOf(g, x) : sourceFor(g, mine, reg);
    const eyes = x ? x.eyes : !!a && a.reg === reg;
    const late = x ? !!x.late : !!a && lateNews(g, a);
    const grade = gradeOf(trustOf(g, a, nat, eyes, late, !!x && x.agree !== undefined));
    const corps = real.length + ghosts.reduce((s, y) => s + y.corps, 0);
    const armoured = real.filter((c) => c.kind === 'arm').length + ghosts.filter((y) => y.kind === 'arm').reduce((s, y) => s + y.corps, 0);
    const divs = Math.round(real.reduce((s, c) => s + c.divs, 0) + ghosts.reduce((s, y) => s + y.divs, 0));
    const fought = real.some((c) => g.intel.how?.[c.id] === 'battle' && g.intel.known?.[c.id] === g.turn);
    // (Prisoners talk and Night patrols, release 2, spychecks.ts: the troops there were named this month. Null with their switches off.)
    const told = toldOf(g, reg);
    const sure = !ghosts.length && (photographed.has(reg) || fought || told !== null);
    const doubt = !sure && grade === 'DOUBTFUL' && a ? `${a.name} ${eyes ? 'saw it, but its cover is thin here and the enemy is good at this' : 'heard it next door: nobody has seen it with their own eyes'}${late ? ", and it is last month's news" : ''}.` : '';
    lines.push({
      reg, place: r.name, nat, what: forceWords(corps, armoured, divs), source: posts ? POSTS : sourceWords(g, a, eyes, late), grade,
      checked: sure ? 'CONFIRMED' : 'NOT YET', why: sure ? (photographed.has(reg) ? 'An air photograph this month shows it as reported.' : fought ? 'Your troops fought it this month: it is as reported.' : told!) : doubt,
      open: !sure && atWar(g, me, nat),
    });
  };
  for (const reg of [...view].sort((x, y) => x - y)) {
    const r = g.regions[reg];
    const nats = [...new Set(r.units.filter((c) => !c.dead && c.kind !== 'fort' && !allied(g, c.nat, me)).map((c) => c.nat))].sort();
    for (const nat of nats) lineFor(reg, nat);
  }
  // (What his forward posts report of a dummy army where no agent of his has the ground in view: its own line.)
  for (const x of live) if (x.dummy !== undefined && !view.has(x.reg)) lineFor(x.reg, x.nat);
  for (const x of g.intel.ghosts ?? []) {
    if (!x.out || x.out.turn < g.turn - 1) continue;
    const a = agentOf(g, x);
    lines.push({ reg: x.reg, place: g.regions[x.reg].name, nat: x.nat, what: ghostWords(x), source: x.dummy !== undefined ? POSTS : sourceWords(g, a, x.eyes, !!x.late), grade: ghostGrade(g, x), checked: 'FALSE', why: x.out.text, open: false });
  }
  const order = { 'NOT YET': 0, CONFIRMED: 1, FALSE: 2 } as const;
  lines.sort((p, q) => order[p.checked] - order[q.checked] || GRADE_PIPS[p.grade] - GRADE_PIPS[q.grade] || (p.place < q.place ? -1 : p.place > q.place ? 1 : 0) || (p.nat < q.nat ? -1 : 1));
  const hosts = [...new Set(mine.map((a) => g.regions[a.reg].ctrl).filter((h) => !!h && atWar(g, me, h)))].sort();
  const ci = hosts.map((h): CiLine => {
    const word = ciWord(g, h), n = mine.filter((a) => g.regions[a.reg].ctrl === h).length;
    return { nat: h, word, agents: n, text: `${hasVans(g, h) ? 'Radio-detection vans on the roads.' : 'No radio-detection vans.'} Plants false news ${word === 'STRONG' ? 'often' : word === 'FAIR' ? 'now and then' : 'rarely'}. Your agents there: ${n}.` };
  });
  const records = agentsOf(g, me).map((a) => ({ name: a.name, saw: g.intel.records?.[a.id]?.saw ?? 0, wrong: g.intel.records?.[a.id]?.wrong ?? 0 })).filter((r) => r.saw + r.wrong > 0).sort((p, q) => (p.name < q.name ? -1 : 1));
  return { lines, ci, records, seen: live.length };
}
