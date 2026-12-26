// A WHOLE FORCE AT ONE PRESS on the BUILD screen (release 2; src/campaign/forces.ts). Under "How do you want to fight?"
// each answer has its force: the units that belong together, how many of each and why, the day each is here, the price of
// the whole, and one button. Here are the words and the figures of that card, the counts he has changed on it, the forces
// under way for the page's list, and the card of the day the last unit is here.
//
// The dates are the wishes' own (wish-page.ts wishBook): the units of a force are laid on one plan, behind whatever he
// has asked for already, so the month under the button is the one his staff then works by.

import { BUDGET } from '../../../src/campaign/economy';
import { FORCES, addForce, forceDone, forceFor, forcesOf, mostOf, near, unitsOf, whyNoForce, type Force, type Pick } from '../../../src/campaign/forces';
import { FAR, type BoardUnit, type RaiseBoard } from '../../../src/campaign/raiseboard';
import { townName } from '../../../src/campaign/towns';
import { boughtOf, firstWords, saidName, untilWords, wholeName, worksText, type Wish } from '../../../src/campaign/wish';
import { theName } from '../../../src/campaign/game';
import { techById } from '../../../src/campaign/tech';
import type { Game } from '../../../src/campaign/types';
import { turnToDate } from '../../../src/core/ticket';
import { cap, listed } from './page-words';
import { heldWords, lentWords, wishCard, type WishBook } from './wish-page';

const shown = (pp: number): number => Math.round(pp * BUDGET.scale);
const when = (turn: number): string => turnToDate(turn).label;
const turns = (n: number): string => `${n} turn${n === 1 ? '' : 's'}`;
const N = ['no', 'one', 'two', 'three', 'four', 'five', 'six'];

/** One line of a force's card: a unit, what it does for the others, how many of it, their price together, and when the last of them is here. */
export interface ForceRow {
  part: string; id: string; own: boolean; /** Its card's key, for the page to open it. */ key: string; name: string; why: string; n: number; cost: number; ready: string; turns: number;
  /** 'now' all of it can be ordered this turn, 'later' some of it waits, 'never' no date, 'out' none is asked for; of a force under way 'here', 'built' and 'step'. */
  state: 'now' | 'later' | 'never' | 'out' | 'here' | 'built' | 'step';
  /** The presses that take one away and add one, '' where there is none to take or no room for more. */
  less: string; more: string;
  /** Another unit of his that can play the same part, and the press that puts it in; '' where there is none. */
  swap: string; swapAct: string;
  /** "Aug 1940" where that other unit cannot be ordered today: it is offered with its month, like every unit of the card. '' where it can. */
  swapWhen: string;
  /** How many of them are here, and what is being done for the next. */
  here: number; step: string;
}
export interface ForceCard {
  plan: string; name: string; say: string; rows: ForceRow[];
  /** His staff is building it: the button then calls it off. */
  on: boolean; can: boolean; why: string; label: string; act: string; under: string;
  /** The works that have to be put up for it first, each with its price; the total holds them. */
  works: { name: string; cost: number }[];
  n: number; total: number; turns: number; ready: string; here: number; share: number;
  /** Men are what holds it up, and more of his people can be called: the press, its price in political capital, and what it is worth. */
  call: { label: string; terms: string; act: string; can: boolean; why: string } | null;
  /** He has changed the counts: the press that brings the staff's own back. */
  reset: string;
}

/** What he has set by hand for each way of fighting, the counts and the units: his while he looks, and no part of the war, so a saved game does not hold it. */
interface Draft { n: Record<string, number>; unit: Record<string, string> }
const DRAFTS = new WeakMap<Game, Record<string, Draft>>();
const draftOf = (s: Game, plan: string): Draft => DRAFTS.get(s)?.[plan] ?? { n: {}, unit: {} };
const keep = (s: Game, plan: string, d: Draft): void => { DRAFTS.set(s, { ...DRAFTS.get(s), [plan]: d }); };
export function setCount(s: Game, plan: string, part: string, n: number): void {
  const d = draftOf(s, plan);
  keep(s, plan, { ...d, n: { ...d.n, [part]: Math.max(0, Math.min(FORCES.most, Math.round(n) || 0)) } });
}
export function clearCounts(s: Game, plan: string): void { const all = { ...DRAFTS.get(s) }; delete all[plan]; DRAFTS.set(s, all); }
/** He puts another unit in the place of one: at least one of it, since he asks for it. */
export function swapUnit(s: Game, plan: string, part: string, units: BoardUnit[], money: number, gain: number): BoardUnit | null {
  const x = drafted(s, plan, units, money, gain, null).picks.find((y) => y.part.id === part), u = x && nextOf(x), d = draftOf(s, plan);
  if (!x || !u) return null;
  keep(s, plan, { n: { ...d.n, [part]: Math.max(1, Math.min(mostOf(u), x.n)) }, unit: { ...d.unit, [part]: u.key } });
  return u;
}
/** The unit that comes after this one among those that can play its part. */
const nextOf = (x: Pick): BoardUnit | null => (x.may.length > 1 ? x.may[(x.may.indexOf(x.u) + 1) % x.may.length] : null);

/**
 * The force of a way of fighting with what he set, and its units one by one in the order they are asked for: what is there soonest first, the cheapest of those before the dear.
 *
 * `book` tells which of them the men are there for. (26 December 2026: a Japan of April 1943, no man in the reserve and
 * its armies 65 divisions short, was offered a breakthrough force for April 1950, with 38,000 in the treasury that buys
 * bombers by June.) `dry`: the units it left out for want of men, those he added himself never among them.
 */
function drafted(s: Game, plan: string, units: BoardUnit[], money: number, gain: number, book: WishBook | null): { picks: Pick[]; say: string; list: { x: Pick; u: BoardUnit }[]; mine: boolean; dry: BoardUnit[] } {
  const { n: set, unit } = draftOf(s, plan), f = forceFor(s, s.human!, plan, units, money / BUDGET.scale, gain / BUDGET.scale, unit);
  const picks = f.picks.map((x) => ({ ...x, n: Math.min(mostOf(x.u), set[x.part.id] ?? x.n) }));
  const dry: BoardUnit[] = [];
  let short = false;
  const foot = (x: Pick): number => (short && !['men', 'peaks'].includes(x.part.id) ? 1 : 0); // (where men are short the infantry has the first call on them: gun crews alone are the worst buy there is)
  const ordered = (): { x: Pick; u: BoardUnit }[] => picks.flatMap((x) => Array.from({ length: x.n }, () => ({ x, u: x.u }))).sort((a, b) => a.u.wait - b.u.wait || foot(a.x) - foot(b.x) || a.u.cost - b.u.cost).slice(0, FORCES.all);
  const own = (x: Pick): boolean => set[x.part.id] !== undefined;
  let list = ordered(), say = f.say;
  // (The one that waits longest goes first: the others may have its men.)
  for (; book && list.length;) {
    const all = list.map((x) => x.u), men = book.together(all).men, G = book.going.length;
    let late = list.map((_, k) => k).filter((k) => !own(list[k].x) && list[k].u.men > 0 && men[G + k] > FORCES.dry.turns);
    // (A smaller country's own people, called up every three months, bring them soon: Manchukuo's force stands as it is, with that press under it.)
    const c = late.length ? book.called(all) : null, than = c && !c.call.early ? c.plan.men : null;
    if (than) late = late.filter((k) => than[G + k] > FORCES.dry.turns);
    if (!late.length) break;
    if (!short) { short = true; list = ordered(); continue; }
    const last = late.sort((a, b) => men[G + b] - men[G + a] || b - a)[0];
    dry.push(list[last].u); list[last].x.n--; list = ordered();
  }
  if (dry.length) {
    const left = picks.some((x) => x.n > 0 && x.u.men > 0), air = plan === 'break' ? picks.find((x) => x.part.id === 'bmr' && !own(x) && near(x.u)) : undefined, D = FORCES.dry;
    if (air) air.n = Math.min(mostOf(air.u), 2, air.n + dry.length);
    // (Nobody is left to land, or to hold a line: ships alone are no such force.)
    if (!left && !air) for (const x of picks) if (!own(x)) x.n = 0;
    list = ordered(); say = `${left ? D.few : D.none}${!air ? '.' : left ? D.help : D.alone}`;
  }
  return { picks, say, list, dry, mine: Object.keys(set).length + Object.keys(unit).length > 0 };
}

/** "Nov 1939", "Nov to Dec 1939", "Dec to Mar 1940", and over more than a year "Dec 1939 to Mar 1941": short, for a narrow line. */
const span = (days: number[]): string => {
  const month = (turn: number): [string, string] => { const [m, y] = when(turn).split(' '); return [m.length > 4 ? m.slice(0, 3) : m, y]; };
  const [a, y] = month(Math.min(...days)), [b, z] = month(Math.max(...days));
  return a === b && y === z ? `${a} ${y}` : `${a}${Math.max(...days) - Math.min(...days) < 12 ? '' : ` ${y}`} to ${b} ${z}`;
};

/** The card of a force: the one his staff is building, or the one he could have. Null for a way of fighting his country has no unit for. */
export function forceCard(s: Game, plan: string, board: RaiseBoard, book: WishBook, money: number, gain: number, up: boolean, notYet: string): ForceCard | null {
  const words = FORCES.forces[plan];
  if (!words || !s.human) return null;
  const going = forcesOf(s).find((f) => f.plan === plan && unitsOf(s, f).some((w) => w.order === undefined && w.came === undefined));
  if (going) return underWay(s, going, board, book, gain, up, notYet);
  const { picks, say, list, mine, dry } = drafted(s, plan, board.units, money, gain, book);
  if (!picks.length) return null;
  const p = book.together(list.map((x) => x.u)), G = book.going.length, day = (k: number): number => p.roads[G + k].ready;
  const monthOf = (wait: number): string => (wait >= FAR ? 'no date yet' : span([s.turn + wait]));
  const rows = picks.map((x): ForceRow => {
    const mineAt = list.flatMap((y, k) => (y.x === x ? [k] : [])), days = mineAt.map(day), last = days.length ? Math.max(...days) : x.u.state === 'ready' ? x.u.turns : book.offer(x.u).ready, lost = last >= FAR;
    const room = x.n < mostOf(x.u) && list.length < FORCES.all, swap = up ? nextOf(x) : null;
    return {
      part: x.part.id, id: x.u.id, own: x.u.own, key: x.u.key, name: wholeName(x.u), why: x.part.why, n: x.n, cost: x.n * shown(x.u.cost), turns: Math.min(FAR, last),
      ready: lost ? '' : days.length ? span(days.map((d) => s.turn + d)) : span([s.turn + last]), state: lost ? 'never' : !x.n ? 'out' : mineAt.every((k) => p.at[G + k] === 0 && x.u.state === 'ready') ? 'now' : 'later',
      less: up && x.n > 0 ? `force:set:${plan}:${x.part.id}:${x.n - 1}` : '', more: up && room ? `force:set:${plan}:${x.part.id}:${x.n + 1}` : '', here: 0, step: '',
      swap: swap ? saidName(wholeName(swap)) : '', swapAct: swap ? `force:swap:${plan}:${x.part.id}` : '', swapWhen: swap && swap.state !== 'ready' ? monthOf(book.offer(swap).ready) : '',
    };
  });
  const n = list.length, days = list.map((_, k) => day(k)), far = Math.max(0, ...days), now = list.filter((x, k) => p.at[G + k] === 0 && x.u.state === 'ready').length;
  const first = works(s, list.map((x) => x.u)), total = list.reduce((t, x) => t + shown(x.u.cost), 0) + first.reduce((t, x) => t + x.cost, 0);
  const other = forcesOf(s).find((f) => f.plan === plan && !forceDone(s, f)), late = other ? dueNow(s, other, book) : 0, before = !other ? '' : late - s.turn >= FAR ? 'One like it is on order already. ' : `One like it is on its way already, all of it here in ${when(late)}. `;
  const held = far >= FAR ? list.find((_, k) => day(k) >= FAR)!.u : null, why = !up ? notYet : whyNoForce(s, s.human) ?? (n ? '' : dry.length ? FORCES.dry.under : 'Add a unit first.');
  // (Latvia's defense force took fourteen turns, eleven of them for want of men, and nothing on the card said so.)
  const more = up && (dry.length ? whyNoForce(s, s.human) === null : n && !why) ? book.called([...list.map((x) => x.u), ...dry], dry.length > 0) : null, than = more && !dry.length ? Math.max(...list.map((_, k) => more.plan.roads[G + k].ready)) : far;
  // (The last of it no sooner, since that one waits for money too, but others are.)
  const some = !!more && list.some((_, k) => more.plan.roads[G + k].ready < day(k));
  // (What it does to the units he has asked for already, and to the work of his research teams.)
  const after = new Map<number, (typeof p.gives)[number]>();
  for (const x of p.gives) if (x.ahead >= G && x.behind < G && (after.get(x.behind)?.turns ?? 0) < x.turns) after.set(x.behind, x);
  const puts = [...after.values()].map((x) => ({ w: book.going[x.behind], turns: x.turns, men: x.men })), off = [...new Set(p.lent.filter((x) => x.by >= G).map((x) => x.of))].map((id) => ({ name: techById(id)!.name, until: untilWords(s, p.back.get(id)) }));
  return {
    plan, name: words.name, say, rows, on: false, can: !why, why, label: 'Build this force', act: `force:build:${plan}`, works: first, n, total, turns: Math.min(FAR, far), ready: !n || far >= FAR ? '' : when(s.turn + far), here: 0, share: 0, reset: mine && up ? `force:reset:${plan}` : '',
    call: more && (dry.length || than < far || some) ? { label: more.call.label, terms: `${dry.length || than >= far ? `men for ${N[more.call.divs] ?? more.call.divs} new division${more.call.divs === 1 ? '' : 's'}` : far >= FAR ? `all here in ${when(s.turn + than)}` : `all here ${turns(far - than)} sooner`} · ${more.call.price}`, act: more.call.early ? 'men:early' : 'men:wider', can: more.call.why === null, why: more.call.why ?? '' } : null,
    under: why || (held ? `${cap(saidName(wholeName(held)))}: ${(heldWords(s, held, gain) || 'There is no date for it yet.').replace(/^[A-Z](?=[a-z])/, (c) => c.toLowerCase())}`
      : `${before}${now === n ? (n === 1 ? 'It is ordered at once.' : 'All of it is ordered at once.') : `${now ? `${cap(N[now])} of the ${N[n]} ${now === 1 ? 'is' : 'are'} ordered at once. ` : ''}Your staff orders ${now ? 'the rest' : 'each'} as soon as the money and the factories are there.`}${dry.length ? ` ${FORCES.dry.under}` : ''}${lentWords(off, 'it')}${puts.length ? ` It goes before ${firstWords(puts)}.` : ''}`),
  };
}
/** What has to be put up for them first, each place counted once: "Shipyard in Athens", "2 factories in Riga", in the money the screen shows. */
function works(s: Game, units: BoardUnit[]): { name: string; cost: number }[] {
  const most = new Map<string, NonNullable<BoardUnit['road']['works']>>();
  for (const u of units) { const W = u.road.works, k = W ? `${W.what}:${W.region}` : ''; if (W && W.costs.length > (most.get(k)?.costs.length ?? 0)) most.set(k, W); }
  return [...most.values()].map((W) => ({ name: W.costs.length > 1 ? `${N[W.costs.length] ? cap(N[W.costs.length]) : W.costs.length} ${W.what === 'yard' ? 'shipyards' : 'factories'} in ${townName(s.regions[W.region])}` : worksText(s, W), cost: W.costs.reduce((x, y) => x + shown(y), 0) }));
}

/** Where the units of a kind that are on order come from: "Being built in Hamburg and Berlin", "On the way from Germany". */
function builtWords(s: Game, open: Wish[]): string {
  const from = [...new Set(open.flatMap((w) => boughtOf(s, w) ?? []))], towns = [...new Set(open.flatMap((w) => (boughtOf(s, w) || !s.regions[w.city ?? -1] ? [] : [townName(s.regions[w.city!])])))];
  return from.length ? `On the way from ${listed(from.map((x) => theName(s.nations[x])))}` : `Being built${towns.length ? ` in ${listed(towns)}` : ''}`;
}
/** The units of a force under way, those of a kind on one line. */
function rowsUnder(s: Game, f: Force, board: RaiseBoard | null, book: WishBook, gain: number): ForceRow[] {
  const kinds = new Map<string, Wish[]>();
  for (const w of unitsOf(s, f)) kinds.set(w.key, [...(kinds.get(w.key) ?? []), w]);
  return [...kinds].map(([key, list]) => {
    const u = board?.units.find((x) => x.key.split('@')[0] === key), here = list.filter((w) => w.came !== undefined).length, open = list.filter((w) => w.came === undefined);
    const part = FORCES.forces[f.plan]?.parts.find((x) => u && x.any.includes(u.id)), days = open.map((w) => book.dueOf(w)), last = days.length ? Math.max(...days) : s.turn, next = open.find((w) => w.order === undefined);
    const c = u && next ? wishCard(s, u, { ...book, on: [{ ...next, force: undefined }], roadOf: () => book.roadOf(next), dueOf: () => book.dueOf(next), before: () => book.before(next), behind: () => 0 }, gain, true, '') : null;
    return {
      part: part?.id ?? key, id: u?.id ?? '', own: u?.own ?? false, key: u?.key ?? '', name: list[0].name, why: part?.why ?? '', n: list.length, cost: 0, turns: Math.min(FAR, last - s.turn), ready: !open.length ? '' : last - s.turn >= FAR ? '' : span(days),
      state: !open.length ? 'here' : next ? (last - s.turn >= FAR ? 'never' : 'step') : 'built', less: '', more: '', swap: '', swapAct: '', swapWhen: '', here, step: !open.length ? 'Here' : next ? c?.step ?? '' : builtWords(s, open),
    };
  });
}
const dueNow = (s: Game, f: Force, book: WishBook): number => Math.max(s.turn, ...unitsOf(s, f).filter((w) => w.came === undefined).map((w) => book.dueOf(w)));
/** How much of the way of a force lies behind it: each unit's own way counts the same. */
function shareOf(s: Game, f: Force, book: WishBook): number {
  const all = unitsOf(s, f);
  return all.length ? all.reduce((t, w) => t + (w.came !== undefined ? 1 : Math.max(0.03, Math.min(0.97, (s.turn - w.since) / Math.max(1, book.dueOf(w) - w.since)))), 0) / all.length : 0;
}
function underWay(s: Game, f: Force, board: RaiseBoard, book: WishBook, gain: number, up: boolean, notYet: string): ForceCard {
  const all = unitsOf(s, f), rows = rowsUnder(s, f, board, book, gain), due = dueNow(s, f, book), left = due - s.turn, here = all.filter((w) => w.came !== undefined).length;
  const moved = due > f.due && left < FAR ? `Promised for ${when(f.due)}, now ${when(due)}. ` : '';
  return {
    plan: f.plan, name: f.name, say: `${here ? `${cap(N[here])} of the ${N[all.length]} ${here === 1 ? 'is' : 'are'} here. ` : ''}Your staff is at work on the rest.`.replace(/^Your staff is at work on the rest/, 'Your staff is at work on it'),
    rows, on: true, can: up, why: up ? '' : notYet, label: 'Stop building it', act: `force:stop:${f.id}`, under: `${moved}What is ordered still comes if you stop.`,
    works: [], n: all.length, total: 0, turns: Math.min(FAR, left), ready: left >= FAR ? '' : when(due), here, share: shareOf(s, f, book), reset: '', call: null,
  };
}

/** A force on the page's list of what is on order. */
export interface ForceOrder { id: number; plan: string; name: string; ready: string; turns: number; n: number; here: number; share: number; act: string; open: number; rows: { id: string; own: boolean; name: string; n: number; here: number; state: string; ready: string; step: string }[] }
export function forceOrders(s: Game, board: RaiseBoard | null, book: WishBook, gain: number, up: boolean): ForceOrder[] {
  return forcesOf(s).filter((f) => !forceDone(s, f)).map((f) => {
    const all = unitsOf(s, f), due = dueNow(s, f, book), left = due - s.turn;
    return {
      id: f.id, plan: f.plan, name: f.name, ready: left >= FAR ? '' : when(due), turns: Math.min(FAR, left), n: all.length, here: all.filter((w) => w.came !== undefined).length, share: shareOf(s, f, book),
      act: up ? `force:stop:${f.id}` : '', open: all.filter((w) => w.order === undefined && w.came === undefined).length,
      rows: rowsUnder(s, f, board, book, gain).map(({ id, own, name, n, here, state, ready, step }) => ({ id, own, name, n, here, state, ready, step })),
    };
  });
}
/** As a month opens: the turn the whole of each force stands, as things are. */
export const forceDays = (s: Game, book: WishBook): { f: Force; day: number }[] => forcesOf(s).filter((f) => !forceDone(s, f)).map((f) => ({ f, day: dueNow(s, f, book) }));

/** He presses the button: the units become wishes, in their order. `step` has his staff take the steps it can take today, and says what it did. */
export function buildForce(s: Game, plan: string, board: RaiseBoard | null, book: WishBook, money: number, gain: number, step: () => void): { ok: boolean; note: string } {
  const why = whyNoForce(s, s.human!), d = board && FORCES.forces[plan] ? drafted(s, plan, board.units, money, gain, book) : null;
  if (why || !d || !d.list.length) return { ok: false, note: why ?? (d?.picks.length ? 'Add a unit first.' : 'Your country cannot raise that force.') };
  const p = book.together(d.list.map((x) => x.u)), G = book.going.length, days = d.list.map((_, k) => p.roads[G + k].ready), far = Math.max(...days);
  const f = addForce(s, s.human!, plan, d.list.map((x, k) => ({ u: x.u, due: s.turn + days[k] })));
  if (!f) return { ok: false, note: 'That force cannot be ordered now.' };
  step();
  clearCounts(s, plan);
  const now = unitsOf(s, f).filter((w) => w.order !== undefined).length, n = d.list.length;
  return { ok: true, note: `Your staff is at work on your ${f.name.toLowerCase()}: ${madeOfPicks(d.picks)}. ${far < FAR ? `${n > 1 ? 'All of it is' : 'It is'} here in ${turns(far)}, ${when(s.turn + far)}. ` : ''}${now === n ? (n > 1 ? 'Everything is ordered.' : 'It is ordered.') : now ? `${cap(N[now])} of the ${N[n]} ${now === 1 ? 'is' : 'are'} ordered now.` : 'It puts the money by.'}` };
}
/** "infantry (two), tanks and artillery". */
const madeOfPicks = (picks: { u: BoardUnit; n: number }[]): string => listed(picks.filter((x) => x.n > 0).map((x) => `${saidName(wholeName(x.u))}${x.n > 1 ? ` (${N[x.n]})` : ''}`));

/** The units of a force by their kinds, the first asked for first. */
function kindsOf(s: Game, f: Force): Wish[][] {
  const kinds = new Map<string, Wish[]>();
  for (const w of unitsOf(s, f)) kinds.set(w.key, [...(kinds.get(w.key) ?? []), w]);
  return [...kinds.values()];
}
/** "infantry (two), tanks and artillery": what a force under way or whole is made of. */
export const forceMade = (s: Game, f: Force): string => listed(kindsOf(s, f).map((w) => `${saidName(w[0].name)}${w.length > 1 ? ` (${N[w.length]})` : ''}`));
/** Where a unit of his that came stands: its corps, or the town it was built in while that is his; -1 where neither is. */
const spotOf = (s: Game, w: Wish): number => { const c = w.label ? s.corps.find((x) => x.nat === s.human && !x.dead && x.name === w.label) : undefined; return c ? c.reg : s.regions[w.city ?? -1]?.owner === s.human ? w.city! : -1; };
/** Where a whole force is shown on the map: where the last of it came. */
export const forceSpot = (s: Game, f: Force): number | undefined => unitsOf(s, f).filter((w) => w.came === s.turn).map((w) => spotOf(s, w)).find((x) => x >= 0);

/** The card of the day the last unit of a force is here (wish.ts newHere: the first force of a way of fighting, and later one with a unit in it that is new to him). */
export function forceHere(s: Game, f: Force, units: BoardUnit[]): { nat: string; title: string; kicker: string; text: string; more: string; facts: { label: string; value: string }[]; region: number; good: boolean; unit: string; own: boolean } {
  const all = unitsOf(s, f), took = s.turn - f.since, card = (w: Wish): BoardUnit | undefined => units.find((u) => u.key.split('@')[0] === w.key);
  const parts = kindsOf(s, f), again = !f.card?.includes(`force:${f.plan}`), fresh = again ? parts.filter((w) => f.card?.includes(w[0].key)) : [];
  const first = all.map((w) => card(w)).find((u) => u && FORCES.forces[f.plan]?.parts.find((x) => x.any.includes(u.id))) ?? card(all[0]);
  // (A second card is there for the new unit: its picture, and its place on the map.)
  const lead = (fresh.length ? fresh.flat() : all.slice()).sort((a, b) => (card(b)?.cost ?? 0) - (card(a)?.cost ?? 0))[0];
  return {
    nat: s.human!, title: `YOUR ${f.name.toUpperCase()} IS READY`, kicker: `As you asked \u00B7 ${when(s.turn)}`, good: true,
    text: `The last of it is here: ${forceMade(s, f)}. You asked for it ${took <= 0 ? 'this month' : `${took} month${took === 1 ? '' : 's'} ago`}.`,
    more: fresh.length ? `It is your first with ${listed(fresh.map((w) => saidName(w[0].name)))}.` : 'It is strongest when it goes in together.',
    facts: parts.slice(0, 4).map((w) => ({ label: `${w[0].name}${w.length > 1 ? ` \u00D7${w.length}` : ''}`, value: listed([...new Set(w.map((x) => spotOf(s, x)).filter((r) => r >= 0).map((r) => s.regions[r].name))].slice(0, 3)) || 'With your forces' })),
    region: spotOf(s, lead), unit: (card(lead) ?? first)?.id ?? '', own: (card(lead) ?? first)?.own ?? false,
  };
}
