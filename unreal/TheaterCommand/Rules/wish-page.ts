// MAKE IT HAPPEN on the BUILD screen (release 2, the player's own units; src/campaign/wish.ts). One press on a unit he
// cannot order yet and his staff takes every step to it. Here are the words and the drawing's figures: the road to a unit
// as rows with a bar each, the button and what it promises, the units under way for the page's list, the row of the chief
// of staff's list when a unit waits on something only the player can give, and the card of the day it is here.
//
// The road is worked out in the same rounded money the screen shows, so the date under the button is the one the card's
// own "turns away" says.

import { BUDGET } from '../../../src/campaign/economy';
import { FAR, type BoardUnit, type RaiseBoard } from '../../../src/campaign/raiseboard';
import { townName } from '../../../src/campaign/towns';
import { saidName, manyOf, roadRows, roads, wholeName, whyNoWish, wishOn, wishesOf, type Aim, type Road, type Wish } from '../../../src/campaign/wish';
import type { Game } from '../../../src/campaign/types';
import { turnToDate } from '../../../src/core/ticket';
import { cap, listed } from './page-words';

const shown = (pp: number): number => Math.round(pp * BUDGET.scale);
const num = (x: number): string => x.toLocaleString('en-US');
const when = (turn: number): string => turnToDate(turn).label;
const turns = (n: number): string => `${n} turn${n === 1 ? '' : 's'}`;
const bare = (key: string): string => key.split('@')[0];

/** One row of the road as the screen draws it: what it is, when it is done, and its bar, from 0 to 1 of the road's length. */
export interface WishRow { k: string; text: string; when: string; from: number; to: number; state: 'done' | 'now' | 'next' }
/** What one card says of it. */
export interface WishCard {
  /** His staff is at work on it. */
  on: boolean;
  can: boolean; why: string; label: string; terms: string; under: string; act: string;
  /** The turns until it stands (100 and more: no date), and the month. */
  turns: number; ready: string;
  /** How much of the road is behind it, and what is being done now. */
  share: number; step: string;
  title: string; has: string; rows: WishRow[]; /** Where this month stands on the road, 0 to 1. */ now: number;
}
/** One unit under way, for the list of what is on order. */
export interface WishOrder { key: string; id: string; own: boolean; name: string; ready: string; turns: number; share: number; step: string; act: string; order: number }

/** The road's figures in the money the screen shows. */
function aimOf(s: Game, u: BoardUnit, w?: Wish): Aim {
  const at = u.city >= 0 ? u.city : u.road.works?.what === 'factory' ? u.road.works.region : -1, W = u.road.works;
  // (A corps he was promised at one division comes at two only for money nothing else he asked for needs: its road is reckoned at the one.)
  const part = w?.ask !== undefined && u.men > w.ask ? w.ask / u.men : 1;
  return { name: u.name, cost: shown(u.cost * part), turns: u.turns, where: s.regions[at] ? townName(s.regions[at]) : '', road: W ? { ...u.road, works: { ...W, costs: W.costs.map(shown) } } : u.road };
}

/** The roads to every unit he wished for that is not ordered yet, each with the first call of those pressed before it. `home` is the board of the whole country, `money` and `gain` as the screen shows them. */
export function wishBook(s: Game, home: RaiseBoard | null, money: number, gain: number) {
  const nat = s.human!, on = wishesOf(s, nat).filter((w) => w.came === undefined);
  const card = (w: Wish): BoardUnit | undefined => home?.units.find((u) => bare(u.key) === w.key);
  const going = on.flatMap((w) => { const u = w.order === undefined ? card(w) : undefined; return u ? [{ w, aim: aimOf(s, u, w) }] : []; });
  const list = going.length ? roads(s, nat, going.map((x) => ({ ...x.aim, first: 1 })), money, gain) : [];
  const roadOf = (w: Wish): Road | null => list[going.findIndex((x) => x.w === w)] ?? null;
  /** The turn a wish's unit stands, as things are; FAR turns from now where nothing brings it. */
  const dueOf = (w: Wish): number => (w.order !== undefined ? w.due : s.turn + (roadOf(w)?.ready ?? FAR));
  /** The road to a unit he has not pressed: behind those he has. */
  const offer = (u: BoardUnit): Road => roads(s, nat, [...going.map((x) => x.aim), aimOf(s, u)], money, gain)[going.length];
  /** How many turns sooner it stands if he calls up more of his people for it: 0 where that changes nothing. */
  const sooner = (u: BoardUnit): number => {
    if (u.road.called >= u.road.men) return 0;
    const i = going.findIndex((x) => x.w.key === bare(u.key)), aims = going.map((x) => ({ ...x.aim, first: 1 })), aim = i >= 0 ? aims[i] : aimOf(s, u);
    const called = { ...aim, road: { ...aim.road, men: aim.road.called } }, at = i >= 0 ? i : aims.length;
    const than = roads(s, nat, [...aims.slice(0, at), called, ...aims.slice(at + 1)], money, gain)[at].ready, now = (i >= 0 ? list[i] : offer(u)).ready;
    return than >= FAR ? 0 : now - than;
  };
  /** Whether the units he asked for before this one hold it up: their price and their factories come first. */
  const behind = (u: BoardUnit): boolean => going.length > 0 && offer(u).ready > roads(s, nat, [aimOf(s, u)], money, gain)[0].ready;
  /** What a division of infantry costs, for a price said in them; 0 where it costs no money (China pays in rifles). */
  const inf = home?.units.find((u) => bare(u.key) === 'corps:inf'), division = inf && inf.men > 0 ? shown(inf.cost) / inf.men : 0;
  return { on, card, roadOf, dueOf, offer, sooner, behind, division, going: going.map((x) => x.w) };
}
export type WishBook = ReturnType<typeof wishBook>;

const ROW_WORDS: Record<string, (text: string) => string> = { tech: (t) => (/research$/i.test(t) ? t : `${t} research`) };
/** The rows of a road, on one scale from its first step to the day the unit stands. */
function rowsOf(s: Game, w: Wish | null, road: Road | null): { rows: WishRow[]; now: number; next: string } {
  const all = roadRows(s, w, road);
  if (!all.length) return { rows: [], now: 0, next: '' };
  const ahead = all.find((r) => r.a > s.turn), said = ahead ? ROW_WORDS[ahead.k]?.(ahead.text) ?? ahead.text : '';
  // (Works that have not begun wait for money and for nothing else.)
  const low = said.replace(/^[A-Z](?=[a-z])/, (c) => c.toLowerCase());
  const lo = Math.min(s.turn, ...all.map((r) => r.a)), hi = Math.max(s.turn + 1, ...all.map((r) => r.b)), x = (t: number): number => Math.max(0, Math.min(1, (t - lo) / (hi - lo)));
  return {
    now: x(s.turn), next: !ahead ? '' : ahead.k === 'build' ? `The order goes out ${when(ahead.a)}` : ahead.k === 'factory' || ahead.k === 'yard' ? `Saving up: ${low} begins ${when(ahead.a)}` : `Next: ${low}, from ${when(ahead.a)}`,
    rows: all.map((r) => ({ k: r.k, text: ROW_WORDS[r.k]?.(r.text) ?? r.text, when: when(r.b), from: x(r.a), to: x(r.b), state: r.b <= s.turn ? 'done' as const : r.a <= s.turn && w ? 'now' as const : 'next' as const })),
  };
}
/** What is being done just now, in a few words: "Medium tanks research, ready Mar 1940". */
function stepOf(rows: WishRow[], next: string, road: Road | null): string {
  const now = rows.filter((r) => r.state === 'now');
  if (!now.length) return road && road.ready >= FAR ? 'Waiting' : next;
  return `${now[0].text}, ${now[0].k === 'build' ? 'here' : 'ready'} ${now[0].when}${now.length > 1 ? ` (${now.length} steps at once)` : ''}`;
}
/** Why a unit under way has no date, in a sentence; '' where it has one. */
export function heldWords(s: Game, u: BoardUnit, gain: number): string {
  if (u.road.stuck) return u.why ? cap(u.why) : 'Nothing your staff can do brings it now.';
  if (u.road.men >= FAR) return u.needs.some((x) => x.k === 'men' && x.fix) ? 'There are no men for it: call up more of your people.' : 'There are no men for it.';
  return gain <= 0 ? 'Your treasury is not growing, so there is no date yet.' : '';
}
/** Why a unit comes later than it was promised, by the last thing it still waits on. */
function lateWords(s: Game, u: BoardUnit, road: Road | null): string {
  const last = (road?.legs ?? []).filter((x) => x.k !== 'build').reduce<Road['legs'][number] | null>((x, y) => (x && x.to >= y.to ? x : y), null);
  switch (last?.k) {
    case 'men': return s.nations[s.human!].atWar.length ? 'the war is taking your men' : 'your reserve of men is short';
    case 'arms': return 'rifles are short';
    case 'line': return u.road.lines[0]?.id.split(':')[1] === 'slip' ? 'your shipyard is busy' : u.road.lines[0]?.id.split(':')[1] === 'foot' ? 'your towns are busy' : 'your factory is busy';
    case 'tech': return 'its research takes longer';
    case 'factory': case 'yard': return `the ${last.k === 'factory' ? 'factory' : 'shipyard'} for it is not up yet`;
    default: return 'the money comes in more slowly';
  }
}
/** What he has of what it takes: "Already there: 2 factories in one city, the men and the money." */
function hasWords(u: BoardUnit): string {
  const said = u.needs.filter((x) => x.ok).map((x) => (x.k === 'men' ? 'the men' : x.k === 'money' ? 'the money' : x.k === 'tech' ? 'the research' : x.text));
  return said.length ? `Already there: ${listed(said)}.` : '';
}

/** What a unit's card says of it: null for one he can order now, and for one that nothing brings. `up` false: it is not his month, and `notYet` says so. */
export function wishCard(s: Game, u: BoardUnit, book: WishBook, gain: number, up: boolean, notYet: string): WishCard | null {
  if (!wishOn(s) || !s.human) return null;
  const nat = s.human, w = book.on.find((x) => x.key === bare(u.key)) ?? null, act = `raise:wish:${bare(u.key)}`;
  if (!w && (u.state === 'ready' || u.road.stuck)) return null;
  const road = w ? book.roadOf(w) : book.offer(u), due = w ? book.dueOf(w) : s.turn + road!.ready, left = Math.min(FAR, due - s.turn);
  const { rows, now, next } = rowsOf(s, w, road), date = left >= FAR ? '' : when(due), held = left >= FAR ? heldWords(s, u, gain) : '';
  const base = { act, turns: left, ready: date, rows, now, title: `The road to your ${saidName(wholeName(u))}`, has: hasWords(u) };
  const soon = up && due - s.turn > 1 ? book.sooner(u) : 0, call = soon > 0 ? ` ${cap(turns(soon))} sooner if you call up more men.` : '';
  // (The playtest of 25 December 2026: Finland's heavy tanks went from January 1941 to April 1942, and the card named the new month and never that it had moved.)
  const moved = w && w.order === undefined && due > w.due && left < FAR ? `Promised for ${when(w.due)}, now ${date}: ${lateWords(s, u, road)}.` : '';
  if (w) return {
    ...base, on: true, can: up, why: up ? '' : notYet, label: 'Stop working toward it', terms: '',
    under: held || (w.order !== undefined ? 'Ordered and paid for.' : `${moved || 'Your staff takes every step by itself.'}${call}`),
    share: Math.max(0.03, Math.min(1, (s.turn - w.since) / Math.max(1, due - w.since))), step: held || stepOf(rows, next, road),
  };
  // (With heavy tanks under way, anti-tank guns a turn of saving away read "here in 10 turns" and nothing said why.)
  const first = up && left < FAR && book.behind(u) ? ` ${listed(book.going.map((x, i) => `${i ? 'your' : 'Your'} ${saidName(x.name)}`))} ${book.going.length > 1 || manyOf(book.going[0].name) ? 'come' : 'comes'} first${u.state === 'poor' ? ': order this unit yourself to have it sooner' : ''}.` : '';
  const why = !up ? notYet : whyNoWish(s, nat, u) ?? '', total = shown(u.cost) + (u.road.works?.costs ?? []).reduce((x, y) => x + shown(y), 0);
  // (The same playtest: in peace a corps of heavy tanks stood for a third to a half of a small country's new infantry. The choice is his, so its price is said in divisions too.)
  const worth = book.division > 0 ? Math.round(total / book.division) : 0, price = `${num(total)} in all${worth > 1 ? `, the price of about ${num(worth)} infantry divisions` : ''}`;
  return {
    ...base, on: false, can: !why, why, label: 'Make it happen', terms: date ? `${manyOf(wholeName(u)) ? 'they are' : 'it is'} here in ${turns(left)}: ${date}` : 'no date yet',
    under: why || held || `Your staff takes every step${total > 0 ? ` and pays from the treasury: ${price}` : ''}.${first}${call}`, share: 0, step: '',
  };
}

/** The units under way, for the list of what is on order: the first pressed first. */
export function wishOrders(s: Game, book: WishBook, gain: number, up: boolean): WishOrder[] {
  return book.on.flatMap((w) => {
    const u = book.card(w);
    if (!u) return [];
    const c = wishCard(s, u, book, gain, up, '');
    return c ? [{ key: w.key, id: u.id, own: u.own, name: w.name, ready: c.ready, turns: c.turns, share: c.share, step: c.step, act: up ? c.act : '', order: w.order ?? -1 }] : [];
  });
}

/** A unit he is told of: it comes later than promised (the month that is found, wish.ts noteLate), or waits on what only he can give, the men of a wider call-up or something his staff cannot bring. Nothing while every one is on its way. */
export function wishWaits(s: Game, book: WishBook, gain: number, menSaid: boolean): { title: string; tip: string }[] {
  const late = book.on.filter((w) => { const u = w.order === undefined && w.late === s.turn ? book.card(w) : null; return !!u && !u.road.stuck && book.dueOf(w) - s.turn < FAR; });
  const rows = book.on.flatMap((w) => {
    if (w.order !== undefined || (late.length > 1 && late.includes(w))) return [];
    const u = book.card(w), name = w.name.toUpperCase(), it = manyOf(w.name), said = saidName(w.name);
    // (Its staff gives it up as the next month opens, wish.ts stillHad: until then the card may come back.)
    if (!u) return w.lost === undefined ? [] : [{ title: `YOUR ${name} CANNOT COME`, tip: `Your country can no longer raise ${said}. If that is still so next month your staff gives ${it ? 'them' : 'it'} up, and you can ask for another unit in ${it ? 'their' : 'its'} place.` }];
    if (u.road.stuck) return [{ title: `YOUR ${name} ${it ? 'ARE' : 'IS'} HELD UP`, tip: `Your ${said} ${it ? 'are' : 'is'} held up. ${heldWords(s, u, gain)} Your staff goes on when that has changed.` }];
    const men = u.needs.find((x) => x.k === 'men' && !x.ok && x.fix);
    if (w.late === s.turn) {
      const day = book.dueOf(w), call = men ? book.sooner(u) : 0;
      if (day - s.turn >= FAR) return [{ title: `YOUR ${name} ${it ? 'ARE' : 'IS'} HELD UP`, tip: `Your ${said} ${it ? 'were' : 'was'} promised for ${when(w.due)}, and now there is no date. ${heldWords(s, u, gain)}` }];
      return [{ title: `YOUR ${name} ${it ? 'COME' : 'COMES'} LATER`, tip: `Your ${said} ${it ? 'were' : 'was'} promised for ${when(w.due)} and now ${it ? 'come' : 'comes'} in ${when(day)}: ${lateWords(s, u, book.roadOf(w))}.${call > 0 ? ` If you call up more of your people, ${it ? 'they are' : 'it is'} here ${turns(call)} sooner.` : ''}` }];
    }
    // (Only once nothing else holds it up: while the research runs, the next classes come of age.)
    const soon = men && !menSaid && !u.needs.some((x) => !x.ok && x.k !== 'men' && x.k !== 'money') ? book.sooner(u) : 0;
    if (!men || soon <= 0) return [];
    return [{ title: `YOUR ${name} ${it ? 'WAIT' : 'WAITS'} FOR MEN`, tip: `Your staff has done what it can: ${it ? 'they take' : 'it takes'} ${men.text}, and ${men.tail}. If you call up more of your people, ${it ? 'they are' : 'it is'} here ${turns(soon)} sooner. That is yours to decide.` }];
  });
  if (late.length < 2) return rows;
  // (Two or three that a bad month puts off share one row.)
  const whys = late.map((w) => lateWords(s, book.card(w)!, book.roadOf(w))), one = whys.every((x) => x === whys[0]);
  const each = late.map((w, i) => `${saidName(w.name)} in ${when(book.dueOf(w))} (promised for ${when(w.due)}${one ? '' : `; ${whys[i]}`})`);
  const call = late.some((w) => { const u = book.card(w)!; return u.needs.some((x) => x.k === 'men' && !x.ok && x.fix) && book.sooner(u) > 0; });
  return [{ title: `${late.length} UNITS COME LATER`, tip: `${late.length === 2 ? 'Two' : 'Three'} units come later than promised${one ? `, because ${whys[0]}` : ''}: ${each.length > 1 ? `${each.slice(0, -1).join(', ')} and ${each[each.length - 1]}` : each[0]}.${call ? ' If you call up more of your people, they come sooner.' : ''}` }, ...rows];
}

const HERE: Record<string, (where: string, many: boolean) => string> = {
  air: (at) => `The first crews are flying${at ? ` from ${at}` : ''}.`,
  ship: (at) => `The yard${at ? ` at ${at}` : ''} has launched, fitted out and handed over.`,
  tank: (at, many) => `${many ? 'They have' : 'It has'} rolled out of the works${at ? ` in ${at}` : ''}.`,
  men: (at, many) => `${many ? 'They have marched out of their' : 'It has marched out of its'} barracks${at ? ` in ${at}` : ''}.`,
};
/** (By the unit's own id: "elite" is Germany's heavy tanks and America's Marines both.) */
const kindOf = (key: string, id: string): string => (/^air:/.test(key) ? 'air' : /^ship:/.test(key) ? 'ship' : ['arm', 'heavy', 'mot', 'art', 'at'].includes(id) ? 'tank' : 'men');

/** The card of the day a unit he asked for is here: its title, its sentence, and which studio picture stands on it (`unit`, by the BUILD screen's own ids, and whether it is one of the country's own formations). */
export function wishHere(s: Game, w: Wish, u: BoardUnit | undefined): { nat: string; title: string; kicker: string; text: string; more: string; facts: { label: string; value: string }[]; region: number; good: boolean; unit: string; own: boolean } {
  const name = w.name, it = manyOf(name), at = s.regions[w.city ?? -1], town = at?.owner === s.human ? townName(at) : ''; // (a city lost in the last month: the corps stands elsewhere)
  const corps = w.label ? s.corps.find((c) => c.nat === s.human && !c.dead && c.name === w.label) : undefined, spot = corps ? s.regions[corps.reg] : at;
  const took = s.turn - w.since;
  return {
    nat: s.human!, title: `YOUR ${name.toUpperCase()} ${it ? 'ARE' : 'IS'} HERE`, kicker: `As you asked \u00B7 ${when(s.turn)}`, good: true,
    text: `${HERE[kindOf(w.key, u?.id ?? '')](town, it)} You asked for ${it ? 'them' : 'it'} ${took <= 0 ? 'this month' : `${turns(took)} ago`}.`,
    more: spot ? `${corps ? `${corps.name} waits` : it ? 'They wait' : 'It waits'} for your orders in ${spot.name}.` : '',
    facts: [
      ...(corps ? [{ label: 'Strength', value: turnsOf(corps.divs, 'division') }] : []),
      ...w.steps.map((x) => ({ label: x.k === 'tech' ? 'Researched' : 'Built for it', value: x.text })),
    ].slice(0, 3),
    region: spot?.id ?? -1, unit: u?.id ?? '', own: u?.own ?? false,
  };
}
const turnsOf = (n: number, what: string): string => `${n} ${what}${n === 1 ? '' : 's'}`;
