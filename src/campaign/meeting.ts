// Messages and promises between the player and his allies (release 2, behind g.flags.warmeeting, off as shipped).
//
// Brian, 25 December 2026: "is there a way to send messages to your allies in the game?", "to coordinate moves and
// attacks?", "you can debate how you want to attack and fight and who will do what", "you can't alway trust what they
// agree to", "the ally will always look out for their best interest", "so it has to be mutually benificial".
//
// The player asks an ally for one thing (attack a place, keep an enemy busy, land from the sea, hold a place, bring troops, send goods) and
// may lay something on the scale for it (an attack of his own, money, oil, supplies, ground, a favor). The ally's staff
// weighs the whole on one scale (`weigh`) from its own reading of the war: what the place is worth to it, the odds its
// staff gives the attack, what it would sooner do, how pressed it is at home, how far the player's word is good. It
// agrees when that comes out at nothing or better, names a price when it falls a little short, and says no, with its
// reason, when it falls far short or cannot do it at all.
//
// A handshake makes promises (`Pledge`), both ways. The ally's staff reads its own (pledges.ts): they say where and when,
// never whether, so an attack its own staff cannot name does not happen. Every month before it moves the ally weighs the
// bargain again (`reweigh`) and drops it once it no longer pays; as the month closes every promise is judged, kept, late
// or broken, and told in one line with the reason (`judge`). Both sides' records are kept, and a player who breaks his word
// finds the next bargain dearer.
//
// Only the player is written to and asked: computer countries make no bargains with each other here, and nothing in
// this file gives a staff troops, goods or knowledge it does not have. With the switch off nothing is read or written.

import data from '../../data/campaign/meeting.json';
import { KIND, STACK, type AllyLetter, type Corps, type CouncilBook, type Game, type Pledge, type PledgeTerm, type Region, type SeaWord, type ShoreWord } from './types';
import { allied, assess, atWar, bloc, chanceOn, fieldArmy, headline, newsName, placed, placeName, theName, theWords } from './game';
import { fits } from './islands';
import { fieldCtrl } from './siege';
import { blowsOf, effortAsks, effortsOf, monthly, opsOf, type Blow } from './staff';
import { lentOut, staffsOf } from './ai';
import { friendNeed, tasteOf, tiedRead } from './opening';
import { armiesSeen } from './intel';
import { BUDGET, income } from './economy';
import { keepsStores, needOf, stores, storesOf, type StoresView } from './resources';
import { tradeRoute } from './trade';
import { transfer } from './diplomacy';
import { lendLimit } from './joint';
import { afterCrossing, landingOpts, laneBar, planLanding, whyNotLand } from './navy';
import { ashoreSays } from './ashore';
import { ghostsOf } from './spyreport';
import { turnToDate } from '../core/ticket';
import { countsFrom, keepsPlan, landingsOn, meetingOn, openPledges } from './pledges';
import { planAge } from './secondfront';
import { hopAims } from './pacific';
import { seaHead, seaIs, seaWhat, seaWhere } from './sea-words';
import { askedWar, goesToWar, joinersOf, names, warOn } from './joinwar';
import { iouStop, list, nameFaith, nameLoyal, nameOn, note, paysAhead } from './goodname';
import { answerCall, callAnew, callBack, callLapsed, callMonth, callWords, homeInvaded } from './allycalls';

export { landingsOn, meetingOn, openPledges } from './pledges';
export const MEETING = data;
const M = data;

export function setMeeting(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.warmeeting = 1;
  else {
    // (Money an ally had set aside for a promise is its own again.)
    for (const v of g.council?.pledges ?? []) if (v.aside) g.nations[v.by].pp += v.aside;
    delete g.flags.warmeeting; delete g.council;
  }
  return meetingOn(g) === on;
}
export const meetingHelp = (g: Game): string => (meetingOn(g)
  ? 'War meetings and messages are on: open DIPLOMACY to write to an ally or to host a meeting. An ally agrees when the deal is good for it too, and may still back out.'
  : 'War meetings and messages are off: allies fight as they see fit, and every promise made is forgotten.');

/** The book of promises, opened on first use. */
export const council = (g: Game): CouncilBook => (g.council ??= { next: 1, pledges: [], word: {}, mine: {} });
export const wordOf = (g: Game, nat: string): [number, number] => g.council?.word[nat] ?? [0, 0];
export const mineTo = (g: Game, nat: string): [number, number] => g.council?.mine[nat] ?? [0, 0];

const clamp = (x: number, lo: number, hi: number): number => Math.max(lo, Math.min(hi, x));
const Name = (g: Game, nat: string): string => newsName(g.nations[nat]);
export const The = (g: Game, nat: string, start = false): string => (nat === 'UK' ? 'Britain' : theName(g.nations[nat], start));
export const at = (g: Game, id: number): string => placeName(g.regions[id].name);
export const monthName = (turn: number): string => turnToDate(turn).label.split(' ')[0];
const times = (n: number): string => (n === 1 ? 'once' : n === 2 ? 'twice' : `${n} times`);
export const odds1 = (x: number): string => (x >= 9.95 ? 'more than 10' : x < 0.05 ? 'almost nothing' : x.toFixed(1).replace(/\.0$/, ''));

/** A country's record with a promise, as a sentence without its subject; empty where it has none. */
export const recordWords = (k: number, b: number): string => (k && b ? `has kept its word to you ${times(k)}, and broken it ${times(b)}` : k ? `has kept its word to you ${times(k)}` : b ? `has broken its word to you ${times(b)}` : '');

// ---- Who can be asked, and what its staff reads ----------------------------------------------------------------------

/** The enemies the player shares with an ally. */
export const foesWith = (g: Game, nat: string): string[] => {
  const me = g.human;
  return me === null ? [] : g.nations[me].atWar.filter((e) => g.nations[e]?.alive && !g.nations[e].dormant && atWar(g, nat, e));
};

/**
 * Whether a country is still there to write to him, to count on him or to be counted on: alive, and his ally. (A month is
 * judged as it closes, and countries fall before his own month comes. A pretend Japan of 1943: Germany wrote "I am hard
 * pressed" as a month closed and was beaten before Japan's turn. Its call lay in the letter box, "your army has not attacked
 * at all" in it because a fallen country has no enemies to count; a yes made the page read "Germany counts on your word";
 * and no answer at all would have gone into his book as a call he never answered.)
 */
export const stillAlly = (g: Game, nat: string): boolean => g.human !== null && !!g.nations[nat]?.alive && allied(g, g.human, nat);
/** Whether a letter still wants an answer: its writer is still there, and one that calls for help still shares an enemy with him. */
export const letterStands = (g: Game, l: AllyLetter): boolean => stillAlly(g, l.nat) && (!l.call || foesWith(g, l.nat).length > 0);
/** The letters on his table: those that still want an answer. */
export const lettersNow = (g: Game): AllyLetter[] => (g.council?.letters ?? []).filter((l) => letterStands(g, l));
/**
 * A promise of troops that the war has ended under: it names a place and no enemy, and the two share no enemy any more.
 * (A pretend America of 1945 gave Australia its word for two corps at Parkes while Japan stood in New South Wales. Japan
 * was beaten two months later, and the month after that America read "You broke your word to Australia".)
 */
export const troopsMoot = (g: Game, v: Pledge): boolean => !v.end && (v.kind === 'hold' || v.kind === 'lend') && g.human !== null && !foesWith(g, v.by === g.human ? v.to : v.by).length;
/** Why such a promise fell away, beside it in the book. */
export const NO_FOE = 'You have no enemy in common any more.';
/** Whether an open promise still binds: the other country is still there, and troops still due have a war to come to. */
export const promiseStands = (g: Game, v: Pledge): boolean => !v.end && stillAlly(g, v.by === g.human ? v.to : v.by) && (!!v.met || !troopsMoot(g, v));

/** The allies the player can write to: in the field with an army of their own, at war with an enemy of his; the largest army first. */
export function alliesOf(g: Game): string[] {
  const me = g.human;
  if (!meetingOn(g) || me === null || !g.nations[me]?.alive) return [];
  return Object.keys(g.nations)
    .filter((x) => x !== me && g.nations[x].alive && !g.nations[x].dormant && allied(g, me, x) && foesWith(g, x).length > 0)
    .map((x) => ({ x, d: fieldArmy(g, x) })).filter((v) => v.d >= M.divisions).sort((a, b) => b.d - a.d || (a.x < b.x ? -1 : 1)).map((v) => v.x);
}

/** An ally's own reading of the war, as its answers use it. */
export interface Reading {
  nat: string;
  /** Every attack its staff could make within a month, and the one it would sooner make than any other. */
  blows: Blow[];
  wish: Blow | null;
  /** How hard pressed it is at home, 0 to 1; its loyalty, dealt for this war; its corps in the field. */
  fear: number;
  loyal: number;
  corps: number;
}

/** What the map says now, in one number: an ally's reading is made again when it changes. */
function mark(g: Game): number {
  let h = g.turn * 131 + g.phase;
  for (const c of g.corps) if (!c.dead) h = (Math.imul(h, 31) + c.reg * 7 + Math.round(c.str * 100) * 13 + Math.round(c.org) + (c.joint ? 5 : 0)) | 0;
  for (const r of g.regions) h = (Math.imul(h, 33) + r.ctrl.charCodeAt(0) * 7 + r.ctrl.charCodeAt(1) * 3 + (r.ctrl.length > 2 ? r.ctrl.charCodeAt(2) : 0)) | 0;
  for (const n of Object.values(g.nations)) h = (Math.imul(h, 37) + n.atWar.length) | 0;
  return h;
}
interface Read { at: number; of: Map<string, Reading>; ties: Map<string, { here: number; army: number }>; pay: Map<string, number>; ways: Map<string, boolean>; goods: Map<string, StoresView | null>; wars: Map<string, { chief: string; foes: string[] }[]> }
const read = new WeakMap<Game, Read>();
// (While one press of the player's is answered nothing on the map moves, and it need not be looked over for every question.)
let held: { g: Game; book: Read } | null = null;
export function steady<A>(g: Game, answerIt: () => A): A {
  if (held) return answerIt();
  held = { g, book: bookOf(g) };
  try { return answerIt(); } finally { held = null; }
}
/** The wars each ally could be asked into, read once while the map stands as it does (joinwar.ts newWars). */
export const warsRead = (g: Game): Map<string, { chief: string; foes: string[] }[]> => bookOf(g).wars;
function bookOf(g: Game): Read {
  if (held?.g === g) return held.book;
  const now = mark(g);
  let book = read.get(g);
  if (!book || book.at !== now) read.set(g, (book = { at: now, of: new Map(), ties: new Map(), pay: new Map(), ways: new Map(), goods: new Map(), wars: new Map() }));
  return book;
}
/** What an ally's staff reckons of an enemy's army against it, kept with its reading of the war. */
function tiesOf(g: Game, nat: string, e: string): { here: number; army: number } {
  const { ties } = bookOf(g), k = `${nat}:${e}`;
  let t = ties.get(k);
  if (!t) { const { here, army } = tiedRead(g, nat, e); ties.set(k, (t = { here, army })); }
  return t;
}

/** A country's income and whether a road or a sea lane is open between two of them, reckoned once for a reading of the war: the screens ask them over and over. */
export function payOf(g: Game, nat: string): number {
  const { pay } = bookOf(g);
  let v = pay.get(nat);
  if (v === undefined) pay.set(nat, (v = income(g, nat)));
  return v;
}
/** Its stores as they stand, reckoned once for what lies in its depots now. */
function storesNow(g: Game, nat: string): StoresView {
  const { goods } = bookOf(g), had = storesOf(g, nat)!, k = `${nat}:${had.oil}:${had.sup}`;
  let v = goods.get(k);
  if (v === undefined) goods.set(k, (v = stores(g, nat)));
  return v!;
}
export function wayOpen(g: Game, from: string, to: string): boolean {
  const { ways } = bookOf(g), k = `${from}>${to}`;
  let v = ways.get(k);
  if (v === undefined) ways.set(k, (v = tradeRoute(g, from, to).way !== 'none'));
  return v;
}

export function readingOf(g: Game, nat: string): Reading {
  const book = bookOf(g);
  let R = book.of.get(nat);
  if (!R) {
    const blows = blowsOf(g, nat, staffsOf(g, nat), true);
    R = { nat, blows, wish: null, fear: friendNeed(g, nat), loyal: tasteOf(g, nat).loyalty, corps: g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort').length };
    let top = 0;
    for (const b of blows) { const v = gainAt(g, nat, b); if (v > top + 1e-9) { top = v; R.wish = b; } }
    book.of.set(nat, R);
  }
  return R;
}

/** What a province is worth to a country. */
export function worthTo(g: Game, nat: string, r: Region): number {
  const W = M.worth;
  return Math.min(W.most, W.base + r.vp * W.vp + (r.cap ? W.cap : 0) + (r.oil ? W.oil : 0) + (r.owner === nat ? W.home : 0));
}
const asksAt = (g: Game, nat: string, b: Blow): { strength: number; local: number } => effortAsks(g, nat, b.front);
/** The chance a staff gives an attack, from the odds it reads and the odds it asks. */
export function chanceOf(g: Game, nat: string, b: Blow): number {
  const A = asksAt(g, nat, b), C = M.chance;
  return clamp((b.odds / A.local - C.from) / (C.sure - C.from), 0, 1) * (b.on ? 1 : clamp(b.near / A.strength, 0, 1));
}
const gainAt = (g: Game, nat: string, b: Blow): number => worthTo(g, nat, b.target) * chanceOf(g, nat, b);
/** The part of an enemy's army an ally's staff reckons to stand against it. */
export const facing = (g: Game, nat: string, e: string): number => { const t = tiesOf(g, nat, e); return t.army > 0 ? clamp(t.here / t.army, 0, 1) : 0; };
/** Of all the enemy troops an ally's staff reckons to stand against it, the part that is this enemy's: who bears down on it, and who is only there. */
export function brunt(g: Game, nat: string, e: string): number {
  let all = 0, his = 0;
  for (const x of g.nations[nat].atWar) { if (!g.nations[x]?.alive) continue; const h = tiesOf(g, nat, x).here; all += h; if (x === e) his = h; }
  return all > 0 ? his / all : 0;
}

// ---- What can be asked -----------------------------------------------------------------------------------------------

/** The first month an ally can strike in: it needs the month before to bring its army up. */
export function soonest(g: Game, nat: string): number {
  const me = g.human;
  return g.turn + (me !== null && g.order.indexOf(nat) > g.order.indexOf(me) ? 1 : 2);
}
/** The months the player can name: the first an ally can make, and the two after. */
export const monthsFor = (g: Game, nat: string): number[] => Array.from({ length: M.ahead }, (_, i) => soonest(g, nat) + i);

/** A staff's great choice in the making: its army is spoken for until it goes. */
function gathering(g: Game, nat: string): string | null {
  const k = g.flags[`st:op:${nat}`];
  return k ? opsOf(g, nat)[k - 1]?.name ?? null : null;
}

/** The corps of an ally that could stand at a place within the time: those there, those three marches off by its side's ground that can be spared, and the room there is for them. */
export function couldStand(g: Game, nat: string, id: number): { there: number; near: number; room: number } {
  const foot = (c: { nat: string; dead?: boolean; kind: string }): boolean => c.nat === nat && !c.dead && c.kind !== 'fort';
  const there = g.regions[id].units.filter(foot).length;
  const d = new Map<number, number>([[id, 0]]), next = [id];
  const near: Corps[] = [];
  // (A province too full of troops to march through is no road: nobody comes from behind it.)
  const man = g.corps.find((c) => foot(c) && !KIND[c.kind].mobile), open = (r: Region): boolean => !!man && fits(g, r, nat, [man], { rows: placed(g, r, nat).length });
  while (next.length) {
    const r = g.regions[next.shift()!], k = d.get(r.id)!;
    if (k > 0) {
      const free = r.units.filter((c) => foot(c) && !KIND[c.kind].mobile && !c.hold && c.joint === undefined && !lentOut(g, c));
      const exposed = [r, ...r.nb.map((j) => g.regions[j])].some((x) => atWar(g, nat, fieldCtrl(g, x)));
      near.push(...(r.id === g.nations[nat].capital || exposed ? free.slice(1) : free));
    }
    if (k < 3 && (k === 0 || open(r))) for (const j of r.nb) if (!d.has(j) && allied(g, nat, fieldCtrl(g, g.regions[j]))) { d.set(j, k + 1); next.push(j); }
  }
  const at = g.regions[id], rows = placed(g, at, nat).length;
  let room = 0;
  while (room < near.length && room < 6 && fits(g, at, nat, near.slice(0, room + 1), { rows })) room++;
  return { there, near: near.length, room };
}
/** The most corps an ally could have at a place, for an ask to hold it or to bring troops there. */
export const mostAt = (g: Game, nat: string, id: number, kind: 'hold' | 'lend'): number => {
  const c = couldStand(g, nat, id);
  return Math.min(c.there + Math.min(c.near, c.room), kind === 'lend' ? Math.max(c.there, lendLimit(g, nat)) : 99);
};

export type AskKind = 'strike' | 'busy' | 'land' | 'hold' | 'lend' | 'goods' | 'war';
/** The places that can be named for an ask of an ally, the likeliest first. */
export function placesFor(g: Game, nat: string, kind: AskKind, most = 6): number[] {
  const me = g.human!;
  if (kind === 'strike') {
    const best = new Map<number, number>();
    for (const b of readingOf(g, nat).blows) if (foesWith(g, nat).includes(fieldCtrl(g, b.target))) best.set(b.target.id, Math.max(best.get(b.target.id) ?? -1, gainAt(g, nat, b) + b.odds * 0.01));
    return [...best].sort((a, b) => b[1] - a[1] || a[0] - b[0]).slice(0, most).map((x) => x[0]);
  }
  if (kind === 'hold') {
    // (Not a town of its own the enemy has closed in on: no more troops get in, and the table's first place to hold read
    // "No. The enemy holds Smolensk." to a pretend Australia, with the Soviet flag still over Smolensk on the map.)
    return g.regions.filter((r) => r.ctrl === nat && allied(g, nat, fieldCtrl(g, r)) && r.nb.some((j) => foesWith(g, nat).includes(fieldCtrl(g, g.regions[j]))))
      .map((r) => ({ r, v: worthTo(g, nat, r) + r.nb.filter((j) => g.regions[j].units.some((u) => atWar(g, me, u.nat))).length }))
      .sort((a, b) => b.v - a.v || a.r.id - b.r.id).slice(0, most).map((x) => x.r.id);
  }
  if (kind === 'lend') {
    const seen = new Map<number, number>();
    for (const c of g.corps) if (c.nat === me && !c.dead && c.kind !== 'fort' && c.reg >= 0 && allied(g, nat, g.regions[c.reg].ctrl)) seen.set(c.reg, (seen.get(c.reg) ?? 0) + 1);
    return [...seen].map(([id, n]) => ({ id, n, s: couldStand(g, nat, id) })).filter((x) => x.s.there + Math.min(x.s.near, x.s.room) > 0)
      .map((x) => ({ ...x, front: g.regions[x.id].nb.some((j) => atWar(g, me, fieldCtrl(g, g.regions[j]))) || g.regions[x.id].port }))
      .sort((a, b) => Number(b.front) - Number(a.front) || b.n - a.n || a.id - b.id).slice(0, most).map((x) => x.id);
  }
  return [];
}
/** Ground of a country's own that an enemy it shares with the player could take from it: more of him beside it than of its own side there. As that country sees the front. */
export interface Threat { at: number; enemy: string; ratio: number }
const threats = new WeakMap<Reading, Threat[]>();
export function threatsTo(g: Game, nat: string): Threat[] {
  const R = readingOf(g, nat), had = threats.get(R);
  if (had) return had;
  const foes = nat === g.human ? g.nations[nat].atWar.filter((e) => g.nations[e]?.alive) : foesWith(g, nat);
  const seen = new Map<number, { nat: string; w: number }[]>();
  for (const a of armiesSeen(g, nat)) if (!a.mine && foes.includes(a.nat)) seen.set(a.reg, [...(seen.get(a.reg) ?? []), { nat: a.nat, w: a.divs ?? (a.est ? (a.est.lo + a.est.hi) / 2 : a.corps * 3) }]);
  const out: (Threat & { v: number })[] = [];
  for (const r of g.regions) {
    if (r.ctrl !== nat) continue;
    let his = 0, top = 0, enemy = '';
    for (const j of r.nb) for (const a of seen.get(j) ?? []) { his += a.w; if (a.w > top) { top = a.w; enemy = a.nat; } }
    if (!enemy) continue;
    const ours = r.units.reduce((s, c) => (!c.dead && allied(g, nat, c.nat) ? s + c.divs * c.str : s), 0), ratio = his / (ours + 1);
    if (ratio >= M.threat.from) out.push({ at: r.id, enemy, ratio, v: worthTo(g, nat, r) * Math.min(M.threat.most, ratio) });
  }
  out.sort((a, b) => b.v - a.v || a.at - b.at);
  const list = out.map(({ at: id, enemy, ratio }) => ({ at: id, enemy, ratio }));
  threats.set(R, list);
  return list;
}

/** Whether an ally's staff would make an attack on a place at any price, and the places it would. */
export const wouldStrike = (g: Game, nat: string, most = 4): number[] =>
  placesFor(g, nat, 'strike', most).filter((id) => !weigh(g, nat, [{ kind: 'strike', at: id, enemy: fieldCtrl(g, g.regions[id]), by: soonest(g, nat) }], []).stop);
/** How many corps of the player's could stand at a friend's place: by land from three marches off, or over the sea where a lane is open and he has ships. */
export function canBring(g: Game, id: number): number {
  const me = g.human!, c = couldStand(g, me, id), land = c.there + Math.min(c.near, c.room);
  if (land > 0) return Math.min(land, M.stand.bring);
  const r = g.regions[id], spare = g.corps.filter((x) => x.nat === me && !x.dead && x.kind !== 'fort' && !KIND[x.kind].mobile).length;
  return r.ctrl !== me && g.nations[me].sealift > 0 && spare >= 6 && wayOpen(g, me, r.ctrl) ? Math.min(2, M.stand.bring) : 0;
}

/** The enemies an ally could be asked to keep busy: those a good part of whose army stands against its own. */
export const busyFoes = (g: Game, nat: string): string[] => foesWith(g, nat).filter((e) => {
  const R = readingOf(g, nat);
  return (facing(g, nat, e) >= M.busyFrom || (!!R.wish && fieldCtrl(g, R.wish.target) === e)) && R.blows.some((b) => b.front.enemies.includes(e));
});

/** The places the player could promise to attack: those his own staff gives a fair chance by land, and the shores his armies could sail for from where they stand. */
export function placesOfMine(g: Game): number[] {
  const me = g.human!, out = new Map<number, number>();
  for (const b of readingOf(g, me).blows) if (b.odds >= 1) out.set(b.target.id, Math.max(out.get(b.target.id) ?? 0, b.odds));
  for (const id of shoresOfMine(g)) if (!out.has(id)) out.set(id, 1);
  return [...out].sort((a, b) => b[1] - a[1] || a[0] - b[0]).map((x) => x[0]);
}
const shoresOf = new WeakMap<Reading, Map<number, number>>();
function shoresOfMine(g: Game): number[] { return [...quaysOfMine(g).keys()]; }
/** The shores his armies could sail for from where they stand, lowest number first, each with the quay a force of his would sail from. */
function quaysOfMine(g: Game): Map<number, number> {
  const me = g.human!, R = readingOf(g, me), had = shoresOf.get(R);
  if (had) return had;
  const out = new Map<number, number>();
  let left = g.nations[me].sealift > 0 ? g.regions.filter((r) => r.seas.length > 0 && atWar(g, me, fieldCtrl(g, r))) : [];
  // (From the few quays with the most troops, one army a sea.)
  const seen = new Set<string>(), foot = (r: Region): Corps[] => r.units.filter((c) => c.nat === me && !c.dead && c.kind !== 'fort');
  const quays = g.regions.filter((r) => r.port && r.seas.length > 0 && foot(r).length >= 2).sort((a, b) => foot(b).length - foot(a).length || a.id - b.id);
  for (const q of quays) {
    const sea = q.seas.join();
    if (!left.length || seen.size >= M.quays) break;
    if (seen.has(sea)) continue;
    seen.add(sea);
    const cs = foot(q).slice(0, 2);
    left = left.filter((t) => { if (whyNotLand(g, cs, t) !== null) return true; out.set(t.id, q.id); return false; });
  }
  const sorted = new Map([...out].sort((a, b) => a[0] - b[0]));
  shoresOf.set(R, sorted);
  return sorted;
}

/** His own staff's reading of a landing: the chance to take the beach, and how it would call the three months after ('lost': it would not expect the force to be still ashore). */
export interface LandingRead { take: number; after: 'holds' | 'even' | 'lost' | null; corps: number }
const landReads = new WeakMap<Reading, Map<number, LandingRead | null>>();
/**
 * What the player's own staff makes of a landing at a shore by the force he has on its quay: the two figures of his
 * landing card (the bridge's landingCard), on what his side knows. The force is the strongest corps on that quay that
 * have not moved, as many as may sail. Null where no force of his could sail for it today.
 *
 * (The newcomer's playtest, 26 December 2026.) An ally asked America to "land on the Riviera in February" while the
 * card for that landing said "This landing will fail", odds of 0.3 to 1, and "within three months the enemy can bring
 * about 37 divisions ... you would have about 4". The letter said nothing of it, and a yes cost him three corps or
 * his word. Now an ally asks for no landing his staff would not give a fair chance (`fairLanding`), as it asks for no
 * attack by land his staff calls hopeless, and the letter's AGREE says the staff's figure (`staffOn`).
 */
export function landingRead(g: Game, shore: number): LandingRead | null {
  const me = g.human!, R = readingOf(g, me), q = quaysOfMine(g).get(shore);
  if (q === undefined) return null;
  let reads = landReads.get(R);
  if (!reads) landReads.set(R, reads = new Map());
  const had = reads.get(shore);
  if (had !== undefined) return had;
  const t = g.regions[shore], foot = g.regions[q].units.filter((c) => c.nat === me && !c.dead && c.kind !== 'fort');
  const fresh = foot.filter((c) => c.town === undefined && c.ap >= Math.min(4, c.apMax)).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id);
  let cs: Corps[] | null = null;
  for (let k = Math.min(fresh.length, STACK); k >= 2 && !cs; k--) if (whyNotLand(g, fresh.slice(0, k), t) === null) cs = fresh.slice(0, k);
  cs ??= foot.slice(0, 2);
  const p = planLanding(g, cs, t);
  let read: LandingRead | null = null;
  if (!p.why) {
    // (The fight for the beach is fought by the corps as the crossing leaves them: the card's own count.)
    const worn = p.defended && !!p.assess && !p.air && !p.surprise && p.risk > 0;
    const fought = !p.defended || !p.assess ? null : worn ? assess(g, afterCrossing(cs, p.risk), t, landingOpts(g, cs, t)) : p.assess;
    read = { take: fought ? chanceOn(fought.odds, fought.dice) : 1, after: ashoreSays(g, cs, t, me, ghostsOf(g, me))?.tone ?? null, corps: cs.length };
  }
  reads.set(shore, read);
  return read;
}
/** A landing his own staff would give a fair chance: the beach more likely taken than not by 'fair', and the force not expected to be gone three months on. */
export const fairLanding = (g: Game, shore: number): boolean => { const L = landingRead(g, shore); return !!L && L.take >= M.land.fair && L.after !== 'lost'; };

// ---- Landings from the sea ----------------------------------------------------------------------------------------------
//
// Asked for only while second fronts go by the map (secondfront.ts, behind its own switch): there a promise keeps the
// staff's plan alive, and its landing force stands at a quay to be seen. A landing is promised against an enemy and not at
// a beach, and not for a month: the staff sails the month every one of its own tests passes. So an ally promises one only
// while its force stands ready, for the half year to come.

/** How an ally's landing against an enemy stands, as its staff noted at its last move; its army at home before the one overseas, one that stands ready before one that does not. */
export function landingOf(g: Game, nat: string, e: string): (SeaWord & { slot: number }) | null {
  const S = landingsOn(g) ? g.council?.sea : undefined;
  if (!S) return null;
  const all = [nat, `${nat}:o`].map((k, slot) => (S[k] && S[k].foe === e && S[k].turn >= g.turn - 1 ? { ...S[k], slot } : null)).filter((x): x is SeaWord & { slot: number } => !!x);
  return all.find((x) => ready(x)) ?? all[0] ?? null;
}
const ready = (x: SeaWord): boolean => x.ashore === undefined && x.have >= x.need;
/** The enemies an ally has a landing in hand against. */
export const landFoes = (g: Game, nat: string): string[] => (landingsOn(g) ? foesWith(g, nat).filter((e) => landingOf(g, nat, e)) : []);
/** The shore an ally's staff has its eye on for a landing, where its force stands ready; its beach may be another by the day it sails. */
export function aimOf(g: Game, nat: string, e: string): Region | null {
  const s = landingOf(g, nat, e), r = s && ready(s) ? g.regions[(g.flags[`st:aim:${nat}${s.slot ? ':o' : ''}`] ?? 0) - 1] : undefined;
  return r && fieldCtrl(g, r) === e ? r : null;
}
/** The enemy's shore that would be worth most to it, where its staff has none in its eye yet. */
const shoreWorth = (g: Game, nat: string, e: string): number => { const r = aimOf(g, nat, e); return r ? worthTo(g, nat, r) : M.worth.base + M.worth.vp; };
/** A landing as an ask. */
export const landAsk = (g: Game, enemy: string): PledgeTerm => ({ kind: 'land', enemy, by: g.turn + M.land.months });
// In the Pacific a staff has no enemy's coast before it but a list of shores, and lands on the richest it can reach (ai.ts
// hop). So there a landing is promised at one shore, and only at one the ally's staff had a force for at its last move. That
// force has not sailed for a reason (the sea, the sky, the ships), and the ally says which: often the player can clear it.
// Where the enemy's fleet shuts the way, or his fighters hold the beach, it promises nothing yet: it says what has to go first.
// (Such landings, promised all the same in short replays of whole wars, came once in twenty.)

/** How a shore of the Pacific stood to an ally's staff at its last move: the force that could sail for it, and what kept it. Null: it had none in reach. */
export function shoreNow(g: Game, nat: string, id: number): ShoreWord | null {
  const S = meetingOn(g) ? g.council?.shores?.[nat] : undefined;
  return S && S.turn >= g.turn - 1 ? S.at[id] ?? null : null;
}
/** True while a shore is shut to an ally's troopships, by the enemy's fleet or by his fighters. */
export const shutOff = (s: ShoreWord): boolean => s.no === 'sea' || s.no === 'air';
/** The Pacific's shores an ally could be asked to land on: those not shut to its ships before the others, and those it wants most first. */
export function shoresFor(g: Game, nat: string, most = 99): number[] {
  const S = meetingOn(g) ? g.council?.shores?.[nat] : undefined;
  if (!S || S.turn < g.turn - 1) return [];
  const foes = foesWith(g, nat), worth = (id: number): number => worthTo(g, nat, g.regions[id]);
  return Object.keys(S.at).map(Number).filter((id) => foes.includes(fieldCtrl(g, g.regions[id]))).sort((a, b) => Number(shutOff(S.at[a])) - Number(shutOff(S.at[b])) || worth(b) - worth(a) || a - b).slice(0, most);
}
/** A landing at one shore, as an ask. */
export const shoreAsk = (g: Game, id: number): PledgeTerm => ({ kind: 'land', at: id, enemy: fieldCtrl(g, g.regions[id]), by: g.turn + M.land.months });
/** What keeps an ally's force from a shore, in its own words. */
export function keepsFrom(g: Game, s: ShoreWord): string {
  const sea = s.zone === undefined ? undefined : g.seas[s.zone]?.name;
  switch (s.no) {
    case 'lift': return 'My ships are out with other troops this month.';
    case 'sea': return sea ? `Their fleet shuts ${seaWhat(sea)}.` : 'Their fleet shuts the way there.';
    case 'air': return 'Their fighters hold the sky over the beach.';
    case 'risk': return `The crossing is too dangerous yet${sea ? `, above all ${seaWhere(sea)}` : ''}: ${s.risk ?? 0} in 100 that my ships are caught.`;
    case 'cut': return 'They could close the sea behind my men, and starve them out.';
    case 'guard': return 'My men there guard an island we took. They stay until others relieve them.';
    default: return 'My staff has not found its day yet.';
  }
}
/** What kept an ally's landing force in its harbour at its last move, in its own words; null where nothing does. */
export function keepsAshore(g: Game, s: SeaWord): string | null {
  const F = The(g, s.foe), F1 = The(g, s.foe, true);
  switch (s.no) {
    case 'strength': return `I could get ashore, but not hold a beach against the troops ${F} would send.`;
    case 'army near': return `${F1} keeps an army close behind the beaches.`;
    case 'odds': return 'The beaches are too well guarded.';
    case 'sea behind': return `${F1} could close the sea behind my men, and starve them out.`;
    case 'risk': case 'cannot': return 'The crossing is too dangerous for my ships as yet.';
    case 'ships': return 'I have the men, but not the ships to carry them.';
    case 'build-up': return 'Too few of my troops have crossed the ocean yet.';
    case 'reach': return `${F1} bars every way to a beach just now, by sea or from the air.`;
    case 'dial': case 'shut': case 'guest': return `My staff sees no opening against ${F} yet.`;
    default: return s.rest !== undefined && s.rest > g.turn + 1 ? `My ships are back from a landing, and sail again in ${monthName(s.rest)}.` : null;
  }
}
/** The kind of trouble that is: troops on the shore, or the sea. */
const byTroops = (s: SeaWord): boolean => s.no === 'strength' || s.no === 'army near' || s.no === 'odds';
const bySea = (s: SeaWord): boolean => s.no === 'reach' || s.no === 'sea behind' || s.no === 'risk' || s.no === 'cannot' || s.no === 'ships';
/** Whom an ally's landing force gathers against now, as its staff last noted. */
const turnedTo = (g: Game, nat: string): string | undefined => [nat, `${nat}:o`].map((k) => g.council?.sea?.[k]).find((x) => x && x.turn >= g.turn - 1)?.foe;
/** How a landing an ally has promised stands today, in a line for the book of promises. */
export function landingNow(g: Game, v: Pledge): string {
  if (v.met) return v.lost ? `It landed at ${at(g, v.at!)}, and was thrown back.` : `It landed at ${at(g, v.at!)}.`;
  if (v.named) { const w = shoreNow(g, v.by, v.at!); return w ? `${w.n} corps ${w.no === 'guard' ? 'could sail for it from' : w.n === 1 ? 'stands ready at' : 'stand ready at'} ${at(g, w.quay)}. It says: "${keepsFrom(g, w)}"` : 'It has no force within reach of it just now.'; }
  const s = landingOf(g, v.by, v.enemy!);
  if (!s) { const e = turnedTo(g, v.by); return e ? `Its landing force has turned on ${The(g, e)}.` : 'Its landing force has gone from the coast.'; }
  if (s.ashore !== undefined) return `Its men are ashore at ${at(g, s.ashore)}.`;
  if (!ready(s)) return `${s.have} of ${s.need} corps stand at ${at(g, s.quay)}.`;
  const why = keepsAshore(g, s), r = aimOf(g, v.by, v.enemy!);
  return `Its force stands ready at ${at(g, s.quay)}. ${why ? `It says: "${why}"` : r ? `Its staff looks at ${at(g, r.id)}.` : 'It waits for its day.'}`;
}

// ---- Goods ------------------------------------------------------------------------------------------------------------

export type Good = 'oil' | 'sup' | 'pp';
/** Goods as the player reads them: money in the treasury's own figures. */
export const goodsWords = (good: Good, amt: number): string => (good === 'pp' ? `${Math.round(amt * BUDGET.scale).toLocaleString('en-US')} in money` : `${Math.round(amt)} ${good === 'oil' ? 'oil' : 'supplies'}`);
/** What a country can send a month without going short: a part of its money's income, or what its stores gain and a slice of what they hold. */
export function canSend(g: Game, nat: string, good: Good): number {
  const n = g.nations[nat];
  if (good === 'pp') return n.pp <= 0 ? 0 : Math.max(0, Math.min(n.pp, payOf(g, nat) * 0.35));
  if (!keepsStores(g, nat)) return 0;
  const b = storesNow(g, nat)[good];
  return Math.max(0, Math.min(b.stock, b.net + Math.max(0, b.stock - 3 * needOf(g, nat, good)) / 6));
}
/**
 * True where a good is of any use to a country: money to all, oil and supplies only to one that keeps stocks of them
 * (resources.ts keepsStores: the great powers). Sent to any other they went nowhere. The small dealers' wars of 26 December
 * 2026: a pretend Greece asked the Soviet Union for 40 supplies a month against a favor, got its yes, had nothing from it,
 * and paid the favor back in money.
 */
export const usesGood = (g: Game, nat: string, good: Good): boolean => good === 'pp' || keepsStores(g, nat);
/** Up to three round amounts that fit what a country can send, the smallest first: about a quarter of it, half, and nearly all. */
const ROUND = [40, 30, 20, 15, 10, 8, 5, 4, 3, 2, 1];
export function amounts(g: Game, nat: string, good: Good): number[] {
  const most = canSend(g, nat, good), nice = (x: number): number => ROUND.find((n) => n <= x + 1e-6) ?? 0;
  return [...new Set([nice(most / 4), nice(most / 2), nice(most)])].filter((n) => n > 0);
}
/** How badly a country wants a good, 0 to 1. */
function thirst(g: Game, nat: string, good: Good): number {
  if (good === 'pp') return clamp(1.1 - g.nations[nat].pp / Math.max(1, payOf(g, nat) * 2), 0.45, 1);
  if (!keepsStores(g, nat)) return 0;
  const b = storesNow(g, nat)[good], need = Math.max(1, needOf(g, nat, good));
  return clamp(1 - (b.stock + Math.min(0, b.net) * 3) / (need * M.goods.safe), M.goods.full, 1);
}
/** What goods are worth to a country, a month's amount for so many months. */
export function goodsWorth(g: Game, nat: string, good: Good, amt: number, months: number): number {
  if (good === 'pp') return (amt * months / Math.max(4, payOf(g, nat))) * M.goods.pp * thirst(g, nat, 'pp');
  if (!keepsStores(g, nat)) return 0;
  return (amt * months / Math.max(3, needOf(g, nat, good))) * M.goods.stock * thirst(g, nat, good);
}

// ---- The scale -----------------------------------------------------------------------------------------------------------

/** One weight on an ally's scale: what it is, how much, and the ally's own words where it is the reason for an answer. */
export interface Weight { t: string; v: number; say: string }
export interface Weighed {
  gets: Weight[];
  gives: Weight[];
  sum: number;
  /** Why it cannot be done at all, in the ally's words; and a month it could be done in, where only the month is wrong. */
  stop: string | null;
  by?: number;
  /** The odds its staff gives an attack that was asked, against those it asks for. */
  odds?: number;
  need?: number;
  going?: boolean;
  /** A war its own staff is about to go into in any case (joinwar.ts). */
  soon?: boolean;
  /** What was asked: an attack, a landing, troops at a place, goods, or a war (joinwar.ts: there `odds` are its free divisions for each it would meet). */
  what?: 'attack' | 'landing' | 'troops' | 'goods' | 'war';
  /** A landing: how its force stands; at a named shore of the Pacific, how that shore stands to it. */
  sea?: SeaWord;
  shore?: ShoreWord;
  /** `stop` is a "not yet": it would, once the enemy's ships or fighters are out of the way. */
  later?: 1;
}

/** How far the player's word is good with an ally: 1 with no history. */
export function faithIn(g: Game, nat: string): number {
  const [k, b] = mineTo(g, nat), F = M.faith;
  // (What he did to others counts too, where countries remember it: goodname.ts. 1 with that switch off.)
  return clamp((1 + F.kept * k - F.broken * b) * nameFaith(g, nat), F.least, F.most);
}

/** The attack an ally would make on a place, by its best front for it. */
export const blowAt = (g: Game, nat: string, id: number): Blow | null =>
  readingOf(g, nat).blows.filter((b) => b.target.id === id).sort((a, b) => chanceOf(g, nat, b) - chanceOf(g, nat, a) || b.odds - a.odds)[0] ?? null;
const blowOn = (g: Game, nat: string, e: string): Blow | null =>
  readingOf(g, nat).blows.filter((b) => b.front.enemies.includes(e)).sort((a, b) => Number(b.on && gainAt(g, nat, b) > 0) - Number(a.on && gainAt(g, nat, a) > 0) || gainAt(g, nat, b) - gainAt(g, nat, a) || b.odds - a.odds)[0] ?? null;

/**
 * Why an ally will not go for a place whose holder it is not at war with, by who holds it now. (The dealer's wars of 26
 * December 2026: America wrote that it would land at Paramushiro, the Soviet Union took the island that month, and the
 * answer to his yes read "I am not at war with whoever holds Paramushiro".)
 */
const noWarAt = (g: Game, nat: string, foe: string, where: string): string =>
  (foe === nat ? `I hold ${where} already.`
    : foe === g.human ? `You hold ${where} yourself.`
      : g.nations[foe]?.alive && allied(g, nat, foe) ? `${The(g, foe, true)} holds ${where} now, and it is my ally.`
        : `I am not at war with whoever holds ${where}.`);

function askedAttack(g: Game, nat: string, x: PledgeTerm, out: Weighed, running: boolean): void {
  const R = readingOf(g, nat), C = M.cost, busy = x.kind === 'busy';
  const foe = x.enemy ?? (x.at !== undefined ? fieldCtrl(g, g.regions[x.at]) : '');
  const where = x.at !== undefined ? at(g, x.at) : '';
  if (!g.nations[foe]?.alive || !atWar(g, nat, foe)) { out.stop = where ? noWarAt(g, nat, foe, where) : 'I am not at war with that country.'; return; }
  const b = busy ? blowOn(g, nat, foe) : blowAt(g, nat, x.at!);
  if (!b) { out.stop = busy ? `None of my armies stands against ${The(g, foe)}.` : `${where[0].toUpperCase()}${where.slice(1)} is out of my army's reach.`; return; }
  const A = asksAt(g, nat, b), ch = chanceOf(g, nat, b), place = at(g, b.target.id);
  out.odds = b.odds; out.need = A.local; out.going = b.on;
  const op = gathering(g, nat);
  if (op && b.where === '') { out.stop = `My army is spoken for. It is gathering for ${op.replace(/^(The|A|An) /, (m) => m.toLowerCase())}.`; return; }
  if (!b.on && b.near < A.strength * 0.8) { out.stop = `${The(g, foe, true)} is too strong for me on that front. I can hold there, but not attack.`; return; }
  if (!running && b.odds < A.local * (b.on ? M.chance.going : M.chance.least)) { out.stop = `My staff gives an attack on ${place} ${odds1(b.odds)} to 1. I do not go for less than ${odds1(A.local)}.`; return; }
  if (ch <= 0) { out.stop = `My staff gives an attack on ${place} ${odds1(b.odds)} to 1. It would be a slaughter.`; return; }
  const run = !running && !b.on ? effortsOf(g, nat).find((e) => e.won > 0 && e.target !== b.target.id && g.turn <= e.to) : undefined;
  if (run && x.by !== undefined && x.by < run.to + 2) { out.by = run.to + 2; out.stop = `I am winning ground towards ${at(g, run.first)}. Not before ${monthName(out.by)}.`; return; }
  const k = (busy ? C.busy : 1) * (b.on ? C.going : 1);
  const v = worthTo(g, nat, b.target) * ch * (busy ? 0.8 : 1);
  out.gets.push({ t: `${place[0].toUpperCase()}${place.slice(1)} for itself`, v, say: `I want ${place} myself.` });
  const push = facing(g, nat, foe);
  if (push > 0.1) out.gets.push({ t: `Pushes ${The(g, foe)} back from its own line`, v: push * 1.5, say: `It pushes ${The(g, foe)} back from my line.` });
  out.gives.push({ t: b.on ? `Its offensive there is on already` : `Men and guns for an attack`, v: (C.blood + C.share * Math.min(1, C.force / Math.max(1, R.corps))) * k, say: b.on ? 'I am attacking there already.' : `An attack ${busy ? 'there' : `on ${place}`} will cost me dear.` });
  if (b.odds < A.local) out.gives.push({ t: `Thin odds: ${odds1(b.odds)} to 1`, v: ((A.local - b.odds) / A.local) * C.thin * (b.on ? 0.5 : 1), say: `My staff gives ${place} ${odds1(b.odds)} to 1, and I want ${odds1(A.local)}.` });
  const own = g.regions[b.target.id].owner === nat ? 0.3 : 1;
  if (R.fear > 0.05) out.gives.push({ t: 'Fewer troops to guard its own land', v: R.fear * C.fear * own * (b.on ? 0.4 : 1), say: 'The enemy stands on my own land. I need my men there.' });
  const W = R.wish;
  if (W && !b.on && W.target.id !== b.target.id) {
    const miss = (gainAt(g, nat, W) - v) * C.wish;
    if (miss > 0.2) out.gives.push({ t: `Gives up ${at(g, W.target.id)}, which it wants more`, v: miss, say: `I would sooner go for ${at(g, W.target.id)}.` });
  }
}

/** A landing at one shore of the Pacific. */
function askedShore(g: Game, nat: string, x: PledgeTerm, out: Weighed, running: boolean): void {
  const R = readingOf(g, nat), S = M.shore, r = g.regions[x.at!], where = at(g, r.id), foe = fieldCtrl(g, r), s = shoreNow(g, nat, r.id);
  if (!g.nations[foe]?.alive || !atWar(g, nat, foe)) { out.stop = noWarAt(g, nat, foe, where); return; }
  if (!running && !s) { out.stop = !r.seas.length ? `${where[0].toUpperCase()}${where.slice(1)} has no shore to land on.` : blowAt(g, nat, r.id) ? 'My army can march there. Ask me to attack it.' : `I have no force within reach of ${where} that could take it.`; return; }
  if (s) out.shore = s;
  const v = worthTo(g, nat, r) * S.worth, push = facing(g, nat, foe);
  out.gets.push({ t: r.owner === nat ? `${where[0].toUpperCase()}${where.slice(1)}, its own land` : `${where[0].toUpperCase()}${where.slice(1)} for itself`, v, say: r.owner === nat ? `${where[0].toUpperCase()}${where.slice(1)} is ours. I want it back.` : `I want ${where} myself.` });
  // (One of the few its staff has its eye on: it sells what it would do anyway.)
  if (hopAims(g, nat).some((a) => a.to.id === r.id)) out.gets.push({ t: 'Its staff means to land there anyway', v: M.land.plan, say: 'My staff has been planning it.' });
  if (push > 0.1) out.gets.push({ t: `Pushes ${The(g, foe)} back from its own line`, v: push * 1.5, say: `It draws ${The(g, foe)} off my own line.` });
  out.gives.push({ t: 'Men lost on the beaches', v: S.blood + S.share * Math.min(1, (s?.n ?? 1) / Math.max(1, R.corps)), say: 'A landing costs more men than any battle on land.' });
  if (s && !running && s.no !== 'lift' && s.no !== 'guard' && s.no !== 'other') out.gives.push({ t: s.no === 'air' ? 'Enemy fighters over the beach' : s.no === 'cut' ? 'It could be cut off there' : 'A dangerous crossing', v: S.trouble, say: keepsFrom(g, s) });
  if (R.fear > 0.05) out.gives.push({ t: 'Fewer troops to guard its own land', v: R.fear * M.cost.fear, say: 'The enemy stands on my own land. I need my men there.' });
  const W = running ? undefined : shoresFor(g, nat, 1)[0];
  if (W !== undefined && W !== r.id) {
    const miss = (worthTo(g, nat, g.regions[W]) * S.worth - v) * S.wish;
    if (miss > 0.2) out.gives.push({ t: `Gives up ${at(g, W)}, which it wants more`, v: miss, say: `I would sooner go for ${at(g, W)}.` });
  }
  // (Told while the shore was promised, and read once more after that promise has ended.)
  if (s && !running && s.no === 'guard') { out.later = 1; out.stop = `My men at ${at(g, s.quay)} guard an island we took. Ask me again once others have relieved them.`; }
  if (s && !running && shutOff(s)) {
    out.later = 1;
    out.stop = `${s.no === 'air' ? `Their fighters hold the sky over ${where}. Win it` : `${keepsFrom(g, s)} Drive it off`}, and ask me again: ${s.n} corps of mine ${s.n === 1 ? 'lies' : 'lie'} ready at ${at(g, s.quay)}.`;
  }
}

function askedLanding(g: Game, nat: string, x: PledgeTerm, out: Weighed, running: boolean): void {
  const R = readingOf(g, nat), L = M.land, foe = x.enemy ?? '', s = landingOf(g, nat, foe);
  if (!g.nations[foe]?.alive || !atWar(g, nat, foe)) { out.stop = 'I am not at war with that country.'; return; }
  if (!running) {
    if (!s) { out.stop = `I have no landing force that could sail against ${The(g, foe)}.`; return; }
    if (s.ashore !== undefined) { out.stop = `My men are ashore at ${at(g, s.ashore)} already. They need every ship I have.`; return; }
    if (!ready(s)) { out.stop = `My landing force is not together yet: ${s.have || 'none'} of the ${s.need} corps it takes ${s.have === 1 ? 'stands' : 'stand'} at ${at(g, s.quay)}. Ask me again later.`; return; }
    if (s.no === 'ships') { out.stop = keepsAshore(g, s); return; }
  }
  if (s) out.sea = s;
  const aim = aimOf(g, nat, foe), push = facing(g, nat, foe), age = planAge(g, nat, foe);
  out.gets.push({ t: aim ? `${at(g, aim.id)[0].toUpperCase()}${at(g, aim.id).slice(1)}, or a beach like it` : `A foothold on ground ${The(g, foe)} holds`, v: shoreWorth(g, nat, foe) * L.worth, say: aim ? `My staff has its eye on ${at(g, aim.id)}.` : 'It is time we went over the water.' });
  // (A staff that has seen its opening by itself means to go: it sells what it would do anyway. A promise keeps the plan alive as well.)
  if (age > 0) out.gets.push({ t: 'Its staff means to land there anyway', v: L.plan, say: 'My staff has been planning it.' });
  if (push > 0.1) out.gets.push({ t: `Pushes ${The(g, foe)} back from its own line`, v: push * 1.5, say: `It draws ${The(g, foe)} off my own line.` });
  out.gives.push({ t: 'Men lost on the beaches', v: L.blood + L.share * Math.min(1, (s?.need ?? L.force) / Math.max(1, R.corps)), say: 'A landing costs more men than any battle on land.' });
  if (s && !running && (byTroops(s) || bySea(s))) out.gives.push({ t: byTroops(s) ? 'Strong troops behind the beaches' : 'A dangerous crossing', v: byTroops(s) ? L.troops : L.sea, say: keepsAshore(g, s) ?? '' });
  if (R.fear > 0.05) out.gives.push({ t: 'Fewer troops to guard its own land', v: R.fear * M.cost.fear, say: 'The enemy stands on my own land. I need my men there.' });
}

function askedTroops(g: Game, nat: string, x: PledgeTerm, out: Weighed, running: boolean): void {
  const R = readingOf(g, nat), S = M.stand, r = g.regions[x.at!], n = x.n ?? 1, where = at(g, r.id), lend = x.kind === 'lend';
  // (A town of its own with the enemy all round it is not the enemy's yet, and the map shows its flag there.)
  if (!allied(g, nat, fieldCtrl(g, r))) { out.stop = allied(g, nat, r.ctrl) ? `The enemy has closed in on ${where}. No more troops can get in.` : `The enemy holds ${where}.`; return; }
  const c = couldStand(g, nat, r.id), most = mostAt(g, nat, r.id, lend ? 'lend' : 'hold');
  if (!running && most < n) { out.stop = c.room < c.near && c.there + c.room < n ? `There is no room at ${where} for ${n} corps of mine.` : most ? `I can bring ${most} corps to ${where} at the most.` : `None of my corps can reach ${where} by land.`; return; }
  const bring = Math.max(0, n - c.there);
  out.gives.push({ t: `${n} corps ${lend ? 'beside your army' : 'tied to one place'}`, v: (n / Math.max(1, R.corps)) * (lend ? S.lend : S.hold) + bring * S.far, say: n === 1 ? 'I have few corps, and need every one.' : `${n} corps are a large part of my army.` });
  if (R.fear > 0.05) out.gives.push({ t: 'Fewer troops where the enemy is on its land', v: R.fear * S.fear * (lend ? 1 : 0.5), say: 'The enemy stands on my own land. I need my men there.' });
  const near = r.nb.some((j) => atWar(g, nat, fieldCtrl(g, g.regions[j])));
  if (r.ctrl === nat) out.gets.push({ t: `Keeps ${where} safe`, v: worthTo(g, nat, r) * (near ? 0.6 : 0.2), say: `I mean to keep ${where} anyway.` });
}

function askedGoods(g: Game, nat: string, x: PledgeTerm, out: Weighed, running = false): void {
  const me = g.human!, good = x.good!, amt = x.amt ?? 0, can = canSend(g, nat, good);
  // (A promise it has given is not gone back on for a treasury that stands a little lower this month: a pretend Soviet
  // Union promised Greece 200 in money a month and broke its word before the first payment, "I can spare 173 in money a
  // month at the most." It goes back on it where it can spare less than half; in between, the month's end sends what is
  // there, and a month missed is said and a second one is its broken word.)
  const most = running && can >= amt / 2 ? Math.max(can, amt) : can;
  if (!wayOpen(g, nat, me)) { out.stop = 'No road and no sea lane is open between us.'; return; }
  // (Nothing he could not use: the war table offers it no more, and whoever asks all the same is told why.)
  if (!usesGood(g, me, good)) { out.stop = `Your country keeps no stocks of ${good === 'oil' ? 'oil' : 'supplies'}, so mine would be of no use to you. Ask me for money.`; return; }
  if (amt > most + 1e-6) { out.stop = most >= 1 ? `I can spare ${goodsWords(good, most)} a month at the most.` : `I have no ${good === 'pp' ? 'money' : good === 'oil' ? 'oil' : 'supplies'} to spare.`; return; }
  out.gives.push({ t: `${goodsWords(good, amt)} a month`, v: M.goods.least + (amt / Math.max(1, good === 'pp' ? payOf(g, nat) : needOf(g, nat, good) + 1)) * (x.months ?? M.goods.months) * M.goods.give / 3, say: `I need my own ${good === 'pp' ? 'money' : good === 'oil' ? 'oil' : 'supplies'} for my own war.` });
}

/** What the player lays on the scale, as the ally weighs it; `asks`: what it is laid there for. */
export const offerWorth = (g: Game, nat: string, x: PledgeTerm, asks: PledgeTerm[] = []): number => offered(g, nat, x, asks).v;
/** With the row goodname: the month he leaves his alliance, once he has given notice (ownroad.ts). */
export const leavingIn = (g: Game): number | null => (nameOn(g) && g.human !== null ? g.goodname?.notice?.due ?? null : null);
/**
 * What a thing he offers is worth to an ally. Once he has given notice, what he would only do after he has gone is worth
 * nothing to it: a favor, pay for later, a place to hand over, an attack or troops for a month he is no longer there.
 * (The leavers' wars of 26 December 2026: a pretend America gave notice, bought the Soviet Union's attack on Dairen for a
 * favor the month after, and left two months later. The attack was made, and the favor fell away with the alliance.)
 */
function offered(g: Game, nat: string, x: PledgeTerm, asks: PledgeTerm[] = []): Weight {
  const w = offeredHere(g, nat, x, asks), out = leavingIn(g);
  return out !== null && allied(g, g.human!, nat) && afterHeGoes(g, x, out) ? { ...w, v: 0, say: goneWords(out) } : w;
}
/**
 * What he lays on the table that could not be held against him before he goes: a favor, ground, "that place is next", goods
 * paid on delivery, and a deed whose last month is the month he leaves or later (a landing is due by its month, anything
 * else has a month's grace: a promise is judged as a month closes, and he is gone as the next one opens).
 */
const afterHeGoes = (g: Game, x: PledgeTerm, out: number): boolean =>
  x.kind === 'goods' ? !!x.then : x.kind === 'favor' || x.kind === 'ground' || !!x.next || (x.kind === 'land' ? (x.by ?? g.turn + M.land.months) >= out : (x.by ?? g.turn + 1) + M.grace >= out);
/** The same of a promise in the book. Troops are bound by the month they are due in, and not at all once they stand there. */
const unbound = (x: Pledge, out: number): boolean =>
  x.kind === 'favor' || (x.kind === 'goods' ? !!x.then : x.kind === 'hold' || x.kind === 'lend' ? !x.met && x.first + M.grace >= out : x.last >= out);
const goneWords = (out: number): string => `You leave us in ${monthName(out)}. What you promise for later is worth nothing to me.`;
function offeredHere(g: Game, nat: string, x: PledgeTerm, asks: PledgeTerm[] = []): Weight {
  const f = faithIn(g, nat), where = x.at !== undefined ? at(g, x.at) : '';
  if (x.kind === 'goods') {
    const v = goodsWorth(g, nat, x.good!, x.amt!, x.months ?? M.goods.months) * (x.then ? M.goods.later * f : 1);
    return { t: `${goodsWords(x.good!, x.amt!)} a month from you`, v, say: v < 0.5 && x.good !== 'pp' ? `I have ${x.good === 'oil' ? 'oil' : 'supplies'} enough.` : 'That helps.' };
  }
  if (x.kind === 'strike' || x.kind === 'busy' || x.kind === 'land') {
    const foe = x.enemy ?? fieldCtrl(g, g.regions[x.at!]);
    // (Troops he ties down cannot stand behind its beaches.)
    const land = asks.find((y) => y.kind === 'land' && y.enemy === foe), beach = land ? (land.at === undefined ? M.land.tied : M.shore.tied) : 0;
    const mine = clamp((fieldArmy(g, g.human!) * 1.5) / Math.max(1, fieldArmy(g, foe)), 0.35, 1);
    const own = x.at === undefined ? 0 : g.regions[x.at].owner === nat ? worthTo(g, nat, g.regions[x.at]) * 0.6 : readingOf(g, nat).wish?.target.id === x.at ? worthTo(g, nat, g.regions[x.at]) * 0.4 : 0;
    // (Asked into a war, it weighs his attack on that enemy as it will then stand: two of them at him from two sides.)
    const beside = asks.some((y) => y.kind === 'war' && warOn(g, nat, y.enemy!).includes(foe));
    const v = atWar(g, nat, foe) || beside ? (facing(g, nat, foe) * M.relief * mine + own + beach + (beside ? M.war.beside : 0) + 0.4) * (x.next ? M.next : 1) * f : 0;
    return { t: x.next ? `Your word: ${where} is next` : where ? `Your attack on ${where}` : `Your attack on ${The(g, foe)}`, v, say: beside ? 'With you at him from the other side, I would risk it.' : land?.at !== undefined ? 'Your attack draws their ships and planes off me.' : beach > 1 ? 'Your attack keeps its army away from my beaches.' : 'Your attack takes weight off me.' };
  }
  if (x.kind === 'lend') {
    // (Troops of his beside its own: worth more the harder it is pressed.)
    const v = Math.min(M.stand.broughtMost, (x.n ?? 1) * (M.stand.brought + readingOf(g, nat).fear)) * f;
    return { t: `${x.n} corps of yours at ${where}`, v, say: `Your men beside mine at ${where}: that is what I need.` };
  }
  if (x.kind === 'ground') return { t: `Keeps ${where} once you take it`, v: worthTo(g, nat, g.regions[x.at!]) * M.ground * f, say: `${where} would be mine.` };
  return { t: 'You owe it a favor', v: M.favor * f, say: 'I will remember it.' };
}

/** An ally's whole reckoning of a bargain. `running`: one already shaken on, weighed again. */
export function weigh(g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[], o: { running?: boolean; sway?: number } = {}): Weighed {
  const out: Weighed = { gets: [], gives: [], sum: 0, stop: null };
  for (const x of asks) {
    out.what = x.kind === 'goods' ? 'goods' : x.kind === 'hold' || x.kind === 'lend' ? 'troops' : x.kind === 'land' ? 'landing' : x.kind === 'war' ? 'war' : 'attack';
    if (x.kind === 'land' && x.at !== undefined) askedShore(g, nat, x, out, !!o.running);
    else if (x.kind === 'land') askedLanding(g, nat, x, out, !!o.running);
    else if (x.kind === 'strike' || x.kind === 'busy') askedAttack(g, nat, x, out, !!o.running);
    else if (x.kind === 'hold' || x.kind === 'lend') askedTroops(g, nat, x, out, !!o.running);
    else if (x.kind === 'goods') askedGoods(g, nat, x, out, !!o.running);
    else if (x.kind === 'war') askedWar(g, nat, x, out, !!o.running);
    if (out.stop && !out.later) { out.sum = -99; return out; }
  }
  for (const x of offers) { const w = offered(g, nat, x, asks); if (w.v > 0.05) out.gets.push(w); }
  if (o.sway) (o.sway > 0 ? out.gets : out.gives).push({ t: o.sway > 0 ? 'You talked it round' : 'It does not like the plan', v: Math.abs(o.sway), say: o.sway > 0 ? 'You have a point.' : 'I do not like this plan.' });
  const loyal = (readingOf(g, nat).loyal - 0.5) * M.loyal, mood = o.running ? 0 : (monthly(g, nat, g.turn, 'council') - 0.5) * 2 * M.mood;
  const b = mineTo(g, nat)[1], grudge = Math.min(M.faith.worst, b * M.faith.grudge), heart = loyal + mood;
  if (heart > 0.05) out.gets.push({ t: 'It stands by its friends', v: heart, say: 'We are in this together.' });
  else if (heart < -0.05) out.gives.push({ t: 'It looks after itself first', v: -heart, say: 'I see too little in it for me.' });
  if (grudge) out.gives.push({ t: `You broke your word ${times(b)}`, v: grudge, say: `You broke your word to me ${times(b)}.` });
  out.sum = out.gets.reduce((s, w) => s + w.v, 0) - out.gives.reduce((s, w) => s + w.v, 0);
  // (Not yet, for what it would do once the way is open; one it would not do then either gets the plain no.)
  if (out.later) {
    if (out.sum < -M.price) { delete out.later; out.stop = heaviest(out.gives)?.say ?? out.stop; }
    out.sum = -99;
  }
  return out;
}

const heaviest = (ws: Weight[]): Weight | null => ws.reduce<Weight | null>((a, w) => (!a || w.v > a.v ? w : a), null);

// ---- The answer ------------------------------------------------------------------------------------------------------------

export type Trust = 'likely' | 'shaky' | 'doubt';
/** What has to change before a promised landing at a shore of the Pacific can sail, for the player to read: often he can do something about it. */
function clears(g: Game, s: ShoreWord): string {
  const sea = s.zone === undefined ? undefined : g.seas[s.zone]?.name;
  switch (s.no) {
    case 'lift': return 'Its ships are out with other troops. This landing comes first once they are back.';
    case 'sea': return `Enemy warships shut ${sea ? seaWhat(sea) : 'the way'}. It sails once they are beaten or gone.`;
    case 'air': return 'Enemy fighters hold the sky there. It sails once the sky is won.';
    case 'risk': return `The crossing is too dangerous yet${sea ? `, above all ${seaWhere(sea)}` : ''}. It sails once it is safer.`;
    case 'cut': return 'The enemy could cut its men off there. It sails once the sea behind them is safe.';
    case 'guard': return `Its men at ${at(g, s.quay)} guard an island they took. It sails once others relieve them.`;
    default: return 'Its force stands ready, but its staff has not found its day.';
  }
}
/** How far a promise can be trusted, from what the player can know, and why. */
export function trustIn(g: Game, nat: string, w: Weighed): { word: Trust; p: number; why: string } {
  const T = M.trust, [k, b] = wordOf(g, nat);
  const thin = w.odds !== undefined && w.need !== undefined && !w.soon ? Math.max(0, (w.need - w.odds) / w.need) : 0;
  // (Troops that stand still and goods that are in the depot are easier to promise than an attack. Played in whole wars: goods
  // came nearly always, troops in five cases of six.)
  // (Wars promised on fair numbers: the Soviet Union kept seven of eight. Italy, promising one at 0.7 of its own for each it would
  // meet, kept five of twenty-five; with its own staff ready for the war it kept 48 of 49.)
  // (Landings promised in eight wars of two to three and a half years: about half came within their half year, somewhat fewer where the sea or the beaches stood in the way.)
  const p = clamp(T.base + (w.what === 'goods' ? T.goods : w.what === 'troops' ? T.troops : w.what === 'war' ? T.war : w.what === 'landing' ? T.landing - (w.shore ? T.isle[w.shore.no === 'risk' && (w.shore.risk ?? 0) >= T.wild ? 'wild' : w.shore.no ?? 'other'] : w.sea && byTroops(w.sea) ? T.shore : w.sea && bySea(w.sea) ? T.sea : 0) : 0) + T.gain * w.sum + T.kept * Math.min(3, k) - T.broken * Math.min(3, b) - T.thin * thin + (w.going ? T.going : w.soon ? T.soon : 0), 0.05, 0.95);
  const word: Trust = p >= T.likely ? 'likely' : p >= T.shaky ? 'shaky' : 'doubt';
  const R = readingOf(g, nat), record = k || b ? `It ${recordWords(k, b)}.` : '';
  const why = w.what === 'landing' && w.shore ? (b > k ? record : clears(g, w.shore))
    : w.what === 'landing' && w.sea ? (b > k ? record : byTroops(w.sea) ? 'There are still too many troops behind the beaches. It sails only once there are fewer.' : bySea(w.sea) ? 'The sea is not safe enough yet. It sails only once it is.' : 'Its force stands ready. About half of such landings come within half a year.')
    : w.going ? 'It is attacking there already.'
    : w.soon ? 'Its own staff is ready for this war.'
    : word === 'likely' ? (w.sum >= 3 ? 'It needs this as badly as you do.' : record || 'It gains by it.')
      : b > k ? record
        : thin > 0.02 && w.what === 'war' ? 'The numbers are thin. If the enemy sends an army to that frontier, it will stay out.'
        : thin > 0.02 ? 'The odds are thin. If the enemy sends more troops there, it will not go.'
          : R.wish && w.gives.some((x) => x.t.startsWith('Gives up')) ? `It would still rather go for ${at(g, R.wish.target.id)}.`
            : w.what === 'goods' ? 'It has it to spare today. If its own stores run low, nothing comes.'
            : w.what === 'war' ? 'It gains little by it. If its own war goes badly, it will stay out of yours.'
            : R.fear > 0.3 ? 'The enemy is on its own land. It may need its army at home.'
              : 'It gains little by it. A better chance elsewhere could draw it away.';
  return { word, p, why };
}

export interface Answer {
  yes: boolean;
  /** The telegram, in the ally's own words. */
  words: string;
  weighed: Weighed;
  /** What it wants for a yes, where it names a price; and the month it would sooner have. */
  price: PledgeTerm[] | null;
  by?: number;
  trust: ReturnType<typeof trustIn>;
}

/** Why an ally takes no promise of a favor from the player now (goodname.ts: his credit with his allies), or null. Null with that switch off. */
export const favorStop = (g: Game, nat: string): string | null => {
  // (Nor from one who has said he is going: a favor is called in later, and there is no later.)
  const out = leavingIn(g);
  if (out !== null && allied(g, g.human!, nat)) return `You leave us in ${monthName(out)}. I take no favor owed from you now.`;
  return iouStop(g, nat, g.human ? openPledges(g, g.human).filter((v) => v.kind === 'favor').map((v) => v.to) : []);
};

/** True where an ally would send what it gives for this bargain only once it has seen the player do his part (goodname.ts: his word is not yet proven with it). Never with that switch off. */
// (And from one who has given notice, however good his word: he may be gone before his part is due.)
export const paysLater = (g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[]): boolean =>
  (!paysAhead(g, nat) || (leavingIn(g) !== null && allied(g, g.human!, nat))) && asks.some((x) => x.kind === 'goods') && offers.some((x) => x.kind !== 'favor' && x.kind !== 'goods');

/** What the player could lay on the scale for an ally besides his own attack, each with what it is worth to that ally. With `every`, in every round amount he could send. */
export function sweeteners(g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[], every = false): { term: PledgeTerm; worth: number; cost: number }[] {
  const me = g.human!, out: { term: PledgeTerm; worth: number; cost: number }[] = [];
  const open = wayOpen(g, me, nat);
  const add = (term: PledgeTerm, cost: number): void => { const worth = offered(g, nat, term, asks).v; if (worth >= 0.15) out.push({ term, worth, cost }); };
  if (open) for (const good of ['pp', 'oil', 'sup'] as Good[]) {
    // (Nobody sends money to be sent money.)
    if (asks.some((x) => x.good === good)) continue;
    const most = canSend(g, me, good);
    for (const amt of every ? ROUND.filter((n) => n <= most + 1e-6) : amounts(g, me, good)) add({ kind: 'goods', good, amt, months: M.goods.months }, (amt / Math.max(1, most)) * 2 + 0.4);
  }
  const mine = offers.find((x) => x.kind === 'strike' && !x.next);
  // (Those it is asked to go to war with, though it is at peace with them today.)
  const side = asks.flatMap((x) => (x.kind === 'war' ? warOn(g, nat, x.enemy!) : []));
  // (Ground of the enemy's, or its own: land of a friend that both of them came to free is not his to give.)
  const whose = mine?.at === undefined ? null : g.regions[mine.at].owner;
  if (mine?.at !== undefined && !g.regions[mine.at].cap && (whose === nat || atWar(g, nat, whose!) || side.includes(whose!))) add({ kind: 'ground', at: mine.at }, 3);
  // (The next place he goes for: of those he could, the one worth most to the ally.)
  if (!offers.some((x) => x.next)) {
    let next: { term: PledgeTerm; v: number } | null = null;
    for (const id of placesOfMine(g)) {
      const foe = fieldCtrl(g, g.regions[id]);
      if (g.regions[id].cap || asks.some((x) => x.at === id) || offers.some((x) => x.at === id) || !(atWar(g, nat, foe) || side.includes(foe))) continue;
      const term: PledgeTerm = { kind: 'strike', at: id, enemy: foe, next: 1, by: g.turn + M.nextIn }, v = offered(g, nat, term, asks).v + g.regions[id].vp * 0.01;
      if (!next || v > next.v + 1e-9) next = { term, v };
    }
    if (next) add(next.term, 2.2);
  }
  if (!openPledges(g, me).some((v) => v.kind === 'favor' && v.to === nat) && !favorStop(g, nat)) add({ kind: 'favor' }, 1.6);
  return out;
}

/** The least the player could add for a yes: one thing, or two where one is not enough. Null where nothing he has covers it. */
export function priceOf(g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[], sway = 0): PledgeTerm[] | null {
  const w = weigh(g, nat, asks, offers, { sway });
  if (w.stop || w.sum >= 0 || w.sum < -M.price) return null;
  // (A small country is content with little: a rich one's smallest offer would buy it three times over.)
  const S = sweeteners(g, nat, asks, offers, true).filter((s) => !offers.some((x) => x.kind === s.term.kind && x.good === s.term.good && x.kind !== 'strike'));
  const short = -w.sum, one = S.filter((s) => s.worth >= short).sort((a, b) => a.cost - b.cost)[0];
  if (one) return [one.term];
  let best: { terms: PledgeTerm[]; cost: number } | null = null;
  for (let i = 0; i < S.length; i++) for (let j = i + 1; j < S.length; j++) {
    const a = S[i], b = S[j];
    if ((a.term.kind === 'goods' && b.term.kind === 'goods' && a.term.good === b.term.good) || a.worth + b.worth < short) continue;
    if (!best || a.cost + b.cost < best.cost) best = { terms: [a.term, b.term], cost: a.cost + b.cost };
  }
  return best?.terms ?? null;
}

/** A term as a line of the bargain: what the ally does (`its`), or what the player does. */
export function termWords(g: Game, x: PledgeTerm, its = true, nat?: string): string {
  const where = x.at !== undefined ? at(g, x.at) : '', by = x.by !== undefined ? ` in ${monthName(x.by)}` : '', s = its ? 's' : '';
  switch (x.kind) {
    case 'strike': return x.next ? `${its ? 'Attacks' : 'Your word'}${its ? ` ${where}` : `: ${where} is next`}` : `Attack${s} ${where}${by}`;
    case 'busy': return `Attack${s} ${The(g, x.enemy!)}${by}, so its troops cannot leave`;
    case 'land': return where ? `Land${s} at ${where}${x.by !== undefined ? `, in ${monthName(x.by)} at the latest` : ''}` : `Land${s} by sea against ${The(g, x.enemy!)}${x.by !== undefined ? `, in ${monthName(x.by)} at the latest` : ''}`;
    case 'war': return `Declare${s} war on ${names(g, warOn(g, its ? nat ?? '' : g.human!, x.enemy!))}${by}`;
    case 'hold': return `Keep${s} ${x.n} corps at ${where}`;
    case 'lend': return `Bring${s} ${x.n} corps to ${where}`;
    case 'goods': return `Send${s} ${goodsWords(x.good!, x.amt!)} ${x.months === 1 ? 'for one month' : `a month for ${x.months ?? M.goods.months} months`}${x.then ? (its ? ', once you have done your part' : ', once it has done its part') : ''}`;
    case 'ground': return `${its ? 'Hands' : 'Hand'} over ${where} once taken`;
    default: return its ? 'Owes a favor' : 'You owe it a favor';
  }
}
const wants = (g: Game, x: PledgeTerm): string => (x.kind === 'goods' ? `you send ${goodsWords(x.good!, x.amt!)} a month`
  : x.kind === 'ground' ? `${at(g, x.at!)} is mine once you take it` : x.kind === 'strike' ? `you give me your word that ${at(g, x.at!)} is next` : 'you owe me a favor');
/** Goods of several kinds as one phrase: "2 oil and 8 supplies a month". */
export const goodsAMonth = (xs: PledgeTerm[]): string => `${list(xs.map((x) => goodsWords(x.good!, x.amt!)))} a month`;
/** A price in the ally's words. (A night's whole campaigns, 26 December 2026: "if you send 2 oil a month, and you send 8 supplies a month".) */
export function priceWords(g: Game, price: PledgeTerm[]): string {
  const goods = price.filter((x) => x.kind === 'goods'), out: string[] = [];
  for (const x of price) {
    if (x.kind !== 'goods') out.push(wants(g, x));
    else if (x === goods[0]) out.push(`you send ${goodsAMonth(goods)}`);
  }
  return out.join(', and ');
}

/** An ally's answer to an ask, the same moment. The same question in the same month has the same answer. */
export function answer(g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[] = [], sway = 0): Answer {
  const w = weigh(g, nat, asks, offers, { sway });
  const trust = trustIn(g, nat, w), ask = asks[0];
  const say = (words: string, x: Partial<Answer>): Answer => ({ yes: false, price: null, weighed: w, trust, ...x, words });
  const open = openPledges(g, nat);
  // (Landings by the name of the enemy go one at a time; those at a named shore stand each for itself.)
  const same = open.find((v) => v.kind === ask?.kind && (v.kind === 'land' ? (v.named ? v.at === ask.at : ask.at === undefined) : v.at === ask.at || ask.kind === 'busy'));
  if (same && same.kind === 'land' && !same.named && same.enemy !== ask.enemy) return say(`One landing at a time. I have promised you one against ${The(g, same.enemy!)}.`, {});
  if (same && same.kind === 'war' && same.enemy !== ask.enemy) return say(`One war at a time. I have promised you one against ${The(g, same.enemy!)}.`, {});
  if (same) return say(`You have my word on that already.`, {});
  if (open.length >= M.most) return say(`I have made you ${open.length} promises. Let me keep those first.`, {});
  const iou = offers.some((x) => x.kind === 'favor') ? favorStop(g, nat) : null;
  if (iou) return say(iou, {});
  // (Nor does it promise him anything for a month he will be gone: the promise would fall away with the alliance.)
  const out = leavingIn(g), going = out !== null && allied(g, g.human!, nat);
  if (going && ask?.by !== undefined && ask.by >= out!) return say(`You leave us in ${monthName(out!)}. I promise you nothing for ${ask.by > out! ? 'after that' : 'that month'}.`, {});
  if (w.stop) return say(`${w.later ? 'Not yet.' : 'No.'} ${w.stop}`, w.by !== undefined && w.by <= soonest(g, nat) + M.ahead ? { by: w.by } : {});
  if (w.sum >= 0) {
    const up = heaviest(w.gets.filter((x) => x.say)), first = up?.say ?? '';
    // (Where his word is not yet proven with it, it pays when it sees him do his part: goodname.ts.)
    const later = paysLater(g, nat, asks, offers) ? ' I send it once I see you do your part.' : '';
    return say(`Agreed. ${first}${ask?.kind === 'land' ? ` Look for my ships by ${monthName(ask.by!)}.` : ask?.kind === 'war' ? ` I go to war with ${names(g, warOn(g, nat, ask.enemy!))} in ${monthName(ask.by!)}.` : ''}${later}`.trim(), { yes: true });
  }
  // (What he laid on the table for a month he will be gone: it says that this counts for nothing, before anything else.)
  const gone = going && offers.some((x) => afterHeGoes(g, x, out!));
  const down = gone ? goneWords(out!) : heaviest(w.gives)?.say ?? '', price = priceOf(g, nat, asks, offers, sway);
  // (A war is judged as it would stand with that price paid. The words for the other asks were measured without it.)
  const paid = price && ask?.kind === 'war' ? { trust: trustIn(g, nat, weigh(g, nat, asks, [...offers, ...price], { sway })) } : {};
  if (price) return say(`${w.soon ? heaviest(w.gets.filter((x) => x.say))?.say ?? down : down} ${w.soon ? '' : 'But '}I will do it if ${priceWords(g, price)}.`, { price, ...paid });
  return say(`No. ${down}`, {});
}

// ---- The handshake --------------------------------------------------------------------------------------------------------

/** The divisions a corps of a country has on average, in hundredths. */
function corpsSize(g: Game, nat: string): number {
  const own = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort');
  return own.length ? Math.max(100, Math.round((own.reduce((s, c) => s + c.divs, 0) * 100) / own.length)) : 300;
}

export function write(g: Game, by: string, to: string, deal: number, x: PledgeTerm): Pledge {
  const B = council(g), now = g.turn, v: Pledge = { id: B.next++, by, to, kind: x.kind, deal, made: now, first: now, last: now };
  if (x.at !== undefined) v.at = x.at;
  if (x.kind === 'strike' || x.kind === 'busy') {
    v.enemy = x.enemy ?? fieldCtrl(g, g.regions[x.at!]);
    v.first = x.next ? now + 1 : x.by ?? now + 1;
    v.last = x.next ? x.by ?? now + M.nextIn : v.first + M.grace;
    const was = blowsMade(g, v, now);
    if (was) v.was = was;
    if (x.kind === 'strike' && by === g.human && x.at !== undefined && blowAt(g, by, x.at)) v.reach = 1;
  } else if (x.kind === 'land') {
    v.enemy = x.enemy!; v.last = x.by ?? now + M.land.months;
    if (x.at !== undefined) v.named = 1;
    if (x.at !== undefined ? hopAims(g, by).some((a) => a.to.id === x.at) : planAge(g, by, x.enemy!) > 0) v.own = 1;
  } else if (x.kind === 'war') {
    v.enemy = x.enemy!; v.first = x.by ?? now + 1; v.last = v.first + M.grace;
  } else if (x.kind === 'hold' || x.kind === 'lend') {
    v.n = x.n ?? 1; v.first = x.by ?? now + 1; v.last = v.first + M.stay;
    if (by === g.human) v.size = corpsSize(g, by);
  } else if (x.kind === 'goods') {
    v.good = x.good!; v.amt = x.amt!; v.months = x.months ?? M.goods.months; v.sent = 0; v.last = now + v.months + (x.then ? 12 : 1);
    if (x.then) v.then = 1;
  } else v.last = now + M.groundIn;
  return v;
}

/** Shakes on a bargain: every promise of it, both ways, goes into the book. Returns its number, or null if the ally would not. */
export function shake(g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[], sway = 0): number | null {
  const me = g.human;
  if (me === null || !(alliesOf(g).includes(nat) || (asks.every((x) => x.kind === 'war') && joinersOf(g).includes(nat)))) return null;
  const a = answer(g, nat, asks, offers, sway);
  if (!a.yes) return null;
  const B = council(g), deal = B.next++, R = readingOf(g, nat), later = paysLater(g, nat, asks, offers);
  for (const x of asks) {
    const v = write(g, nat, me, deal, later && x.kind === 'goods' ? { ...x, then: 1 } : x);
    if (a.weighed.odds !== undefined && (x.kind === 'strike' || x.kind === 'busy' || x.kind === 'war')) v.odds = Math.round(a.weighed.odds * 100);
    v.fear = Math.round(R.fear * 100);
    B.pledges.push(v);
  }
  for (const x of offers) B.pledges.push(write(g, me, nat, deal, x));
  // (A letter of its own that offers what it has just promised is settled with this: answered yes, it would be paid twice for one thing.)
  const twice = (x: PledgeTerm): boolean => asks.some((y) => y.kind === x.kind && (x.kind === 'busy' || y.at === x.at));
  if (B.letters?.some((l) => l.nat === nat && l.gives.some(twice))) {
    B.letters = B.letters.filter((l) => l.nat !== nat || !l.gives.some(twice));
    if (!B.letters.length) delete B.letters;
  }
  return deal;
}

/** A promise as the term it was, for weighing it again. */
const termOf = (v: Pledge): PledgeTerm => ({ kind: v.kind, ...(v.enemy ? { enemy: v.enemy } : {}), ...(v.at !== undefined && (v.kind !== 'land' || v.named) ? { at: v.at } : {}), ...(v.n ? { n: v.n } : {}), ...(v.good ? { good: v.good, amt: v.amt, months: Math.max(0, (v.months ?? 0) - (v.sent ?? 0)) } : {}), ...(v.then ? { then: 1 as const } : {}), by: v.kind === 'land' ? v.last : v.first, ...(v.kind === 'strike' && v.last - v.first > M.grace ? { next: 1 as const } : {}) });
/** A promise in the book in words: goods with all the months they were promised for. */
export const pledgeWords = (g: Game, v: Pledge): string => {
  const words = termWords(g, { ...termOf(v), ...(v.months ? { months: v.months } : {}) }, v.by !== g.human, v.by);
  return v.refund ? words.replace(/^Sends?/, '$& back') : words;
};

function close(g: Game, v: Pledge, end: 'kept' | 'broken' | 'off', why = ''): void {
  v.end = end; v.ended = g.turn;
  if (v.aside) { g.nations[v.by].pp += v.aside; delete v.aside; }
  if (why) v.why = why;
  if (end === 'off') return;
  // (Goods sent back are a debt paid, not a word kept: nobody's record is the better for it, and nothing is said.)
  if (v.refund && end === 'kept') return;
  const B = council(g), book = v.by === g.human ? B.mine : B.word, who = v.by === g.human ? v.to : v.by;
  const w = (book[who] ??= [0, 0]);
  w[end === 'kept' ? 0 : 1]++;
  // (The world hears of the player's own promises: goodname.ts. Nothing with that switch off.)
  if (v.by !== g.human) return;
  note(g, end === 'broken' ? 'broke' : v.call ? 'answered' : 'kept', [who]);
  // (And he hears of a word he kept. A broken word was news from the first day and a kept one never was: a pretend Britain
  // that took Prome when China called read nothing of it, and one that never came read "You broke your word to China" three
  // times. Ground handed over has its own line, and a favor is paid by the promise that pays it: that one says so, where a
  // pretend America that sent the Soviet Union the money of a favor called in read "It will ask less of you next time".)
  if (end !== 'kept' || !nameOn(g) || v.kind === 'ground' || v.kind === 'favor') return;
  const its = Name(g, who), where = v.at !== undefined ? at(g, v.at) : '';
  const saw = v.kind === 'strike' || v.kind === 'busy' ? `${its} waited for your attack on ${where || The(g, v.enemy!)}, and it came.`
    : v.kind === 'land' ? `${its} waited for your landing ${where ? `at ${where}` : `against ${The(g, v.enemy!)}`}, and it came.`
    : v.kind === 'lend' || v.kind === 'hold' ? `${its} waited at ${where} for ${v.n} corps of yours, and ${v.n === 1 ? 'it' : 'they'} ${!allied(g, v.by, fieldCtrl(g, g.regions[v.at!])) ? 'stood there until the place fell' : v.kind === 'hold' ? 'stayed as long as you said' : 'came'}.`
    : v.kind === 'goods' ? (v.months === 1 ? `${its} got ${goodsWords(v.good!, v.amt!)} from you, as you promised.` : `${its} got ${goodsWords(v.good!, v.amt!)} a month from you for ${v.months} months, as you promised.`)
    : `${its} has what you promised: ${spoken(g, v)}.`;
  const paid = B.pledges.some((x) => x.kind === 'favor' && x.by === v.by && x.to === who && x.end === 'kept' && x.ended === v.made);
  headline(g, 'info', `${saw} ${v.call ? `It had called for help. ${bloc(g.nations[v.by]) ? 'The whole alliance hears' : 'Every country hears'} of it.` : paid ? 'The favor you owed it is paid.' : 'It will ask less of you next time.'}`, who, v.at, { head: `You kept your word to ${The(g, who)}` });
}

/** What is left of a bargain once an ally has gone back on it: the player owes nothing more for it. */
function release(g: Game, deal: number): void {
  for (const v of council(g).pledges) if (v.deal === deal && !v.end && v.by === g.human) close(g, v, 'off');
}

/** The player leaves his alliance (ownroad.ts): every promise between him and his allies is off, or with 'broken', his own word to them is. */
export function dropPromises(g: Game, end: 'broken' | 'off'): void {
  const B = g.council;
  if (!B) return;
  for (const v of B.pledges) if (!v.end) { if (v.by === g.human && end === 'broken') { v.end = 'broken'; v.ended = g.turn; (B.mine[v.to] ??= [0, 0])[1]++; } else close(g, v, 'off'); }
  delete B.letters; delete B.meet;
}

const spoken = (g: Game, v: Pledge): string => (v.kind === 'strike' ? `an attack on ${at(g, v.at!)}` : v.kind === 'busy' ? `an attack on ${The(g, v.enemy!)}` : v.kind === 'land' ? (v.named ? `a landing at ${at(g, v.at!)}` : `a landing by sea against ${The(g, v.enemy!)}`) : v.kind === 'war' ? `war on ${The(g, v.enemy!)}` : v.kind === 'goods' ? (v.refund ? `to send back ${goodsWords(v.good!, v.amt!)}${v.months === 1 ? '' : ' a month'}` : `${goodsWords(v.good!, v.amt!)} a month`) : `${v.n} corps at ${at(g, v.at!)}`);

function broke(g: Game, v: Pledge, why: string): void {
  close(g, v, 'broken', why);
  // (What he still owed for it is off, and he is told so: a favor owed for an attack that never came dropped off his page without a word.)
  const freed = council(g).pledges.some((x) => x.deal === v.deal && !x.end && x.by === g.human);
  headline(g, 'event', `${Name(g, v.by)} broke its word to you: it promised ${spoken(g, v)}, and ${v.kind !== 'land' ? 'nothing will come of it' : g.turn >= v.last ? 'none came' : 'it takes that back'}. ${why}${freed ? ' What you promised it in return falls away.' : ''}`, v.by, v.at, { head: `${Name(g, v.by)} broke its word to you` });
  release(g, v.deal);
}

/** True where an ally with little to gain and no loyalty shook hands and never meant it. */
const sly = (g: Game, v: Pledge, sum: number): boolean => sum < M.keep.slyUnder && monthly(g, v.by, v.id, 'sly') < (1 - readingOf(g, v.by).loyal) * M.keep.sly;

/** Why an ally goes back on a promise this month, or null where it stands by it. */
export function secondThoughts(g: Game, v: Pledge): string | null {
  const me = g.human!, K = M.keep, B = council(g), R = readingOf(g, v.by);
  const mine: Pledge[] = B.pledges.filter((x) => x.deal === v.deal && x.by === me);
  const failed = mine.find((x) => x.end === 'broken');
  if (failed) return `You did not do your own part: ${pledgeWords(g, failed).replace(/^./, (c) => c.toLowerCase())}.`;
  // (The fighting has moved away from the place for now: that is no answer yet, the month's end judges it.)
  if ((v.kind === 'strike' && !blowAt(g, v.by, v.at!)) || (v.kind === 'busy' && !blowOn(g, v.by, v.enemy!))) return null;
  // (So is a place lost to the enemy before its troops could stand there.)
  if ((v.kind === 'hold' || v.kind === 'lend') && !allied(g, v.by, fieldCtrl(g, g.regions[v.at!]))) return null;
  // (Or a shore that a friend has taken meanwhile.)
  if (v.named && allied(g, v.by, fieldCtrl(g, g.regions[v.at!]))) return null;
  const w = weigh(g, v.by, [termOf(v)], mine.filter((x) => !x.end).map(termOf), { running: true });
  const done = mine.some((x) => x.end === 'kept') ? K.grateful : 0;
  const tol = K.tol + (v.nudge ? K.nudge : 0) + R.loyal * K.loyal + nameLoyal(g, v.by) + (monthly(g, v.by, v.deal, 'grit') - 0.5) * K.grit;
  const attack = v.kind === 'strike' || v.kind === 'busy' || v.kind === 'land';
  // (A landing its staff was planning before it promised costs it nothing to stand by: that one it never takes back for want of a gain.)
  // (Nor a war its own staff is about to go into in any case.)
  const war = v.kind === 'war';
  const never = (attack || war) && !v.own && !w.soon && g.turn >= v.first - 1 && sly(g, v, w.sum);
  if (!w.stop && w.sum + done >= -tol && !never) return null;
  const was = (v.odds ?? 0) / 100, now = w.odds ?? 0;
  if (attack && was > 0 && now > 0 && now < was * 0.85 && now < (w.need ?? 1) * 1.05) return `The enemy has sent troops ${v.at !== undefined ? `to ${at(g, v.at)}` : 'there'}: its staff now gives the attack ${odds1(now)} to 1, down from ${odds1(was)}.`;
  if (war && was > 0 && now > 0 && now < was * 0.85 && now < (w.need ?? 1) * 1.05) return `The numbers have turned against it: it counts ${odds1(now)} of its men free for each one it would meet, down from ${odds1(was)}.`;
  if (R.fear * 100 > (v.fear ?? 0) + 15) return 'The enemy has broken into its own country, and it needs its army there.';
  if (w.stop) return attack && now > 0 && w.need && now < w.need ? `Its staff now gives the attack ${odds1(now)} to 1, and wants ${odds1(w.need)}.` : `It says: "${w.stop}"`;
  const top = heaviest(w.gives);
  if (never && !top?.t.startsWith('Gives up')) return 'It never stood to gain much by it, and has kept its army for itself.';
  if (top?.t.startsWith('Gives up') && R.wish) return `It saw a better chance at ${at(g, R.wish.target.id)}, and went for that instead.`;
  return `It says: "${top?.say ?? 'I see too little in it for me.'}"`;
}

/** The player reminds an ally of its promise, once: it thinks twice before it goes back on it, and says how it stands today. */
export function remind(g: Game, id: number): string {
  const v = g.council?.pledges.find((x) => x.id === id && !x.end && x.by !== g.human);
  if (!v) return 'That is settled already.';
  if (v.nudge) return `${Name(g, v.by)} has heard you.`;
  v.nudge = 1;
  // (What it sends back is a debt it never weighs again: `reweigh`.)
  const doubts = v.met || v.refund ? null : secondThoughts(g, v);
  if (v.kind === 'land') return `${Name(g, v.by)} ${doubts ? `hesitates. ${doubts}` : 'stands by its word.'} ${landingNow(g, v)}`;
  return doubts ? `${Name(g, v.by)} hesitates. ${doubts}` : `${Name(g, v.by)} answers: "You have my word. ${v.kind === 'goods' ? 'It is on its way.' : v.met ? 'My men are there.' : `Look for it in ${monthName(Math.max(v.first, g.turn))}.`}"`;
}

/** Before an ally moves: it weighs each of its promises again, and drops those that no longer pay. */
export function reweigh(g: Game, nat: string): void {
  if (!meetingOn(g) || g.human === null || nat === g.human) return;
  const n = g.nations[nat];
  // (What it set aside and could not send, the way being shut, is weighed with the rest of its treasury.)
  for (const v of openPledges(g, nat)) if (v.aside) { n.pp += v.aside; delete v.aside; }
  for (const v of openPledges(g, nat)) {
    // (Nor what it sends back: that is a debt, and there is no bargain left to weigh it against.)
    if (v.met || v.refund || g.turn === v.made) continue;
    // (Peace with that enemy, or his fall: nobody broke a word. The month's judgement closes it.)
    if (v.enemy && v.kind !== 'war' && !atWar(g, nat, v.enemy)) continue;
    // (A war promised for a friend who has made his own peace, or one that has come already: nothing to weigh.)
    if (v.kind === 'war' && (!g.nations[v.enemy!]?.alive || !atWar(g, g.human, v.enemy!) || atWar(g, nat, v.enemy!))) continue;
    const why = secondThoughts(g, v);
    if (why) broke(g, v, why);
    else if (v.kind === 'war' && g.turn >= v.first) goesToWar(g, v);
  }
  // Money it has promised him is set aside now, the month's income in hand, before it spends on anything else: the
  // month's close sends it from there.
  //
  // (The pretend wars of 26 December 2026.) A country led by the computer spends its treasury down to a small reserve
  // every month, so what it holds as a month closes says little of what it can afford: a pretend China had the Soviet
  // Union's word on 2,000 in money a month for three months. The Soviet Union took in 15,000 a month and kept 1,300 in
  // hand; it paid the first month out of what it held at the handshake, "did not have it" in the second and the third,
  // and that was its broken word. Of eleven promises of money that allies made in a night's wars two ended so, both the
  // Soviet Union's.
  for (const v of openPledges(g, nat)) if (v.kind === 'goods' && v.good === 'pp' && n.pp >= v.amt!) { n.pp -= v.amt!; v.aside = v.amt; }
  keepsPlan(g, nat);
}

// ---- The month's judgement ---------------------------------------------------------------------------------------------------

/** The attacks a country has made that a promise speaks of, from a month on. */
function blowsMade(g: Game, v: Pledge, from: number): number {
  let n = 0;
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn >= from; i--) {
    const r = g.reports[i];
    if (r.attNat === v.by && (v.kind === 'busy' ? r.defNat === v.enemy : r.region === v.at)) n++;
  }
  return n;
}
/** True where a country has made the attack it promised, since the month before the one named (and since the handshake). */
const struck = (g: Game, v: Pledge): boolean => {
  const from = countsFrom(v);
  return blowsMade(g, v, from) > (from === v.made ? v.was ?? 0 : 0);
};

/** Why nothing went where the way is shut: nobody's fault (judge). */
const NO_WAY = 'no road or sea lane is open';
/** Sends a month's goods. Returns why none went, or null. */
function send(g: Game, v: Pledge): string | null {
  const a = g.nations[v.by], good = v.good!, amt = v.amt!, way = tradeRoute(g, v.by, v.to);
  if (way.way === 'none') return NO_WAY;
  if (good === 'pp') {
    // (An ally's payment was set aside as its month opened: `reweigh`.)
    const aside = v.aside ?? 0;
    if (a.pp + aside < amt) return 'the treasury did not have it';
    a.pp -= amt - aside; g.nations[v.to].pp += amt;
    delete v.aside;
  } else {
    const from = storesOf(g, v.by);
    if (!from || from[good] < amt) return 'the depots did not have it';
    from[good] -= amt;
    const to = storesOf(g, v.to);
    if (to) to[good] += amt * (1 - way.lost);
  }
  v.sent = (v.sent ?? 0) + 1;
  return null;
}

/** The troops of the one who promised that are at the promised place now. */
const troopsAt = (g: Game, v: Pledge): Corps[] => (v.at === undefined ? [] : g.regions[v.at].units.filter((c) => c.nat === v.by && !c.dead && c.kind !== 'fort'));
/**
 * The corps of the one who promised that stand at the promised place now. The player's are counted by their divisions as
 * well: he may join small corps into bigger ones (and an ally counts men, not badges), so what stands there counts as at
 * least as many corps of the size his had at the handshake, and as many as before while the divisions there are the same.
 */
export function standing(g: Game, v: Pledge): number {
  const there = troopsAt(g, v), n = there.length;
  if (!v.size) return n;
  const divs = there.reduce((s, c) => s + c.divs, 0);
  return Math.max(n, Math.floor((divs * 100) / v.size), v.base ? Math.floor((v.n! * divs) / v.base) : 0);
}

/** As a month closes: every open promise is judged, and what changed is told in a line. */
export function judge(g: Game): void {
  const me = g.human;
  if (!meetingOn(g) || me === null || !g.nations[me]) return;
  const B = council(g);
  // (What he read of his allies in the month was read with that month's reports: the staffs read the war anew.)
  read.delete(g);
  if (B.meet) delete B.meet;
  // Once he has given notice, an ally risks nothing more on what could not be held against him before he goes: a favor
  // (one is called in later, and he will be gone), or a deed of his that is due in the month he leaves or after it.
  // A bargain for a favor that it has done nothing for yet, it takes back whole, before this month's goods go; one it has
  // begun on it calls in at once (allyWrites). Goods it sends him ahead for such a deed it holds back from now on, until
  // it sees him do it. (The leavers' wars of 26 December 2026. A pretend America gave notice, shook hands with the Soviet
  // Union on an attack on Dairen for a favor, saw the attack made and left, and the favor was wiped out. And a player
  // whose word was good could be sent three months' money ahead for an attack due the month he left.)
  const going = leavingIn(g);
  if (going !== null) {
    const seen = new Set<number>(), when = monthName(going);
    for (const f of B.pledges) {
      if (f.end || f.by !== me || seen.has(f.deal)) continue;
      seen.add(f.deal);
      const his = B.pledges.filter((x) => x.deal === f.deal && x.by === me && !x.end);
      const its = B.pledges.filter((x) => x.deal === f.deal && x.by === f.to && x.to === me);
      if (!its.length || !his.every((x) => unbound(x, going))) continue;
      const who = Name(g, f.to);
      if (his.some((x) => x.kind === 'favor')) {
        if (its.some(begun)) continue;
        const why = `You leave in ${when}, and a favor from you could never be called in.`;
        for (const x of [...its, ...his]) close(g, x, 'off', why);
        headline(g, 'info', `${who} takes back its promise of ${its.map((x) => spoken(g, x)).join(' and of ')}. It gave it for a favor, and you leave your allies in ${when}: a favor from you could never be called in. The favor falls away with it.`, f.to, its[0].at, { head: `Your deal with ${The(g, f.to)} is off` });
        continue;
      }
      const held = its.filter((x) => !x.end && x.kind === 'goods' && !x.then && x.sent! < x.months!);
      if (!held.length) continue;
      const rest = held.some((x) => x.sent) ? 'the rest of the ' : 'the ';
      for (const x of held) x.then = 1;
      headline(g, 'info', `${who} holds back ${rest}${held.map((x) => `${goodsWords(x.good!, x.amt!)} a month`).join(' and the ')} it promised you. It was for something you promised to do, and you leave your allies in ${when}, before that is due. It sends ${held.length > 1 ? 'them' : 'it'} once it sees you do it.`, f.to, undefined, { head: `${who} holds back what it sends you` });
    }
  }
  for (const v of B.pledges) {
    if (v.end) continue;
    const mine: boolean = v.by === me, ally: string = mine ? v.to : v.by, who = Name(g, ally);
    // A promise dies with the alliance, with either country, and with the war it was made for.
    const gone = !g.nations[me].alive || !g.nations[ally]?.alive || !allied(g, me, ally);
    // (An ally that went to war as it promised has kept its word, whatever he did afterwards: Britain asked the Soviet Union into
    // its war with Japan and bought its own peace the month Moscow declared, and Moscow's promise ended as "off".)
    const came = !gone && v.kind === 'war' && !!g.nations[v.enemy!]?.alive && atWar(g, v.by, v.enemy!);
    if (!came && (gone || (v.enemy && (!g.nations[v.enemy]?.alive || !atWar(g, v.kind === 'war' ? me : v.by, v.enemy))))) { close(g, v, 'off'); continue; }
    // (Troops promised for a place: the war they were promised for is the one the two fight side by side. With its last enemy
    // gone, those that came are a word kept, and those still due are due no more. Nobody is blamed, and he is told.)
    if (troopsMoot(g, v)) {
      if (v.met) close(g, v, 'kept');
      else {
        close(g, v, 'off', NO_FOE);
        if (mine) headline(g, 'info', `You and ${The(g, ally)} have no enemy in common any more. ${who} does not hold your promise of troops at ${at(g, v.at!)} against you, and it falls away.`, ally, v.at, { head: `Your promise to ${The(g, ally)} falls away` });
        else headline(g, 'info', `You and ${The(g, ally)} have no enemy in common any more. Its promise of troops at ${at(g, v.at!)} falls away.`, ally, v.at);
      }
      continue;
    }
    if (v.kind === 'war') {
      if (came) {
        close(g, v, 'kept');
        headline(g, 'info', `${who} kept its word to you: it is at war with ${The(g, v.enemy!)}.`, ally, undefined, { head: `${who} kept its word to you` });
      } else if (g.turn >= v.last) broke(g, v, whyNever(g, v));
      continue;
    }
    if (v.kind === 'land') {
      if (v.met) {
        close(g, v, 'kept');
        if (!mine) headline(g, 'info', `${who} kept its word to you: its troops landed at ${at(g, v.at!)}${v.lost ? ', and were thrown back into the sea' : ''}.`, ally, v.at, { head: `${who} kept its word to you` });
      // (A named shore taken another way, by its own troops or by a friend's.)
      } else if (v.named && fieldCtrl(g, g.regions[v.at!]) === v.by) {
        close(g, v, 'kept');
        if (!mine) headline(g, 'info', `${who} kept its word to you: its troops hold ${at(g, v.at!)}.`, ally, v.at, { head: `${who} kept its word to you` });
      } else if (v.named && allied(g, v.by, fieldCtrl(g, g.regions[v.at!]))) {
        const by = fieldCtrl(g, g.regions[v.at!]);
        close(g, v, 'off', `${by === me ? 'You' : Name(g, by)} took ${at(g, v.at!)} first.`);
        if (!mine && by !== me) headline(g, 'info', `${Name(g, by)} took ${at(g, v.at!)} first. ${who} need not land there any more, and its promise falls away.`, ally, v.at);
      } else if (g.turn >= v.last) broke(g, v, whyNoLanding(g, v));
      continue;
    }
    if (v.kind === 'strike' || v.kind === 'busy') {
      const r: Region | null = v.at !== undefined ? g.regions[v.at] : null;
      if (struck(g, v) || (v.kind === 'busy' && v.met) || (r && fieldCtrl(g, r) === v.by)) {
        close(g, v, 'kept');
        if (!mine) headline(g, 'info', `${who} kept its word to you: it attacked ${r ? at(g, r.id) : The(g, v.enemy!)}.`, ally, v.at, { head: `${who} kept its word to you` });
        continue;
      }
      // (A friend took the place first: nobody need attack it any more, and he is told who. The promise used to drop out
      // of the book without a word, or with "Your deal with Japan is off" and no reason: a pretend Germany read that
      // twice in half a year about Japan's attacks in Burma.)
      if (r && allied(g, v.by, fieldCtrl(g, r))) {
        const by = fieldCtrl(g, r), first = `${by === me ? 'You' : Name(g, by)} took ${at(g, r.id)} first.`;
        close(g, v, 'off', first);
        if (mine) headline(g, 'info', `${first} ${who} does not hold your promise of an attack there against you, and it falls away.`, ally, r.id, { head: `Your promise to ${The(g, ally)} falls away` });
        else headline(g, 'info', `${first} ${who} need not attack there any more, and its promise falls away.`, ally, r.id);
        continue;
      }
      if (g.turn >= v.last) {
        // (His own promise of an attack by land, where the enemy has driven the whole alliance's line from the place since
        // he gave it: no ground next to it is his or an ally's. An ally whose army the place is out of reach of is excused
        // below, and so is he. Corps he took from the line himself leave that ground behind them, and excuse nothing.)
        if (mine && v.reach && r && !r.nb.some((n) => allied(g, me, fieldCtrl(g, g.regions[n])))) {
          close(g, v, 'off', `The war has moved on, and ${at(g, r.id)} is out of your army's reach.`);
          headline(g, 'info', `The war has moved on, and ${at(g, r.id)} is out of your army's reach. ${who} does not hold your promise against you, and it falls away.`, ally, r.id, { head: `Your promise to ${The(g, ally)} falls away` });
        } else if (mine) {
          close(g, v, 'broken');
          headline(g, 'event', `${who} waited for your attack on ${r ? at(g, r.id) : The(g, v.enemy!)}, and it never came. It will ask for more next time.`, ally, v.at, { head: `You broke your word to ${The(g, ally)}` });
        } else if (r ? !blowAt(g, v.by, r.id) : !blowOn(g, v.by, v.enemy!)) {
          close(g, v, 'off', 'The front has moved, and the enemy there is out of its army\'s reach.');
          headline(g, 'info', `${who} cannot keep its promise of ${spoken(g, v)}: the front has moved, and the enemy there is out of its army's reach.`, ally, v.at);
        } else broke(g, v, whyNever(g, v));
      } else if (mine && r && !v.early && g.turn < countsFrom(v) && blowsMade(g, v, g.turn) > (g.turn === v.made ? v.was ?? 0 : 0)) {
        v.early = 1;
        headline(g, 'info', `You attacked ${at(g, r.id)} too soon for ${The(g, ally)} to gain by it. It still counts on your attack there in ${monthName(v.first)}.`, ally, r.id, { head: `${who} still waits for your attack` });
      } else if (g.turn >= v.first && !v.late && !mine && v.last - v.first <= M.grace) {
        v.late = 1;
        headline(g, 'info', `${who} is late: it promised you ${spoken(g, v)} for ${monthName(v.first)}. It says ${monthName(v.last)}.`, ally, v.at, { head: `${who} is late with its promise` });
      }
    } else if (v.kind === 'hold' || v.kind === 'lend') {
      const r: Region = g.regions[v.at!], n: number = standing(g, v);
      if (!allied(g, me, fieldCtrl(g, r))) {
        if (n || v.met) close(g, v, 'kept');
        else {
          close(g, v, 'off', `${at(g, r.id)[0].toUpperCase()}${at(g, r.id).slice(1)} fell before ${mine ? 'your' : 'its'} troops could stand there.`);
          if (!mine) headline(g, 'info', `${at(g, r.id)[0].toUpperCase()}${at(g, r.id).slice(1)} fell before the troops of ${The(g, ally)} could stand there. Its promise falls away.`, ally, r.id);
          // (His answer to a call, goodname: he gave his word and the place was lost first. Nobody holds it against him, and he is told.)
          else if (v.call) headline(g, 'info', `${at(g, r.id)[0].toUpperCase()}${at(g, r.id).slice(1)} fell before your troops could stand there. ${who} does not hold it against you, and your promise falls away.`, ally, r.id, { head: `${at(g, r.id)[0].toUpperCase()}${at(g, r.id).slice(1)} fell before you came` });
        }
        continue;
      }
      // (A place to be held is held to the end: an ally whose troops have marched off has not kept its word by standing there once.
      // What it loses in the fighting there is not held against it: half of them will do.)
      const left = v.kind === 'hold' && n < v.n! / 2;
      // (One corps short of three or more is no broken word on either side.)
      if (n >= (v.n! < 3 ? v.n! : v.n! - 1) && !v.met) {
        v.met = 1;
        if (v.size) v.base = troopsAt(g, v).reduce((s, c) => s + c.divs, 0);
        if (v.kind === 'lend' && !mine) headline(g, 'info', `${who} kept its word to you: ${n} corps ${n === 1 ? 'stands' : 'stand'} at ${at(g, r.id)}.${r.ctrl === me ? ' Open the province to let them march with your army.' : ''}`, ally, r.id, { head: `${who}'s troops are at ${at(g, r.id)}` });
      }
      if (g.turn >= v.last) {
        if (v.met && !left) close(g, v, 'kept');
        else if (mine) { close(g, v, 'broken'); headline(g, 'event', `${who} waited at ${at(g, r.id)} for ${v.n} corps of yours, and counted ${n || 'none'}. It will ask for more next time.`, ally, r.id, { head: `You broke your word to ${The(g, ally)}` }); }
        else broke(g, v, v.kind === 'hold' ? `It keeps ${n || 'none'} there, not ${v.n}.` : `It sent ${n || 'none'}, not ${v.n}.`);
      } else if (g.turn >= v.first && !v.met && !v.late && mine) {
        v.late = 1;
        headline(g, 'info', `${who} looks for your troops: you promised ${v.n} corps at ${at(g, r.id)}, and ${n || 'none'} ${n === 1 ? 'is' : 'are'} there. It waits until ${monthName(v.last)}.`, ally, r.id, { head: `${who} waits for your troops` });
      } else if (left && v.met && !v.late && !mine) {
        v.late = 1;
        headline(g, 'info', `${who} is pulling out of ${at(g, r.id)}: it promised to keep ${v.n} corps there until ${monthName(v.last)}, and you count ${n || 'none'}.`, ally, r.id, { head: `${who} is leaving ${at(g, r.id)}` });
      } else if (g.turn >= v.first && !v.met && !v.late) {
        v.late = 1;
        headline(g, 'info', `${who} is late: it promised ${v.n} corps at ${at(g, r.id)} by now, and you count ${n}.`, ally, r.id, { head: `${who} is late with its promise` });
      }
    } else if (v.kind === 'goods') {
      if (v.then) {
        // (Paid on delivery: it starts once every promise the ally made in the same bargain is kept, or its troops are in place.)
        // (What an ally sends the player on delivery waits for what he does, not for a favor he owes it: that is called in later.)
        const its = B.pledges.filter((x) => x.deal === v.deal && x.by === v.to && (mine || x.kind !== 'favor'));
        if (!its.length || !its.every((x) => x.end === 'kept' || x.met)) continue;
        delete v.then; v.first = g.turn;
      }
      // (Nothing more goes for a bargain whose other half has fallen away already, this month or before: the passes below
      // close it. A pretend Italy's third payment went to Germany in the very close in which Germany's attack fell away.)
      const other = B.pledges.filter((x) => x.deal === v.deal && x.by === v.to);
      if (other.length && other.every((x) => x.end === 'off')) continue;
      const why = send(g, v), stuff = v.good === 'pp' ? 'money' : v.good === 'oil' ? 'oil' : 'supplies';
      if (why === NO_WAY) {
        // A way that is shut is nobody's broken word. (The pretend wars of 26 December 2026: America gave China its word on
        // money a month, Japan stood across every road and sea lane, and it counted as America's broken word, the second
        // of two that turned China cool.) Shut for a second month running, the promise falls away, and so does what was
        // promised in return for it (below).
        if (v.shut) {
          close(g, v, 'off');
          headline(g, 'info', mine ? `The ${stuff} you promised ${The(g, ally)} cannot reach it: for a second month ${why}. Your promise falls away, and nobody is blamed.` : `${who} cannot send you the ${stuff} it promised: for a second month ${why}. Its promise falls away.`, ally, undefined, { head: mine ? `Your promise to ${The(g, ally)} falls away` : `${who}'s promise to you falls away` });
        } else {
          v.shut = 1;
          headline(g, 'info', mine ? `Nothing went to ${The(g, ally)} this month: ${why}. If the way is still shut next month, your promise falls away.` : `${who} sent you nothing this month: ${why}.`, ally);
        }
      } else if (why) {
        delete v.shut;
        if (v.late) { if (mine) { close(g, v, 'broken'); headline(g, 'event', `${who} did not get the ${stuff} you promised for a second month: ${why}. It will ask for more next time.`, ally, undefined, { head: `You broke your word to ${The(g, ally)}` }); } else broke(g, v, `For a second month ${why}.`); } else {
          v.late = 1;
          headline(g, 'info', mine ? `Nothing went to ${The(g, ally)} this month: ${why}. Miss it twice and your word is broken.` : `${who} sent you nothing this month: ${why}.`, ally);
        }
      } else { delete v.shut; if (v.sent! >= v.months!) close(g, v, 'kept'); }
    } else if (v.kind === 'ground' && mine) {
      const r: Region = g.regions[v.at!];
      if (r.ctrl === ally) { close(g, v, 'kept'); continue; }
      if (r.ctrl === me && !v.met) {
        v.met = 1; v.last = g.turn + M.groundAsk;
        headline(g, 'event', `You hold ${at(g, r.id)}, and you promised it to ${The(g, ally)}. Hand it over under DIPLOMACY by ${monthName(v.last)}, or keep it and break your word.`, ally, r.id, { head: `${who} waits for ${at(g, r.id)}` });
      } else if (g.turn >= v.last) { if (v.met && r.ctrl === me) { close(g, v, 'broken'); headline(g, 'event', `You kept ${at(g, r.id)} for yourself. ${who} will ask for more next time.`, ally, r.id, { head: `You broke your word to ${The(g, ally)}` }); } else close(g, v, 'off'); }
    } else if (g.turn >= v.last) {
      close(g, v, 'off');
      // (A favor nobody called in: he is told that the matter is closed, where it used to drop off the page without a word.)
      if (mine && v.kind === 'favor') headline(g, 'info', `${who} never called in the favor you owed it, and lets the matter rest. You owe it nothing.`, ally, undefined, { head: `${who} lets your favor rest` });
    }
  }
  // What he owes for a promise that fell away by nobody's fault falls away with it. (The break-it playtest of 26 December
  // 2026: he made his peace before the Soviet Union had declared the war it promised him. Its promise was off, the favor he
  // owed for it stayed, was called in months later, and counted as his broken word when he did not pay.)
  const void_ = new Set<string>();
  for (const v of B.pledges) {
    if (v.end || v.by !== me) continue;
    const its = B.pledges.filter((x) => x.deal === v.deal && x.by === v.to && x.to === me);
    if (!its.length || its.some((x) => x.end !== 'off')) continue;
    close(g, v, 'off');
    if (!void_.has(v.to)) headline(g, 'info', `${Name(g, v.to)}'s promise to you fell away, and what you promised it in return falls away with it.`, v.to, undefined, { head: `Your deal with ${The(g, v.to)} is off` });
    void_.add(v.to);
  }
  // And the other way round: what an ally promised him for a promise of his that fell away by nobody's fault (goods no road
  // or sea lane could carry) falls away with it. A bargain binds both or neither.
  const back = new Set<string>();
  for (const v of B.pledges) {
    if (v.end || v.to !== me) continue;
    const his = B.pledges.filter((x) => x.deal === v.deal && x.by === me && x.to === v.by);
    if (!his.length || his.some((x) => x.end !== 'off')) continue;
    close(g, v, 'off');
    if (!back.has(v.by)) headline(g, 'info', `Your promise to ${The(g, v.by)} fell away, and what it promised you in return falls away with it.`, v.by, undefined, { head: `Your deal with ${The(g, v.by)} is off` });
    back.add(v.by);
  }
  // And that goes for what was paid ahead. (The pretend wars of 26 December 2026: Italy sent Germany 1,000 in money a
  // month for an attack on Arkhangelsk, the front moved out of Germany's reach, the promise fell away with nobody to
  // blame, and Germany kept the 3,000. Three times running, for Kharkov and for Voronezh after it.) Where every deed one
  // side promised in a bargain has fallen away by nobody's fault, the goods the other had sent it for them go back, month
  // by month as they came: a promise like any other to break, though nobody's record is the better for a debt paid
  // (`close`), and an ally never weighs it again (`reweigh`). Between allies only: one who has left has nothing to claim.
  // A word that was broken sends nothing back: its breaker is blamed, and that is the risk of paying ahead.
  for (const deal of new Set(B.pledges.filter((x) => x.end === 'off' && x.ended === g.turn && !x.refund).map((x) => x.deal))) {
    const parts = B.pledges.filter((x) => x.deal === deal), nat: string = parts[0].by === me ? parts[0].to : parts[0].by;
    if (!stillAlly(g, nat)) continue;
    for (const [took, paid] of [[nat, me], [me, nat]] as [string, string][]) {
      // (Nothing goes back where no road and no sea lane is open: what shut the way took the goods.)
      if (!wayOpen(g, took, paid)) continue;
      const deeds = parts.filter((x) => x.by === took && x.kind !== 'goods' && x.kind !== 'favor');
      if (!deeds.length || !deeds.every((x) => x.end === 'off' && !x.met) || !deeds.some((x) => x.ended === g.turn)) continue;
      for (const p of parts) {
        if (p.by !== paid || p.kind !== 'goods' || !p.sent) continue;
        B.pledges.push({ ...write(g, took, paid, B.next++, { kind: 'goods', good: p.good, amt: p.amt, months: p.sent }), refund: 1 });
        const stuff = p.good === 'pp' ? 'money' : p.good === 'oil' ? 'oil' : 'supplies', much = `${goodsWords(p.good!, p.amt!)} ${p.sent === 1 ? 'next month' : `a month for ${p.sent} months, from next month on`}`;
        // (Said once: where the month's news has just told him that the bargain is off, this line only adds what comes back.)
        if (took === me) headline(g, 'event', `${back.has(nat) ? `${Name(g, nat)} had paid you for that` : `Your promise to ${The(g, nat)} fell away, and it had paid you for it`}. You send back ${much}. Keep it, and your word is broken.`, nat, undefined, { head: `You owe ${The(g, nat)} its ${stuff} back` });
        else headline(g, 'info', `${void_.has(nat) ? 'You had paid for that' : `${Name(g, nat)}'s promise to you fell away, and you had paid for it`}. ${Name(g, nat)} sends you back ${much}.`, nat, undefined, { head: `${Name(g, nat)} sends your ${stuff} back` });
      }
    }
  }
  // (And a letter that calls in a favor he no longer owes.)
  if (void_.size && B.letters) B.letters = B.letters.filter((l) => !(l.due && void_.has(l.nat) && !B.pledges.some((x) => !x.end && x.kind === 'favor' && x.by === me && x.to === l.nat)));
  B.pledges = B.pledges.filter((v) => !v.end || g.turn - (v.ended ?? 0) < M.memory);
  B.letters = (B.letters ?? []).filter((l) => {
    // (A call belongs to the switch goodname. Left in a war where that is off, it goes without a word and writes no book.)
    if (l.call && !nameOn(g)) return false;
    // (A writer that has fallen or is his ally no more, and a call from one that shares no enemy with him any longer: nobody's
    // to answer, and no answer is no fault of his. The country's fall is the news.)
    if (!letterStands(g, l)) { if (l.call) callBack(g, false); return false; }
    // (A letter the war has overtaken is taken back, and no answer to it is no fault of his.)
    const gone = askGone(g, l);
    if (gone) {
      headline(g, 'info', `${Name(g, l.nat)} takes back its letter to you: "${gone}"`, l.nat, l.asks[0].at, { head: `${Name(g, l.nat)} takes back its letter` });
      if (l.call) callBack(g);
      else if (l.due) favorBack(g, l.nat);
      return false;
    }
    if (g.turn < l.until) return true;
    if (l.due) turnedDown(g, l);
    else if (l.call) callLapsed(g, l);
    return false;
  });
  if (!B.letters.length) delete B.letters;
  allyWrites(g);
}

/** Why a landing never came though the ally stood by its promise: what its staff noted of it last. */
function whyNoLanding(g: Game, v: Pledge): string {
  if (v.named) { const w = shoreNow(g, v.by, v.at!); return w ? `Its ${w.no === 'guard' ? 'men stayed' : 'force lay ready'} at ${at(g, w.quay)}. It says: "${keepsFrom(g, w)}"` : `It had no force left within reach of ${at(g, v.at!)}.`; }
  const s = landingOf(g, v.by, v.enemy!);
  if (!s) { const e = turnedTo(g, v.by); return e ? `It turned its landing force on ${The(g, e)} instead.` : 'It has sent its landing force elsewhere.'; }
  if (s.ashore !== undefined) return `Its men at ${at(g, s.ashore)} needed every ship.`;
  if (!ready(s)) return `${s.have ? `Only ${s.have}` : 'None'} of the ${s.need} corps it takes stood at ${at(g, s.quay)}.`;
  return `It says: "${keepsAshore(g, s) ?? 'My staff never found its day.'}"`;
}

/** Why an attack never came though the ally never went back on it: what its own staff says of the place now. */
function whyNever(g: Game, v: Pledge): string {
  const w = weigh(g, v.by, [termOf(v)], [], { running: true });
  if (w.stop) return `It says: "${w.stop}"`;
  if (w.odds !== undefined && w.need !== undefined && w.odds < w.need) return `Its staff gave the attack ${odds1(w.odds)} to 1, and wanted ${odds1(w.need)}.`;
  const own = effortsOf(g, v.by)[0];
  return own && own.target !== v.at ? `Its army went for ${at(g, own.target)} instead.` : 'Its army was not ready in time.';
}

/** Hands over ground the player promised. Returns why not, or null when it is done. */
export function handOver(g: Game, id: number): string | null {
  const v = openPledges(g, g.human ?? '').find((x) => x.id === id && x.kind === 'ground');
  if (!v || g.regions[v.at!].ctrl !== g.human) return 'There is nothing to hand over.';
  transfer(g, g.regions[v.at!], v.to);
  close(g, v, 'kept');
  headline(g, 'info', `You hand ${at(g, v.at!)} over to ${The(g, v.to)}, as you promised.`, v.to, v.at);
  return null;
}

/** The player stops goods he promised. Before the ally has let him down it is a broken word. */
export function stopGoods(g: Game, id: number): string | null {
  const v = openPledges(g, g.human ?? '').find((x) => x.id === id && x.kind === 'goods');
  if (!v) return 'Nothing is being sent.';
  const its = council(g).pledges.filter((x) => x.deal === v.deal && x.by === v.to);
  close(g, v, its.some((x) => x.late && !x.end && !x.met) ? 'off' : 'broken');
  return null;
}

// ---- Allies write too ----------------------------------------------------------------------------------------------------------

/** The month's letter, where an ally has something to ask that is worth the player's while. */
/** True once an ally has done what it promised for a favor he owes it: every promise of its own in that bargain is kept, or its troops stand in place. */
export const favorRipe = (g: Game, v: Pledge): boolean => council(g).pledges.every((x) => x.deal !== v.deal || x.by !== v.to || x.end === 'kept' || !!x.met);
/** A promise its giver has done something for, or that is over: kept, troops in place, a first month's goods sent. */
const begun = (x: Pledge): boolean => !!x.end || !!x.met || !!x.sent;
/** True once an ally has done any of what it promised for a favor he owes it. */
const favorBegun = (g: Game, v: Pledge): boolean => favorRipe(g, v) || council(g).pledges.some((x) => x.deal === v.deal && x.by === v.to && (x.end === 'kept' || !!x.met || !!x.sent));

/** A favor's calling in that the war overtook, and the ally took back: it stays owed, and is called in for something surer. */
function favorBack(g: Game, nat: string): void {
  const v = council(g).pledges.find((x) => !x.end && x.kind === 'favor' && x.by === g.human && x.to === nat);
  if (v) v.back = 1;
}
function allyWrites(g: Game): void {
  // (Nobody writes to a player who leaves the alliance as the next month opens: the letter would lie in the news, "Answer
  // it under DIPLOMACY", with nothing under DIPLOMACY to answer. A pretend America read the Soviet Union's "Open a second
  // front: land at Naples" in the same month's news as its own leaving.)
  const out = leavingIn(g);
  if (out !== null && g.turn + 1 >= out) return;
  // (An ally that has carried the war without him may call on him, in place of a letter of any other kind: allycalls.ts.)
  if (callMonth(g)) return;
  const B = council(g), L = M.letters, me = g.human!;
  if (B.letters?.length) return;
  // (A favor is called in once the ally has done what it promised for it. The dealer's wars of 26 December 2026: Japan owed
  // Germany a favor for an attack on Frankfurt, Germany called it in the month its attack was due, was promised money,
  // and its attack then fell away: the favor was paid for nothing, since it was no longer in the book to fall away with it.)
  // (Once he has given notice there is no waiting: a favor it has begun to earn is called in while he is still there.)
  const owed = B.pledges.find((v) => !v.end && v.kind === 'favor' && v.by === me && (out !== null ? favorBegun(g, v) : g.turn > v.made + 1 && favorRipe(g, v)));
  B.wrote ??= g.turn - L.gap + 2;
  if (!owed && (g.turn - B.wrote < L.gap || monthly(g, me, g.turn, 'letter') >= L.chance)) return;
  const turn = g.turn + 1;
  for (const nat of owed ? [owed.to] : alliesOf(g).slice(0, 3).sort((a, b) => monthly(g, a, g.turn, 'pen') - monthly(g, b, g.turn, 'pen'))) {
    if (!allied(g, me, nat) || (!owed && openPledges(g, nat).length)) continue;
    // (A favor it has found no use for and that is about to lapse: it settles for the best he can do. In a night's whole
    // campaigns 18 favors of 38 were never called in, and nobody said a word about them.)
    // (And a favor called in is about the size of the favor: a pretend Soviet Union of 26 December 2026 took 300 in money a
    // month from Cuba for one, and Cuba called it in for 1,000 a month, the most he could send, or his word was broken.
    // It asks for no more of a good than a favor is worth to it, and where it sent him goods for it, for no more a month.)
    // (A favor whose first calling in the war overtook is called in next for what no month's fighting can overtake, where
    // he has any to send, as a second call for help is: allycalls.ts callBack. A pretend America of 1943 owed the Soviet
    // Union a favor while Italy fell apart. Four months running it read "You owe me a favor. Open a second front: land at
    // the Riviera", at Cassino, at Sicily, at Sicily, and each letter said "Forget what I asked" on the day it came: a
    // friend had taken the place, or the enemy's fleet had closed the sea since the month's close.)
    // (And once he has given notice, a favor he owes is called in at once, and for goods: it is settled before he goes or
    // not at all. A pretend Britain owed the Soviet Union a favor for an attack it had made, gave notice, heard nothing
    // for three months and left with the favor wiped out.)
    // (For as many months as he has left: a pretend Britain with two months to go was asked for money over three, paid
    // twice and left, and the third payment fell away with the alliance.)
    // (No more in all than it sent him, so more a month where the months are fewer.)
    const asks = owed ? favorAsks(g, owed, turn) : wantsOfYou(g, nat);
    for (const ask of asks) {
      if (owed) { put(g, { id: B.next++, nat, turn, until: turn + L.wait, asks: [ask], gives: [], due: 1 }); return; }
      const give = wouldGive(g, nat, ask);
      if (!give) continue;
      put(g, { id: B.next++, nat, turn, until: turn + L.wait, asks: [ask], gives: [give] });
      return;
    }
  }
}
/** What an ally would have of him for a favor he owes it, in a letter that comes in the month `turn`: the comments in `allyWrites` say why each bound is there. */
function favorAsks(g: Game, owed: Pledge, turn: number): PledgeTerm[] {
  const B = council(g), L = M.letters, out = leavingIn(g);
  const sent = Math.max(0, ...B.pledges.filter((x) => x.deal === owed.deal && x.by === owed.to && x.kind === 'goods').map((x) => x.amt ?? 0));
  const now = !!owed.back || out !== null, left = out !== null ? Math.min(M.goods.months, out - turn) : undefined;
  const most = sent && left ? Math.floor((sent * M.goods.months) / left) : sent;
  return wantsOfYou(g, owed.to, owed.last - g.turn <= L.settle || now, { fair: L.fair, amt: most || undefined, sure: now, months: left });
}
/**
 * As his month opens: a letter that the war has overtaken since the month's close, when it was written, asks at once for
 * what its writer would have asked a month later, which no moving front overtakes (money or stores, where he has any to
 * send). The month's news says what the letter says now.
 *
 * (The pretend wars of 26 December 2026.) The enemy moves between a month's close and his turn. Of six attacks and
 * landings that allies asked great powers for in one night's wars, four were out of date on the day they came: the news
 * read "You owe me a favor. Open a second front: land at Narvik in March. Answer it under DIPLOMACY", the letter itself
 * "Forget what I asked. You still owe me the favor", and a month later the ally wrote again, for money. Where he has
 * nothing to send, and for any other letter the war overtook before he could read it, the ally takes it back that day
 * (`askGone`): nothing lies on his table, and the news line says why.
 */
export function lettersArrive(g: Game): void {
  const B = g.council, me = g.human;
  if (!meetingOn(g) || !me || !B?.letters?.length) return;
  // (The month's news says what the letter says now.)
  const news = (l: AllyLetter, text: string, head?: string, place = false): void => {
    const was = theWords(`A letter from ${The(g, l.nat)}`);
    for (let i = g.headlines.length - 1; i >= 0 && g.headlines[i].turn >= g.turn - 1; i--) {
      const h = g.headlines[i];
      if (h.nat !== l.nat || h.head !== was) continue;
      h.text = theWords(text);
      if (head) h.head = theWords(head);
      if (!place) delete h.region;
      break;
    }
  };
  const back = new Set<AllyLetter>();
  for (const l of B.letters) {
    if (l.turn !== g.turn) continue;
    // (Its writer fell or left him between the month's close and his turn, or the last enemy the two shared did: the letter
    // never reaches his table, `lettersNow`, and the news that announced it says so. A pretend Mexico read "France writes
    // to you: "I am hard pressed, and your army has not attacked at all." Answer it under DIPLOMACY" in the month Germany
    // fell, and found nothing under DIPLOMACY to answer.)
    if (!letterStands(g, l)) {
      back.add(l);
      const who = Name(g, l.nat);
      news(l, !g.nations[l.nat]?.alive ? `${who} wrote to you before it fell. Its letter needs no answer.` : !stillAlly(g, l.nat) ? `${who} wrote to you while it was your ally. Its letter needs no answer.` : `${who} wrote to you for help. ${NO_FOE} Its letter needs no answer.`);
      if (l.call) callBack(g, false);
      continue;
    }
    const gone = askGone(g, l);
    // (A letter that stands is worded by the day's map as well, and the news with it: Italy's call counted "18 of Britain's
    // divisions in front of me" in a pretend Thailand's news and 22 in the letter itself, the enemy having moved between.)
    if (!gone) { news(l, `${Name(g, l.nat)} writes to you: "${letterWords(g, l)}" Answer it under DIPLOMACY.`, undefined, true); continue; }
    let ask: PledgeTerm | null = null;
    if (l.call && placeGone(g, l)) ask = callAnew(g, l);
    else if (l.due && placeGone(g, l)) {
      const owed = B.pledges.find((x) => !x.end && x.kind === 'favor' && x.by === me && x.to === l.nat);
      if (owed) { owed.back = 1; ask = favorAsks(g, owed, l.turn).find((x) => x.kind === 'goods') ?? null; }
    }
    // (A call to a player whose own country the enemy has entered is taken back whatever it asks: a pretend Romania's call
    // from Germany was reworded for money on the day the Soviet army crossed its border, and the month's news read
    // "Germany writes to you: "The enemy stands in your own country now. Forget what I asked."")
    if (ask && !askGone(g, { ...l, asks: [ask] })) {
      l.asks = [ask];
      news(l, `${Name(g, l.nat)} writes to you: "${letterWords(g, l)}" Answer it under DIPLOMACY.`);
      continue;
    }
    // (Nothing else to ask of him: the ally takes the letter back on the day it comes, as it would as the month closes, and
    // the news says so in the letter's place. It lay on his table for a month with one button, PUT IT AWAY, his list of
    // things to do said "ITALY WRITES TO YOU", and the news told him twice, a month apart, to forget what it had asked.)
    back.add(l);
    news(l, `${Name(g, l.nat)} wrote to you, and the war overtook its letter before it reached you: "${gone}"`, `${Name(g, l.nat)} takes back its letter`);
    if (l.call) callBack(g);
    else if (l.due) favorBack(g, l.nat);
  }
  if (back.size) { B.letters = B.letters.filter((l) => !back.has(l)); if (!B.letters.length) delete B.letters; }
}
export function put(g: Game, l: AllyLetter): void {
  const B = council(g);
  (B.letters ??= []).push(l);
  B.wrote = g.turn;
  headline(g, 'info', `${Name(g, l.nat)} writes to you: "${letterWords(g, l)}" Answer it under DIPLOMACY.`, l.nat, l.asks[0].at, { head: `A letter from ${The(g, l.nat)}` });
}

/**
 * What an ally would ask of the player: an attack that takes weight off it, or goods it is short of and he has.
 * `least`: what it would settle for where he owes it (a favor called in): anything of his that is of some use to it.
 * `favor`: where it calls in a favor, the bounds on the goods it asks for: the largest amount that is worth no more than
 * `fair` to it (the smallest there is where even that is worth more), and no more a month than the `amt` it sent him for
 * the favor, where it sent goods; `sure`: goods before any attack; `months`: over so many months, where he leaves sooner
 * than goods are usually sent for.
 */
export function wantsOfYou(g: Game, nat: string, least = false, favor?: { fair: number; amt?: number; sure?: boolean; months?: number }): PledgeTerm[] {
  const me = g.human!, out: { x: PledgeTerm; v: number }[] = [], months = favor?.months ?? M.goods.months;
  for (const good of ['pp', 'oil', 'sup'] as Good[]) {
    const most = canSend(g, me, good), sizes = [10, 5, 3, 2, 1].filter((a) => a <= most && a <= (favor?.amt ?? a));
    const amt = !favor ? sizes[0] : sizes.find((a) => goodsWorth(g, nat, good, a, months) <= favor.fair) ?? sizes[sizes.length - 1];
    if (!amt || !wayOpen(g, me, nat)) continue;
    const x: PledgeTerm = { kind: 'goods', good, amt, months };
    out.push({ x, v: offered(g, nat, x).v });
  }
  // (His own staff's reading of what his army could take: he is asked for nothing it calls hopeless.)
  for (const b of blowsOf(g, me, staffsOf(g, me), true)) {
    const foe = fieldCtrl(g, b.target);
    if (!foesWith(g, nat).includes(foe) || b.odds < 1.3) continue;
    const x: PledgeTerm = { kind: 'strike', at: b.target.id, enemy: foe, by: g.turn + 2 };
    out.push({ x, v: offered(g, nat, x).v });
  }
  // (A second front of his own: a mainland shore a force of his on a quay could sail for, where he sees no large army.)
  if (landingsOn(g)) {
    const could: { r: Region; w: number }[] = [];
    const seen = armiesSeen(g, me);
    for (const id of shoresOfMine(g)) {
      const r = g.regions[id], foe = fieldCtrl(g, r), w = worthTo(g, me, r);
      if (r.overseas || !r.nb.length || !foesWith(g, nat).includes(foe) || facing(g, nat, foe) < M.table.face || blowAt(g, me, id)) continue;
      if (seen.reduce((s, a) => (a.reg === id && !a.mine ? s + a.corps : s), 0) >= M.land.force) continue;
      could.push({ r, w });
    }
    // (And of those the one worth most that his own staff would give a fair chance: he is asked for no landing it calls hopeless either.)
    const best = could.sort((a, b) => b.w - a.w || a.r.id - b.r.id).find((c) => fairLanding(g, c.r.id)) ?? null;
    if (best) { const x: PledgeTerm = { kind: 'strike', at: best.r.id, enemy: fieldCtrl(g, best.r), by: g.turn + 3 }; out.push({ x, v: offered(g, nat, x).v + 0.5 }); }
  }
  // (From one who is leaving it takes whatever there is: less than is worth a letter is still more than nothing.)
  const fit = out.filter((o) => o.v >= (favor?.months !== undefined ? 0.01 : least ? M.letters.least : 1)).sort((a, b) => b.v - a.v);
  // (`sure`: goods before any attack, where there are goods he could send. The four it wants most were all attacks.)
  const sure = favor?.sure ? fit.filter((o) => o.x.kind === 'goods') : [];
  return (sure.length ? sure : fit).slice(0, 4).map((o) => o.x);
}
/** What an ally would do for it: the best it could shake on, a landing from the sea before an attack by land. */
export function wouldGive(g: Game, nat: string, ask: PledgeTerm): PledgeTerm | null {
  const by = g.turn + 3, tries: PledgeTerm[] = [
    ...landFoes(g, nat).map((e) => landAsk(g, e)), ...shoresFor(g, nat, 3).map((id) => shoreAsk(g, id)),
    ...placesFor(g, nat, 'strike', 3).map((id): PledgeTerm => ({ kind: 'strike', at: id, enemy: fieldCtrl(g, g.regions[id]), by })),
    ...busyFoes(g, nat).slice(0, 2).map((enemy): PledgeTerm => ({ kind: 'busy', enemy, by })),
  ];
  // (Somewhere else before the very place it asks him to attack: a blow there is worth something to him only where his own
  // fails. A pretend Germany, 26 December 2026, read Romania's "Attack Moldavia in September, and I will attack Moldavia
  // in October.")
  const there = (x: PledgeTerm): boolean => x.at !== undefined && x.at === ask.at;
  return [...tries.filter((x) => !there(x)), ...tries.filter(there)].find((x) => { const w = weigh(g, nat, [x], [ask]); return !w.stop && !w.going && w.sum >= 0; }) ?? null;
}

/**
 * A letter the war has overtaken since it was written, in the ally's own words: the attack it asks for is on a place a
 * friend holds by now, or one his army can no longer come at (no front of his touches it, and it is no shore his staff
 * would give a landing a fair chance); the troops it asks for are for a place whose ground the enemy holds by now, where a
 * promise of them would fall away as well. Null while the ask stands.
 * Such a letter asks nothing of him any more: he can only put it away, and as the month closes the ally takes it back.
 *
 * (A pretend Hungary, 26 December 2026.) Germany called: "Attack Bessarabia in August." The Soviet Union took the ground
 * between, and the same letter read "Land at Bessarabia in August" a month on, a landing from the sea Hungary could never
 * make. Yes would have cost it its word, no was a call refused, and silence cost it 13 with Germany. A pretend Romania's
 * read "Land at Volhynia", which has no shore, on the day it came: the enemy had moved between the month's close, when it
 * was written, and Romania's turn.
 */
export function askGone(g: Game, l: AllyLetter): string | null {
  // (And a call for help is taken back once the enemy stands in his own country: nobody asks more of him then, as his page
  // says. A pretend Germany that gave no orders read "NOBODY ASKS MORE" beside Italy's call for money, written the month
  // before the Soviet army crossed its border, and a month later the news said that it had never answered.)
  return placeGone(g, l) ?? wayGone(g, l) ?? (l.call && nameOn(g) && homeInvaded(g, g.human!) ? 'The enemy stands in your own country now. Forget what I asked.' : null);
}
/**
 * Money or stores it asked for, and no road or sea lane between the two is open any more: nothing he sent could arrive
 * (`send`), and a promise of it would fall away in its second month.
 *
 * (A pretend Thailand, 26 December 2026.) Italy called: "If your army cannot come, send me 500 in money a month for 3
 * months." Germany had fallen between the month's close, when Italy wrote, and Thailand's turn, and the lanes to Italy
 * with it. Thailand gave its word, the news said "Nothing went to Italy this month: no road or sea lane is open", and a
 * month later the promise fell away: a call that no answer could have met.
 */
function wayGone(g: Game, l: AllyLetter): string | null {
  const a = l.asks[0];
  if (a.kind !== 'goods' || wayOpen(g, g.human!, l.nat)) return null;
  return `I asked for your ${a.good === 'pp' ? 'money' : a.good === 'oil' ? 'oil' : 'supplies'}. No road and no sea lane is open between us now. Forget what I asked.${l.due ? ' You still owe me the favor.' : ''}`;
}
function placeGone(g: Game, l: AllyLetter): string | null {
  const a = l.asks[0], me = g.human!;
  if (a.at === undefined || (a.kind !== 'strike' && a.kind !== 'lend')) return null;
  const own = fieldCtrl(g, g.regions[a.at]), still = l.due ? ' You still owe me the favor.' : '';
  if (a.kind === 'lend') return allied(g, l.nat, own) ? null : `I asked for your troops at ${at(g, a.at)}. The enemy holds the ground there now. Forget what I asked.${still}`;
  // (A place he took himself in the meantime is the attack it asked for: his yes is still worth giving.)
  if (own === me) return null;
  if (!atWar(g, me, own)) return `I asked for your attack on ${at(g, a.at)}. It is in friendly hands now. Forget what I asked.${still}`;
  if (blowAt(g, me, a.at) || (landingsOn(g) && fairLanding(g, a.at))) return null;
  // (A landing it asked for, and a sea on the way has closed since: the enemy's fleets sail before his own. It says so,
  // where "the war has moved on" told a pretend Britain nothing: the Soviet Union had asked for a landing in Gascony at
  // the month's close, and by Britain's turn the enemy had 19 in the English Channel to its 7.)
  const shut = landingsOn(g) ? seaShutTo(g, a.at) : -1;
  if (shut >= 0) return `I asked for your landing at ${at(g, a.at)}. ${seaHead(g.seas[shut].name)} ${seaIs(g.seas[shut].name)} closed to your troopships now. Forget what I asked.${still}`;
  // (Or a landing his own staff gives no fair chance any more: it says which of its two tests the shore fails now. A pretend
  // Britain read "Open a second front: land at Narvik in March" in the news and, in the letter itself the same day, "The
  // war has moved on, and your army can no longer come at it." Its army could come at Narvik as well as the day before:
  // Germany had moved first, and Britain's staff no longer expected a force landed there to be still ashore three months on.)
  const L = landingsOn(g) ? landingRead(g, a.at) : null;
  if (L) return `I asked for your landing at ${at(g, a.at)}. Your own staff ${L.take < M.land.fair ? 'no longer gives a landing there a fair chance' : 'would no longer expect a force landed there to be still ashore three months on'}. Forget what I asked.${still}`;
  return `I asked for your attack on ${at(g, a.at)}. The war has moved on, and your army can no longer come at it. Forget what I asked.${still}`;
}
/** The sea whose closing keeps his troopships from a shore: a force of his on a quay has a lane there but for it. -1 where no quay of his is barred that way. */
function seaShutTo(g: Game, shore: number): number {
  const me = g.human!, t = g.regions[shore];
  if (g.nations[me].sealift <= 0) return -1;
  const foot = (r: Region): number => r.units.filter((c) => c.nat === me && !c.dead && c.kind !== 'fort').length;
  for (const q of g.regions.filter((r) => r.port && r.seas.length > 0 && foot(r) >= 2).sort((a, b) => foot(b) - foot(a) || a.id - b.id)) {
    const bar = laneBar(g, me, q, t);
    if (bar.kind === 'sea') return bar.sea;
  }
  return -1;
}

/**
 * What the player's own staff makes of the attack or the landing a letter asks him for, said on the button that gives
 * his word: one sentence, in his landing card's and his attack card's own figures. Nothing where it asks for goods.
 */
export function staffOn(g: Game, l: AllyLetter): string {
  const a = l.asks[0], me = g.human!;
  if (a.kind !== 'strike' || a.at === undefined) return '';
  const where = at(g, a.at), b = blowAt(g, me, a.at);
  if (b) return `Your staff gives an attack on ${where} odds of ${b.odds.toFixed(1)} to 1 today.`;
  if (!landingsOn(g)) return '';
  const L = landingRead(g, a.at);
  if (!L) return `Your staff sees no force of yours on a quay that could sail for ${where} today.`;
  const force = `the ${['no', 'one', 'two', 'three', 'four', 'five'][L.corps] ?? L.corps} corps on your quay`, pct = Math.min(99, Math.max(1, Math.round(L.take * 100)));
  const take = L.take >= 0.9995 ? `is sure ${force} could take ${where} today` : L.take <= 0.0005 ? `gives ${force} no chance to take ${where} today` : `gives ${force} about ${pct} in 100 to take ${where} today`;
  // (What comes after is said of a beach it could take.)
  const after = L.take <= 0.0005 ? '' : L.after === 'holds' ? ', and would expect to hold it' : L.after === 'even' ? ', and calls holding it an even thing' : L.after === 'lost' ? ', and would not expect them to be still ashore three months on' : '';
  return `Your staff ${take}${after}.`;
}

/** A letter in the ally's words. */
export function letterWords(g: Game, l: AllyLetter): string {
  const gone = askGone(g, l);
  if (gone) return gone;
  if (l.call) return callWords(g, l);
  const a = l.asks[0], G = l.gives[0];
  const ask = a.kind === 'goods' ? (a.months === 1 ? `Send me ${goodsWords(a.good!, a.amt!)} this month` : `Send me ${goodsWords(a.good!, a.amt!)} a month for ${a.months} months`) : `${blowAt(g, g.human!, a.at!) || !landingsOn(g) ? 'Attack' : 'Open a second front: land at'} ${at(g, a.at!)} in ${monthName(a.by!)}`;
  if (l.due) { const out = leavingIn(g); return out !== null ? `You leave us in ${monthName(out)}, and you still owe me a favor. ${ask}.` : `You owe me a favor. ${ask}.`; }
  if (G.kind === 'land') return `${ask}, and I will land ${G.at !== undefined ? `at ${at(g, G.at)}` : `by sea against ${The(g, G.enemy!)}`}, in ${monthName(G.by!)} at the latest.`;
  // (The very place it asks him to attack, where it had nowhere else to offer: it says so in as many words.)
  const where = G.kind === 'busy' ? The(g, G.enemy!) : G.at === a.at ? 'there too' : at(g, G.at!);
  return `${ask}, and I will attack ${where}${G.by !== undefined && a.kind !== 'goods' && G.by === a.by ? ' the same month' : ` in ${monthName(G.by!)}`}.`;
}

function turnedDown(g: Game, l: AllyLetter): void {
  const v = l.due ? council(g).pledges.find((x) => !x.end && x.kind === 'favor' && x.by === g.human && x.to === l.nat) : undefined;
  if (!v) return;
  close(g, v, 'broken');
  headline(g, 'event', `${Name(g, l.nat)} called in the favor you owe it, and you turned it down. It will ask for more next time.`, l.nat, undefined, { head: `You broke your word to ${The(g, l.nat)}` });
}

/** The player's answer to a letter. Returns what is said of it. */
export function answerLetter(g: Game, id: number, yes: boolean): string {
  const B = council(g), l = B.letters?.find((x) => x.id === id), me = g.human!;
  if (!l) return 'That letter has been answered.';
  if (!letterStands(g, l)) {
    B.letters = B.letters!.filter((x) => x !== l);
    if (!B.letters.length) delete B.letters;
    if (l.call) callBack(g, false);
    return `The letter from ${The(g, l.nat)} needs no answer any more. Nothing is held against you.`;
  }
  // (Read before the letter leaves the table: a letter the war has overtaken binds nobody, whatever he answers.)
  const gone = askGone(g, l);
  B.letters = B.letters!.filter((x) => x !== l);
  if (!B.letters.length) delete B.letters;
  if (gone) { if (l.call) callBack(g); else if (l.due) favorBack(g, l.nat); return `${Name(g, l.nat)} takes its letter back. Nothing is held against you.`; }
  if (l.call) return answerCall(g, l, yes);
  if (!yes) { turnedDown(g, l); return l.due ? `You turn ${The(g, l.nat)} down. It counts as a broken word.` : `You turn ${The(g, l.nat)} down. It bears no grudge.`; }
  if (l.due) {
    const owed = B.pledges.find((x) => !x.end && x.kind === 'favor' && x.by === me && x.to === l.nat);
    // (The favor is settled by the promise he gives for it, and his word is kept, or broken, when that promise is. It
    // counted as kept on the day he said yes and again on the day he delivered: Italy, five favors paid, read "You kept
    // your word to it, 10 times", and a yes he then went back on had earned him a kept word first.)
    if (owed) { owed.end = 'kept'; owed.ended = g.turn; }
    B.pledges.push(...l.asks.map((x) => write(g, me, l.nat, B.next++, x)));
    return `You agree. ${Name(g, l.nat)} counts on you.`;
  }
  // (The ally weighs its own offer again on the day it is answered.)
  const w = weigh(g, l.nat, l.gives, l.asks);
  // (Its reason in its own words, marked as such: "The United States has thought better of it. I have no force within reach
  // of Aomori that could take it." read as if the player's own staff were speaking.)
  if (w.stop || w.sum < -1) return `${Name(g, l.nat)} has thought better of it. ${w.stop ? `It says: "${w.stop}"` : 'Too much has changed since it wrote.'}`;
  const deal = B.next++, R = readingOf(g, l.nat);
  for (const x of l.gives) { const v = write(g, l.nat, me, deal, x); if (w.odds !== undefined) v.odds = Math.round(w.odds * 100); v.fear = Math.round(R.fear * 100); B.pledges.push(v); }
  for (const x of l.asks) B.pledges.push(write(g, me, l.nat, deal, x));
  return `You shake hands with ${The(g, l.nat)}.`;
}
