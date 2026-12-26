// His cabinet asks before a dated annexation (release 2).
//
// The campaign playtest of 24 December 2026, second look, find 6: "The game takes his moves on a date." Estonia, Latvia,
// Lithuania, Bessarabia and Bukovina became a Soviet player's in May or June 1940 by two events of diplomacy.json,
// unasked, and his own diary told it as foreign news.
//
// 1. An event of diplomacy.json that gives the PLAYER land without an order of his, by 'annex' or by 'cede' to his
//    country, does not fire. In the month it would have fired his war cabinet asks him instead. The events are known by
//    that shape, never by name, and one that would give him nothing (all of it at war, or in an alliance) asks nothing.
// 2. Yes: the event happens there and then, exactly as the data has it (diplomacy.ts `answerAnnex`), told as his own act.
//    No: it never happens in this war. Unanswered, the question stands for as long as the event itself could fire, and
//    lapses as a no the month it could not (diplomacy.ts `monthlyDiplomacy`). No date is added: in the grand campaign an
//    event's last month is not read, and so it is not read here.
// 3. A computer country's events, and every event that does anything else, are untouched. The answers are flags of the
//    war: 'annexask:on' the switch, 'annexask:<event>' the month it was asked, 'annexask:yes:<event>' and
//    'annexask:no:<event>' the month it was answered.
//
// Behind its own switch (the act 'annexasksrule'). Off, the events fire as they always did; a no already given stands.

import { DIPLOMACY, courtable, holds, type DiploEvent } from './diplomacy';
import { bloc, theName } from './game';
import { ownPath, playersOwn } from './league';
import { inOrAt } from './towns';
import type { Game, Region } from './types';

/** True where the player is asked: the grand campaign, with the switch on. */
export const annexAsksOn = (g: Game): boolean => g.flags.open === 1 && g.flags['annexask:on'] === 1;

/**
 * Turns the switch on or off at any time. It is refused outside the grand campaign and in a war nobody plays, whose
 * save is so the same with the switch on or off. Off forgets a question still open, and its event fires as it did.
 */
export function setAnnexAsks(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['annexask:on'] = 1;
  else for (const k of Object.keys(g.flags)) if (k.startsWith('annexask:') && !k.startsWith('annexask:yes:') && !k.startsWith('annexask:no:')) delete g.flags[k];
  return true;
}

/** The country an event gives land to, or null for an event that gives none. */
const gives = (e: DiploEvent): string | null => e.annex?.by ?? e.cede?.to ?? null;

/** The dated events that would give the player's country land without an order of his. */
export const annexEvents = (g: Game): DiploEvent[] =>
  g.human ? DIPLOMACY.events.filter((e) => gives(e) === g.human && (!e.mode || (e.mode === 'open') === (g.flags.open === 1))) : [];

export const listed = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

/** One country the question is about: what would pass to him, and whether the whole country goes. */
export interface AnnexFrom { nat: string; name: string; whole: boolean; ground: string[] }

/** What an event would take for him today, country by country: the same tests as the event's own (diplomacy.ts fire). Empty: nothing. */
export function annexGains(g: Game, e: DiploEvent): AnnexFrom[] {
  const out: AnnexFrom[] = [];
  const names = (rs: Region[]): string[] => rs.map((r) => r.name);
  for (const id of e.annex?.nations ?? []) {
    const n = g.nations[id];
    if (!n?.alive || n.atWar.length || bloc(n) || playersOwn(g, id)) continue;
    out.push({ nat: id, name: theName(n), whole: true, ground: names(g.regions.filter((r) => r.owner === id)) });
  }
  const c = e.cede;
  if (c && g.nations[c.from] && !playersOwn(g, c.from)) {
    const ground = names(c.regions.map((nm) => g.byName[nm]).filter((r) => !!r && r.owner === c.from && (r.ctrl === c.from || r.ctrl === c.to)));
    if (ground.length) out.push({ nat: c.from, name: theName(g.nations[c.from]), whole: false, ground });
  }
  return out;
}

/** What he would gain in a few words: the countries that go whole, else the provinces. */
export const annexWhat = (from: AnnexFrom[]): string => listed(from.flatMap((x) => (x.whole ? [x.name] : x.ground)));

/** One open question of his cabinet, as the screens put it. */
export interface AnnexQuestion {
  id: string;
  /** The month it was first asked. */
  asked: number;
  from: AnnexFrom[];
  /** "Estonia, Latvia and Lithuania", "Bessarabia and Bukovina". */
  what: string;
  /** The corps that would form: "8th Army at Latvia and 11th Army at Lithuania, 3 divisions each"; '' for none. */
  corps: string;
  /** What it costs him, a sentence each, as the event and those that wait on it have it. */
  costs: string[];
}

/** What the event sets against him: a country's opinion moved at once, and one that a later event of the data moves because of this. */
function costsOf(g: Game, e: DiploEvent): string[] {
  const out: string[] = [];
  const side = (d: number): string => (d > 0 ? 'the Axis' : 'the Allies');
  const moves = (x: DiploEvent): [string, number][] => Object.entries(x.opinion ?? {})
    .filter(([id, d]) => d !== 0 && id !== g.human && !!g.nations[id] && courtable(g.nations[id]) && !ownPath(g, id));
  for (const [id, d] of moves(e)) out.push(`${theName(g.nations[id], true)} leans ${Math.abs(d)} points toward ${side(d)} at once.`);
  for (const x of DIPLOMACY.events) {
    if (!x.if?.includes(`flag:event:${e.id}`) || g.flags[`event:${x.id}`]) continue;
    for (const [id, d] of moves(x)) out.push(`${theName(g.nations[id], true)} may lean further toward ${side(d)} in the months after, because of it.`);
  }
  return out;
}

/** The corps the event would form for him, on the ground it gives him or on his own. */
function corpsOf(g: Game, e: DiploEvent, from: AnnexFrom[]): string {
  const mine = new Set(from.flatMap((x) => x.ground));
  const rows = (e.spawn ?? []).filter(([nat, , , , at]) => nat === g.human && (mine.has(at) || g.byName[at]?.ctrl === g.human));
  if (!rows.length) return '';
  const divs = rows.map((r) => r[3]), same = divs.every((d) => d === divs[0]);
  const each = (d: number): string => `${d} division${d === 1 ? '' : 's'}`;
  return `${listed(rows.map(([, name, , d, at]) => `${name} ${g.byName[at] ? inOrAt(g.byName[at]) : `at ${at}`}${same ? '' : ` (${each(d)})`}`))}${same ? `, ${each(divs[0])}${rows.length > 1 ? ' each' : ''}` : ''}`;
}

/** True while an asked question waits for him: not answered, and its event could still happen today. */
const waits = (g: Game, e: DiploEvent): boolean =>
  g.flags[`annexask:${e.id}`] !== undefined && !g.flags[`event:${e.id}`] && !g.flags[`annexask:no:${e.id}`]
  && (e.if ?? []).every((c) => holds(g, c)) && annexGains(g, e).length > 0;

/** The questions open today, the longest open first. None with the switch off, nor in the last act, whose calendar is closed. */
export function annexQuestions(g: Game): AnnexQuestion[] {
  if (!annexAsksOn(g) || !g.human || !g.nations[g.human]?.alive || (g.flags.dom ?? 0) > 0) return [];
  return annexEvents(g).filter((e) => waits(g, e)).map((e) => {
    const from = annexGains(g, e);
    return { id: e.id, asked: g.flags[`annexask:${e.id}`], from, what: annexWhat(from), corps: corpsOf(g, e, from), costs: costsOf(g, e) };
  }).sort((a, b) => a.asked - b.asked);
}

/**
 * Asked by the event itself as it would fire (diplomacy.ts fire): true where it must not. A no holds for the whole war.
 * Else, with the switch on, an event that gives the player land becomes his cabinet's question, dated the first month
 * it is put, unless he has said yes. One that would give him nothing is left to the event, which then does nothing.
 */
export function annexHeld(g: Game, e: DiploEvent): boolean {
  if (gives(e) === null || gives(e) !== g.human) return false;
  if (g.flags[`annexask:no:${e.id}`]) return true;
  if (!annexAsksOn(g) || g.flags[`annexask:yes:${e.id}`] || !annexGains(g, e).length) return false;
  g.flags[`annexask:${e.id}`] ??= g.turn;
  return true;
}

/** The questions asked and not answered whose event can no longer happen: they lapse as the month opens. */
export const annexLapsed = (g: Game): DiploEvent[] =>
  (annexAsksOn(g) ? annexEvents(g).filter((e) => g.flags[`annexask:${e.id}`] !== undefined && !g.flags[`event:${e.id}`] && !g.flags[`annexask:no:${e.id}`] && !waits(g, e)) : []);

/** How the news of his own act begins: the war diary knows it by these words. */
export const ANNEX_NEWS = 'Our troops entered ';

/** The news of a yes, in his own voice, in place of the event's words about somebody else's month. */
export function annexNews(from: AnnexFrom[]): string {
  const ceded = from.filter((x) => !x.whole);
  return `${ANNEX_NEWS}${annexWhat(from)}.${ceded.length ? ` ${ceded.map((x) => `${x.name[0].toUpperCase()}${x.name.slice(1)}`).join(' and ')} gave up the ground without a fight.` : ''}`;
}

/** The news of a no, and of a question that lapsed. */
export const annexRefused = (from: AnnexFrom[]): string => `We let the hour pass: our troops do not enter ${annexWhat(from)}.`;
export const annexGone = (e: DiploEvent, g: Game): string => {
  const names = e.annex ? e.annex.nations.map((id) => (g.nations[id] ? theName(g.nations[id]) : id)) : e.cede?.regions ?? [];
  return `The hour has passed: the cabinet's question about ${listed(names)} was never answered, and it is not asked again.`;
};

/** What he took by a yes in this month, in the news's own words, for the war diary; '' where he took nothing so. */
export const annexTold = (g: Game, me: string, month: number): string =>
  annexEvents(g).some((e) => g.flags[`annexask:yes:${e.id}`] === month)
    ? g.headlines.filter((h) => h.turn === month && h.nat === me && h.kind === 'event' && h.text.startsWith(ANNEX_NEWS)).map((h) => h.text).join(' ') : '';

/** Why his cabinet cannot be answered on this today, or null. (`up`: it is his month, and not the eve of the war.) */
export const whyNotAnnex = (g: Game, id: string, up: boolean): string | null =>
  !up ? 'It is not your month.' : annexQuestions(g).some((q) => q.id === id) ? null : 'The question is closed.';
