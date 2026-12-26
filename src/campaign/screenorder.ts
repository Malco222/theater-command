// Destroyers sent from one fleet to screen another (release 2). The player's own orders in one press: no rule of the
// sea reads this file, and the computer's admirals never ask it.
//
// (The Pacific playtest of 24 December 2026, America's sheet, find A51: "14 carriers sail with 7 destroyers while 172
// and 184 sit elsewhere ... the only cure offered is SPLIT OFF on one fleet page, sail the piece to the other fleet's
// harbour, then join: three orders over two months, repeated as each carrier arrives. One button wanted.")
//
// One press on the page of a fleet short of destroyers gives those three orders. The destroyers another fleet of his
// can spare beyond its own heavy ships' need are split off as a fleet of their own under his orders (fleets.ts
// detach), brought together with the fleet that wants them as any fleet is moved (navy.ts sail, rebase: at once in
// the same harbour or sea, a month in harbour within a month's steaming, a voyage beyond it), and joined to it
// (fleets.ts merge). Where the join cannot be made the month he presses, the detachment is marked, and as each of his
// months opens (turn.ts beginHuman) it takes the next step by the same reckoning: it joins a fleet lying in the same
// harbour, puts to sea where that fleet is, or follows it to a new base. An order of his own for the detachment ends
// the errand, and so does the loss of the fleet it was sent to; where no way leads to it two months running, the
// errand is given up and the news says so, and the detachment waits in harbour for his order like any fleet of his.
//
// Nothing here moves a ship that his own three orders could not move, or sooner. The marks are two flags for each
// detachment ('screenfor:<id>', 'screenat:<id>'), and a third while it is stuck; a save without them is unchanged.

import { turnToDate } from '../core/ticket';
import { detach, merge, whyNotDetach, whyNotMerge } from './fleets';
import { headline } from './game';
import { seaWhat, seaWhere } from './sea-words';
import { FLEETS, atSea, baseTargets, fleetName, fleetReach, inPassage, rebase, sail, seaWar, shipCount, voyageMonths } from './navy';
import type { Fleet, Game, Region } from './types';

const forKey = (id: number): string => `screenfor:${id}`;
const atKey = (id: number): string => `screenat:${id}`;
const stuckKey = (id: number): string => `screenstuck:${id}`;
const cap = (s: string): string => s[0].toUpperCase() + s.slice(1);
const dds = (n: number): string => `${n} destroyer${n === 1 ? '' : 's'}`;
/** "They join" or "It joins": the pronoun and its verb for so many ships. */
const they = (n: number, verb: string, cap1 = true): string => `${n === 1 ? (cap1 ? 'It' : 'it') : cap1 ? 'They' : 'they'} ${n === 1 ? (verb === 'are' ? 'is' : `${verb}s`) : verb}`;
const vb = (n: number, verb: string): string => (n === 1 ? `${verb}s` : verb);

/** The destroyers a fleet's heavy ships need round them (fleets.json screen.per for each battleship, carrier and cruiser). */
export const screenNeed = (f: Fleet): number => Math.ceil((f.ships.bb + f.ships.cv + f.ships.ca) * FLEETS.screen.per);

/** The fleet a detachment was sent to screen, while its errand stands; null for any other fleet. */
export function screenBound(g: Game, f: Fleet): Fleet | null {
  const to = g.flags[forKey(f.id)];
  return to === undefined ? null : g.fleets.find((x) => x.id === to - 1 && x.nat === f.nat) ?? null;
}

/** The detachments on their way to a fleet, and the destroyers they bring. */
export function screenComing(g: Game, t: Fleet): Fleet[] {
  return g.fleets.filter((f) => f.nat === t.nat && g.flags[forKey(f.id)] === t.id + 1);
}

/** The destroyers a fleet still wants: what its heavy ships need, less those it has and those already on their way to it. */
export function screenWanted(g: Game, t: Fleet): number {
  return Math.max(0, screenNeed(t) - t.ships.dd - screenComing(g, t).reduce((n, f) => n + f.ships.dd, 0));
}

/**
 * The next step that brings fleet `a` to fleet `t` and joins them, by the orders any fleet can be given. `moved`: `a`
 * has come into a new harbour this month by a move of base, and spends the month there.
 */
type Step =
  | { k: 'join' }
  | { k: 'sea'; zone: number }
  | { k: 'port' }
  | { k: 'base'; to: Region; months: number }
  | { k: 'wait' }
  | { k: 'stuck'; why: string };

function step(g: Game, a: Fleet, t: Fleet, moved: boolean): Step {
  if (whyNotMerge(g, a, t) === null) return { k: 'join' };
  if (inPassage(a)) return { k: 'wait' };
  if (a.base === t.base) {
    // The fleet it is sent to is on its way to the harbour they share: it is waited for there.
    if (inPassage(t)) return { k: 'wait' };
    if (atSea(t)) {
      if (moved) return { k: 'wait' };
      return fleetReach(g, a, false, false).includes(t.zone) ? { k: 'sea', zone: t.zone } : { k: 'stuck', why: `No way leads from ${a.port} to the ${g.seas[t.zone]?.name ?? 'sea'} it is on.` };
    }
    return atSea(a) ? { k: 'port' } : { k: 'stuck', why: `The two lie on different sides of ${t.port}.` };
  }
  const to = g.regions[t.base];
  if (!to || !baseTargets(g, a).some((r) => r.id === to.id)) return { k: 'stuck', why: `No open sea leads from ${atSea(a) ? `the ${g.seas[a.zone]?.name ?? 'sea'}` : a.port} to ${t.port}.` };
  return { k: 'base', to, months: voyageMonths(g, a, to) };
}

/** Takes the steps this month allows. 'joined': `a` is part of `t` now. 'way': on a voyage. 'wait': in harbour until next month. 'stuck': no step can be taken. */
function advance(g: Game, a: Fleet, t: Fleet): { out: 'joined' | 'way' | 'wait' | 'stuck'; why?: string } {
  let moved = false;
  for (let k = 0; k < 4; k++) {
    const s = step(g, a, t, moved);
    if (s.k === 'join') return merge(g, a, t) ? { out: 'joined' } : { out: 'stuck', why: 'They could not be joined.' };
    if (s.k === 'wait') return { out: inPassage(a) ? 'way' : 'wait' };
    if (s.k === 'stuck') return { out: 'stuck', why: s.why };
    if (s.k === 'sea') { if (!sail(g, a, s.zone, 'patrol')) return { out: 'stuck', why: `It cannot put to sea for the ${g.seas[s.zone]?.name ?? 'sea'} now.` }; continue; }
    if (s.k === 'port') { if (!sail(g, a, a.home, 'port')) return { out: 'stuck', why: `It cannot make ${a.port} now.` }; continue; }
    if (!rebase(g, a, s.to)) return { out: 'stuck', why: `It cannot make for ${s.to.name} now.` };
    moved = true;
    if (inPassage(a)) return { out: 'way' };
  }
  return { out: 'wait' };
}

/** One fleet's offer of destroyers to another: how many it can spare, and how and when they would join. */
export interface ScreenOffer {
  donor: Fleet;
  /** The destroyers that would go: what it can spare, no more than the other fleet still wants. */
  n: number;
  /** What the donor has beyond its own heavy ships' need. */
  spare: number;
  /** 'now': they join the month he presses. 'month': they lie in harbour this month and join as the next opens. 'voyage': they sail, and join the month they are in. */
  how: 'now' | 'month' | 'voyage';
  /** The turn they join by this reckoning. */
  due: number;
  /** One sentence for the row: how they come and when they join. */
  words: string;
}

/** Why this fleet cannot send destroyers to that one now, or null if it can. */
export function whyNotScreen(g: Game, t: Fleet, donor: Fleet): string | null {
  if (!seaWar(g)) return 'Fleets are split only in the grand campaign.';
  if (donor.id === t.id || donor.nat !== t.nat) return 'Only another fleet of the same navy can send destroyers.';
  if (screenWanted(g, t) <= 0) return `${cap(fleetName(t))} has the destroyers its heavy ships need${screenComing(g, t).length ? ', with those on their way' : ''}.`;
  if (inPassage(donor)) return `${cap(fleetName(donor))} is on a voyage: it is split once it is in.`;
  if (donor.attacked === g.turn) return `${cap(fleetName(donor))} was sent at the enemy this month: it stays where the battle left it until next month.`;
  if (g.flags[forKey(donor.id)] !== undefined) return `${cap(fleetName(donor))} is itself on its way to screen another fleet.`;
  if (donor.stance === 'escort' || donor.stance === 'hunt') return `${cap(fleetName(donor))}'s destroyers are at work ${donor.stance === 'escort' ? 'with the convoys' : 'hunting submarines'}: give it another order first.`;
  const spare = Math.min(donor.ships.dd - screenNeed(donor), shipCount(donor.ships) - 1);
  if (spare <= 0) return `${cap(fleetName(donor))} has no destroyers beyond those its own heavy ships need.`;
  const s = step(g, donor, t, false);
  if (s.k === 'stuck') return s.why;
  return whyNotDetach(g, donor, { dd: Math.min(spare, screenWanted(g, t)) });
}

/** What one fleet could send another, or null where it can send none (whyNotScreen). Read-only. */
export function screenOffer(g: Game, t: Fleet, donor: Fleet): ScreenOffer | null {
  if (whyNotScreen(g, t, donor) !== null) return null;
  const spare = Math.min(donor.ships.dd - screenNeed(donor), shipCount(donor.ships) - 1);
  const n = Math.min(spare, screenWanted(g, t));
  const s = step(g, donor, t, false);
  const tSea = atSea(t) && !inPassage(t);
  const join = vb(n, 'join');
  let how: ScreenOffer['how'] = 'now', due = g.turn, words = `${they(n, 'join')} it at once.`;
  if (s.k === 'sea') words = atSea(donor) ? `${they(n, 'make')} for ${seaWhat(g.seas[s.zone]?.name ?? 'the sea')} and ${join} it at once.` : `${they(n, 'put')} to sea from ${donor.port} and ${join} it at once.`;
  else if (s.k === 'port') words = `${they(n, 'come')} into ${t.port} and ${join} it at once.`;
  else if (s.k === 'wait') { how = 'month'; due = t.passage?.due ?? g.turn + 1; words = `${they(n, 'wait')} at ${t.port} and ${join} it when it is in, about ${turnToDate(due).label}.`; }
  else if (s.k === 'base') {
    const inBy = g.turn + s.months;
    if (s.months === 0 && !tSea && !inPassage(t)) words = `${they(n, 'come')} into ${t.port} this month and ${join} it at once.`;
    else if (s.months === 0) { how = 'month'; due = Math.max(g.turn + 1, t.passage?.due ?? 0); words = `${they(n, 'lie')} in harbour at ${t.port} this month and ${join} it ${inPassage(t) ? `when it is in, about ${turnToDate(due).label}` : 'as next month opens'}.`; }
    else { how = 'voyage'; due = Math.max(inBy, t.passage?.due ?? 0); words = `${they(n, 'sail')} for ${t.port}, due in ${turnToDate(inBy).label}, and ${join} it the month ${they(n, 'are', false)} in.`; }
  }
  return { donor, n, spare, how, due, words };
}

/** Every fleet of the same navy that could send destroyers to this one now: those that join soonest first, then those with most to spare. */
export function screenOffers(g: Game, t: Fleet): ScreenOffer[] {
  if (screenWanted(g, t) <= 0) return [];
  const out: ScreenOffer[] = [];
  for (const d of g.fleets) {
    if (d.nat !== t.nat || d.id === t.id || d.ships.dd <= 0) continue;
    const o = screenOffer(g, t, d);
    if (o) out.push(o);
  }
  return out.sort((a, b) => a.due - b.due || b.n - a.n || a.donor.id - b.donor.id);
}

/** What the order did: the destroyers sent, whether they joined at once, and one sentence for the player. */
export interface ScreenSent { n: number; joined: boolean; made: number; text: string }

/**
 * The order: so many destroyers of `donor` are split off and brought to `t`. They join at once where the month allows;
 * else the detachment is his, marked for `t`, and joins as one of his months opens (screensMonth). Null where the
 * order cannot be given (whyNotScreen), and nothing is changed then.
 */
export function sendScreen(g: Game, t: Fleet, donor: Fleet): ScreenSent | null {
  const o = screenOffer(g, t, donor);
  if (!o) return null;
  const sq = detach(g, donor, { dd: o.n });
  if (!sq) return null;
  sq.ordered = true;
  const left = `${cap(dds(o.n))} leave${o.n === 1 ? 's' : ''} ${fleetName(donor)}`;
  const r = advance(g, sq, t);
  if (r.out === 'joined') return { n: o.n, joined: true, made: -1, text: `${left} and join${o.n === 1 ? 's' : ''} ${fleetName(t)}: ${screenWord(t)}.` };
  if (r.out === 'stuck') {
    // (The forecast said a way led there and the order found none: the ships go back where they came from.)
    if (whyNotMerge(g, sq, donor) === null) merge(g, sq, donor);
    return null;
  }
  g.flags[forKey(sq.id)] = t.id + 1;
  g.flags[atKey(sq.id)] = sq.base + 1;
  const when = inPassage(sq) && sq.passage ? `due at ${sq.port} in ${turnToDate(sq.passage.due).label}` : `in harbour at ${sq.port} this month`;
  return { n: o.n, joined: false, made: sq.id, text: `${left} as ${fleetName(sq)}, ${when}. ${they(o.n, 'join')} ${fleetName(t)} ${inPassage(sq) ? `the month ${they(o.n, 'are', false)} in` : 'as next month opens'}.` };
}

/** How a fleet stands for destroyers, in a phrase for the news: "its heavy ships are fully screened", "it has 9 of the 15 its heavy ships need". */
function screenWord(t: Fleet): string {
  const need = screenNeed(t);
  return t.ships.dd >= need ? 'its heavy ships are fully screened' : `it has ${t.ships.dd} of the ${need} its heavy ships need`;
}

const forget = (g: Game, id: number): void => { delete g.flags[forKey(id)]; delete g.flags[atKey(id)]; delete g.flags[stuckKey(id)]; };

/** The line a detachment's own page carries while its errand stands, or ''. */
export function screenBoundLine(g: Game, f: Fleet): string {
  const t = screenBound(g, f);
  if (!t) return '';
  return `Sent to screen ${fleetName(t)}: it joins ${inPassage(f) && f.passage ? `the month it is in, due in ${turnToDate(f.passage.due).label}` : 'as your next month opens'}. Any other order of yours ends that.`;
}

/**
 * As the player's month opens (turn.ts beginHuman, before his admirals' month): every detachment sent to screen a fleet
 * takes its next step. An errand ends, with its marks, when the detachment has joined; when he has given it another
 * order since (it stands at sea, has another base than the errand left it, or is handed back to his admirals); when the
 * fleet it was sent to is gone; or when no step could be taken two months running. Nothing where no mark stands.
 */
export function screensMonth(g: Game, nat: string): void {
  if (nat !== g.human) return;
  const ids = Object.keys(g.flags).filter((k) => k.startsWith('screenfor:')).map((k) => Number(k.slice(10)));
  for (const id of ids) {
    const f = g.fleets.find((x) => x.id === id && x.nat === nat);
    if (!f) { forget(g, id); continue; }
    // An order of his own since: it is his fleet again, with no errand.
    if (f.ordered !== true || g.flags[atKey(id)] !== f.base + 1 || (atSea(f) && !inPassage(f))) { forget(g, id); continue; }
    const t = screenBound(g, f);
    if (!t || !shipCount(t.ships)) {
      forget(g, id);
      headline(g, 'info', `${cap(fleetName(f))} was sent to screen a fleet that is no longer there: it ${inPassage(f) ? `sails on for ${f.port}` : `lies at ${f.port}`} and awaits your order.`, nat, f.base);
      continue;
    }
    const n = f.ships.dd, name = fleetName(f);
    const r = advance(g, f, t);
    if (r.out === 'joined') {
      forget(g, id);
      headline(g, 'info', `${cap(dds(n))} of ${name} join${n === 1 ? 's' : ''} ${fleetName(t)} ${atSea(t) && !inPassage(t) && g.seas[t.zone] ? seaWhere(g.seas[t.zone].name) : `at ${t.port}`}: ${screenWord(t)}.`, nat, t.base);
    } else if (r.out === 'stuck') {
      if (g.flags[stuckKey(id)] === g.turn - 1) {
        forget(g, id);
        headline(g, 'info', `${cap(name)} cannot reach ${fleetName(t)}, which it was sent to screen. ${r.why ?? ''} It lies at ${f.port} and awaits your order.`.replace(/\s+/g, ' '), nat, f.base);
      } else g.flags[stuckKey(id)] = g.turn;
    } else {
      delete g.flags[stuckKey(id)];
      g.flags[atKey(id)] = f.base + 1;
    }
  }
}
