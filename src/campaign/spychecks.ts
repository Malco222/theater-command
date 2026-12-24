// Three ways to check a spy report (release 2; pitched to Brian on 11 December 2026 after his calm enemy-army screen,
// and his "go" of 22 December 2026 02:54Z). The numbers and their rules' words are in data/campaign/spychecks.json.
//
// Since the intelligence report (spyreport.ts) some of what the player's agents tell him is false, and he had three
// ways to find out: a photograph, a second agent, or a battle on that very ground. These are three more, each with its
// own price, like three ways to check a rumour about a house: ask someone who lived there, look over the fence at
// night, or read about it in the paper.
//
// PRISONERS TALK: the prisoners of a battle he wins name the armies beside it. Real ones are confirmed, false ones found out.
// NIGHT PATROLS: a corps on the front sends a patrol into the next province. It comes back next month with the truth, or
// is caught; either way the enemy there is on his guard for a while. (A probe, game.ts probeLine, is the loud way: at
// once, for moves, order and more men.)
// NEUTRAL NEWSPAPERS: the papers of Stockholm and Lisbon, for a little money each month. They print where enemy armies
// gather, far out of his sight: about half of it so, half of it propaganda, and nothing in the paper says which.
//
// The grand campaign only, and only ever for the player's own service: no computer country gains by any of it. Each part
// has its own switch in g.flags, 'spy:prisoners', 'spy:patrols', 'spy:papers': the release 2 ship list sets them,
// Options turns them off or on in any month. With all three off nothing here is read, no die is thrown, and every war
// plays out exactly as before. The hooks: game.ts (resolveBattle: the prisoners; assess: an enemy on his guard),
// intel.ts (the month; what comes into view), spyreport.ts (the report's CONFIRMED), the 3D bridge (the report page,
// the look at an army, the map's reported armies).

import { aAn } from './articles';
import data from '../../data/campaign/spychecks.json';
import { Rng, hashString } from '../core/rng';
import type { BattleReport, Corps, Game, Ghost, Patrol, PressStory, Region } from './types';
import type { TicketLine } from '../core/ticket';
import { allied, atWar, bloc, fights, headline, men, placeName, theName } from './game';
import { inOrAt } from './towns';
import { armyOf } from './joint';
import { blocked } from './rivers';
import { km } from './air';
import { BUDGET } from './economy';
import { SIGHT, corpsKnown, fogOn, identify, intelRules, note, sightOf } from './intel';
import { falseWord, foundOut, furtherWords, ghostsOf, liesOn, outside, reportedBy, troopsOf, usualDivs, wereWord } from './spyreport';

export interface Paper { id: string; nat: string; place: string }
export const CHECKS = data as unknown as {
  prisoners: { men: number };
  patrol: { home: number; lost: number; wary: number; months: number; caught: Record<string, number> };
  papers: { cost: number; stories: number; truth: number; blur: number; near: number; keep: number; match: number; least: number; list: Paper[] };
};
const PR = CHECKS.prisoners, PT = CHECKS.patrol, PA = CHECKS.papers;

// ---- The switches ---------------------------------------------------------------------------------------

/** Prisoners talk in this campaign. */
export const prisonersOn = (g: Game): boolean => intelRules(g) && g.flags['spy:prisoners'] === 1;
/** Night patrols are in this campaign. */
export const patrolsOn = (g: Game): boolean => intelRules(g) && g.flags['spy:patrols'] === 1;
/** The neutral newspapers are in this campaign. */
export const papersOn = (g: Game): boolean => intelRules(g) && g.flags['spy:papers'] === 1;

const setFlag = (g: Game, key: string, on: boolean): boolean => {
  if (!intelRules(g)) return false;
  if (on) g.flags[key] = 1; else delete g.flags[key];
  return true;
};
/** The Options switch for prisoners who talk. Off, a battle tells only of the army it met, as before. */
export const setPrisonersRule = (g: Game, on: boolean): boolean => setFlag(g, 'spy:prisoners', on) && prisonersOn(g) === on;
/** The Options switch for night patrols. Off, those out come back with nothing to tell, and no enemy is on his guard. */
export function setPatrolsRule(g: Game, on: boolean): boolean {
  if (!setFlag(g, 'spy:patrols', on)) return false;
  if (!on) { delete g.intel.patrols; delete g.intel.wary; }
  return patrolsOn(g) === on;
}
/** The Options switch for the neutral newspapers. Off, nobody reads them, nothing is paid, and their stories leave the map. */
export function setPapersRule(g: Game, on: boolean): boolean {
  if (!setFlag(g, 'spy:papers', on)) return false;
  if (!on) { delete g.intel.press; for (const p of PA.list) { delete g.flags[`papers:${p.id}`]; delete g.flags[`papers:${p.id}:paid`]; } }
  return papersOn(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`spychecks:${g.seed}:${key.join(':')}`)).next();

const COUNT = ['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten'];
const inWords = (n: number): string => COUNT[n] ?? String(n);
const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const listAnd = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const divsOf = (xs: Corps[]): number => Math.round(xs.reduce((s, c) => s + c.divs, 0));
/** "3 corps, 9 divisions", or "no army". */
const force = (xs: Corps[]): string => { const d = divsOf(xs); return xs.length ? `${xs.length} corps, ${d} division${d === 1 ? '' : 's'}` : 'no army'; };
const stand = (xs: Corps[]): string => (divsOf(xs) === 1 ? 'stands' : 'stand');
const num = (n: number): string => n.toLocaleString('en-US');

// ---- A look that shows a province as it is -----------------------------------------------------------------

/** The corps in the field in a province of countries at war with the player. */
const foesAt = (g: Game, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.kind !== 'fort' && atWar(g, g.human!, c.nat));

/** The month a check counts in: the player's own, or, once his month is over, the next he will open. */
const countsIn = (g: Game): number => (g.phase > g.order.indexOf(g.human!) ? g.turn + 1 : g.turn);

/**
 * Prisoners or a patrol have told what stands in a province: its enemy corps are identified, a false report there is
 * found out, a newspaper's story of it is stamped, and the intelligence report confirms the rest for the month.
 * `who` begins the sentence that finds a ghost out: "Prisoners taken in Lorraine say", "The patrol back from Baden says".
 */
function tell(g: Game, reg: number, by: 'prisoners' | 'patrol', who: string, at: string): { real: Corps[]; fresh: number; fakes: Ghost[] } {
  const me = g.human!, r = g.regions[reg];
  const real = foesAt(g, reg);
  const fresh = real.filter((c) => corpsKnown(g, c, me).level !== 'exact').length;
  identify(g, r.units.filter((c) => !c.dead && atWar(g, me, c.nat)), me, by);
  const fakes = ghostsOf(g, me).filter((x) => x.reg === reg);
  for (const x of fakes) {
    const there = troopsOf(g, x.nat, reg);
    foundOut(g, x, by, `${who} ${force(there)} ${stand(there)} ${inOrAt(r)}${outside(g, x.nat, reg)} and no more: ${furtherWords(x)} ${reportedBy(g, x)} there ${wereWord(x)} ${falseWord(g, x)}.`);
  }
  // (Told once his month is over, in a battle he held: it is fresh news in the month he opens next.)
  const when = countsIn(g);
  if (when > g.turn && g.intel.known) for (const c of real) g.intel.known[c.id] = when;
  (g.intel.told ??= {})[reg] = { turn: when, by, at };
  checkPress(g, [reg], by);
  return { real, fresh, fakes };
}

/** What prisoners or a patrol told of a province this month, in the report's words; null where neither did. */
export function toldOf(g: Game, reg: number): string | null {
  const t = g.intel.told?.[reg];
  if (!t || t.turn !== g.turn || !(t.by === 'prisoners' ? prisonersOn(g) : patrolsOn(g))) return null;
  return t.by === 'prisoners' ? `Prisoners taken ${t.at} named the troops there: it is as reported.` : `A patrol of ${t.at} came back this month: it is as reported.`;
}

// ---- Prisoners talk ----------------------------------------------------------------------------------------

/**
 * After a battle: where the player's own corps won it, and the beaten side lost enough men for some to be taken, the
 * prisoners name the enemy armies in the provinces beside it. Returns the battle report's line, or null.
 */
export function prisonersTalk(g: Game, rep: BattleReport, target: Region, attackers: Corps[], defenders: Corps[]): TicketLine | null {
  const me = g.human;
  if (!me || !prisonersOn(g)) return null;
  const att = attackers.some((c) => c.nat === me), def = !att && defenders.some((c) => c.nat === me);
  if (!(att ? rep.taken : def && !rep.taken) || (att ? rep.defLost : rep.attLost) < PR.men) return null;
  const ghosts = ghostsOf(g, me), press = papersLive(g) ? (g.intel.press ?? []).filter((x) => !x.out) : [];
  const beside = target.nb.filter((j) => foesAt(g, j).length || ghosts.some((x) => x.reg === j) || press.some((x) => x.reg === j)).sort((a, b) => a - b);
  if (!beside.length) return null;
  const told = beside.map((j) => ({ r: g.regions[j], ...tell(g, j, 'prisoners', `Prisoners taken ${inOrAt(target)} say`, inOrAt(target)) }));
  const fakes = told.reduce((s, x) => s + x.fakes.length, 0), fresh = told.reduce((s, x) => s + x.fresh, 0);
  const named = told.filter((x) => x.real.length).sort((a, b) => divsOf(b.real) - divsOf(a.real));
  // (The news only where they told him something he did not know: a second battle beside the same ground says no more.)
  if (fresh && named.length) {
    const some = named.slice(0, 3).map((x) => `${x.real.length} corps ${inOrAt(x.r)} (${divsOf(x.real)} division${divsOf(x.real) === 1 ? '' : 's'})`);
    headline(g, 'info', `Prisoners taken ${inOrAt(target)} name the armies beside it: ${listAnd(some)}${named.length > 3 ? `, and more in ${inWords(named.length - 3)} other ${named.length === 4 ? 'province' : 'provinces'}` : ''}.`, me, target.id);
  }
  return {
    label: 'Prisoners talk',
    value: named.length ? `They name ${listAnd(named.slice(0, 3).map((x) => `${x.real.length} corps ${inOrAt(x.r)}`))}${named.length > 3 ? ' and more beyond' : ''}` : 'They say no army stands in the provinces beside this one',
    effect: fakes ? `${upFirst(inWords(fakes))} false report${fakes === 1 ? '' : 's'} found out` : named.length ? 'Those corps are identified this month' : 'A newspaper story of an army there is struck off',
  };
}

// ---- Night patrols -----------------------------------------------------------------------------------------

/** The chance that a patrol into this province is caught: open ground hides nobody, woods and hills do. */
export const patrolRisk = (r: Region): number => PT.caught[r.terrain] ?? PT.caught._default;

/** The patrols the player has out. */
export const patrolsOut = (g: Game): Patrol[] => (patrolsOn(g) ? g.intel.patrols ?? [] : []);

/** A corps of the player's that can send a patrol into the province now: a fighting corps in the field beside it with none out. */
function canPatrol(g: Game, c: Corps, r: Region): boolean {
  return !c.dead && c.nat === g.human && armyOf(c) === g.human && fights(c) && c.town === undefined && c.leave === undefined && !c.school && !c.retrain
    && r.nb.includes(c.reg) && !blocked(g, c, r) && !(g.intel.patrols ?? []).some((p) => p.corps === c.id);
}

/** The corps that would send it: the largest of those that can, so that the men are missed least. */
export function patrolFrom(g: Game, reg: number): Corps | null {
  const r = g.regions[reg];
  if (!r) return null;
  return r.nb.flatMap((j) => g.regions[j].units.filter((c) => canPatrol(g, c, r))).sort((a, b) => men(b) - men(a) || a.id - b.id)[0] ?? null;
}

/** Why no patrol can go into this province now, or null. */
export function whyNoPatrol(g: Game, reg: number): string | null {
  if (!patrolsOn(g)) return 'Night patrols are switched off in Options.';
  const r = g.regions[reg], me = g.human;
  if (!r || !me) return 'Pick a province of the enemy\'s beside your front first.';
  if (patrolsOut(g).some((p) => p.reg === reg)) return `A patrol of yours is ${inOrAt(r)} already. It comes back as next month opens.`;
  if (!foesAt(g, reg).length) return `No enemy army is seen ${inOrAt(r)}.`;
  if (patrolFrom(g, reg)) return null;
  return r.nb.some((j) => g.regions[j].units.some((c) => !c.dead && c.nat === me && fights(c)))
    ? `No corps of yours beside ${placeName(r.name)} can send one: each has a patrol out, is in a town or cannot get across.`
    : `No fighting corps of yours stands beside ${placeName(r.name)}.`;
}

/** Sends a patrol into the province from the player's front. Null if none can go. */
export function sendPatrol(g: Game, reg: number): Patrol | null {
  if (whyNoPatrol(g, reg) !== null) return null;
  const c = patrolFrom(g, reg)!, p: Patrol = { corps: c.id, reg, sent: g.turn };
  (g.intel.patrols ??= []).push(p);
  (g.intel.wary ??= {})[reg] = g.turn + PT.months;
  return p;
}

/** What a patrol into this province would cost and risk, for its button. */
export function patrolTip(g: Game, reg: number): string {
  const why = whyNoPatrol(g, reg);
  if (why) return why;
  const c = patrolFrom(g, reg)!, r = g.regions[reg];
  return `${c.name} sends men across by night. They come back next month and tell what really stands ${inOrAt(r)}: a false report is found out. It costs about ${num(PT.home)} men and none of the corps' moves. One chance in ${Math.round(1 / patrolRisk(r))} they are caught: about ${num(PT.lost)} men lost and no report. The enemy there is on his guard: your attacks on him are ${Math.round(PT.wary * 100)}% weaker this month and next.`;
}
/** Takes so many men off a corps: never more than a twentieth of it, so that a husk of a corps is not ended by its patrol. */
const pay = (c: Corps, n: number): void => { if (men(c) > 0) c.str *= 1 - Math.min(0.05, n / men(c)); };

/** What an enemy on his guard after a patrol takes off the player's attack on this province: exactly 1 with none. */
export function waryMul(g: Game, nat: string, target: Region): number {
  return nat === g.human && (g.intel?.wary?.[target.id] ?? 0) >= g.turn && patrolsOn(g) ? 1 - PT.wary : 1;
}
export const WARY_LINE = (): TicketLine => ({ label: 'On his guard', value: 'Your night patrol has put the enemy here on the watch', effect: `Attack down ${Math.round(PT.wary * 100)}%` });

/** The patrols that went out last month come back, or do not. */
function patrolsMonth(g: Game): void {
  const wary = g.intel.wary;
  if (wary) { for (const k of Object.keys(wary)) if (wary[+k] < g.turn) delete wary[+k]; if (!Object.keys(wary).length) delete g.intel.wary; }
  const out = g.intel.patrols, me = g.human!;
  if (!out) return;
  for (const p of out.filter((x) => x.sent < g.turn)) {
    const c = g.corps.find((x) => x.id === p.corps), r = g.regions[p.reg];
    const say = (text: string, good: boolean): void => { note(g, { name: '', nat: me }, p.reg, 'patrol', text, good); headline(g, 'info', text, me, p.reg); };
    if (!c || c.dead) say(`Nothing is heard of the patrol sent ${into(r)}: the corps it came from is gone.`, false);
    else if (r.ctrl === me || allied(g, r.ctrl, me)) say(`The patrol sent ${into(r)} has met our own troops there.`, true);
    else if (draw(g, p.sent, p.corps, p.reg, 'caught') < patrolRisk(r)) {
      pay(c, PT.lost);
      say(`The patrol ${c.name} sent ${into(r)} was caught: about ${num(PT.lost)} men are lost, and there is no report.`, false);
    } else {
      pay(c, PT.home);
      const t = tell(g, p.reg, 'patrol', `The patrol back from ${placeName(r.name)} says`, c.name), shut = outside(g, r.ctrl, p.reg);
      // (A false report found out has its own line of news, foundOut: the patrol's does not say it again.)
      say(t.real.length ? `The patrol ${c.name} sent ${into(r)} is back: ${t.fakes.length ? 'the false report is struck off, and your map shows what really stands there' : `${force(t.real)} ${stand(t.real)} there`}.` : `The patrol ${c.name} sent ${into(r)} is back: ${shut ? `no army stands there${shut}` : 'the army there has gone'}.`, true);
    }
  }
  const left = out.filter((x) => x.sent >= g.turn);
  if (left.length) g.intel.patrols = left; else delete g.intel.patrols;
}
const into = (r: Region): string => `into ${placeName(r.name)}`;

// ---- Neutral newspapers --------------------------------------------------------------------------------------

/** The papers work: their switch, and the intelligence report they are read in. */
export const papersLive = (g: Game): boolean => papersOn(g) && liesOn(g);

/** What a paper costs a month, as the interface shows money. */
export const paperCost = (): number => Math.round(PA.cost * BUDGET.scale);

/** The papers a player of this country can read: none of his own country's. */
export const papersFor = (g: Game): Paper[] => (papersLive(g) ? PA.list.filter((p) => p.nat !== g.human && !!g.nations[p.nat] && !!g.byName[p.place]) : []);

/** The player has this paper read each month. */
export const readsPaper = (g: Game, id: string): boolean => papersLive(g) && g.flags[`papers:${id}`] === 1;

/** Why this paper prints nothing worth reading now, or null: its country at war, on a side, or its city lost. */
export function whyNotNeutral(g: Game, p: Paper): string | null {
  const n = g.nations[p.nat], city = g.byName[p.place];
  if (!n?.alive || city.ctrl !== p.nat) return `${p.place} is in ${g.nations[city.ctrl]?.adj ?? 'foreign'} hands: its papers print only what the occupier allows.`;
  if (n.atWar.length) return `${theName(n, true)} is at war: its papers print only what its own censor allows.`;
  if (bloc(n) !== null || allied(g, p.nat, g.human!)) return `${theName(n, true)} has taken a side: its papers print only what suits it.`;
  return null;
}

/** Why the player cannot have this paper read now, or null. */
export function whyNoPaper(g: Game, id: string): string | null {
  if (!papersOn(g)) return 'Neutral newspapers are switched off in Options.';
  const p = papersFor(g).find((x) => x.id === id), me = g.human;
  if (!p || !me) return 'That paper cannot be read here.';
  const why = whyNotNeutral(g, p);
  if (why) return why;
  if (!g.nations[me].atWar.length) return 'You are at war with nobody: the papers have no enemy of yours to write about.';
  if (g.flags[`papers:${id}:paid`] !== g.turn && g.nations[me].pp < PA.cost) return `The ${p.place} papers cost ${paperCost()} a month. The treasury does not have it.`;
  return null;
}

/** Has a paper read from now on, or no more. The first month's is paid and printed at once. */
export function readPaper(g: Game, id: string, on: boolean): boolean {
  if (!on) { delete g.flags[`papers:${id}`]; return true; }
  if (whyNoPaper(g, id) !== null) return false;
  g.flags[`papers:${id}`] = 1;
  issue(g, PA.list.find((p) => p.id === id)!);
  return true;
}

/** The stories the player believes may be so: printed lately, not checked, the army still his enemy's. */
export function pressOf(g: Game, viewer: string | null = g.human): PressStory[] {
  if (!papersLive(g) || !viewer || viewer !== g.human) return [];
  return (g.intel.press ?? []).filter((x) => !x.out && !stale(g, x));
}
const stale = (g: Game, x: PressStory): boolean => x.turn + PA.keep <= g.turn || !atWar(g, g.human!, x.nat) || g.regions[x.reg].ctrl === g.human || allied(g, g.regions[x.reg].ctrl, g.human!);

/** A month's issue of a paper: paid for once a month, however often it is taken up and dropped. */
function issue(g: Game, p: Paper): void {
  const me = g.human!, paid = `papers:${p.id}:paid`;
  if (g.flags[paid] === g.turn) return;
  g.nations[me].pp -= PA.cost;
  g.flags[paid] = g.turn;
  const all = (g.intel.press ??= []), sight = sightOf(g, me), city = g.byName[p.place].id;
  // (With the fog lifted everything is in view, and there is nothing a paper could tell him.)
  const foes = g.nations[me].atWar.filter((n) => g.nations[n]?.alive).sort();
  const near = (reg: number): number => Math.exp(-km(g, city, reg) / PA.near);
  // real: his enemies' armies out of his sight; seen: those in it, whose size propaganda borrows only where there are none
  // of the first; empty: ground of theirs out of his sight with no army on it.
  interface Place { reg: number; nat: string; corps: number; divs: number; w: number }
  const real: Place[] = [], seen: Place[] = [], empty: Place[] = [];
  for (const r of g.regions) {
    const hidden = sight[r.id] === SIGHT.none;
    for (const nat of foes) {
      const xs = troopsOf(g, nat, r.id), divs = divsOf(xs);
      if (xs.length >= PA.least) (hidden ? real : seen).push({ reg: r.id, nat, corps: xs.length, divs, w: near(r.id) * divs });
      else if (hidden && r.ctrl === nat) empty.push({ reg: r.id, nat, corps: 0, divs: 0, w: near(r.id) });
    }
  }
  const pick = <T extends { w: number }>(xs: T[], ...key: (string | number)[]): T | null => {
    let roll = draw(g, g.turn, p.id, ...key) * xs.reduce((s, x) => s + x.w, 0);
    for (const x of xs) { roll -= x.w; if (roll < 0) return x; }
    return xs[xs.length - 1] ?? null;
  };
  const fresh: PressStory[] = [];
  for (let k = 0; k < PA.stories; k++) {
    // (One story to a place in an issue, and none of a place this paper wrote of last month and nobody has checked.)
    const open = <T extends { reg: number; nat: string }>(xs: T[]): T[] => xs.filter((x) => !all.some((y) => !y.out && y.paper === p.id && y.reg === x.reg && y.nat === x.nat && !stale(g, y)));
    const so = draw(g, g.turn, p.id, k, 'so') < PA.truth;
    const blur = 1 + PA.blur * (2 * draw(g, g.turn, p.id, k, 'blur') - 1);
    // A true story is of an army that stands there; propaganda borrows the size of one that stands somewhere else.
    const model = pick(so ? open(real) : real.length ? real : seen, k, 'army');
    if (!model) continue;
    const at = so ? model : pick(open(empty), k, 'place');
    if (!at) continue;
    const corps = Math.max(PA.least, Math.round(model.corps * blur));
    const divs = so ? Math.max(1, Math.round(model.divs * blur)) : Math.max(1, Math.round(corps * usualDivs(g, at.nat)));
    const x: PressStory = { id: g.intel.pressNext ?? 1, paper: p.id, nat: at.nat, reg: at.reg, corps, divs, turn: g.turn };
    g.intel.pressNext = x.id + 1;
    all.push(x);
    fresh.push(x);
  }
  if (fresh.length) headline(g, 'info', `The ${p.place} papers write of ${listAnd(fresh.map((x) => `${aAn(g.nations[x.nat].adj)} ${g.nations[x.nat].adj} army ${inOrAt(g.regions[x.reg])} (${pressWords(x)})`))}.`, me, fresh[0].reg);
  if (!all.length) delete g.intel.press;
}

/** What a story claims, in words: "about 4 corps, 13 divisions". */
export const pressWords = (x: Pick<PressStory, 'corps' | 'divs'>): string => `about ${x.corps} corps, ${x.divs} division${x.divs === 1 ? '' : 's'}`;
/** "The Stockholm papers". */
export const paperName = (id: string): string => `The ${PA.list.find((p) => p.id === id)?.place ?? 'neutral'} papers`;

/** Stamps every open story of these provinces by what stands there now: the province has come into view, or someone has told. */
export function checkPress(g: Game, regs: Iterable<number>, how: 'air' | 'agent' | 'prisoners' | 'patrol' | 'seen'): void {
  if (!papersLive(g) || !g.intel.press?.length) return;
  const at = new Set(regs);
  for (const x of g.intel.press) {
    if (x.out || !at.has(x.reg) || stale(g, x)) continue;
    const real = troopsOf(g, x.nat, x.reg), so = divsOf(real) >= PA.match * x.divs;
    const who = { air: 'An air photograph shows', agent: 'Your agent finds', prisoners: 'Prisoners speak of', patrol: 'A patrol found', seen: 'It is in sight now, with' }[how];
    x.out = { turn: countsIn(g), so, text: so ? `${who} ${force(real)} there: the story was near enough.` : `${who} ${force(real)} there: propaganda, or an army that has marched away.` };
  }
}

/** The month's papers: the stale stories go, what has come into view is stamped, and each paper he reads is paid and printed. */
function papersMonth(g: Game): void {
  const me = g.human!;
  if (g.intel.press) {
    pressInSight(g);
    const left = g.intel.press.filter((x) => (x.out ? x.out.turn >= g.turn - 1 : !stale(g, x)));
    if (left.length) g.intel.press = left; else delete g.intel.press;
  }
  for (const p of papersFor(g)) {
    if (!readsPaper(g, p.id)) continue;
    const why = whyNoPaper(g, p.id);
    if (why) {
      delete g.flags[`papers:${p.id}`];
      const text = `Your people stop reading the ${p.place} papers. ${why}`;
      note(g, { name: '', nat: me }, g.byName[p.place].id, 'papers', text, false);
      headline(g, 'info', text, me, g.byName[p.place].id);
    } else issue(g, p);
  }
}

/** Stories of ground that has come into the player's full view are stamped; at a glimpse, only one of an army that is not there at all. */
export function pressInSight(g: Game): void {
  if (!papersLive(g) || !g.intel.press?.some((x) => !x.out) || !fogOn(g, g.human)) return;
  const sight = sightOf(g, g.human);
  checkPress(g, g.intel.press.filter((x) => sight[x.reg] === SIGHT.full || (sight[x.reg] === SIGHT.glimpse && !troopsOf(g, x.nat, x.reg).length)).map((x) => x.reg), 'seen');
}

// ---- The month ----------------------------------------------------------------------------------------------

/** The month of all three, as the player's opens (intel.ts intelTick). Nothing with their switches off. */
export function checksMonth(g: Game, nat: string): void {
  if (nat !== g.human) return;
  const told = g.intel.told;
  if (told) { for (const k of Object.keys(told)) if (told[+k].turn < g.turn) delete told[+k]; if (!Object.keys(told).length) delete g.intel.told; }
  if (patrolsOn(g)) patrolsMonth(g);
  if (papersLive(g)) papersMonth(g);
}
