// MAKE IT HAPPEN on the BUILD screen (release 2, the player's own units; src/campaign/wish.ts). One press on a unit he
// cannot order yet and his staff takes every step to it. Here are the words and the drawing's figures: the road to a unit
// as rows with a bar each, the button and what it promises, the units under way for the page's list, the row of the chief
// of staff's list when a unit waits on something only the player can give, and the card of the day it is here.
//
// The road is worked out in the same rounded money the screen shows, so the date under the button is the one the card's
// own "turns away" says.

import { BUDGET } from '../../../src/campaign/economy';
import { techById } from '../../../src/campaign/tech';
import { menLeft } from '../../../src/campaign/manpower';
import { FAR, callUpFor, type BoardUnit, type RaiseBoard } from '../../../src/campaign/raiseboard';
import { townName } from '../../../src/campaign/towns';
import { askedNames, fellFor, firstWords, aimOf, LATE, menPool, saidName, manyOf, plan, roadRows, untilWords, wholeName, whyNoWish, wishOn, wishesOf, type Aim, type Plan, type Pool, type Road, type Wish } from '../../../src/campaign/wish';
import { forcesOf, unitsOf } from '../../../src/campaign/forces';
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
function aimHere(s: Game, u: BoardUnit, w?: Wish): Aim {
  const a = aimOf(s, u, w), W = a.road.works;
  return { ...a, cost: shown(a.cost), road: W ? { ...a.road, works: { ...W, costs: W.costs.map(shown) } } : a.road };
}

/** The roads to every unit he wished for that is not ordered yet, each with the first call of those pressed before it. `home` is the board of the whole country, `money` and `gain` as the screen shows them. */
export function wishBook(s: Game, home: RaiseBoard | null, money: number, gain: number) {
  const nat = s.human!, on = wishesOf(s, nat).filter((w) => w.came === undefined), stood = menPool(s, nat), pool: Pool | null = stood && { ...stood, paid: shown(stood.paid ?? 0) }; // (in the money the screen shows, as all of this)
  const card = (w: Wish): BoardUnit | undefined => home?.units.find((u) => bare(u.key) === w.key);
  const going = on.flatMap((w) => { const u = w.order === undefined ? card(w) : undefined; return u ? [{ w, aim: aimHere(s, u, w) }] : []; });
  let early: Pool | null = null;
  const lay = (aims: Aim[], men = pool): Plan => plan(s, nat, aims, money, gain, men), begun: Aim[] = going.map((x) => ({ ...x.aim, first: 1 }));
  /** The reserve as it stands once the next class is called up early. */
  const withClass = (): Pool | null => (early ??= pool && { ...menPool(s, nat, true)!, paid: pool.paid });
  const list = going.length ? lay(begun) : null;
  // (Whose research takes a team off other work is settled for these: a unit he looks at settles it for itself alone.)
  if (list) for (const x of [...begun, ...going.map((y) => y.aim)]) x.lend = false;
  if (list) for (const x of list.lent) begun[x.by].lend = going[x.by].aim.lend = true;
  /** Where a card's unit stands among them: the wish given, or the one he asked for by itself. */
  const at = (u: BoardUnit, w?: Wish): number => going.findIndex((x) => (w ? x.w === w : x.w.key === bare(u.key) && x.w.force === undefined));
  const roadOf = (w: Wish): Road | null => list?.roads[going.findIndex((x) => x.w === w)] ?? null;
  /** The turn a wish's unit stands, as things are; FAR turns from now where nothing brings it. */
  const dueOf = (w: Wish): number => (w.order !== undefined ? w.due : s.turn + (roadOf(w)?.ready ?? FAR));
  /** The road to a unit he has not pressed, behind those he has; and which of those come later for it (wish.ts plan). */
  const asked = new Map<string, Plan>();
  const offered = (u: BoardUnit): Plan => { let p = asked.get(u.key); if (!p) asked.set(u.key, p = lay([...going.map((x) => x.aim), aimHere(s, u)])); return p; };
  const offer = (u: BoardUnit): Road => offered(u).roads[going.length];
  const puts = (u: BoardUnit): { w: Wish; turns: number; men: boolean }[] => offered(u).gives.filter((x) => x.ahead === going.length).map((x) => ({ w: going[x.behind].w, turns: x.turns, men: x.men }));
  /** How many turns sooner it stands if he calls up more of his people for it: 0 where that changes nothing. */
  const sooner = (u: BoardUnit, w?: Wish): number => {
    const i = at(u, w), k = i >= 0 ? i : going.length, now = i >= 0 ? list! : offered(u);
    const fix = u.needs.find((x) => x.k === 'men')?.fix;
    if (!fix || u.road.called >= now.men[k]) return 0;
    const aims = begun.slice(), called = { ...(i >= 0 ? begun[i] : aimHere(s, u)), call: fix.do !== 'early', lend: undefined };
    aims.splice(k, 1, called);
    const than = lay(aims, fix.do === 'early' ? withClass() : pool).roads[k].ready;
    return than >= FAR ? 0 : Math.max(0, now.roads[k].ready - than);
  };
  /** How many turns later it comes for the units that go before it: their price, their men and their factories come first. */
  const behind = (u: BoardUnit, w?: Wish): number => {
    const i = at(u, w), p = i >= 0 ? list! : offered(u), k = i >= 0 ? i : going.length;
    return p.order[0] === k ? 0 : Math.max(0, p.roads[k].ready - lay([i >= 0 ? begun[i] : aimHere(s, u)]).roads[0].ready);
  };
  /** What a division of infantry costs, for a price said in them; 0 where it costs no money (China pays in rifles). */
  const inf = home?.units.find((u) => bare(u.key) === 'corps:inf'), division = inf && inf.men > 0 ? shown(inf.cost) / inf.men : 0;
  /** The work teams are taken off for a unit he has not pressed, each once; and the work put aside for those he has, with the turn a team is back at it. */
  const lent = (u: BoardUnit): { name: string; until: string }[] => {
    const p = offered(u);
    return [...new Set(p.lent.filter((x) => x.by === going.length).map((x) => x.of))].map((id) => ({ name: techById(id)!.name, until: untilWords(s, p.back.get(id)) }));
  };
  const aside = (): { name: string; until: string }[] => (s.nations[nat].tech?.aside ?? []).flatMap((w) => (list?.back.has(w.id) ? [{ name: techById(w.id)!.name, until: untilWords(s, list.back.get(w.id)) }] : []));
  /** The units still to be ordered that go before this one. */
  const before = (w: Wish): Wish[] => list ? list.order.slice(0, Math.max(0, list.order.indexOf(going.findIndex((x) => x.w === w)))).map((i) => going[i].w) : [];
  /** (forces.ts) The roads to several units he has not pressed, all of them behind those he has, in this order: the first is `going.length` on the plan. */
  const together = (us: BoardUnit[]): Plan => lay([...going.map((x) => x.aim), ...us.map((u) => aimHere(s, u))]);
  /** The same with more of his people called up, where they take more men than there are; null where that changes nothing. `some`: also where one call does not bring the men for all of them. */
  const called = (us: BoardUnit[], some = false): { plan: Plan; call: NonNullable<ReturnType<typeof callUpFor>> } | null => {
    const aims = us.map((u) => aimHere(s, u)), call = pool ? callUpFor(s, nat, some ? menLeft(s, nat) + Math.min(...aims.flatMap((a) => (a.men > 0 ? [a.men] : []))) : [...going.map((x) => x.aim), ...aims].reduce((t, a) => t + a.men, 0)) : null;
    return call && { plan: call.early ? lay([...going.map((x) => x.aim), ...aims], withClass()) : lay([...going.map((x) => x.aim), ...aims.map((a) => ({ ...a, call: true, road: { ...a.road, called: call.turns } }))]), call };
  };
  return { on, card, together, called, roadOf, dueOf, offer, puts, lent, aside, sooner, behind, before, division, going: going.map((x) => x.w) };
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
/** What he can do about the men a unit waits for, in the middle of a sentence. */
const callWords = (u: BoardUnit): string => (u.needs.find((x) => x.k === 'men')?.fix?.do === 'early' ? 'call up the next class early' : 'call up more of your people');
/** Why a unit under way has no date, in a sentence; '' where it has one. */
export function heldWords(s: Game, u: BoardUnit, gain: number): string {
  if (u.road.stuck) return u.why ? cap(u.why) : 'Nothing your staff can do brings it now.';
  // (Or the armies in the field draw every man who comes of age before it has its own.)
  if (u.road.men >= FAR || (gain > 0 && u.needs.some((x) => x.k === 'men' && !x.ok))) return u.needs.some((x) => x.k === 'men' && x.fix) ? `There are no men for it: ${callWords(u)}.` : 'There are no men for it.';
  return gain <= 0 ? 'Your treasury is not growing, so there is no date yet.' : '';
}
/** "Your heavy tanks and your paratroopers come first": the units asked for before this one. */
const comeFirst = (list: Wish[]): string => {
  const names = askedNames(list);
  return `${listed(names.map((x, i) => `${i ? 'your' : 'Your'} ${x}`))} ${names.length > 1 || manyOf(names[0]) ? 'come' : 'comes'} first`;
};
/** "A research team leaves Long-range fighters until June 1940 for them, and nothing it has learned is lost.": what a unit's research takes teams off. */
export function lentWords(list: { name: string; until: string }[], it: string): string {
  const one = list.length === 1;
  return list.length ? ` ${one ? 'A research team leaves' : `${COUNT[list.length] ?? list.length} research teams leave their work,`} ${listed(list.map((x) => `${x.name}${x.until}`))}${one ? '' : ','} for ${it}, and nothing ${one ? 'it has' : 'they have'} learned is lost.` : '';
}
/** " Work on Long-range fighters waits until June 1940.": of a unit under way whose research has a team that was on that. */
const awayWords = (list: { name: string; until: string }[]): string => (list.length ? ` Work on ${listed(list.map((x) => `${x.name} waits${x.until}`))}.` : '');
/** Why a unit comes later than it was promised, by the last thing it still waits on. */
export function lateWords(s: Game, u: BoardUnit, book: WishBook, w: Wish): string {
  const fell = fellFor(s, book.on, w, LATE);
  if (fell) return `${fell.town} has fallen, with the ${fell.what === 'factory' ? 'factory' : 'shipyard'} that was going up there`;
  const last = (book.roadOf(w)?.legs ?? []).filter((x) => x.k !== 'build').reduce<Road['legs'][number] | null>((x, y) => (x && x.to >= y.to ? x : y), null), first = book.before(w).filter((x) => w.force === undefined || x.force !== w.force);
  // (The second playtest: Japan's artillery "the money comes in more slowly", five months running. It came in as ever, and lay ready for the heavy tanks.)
  // (And only where they are the most of it: heavy tanks two years late for want of men are not late for the artillery that went before them.)
  if (first.length && (!last || ['money', 'men', 'line'].includes(last.k)) && book.behind(u, w) * 2 >= book.dueOf(w) - w.due) return comeFirst(first).replace(/^Your/, 'your');
  switch (last?.k) {
    case 'men': return s.nations[s.human!].atWar.length ? 'the war is taking your men' : 'your reserve of men is short';
    case 'arms': return 'rifles are short';
    case 'line': return u.road.lines[0]?.id.split(':')[1] === 'abroad' ? 'only one shipment comes at a time' : u.road.lines[0]?.id.split(':')[1] === 'slip' ? 'your shipyard is busy' : u.road.lines[0]?.id.split(':')[1] === 'foot' ? 'your towns are busy' : 'your factory is busy';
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
  const nat = s.human, w = book.on.find((x) => x.key === bare(u.key) && x.force === undefined) ?? null, act = `raise:wish:${bare(u.key)}`;
  if (!w && (u.state === 'ready' || u.road.stuck)) return null;
  const road = w ? book.roadOf(w) : book.offer(u), due = w ? book.dueOf(w) : s.turn + road!.ready, left = Math.min(FAR, due - s.turn);
  const { rows, now, next } = rowsOf(s, w, road), date = left >= FAR ? '' : when(due), held = left >= FAR ? heldWords(s, u, gain) : '';
  const base = { act, turns: left, ready: date, rows, now, title: `The road to your ${saidName(wholeName(u))}`, has: hasWords(u) };
  const soon = up && due - s.turn > 1 ? book.sooner(u) : 0, call = soon > 0 ? ` ${cap(turns(soon))} sooner if you call up more men.` : '';
  // (The playtest of 25 December 2026: Finland's heavy tanks went from January 1941 to April 1942, and the card named the new month and never that it had moved.)
  const moved = w && w.order === undefined && due > w.due && left < FAR ? `Promised for ${when(w.due)}, now ${date}: ${lateWords(s, u, book, w)}.` : '';
  if (w) return {
    ...base, on: true, can: up, why: up ? '' : notYet, label: 'Stop working toward it', terms: '',
    under: held || (w.order !== undefined ? 'Ordered and paid for.' : `${moved || 'Your staff takes every step by itself.'}${road!.legs.some((x) => x.k === 'tech' && x.to > 0) ? awayWords(book.aside()) : ''}${call}`),
    share: Math.max(0.03, Math.min(1, (s.turn - w.since) / Math.max(1, due - w.since))), step: held || stepOf(rows, next, road),
  };
  // (With heavy tanks under way, anti-tank guns a turn of saving away read "here in 10 turns" and nothing said why.)
  const puts = up && left < FAR ? book.puts(u) : [], first = puts.length ? ` ${manyOf(wholeName(u)) ? 'They go' : 'It goes'} before ${firstWords(puts)}.` : up && left < FAR && book.behind(u) > 0 ? ` ${comeFirst(book.going)}${u.state === 'poor' ? ': order this unit yourself to have it sooner' : ''}.` : '';
  const why = !up ? notYet : whyNoWish(s, nat, u) ?? '', total = shown(u.cost) + (u.road.works?.costs ?? []).reduce((x, y) => x + shown(y), 0);
  // (The same playtest: in peace a corps of heavy tanks stood for a third to a half of a small country's new infantry. The choice is his, so its price is said in divisions too.)
  const worth = book.division > 0 ? Math.round(total / book.division) : 0, price = `${num(total)} in all${worth > 1 ? `, the price of about ${num(worth)} infantry divisions` : ''}`;
  return {
    ...base, on: false, can: !why, why, label: 'Make it happen', terms: date ? `${manyOf(wholeName(u)) ? 'they are' : 'it is'} here in ${turns(left)}: ${date}` : 'no date yet',
    under: why || held || `Your staff takes every step${total > 0 ? ` and pays from the treasury: ${price}` : ''}.${lentWords(up ? book.lent(u) : [], manyOf(wholeName(u)) ? 'them' : 'it')}${first}${call}`, share: 0, step: '',
  };
}

/** The units under way, for the list of what is on order: the first pressed first. */
export function wishOrders(s: Game, book: WishBook, gain: number, up: boolean): WishOrder[] {
  return book.on.filter((w) => w.force === undefined).flatMap((w) => {
    const u = book.card(w);
    if (!u) return [];
    const c = wishCard(s, u, book, gain, up, '');
    return c ? [{ key: w.key, id: u.id, own: u.own, name: w.name, ready: c.ready, turns: c.turns, share: c.share, step: c.step, act: up ? c.act : '', order: w.order ?? -1 }] : [];
  });
}

/** A row of the list for units he asked for. `men`: they wait for what only he can give, and the row stands month after month until he does or the classes come of age. */
export interface WishWait { title: string; tip: string; men?: boolean; /** It is news of this month, though what it tells of may wait for men too. */ news?: boolean; said?: string }
const COUNT = ['', 'One', 'Two', 'Three'];
const joined = (each: string[]): string => (each.length > 1 ? `${each.slice(0, -1).join(', ')} and ${each[each.length - 1]}` : each[0]);
/** A unit or a force that comes later than promised, found as this month opened (wish.ts noteLate): why, the day it was promised for, and the turns it gains if he calls up more men, 0 where that brings nothing. */
interface Late { w: Wish; why: string; call: number; how: string; due: number }
/** (The units of a force go by its name, and it is told of once: forces.ts.) */
const called = (w: Wish): string => w.group ?? w.name;
function lateOf(s: Game, book: WishBook): Late[] {
  const late: Late[] = [];
  for (const w of book.on) {
    const u = w.order === undefined && w.late === s.turn ? book.card(w) : undefined;
    if (u && !u.road.stuck && book.dueOf(w) - s.turn < FAR) late.push({ w, why: lateWords(s, u, book, w), call: u.needs.some((x) => x.k === 'men' && !x.ok && x.fix) ? book.sooner(u, w) : 0, how: callWords(u), due: w.due });
  }
  // (A force that comes later as a whole: the last of its units says why.)
  for (const f of forcesOf(s)) if (f.late === s.turn) {
    const last = unitsOf(s, f).filter((w) => w.order === undefined && w.came === undefined).reduce<Wish | null>((x, y) => (x && book.dueOf(x) >= book.dueOf(y) ? x : y), null), u = last && book.card(last);
    if (last && u && !u.road.stuck && book.dueOf(last) - s.turn < FAR) late.push({ w: last, why: lateWords(s, u, book, last), call: 0, how: '', due: f.due });
  }
  return late;
}
/** "Your heavy tanks were promised for March 1941 and now come in June 1941: your factory is busy." */
function lateSaid(book: WishBook, late: Late[]): string {
  if (late.length === 1) {
    const { w, why, call, how, due } = late[0], many = manyOf(called(w));
    return `Your ${saidName(called(w))} ${many ? 'were' : 'was'} promised for ${when(due)} and now ${many ? 'come' : 'comes'} in ${when(book.dueOf(w))}: ${why}.${call > 0 ? ` If you ${how}, ${many ? 'they are' : 'it is'} here ${turns(call)} sooner.` : ''}`;
  }
  const one = late.every((x) => x.why === late[0].why), more = late.find((x) => x.call > 0);
  return `${COUNT[late.length] ?? late.length} units come later than promised${one ? `, because ${late[0].why}` : ''}: ${joined(late.map(({ w, why, due }) => `${saidName(called(w))} in ${when(book.dueOf(w))} (promised for ${when(due)}${one ? '' : `; ${why}`})`))}.${more ? ` If you ${more.how}, they come sooner.` : ''}`;
}
/**
 * The month's news of those whose delay he can do nothing about; '' where there is none. (The playtest of whole campaigns,
 * 26 December 2026: YOUR BREAKTHROUGH FORCE COMES LATER took one of the five places on his list in 101 months of 1,652, the
 * first in 49 of them, and there was nothing to press.) His list keeps the ones a call for more men brings sooner.
 */
export function lateNews(s: Game, book: WishBook): string { const late = lateOf(s, book).filter((x) => !x.call); return late.length ? lateSaid(book, late) : ''; }
/** A unit he is told of: it comes later than promised (the month that is found, wish.ts noteLate) and more men would bring it sooner, or waits on what only he can give, the men of a wider call-up or something his staff cannot bring. Two or three of one sort share a row. Nothing while every one is on its way. */
export function wishWaits(s: Game, book: WishBook, gain: number, menSaid: boolean): WishWait[] {
  const rows: WishWait[] = [], held: { w: Wish; why: string; was: string }[] = [], late = lateOf(s, book).filter((x) => x.call > 0), men: { w: Wish; text: string; tail: string; soon: number; how: string }[] = [];
  const told1 = (list: { w: Wish }[], w: Wish): boolean => w.force !== undefined && list.some((x) => x.w.force === w.force);
  for (const w of book.on) {
    if (w.order !== undefined) continue;
    const u = book.card(w), it = manyOf(w.name), said = saidName(w.name);
    // (Its staff gives it up as the next month opens, wish.ts stillHad: until then the card may come back.)
    if (!u) { if (w.lost !== undefined) rows.push({ title: `YOUR ${w.name.toUpperCase()} CANNOT COME`, tip: `Your country can no longer raise ${said}. If that is still so next month your staff gives ${it ? 'them' : 'it'} up, and you can ask for another unit in ${it ? 'their' : 'its'} place.` }); continue; }
    const need = u.needs.find((x) => x.k === 'men' && !x.ok && x.fix), day = book.dueOf(w), told = w.late === s.turn;
    if (u.road.stuck) { if (!told1(held, w)) held.push({ w, why: heldWords(s, u, gain), was: '' }); }
    else if (told && day - s.turn >= FAR) held.push({ w, why: heldWords(s, u, gain), was: when(w.due) });
    else if (late.some((x) => x.w === w)) { /* said below */ }
    // (Only once nothing else holds it up: while the research runs, the next classes come of age.)
    else if (need && !menSaid && !u.needs.some((x) => !x.ok && x.k !== 'men' && x.k !== 'money')) { const soon = told1(men, w) ? 0 : book.sooner(u, w); if (soon > 0) men.push({ w, text: need.text, tail: need.tail, soon, how: callWords(u) }); }
  }
  const name = (w: Wish): string => called(w).toUpperCase(), is = (w: Wish, many: string, one: string): string => (manyOf(called(w)) ? many : one);
  const same = (whys: string[]): boolean => whys.every((x) => x === whys[0]), names = (list: { w: Wish }[]): string => joined(list.map(({ w }) => saidName(called(w))));
  // (The second playtest of 25 December 2026: Germany of March 1944 had three rows, two of them the same but for the unit's name.)
  if (held.length === 1) {
    const { w, why, was } = held[0], said = saidName(called(w));
    rows.push({ title: `YOUR ${name(w)} ${is(w, 'ARE', 'IS')} HELD UP`, tip: was ? `Your ${said} ${is(w, 'were', 'was')} promised for ${was}, and now there is no date. ${why}` : `Your ${said} ${is(w, 'are', 'is')} held up. ${why} Your staff goes on when that has changed.` });
  } else if (held.length) rows.push({ title: `${held.length} UNITS ARE HELD UP`, tip: `${COUNT[held.length] ?? held.length} units you asked for are held up: ${names(held)}. ${same(held.map((x) => x.why)) ? held[0].why : held.map((x) => `${cap(saidName(called(x.w)))}: ${x.why.charAt(0).toLowerCase()}${x.why.slice(1)}`).join(' ')} Your staff goes on when that has changed.` });
  if (men.length === 1) {
    const { w, text, tail, soon, how } = men[0];
    rows.push({ title: `YOUR ${name(w)} ${is(w, 'WAIT', 'WAITS')} FOR MEN`, men: true, said: `your ${saidName(called(w))} ${is(w, 'wait', 'waits')} for men`, tip: `Your staff has done what it can: ${is(w, 'they take', 'it takes')} ${text}, and ${tail}. If you ${how}, ${is(w, 'they are', 'it is')} here ${turns(soon)} sooner. That is yours to decide.` });
  } else if (men.length) rows.push({ title: `${men.length} UNITS WAIT FOR MEN`, men: true, said: `${men.length} units you asked for wait for men`, tip: `Your staff has done what it can for your ${joined(men.map(({ w }) => saidName(called(w))))}: they take ${joined(men.map((x) => x.text))}, and ${men[0].tail}. If you ${men[0].how}, they come sooner. That is yours to decide.` });
  if (late.length) rows.unshift({ title: late.length === 1 ? `YOUR ${name(late[0].w)} ${is(late[0].w, 'COME', 'COMES')} LATER` : `${late.length} UNITS COME LATER`, news: true, men: true, tip: lateSaid(book, late) });
  return rows;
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
    text: `${HERE[kindOf(w.key, u?.id ?? '')](town, it)} You asked for ${it ? 'them' : 'it'} ${took <= 0 ? 'this month' : `${took} month${took === 1 ? '' : 's'} ago`}.`,
    more: spot ? `${corps ? `${corps.name} waits` : it ? 'They wait' : 'It waits'} for your orders in ${spot.name}.` : '',
    facts: [
      ...(corps ? [{ label: 'Strength', value: turnsOf(corps.divs, 'division') }] : []),
      ...w.steps.map((x) => ({ label: x.k === 'tech' ? 'Researched' : 'Built for it', value: x.text })),
    ].slice(0, 3),
    region: spot?.id ?? -1, unit: u?.id ?? '', own: u?.own ?? false,
  };
}
const turnsOf = (n: number, what: string): string => `${n} ${what}${n === 1 ? '' : 's'}`;
