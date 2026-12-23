// Escape lines (release 2; pitched to Brian on 23 December 2026 as "an agent in occupied land hides your shot-down crews
// and gets them home with their experience, until the enemy's police find the safe houses", and his "keep going" of
// 03:45Z the same day). The numbers and their rules' words are in data/campaign/escapelines.json.
//
// Until now a bomber crew shot down over enemy ground was gone, with every mission it had flown. An agent in occupied
// ground can now run a line of safe houses, like a chain of friends each of whom knows only the next door to knock on.
// Of the player's crews and pilots lost on a raid that passes near it, some are found by its people first. Two months
// later they are home: a bomber crew goes back to its group with the missions it has flown and takes over the bomber of
// the greenest crew there, a fighter pilot is back in the reserve with what the group had taught him.
//
// The price is money each month, and the agent's safety: the more men in the houses, the more the police have to find.
// If the agent is caught, everyone still hidden is taken prisoner. And an agent the enemy has turned (double agents)
// sends nobody home: men who never arrive are a sign of whom that agent works for.
//
// The grand campaign only, land raids only, and only ever for the player. The hooks: air.ts fly (the raid), stories.ts
// bombersFlew (which bombers fell), intel.ts (caughtChance, the month, an agent caught), the 3D bridge.

import data from '../../data/campaign/escapelines.json';
import { Rng, hashString } from '../core/rng';
import type { Agent, AirFleet, BomberRow, Game, HiddenMen } from './types';
import { turnToDate } from '../core/ticket';
import { allied, atWar, headline, placeName } from './game';
import { inOrAt } from './towns';
import { airPool, km, poolIn } from './air';
import { BUDGET } from './economy';
import { BOMBERS, bomberName, countWord, crewExperience, crewsHome, flownWord, keptByName, muster, theUnit } from './bombers';
import { INTEL, abroad, agentsOf, atWork, intelRules, note, skillOf } from './intel';
import { occupied } from './spyops';

export const ESCAPE = data as unknown as {
  cost: number; take: number; rank: number; near: number; most: number; months: number;
  risk: number; each: number; crowd: number; lift: number; liftMost: number;
};

// ---- The switch -------------------------------------------------------------------------------------------

/** 'Escape lines', as set (any month of a grand campaign). */
export const escapeOn = (g: Game): boolean => g.flags.escape === 1 && intelRules(g);

/** The Options switch. Off, the lines close; the men already hidden still come home. */
export function setEscapeRule(g: Game, on: boolean): boolean {
  if (!intelRules(g)) return false;
  if (on) g.flags.escape = 1;
  else { delete g.flags.escape; for (const a of g.intel.agents) delete a.line; }
  return escapeOn(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`escapelines:${g.seed}:${key.join(':')}`)).next();
const listAnd = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const money = (n: number): string => Math.round(n * BUDGET.scale).toLocaleString('en-US');
/** What a line costs a month, as the interface shows money. */
export const lineCost = (): string => money(ESCAPE.cost);

// ---- The lines --------------------------------------------------------------------------------------------

/** True where this agent runs an escape line now: it was opened in the province the agent stands and works in, and that is still occupied ground. */
export const lineOpen = (g: Game, a: Agent): boolean => a.line !== undefined && a.line === a.reg && escapeOn(g) && atWork(g, a) && abroad(g, a) && occupied(g, a.nat, g.regions[a.reg]);

/** The player's escape lines. */
export const linesOf = (g: Game, nat: string | null = g.human): Agent[] => (nat && nat === g.human && escapeOn(g) ? agentsOf(g, nat).filter((a) => lineOpen(g, a)) : []);

/** The men a line hides now, or all of them. */
export const hiddenBy = (g: Game, agent?: number): HiddenMen[] => (g.intel?.escape?.hidden ?? []).filter((h) => agent === undefined || h.agent === agent);

/** Why this agent cannot open an escape line now, or null. */
export function whyNotLine(g: Game, nat: string, id: number): string | null {
  if (!escapeOn(g)) return 'Escape lines are switched off in Options.';
  const a = agentsOf(g, nat).find((x) => x.id === id);
  if (!a) return 'There is no such agent.';
  if (!atWork(g, a)) return `${a.name} is not yet at work.`;
  if (!abroad(g, a) || !occupied(g, nat, g.regions[a.reg])) return 'An escape line needs people who will hide your airmen: occupied ground, a province an enemy holds whose people are not its own. Send the agent to one your bombers fly over.';
  if (lineOpen(g, a)) return `${a.name} runs an escape line already.`;
  if ((g.nations[nat]?.pp ?? 0) < ESCAPE.cost) return `An escape line costs ${lineCost()} a month. The treasury does not have it.`;
  return null;
}

/** Opens an escape line where the agent stands. The first month is paid at once. */
export function openLine(g: Game, nat: string, id: number): boolean {
  if (whyNotLine(g, nat, id) !== null) return false;
  const a = agentsOf(g, nat).find((x) => x.id === id)!, r = g.regions[a.reg];
  g.nations[nat].pp -= ESCAPE.cost;
  a.line = a.reg;
  note(g, a, r.id, 'line', `Agent ${a.name} has opened an escape line ${inOrAt(r)}: ${g.nations[r.owner]?.adj ?? 'local'} families hide your airmen shot down near there and pass them on toward home.`, true);
  return true;
}

/** Closes the agent's line. The men already on their way still come home. */
export function closeLine(g: Game, nat: string, id: number): boolean {
  const a = agentsOf(g, nat).find((x) => x.id === id);
  if (!a || a.line === undefined) return false;
  delete a.line;
  return true;
}

/** What an open line adds to the agent's chance of being caught this month. */
export function lineRisk(g: Game, a: Agent): number {
  if (!lineOpen(g, a)) return 0;
  return (ESCAPE.risk + ESCAPE.each * Math.min(ESCAPE.crowd, hiddenBy(g, a.id).length)) * (1 - INTEL.skill.caught * (skillOf(a) - 1));
}

/** The chance that this agent's people find a crew or a pilot shot down near the line before the enemy does. */
export const lineTake = (a: Agent): number => ESCAPE.take + ESCAPE.rank * (skillOf(a) - 1);

/** True where a raid from this airfield to this target passes near a province. */
export const passesNear = (g: Game, base: number, target: number, by: number): boolean => km(g, base, by) + km(g, by, target) - km(g, base, target) <= ESCAPE.near;

// ---- The raid ---------------------------------------------------------------------------------------------

/** The line that would hide men of this group lost on a raid to this province: the best of those near its way with a bed free, or null. */
function lineFor(g: Game, f: AirFleet, target: number): Agent | null {
  return linesOf(g, f.nat).filter((a) => hiddenBy(g, a.id).length < ESCAPE.most && passesNear(g, f.base, target, a.reg)).sort((x, y) => lineTake(y) - lineTake(x) || x.id - y.id)[0] ?? null;
}

/**
 * As one of the player's raids over land sets out, while he runs a line: his bomber groups' rosters are made up, so that
 * the bombers that fall on it are known by name and none that was lost earlier is taken for one of them.
 */
export function linesReady(g: Game, nat: string, fleets: AirFleet[]): boolean {
  if (nat !== g.human || !linesOf(g).length) return false;
  for (const f of fleets) if (f.nat === nat && keptByName(f)) muster(g, f);
  return true;
}

function hide(g: Game, a: Agent, men: Omit<HiddenMen, 'id' | 'agent' | 'by' | 'reg' | 'from' | 'due'>): void {
  const E = (g.intel.escape ??= { hidden: [], next: 1, home: [0, 0], taken: [0, 0] });
  E.hidden.push({ id: E.next++, agent: a.id, by: a.name, reg: a.reg, from: g.turn, due: g.turn + ESCAPE.months, ...men });
}

/** The bombers of one of the player's groups that did not come back from a raid over land: some of their crews are hidden. */
export function crewsDown(g: Game, f: AirFleet, struck: BomberRow[], target: number): void {
  if (f.nat !== g.human || !struck.length || !linesOf(g).length) return;
  const raid = g.flags.airBattles ?? 0;
  struck.forEach((b, i) => {
    const a = lineFor(g, f, target);
    if (a && draw(g, g.turn, raid, f.id, 'crew', i) < lineTake(a)) hide(g, a, { kind: 'crew', fleet: f.id, unit: f.name, name: bomberName(g, f, b), row: [b[0], b[1], b[2], b[3], b[4], b[5]], over: target });
  });
}

/**
 * The fighter pilots of the player's who came down on a raid over land and did not find their own way back ('n' of
 * them, shared out over the raid's fighter groups by what each lost). Then the raid's news of its line, if it hid anyone.
 */
export function pilotsDown(g: Game, groups: { f: AirFleet; lost: number }[], n: number, target: number): void {
  groups = groups.filter((x) => x.f.nat === g.human);
  const raid = g.flags.airBattles ?? 0, all = groups.reduce((s, x) => s + x.lost, 0);
  if (n > 0 && all > 0) for (let i = 0; i < n; i++) {
    let roll = draw(g, g.turn, raid, 'whose', i) * all, f = groups[0].f;
    for (const x of groups) { roll -= x.lost; if (roll < 0) { f = x.f; break; } }
    if (f.ship !== undefined) continue;
    const a = lineFor(g, f, target);
    if (a && draw(g, g.turn, raid, f.id, 'pilot', i) < lineTake(a)) hide(g, a, { kind: 'pilot', fleet: f.id, unit: f.name, name: '', over: target });
  }
  const fresh = hiddenBy(g).filter((h) => h.from === g.turn && !h.told);
  if (!fresh.length) return;
  for (const by of [...new Set(fresh.map((h) => h.agent))]) {
    const xs = fresh.filter((h) => h.agent === by), r = g.regions[xs[0].reg];
    for (const h of xs) h.told = true;
    headline(g, 'info', `Agent ${xs[0].by}'s escape line hides ${menWords(xs)} shot down on the raid ${toPlace(g, target)}. With luck they are home in ${turnToDate(xs[0].due).label}.`, g.human!, r.id);
  }
}
const toPlace = (g: Game, reg: number): string => `on ${placeName(g.regions[reg].name)}`;

/** "the crew of Prize Pumpkin, 2 more crews and one fighter pilot". */
export function menWords(xs: HiddenMen[]): string {
  const crews = xs.filter((h) => h.kind === 'crew'), pilots = xs.length - crews.length;
  const named = crews.filter((h) => h.name).sort((a, b) => (b.row?.[5] ?? 0) - (a.row?.[5] ?? 0) || a.id - b.id).slice(0, 2);
  const more = crews.length - named.length;
  return listAnd([
    ...named.map((h) => `the crew of ${h.name}`),
    ...(more ? [`${countWord(more)} ${named.length ? 'more ' : 'bomber '}crew${more === 1 ? '' : 's'}`] : []),
    ...(pilots ? [`${countWord(pilots)} fighter pilot${pilots === 1 ? '' : 's'}`] : []),
  ]);
}

// ---- Home, or taken --------------------------------------------------------------------------------------

/** The agent who ran a line has been caught: the line is broken and everyone it still hides is taken. A sentence for the news, or ''. */
export function lineBroken(g: Game, a: Agent): string {
  delete a.line;
  const E = g.intel.escape, lost = E ? E.hidden.filter((h) => h.agent === a.id) : [];
  if (!E || !lost.length) return '';
  E.hidden = E.hidden.filter((h) => h.agent !== a.id);
  for (const h of lost) E.taken[h.kind === 'crew' ? 0 : 1]++;
  return ` The police have the safe houses too: ${menWords(lost)}, hidden there, ${lost.length === 1 && lost[0].kind === 'pilot' ? 'is' : 'are'} taken prisoner.`;
}

/** A crew or a pilot is home again: back with the group, or where it is gone to the schools or the reserve. */
function comeHome(g: Game, h: HiddenMen, lifted: Map<number, number>): string {
  const me = g.human!, f = g.airFleets.find((x) => x.id === h.fleet && x.nat === me);
  g.intel.escape!.home[h.kind === 'crew' ? 0 : 1]++;
  if (h.kind === 'pilot') {
    poolIn(g, me, 1, f);
    airPool(g, me).lostPilots = Math.max(0, airPool(g, me).lostPilots - 1);
    return `one fighter pilot of ${theUnit(h.unit)}`;
  }
  const row = h.row!, who = h.name ? `the crew of ${h.name}` : `a crew of ${theUnit(h.unit)}`, flown = `${row[5]} ${flownWord(me)}${row[5] === 1 ? '' : 's'}`;
  if (f && f.bmr > 0) {
    muster(g, f);
    // They take over the bomber of the greenest crew the group has, if they know more than it does.
    const green = f.bombers?.on.reduce<BomberRow | null>((a, b) => (!a || crewExperience(b) < crewExperience(a) ? b : a), null);
    if (green && crewExperience(green) < crewExperience(row)) { green[4] = row[4]; green[5] = row[5]; }
    const had = lifted.get(f.id) ?? 0, lift = Math.max(0, Math.min(ESCAPE.liftMost - had, ESCAPE.lift, 1 - f.ready));
    f.ready += lift; lifted.set(f.id, had + lift);
    return row[5] ? `${who} (${flown} flown)` : who;
  }
  const C = crewsHome(g, me);
  if (row[5] > 0 && C.school < BOMBERS.school.crews * BOMBERS.school.most) { C.school++; return `${who}, now teaching at the schools`; }
  return who;
}

/** The month opens for the player: the lines are paid for or close, and the men whose time has come are home, or never arrive. */
export function linesMonth(g: Game, nat: string): void {
  const E = g.intel.escape;
  if (escapeOn(g)) for (const a of [...agentsOf(g, nat)].sort((x, y) => x.id - y.id)) {
    if (a.line === undefined) continue;
    if (!lineOpen(g, a)) { delete a.line; continue; }
    if (g.nations[nat].pp < ESCAPE.cost) {
      delete a.line;
      const text = `Agent ${a.name}'s escape line ${inOrAt(g.regions[a.reg])} is closed: the treasury cannot pay the ${lineCost()} a month for it.${hiddenBy(g, a.id).length ? ' The men already on their way still come home.' : ''}`;
      note(g, a, a.reg, 'line', text, false); headline(g, 'info', text, nat, a.reg);
      continue;
    }
    g.nations[nat].pp -= ESCAPE.cost;
  }
  if (!E?.hidden.length) return;
  // (Double agents: men in the hands of an agent the enemy has turned are lost from that month on, whatever becomes of the agent.)
  for (const a of agentsOf(g, nat)) if (a.turned !== undefined) for (const h of E.hidden) if (h.agent === a.id) h.sold = true;
  const lifted = new Map<number, number>();
  // Home when their time has come, or at once where the war has moved over them.
  const free = (h: HiddenMen): boolean => { const c = g.regions[h.reg].ctrl; return !c || c === nat || allied(g, c, nat) || !atWar(g, nat, c); };
  const out = E.hidden.filter((h) => h.due <= g.turn || free(h));
  if (!out.length) return;
  E.hidden = E.hidden.filter((h) => !out.includes(h));
  for (const by of [...new Set(out.map((h) => `${h.agent}:${h.sold ? 1 : 0}`))]) {
    const xs = out.filter((h) => `${h.agent}:${h.sold ? 1 : 0}` === by), r = g.regions[xs[0].reg];
    // (The enemy has had this line in its hand since it turned the agent. All the player learns is that nobody came.)
    if (xs[0].sold) {
      for (const h of xs) E.taken[h.kind === 'crew' ? 0 : 1]++;
      const text = free(xs[0])
        ? `Our side holds ${placeName(r.name)} now, but ${menWords(xs)}, hidden there by Agent ${xs[0].by}'s escape line, cannot be found.`
        : `Nothing more is heard of ${menWords(xs)}, sent home by Agent ${xs[0].by}'s escape line ${inOrAt(r)}. They should have been here by now.`;
      note(g, { name: xs[0].by, nat }, r.id, 'line', text, false); headline(g, 'event', text, nat, r.id);
      continue;
    }
    // (The ones with the most missions are named; the rest are counted.)
    const sorted = [...xs].sort((p, q) => (q.row?.[5] ?? -1) - (p.row?.[5] ?? -1) || p.id - q.id);
    const said = sorted.map((h) => ({ h, text: comeHome(g, h, lifted) }));
    const crews = said.filter((x) => x.h.kind === 'crew'), pilots = said.length - crews.length, shown = crews.slice(0, 2), more = crews.length - shown.length;
    const who = listAnd([...shown.map((x) => x.text), ...(more ? [`${countWord(more)} more crew${more === 1 ? '' : 's'}`] : []), ...(pilots ? [pilots === 1 && !crews.length ? said[0].text : `${countWord(pilots)} fighter pilot${pilots === 1 ? '' : 's'}`] : [])]);
    const alone = said.length === 1 && xs[0].kind === 'pilot';
    const how = free(xs[0]) ? `our side holds ${placeName(r.name)} now, and the men hidden there` : `Agent ${xs[0].by}'s escape line has brought them out of ${placeName(r.name)}`;
    const text = free(xs[0])
      ? `${upFirst(how)} are free: ${who} ${alone ? 'is' : 'are'} back.`
      : `Home again: ${who}. ${how}${crews.length ? `, and ${crews.length === 1 ? 'the crew flies' : 'the crews fly'} again with what ${crews.length === 1 ? 'it has' : 'they have'} learned` : ''}.`;
    note(g, { name: xs[0].by, nat }, r.id, 'line', text, true);
    headline(g, 'event', text, nat, r.id);
  }
}

// ---- What the interface shows ----------------------------------------------------------------------------

/** What a line does, for its button. */
export const lineText = (a?: Agent): string =>
  `Families there hide your airmen shot down near the way of your raids, about one crew or pilot in ${Math.round(1 / (a ? lineTake(a) : ESCAPE.take))}, and have them home in ${ESCAPE.months} months with all they have learned. It costs ${lineCost()} a month, and the police look for it: ${Math.round(ESCAPE.risk * 100)}% more chance each month that the agent is caught, and more for every crew hidden. If the agent is caught, so are they.`;

/** One line of the men a line hides: a crew, or the pilots of one group (`pilots` names it) due home in one month. */
export interface HiddenView { text: string; due: string; men: number; pilots?: string }
export interface LineView { agent: number; name: string; reg: number; place: string; open: boolean; risk: number; hidden: HiddenView[] }
export interface EscapeView { cost: string; text: string; home: [number, number]; taken: [number, number]; lines: LineView[] }

/** The escape lines for the secret service's page: the open ones, and those closed that still have men on their way. */
export function escapeView(g: Game): EscapeView | null {
  if (!g.human || !escapeOn(g)) return null;
  const E = g.intel.escape, open = linesOf(g), rows: LineView[] = [];
  const men = (id: number): HiddenView[] => {
    const xs = hiddenBy(g, id).sort((a, b) => a.due - b.due || (b.row?.[5] ?? 0) - (a.row?.[5] ?? 0) || a.id - b.id), out: HiddenView[] = [];
    for (const h of xs) {
      const due = turnToDate(h.due).label, unit = theUnit(h.unit);
      // (Pilots have no crew's name to know them by: those of one group due home in one month share a line.)
      const same = h.kind === 'pilot' ? out.find((x) => x.pilots === unit && x.due === due) : undefined;
      if (same) { same.men++; same.text = `${countWord(same.men, true)} fighter pilots of ${unit}`; continue; }
      out.push(h.kind === 'pilot'
        ? { text: `A fighter pilot of ${unit}`, due, men: 1, pilots: unit }
        : { text: `${h.name ? `The crew of ${h.name}` : 'A crew'}, ${unit}${h.row![5] ? `, ${h.row![5]} ${flownWord(g.human!)}${h.row![5] === 1 ? '' : 's'} flown` : ''}`, due, men: 1 });
    }
    return out;
  };
  for (const a of open) rows.push({ agent: a.id, name: a.name, reg: a.reg, place: g.regions[a.reg].name, open: true, risk: lineRisk(g, a), hidden: men(a.id) });
  for (const h of hiddenBy(g)) if (!rows.some((x) => x.agent === h.agent)) rows.push({ agent: h.agent, name: h.by, reg: h.reg, place: g.regions[h.reg].name, open: false, risk: 0, hidden: men(h.agent) });
  return { cost: lineCost(), text: lineText(), home: E?.home ?? [0, 0], taken: E?.taken ?? [0, 0], lines: rows };
}
