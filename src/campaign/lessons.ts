// FIRST COMMAND: the first hour's ten lessons as rules (the design director's ruling 129; brief
// design-director/first-hour-brief.md; words cut by ruling 147). One list for both games, read from
// data/campaign/lessons.json: the order, the words, when each lesson comes due, and the test of each deed.
//
//   LESSONS, CLOSING, TIPS          the list as both games show it
//   lessonDue(g, book, l, m)        the lesson's moment has come (its turn in the order, and the situation)
//   currentLesson(g, book, m)       the one note on screen: the first lesson due, not done and not put away
//   lessonDeed(g, book, does, m)    a deed reported by name ('pick', 'march', 'attack', 'end', ...): the lesson it earns, stamped
//   lessonWords(g, l, names)        its heading, sentences and deed line, filled in from the campaign in hand
//   firstCommand(g)                 true in the campaign that FIRST COMMAND opened
//   MORE, currentMore, moreDeed     the four notes after the ten, the 3D game's: goals, a town, an agent, a report
//
// Which lessons are done (the notebook) is kept with the player, not with the save, so a second campaign does not
// teach them again unless he asks. Nothing here moves a piece or takes a control: a note waits until its deed is done.

import data from '../../data/campaign/lessons.json';
import { hostileUnits, placeName, trainReachFor } from './game';
import { besiegers } from './siege';
import { townName } from './towns';
import { armyRound } from './round';
import { isOpen } from './staff';
import { canOrder, humanUp, myAirGroups, onEve, raidCountFor, reach } from './turn';
import { latOf } from './wrap';
import { turnToDate } from '../core/ticket';
import type { Corps, Game, Region } from './types';

/** How an interface reports a deed: what the player did, by its name in the list. */
export type Deed = 'card' | 'pick' | 'march' | 'attack' | 'end' | 'line' | 'siege' | 'rail' | 'raid' | 'order' | MoreDeed;
/** The deeds of the four notes after the ten (MORE): GOALS opened, a building ordered in a town, an agent sent, a report checked. */
export type MoreDeed = 'goals' | 'town' | 'agent' | 'check';
/** When a lesson's moment comes, by its name in the list. */
export type Due = 'card' | 'army' | 'reach' | 'foe' | 'month' | 'siege' | 'train' | 'bombers' | MoreDue;
/** When the moment of one of the four after the ten comes: goals are set, a town can take a building, an agent is free to go, a report can be checked. */
export type MoreDue = 'goals' | 'town' | 'agent' | 'report';

export interface Lesson {
  id: string;
  /** Its place in the list, from 1. */
  n: number;
  head: string;
  text: string;
  /** The deed line under the sentences, in the words the deed is tested by. Lesson 1 has none: the card's own button is its deed. */
  deed: string;
  does: Deed;
  due: Due;
  /** The lesson that comes before it. With `months`, either one is enough; alone, it must be done. */
  after?: string;
  /** Months since the campaign was taken over before it is due. With `after`, either one is enough. */
  months?: number;
  /**
   * Its sentences once the page it sends the player to is open (lesson 10, the ARSENAL): the note moves on to the step
   * it asks for there, since a note never asks for what is already done (the UI director, build 1640).
   */
  there?: string;
  /**
   * Its sentences where the interface can say which place or day the note is about, in braces to be filled in: an attack
   * worth making and the army for it, a goal's last month (the 3D game; the newcomer's playtest of 26 December 2026).
   */
  named?: string;
  /** Its sentences where no winter lies over the player's capital (lesson 10 speaks of winter: `winterHere`). */
  warm?: string;
}
export interface Tip { id: string; text: string; when: string; named?: string }
export interface LessonGroup { from: number; label: string; plain: string }

type Raw = Omit<Lesson, 'n' | 'does' | 'due'> & { does: string; due: string };
export const LESSONS: Lesson[] = (data.lessons as Raw[]).map((l, i) => ({ ...l, n: i + 1, does: l.does as Deed, due: l.due as Due }));
/**
 * The four notes after the ten and their closing note, for what the 3D game gained since (goals, the towns' numbers and
 * buildings, agents, reports that may be false). They are numbered in a list of their own, and never counted among the
 * ten: FIRST COMMAND is still done when its ten are.
 */
export const MORE: Lesson[] = (data.more.notes as Raw[]).map((l, i) => ({ ...l, n: i + 1, does: l.does as Deed, due: l.due as Due }));
export const MORE_LABEL = data.more.label as string;
export const CLOSING = data.closing as { id: string; head: string; text: string };
export const TIPS = data.tips as Tip[];
export const LESSON_GROUPS = data.groups as LessonGroup[];
export const FIRST_COMMAND = data.campaign as { nat: string; from: number; level: string; depth: string };
export const LESSON_DOOR = data.door as { label: string; fresh: string; again: string };
export const LESSON_SETTING = data.setting as string;
/** Each game's own word for a control where it is not the list's: pairs of (the list's words, the game's). */
export const LESSON_NAMES = data.names as unknown as Record<string, [string, string][]>;
/** Lesson 9 alone may run to 36 words: it has three steps (ruling 147(b)). */
export const WORDS_MOST = 30, WORDS_MOST_RAID = 36;

/** What the player has learnt, kept with the player and not with the save. */
export interface Notebook {
  /** "Staff notes for a new commander", as the player last set it in the Guide (see 'set'). */
  on: boolean;
  /**
   * True once the player has set the setting himself. Until then the notes open by themselves only in the campaign
   * FIRST COMMAND began (b434, ruling 141's design): a setting switched on brings them into any other.
   */
  set: boolean;
  /** Lessons stamped DONE, and the closing note once it has been closed. */
  done: string[];
  /** Lessons put away with LATER: they wait in the Guide. */
  later: string[];
  /** Tips already shown once. */
  tips: string[];
  /** The month in which each note first came in the campaign last played (warOf), so that a save read in goes on where it stood. */
  came?: { war: string; at: Record<string, number> };
}
export const freshNotebook = (): Notebook => ({ on: true, set: false, done: [], later: [], tips: [] });
/** A notebook read back from storage, made whole: anything missing is as a new player's. */
export function readNotebook(raw: unknown): Notebook {
  const o = (raw && typeof raw === 'object' ? raw : {}) as Partial<Notebook>;
  // (Only names the list knows: a lesson taken out of a later list is forgotten, not counted.)
  const known = new Set([...LESSONS, ...MORE].map((l) => l.id).concat(CLOSING.id)), tips = new Set(TIPS.map((t) => t.id));
  const ids = (x: unknown, of: Set<string>): string[] => (Array.isArray(x) ? [...new Set(x.filter((s): s is string => typeof s === 'string' && of.has(s)))] : []);
  // (A notebook kept before b434 with the notes off was switched off by its player: the setting stays his.)
  const at = o.came && typeof o.came.war === 'string' && o.came.at && typeof o.came.at === 'object' ? Object.entries(o.came.at).filter(([id, t]) => known.has(id) && Number.isFinite(t)) : [];
  return {
    on: o.on !== false, set: o.set === true || o.on === false, done: ids(o.done, known), later: ids(o.later, known), tips: ids(o.tips, tips),
    ...(at.length ? { came: { war: o.came!.war, at: Object.fromEntries(at) } } : {}),
  };
}

/** What only an interface can see: whether a month card is open, and the corps the player has in hand. */
export interface Moment {
  card?: boolean;
  inHand?: number[];
  /** A deed of a month already handed over (its end, a siege standing then): the month it was, read after the turn. */
  ended?: number;
  /**
   * Whether an attack worth making stands before him, where the interface can tell (the 3D game's list of them). Without
   * one lesson 4 waits: with Poland beaten its note stood over the Saar, where the attack's card gave no chance at all.
   */
  worth?: () => boolean;
  /** Whether an army of the rear stands where a train could take it, for a note that can point at it with none in hand (lesson 8, the 3D game). */
  rides?: () => boolean;
}

export const lessonById = (id: string): Lesson | undefined => LESSONS.find((l) => l.id === id) ?? MORE.find((l) => l.id === id);
export const isDone = (book: Notebook, id: string): boolean => book.done.includes(id);
export const allDone = (book: Notebook): boolean => LESSONS.every((l) => isDone(book, l.id));
export const doneCount = (book: Notebook): number => LESSONS.filter((l) => isDone(book, l.id)).length;
/** Notes put away with LATER and not done since: the count on the Guide's button. */
export const waitingCount = (book: Notebook): number => book.later.filter((id) => !isDone(book, id)).length;

/** True in the campaign FIRST COMMAND opened (the flag main.ts has been waiting for, ruling 204's rider). */
export const firstCommand = (g: Game): boolean => g.flags.firstCommand === 1;

/** Whether the setting stands on in this campaign: as the player set it, or, until he has, in FIRST COMMAND's campaign alone (b434). */
export const notesWanted = (g: Game, book: Notebook): boolean => (book.set ? book.on : firstCommand(g));

/** The notes teach in a grand campaign with a player at the controls, while the setting is on (ruling 129(a), b434). */
export const lessonsOn = (g: Game, book: Notebook): boolean => notesWanted(g, book) && isOpen(g) && !!g.human;
/** The month the player took the campaign over, from which the lessons' months count. */
const seat = (g: Game): number => g.flags.seat ?? 1;
/** What tells this campaign from another in the notebook: its country and the month he took it over. */
const warOf = (g: Game): string => `${g.human ?? ''}:${seat(g)}`;
/** The months in which this campaign's notes first came, as the notebook has them; none of another campaign, nor of months this save has not reached. */
export const cameIn = (g: Game, book: Notebook): Record<string, number> =>
  (book.came?.war === warOf(g) ? Object.fromEntries(Object.entries(book.came.at).filter(([, t]) => t <= g.turn)) : {});
/** Writes them down. */
export function keepCame(g: Game, book: Notebook, at: Record<string, number>): void { book.came = { war: warOf(g), at: { ...at } }; }

const mine = (g: Game): Corps[] => (g.human ? g.corps.filter((c) => !c.dead && canOrder(g, c)) : []);
const held = (g: Game, m: Moment): Corps[] => {
  const ids = new Set(m.inHand ?? []);
  return ids.size ? mine(g).filter((c) => ids.has(c.id)) : [];
};
const foesBeside = (g: Game, r: Region, nat: string): boolean => r.nb.some((k) => hostileUnits(g, g.regions[k], nat).length > 0);

/** A province where the player's army stands round a town that still holds, with the town's name: lesson 7's moment. */
export function siegeOf(g: Game): { region: number; province: string; city: string } | null {
  const me = g.human;
  if (!me) return null;
  for (const r of g.regions) {
    if (r.ctrl === me || !besiegers(g, r).some((c) => c.nat === me)) continue;
    return { region: r.id, province: r.name, city: townName(r) };
  }
  return null;
}

/**
 * The army lesson 2 names: of the armies at the front with no orders, the one nearest the capital; at peace, the
 * nearest that does not stand in the capital itself (whose garrison should not be the first thing he moves); else
 * the first with a move at all.
 */
export function pickupPlace(g: Game): number {
  const round = armyRound(g);
  // (Of the armies at the front with no orders, the one nearest his capital, where the map opens: Germany's first is
  // beside Poland, not on the Saar.)
  const cap = g.human ? g.regions[g.nations[g.human]?.capital ?? -1] : undefined;
  const far = (reg: number): number => (cap ? Math.hypot(g.regions[reg].x - cap.x, g.regions[reg].y - cap.y) : 0);
  const front = round.filter((a) => a.front && a.untouched).sort((a, b) => far(a.reg) - far(b.reg));
  const home = round.filter((a) => a.untouched && a.reg !== cap?.id).sort((a, b) => far(a.reg) - far(b.reg));
  return (front[0] ?? home[0] ?? round[0])?.reg ?? -1;
}

/**
 * A place's name in running text: "the Saar", "the Danzig Corridor"; a town or a plain political division stays bare.
 * (The UI director's rule of 2026-11-17: the game's own list, data/campaign/places.json, as every other line has it.)
 */
export const placeThe = (name: string): string => placeName(name);
const capital = (s: string): string => s.charAt(0).toUpperCase() + s.slice(1);

/**
 * The army in hand, with no enemy beside it, and railway lit on the map that a train could take it to this month:
 * lesson 8's moment. The map's own test (trainReachFor), so the note never asks for blue ground that is not drawn.
 */
export function trainInHand(g: Game, m: Moment): boolean {
  const cs = held(g, m);
  const me = g.human;
  if (!me || !cs.length || cs.some((c) => foesBeside(g, g.regions[c.reg], me))) return false;
  return trainGround(g, cs).size > 0;
}

/** The ground the map lights for a train for these corps in hand: where a train takes all of them and no march does. */
export function trainGround(g: Game, cs: Corps[]): Set<number> {
  const goes = new Set<number>();
  for (const c of cs) for (const id of reach(g, c).keys()) if (id !== c.reg) goes.add(id);
  return trainReachFor(g, cs, goes);
}

/**
 * The months after which lesson 8 comes for an army of the rear that nobody has in hand (Moment.rides): October, its place
 * in the list. Until 26 December 2026 it waited for one in hand, and a player who sends the rear up by the staff's button
 * never picks one up.
 */
const RAIL_SHOWN = 1;

// (A raid's targets are worked out from the whole air war: asked once a month and kept.)
let bombCache: { g: Game; turn: number; flown: number; yes: boolean } | null = null;
/** True while the player has bombers with a target in reach: lesson 9's moment. */
export function bombersInRange(g: Game): boolean {
  if (!g.human) return false;
  if (bombCache && bombCache.g === g && bombCache.turn === g.turn && bombCache.flown === g.airReports.length) return bombCache.yes;
  const yes = myAirGroups(g).some((x) => x.bmr > 0) && raidCountFor(g, 'bomb') > 0;
  bombCache = { g, turn: g.turn, flown: g.airReports.length, yes };
  return yes;
}

let fieldCache: { g: Game; turn: number; flown: number; at: number } | null = null;
/** The airfield of his strongest bombers with a target in reach, for a note that names it; -1 where they are aboard or none has one. */
export function bomberField(g: Game): number {
  if (!g.human) return -1;
  if (fieldCache && fieldCache.g === g && fieldCache.turn === g.turn && fieldCache.flown === g.airReports.length) return fieldCache.at;
  const at = myAirGroups(g).filter((x) => x.bmr > 0 && x.base >= 0).sort((a, b) => b.bmr - a.bmr).find((x) => raidCountFor(g, 'bomb', x.id) > 0)?.base ?? -1;
  fieldCache = { g, turn: g.turn, flown: g.airReports.length, at };
  return at;
}

/** Whether the lesson's turn in the order has come: the lesson before it done, or the months gone by (as of this month). */
export function lessonReady(g: Game, book: Notebook, l: Lesson, turn = g.turn): boolean {
  const after = l.after ? isDone(book, l.after) : null;
  const months = l.months !== undefined ? turn - seat(g) >= l.months : null;
  if (after !== null && months !== null) return after || months;
  return (after ?? true) && (months ?? true);
}

/** Whether the situation the lesson teaches stands in front of the player now. */
export function lessonMoment(g: Game, l: Lesson, m: Moment): boolean {
  const me = g.human;
  if (!me || !g.nations[me]?.alive) return false;
  if (l.due === 'card') return !!m.card;
  if (!humanUp(g) || onEve(g)) return false;
  switch (l.due) {
    case 'army': return pickupPlace(g) >= 0;
    case 'reach': return held(g, m).some((c) => [...reach(g, c)].some(([id, x]) => id !== c.reg && !x.attack));
    case 'foe': return mine(g).some((c) => c.ap > 0 && c.kind !== 'art' && c.kind !== 'eng' && c.kind !== 'mg' && c.kind !== 'mor' && foesBeside(g, g.regions[c.reg], me)) && m.worth?.() !== false;
    case 'month': return true;
    case 'siege': return siegeOf(g) !== null;
    case 'train': return trainInHand(g, m) || (g.turn - seat(g) >= RAIL_SHOWN && !!m.rides?.());
    case 'bombers': return bombersInRange(g);
  }
  return false;
}

export const lessonDue = (g: Game, book: Notebook, l: Lesson, m: Moment): boolean => !isDone(book, l.id) && lessonReady(g, book, l) && lessonMoment(g, l, m);

/**
 * The one note on screen: the first lesson due, in the list's order, that is not done and not put away. Null when none is.
 * `stood`: the lessons that have had their months on the desk (STANDS_MOST); each makes way for any other that is due.
 */
export function currentLesson(g: Game, book: Notebook, m: Moment, stood: (id: string) => boolean = () => false): Lesson | null {
  if (!lessonsOn(g, book)) return null;
  let had: Lesson | null = null;
  for (const l of LESSONS) {
    if (book.later.includes(l.id) || (had && stood(l.id)) || !lessonDue(g, book, l, m)) continue;
    if (!stood(l.id)) return l;
    had = l;
  }
  return had;
}

/** True while the closing note is owed: all ten done and the note not yet closed. */
export const closingOwed = (g: Game, book: Notebook): boolean => lessonsOn(g, book) && allDone(book) && !isDone(book, CLOSING.id);

/**
 * A deed the player did, reported by name. It earns the first lesson not yet done whose deed it is and whose turn in
 * the order has come (a month ended before the first attack does not stamp lesson 5, which has not yet been read).
 * An interface reports 'siege' when he storms a town, and as he ends a month while a siege of his stands (siegeOf
 * asked before the month is handed over). Returns the lessons stamped; the notebook is changed.
 */
export function lessonDeed(g: Game, book: Notebook, does: Deed, m: Moment = {}): Lesson[] {
  if (!lessonsOn(g, book)) return [];
  const out: Lesson[] = [];
  const stamp = (l: Lesson | undefined): void => {
    // (A deed of the month handed over is judged as that month stood: a first month ended without a battle does not
    // stamp lesson 5, which only the second month brings.)
    if (!l || isDone(book, l.id) || !lessonReady(g, book, l, m.ended ?? g.turn)) return;
    book.done.push(l.id);
    book.later = book.later.filter((x) => x !== l.id);
    out.push(l);
  };
  // (A month card closed earns lesson 1 only while lesson 1 lay on it: the interface says so by having the card open.)
  if (does === 'card' && !m.card) return out;
  stamp(LESSONS.find((l) => l.does === does && !isDone(book, l.id)));
  return out;
}

/** The raids that count as bombing for lesson 9: anything the bombers fly at a target, never a fight for the sky. */
// (Lesson 9 is earned by the deed, a raid ordered with bombers and a target, whatever its kind: the design director, 06:21Z. The airfield raid exists only with its switch.)
export const BOMBING: readonly string[] = ['bomb', 'night', 'ground', 'line', 'town', 'harbour', 'strike', 'fleet', 'airfield'];

// ---- The four after the ten --------------------------------------------------------------------------------------

/** The months after which the four no longer wait for the ten: the first of theirs. */
const MORE_FROM = Math.min(...MORE.map((l) => l.months ?? 0));
/**
 * True once the four after the ten may come, while the notes are on: the ten done and the closing note closed, or their
 * months gone by with some of the ten still open. (The newcomer's playtest of 26 December 2026: one lesson whose moment
 * never came, By rail, kept the four back for good, and with them the first word of the campaign's last month.)
 */
export const moreOpen = (g: Game, book: Notebook): boolean => lessonsOn(g, book) && (allDone(book) ? isDone(book, CLOSING.id) : g.turn - seat(g) >= MORE_FROM);

/** The months from the day a note first came until, still undone, it makes way for another that is due. */
export const STANDS_MOST = 2;

/**
 * The note after the ten that is due: the first in the list's order whose months have gone by and whose moment, which
 * only the interface that knows those pages can tell (`stands`), is here; not one done or put away. One comes a month:
 * `last` is the month in which one was last done, put away or closed (the closing note too), and the next waits it out.
 * `stood`: as for the ten (currentLesson).
 */
export function currentMore(g: Game, book: Notebook, stands: (due: Due) => boolean, last = -1, stood: (id: string) => boolean = () => false): Lesson | null {
  if (!moreOpen(g, book) || last >= g.turn || !humanUp(g) || onEve(g)) return null;
  const due = MORE.filter((l) => !isDone(book, l.id) && !book.later.includes(l.id) && g.turn - seat(g) >= (l.months ?? 0) && stands(l.due));
  return due.find((l) => !stood(l.id)) ?? due[0] ?? null;
}

/** A deed of one of the four, reported by name: once they may come it is done whether its note has come or not. Returns the note stamped. */
export function moreDeed(g: Game, book: Notebook, does: MoreDeed): Lesson | null {
  const l = moreOpen(g, book) ? MORE.find((x) => x.does === does && !isDone(book, x.id)) : undefined;
  if (!l) return null;
  book.done.push(l.id);
  bringBack(book, l.id);
  return l;
}

/** Puts the note away with LATER: it waits in the Guide, and the next lesson due comes up. */
export function putAway(book: Notebook, id: string): void {
  if (!book.later.includes(id) && !isDone(book, id)) book.later.push(id);
}
/** Brings a note put away back: it shows again the next time its moment comes. */
export function bringBack(book: Notebook, id: string): void {
  book.later = book.later.filter((x) => x !== id);
}
/** SHOW ME AGAIN: a lesson done is armed again for the next time its moment comes. */
export function showAgain(book: Notebook, id: string): void {
  // (One of the four after the ten leaves the ten and their closing note as they stand.)
  const more = MORE.some((l) => l.id === id);
  book.done = book.done.filter((x) => x !== id && (more || x !== CLOSING.id));
  bringBack(book, id);
  book.on = true;
}
/** All ten again, from the first, and the four after them (the door's FIRST COMMAND once they are done: "The ten lessons again."). */
export function lessonsAgain(book: Notebook): void {
  book.done = [];
  book.later = [];
  book.on = true;
}

/** A sentence's words, counted as a reader counts them. */
export const wordCount = (s: string): number => s.split(/\s+/).filter((w) => /[A-Za-z0-9{]/.test(w)).length;

/** A lesson's words with one game's own names put in. `under` is said where a control stands under another (the browser's BUILD under STAFF). */
export function namedWords(s: string, game: string, under = ''): string {
  let out = s;
  for (const [was, now] of LESSON_NAMES[game] ?? []) out = out.split(was).join(now.split('{under}').join(under));
  return out;
}

/** Words with braces, each filled in from `names`. */
export const withNames = (s: string, names: Readonly<Record<string, string>>): string => s.replace(/\{(\w+)\}/g, (all, k: string) => names[k] ?? all);

/** The winter lesson 10 speaks of: November to March, for a country whose capital lies north of the tropics. */
export function winterHere(g: Game): boolean {
  const month = turnToDate(g.turn).month, home = g.human ? g.regions[g.nations[g.human]?.capital] : undefined;
  return (month >= 10 || month <= 2) && (!home || latOf(home.y) > 24);
}

/**
 * A lesson's heading, sentences and deed line as one game says them, filled in from the campaign in hand. `open`: the
 * page the lesson sends the player to is open now, and a lesson with words for that ('there') says them instead.
 * `names`: the places or days the note is about, where the interface knows them, for the words that name them ('named').
 */
export function lessonWords(g: Game, l: Lesson, game: string, under = '', open = false, names?: Readonly<Record<string, string>>): { head: string; text: string; deed: string } {
  const at = pickupPlace(g), s = siegeOf(g);
  const fill = (t: string): string => t
    .split('{place}').join(at >= 0 ? placeThe(g.regions[at].name) : 'the front')
    .split('{province}').join(s ? capital(placeThe(s.province)) : 'The province')
    // (A province named for its city is not named twice, and with no siege the note reads the design director's words of
    // 18 November, 01:34Z: "The province is not yours until its city falls." Where the town has a name of its own, it is said.)
    .split('{city}').join(s && s.city !== s.province ? placeThe(s.city) : 'its city');
  const said = open && l.there ? l.there : names && l.named ? withNames(l.named, names) : l.warm && !winterHere(g) ? l.warm : l.text;
  return { head: l.head, text: fill(namedWords(said, game, under)), deed: namedWords(l.deed, game, under) };
}
