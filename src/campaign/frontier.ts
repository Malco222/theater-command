// Frontier posts (release 2, behind g.flags.posts, off as shipped).
//
// The find (the campaign playtest of 24 December 2026, round two, point 1; relayed to the computer opponent thread
// by the playtest thread, built on the coordinator's word, and not yet asked of Brian): a computer staff's own
// prepared war came to a player without a word. Germany attacked a player's Soviet Union in four fresh wars of four
// with nothing said in the months before, while from January 1941 nineteen to twenty-four German corps stood beside
// his border and his own map drew them. "An army on your frontier" was told only for the chances rule (opening.ts
// `pounceTold`), which speaks from the staff's plan.
//
// This speaks from the player's own map instead, and never from anybody's plan. As his month opens, his frontier
// posts count what he can see (intel.ts `sightOf`: the same fog his map is drawn with) of each country he is at peace
// with, within `marches` provinces of his ground. Corps that are plainly about something else are left out: those on
// a front of a war their country is fighting, and those standing on or next to ground that changed hands in the last
// `fresh` months, where their last campaign ended or their present one is being fought. What is left is compared with what the posts counted in the months before:
//   - 'gathers': the count has grown (frontier.json `gathers`), and is no smaller than his own force on that frontier;
//   - 'stands': on the first month the posts report (a war's opening month, or the month the switch goes on), an army
//     already there that outnumbers his own by the odds in `stands`; several such armies share one card.
// Either is a warning addressed to him, under the title the chances rule already uses, "An army on your frontier",
// pinned to the frontier. It says what was counted and where, what he has there himself, and that his staff cannot
// say what the army is for: it is a count, not a prophecy, and where the same army stands as near to a third
// country's ground the card says that too, and names that country's allies on his border. He is told once, again
// only when the army has doubled and some months have passed, and in one line of news when it has gone.
//
// Nothing is told of a country on his own side, of one he is at war with, or of one the chances rule has already
// warned him of. No computer staff reads any of this: it changes nothing but what the player is told.
//
// Nothing here is read with the switch off, and nothing is written.

import data from '../../data/campaign/frontier.json';
import { majorsOf, sideHeld } from './diplomacy';
import { allied, atWar, headline, placeName, theName, warning } from './game';
import { SIGHT, sightOf } from './intel';
import type { Game } from './types';

export const FRONTIER = data as unknown as {
  marches: number;
  fresh: number;
  gathers: { least: number; more: number; grow: number; over: number; outnumber: number; again: number; rest: number };
  stands: { least: number; odds: number };
  thins: number;
};

// ---- The switch -------------------------------------------------------------------------------------------

/** The rule is in play in this campaign. */
export const frontierOn = (g: Game): boolean => g.flags.open === 1 && g.flags.posts === 1;

/** The Options switch. Off, what the posts counted is forgotten. */
export function setFrontier(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.posts = 1;
  else { delete g.flags.posts; delete g.flags.postsFrom; delete g.flags.postsAt; delete g.intel.frontier; }
  return frontierOn(g) === on;
}

/** For measuring (the tests, whole-war tools): told of each card and each line of news. Null in play. */
export const frontierWatch: { tell: ((e: { turn: number; what: 'gathers' | 'stands' | 'thins'; nat: string; corps: number; beside: number; mine: number; before: number; also: string | null }) => void) | null } = { tell: null };

// ---- What the posts count ------------------------------------------------------------------------------------

/** One neighbour at peace with the player, as his posts count it this month. */
export interface FrontierReading {
  nat: string;
  /** Its corps he can see within the marches of his ground that are about nothing else, and those of them beside the border itself. */
  corps: number;
  beside: number;
  /** His own corps in his provinces next to its ground. */
  mine: number;
  /** The provinces beside his border where they stand, the fullest first. */
  places: number[];
  /** A third country whose ground at least half of that army stands as near to, and how many of its corps do. */
  also: string | null;
  alsoCorps: number;
  /** Its allies whose ground touches his too, and that are at peace with him. */
  friends: string[];
}

/**
 * What the player's frontier posts count this month: every country he is at peace with, not allied to and not on a
 * side with, of whose army he sees at least one corps near his ground that is about nothing else. Read through his
 * own sight alone. (Works with the switch off too, for the tests and the tools: it writes nothing.)
 */
export function frontierReadings(g: Game, me: string | null = g.human): FrontierReading[] {
  const M = me ? g.nations[me] : null;
  if (!me || !M?.alive) return [];
  const F = FRONTIER, R = g.regions, sight = sightOf(g, me);
  // How many provinces from his ground each province lies: 1 beside it, 2 one behind, up to the marches the posts count.
  const ring = new Uint8Array(R.length);
  let edge: number[] = [];
  for (const r of R) if (r.ctrl === me) for (const j of r.nb) if (R[j].ctrl !== me && !ring[j]) { ring[j] = 1; edge.push(j); }
  for (let d = 2; d <= F.marches && edge.length; d++) {
    const next: number[] = [];
    for (const id of edge) for (const j of R[id].nb) if (R[j].ctrl !== me && !ring[j]) { ring[j] = d; next.push(j); }
    edge = next;
  }
  // Whom the posts watch: asked once a country.
  const watched = new Map<string, boolean>();
  const mySide = sideHeld(g, me);
  const watch = (x: string): boolean => {
    let v = watched.get(x);
    if (v === undefined) {
      const X = g.nations[x];
      v = x !== me && !!X?.alive && !X.dormant && !allied(g, me, x) && !atWar(g, me, x) && !(mySide !== 0 && sideHeld(g, x) === mySide)
        // (A country with an enemy on its own soil is fighting for its home: its army is not gathering against a neighbour.)
        && !R.some((q) => q.owner === x && !q.overseas && q.ctrl !== x && !!q.ctrl && atWar(g, x, q.ctrl));
      watched.set(x, v);
    }
    return v;
  };
  const wars = new Map<string, boolean>();
  const fights = (x: string, y: string): boolean => {
    if (!y || x === y) return false;
    const k = `${x}:${y}`;
    let v = wars.get(k);
    if (v === undefined) wars.set(k, (v = !!g.nations[y]?.alive && atWar(g, x, y)));
    return v;
  };
  const just = (q: Game['regions'][number]): boolean => q.since > 0 && g.turn - q.since < F.fresh;
  const by = new Map<string, { corps: number; beside: number; at: Map<number, number>; all: Map<number, number> }>();
  for (const r of R) {
    if (!ring[r.id] || sight[r.id] === SIGHT.none) continue;
    // (Ground taken a few months ago: whoever stands on it, or next to it, is where his last campaign ended or his
    // present one is being fought.)
    const fresh = just(r) || r.nb.some((j) => just(R[j]));
    for (const u of r.units) {
      if (u.dead || u.kind === 'fort' || !watch(u.nat)) continue;
      const x = u.nat;
      // (On a front of a war its country is fighting: in an enemy's province, or next to one he holds.)
      if (fresh || fights(x, r.ctrl) || r.nb.some((j) => fights(x, R[j].ctrl))) continue;
      let row = by.get(x);
      if (!row) by.set(x, (row = { corps: 0, beside: 0, at: new Map(), all: new Map() }));
      row.corps++;
      row.all.set(r.id, (row.all.get(r.id) ?? 0) + 1);
      if (ring[r.id] === 1) { row.beside++; row.at.set(r.id, (row.at.get(r.id) ?? 0) + 1); }
    }
  }
  const out: FrontierReading[] = [];
  for (const [x, row] of by) {
    const theirs = (c: string): boolean => c === x || (!!c && c !== me && allied(g, x, c));
    let mine = 0;
    for (const r of R) if (r.ctrl === me && r.nb.some((j) => theirs(R[j].ctrl))) for (const u of r.units) if (!u.dead && u.kind !== 'fort' && u.nat === me) mine++;
    // A third country the same army stands as near to: its ground within the same marches of where the corps stand.
    const third = new Map<string, number>();
    for (const [id, n] of row.all) {
      const near = new Set<string>();
      let ids = [id];
      for (let d = 1; d <= F.marches; d++) {
        const next: number[] = [];
        for (const k of ids) for (const j of R[k].nb) { const c = R[j].ctrl; if (c && c !== me && !theirs(c) && g.nations[c]?.alive && !fights(x, c)) near.add(c); next.push(j); }
        ids = next;
      }
      for (const z of near) third.set(z, (third.get(z) ?? 0) + n);
    }
    let also: string | null = null, alsoCorps = 0;
    for (const [z, n] of third) if (n > alsoCorps || (n === alsoCorps && also !== null && z < also)) { also = z; alsoCorps = n; }
    if (alsoCorps * 2 < row.corps) { also = null; alsoCorps = 0; }
    const places = [...row.at].sort((a, b) => b[1] - a[1] || a[0] - b[0]).map(([id]) => id);
    const friends = new Set<string>();
    for (const r of R) if (r.ctrl === me) for (const j of r.nb) { const c = R[j].ctrl; if (c && c !== x && c !== me && allied(g, x, c) && g.nations[c]?.alive && !atWar(g, me, c) && !allied(g, me, c)) friends.add(c); }
    out.push({ nat: x, corps: row.corps, beside: row.beside, mine, places, also, alsoCorps, friends: [...friends].sort() });
  }
  return out.sort((a, b) => (a.nat < b.nat ? -1 : 1));
}

// ---- What he is told -------------------------------------------------------------------------------------------

const NUM = ['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];
const num = (n: number): string => NUM[n] ?? String(n);
const list = (names: string[]): string => (names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0] ?? '');

/** The words of a card, for one reading. `before`: what the posts counted at the lowest of the months before, and how many months ago; null on the first month they report. */
export function frontierWords(g: Game, r: FrontierReading, before: { corps: number; ago: number } | null): string {
  const me = g.human!, X = g.nations[r.nat];
  const where = r.places.length ? ` at ${list(r.places.slice(0, 3).map((id) => placeName(g.regions[id].name)))}${r.places.length > 3 ? ' and beyond' : ''}` : '';
  const mine = r.mine ? `You have ${num(r.mine)} corps on that frontier.` : 'You have no corps on that frontier.';
  const greater = !!r.also && majorsOf(g).includes(r.also) && !majorsOf(g).includes(me);
  const also = !r.also ? '' : greater
    ? ` The same army stands as near to ${theName(g.nations[r.also])}, and may be meant for the larger neighbour.`
    : ` The same army stands as near to ${theName(g.nations[r.also])}.`;
  const friends = r.friends.length ? ` Its ${r.friends.length > 1 ? 'allies' : 'ally'} ${list(r.friends.map((c) => theName(g.nations[c])))} ${r.friends.length > 1 ? 'border' : 'borders'} you too.` : '';
  const tail = `${mine} ${theName(X, true)} is at peace with you, and your staff cannot say what this army is for.${also}${friends} Man the frontier you share with it.`;
  if (!before) {
    const behind = r.corps > r.beside ? `, and ${num(r.corps)} within two marches of it` : '';
    return `${theName(X, true)} keeps an army on your frontier. Your posts count ${num(r.beside)} of its corps on the border itself${where}${behind}. ${tail}`;
  }
  const ago = before.ago <= 1 ? 'Last month' : `${NUM[before.ago]?.replace(/^./, (c) => c.toUpperCase()) ?? before.ago} months ago`;
  const was = before.corps ? `${ago} they counted ${num(before.corps)}.` : `${ago} they counted none.`;
  const beside = r.beside ? `, ${r.beside === r.corps ? 'all' : num(r.beside)} of them on the border itself${where}` : '';
  return `${theName(X, true)} is bringing an army up to your frontier. Your posts count ${num(r.corps)} of its corps within two marches of your ground${beside}. ${was} ${tail}`;
}

/** How many of the armies that stand on his borders in the first month one card names with their towns; the others by name alone. */
const NAMED = 3;
/**
 * The words of the one card for several of them. (The second night of whole campaigns, 26 December 2026: Britain in
 * Anything goes, where every country has an army, began its war with eight full screens "An army on your frontier",
 * Afghanistan to Yemen, and Germany with four.)
 */
export function frontiersWords(g: Game, all: readonly FrontierReading[]): string {
  const by = [...all].sort((a, b) => b.beside - a.beside || a.mine - b.mine || (a.nat < b.nat ? -1 : 1)), rest = by.slice(NAMED);
  const said = by.slice(0, NAMED).map((r) => `${theName(g.nations[r.nat])} (${num(r.beside)} corps at ${list(r.places.slice(0, 2).map((id) => placeName(g.regions[id].name)))}${r.places.length > 2 ? ' and beyond' : ''}, ${r.mine ? `${num(r.mine)} of yours` : 'none of yours'})`);
  const more = rest.length ? ` So ${rest.length > 1 ? 'do' : 'does'} ${list(rest.map((r) => theName(g.nations[r.nat])))}.` : '';
  return `${num(all.length).replace(/^./, (c) => c.toUpperCase())} neighbours keep more corps on your border than you have there: ${list(said)}.${more} All of them are at peace with you, and your staff cannot say what these armies are for. You are told again of any that grows. Man first the frontiers with the towns you cannot spare.`;
}

/** The province of the player's that a card is pinned to: his own ground next to where the army stands thickest. */
function pinOf(g: Game, me: string, r: FrontierReading): number | undefined {
  for (const id of r.places) { const j = g.regions[id].nb.find((k) => g.regions[k].ctrl === me); if (j !== undefined) return j; }
  return g.regions.find((q) => q.ctrl === me && q.nb.some((j) => g.regions[j].ctrl === r.nat))?.id;
}

/**
 * The posts report, as the player's month opens (turn.ts beginHuman, after his agents' reports). Each country's
 * count is noted for the months to come, and he is told where an army has gathered, stands in strength on the first
 * month, or has gone. Nothing with the switch off.
 */
export function frontierMonth(g: Game): void {
  const me = g.human;
  if (!frontierOn(g) || !me || !g.nations[me]?.alive) return;
  const F = FRONTIER, G = F.gathers, S = F.stands;
  // (Once a month: a month opened a second time, after a load say, is not reported twice.)
  if (g.flags.postsAt === g.turn) return;
  g.flags.postsAt = g.turn;
  const book = (g.intel.frontier ??= {});
  if (!g.flags.postsFrom) g.flags.postsFrom = g.turn;
  const first = g.flags.postsFrom === g.turn;
  const now = new Map(frontierReadings(g, me).map((r) => [r.nat, r]));
  const stands: FrontierReading[] = [];
  // (A country he is now at war with, allied to, or that is no more: its record is closed.)
  for (const x of Object.keys(book)) { const X = g.nations[x]; if (!X?.alive || atWar(g, me, x) || allied(g, me, x)) delete book[x]; }
  for (const x of [...new Set([...Object.keys(book), ...now.keys()])].sort()) {
    const r = now.get(x) ?? { nat: x, corps: 0, beside: 0, mine: 0, places: [], also: null, alsoCorps: 0, friends: [] };
    let W: { seen: number[]; at: number; told?: number; since?: number } | undefined = book[x];
    // (A month missed: the record starts again.)
    if (W && W.at !== g.turn - 1) { W = undefined; delete book[x]; }
    const seen = W?.seen ?? [];
    let told = W?.told ?? 0, since = W?.since ?? 0;
    // The chances rule has warned him of this country's army itself (opening.ts): that warning stands for this one.
    const warned = g.flags[`opn:me:${x}:${me}`] === 1;
    let card: 'gathers' | 'stands' | null = null, before: { corps: number; ago: number } | null = null;
    if (first) {
      if (r.beside >= S.least && r.beside >= S.odds * Math.max(1, r.mine)) card = 'stands';
    } else {
      const past = seen.slice(-G.over);
      let low = 0, at = past.length;
      if (past.length) { low = past[0]; at = 0; past.forEach((n, i) => { if (n <= low) { low = n; at = i; } }); }
      before = { corps: low, ago: Math.max(1, past.length - at) };
      if (r.corps >= G.least && r.beside >= 1 && r.corps >= G.grow * low && r.corps - low >= G.more && r.corps >= G.outnumber * r.mine && r.corps >= G.again * told && !(told && g.turn - since < G.rest)) card = 'gathers';
    }
    if (warned) { told = Math.max(told, r.corps); since ||= g.turn; card = null; }
    if (card) {
      if (card === 'stands') stands.push(r);
      else warning(g, 'An army on your frontier', frontierWords(g, r, before), me, pinOf(g, me, r), x);
      frontierWatch.tell?.({ turn: g.turn, what: card, nat: x, corps: r.corps, beside: r.beside, mine: r.mine, before: before?.corps ?? 0, also: r.also });
      told = r.corps; since = g.turn;
    } else if (told && !warned && r.corps <= F.thins * told) {
      headline(g, 'event', `${theName(g.nations[x], true)} has drawn its army back from your frontier: your posts count ${num(r.corps)} corps where they counted ${num(told)}.`, me, pinOf(g, me, r), { head: `${theName(g.nations[x], true)} draws its army back from your frontier` });
      frontierWatch.tell?.({ turn: g.turn, what: 'thins', nat: x, corps: r.corps, beside: r.beside, mine: r.mine, before: told, also: null });
      told = 0; since = 0;
    }
    // (A country out of sight and never warned of keeps no record.)
    if (!r.corps && !told && !seen.some((n) => n > 0)) { delete book[x]; continue; }
    book[x] = { seen: [...seen, r.corps].slice(-G.over), at: g.turn, ...(told ? { told, since } : {}) };
  }
  // (All that stand there in the first month on one card, pinned where the most corps stand.)
  if (stands.length) {
    const most = stands.reduce((a, b) => (b.beside > a.beside ? b : a));
    if (stands.length === 1) warning(g, 'An army on your frontier', frontierWords(g, most, null), me, pinOf(g, me, most), most.nat);
    else warning(g, 'Armies on your frontiers', frontiersWords(g, stands), me, pinOf(g, me, most));
  }
}

/** The armies he has been warned of and that still stand there: for a row of his list, or a reason to stop a run of quiet months. Empty with the switch off. */
export function frontierStanding(g: Game): { nat: string; corps: number; since: number }[] {
  if (!frontierOn(g)) return [];
  return Object.entries(g.intel.frontier ?? {}).filter(([, w]) => (w.told ?? 0) > 0).map(([nat, w]) => ({ nat, corps: w.seen[w.seen.length - 1] ?? 0, since: w.since ?? 0 })).sort((a, b) => (a.nat < b.nat ? -1 : 1));
}

/** The line the Options screen shows when the switch is thrown. */
export function frontierHelp(g: Game): string {
  return frontierOn(g)
    ? 'Frontier posts is on: when a country at peace with you brings an army up to your border, and your own map shows it, you get a warning with the count. It is judged by what you can see, never by the other side\'s plans.'
    : 'Frontier posts is off: nobody tells you when an army gathers on your border in peacetime.';
}
