// America's patience (release 2; Brian's choice of 15 December 2026, 14:09Z: "Events on the map decide" what brings
// America into the war when Japan never attacks it). Until now the entry was dated: December 1941 at every stop of the
// history dial, whatever stood on the map, against the game's own rule that the field decides and never the calendar.
// Where this rule reads, the entry comes the month America's patience is used up, and what uses it up is on the map:
// the ground the aggressors hold that is not theirs, American ships sunk on the convoy routes, and war made on America.
// Think of a bathtub: every country that falls opens the tap a little wider, a sunk ship is a bucket thrown in, the
// plug lets a little out each month while America is at peace, and when the tub is full America is in the war.
// Everything is in data/campaign/roused.json; the count is kept in the campaign's flags, so a save has no new field.
// Behind its own switch (the flag 'roused'), and only in the grand campaign at the stops that keep no book. With the
// switch off, or at stops 1 and 2, nothing here is read or written and every war is what it was.

import data from '../../data/campaign/roused.json';
import type { Game, Nation } from './types';
import { atWar, bloc, headline, newsName } from './game';
import { byHand } from './depth';
import { stopOf } from './history';
import { farOn } from './world';
import { NAVY, atSea, zoneOf } from './navy';
import { armHooks } from './armhooks';
import { noScript } from './noscript';

interface Rules {
  nation: string; stops: number[];
  aggressors: { bloc: 'axis' | 'allies'; also: string[] };
  lived: Record<string, Record<string, number>>;
  perVP: number; calm: number;
  late: { share: number; most: number };
  struck: number;
  ships: { routes: string[]; share: number; escorted: number; tons: number; jolt: number };
  marks: { forward: number; protest: number; escort: number; arming: number };
  says: Record<string, string>;
  /** The foreign office's card, in the third person and in the second (words only). */
  card: { manyYears: number; sides: Record<string, string>; them: Record<string, string>; you: Record<string, string> };
}
export const ROUSED = data as unknown as Rules;

const K = `roused:${ROUSED.nation}`;
/** The flag the navy's fleet rows wait on (far-world.json 'mark'): the month the fleet is ordered forward. */
export const ROUSED_FORWARD = 'roused:forward';
const FULL = 100;
const clamp = (x: number, a: number, b: number): number => Math.max(a, Math.min(b, x));
const round2 = (x: number): number => Math.round(x * 100) / 100;
const fill = (line: string, words: Record<string, string>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => words[k] ?? m);

/** The switch as set (the options row). */
export const rousedSet = (g: Game): boolean => g.flags.roused === 1;
/** Switches America's patience on or off in a campaign under way. What it has counted stays in the campaign. */
export function setRoused(g: Game, on: boolean): boolean {
  if (on) g.flags.roused = 1;
  else delete g.flags.roused;
  return rousedSet(g);
}
/**
 * True where the rule reads: the switch on, the grand campaign before its last act, at a stop that keeps no book.
 * (Not where Anything goes has no script, noscript.ts: there nobody is an aggressor by name, no event waits on the
 * meter, and America's army, industry and fleets go by that campaign's own deal, so the meter stood at nought for
 * years beside a card that promised an entry into the war which never came. It is neither counted nor shown there.)
 */
export const rousedOn = (g: Game): boolean =>
  g.flags.roused === 1 && g.flags.open === 1 && !((g.flags.dom ?? 0) > 0) && ROUSED.stops.includes(stopOf(g)) && !noScript(g);

const nation = (g: Game): Nation | null => g.nations[ROUSED.nation] ?? null;
/** True once the nation stands in an alliance: its patience has nothing more to say. */
const entered = (U: Nation): boolean => U.alive && !U.dormant && bloc(U) !== null;
/** A country whose conquests and raiders wear the patience: a member of the aggressors' bloc, or one named beside it. */
const aggressor = (n: Nation | undefined): n is Nation => !!n && n.alive && !n.dormant && (bloc(n) === ROUSED.aggressors.bloc || ROUSED.aggressors.also.includes(n.id));

/** Patience used up, 0 to 100 (0 where nothing has been counted). */
export const rousedAt = (g: Game): number => g.flags[K] ?? 0;
/** The nation's ships sunk so far. */
export const rousedShips = (g: Game): number => g.flags[`${K}:ships`] ?? 0;

/**
 * The victory points each aggressor holds of ground that is not its own side's, weighed ('lived': a hold the nation
 * had long lived with counts at its share). The nation's own ground counts as any other's.
 */
export function rousedThreat(g: Game): Record<string, number> {
  const out: Record<string, number> = {};
  for (const r of g.regions) {
    if (!r.vp || r.ctrl === r.owner) continue;
    const H = g.nations[r.ctrl];
    if (!aggressor(H)) continue;
    const O = g.nations[r.owner], hb = bloc(H);
    if (O && hb !== null && hb === bloc(O)) continue;
    out[H.id] = (out[H.id] ?? 0) + r.vp * (ROUSED.lived[H.id]?.[r.owner] ?? 1);
  }
  return out;
}

/** The month's wear by cause, before the mending: each aggressor's conquests. */
const wear = (g: Game): Record<string, number> => Object.fromEntries(Object.entries(rousedThreat(g)).map(([id, vp]) => [id, vp * ROUSED.perVP]));
/** What mends each month: nothing once the nation is at war with anybody. */
const mend = (U: Nation): number => (U.atWar.length ? 0 : ROUSED.calm);
/** The aggressor whose conquests wear it most this month, or null. */
const worst = (g: Game, parts: Record<string, number> = wear(g)): Nation | null => {
  const top = Object.entries(parts).sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1))[0];
  return top ? g.nations[top[0]] ?? null : null;
};
/** The aggressor that has worn it most since the count began (the conquests, not the ships), or this month's. */
const worstEver = (g: Game): Nation | null => {
  const ever = Object.keys(g.nations).map((id) => [id, g.flags[`${K}:by:${id}`] ?? 0] as [string, number]).filter(([, v]) => v > 0)
    .sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1))[0];
  return ever ? g.nations[ever[0]] ?? null : worst(g);
};

/** Patience is used up: noted once, with the month. */
function full(g: Game): void {
  g.flags[K] = FULL;
  if (g.flags[`${K}:full`] === undefined) g.flags[`${K}:full`] = g.turn;
}

/** The count's first month in this campaign: an older war begins with what its present hold would have used up ('late'). */
function begin(g: Game, U: Nation): void {
  if (g.flags[`${K}:at`] !== undefined) return;
  g.flags[`${K}:at`] = g.turn;
  g.flags[K] = opening(g, U, g.turn);
}
/** What the count opens with in a month ('late': an older war begins with what its present hold would have used up). Pure. */
function opening(g: Game, U: Nation, turn: number): number {
  const months = turn - 2;
  const pace = Object.values(wear(g)).reduce((a, b) => a + b, 0) - mend(U);
  return months > 0 && pace > 0 ? round2(clamp(pace * months * ROUSED.late.share, 0, ROUSED.late.most)) : 0;
}

/**
 * The raider on a convoy route: the aggressor at war with the route's country whose fleets at sea on the route carry
 * most submarines, then most ships; where none is out there now, the one with most submarines in all its navy.
 */
function raiderOn(g: Game, to: string, seas: string[]): { nat: Nation; boats: boolean } | null {
  const zones = seas.map((k) => zoneOf(g, k));
  let best: { nat: Nation; boats: boolean } | null = null, most = -1;
  for (const n of Object.values(g.nations)) {
    if (!aggressor(n) || !atWar(g, n.id, to)) continue;
    let out = 0, ss = 0, all = 0;
    for (const f of g.fleets) {
      if (f.nat !== n.id) continue;
      const boats = f.ships.ss ?? 0;
      let ships = 0;
      for (const v of Object.values(f.ships)) ships += (v as number) ?? 0;
      ss += boats; all += ships;
      if (atSea(f) && zones.includes(f.zone)) out += boats * 1000 + ships;
    }
    const score = out * 1e6 + ss * 1000 + all;
    if (score > most) { most = score; best = { nat: n, boats: ss > 0 }; }
  }
  return best;
}

/** Last month's sinkings on the routes named: the nation's own ships among them, by the tons the convoy war sank. */
function shipsMonth(g: Game, U: Nation): void {
  const S = ROUSED.ships;
  for (const id of S.routes) {
    const route = NAVY.convoys.find((x) => x.id === id), rec = g.convoys?.[id];
    if (!route || !rec || rec.turn !== g.turn - 1 || !(rec.tons > 0)) continue;
    const by = raiderOn(g, route.to, route.zones);
    if (!by || atWar(g, U.id, by.nat.id)) continue;
    const escorted = g.flags[`${K}:mark:escort`] !== undefined;
    const tons = (g.flags[`${K}:tons`] ?? 0) + rec.tons * S.share * (escorted ? S.escorted : 1);
    const n = Math.floor(tons / S.tons);
    g.flags[`${K}:tons`] = Math.round(tons - n * S.tons);
    if (n <= 0) continue;
    g.flags[`${K}:ships`] = rousedShips(g) + n;
    g.flags[`${K}:ships:${by.nat.id}`] = (g.flags[`${K}:ships:${by.nat.id}`] ?? 0) + n;
    g.flags[K] = round2(clamp(rousedAt(g) + n * S.jolt, 0, FULL));
    const T = g.nations[route.to];
    // (To the nation's own player it is news of home, which his month's card shows: an 'event' with no title of its
    // own is left to the newsreel, and he never read it on his card. To everybody else it is the line it was.)
    headline(g, g.human === U.id ? 'info' : 'event', fill(n === 1 ? ROUSED.says.ship : ROUSED.says.shipsMany, { Adj: by.nat.adj, raiders: by.boats ? 'submarines' : 'raiders', n: String(n), to: T ? newsName(T) : route.to }), U.id);
  }
}

/** The marks the count has passed, each told once. */
function marksMonth(g: Game, U: Nation): void {
  const at = rousedAt(g), M = ROUSED.marks, who = worst(g) ?? worstEver(g);
  const pass = (name: keyof Rules['marks']): boolean => {
    if (at < M[name] || g.flags[`${K}:mark:${name}`] !== undefined) return false;
    g.flags[`${K}:mark:${name}`] = g.turn;
    return true;
  };
  // (The fleet's order is the navy's to carry out and to tell: its rows wait on the flag, navy.ts, which leaves a
  // player who runs his navy himself to base his own fleets. Off the far side there is no Pearl Harbor on the map.)
  if (pass('forward') && farOn(g) && U.alive && !U.dormant) g.flags[ROUSED_FORWARD] = g.turn;
  const name = who ? newsName(who) : 'the Axis';
  // (A month that passes more than one mark tells the last of them, and the month patience is used up tells none: the
  // entry is that month's news.)
  // (Each mark's news has a title of its own, display only: the month's card of a player it touches, the nation's own
  // first, heads the line with it as a band of news, where a line without one was left to the newsreel.)
  let news: string | null = null, head = '';
  if (pass('protest')) { news = fill(ROUSED.says.protest, { who: name }); head = ROUSED.says.protestHead; }
  if (pass('escort')) {
    const route = ROUSED.ships.routes.map((id) => NAVY.convoys.find((x) => x.id === id)).find((x) => !!x && !!g.nations[x.to]?.alive && g.nations[x.to].atWar.length > 0);
    news = route ? fill(ROUSED.says.escort, { to: newsName(g.nations[route.to]) }) : fill(ROUSED.says.escortNone, { who: name });
    head = route ? ROUSED.says.escortHead : ROUSED.says.escortNoneHead;
  }
  if (pass('arming')) { news = fill(ROUSED.says.arming, { who: name }); head = ROUSED.says.armingHead; }
  if (news !== null && at < FULL) headline(g, 'event', news, U.id, undefined, head ? { head } : undefined);
}

/** War with an aggressor, read the day it comes and again as each month opens: a member of the bloc uses patience up; one outside it costs 'struck' once. */
function warRead(g: Game, U: Nation): void {
  const foes = U.atWar.map((id) => g.nations[id]).filter(aggressor);
  if (!foes.length) return;
  if (foes.some((n) => bloc(n) === ROUSED.aggressors.bloc)) { full(g); return; }
  if (g.flags[`${K}:struck`] !== undefined) return;
  g.flags[`${K}:struck`] = g.turn;
  g.flags[K] = round2(clamp(rousedAt(g) + ROUSED.struck, 0, FULL));
}

/**
 * The month's opening (diplomacy.ts monthlyDiplomacy, before history's events are read): the month's wear and mending,
 * last month's sinkings, the marks passed, and whether patience is used up. Nothing where the rule does not read.
 */
export function rousedMonth(g: Game): void {
  if (!rousedOn(g)) return;
  const U = nation(g);
  if (!U || (!U.alive && !U.dormant)) return;
  // (Once the nation stands in an alliance, by whatever road, its patience has nothing more to say, and the events
  // that wait on it wait no longer: a computer's America at war with a member of the Axis joins the Allies as the
  // month opens, world.ts, and its war with the rest of the Axis follows by the entry's own event.)
  if (entered(U)) { if (g.flags[`${K}:full`] === undefined) full(g); return; }
  begin(g, U);
  if (g.flags[`${K}:full`] === undefined) {
    const parts = wear(g);
    let sum = 0;
    for (const [id, v] of Object.entries(parts)) { sum += v; g.flags[`${K}:by:${id}`] = round2((g.flags[`${K}:by:${id}`] ?? 0) + v); }
    g.flags[K] = round2(clamp(rousedAt(g) + sum - mend(U), 0, FULL));
  }
  if (g.flags[`${K}:full`] === undefined) shipsMonth(g, U);
  warRead(g, U);
  marksMonth(g, U);
  if (rousedAt(g) >= FULL) full(g);
}

/** The day a war is declared (diplomacy.ts warDiplomacy): a war on the nation is read at once. */
export function rousedWar(g: Game): void {
  if (!rousedOn(g)) return;
  const U = nation(g);
  if (!U || !U.alive || U.dormant || !U.atWar.length) return;
  begin(g, U);
  if (!entered(U)) { warRead(g, U); if (rousedAt(g) >= FULL) full(g); }
  // (An entry some other road made, a pact's or the player's own: the countries that follow America still follow it.)
  else if (U.atWar.some((id) => { const n = g.nations[id]; return !!n && bloc(n) === ROUSED.aggressors.bloc; })) full(g);
}

/**
 * For an event that carries 'roused' (its date is the nation's entry): null where the rule does not read, and the
 * event keeps its date; else whether its day has come, which is the day patience was used up.
 */
export function rousedDue(g: Game, of: string | undefined): boolean | null {
  if (of === undefined || of !== ROUSED.nation || !rousedOn(g)) return null;
  return g.flags[`${K}:full`] !== undefined;
}

/** The words of an entry that patience brought, for an event that carries 'roused': null where the rule does not read. */
export function rousedWords(g: Game, of: string | undefined): string | null {
  if (rousedDue(g, of) !== true) return null;
  const U = nation(g);
  const foe = U ? U.atWar.map((id) => g.nations[id]).find((n) => aggressor(n) && bloc(n) === ROUSED.aggressors.bloc) : undefined;
  if (foe) return fill(ROUSED.says.entryWar, { Foe: newsName(foe) });
  const who = worstEver(g), n = rousedShips(g);
  return fill(ROUSED.says.entry, { who: who ? newsName(who) : 'the Axis', ships: n > 0 ? fill(ROUSED.says.entryShips, { n: String(n), s: n === 1 ? '' : 's' }) : '' });
}

/** What the foreign office shows of it. */
export interface RousedView {
  nation: string; name: string;
  /** Patience used up, 0 to 100, and what a month adds at today's pace (below zero: it is mending). */
  at: number; rise: number;
  /** Who wears it, most first: the country, its name, and its share of the month's wear. */
  parts: { nat: string; name: string; rise: number }[];
  /** What mends each month, the nation's ships sunk, what each costs, and the months left at this pace (-1: never). */
  calm: number; ships: number; jolt: number; months: number;
  /** The marks still ahead, nearest first. */
  marks: { at: number; label: string }[];
  /** The headline of the page that shows the lines: one short line, as the screen draws it. */
  head: string;
  /** One sentence for a page's head, and the whole of it in lines. */
  short: string; lines: string[];
  /** True once the nation stands in an alliance (shown to its own player only): the lines say what holds now. */
  over?: boolean;
  /** The title of the page that shows the lines (the bridge's list of rooms). */
  title: string;
}

const tenth = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
/** "Germany", "Germany and Italy", "Germany, Italy and Japan". */
const andList = (names: string[]): string => (names.length < 2 ? names.join('') : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`);

/**
 * America's patience as any player may read it (the bridge's foreign office): how much is used up, how fast it wears
 * and by whose doing, the ships sunk, the marks ahead. Null where the rule does not read. Told in the second person
 * to the player who is the nation ('card.you'), in the third to everybody else ('card.them'). Before the count's first
 * month it shows what the count will open with (nothing is written). Once the nation stands in an alliance the card
 * is closed: null for everybody else, as it was, and for the nation's own player a card that says what holds now
 * ('over'). Words only: nothing here is read by the rule.
 */
export function rousedView(g: Game): RousedView | null {
  if (!rousedOn(g)) return null;
  const U = nation(g);
  if (!U || (!U.alive && !U.dormant)) return null;
  const me = g.human === U.id, C = ROUSED.card, W = me ? C.you : C.them;
  const begun = g.flags[`${K}:at`] !== undefined;
  if (entered(U)) {
    if (!me) return null;
    const side = bloc(U), where = (side && C.sides[side]) || 'your allies';
    const foes = U.atWar.map((id) => g.nations[id]).filter((n) => aggressor(n)).map((n) => newsName(n));
    // (Those he is still at peace with, in one sentence: the countries named beside the bloc first, Japan, then the
    // largest armies; three by name and the rest counted.)
    const quiet = Object.values(g.nations).filter((n) => aggressor(n) && !atWar(g, U.id, n.id))
      .sort((a, b) => (ROUSED.aggressors.also.includes(b.id) ? 1 : 0) - (ROUSED.aggressors.also.includes(a.id) ? 1 : 0) || b.armyPeak - a.armyPeak || (a.id < b.id ? -1 : 1))
      .map((n) => newsName(n));
    const named = quiet.length > 3 ? [...quiet.slice(0, 3), fill(W.overMore, { n: String(quiet.length - 3) })] : quiet;
    const lines = [
      fill(W.over, { side: where, foes: foes.length ? fill(W.overFoes, { list: andList(foes) }) : '' }),
      ...(quiet.length === 1 ? [fill(W.overPeace, { name: quiet[0] })] : quiet.length ? [fill(W.overPeaceMany, { list: andList(named) })] : []),
      // (America arms as the war comes closer, armclock.ts: one sentence where that rule reads. Null with its switch off.)
      ...[armHooks.card?.(g, me, true) ?? null].filter((x): x is string => !!x),
    ];
    return { nation: U.id, name: U.name, at: Math.floor(rousedAt(g) * 10 + 1e-6) / 10, rise: 0, parts: [], calm: 0, ships: rousedShips(g), jolt: ROUSED.ships.jolt, months: 0, marks: [], over: true, title: W.page, head: W.overHead, short: lines.join(' '), lines };
  }
  const w = wear(g), calm = mend(U);
  // (before the count's first month: what it will open with, as 'begin' will write it when the month ends)
  const at = begun ? rousedAt(g) : opening(g, U, g.turn + 1);
  const parts = Object.entries(w).filter(([, v]) => v >= 0.05).sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1))
    .map(([id, v]) => ({ nat: id, name: newsName(g.nations[id]), rise: Math.round(v * 10) / 10 }));
  const rise = Object.values(w).reduce((a, b) => a + b, 0) - calm;
  const months = at >= FULL ? 0 : rise > 0.05 ? Math.max(1, Math.ceil((FULL - at) / rise)) : -1;
  const M = ROUSED.marks, far = farOn(g) && U.alive && !U.dormant && !byHand(g, U.id, 'navy');
  const ahead: { at: number; label: string }[] = [
    ...(far && g.flags[`${K}:mark:forward`] === undefined ? [{ at: M.forward, label: W.forward }] : []),
    ...(g.flags[`${K}:mark:protest`] === undefined ? [{ at: M.protest, label: W.protest }] : []),
    ...(g.flags[`${K}:mark:escort`] === undefined ? [{ at: M.escort, label: W.escort }] : []),
    ...(g.flags[`${K}:mark:arming`] === undefined ? [{ at: M.arming, label: W.arming }] : []),
    { at: FULL, label: W.join },
  ].filter((m) => m.at > at || m.at === FULL).sort((a, b) => a.at - b.at);
  // (rounded down: 99.7 reads 99, since at 100 the nation is in the war, and a mark not yet passed is not shown as reached)
  const used = at >= FULL ? FULL : Math.floor(at + 1e-6), ships = rousedShips(g);
  const whose = parts.map((p, i) => `${p.name}'s${i === 0 ? ' conquests' : ''} ${tenth(p.rise)}`).join(', ');
  const pace = at >= FULL ? W.full
    : rise > 0.05 ? fill(W.wearing, { rise: tenth(rise), whose, calm: calm > 0 ? fill(W.calmTail, { calm: tenth(calm) }) : '' })
    : parts.length ? fill(W.holding, { whose, calm: tenth(calm) })
    : W.quiet;
  const many = months > C.manyYears, count = { n: String(months), s: months === 1 ? '' : 's' };
  const lines = [
    fill(W.head, { used: String(used) }),
    pace,
    ...(!begun ? [W.first] : []),
    ...(U.atWar.length && at < FULL ? [W.atWar] : []),
    ...(ships > 0 ? [fill(W.ships, { n: String(ships), jolt: tenth(ROUSED.ships.jolt) })] : []),
    ...(many ? [W.years] : months > 0 ? [fill(W.months, count)] : months < 0 ? [W.never] : []),
    ...(at < FULL ? [fill(W.ahead, { marks: ahead.map((m) => `at ${m.at} ${m.label}`).join('; ') }), W.struck] : []),
    // (America arms as the war comes closer, armclock.ts: one sentence where that rule reads. Null with its switch off.)
    ...[armHooks.card?.(g, me, false) ?? null].filter((x): x is string => !!x),
  ];
  const short = at >= FULL ? W.shortFull
    : fill(W.short, { used: String(used), tail: many ? W.shortYears : months > 0 ? fill(W.shortMonths, count) : W.shortHold });
  return { nation: U.id, name: U.name, at: Math.floor(at * 10 + 1e-6) / 10, rise: Math.round(rise * 10) / 10, parts, calm, ships, jolt: ROUSED.ships.jolt, months, marks: ahead, title: W.page, head: lines[0], short, lines };
}

/** What the declare card says of war on the nation, for the country that would declare it: null where the rule does not read. */
export function rousedWarLine(g: Game, by: string, on: string): string | null {
  if (on !== ROUSED.nation || !rousedOn(g)) return null;
  const U = nation(g), B = g.nations[by];
  if (!U || !B || entered(U) || !U.alive || U.dormant) return null;
  return bloc(B) === ROUSED.aggressors.bloc
    ? "This uses America's patience up at once: it joins the Allies and is at war with your whole side."
    : ROUSED.aggressors.also.includes(by)
      ? `America fights you alone at first. Its patience with the Axis loses ${ROUSED.struck} at a stroke and no longer mends, and the day you stand beside the Axis it joins the Allies.`
      : null;
}
