// Guard posts take no room (release 2; built 24 December 2026, switched on by Brian's pick that day). His rule for the
// whole game: battles are decided by what is on the field, never by the calendar. The fault this mends was found by
// playing Japan and America through whole wars on the whole-world map that night: a province holds five corps of a
// side, and a guard post of a few hundred men counted as one of the five. Five posts, 8,700 men in all, filled
// Palembang, so that no division could go in to save a goal city; Guam's post of 750 men kept a corps of two
// divisions off an island with room for two; the base command the game posts on a taken island kept Formosa's third
// division out.
//
// Where this rule reads, a guard post takes no place. A guard post is a corps small by design: its own ceiling (a
// setup row's 'est', the fullest it ever gets) is under the table's mark, and so are its men now. A division worn down
// to a few men is no post, however few they are: it is a division, waiting for its drafts, and keeps its place. So:
//   - on ordinary ground it is not one of the five of its side, there already or going in;
//   - on an island of the Pacific's table its men are not counted among the men on the island, field or town, and it
//     is not one of the five either;
//   - no more than the table's `most` posts of a side in one place take no room, the lowest corps numbers first, so
//     nobody piles up remnants; any more count as they always did;
//   - a post built up past the mark takes a place again from then on. Nobody is ever moved, refused a draft or struck
//     off to keep room (islands.ts, the same principle).
// Engineers and fortress crews keep their own counts, and a corps inside a town keeps the town's own room (siege.ts
// housed). It reads only who stands where and how many they are, for the player and every computer staff alike:
// every count of room in the game goes through game.ts `placed` and `roomless` and islands.ts `fits`, and those three
// read this file.
//
// Behind the flag 'postroom', in the grand campaign at the stops the table names, on the chart that reaches the far
// side (as takenheld.ts reads). It keeps nothing: with the switch off nothing here is read or written, and a save has
// no new field either way. The numbers and the words are in data/campaign/postroom.json.
//
// (This file and game.ts read each other's functions, as islands.ts and game.ts do: nothing of either runs as they load.)

import data from '../../data/campaign/postroom.json';
import { allied } from './game';
import { stopOf } from './history';
import { farOn } from './world';
import { MEN_PER_DIV, type Corps, type Game, type Region } from './types';

interface Rules { under: number; most: number; stops: number[]; says: { on: string; off: string; one: string; many: string } }
export const POSTROOM = data as unknown as Rules;

/** The switch as set (the options row). */
export const postroomSet = (g: Game): boolean => g.flags.postroom === 1;
/** Switches the rule on or off in a campaign under way. Nobody is moved either way: a place over its room refuses only new corps. */
export function setPostroom(g: Game, on: boolean): boolean {
  if (on) g.flags.postroom = 1;
  else delete g.flags.postroom;
  return postroomSet(g);
}
/** True where the rule reads: the switch on, in the grand campaign, at the stops that keep no book, on the whole-world chart. */
export const postroomOn = (g: Game): boolean => g.flags.postroom === 1 && g.flags.open === 1 && POSTROOM.stops.includes(stopOf(g)) && farOn(g);

/** A corps' men as its card shows them (game.ts `men`, the same arithmetic). */
const menOf = (c: Corps): number => Math.round(c.divs * c.str * MEN_PER_DIV);
/** The most men a corps ever has: its divisions at their ceiling (`full`, a setup row's 'est'; a whole division's where it has none). */
const mostOf = (c: Corps): number => Math.round(c.divs * (c.full ?? 1) * MEN_PER_DIV);

/**
 * A guard post: a corps small by design, under the mark at its fullest and now. Never a worn division, whose ceiling is
 * a division's, and never an engineer corps or a fortress crew, which have their own counts.
 */
export const postSized = (c: Corps): boolean => c.kind !== 'eng' && c.kind !== 'fort' && mostOf(c) < POSTROOM.under && menOf(c) < POSTROOM.under;

const byNumber = (a: Corps, b: Corps): number => a.id - b.id;

/**
 * True for a corps in the field that takes no place among the five its province holds: a post by its men, among the
 * first `most` posts of its side there by corps number. A corps inside a town is the town's (siege.ts housed), and
 * is never asked here. False wherever the rule does not read.
 */
export function takesNoRoom(g: Game, c: Corps): boolean {
  if (g.flags.postroom !== 1 || c.town !== undefined || !postSized(c) || !postroomOn(g)) return false;
  const r = g.regions[c.reg];
  if (!r) return false;
  let before = 0;
  for (const u of r.units) if (u !== c && u.id < c.id && postSized(u) && allied(g, u.nat, c.nat) && ++before >= POSTROOM.most) return false;
  return true;
}

/**
 * The posts of nat's side at r that take no room: those in the field first, by corps number, and with `town` (an
 * island, whose room is one count of men for field and town) those in the town after them; `most` at the most.
 * Empty wherever the rule does not read.
 */
export function freePosts(g: Game, r: Region, nat: string, town = false): Corps[] {
  if (g.flags.postroom !== 1 || !postroomOn(g)) return [];
  const out = r.units.filter((u) => postSized(u) && allied(g, u.nat, nat)).sort(byNumber).slice(0, POSTROOM.most);
  if (town && r.garr && out.length < POSTROOM.most) out.push(...r.garr.filter((u) => postSized(u) && allied(g, u.nat, nat)).sort(byNumber).slice(0, POSTROOM.most - out.length));
  return out;
}

/**
 * Of the corps going to r, in their order, those that would take no room there: posts by their men, while the posts
 * of their side already there (the field's, and on an island the town's) and those going before them are fewer than
 * `most`. Corps of `going` that stand at r already are counted as going, not as there. Null where there are none,
 * and wherever the rule does not read.
 */
export function goingFree(g: Game, r: Region, nat: string, going: readonly Corps[], isle: boolean): Set<Corps> | null {
  if (g.flags.postroom !== 1 || !going.some(postSized) || !postroomOn(g)) return null;
  let used = 0;
  for (const u of r.units) if (postSized(u) && allied(g, u.nat, nat) && !going.includes(u)) used++;
  if (isle) for (const u of r.garr ?? []) if (postSized(u) && allied(g, u.nat, nat) && !going.includes(u)) used++;
  let out: Set<Corps> | null = null;
  for (const c of going) if (used < POSTROOM.most && postSized(c) && !out?.has(c)) { (out ??= new Set()).add(c); used++; }
  return out;
}

/**
 * How many of these corps take a place where they go (a landing's count against the five, navy.ts): all of them
 * where the rule does not read; with it, the posts among them are left out, `most` at the most.
 */
export function placesTaken(g: Game, going: readonly Corps[]): number {
  if (g.flags.postroom !== 1 || !postroomOn(g)) return going.length;
  return going.length - Math.min(POSTROOM.most, going.filter(postSized).length);
}

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));

/** The switch's own words, the numbers written in ("fewer than 4,000 men", "Up to 6 such posts"). */
export const postroomSays = (on: boolean): string =>
  fill(on ? POSTROOM.says.on : POSTROOM.says.off, { under: POSTROOM.under.toLocaleString('en-US'), most: POSTROOM.most });

/**
 * What a refusal for room adds where posts of the side stand there and take none of it: "The guard post there, 750
 * men, takes no room." or "The 5 guard posts there, 8,700 men in all, take no room." Empty with none there, and
 * wherever the rule does not read. `town`: an island, where the town's posts are counted with the field's.
 */
export function postsSay(g: Game, r: Region | undefined | null, nat: string, town = false, without: readonly Corps[] = []): string {
  if (!r || g.flags.postroom !== 1) return '';
  const posts = freePosts(g, r, nat, town).filter((u) => !without.includes(u));
  if (!posts.length) return '';
  const men = posts.reduce((n, u) => n + menOf(u), 0).toLocaleString('en-US');
  return posts.length === 1 ? fill(POSTROOM.says.one, { men }) : fill(POSTROOM.says.many, { n: posts.length, men });
}
