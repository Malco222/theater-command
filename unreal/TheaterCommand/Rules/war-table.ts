// (Release 2; Brian, 25 December 2026: "is there a way to send messages to your allies in the game?", "host a meeting with
// your allies", "you can debate how you want to attack and fight and who will do what".) THE WAR TABLE: what the two
// screens show, the war meeting and the message to one ally, and every press on them. The game's side draws what stands
// here and nothing else (Campaign/WarTable.cpp); the reckoning is src/campaign/meeting.ts and meetingtable.ts.
//
// A message being written is kept here and not in the save: until hands are shaken nothing has happened.

import { armiesSeen } from '../../../src/campaign/intel';
import { allied, atWar, bloc, placeName, sameSide, theName, theWords } from '../../../src/campaign/game';
import { fieldCtrl } from '../../../src/campaign/siege';
import * as M from '../../../src/campaign/meeting';
import * as T from '../../../src/campaign/meetingtable';
import * as J from '../../../src/campaign/joinwar';
import type { Game, MeetPlan, Pledge, PledgeTerm } from '../../../src/campaign/types';
import { turnToDate } from '../../../src/core/ticket';
import { NAME, nameOn } from '../../../src/campaign/goodname';
import { cap, listed } from './page-words';
import { type NamePage, namePage, namePress } from './war-name';

export interface TableButton { label: string; act: string; ok: boolean; tip: string; on?: boolean; /** ▲ how much the ally cares, 1 to 3. */ up?: number }
export interface TableCard { nat: string; name: string; quote: string; wants: string; fears: string; kept: number; broken: number; record: string; stance: 'for' | 'against'; turn: string; act: string; on: boolean }
export interface TablePlan { /** Where its arrow starts, or -1 (from over the sea); of a place to be held, where the enemy stands. */ from: number; region: number; nat: string; head: string; title: string; for: string[]; against: string[]; act: string; on: boolean; mine: boolean; asked: boolean; /** A place of their own, to be held: a line before it, and no arrow. */ hold: boolean; foe: string; foes: string }
export interface TableCase { id: string; text: string; why: string; force: number; moves: string; act: string }
export interface TableColumn { nat: string; name: string; me: boolean; on: boolean; act: string; jobs: TableButton[]; givesHead: string; gives: string[]; getsHead: string; gets: string[]; says: string; costs: number; gains: number; tilt: number; badge: string; tone: Tone }
export type Tone = 'good' | 'fair' | 'bad' | 'dim';
export interface TableTrust { nat: string; name: string; badge: string; tone: Tone; why: string; chips: TableButton[] }
export interface TableLetter { id: number; nat: string; name: string; text: string; buttons: TableButton[] }
export interface TablePromise { id: number; nat: string; mine: boolean; head: string; badge: string; tone: Tone; text: string; why: string; buttons: TableButton[] }
export interface TableView {
  open: '' | 'call' | 'meeting' | 'word' | 'book' | 'name';
  /** What came of the press, in a line; the war's own picture must be asked for anew (money, ground); a place to look at. */
  note: string; dirty: boolean; look: number;
  kicker: string; title: string; step: number; steps: TableButton[]; leave: TableButton;
  cards: TableCard[]; plans: TablePlan[];
  caseHead: string; caseNote: string; cases: TableCase[];
  columns: TableColumn[]; when: TableButton[];
  sweetHead: string; sweetNote: string; sweet: TableButton[]; pay: TableButton[]; payNote: string;
  sheetHead: string; sheet: { nat: string; name: string; text: string }[]; flags: { nat: string; word: string }[]; trust: TableTrust[]; foot: string;
  main: TableButton | null; side: TableButton[];
  allies: TableButton[]; asks: TableButton[]; whereHead: string; where: TableButton[]; whereNote: string; much: TableButton[];
  wire: { from: string; when: string; text: string } | null; badge: string; tone: Tone; badgeWhy: string;
  letters: TableLetter[]; promises: TablePromise[];
  /** WHERE YOU STAND (war-name.ts; release 2, row goodname): null on every other page. */
  name: NamePage | null;
}

type Ask = M.AskKind;
interface Draft { seed: number; /** Whose table it is: every campaign started from the menu has the same seed. */ me: string; turn: number; open: '' | 'call' | 'meeting' | 'word' | 'book' | 'name'; nat: string; ask: Ask | ''; at: number; foe: string; by: number; n: number; good: M.Good; amt: number; offers: PledgeTerm[]; more: boolean; /** The ally picked at the meeting's table. */ who: string; /** The allies he has asked to the table. */ seats: string[] }
const blank = (): Draft => ({ seed: 0, me: '', turn: -1, open: '', nat: '', ask: '', at: -1, foe: '', by: 0, n: 2, good: 'sup', amt: 10, offers: [], more: false, who: '', seats: [] });
let D: Draft = blank();

const nm = (g: Game, nat: string, start = false): string => (nat === 'UK' ? 'Britain' : theName(g.nations[nat], start));
/** The country's name for a heading, without its article. */
const bare = (g: Game, nat: string): string => (nat === 'UK' ? 'Britain' : g.nations[nat].name);
const at = (g: Game, id: number): string => placeName(g.regions[id].name);
const year = (turn: number): string => turnToDate(turn).label;
const FOES = { likely: 'LIKELY TO KEEP IT', shaky: 'SHAKY', doubt: 'DO NOT COUNT ON IT' } as const;
const TONE = { likely: 'good', shaky: 'fair', doubt: 'bad' } as const;
const ASKS: { id: Ask; label: string; tip: string }[] = [
  { id: 'strike', label: 'Attack with me', tip: 'It attacks a place you name, in a month you name.' },
  { id: 'hold', label: 'Hold your ground here', tip: 'It keeps troops at a place, so that you need not guard it.' },
  { id: 'busy', label: 'Keep them busy elsewhere', tip: 'It attacks an enemy on its own front, so that his troops cannot leave for yours.' },
  { id: 'land', label: 'Land from the sea', tip: 'It brings an army ashore on ground an enemy holds, where its own staff finds a beach, within half a year.' },
  { id: 'lend', label: 'Lend me troops', tip: 'It sends corps to stand beside your army.' },
  { id: 'goods', label: 'Send money or stores', tip: 'It sends you money, oil or supplies for three months.' },
  { id: 'war', label: 'Join my war', tip: 'It declares war on an enemy of yours that it is at peace with.' },
];
/** The asks there are in this war: a landing only where second fronts go by the map, or where an ally has a force before the Pacific's shores; a war to join where an ally stands aside from one. */
const asksOf = (g: Game): typeof ASKS => {
  const land = M.landingsOn(g) || M.alliesOf(g).some((n) => M.shoresFor(g, n, 1).length), war = J.joinersOf(g).length > 0;
  // (A country that keeps no stocks of oil and supplies can ask for money alone, and the door says so.)
  const money = g.human !== null && !M.usesGood(g, g.human, 'sup');
  return ASKS.filter((a) => (a.id === 'land' ? land : a.id === 'war' ? war : true)).map((a) => (a.id === 'goods' && money ? { ...a, label: 'Send money', tip: 'It sends you money for three months.' } : a));
};
/** Whom he can write to: the allies at war beside him, then those that stand aside from a war of his they could join. */
export function writeTo(g: Game, most = 99): string[] {
  const near = M.alliesOf(g), aside = J.joinersOf(g).filter((n) => !near.includes(n));
  return [...near.slice(0, Math.max(0, most - Math.min(2, aside.length))), ...aside].slice(0, most);
}
const GOODS: { good: M.Good; label: string }[] = [{ good: 'pp', label: 'Money' }, { good: 'oil', label: 'Oil' }, { good: 'sup', label: 'Supplies' }];
/** True where an ally has some of a good to spare and the player's country could use it (meeting.ts usesGood). */
const spares = (g: Game, nat: string, good: M.Good): boolean => M.usesGood(g, g.human!, good) && M.amounts(g, nat, good).length > 0;
const ups = (worth: number): number => (worth >= 1.8 ? 3 : worth >= 0.9 ? 2 : 1);
const btn = (label: string, act: string, tip = '', ok = true, on = false, up = 0): TableButton => ({ label, act, ok, tip, ...(on ? { on } : {}), ...(up ? { up } : {}) });
const code = (x: PledgeTerm): string => [x.kind, x.at ?? -1, x.good ?? '', x.amt ?? 0, x.next ?? 0].join(',');
function decode(g: Game, t: string): PledgeTerm {
  const [kind, reg, good, amt, next] = t.split(','), id = Number(reg);
  if (kind === 'goods') return { kind, good: good as M.Good, amt: Number(amt), months: M.MEETING.goods.months };
  if (kind === 'strike') return { kind, at: id, enemy: fieldCtrl(g, g.regions[id]), ...(next === '1' ? { next: 1 as const } : {}), by: g.turn + M.MEETING.nextIn };
  return kind === 'ground' ? { kind, at: id } : { kind: 'favor' };
}
/** Where a country's blow at a place would start: the neighbour with the most of its own army, else one its side holds. */
function startOf(g: Game, nat: string, id: number): number {
  let best = -1, top = 0;
  for (const n of g.regions[id].nb) {
    const r = g.regions[n], own = r.units.filter((c) => c.nat === nat && !c.dead).length;
    const v = own * 2 + (r.ctrl === nat ? 1 : 0);
    if (v > top) { top = v; best = n; }
  }
  return best >= 0 ? best : g.regions[id].nb.find((n) => sameSide(g, nat, g.regions[n].ctrl)) ?? -1;
}
/** Where a march of several provinces to a place would start: the nearest ground of its own, there where most of its army stands; -1 over the sea. */
function marchFrom(g: Game, nat: string, id: number): number {
  const seen = new Set([id]);
  for (let ring = [id], d = 0; d < 6 && ring.length; d++) {
    ring = [...new Set(ring.flatMap((i) => g.regions[i].nb))].filter((n) => !seen.has(n));
    for (const n of ring) seen.add(n);
    const own = ring.filter((n) => g.regions[n].ctrl === nat).map((n) => ({ n, k: g.regions[n].units.filter((c) => c.nat === nat && !c.dead).length })).sort((x, y) => y.k - x.k || x.n - y.n);
    if (own.length) return own[0].n;
  }
  return -1;
}
const same = (a: PledgeTerm, b: PledgeTerm): boolean => a.kind === b.kind && a.at === b.at && a.good === b.good && !!a.next === !!b.next;
/** What the player adds, in a few words for a chip. */
const chipWords = (g: Game, x: PledgeTerm): string => (x.kind === 'goods' ? `${cap(M.goodsWords(x.good!, x.amt!))} a month`
  : x.kind === 'ground' ? `It keeps ${at(g, x.at!)}` : x.kind === 'strike' ? `Your word: ${at(g, x.at!)} is next` : 'You owe it a favor');
/** A price on a button: goods of several kinds as one phrase ("2 oil and 8 supplies a month"), then the rest. */
function priceChips(g: Game, price: PledgeTerm[]): string[] {
  const goods = price.filter((x) => x.kind === 'goods');
  return goods.length < 2 ? price.map((x) => chipWords(g, x)) : [cap(M.goodsAMonth(goods)), ...price.filter((x) => x.kind !== 'goods').map((x) => chipWords(g, x))];
}

/** What can be laid on the scale for an ally as chips: what lies there already first, then one step of each kind more. */
function sweetChips(g: Game, nat: string, asks: PledgeTerm[], offers: PledgeTerm[], act: string): TableButton[] {
  const added = offers.filter((x) => (x.kind === 'strike' ? x.next : x.kind === 'goods' || x.kind === 'ground' || x.kind === 'favor')), rest = M.sweeteners(g, nat, asks, offers);
  const out = added.map((x) => btn(chipWords(g, x), `${act}${code(x)}`, 'Takes it off again.', true, true, ups(M.offerWorth(g, nat, x, asks))));
  for (const { good } of GOODS) {
    const on = added.find((x) => x.good === good)?.amt ?? 0, S = rest.filter((s) => s.term.good === good && s.term.amt! > on);
    // (Without one on: the smallest it cares for and the next. With one on: one step more.)
    for (const s of S.slice(0, on ? 1 : 2)) out.push(btn(chipWords(g, s.term), `${act}${code(s.term)}`, `You send it for ${s.term.months} months.`, true, false, ups(s.worth)));
  }
  for (const s of rest) if (s.term.kind !== 'goods' && !added.some((x) => same(x, s.term))) out.push(btn(chipWords(g, s.term), `${act}${code(s.term)}`,
    s.term.kind === 'favor' ? 'It will ask you for something later. Turn it down, and your word is broken.' : s.term.kind === 'ground' ? 'Once you have taken it, you hand it over.' : 'You promise to attack there within a few months.', true, false, ups(s.worth)));
  // (Where countries remember what he did, goodname.ts: a favor he has no credit for lies there greyed, with the ally's reason.)
  const stop = M.favorStop(g, nat);
  if (stop && !added.some((x) => x.kind === 'favor') && !M.council(g).pledges.some((v) => !v.end && v.kind === 'favor' && v.by === g.human && v.to === nat)) out.push(btn('You owe it a favor', '', `It says: "${stop}"`, false));
  return out;
}

// ---- The meeting ----------------------------------------------------------------------------------------------------------------

function foesAt(g: Game, id: number, enemy = ''): { foe: string; foes: string } {
  // (At a place to be held: those that stand next door.)
  const foe = enemy || fieldCtrl(g, g.regions[id]), rows = armiesSeen(g, g.human).filter((a) => (enemy ? g.regions[id].nb.includes(a.reg) : a.reg === id) && !a.mine && a.nat !== g.human);
  // (In corps, as every offer at the table is.)
  const c = rows.filter((a) => M.foesWith(g, g.human!).includes(a.nat) || a.nat === foe).reduce((s, a) => s + a.corps, 0);
  return { foe, foes: c === 0 ? 'nobody seen' : `${c} corps${enemy ? ' next door' : ''}` };
}
/** The side a place would be attacked from: the ground beside it with the most enemy troops he can see, or -1. */
function pressFrom(g: Game, id: number): number {
  const near = g.regions[id].nb.filter((j) => atWar(g, g.human!, fieldCtrl(g, g.regions[j]))), rows = armiesSeen(g, g.human);
  const w = (j: number): number => rows.reduce((s, a) => (a.reg === j && !a.mine ? s + a.corps : s), 0);
  return near.sort((a, b) => w(b) - w(a) || a - b)[0] ?? -1;
}
const record = (k: number, b: number): string => {
  const t = (n: number): string => (n === 1 ? 'once' : n === 2 ? 'twice' : `${n} times`);
  return k || b ? listed([...(k ? [`kept ${t(k)}`] : []), ...(b ? [`broken ${t(b)}`] : [])]).replace(' and ', ', ') : 'No promises made yet';
};
/** What an ally says of the plan on the table. */
function quoteOf(g: Game, nat: string, plan: MeetPlan): string {
  const P = at(g, plan.at), m = T.meetingNow(g)!, own = m.plans.find((p) => p.by === nat), s = T.stanceOn(g, nat, plan), R = M.readingOf(g, nat);
  const b = M.blowAt(g, nat, plan.at);
  if (plan.hold) {
    const mine = g.regions[plan.at].ctrl === nat, F = nm(g, plan.enemy, true);
    if (plan.by === nat) return R.fear > 0.25 ? `${F} stands before ${P}. Alone I cannot hold it.` : `${F} is gathering before ${P}. Stand with me there.`;
    if ((m.swayed[`${nat}:${plan.at}`] ?? 0) > 0 && s >= 0) return `You have a point. We hold ${P}, then.`;
    if (!M.foesWith(g, nat).includes(plan.enemy)) return `${F} is no enemy of mine. What is ${P} to me?`;
    if (s >= 0 && mine) return `You would stand with me at ${P}? Then we hold it.`;
    if (s >= 0) return g.regions[plan.at].nb.some((j) => g.regions[j].ctrl === nat) ? `If ${P} goes, I am next. Tell me what you need.` : `${cap(P)} must not fall. Tell me what you need.`;
    return own && !own.hold ? `You talk of holding on. I could be in ${at(g, own.at)}.` : own ? `And who helps me at ${at(g, own.at)}?` : `${cap(P)} is a long way from my war.`;
  }
  const isle = plan.by === nat && !b ? M.shoreNow(g, nat, plan.at) : null;
  if (isle) return `My men lie ready at ${at(g, isle.quay)}. ${isle.no === 'air' ? `Clear the sky, and ${P} is ours.` : isle.no === 'sea' || isle.no === 'risk' ? `Clear the sea, and ${P} is ours.` : `Come with me to ${P}.`}`;
  if (plan.by === nat && !b && T.shoreOf(g, nat)?.id === plan.at) return `My ships lie ready. ${cap(P)}, if you keep its army away.`;
  if (plan.by === nat) return b && b.odds >= 1 ? `My staff gives ${P} ${b.odds.toFixed(1)} to 1. Why wait?` : `${cap(P)} is what I need. Come with me.`;
  if ((m.swayed[`${nat}:${plan.at}`] ?? 0) > 0 && s >= 0) return `You have a point. ${cap(P)}, then.`;
  if (!M.foesWith(g, nat).includes(plan.enemy)) return `${nm(g, plan.enemy, true)} is no enemy of mine. What is ${P} to me?`;
  if (s >= 0) return M.brunt(g, nat, plan.enemy) >= 0.3 ? `Strike at ${P}, and I will feel it on my own front.` : `${cap(P)}? Good. Then who does what?`;
  if (R.fear > 0.25) return `The enemy stands on my own land, and you talk of ${P}?`;
  return own?.hold ? `First help me hold ${at(g, own.at)}. Then we talk of ${P}.` : own ? `${cap(at(g, own.at))} is within my reach. Why gamble on ${P}?` : `${cap(P)} will cost us dear. What do I gain by it?`;
}
/** A plan in two or three words: a place and a month, or a place to be held. */
const planTitle = (g: Game, p: MeetPlan): string => (p.hold ? `Hold ${at(g, p.at)}` : `${cap(at(g, p.at))}, ${M.monthName(p.month)}`);
const whose = (g: Game, p: MeetPlan): string => (p.by === g.human ? 'YOUR PLAN' : `${nm(g, p.by).toUpperCase()}'S PLAN`);

function debate(g: Game, v: TableView): void {
  const m = T.meetingNow(g)!, plan = m.plans[m.on], me = g.human!;
  if (!m.who.includes(D.who) || plan.by === D.who) D.who = m.who.find((n) => T.stanceOn(g, n, plan) < 0) ?? m.who.find((n) => n !== plan.by) ?? m.who[0];
  v.title = 'Where do we fight next?';
  v.cards = m.who.map((nat): TableCard => {
    const [k, b] = M.wordOf(g, nat), w = T.wantsOf(g, nat), s = T.stanceOn(g, nat, plan);
    return { nat, name: bare(g, nat), quote: quoteOf(g, nat, plan), wants: `${cap(w.wants)}.`, fears: `${w.fears}.`, kept: k, broken: b, record: record(k, b), stance: s >= 0 ? 'for' : 'against', turn: s >= 0 ? '' : `${(T.turnsRound(g, nat, plan) ?? '').replace(/\.$/, '')}.`, act: `table:who:${nat}`, on: nat === D.who };
  });
  v.plans = m.plans.map((p, k): TablePlan => {
    const side = [me, ...m.who].map((n) => ({ n, ok: n === me ? p.by === me : T.stanceOn(g, n, p) >= 0 }));
    return { from: p.hold ? pressFrom(g, p.at) : M.shoreNow(g, p.by, p.at)?.quay ?? startOf(g, p.by, p.at), hold: !!p.hold, region: p.at, nat: p.by, head: whose(g, p), title: planTitle(g, p), for: side.filter((x) => x.ok).map((x) => x.n), against: side.filter((x) => !x.ok && x.n !== me).map((x) => x.n), act: `table:plan:${k}`, on: k === m.on, mine: p.by === me, asked: false, ...foesAt(g, p.at, p.hold ? p.enemy : '') };
  });
  const nat = D.who, left = T.pressLeft(g, nat), s = T.stanceOn(g, nat, plan);
  v.caseHead = `MAKE YOUR CASE TO ${nm(g, nat).toUpperCase()}`;
  v.caseNote = plan.by === nat ? 'It is its own plan. It needs no telling.' : left <= 0 ? 'It has heard enough. It will not listen any more.' : s >= 0 ? 'It is for it already. The more it likes the plan, the less it asks for its part.' : `Pick a reason. You can press ${left === 1 ? 'once more' : 'twice'} before it digs in.`;
  if (plan.by !== nat && left > 0) v.cases = T.argumentsFor(g, nat, plan).map((a): TableCase => ({ id: a.id, text: a.text, why: a.why, force: a.force === 2 ? 3 : a.force, moves: a.force === 2 ? `moves ${nm(g, nat)} a lot` : a.force === 1 ? `moves ${nm(g, nat)} a little` : `${nm(g, nat)} shrugs`, act: `table:say:${nat}:${a.id}` }));
  const mine = m.plans.findIndex((p) => p.by === me), his = m.plans.findIndex((p) => p.by === nat);
  v.main = plan.by === me || mine < 0 ? btn(plan.by === me ? 'GO WITH MY PLAN' : `TAKE ${whose(g, plan)}`, `table:settle:${m.on}`, `${plan.hold ? `We hold ${at(g, plan.at)}` : `${cap(at(g, plan.at))} it is`}. Next: who does what.`)
    : btn(`TAKE ${whose(g, plan)}`, `table:settle:${m.on}`, `${plan.hold ? `We hold ${at(g, plan.at)}` : `${cap(at(g, plan.at))} it is`}. Next: who does what.`);
  if (plan.by === me && his >= 0) v.side.push(btn(`TAKE ${whose(g, m.plans[his])}`, `table:settle:${his}`, `${m.plans[his].hold ? `We hold ${at(g, m.plans[his].at)}` : `${cap(at(g, m.plans[his].at))} it is`}. ${nm(g, nat, true)} is for it from the start.`));
  if (plan.by !== me && mine >= 0) v.side.push(btn('BACK TO MY PLAN', `table:plan:${mine}`, 'Puts your own plan on the table again.'));
  v.side.push(btn('EACH GOES ITS OWN WAY', 'table:end', 'The meeting ends with nothing agreed. Nobody holds it against you.'));
  v.foot = s < 0 && left <= 0 && plan.by !== nat ? `${nm(g, nat, true)} can still take part, but it will ask a higher price.` : "Click a place on the map to change your plan: the enemy's to take it, your own side's to hold it.";
}

const JOBS: { job: T.Job; label: string }[] = [{ job: 'main', label: 'Main attack' }, { job: 'help', label: 'Help it' }, { job: 'pin', label: 'Pin them down' }, { job: 'hold', label: 'Hold its line' }, { job: 'none', label: 'Stay out' }];
/** The same parts where a place is to be held. */
const HOLDS: { job: T.Job; label: string }[] = [{ job: 'main', label: 'Stand there' }, { job: 'help', label: 'Send help' }, { job: 'pin', label: 'Attack elsewhere' }, { job: 'hold', label: 'Hold its line' }, { job: 'none', label: 'Stay out' }];
const blocks = (v: number): number => Math.max(0, Math.min(9, Math.round(v)));
const tilt = (gains: number, costs: number): number => Math.max(-1, Math.min(1, (gains - costs) / 3));

/** The player's own scale: his own staff's reading of his part, with what he pays on the one side and what the others do on the other. */
function mineOn(g: Game): { gains: number; costs: number; stop: string | null } {
  const m = T.meetingNow(g)!, me = g.human!, part = T.partOfMine(g);
  const paid = m.who.flatMap((n) => (m.jobs[n] !== 'none' ? m.offers[n] ?? [] : []));
  const got = m.who.map((n) => (T.standsAt(g, n)?.yes ? T.askOf(g, n, m.jobs[n]) : null)).filter((x): x is PledgeTerm => !!x);
  // (Its own ground kept is worth to him what it is worth.)
  const plan = m.plans[m.on], kept = plan.hold && g.regions[plan.at].ctrl === me && got.length ? M.worthTo(g, me, g.regions[plan.at]) * 0.6 : 0;
  let gains = kept + got.reduce((s, x) => s + Math.max(0, M.offerWorth(g, me, x)), 0), costs = 0, stop: string | null = null;
  for (const x of paid) costs += x.kind === 'goods' ? M.goodsWorth(g, me, x.good!, x.amt!, x.months ?? 3) : x.kind === 'ground' ? M.worthTo(g, me, g.regions[x.at!]) * 0.6 : 0.8;
  if (part) {
    const r = part.at !== undefined ? g.regions[part.at] : null, b = r ? M.blowAt(g, me, r.id) : null;
    if (r && part.kind === 'lend') { gains += M.worthTo(g, me, r) * 0.5; costs += (part.n ?? 1) * 0.4; }
    else if (r) { const c = b ? M.chanceOf(g, me, b) : 0.5; gains += M.worthTo(g, me, r) * c; if (b && b.odds < 1) stop = `Your staff gives ${at(g, r.id)} only ${b.odds.toFixed(1)} to 1.`; }
    costs += 1.2;
  }
  return { gains, costs, stop };
}

function parts(g: Game, v: TableView): void {
  const m = T.meetingNow(g)!, plan = m.plans[m.on], me = g.human!, P = at(g, plan.at);
  if (!m.who.includes(D.who) || (m.jobs[D.who] ?? 'none') === 'none') D.who = m.who.find((n) => m.jobs[n] !== 'none' && !T.standsAt(g, n)?.yes) ?? m.who.find((n) => m.jobs[n] !== 'none') ?? m.who[0];
  v.kicker = `WAR MEETING  \u00B7  OPERATION ${T.coverName(g, plan)}`;
  v.title = plan.hold ? `Hold ${P}: who does what?` : `${cap(P)}: who does what?`;
  const own = mineOn(g), part = T.partOfMine(g), meJob = m.jobs[me] ?? 'none', can = M.placesOfMine(g), ours = g.regions[plan.at].ctrl === me;
  const others = m.who.filter((n) => m.jobs[n] !== 'none');
  v.columns.push({
    nat: me, name: 'You', me: true, on: false, act: '',
    jobs: (plan.hold ? HOLDS.filter((x) => x.job !== 'hold' && x.job !== (ours ? 'help' : 'main')) : JOBS.filter((x) => x.job !== 'hold')).map(({ job, label }) => {
      const front = can.some((id) => fieldCtrl(g, g.regions[id]) === plan.enemy);
      const no = job === 'pin' ? (front ? '' : `You have no front with ${nm(g, plan.enemy)}.`) : job === 'none' ? '' : plan.hold ? (job === 'help' && M.canBring(g, plan.at) <= 0 ? `No army of yours can come to ${P} in time.` : '') : !can.includes(plan.at) ? `No army of yours can attack ${P} from where it stands.` : '';
      const tip = plan.hold ? (job === 'main' ? `Your army stands at ${P} itself.` : job === 'help' ? `You bring troops to ${P}. It becomes a promise.` : job === 'pin' ? `You attack ${nm(g, plan.enemy)} on another front, so that it must look both ways.` : 'You leave it to them.')
        : job === 'main' ? `You attack ${P} yourself.` : job === 'help' ? `You attack ${P} beside your ally.` : job === 'pin' ? `You attack ${nm(g, plan.enemy)} anywhere on your own front that month.` : 'You leave the fighting to them.';
      return btn(label, `table:job:${me}:${job}`, no || tip, !no || meJob === job, meJob === job);
    }),
    givesHead: 'YOU GIVE', gives: [...(part ? [M.termWords(g, part, false)] : []), ...others.flatMap((n) => (m.offers[n] ?? []).map((x) => x.kind === 'favor' ? `A favor, owed to ${nm(g, n)}` : `${chipWords(g, x).replace(/^It keeps/, `${nm(g, n, true)} keeps`)}${x.kind === 'goods' ? ` to ${nm(g, n)}` : ''}`))],
    getsHead: 'YOU GET', gets: [...(plan.hold ? (ours ? [`${cap(P)} stays yours`] : [`${cap(P)} stays in friendly hands`]) : meJob === 'main' && !m.who.some((n) => (m.offers[n] ?? []).some((x) => x.kind === 'ground')) ? [`${cap(P)}, in your hands`] : []), ...others.filter((n) => T.standsAt(g, n)?.yes).map((n) => `${nm(g, n, true)}: ${M.termWords(g, T.askOf(g, n, m.jobs[n])!).replace(/^./, (c) => c.toLowerCase())}`)],
    says: own.stop ?? '', costs: blocks(own.costs), gains: blocks(own.gains), tilt: tilt(own.gains, own.costs),
    badge: own.stop ? 'A RISK' : own.gains >= own.costs ? 'WORTH IT' : 'COSTS YOU MORE', tone: own.stop ? 'fair' : own.gains >= own.costs ? 'good' : 'bad',
  });
  for (const nat of m.who) {
    const rows = T.jobsFor(g, nat), job = m.jobs[nat] ?? 'none', a = T.standsAt(g, nat);
    const gets = a?.weighed.gets.reduce((s, x) => s + x.v, 0) ?? 0, gives = a?.weighed.gives.reduce((s, x) => s + x.v, 0) ?? 0;
    v.columns.push({
      nat, name: bare(g, nat), me: false, on: nat === D.who && job !== 'none', act: `table:who:${nat}`,
      jobs: rows.map((r) => btn((plan.hold ? HOLDS : JOBS).find((x) => x.job === r.job)!.label, `table:job:${nat}:${r.job}`, r.stop ?? r.words, !r.stop || r.job === job, r.job === job)),
      givesHead: 'IT GIVES', gives: a ? [M.termWords(g, T.askOf(g, nat, job)!), ...a.weighed.gives.filter((x) => x.v >= 0.15 && !/ a month$/.test(x.t)).map((x) => x.t)] : ['Nothing. It fights its own war.'],
      getsHead: 'IT GETS', gets: a ? [...a.weighed.gets.filter((x) => x.v >= 0.15).map((x) => x.t), ...(a.price ? ['\u2026and it wants more'] : [])] : [],
      says: a ? a.words : '', costs: blocks(gives), gains: blocks(gets), tilt: a ? tilt(gets, gives) : 0,
      badge: !a ? 'STAYS OUT' : a.yes ? 'WILL SHAKE ON IT' : a.price ? 'NOT YET: WANTS MORE' : 'WILL NOT DO IT', tone: !a ? 'dim' : a.yes ? 'good' : a.price ? 'fair' : 'bad',
    });
  }
  v.when = plan.hold ? [] : T.monthsNow(g).map((t) => btn(M.monthName(t), `table:when:${t}`, 'Everybody strikes in this month.', true, t === plan.month));
  const nat = D.who, a = T.standsAt(g, nat), ask = T.askOf(g, nat, m.jobs[nat] ?? 'none');
  if (ask) {
    v.sweetHead = `SWEETEN ${nm(g, nat).toUpperCase()}'S DEAL`;
    v.sweetNote = '\u25B2 shows how much it cares';
    v.sweet = sweetChips(g, nat, [ask], T.offersTo(g, nat), `table:add:${nat}:`);
    const goods = (m.offers[nat] ?? []).filter((x) => x.kind === 'goods');
    if (goods.length) {
      const later = goods.every((x) => x.then);
      v.pay = [btn('Up front', `table:pay:${nat}:0`, 'You send it from this month on.', true, !later), btn('Once it has done its part', `table:pay:${nat}:1`, 'You send nothing until it has kept its word.', true, later)];
      v.payNote = later ? `Safer for you, but ${nm(g, nat)} likes it less.` : `${nm(g, nat, true)} has it before it moves.`;
    }
    if (a?.price) v.side.push(btn('GIVE IT WHAT IT ASKS', `table:price:${nat}`, `${cap(listed(priceChips(g, a.price).map((x) => x.replace(/^./, (c) => c.toLowerCase()))))}.`));
    if (!a?.yes && !(plan.hold && g.regions[plan.at].ctrl === nat)) v.side.push(btn(`GO WITHOUT ${nm(g, nat).toUpperCase()}`, `table:job:${nat}:none`, 'It stays out of it, and fights its own war.'));
  }
  const R = T.ready(g), open = others.filter((n) => !R.includes(n)), wait = T.whyNoHands(g);
  v.main = btn('READ THE PLAN OUT', 'table:hand', wait ?? (open.length ? `${listed(open.map((n) => nm(g, n, true)))} would not shake hands on it as it stands.` : 'Everybody at the table is ready to shake hands.'), !wait);
}

function handshake(g: Game, v: TableView): void {
  const m = T.meetingNow(g)!, plan = m.plans[m.on], me = g.human!, R = T.ready(g), part = T.partOfMine(g), all = m.who.filter((n) => m.jobs[n] !== 'none').every((n) => R.includes(n));
  v.title = all ? `${R.length > 1 ? 'Everyone' : nm(g, R[0], true)} said yes. Do you believe ${R.length > 1 ? 'them' : 'it'}?` : `${listed(R.map((n) => nm(g, n, true)))} said yes. Do you believe ${R.length > 1 ? 'them' : 'it'}?`;
  v.kicker = `WAR MEETING  \u00B7  OPERATION ${T.coverName(g, plan)}`;
  v.sheetHead = `THE PLAN FOR ${year(plan.month).toUpperCase()}`;
  const said = (x: PledgeTerm, its: boolean): string => { const t = M.termWords(g, x, true).replace(/^./, (c) => c.toLowerCase()); return its && x.by === plan.month ? t.replace(` in ${M.monthName(plan.month)}`, ' the same month') : t; };
  v.sheet.push({ nat: me, name: bare(g, me), text: `${part ? `${said(part, false)}.` : plan.hold ? (g.regions[plan.at].ctrl === me && m.jobs[me] === 'main' ? `stands at ${at(g, plan.at)} itself.` : 'takes no part in it.') : 'takes no part in the attack.'}${R.flatMap((n) => (m.offers[n] ?? []).map((x) => (x.kind === 'strike' ? ` ${cap(at(g, x.at!))} is next.` : x.kind === 'ground' ? ` ${nm(g, n, true)} keeps ${at(g, x.at!)}.` : x.kind === 'favor' ? ` It owes ${nm(g, n)} a favor.` : ` It sends ${nm(g, n)} ${M.goodsWords(x.good!, x.amt!)} a month${x.then ? ', once that is done' : ''}.`))).filter((t, k, A) => A.indexOf(t) === k).join('')}` });
  for (const n of R) v.sheet.push({ nat: n, name: bare(g, n), text: `${said(T.askOf(g, n, m.jobs[n])!, true)}.` });
  v.flags = [{ nat: me, word: 'your hand?' }, ...R.map((n) => ({ nat: n, word: 'agreed' }))];
  v.trust = R.map((n): TableTrust => {
    const a = T.standsAt(g, n)!;
    return { nat: n, name: bare(g, n), badge: FOES[a.trust.word], tone: TONE[a.trust.word], why: a.trust.why, chips: a.trust.word === 'likely' ? [] : [btn('Go back and offer more', `table:back:${n}`, 'The more it gains by the deal, the likelier it keeps it.')] };
  });
  v.foot = 'Your own word counts too. Break it, and next time they ask for more.';
  v.main = btn('SHAKE HANDS', 'table:shake', 'Every promise on the sheet goes into the book.');
  v.side = [btn('CALL IT OFF', 'table:end', 'The meeting ends with nothing agreed.')];
}

// ---- The message ------------------------------------------------------------------------------------------------------------------

function termOf(g: Game): PledgeTerm | null {
  const kind = D.ask;
  if (!kind) return null;
  if (kind === 'goods') return { kind, good: D.good, amt: D.amt, months: M.MEETING.goods.months };
  if (kind === 'war') return D.foe ? { kind, enemy: D.foe, by: D.by } : null;
  if (kind === 'busy') return D.foe ? { kind, enemy: D.foe, by: D.by } : null;
  if (kind === 'land') return D.at >= 0 ? M.shoreAsk(g, D.at) : D.foe ? M.landAsk(g, D.foe) : null;
  if (D.at < 0) return null;
  return kind === 'strike' ? { kind, at: D.at, enemy: fieldCtrl(g, g.regions[D.at]), by: D.by } : { kind, at: D.at, n: D.n, by: g.turn + 1 };
}
/** Fills in what the player has not said yet with what suits the ally best. */
function settleDraft(g: Game): void {
  const who = writeTo(g);
  if (!who.includes(D.nat)) { D.nat = who[0] ?? ''; D.at = -1; D.offers = []; }
  if (!D.nat) return;
  if (!D.ask) D.ask = asksOf(g).find((a) => canAsk(g, a.id) === null)?.id ?? 'goods';
  { const when = D.ask === 'war' ? J.warMonths(g, D.nat) : M.monthsFor(g, D.nat); if (!when.includes(D.by)) D.by = when[0]; }
  if (D.ask === 'war') { const F = J.newWars(g, D.nat).map((w) => w.chief); if (!F.includes(D.foe)) D.foe = F[0] ?? ''; }
  // (A shore of the Pacific by its name, or an enemy whose coast its staff picks a beach on. The shore he named stays named though the ally has no force for it: it says so.
  // Until he has named either: what it could promise today, an enemy's coast before a shore.)
  if (D.ask === 'land' && D.at < 0 && !M.landFoes(g, D.nat).includes(D.foe)) {
    const c = T.couldDo(g, D.nat), P = M.shoresFor(g, D.nat, 4);
    if (c.land.length) D.foe = c.land[0]; else D.at = P.find((id) => !M.openPledges(g, D.nat).some((x) => x.named && x.at === id)) ?? P[0] ?? -1;
  }
  if (D.ask === 'busy' || D.ask === 'land') { const F = D.ask === 'land' ? M.landFoes(g, D.nat) : M.busyFoes(g, D.nat); if (!F.includes(D.foe)) D.foe = F[0] ?? ''; }
  if (D.ask === 'goods') {
    // (What it has, and about half of what it can spare: a first answer is no refusal for want of it.)
    if (!spares(g, D.nat, D.good)) D.good = GOODS.find((x) => spares(g, D.nat, x.good))?.good ?? D.good;
    const A = M.amounts(g, D.nat, D.good);
    if (A.length && !A.includes(D.amt)) D.amt = A[Math.floor((A.length - 1) / 2)];
  }
  if ((D.ask === 'strike' || D.ask === 'hold' || D.ask === 'lend') && D.at < 0) { const had = M.openPledges(g, D.nat).filter((x) => x.kind === D.ask).map((x) => x.at), P = M.placesFor(g, D.nat, D.ask, 4); D.at = P.find((id) => !had.includes(id)) ?? P[0] ?? -1; }
  if ((D.ask === 'hold' || D.ask === 'lend') && D.at >= 0) { const most = M.mostAt(g, D.nat, D.at, D.ask); if (most > 0) D.n = Math.max(1, Math.min(D.n, most)); }
}
function canAsk(g: Game, ask: Ask): string | null {
  if (ask === 'war') return J.newWars(g, D.nat).length ? null : `No war of yours is left that ${nm(g, D.nat)} could join.`;
  if (!M.alliesOf(g).includes(D.nat)) return `${nm(g, D.nat, true)} is at war with none of your enemies. Ask it into the war first.`;
  if (ask === 'busy') return M.busyFoes(g, D.nat).length ? null : `No army of ${nm(g, D.nat)} stands against an enemy of yours on a front of its own.`;
  if (ask === 'land') return M.landFoes(g, D.nat).length || M.shoresFor(g, D.nat, 1).length ? null : `${nm(g, D.nat, true)} has no landing force that could sail against an enemy of yours.`;
  if (ask === 'goods') return GOODS.some((x) => spares(g, D.nat, x.good)) ? null : GOODS.some((x) => M.amounts(g, D.nat, x.good).length) ? `${nm(g, D.nat, true)} has only oil or supplies to spare, and your country keeps no stocks of them.` : `${nm(g, D.nat, true)} has nothing to spare.`;
  return M.placesFor(g, D.nat, ask, 1).length ? null : ask === 'strike' ? `No enemy place lies within reach of an army of ${nm(g, D.nat)}.` : `No army of ${nm(g, D.nat)} stands near a front of yours.`;
}

/** What stands behind a shore's button: whether the ally could sail for it now. */
function shoreTip(g: Game, nat: string, id: number): string { const s = M.shoreNow(g, nat, id); return s && M.shutOff(s) ? `Not yet: ${M.keepsFrom(g, s).replace(/^Their/, 'their')}` : 'It lands here.'; }
function message(g: Game, v: TableView): void {
  settleDraft(g);
  const nat = D.nat;
  v.kicker = `SEND WORD  \u00B7  ${year(g.turn).toUpperCase()}`;
  v.leave = btn('CLOSE', 'table:leave', 'Puts the message away.');
  v.letters = letters(g).slice(0, 1).map((l) => ({ ...l, buttons: [btn('ANSWER', 'table:book', 'Opens the letter.')] }));
  { const n = (g.council?.pledges ?? []).filter((x) => M.promiseStands(g, x)).length; if (n) v.side.push(btn(`PROMISES (${n})`, 'table:book', 'What was promised, and how it stands.')); }
  if (!nat) { v.title = 'Nobody to write to'; v.whereNote = 'You have no ally in the field that fights an enemy of yours.'; return; }
  v.title = `A message to ${nm(g, nat)}`;
  v.allies = writeTo(g, 8).map((n) => btn(n, `table:word:${n}`, bare(g, n), true, n === nat));
  v.asks = asksOf(g).map((a) => { const no = canAsk(g, a.id); return btn(a.label, `table:ask:${a.id}`, no ?? a.tip, !no, a.id === D.ask); });
  if (D.ask === 'war') { v.whereHead = 'AGAINST'; v.where = J.newWars(g, nat).slice(0, 3).map((w) => btn(listed(w.foes.slice(0, 2).map((e) => cap(bare(g, e)))), `table:foe:${w.chief}`, `It declares war on ${J.names(g, w.foes)}.`, true, w.chief === D.foe)); }
  else if (D.ask === 'busy') { v.whereHead = 'WHOM'; v.where = M.busyFoes(g, nat).slice(0, 4).map((e) => btn(cap(bare(g, e)), `table:foe:${e}`, `It attacks ${nm(g, e)} where its own staff thinks best.`, true, e === D.foe)); }
  else if (D.ask === 'land' && M.shoresFor(g, nat, 1).length) {
    // (The Pacific: shores by their names, and beside them the enemies on whose coasts its staff finds a beach itself.)
    const foes = M.landFoes(g, nat).slice(0, 2), isles = [...new Set([...(D.at >= 0 ? [D.at] : []), ...M.shoresFor(g, nat, 4)])].slice(0, 4 - foes.length);
    v.whereHead = 'WHERE';
    v.where = [...foes.map((e) => btn(`${cap(bare(g, e))}'s coast`, `table:foe:${e}`, `It lands on ground ${nm(g, e)} holds, where its own staff finds a beach.`, true, D.at < 0 && e === D.foe)), ...isles.map((id) => btn(cap(at(g, id)), `table:at:${id}`, shoreTip(g, nat, id), true, id === D.at))];
    v.whereNote = `by ${M.monthName(g.turn + M.MEETING.land.months)}, or click the map`;
  } else if (D.ask === 'land') { v.whereHead = 'WHOM'; v.where = M.landFoes(g, nat).slice(0, 4).map((e) => btn(cap(bare(g, e)), `table:foe:${e}`, `It lands on ground ${nm(g, e)} holds, where its own staff finds a beach.`, true, e === D.foe)); v.whereNote = `by ${M.monthName(g.turn + M.MEETING.land.months)}, where its staff finds a beach`; }
  else if (D.ask === 'goods') {
    v.whereHead = 'WHAT';
    // (Oil and supplies are of use only to a country that keeps stocks of them: a small country's button says so.)
    v.where = GOODS.map((x) => { const some = M.amounts(g, nat, x.good).length > 0, use = M.usesGood(g, g.human!, x.good); return btn(x.label, `table:good:${x.good}`, !use ? `Your country keeps no stocks of ${x.label.toLowerCase()}: it would be of no use to you.` : some ? '' : `${nm(g, nat, true)} has none to spare.`, some && use, x.good === D.good); });
    v.much = M.amounts(g, nat, D.good).map((n) => btn(M.goodsWords(D.good, n), `table:amt:${n}`, `A month, for ${M.MEETING.goods.months} months.`, true, n === D.amt));
  } else {
    v.whereHead = 'WHERE';
    const near = M.placesFor(g, nat, D.ask as Ask, 4);
    v.where = [...new Set([...(D.at >= 0 ? [D.at] : []), ...near])].slice(0, 4).map((id) => btn(cap(at(g, id)), `table:at:${id}`, 'Asks for this place.', true, id === D.at));
    v.whereNote = 'or click the map';
    if (D.ask !== 'strike' && D.at >= 0) { const most = M.mostAt(g, nat, D.at, D.ask as 'hold' | 'lend'); v.much = [1, 2, 3, 4].filter((n) => n <= Math.max(1, most)).map((n) => btn(`${n} corps`, `table:n:${n}`, '', n <= most, n === D.n)); }
  }
  if (D.ask === 'strike' || D.ask === 'busy' || D.ask === 'war') v.when = (D.ask === 'war' ? J.warMonths(g, nat) : M.monthsFor(g, nat)).map((t) => btn(M.monthName(t), `table:by:${t}`, '', true, t === D.by));
  const x = termOf(g), N = g.nations[nat], from = N.capital !== undefined && N.capital >= 0 ? g.regions[N.capital].name : bare(g, nat);
  if (!x) return;
  if (x.kind === 'land' && x.at !== undefined) v.plans = [{ from: M.shoreNow(g, nat, x.at)?.quay ?? -1, hold: false, region: x.at, nat, head: `YOU ASK ${nm(g, nat).toUpperCase()} FOR`, title: `${cap(at(g, x.at))}, by ${M.monthName(x.by!)}`, for: [], against: [], act: '', on: true, mine: false, asked: true, ...foesAt(g, x.at) }];
  else if (x.at !== undefined) v.plans = [{ from: x.kind === 'strike' ? startOf(g, nat, x.at) : pressFrom(g, x.at), hold: x.kind !== 'strike', region: x.at, nat, head: `YOU ASK ${nm(g, nat).toUpperCase()} FOR`, title: `${cap(at(g, x.at))}${x.kind === 'strike' ? `, ${M.monthName(D.by)}` : `, ${D.n} corps`}`, for: [], against: [], act: '', on: true, mine: false, asked: true, ...(x.kind === 'strike' ? foesAt(g, x.at) : { foe: '', foes: '' }) }];
  // (A landing names no beach: its staff's eye is on one, and it says which.)
  const eye = x.kind === 'land' && x.at === undefined ? M.aimOf(g, nat, x.enemy!) : null, force = eye ? M.landingOf(g, nat, x.enemy!) : null;
  if (eye && force) v.plans = [{ from: force.quay, hold: false, region: eye.id, nat, head: `${nm(g, nat).toUpperCase()}'S STAFF LOOKS AT`, title: cap(at(g, eye.id)), for: [], against: [], act: '', on: true, mine: false, asked: true, ...foesAt(g, eye.id) }];
  const goal = x.kind === 'war' ? J.eyeOn(g, nat, x.enemy!) : -1;
  if (goal >= 0) v.plans = [{ from: marchFrom(g, nat, goal), hold: false, region: goal, nat, head: `${nm(g, nat).toUpperCase()}'S STAFF LOOKS AT`, title: cap(at(g, goal)), for: [], against: [], act: '', on: true, mine: false, asked: true, ...foesAt(g, goal) }];
  const a = M.answer(g, nat, [x], D.offers);
  v.wire = { from: `TELEGRAM FROM ${from.toUpperCase()}`, when: 'THE SAME DAY', text: `${a.words}${a.by !== undefined ? ` ${M.monthName(a.by)} would suit me better.` : ''}` };
  if (a.yes || a.price) { v.badge = FOES[a.trust.word]; v.tone = TONE[a.trust.word]; v.badgeWhy = a.trust.why; } else { const [k, b] = M.wordOf(g, nat); v.badgeWhy = k || b ? `${nm(g, nat, true)} ${M.recordWords(k, b)}.` : ''; }
  if (a.yes) v.main = btn('SHAKE HANDS ON IT', 'table:agree', 'The promise goes into the book. It weighs it again each month, and may go back on it.');
  else if (a.price) v.main = btn(`AGREE: ${listed(priceChips(g, a.price)).toUpperCase()}`, 'table:agree', 'You shake hands on its price.');
  if (!a.yes && a.by !== undefined) v.side.push(btn(`ASK FOR ${M.monthName(a.by).toUpperCase()}`, `table:by:${a.by}`, 'The month it named.'));
  // (A war is worth haggling over where it names no price itself: what he adds can still move it.)
  if (a.price || D.offers.length || D.more || (x.kind === 'war' && !a.yes && !a.weighed.stop)) v.side.push(btn(D.more ? 'ONLY WHAT IT ASKS' : 'OFFER SOMETHING ELSE', 'table:more', 'Shows what you could lay on the scale.'));
  if (D.more) { v.sweetHead = 'WHAT DO YOU OFFER?'; v.sweetNote = '\u25B2 shows how much it cares'; v.sweet = sweetChips(g, nat, [x], D.offers, 'table:lay:'); }
}

function letters(g: Game): TableLetter[] {
  // (Only those that still want an answer, meeting.ts lettersNow: a writer that fell since the month closed has none coming.)
  return M.lettersNow(g).map((l) => {
    // (What his own staff makes of the attack or landing it asks for, on the button that gives his word: meeting.ts staffOn.)
    const staff = M.staffOn(g, l), yes = (words: string): string => (staff ? `${words} ${staff}` : words);
    // (A letter the war has overtaken, meeting.ts askGone: it says so itself, and can only be put away.)
    if (M.askGone(g, l)) return { id: l.id, nat: l.nat, name: bare(g, l.nat), text: M.letterWords(g, l), buttons: [btn('PUT IT AWAY', `table:letter:${l.id}:0`, 'It takes the letter back. Nothing is held against you.')] };
    return {
      id: l.id, nat: l.nat, name: bare(g, l.nat), text: M.letterWords(g, l),
      // (An ally that calls on a player who has gone quiet: a yes is a promise like any other; a no is remembered, and so is no answer at all. allycalls.ts.)
      // (A favor called in: the yes is a promise too, and his word is kept when he has done it. The button read "You pay back the favor.")
      // (Beside one country and in no alliance, a Japan with Manchukuo: every country hears of it, as the page WHERE YOU STAND says.)
      buttons: l.call ? [btn('COUNT ON ME', `table:letter:${l.id}:1`, yes(`You give your word. Keep it, and ${g.human && bloc(g.nations[g.human]) ? 'the whole alliance' : 'every country'} hears of it.`)), btn('NOT NOW', `table:letter:${l.id}:0`, l.call >= NAME.calls.danger * 100 ? 'It is in danger, and will remember that you said no. Saying nothing at all is worse.' : 'It will manage. Saying nothing at all is worse.')]
        : [btn('AGREE', `table:letter:${l.id}:1`, yes(l.due ? 'You give your word for it. The favor is paid when you have done it.' : 'You shake hands on it.')), btn('TURN DOWN', `table:letter:${l.id}:0`, l.due ? 'You owe it this. Turning it down breaks your word.' : 'It bears no grudge.')],
    };
  });
}
/** Before the meeting: who comes, what it costs, and when they would come again. */
/** What an ally could do now, for the player to read before he calls it. */
function couldWords(g: Game, nat: string): string {
  const c = T.couldDo(g, nat), rest = [...(c.land.length ? [`land by sea against ${nm(g, c.land[0])}`] : []), ...(c.shores.length ? [`land at ${at(g, c.shores[0])}`] : []), ...(c.lend ? ['send you troops'] : []), ...(c.hold ? ['hold its own line'] : []), ...(c.goods ? ['send money or stores'] : [])];
  if (c.full) return 'It has promised you two things already, and will keep those first.';
  if (c.strike.length) return `It could attack ${listed(c.strike.slice(0, 2).map((id) => at(g, id))).replace(' and ', ' or ')}${rest.length ? `, ${listed(rest).replace(' and ', ' or ')}` : ''}.`;
  return rest.length ? `${c.land.length || c.shores.length ? 'It has no front to attack on.' : 'It is in no state to attack yet.'} It could ${listed(rest).replace(' and ', ' or ')}.` : 'It can do little for you just now.';
}
/** Those he has asked to the table, or the ones that could do the most. */
function seated(g: Game): string[] {
  const all = M.alliesOf(g), kept = D.seats.filter((n) => all.includes(n));
  return kept.length ? kept : T.guests(g);
}
function call(g: Game, v: TableView): void {
  const all = M.alliesOf(g), who = all.length ? seated(g) : [], pc = M.MEETING.meeting.pc;
  // (An empty map is no meeting: he reads it here, before he calls anybody.)
  const no = T.whyNoMeeting(g) ?? (T.plansWith(g, who).length ? null : `${T.NO_PLAN} Ask again next month, or send word to one ally.`);
  v.title = 'Call your allies to the table?';
  v.leave = btn('NOT NOW', 'table:leave', 'Nobody is called, and nothing is spent.');
  v.cards = who.map((nat): TableCard => { const [k, b] = M.wordOf(g, nat); return { nat, name: bare(g, nat), quote: '', wants: couldWords(g, nat), fears: '', kept: k, broken: b, record: record(k, b), stance: 'for', turn: '', act: '', on: true }; });
  if (all.length > who.length) {
    v.whereHead = `WHO COMES? ${M.MEETING.meeting.seats === 2 ? 'TWO' : M.MEETING.meeting.seats} AT THE MOST`;
    v.allies = all.slice(0, 8).map((n) => btn(n, `table:seat:${n}`, who.includes(n) ? `${bare(g, n)} comes.` : `Asks ${nm(g, n)} instead.`, true, who.includes(n)));
  }
  v.sheet = [
    { nat: '', name: 'Where', text: 'You put a place on the map, and so does each ally. You argue about it with facts from your own war.' },
    { nat: '', name: 'Who', text: 'Then you share out the work. An ally shakes hands only if there is something in it for its own side.' },
    { nat: '', name: 'After', text: `A yes is not a guarantee. It weighs its promise again each month, and you hear who kept it.` },
  ];
  const idle = who.length > 0 && who.every((n) => { const c = T.couldDo(g, n); return !c.strike.length && !c.land.length && !c.shores.length && !c.lend && !c.hold && !c.goods; });
  v.foot = no ?? `${idle ? `${who.length > 1 ? 'Neither of them can do much' : `${nm(g, who[0], true)} can do little`} for you just now. You may want to wait. ` : ''}It takes ${pc} political capital, and you have ${Math.floor(g.nations[g.human!].pc)}. Your allies come again in ${M.monthName(g.turn + M.MEETING.meeting.every)} at the earliest.`;
  v.main = btn('CALL THE MEETING', 'table:call', no ?? `Takes ${pc} political capital.`, !no);
}

/** Letters that wait for an answer, and the book of promises. */
function book(g: Game, v: TableView): void {
  v.kicker = `YOU AND YOUR ALLIES  \u00B7  ${year(g.turn).toUpperCase()}`;
  v.title = 'Letters and promises';
  v.leave = btn('CLOSE', 'table:leave', 'Puts the book away.');
  v.letters = letters(g);
  v.promises = promises(g);
  if (!v.letters.length && !v.promises.length) v.foot = 'No letters, and no promises yet. Write to an ally, or call them to a meeting.';
  else if (v.promises.some((x) => !x.mine)) v.foot = 'An ally weighs its promise again each month, and may go back on it.';
  if (writeTo(g).length) v.side.push(btn('SEND WORD TO AN ALLY', 'table:word', 'Ask one ally for one thing.'));
}
/** Beside a favor he owes: when the ally may call it in (once it has done its own part of the bargain), and until when. */
const favorNote = (g: Game, v: Pledge): string =>
  (v.kind !== 'favor' || v.end || v.by !== g.human ? '' : ` It may call it in ${M.favorRipe(g, v) ? '' : 'once it has done its own part, '}until ${year(v.last)}.`);
/** Beside a promise that fell away since the month closed: why. (The month's close says it in the news, and this row has no news yet.) */
const goneWhy = (g: Game, who: string): string =>
  (!g.nations[who]?.alive ? `${nm(g, who, true)} has fallen.` : !M.stillAlly(g, who) ? `${nm(g, who, true)} is your ally no longer.` : M.NO_FOE);
/** The book of promises: those open first, then what came of the last few. */
export function promises(g: Game, most = 7): TablePromise[] {
  const all = g.council?.pledges ?? [], me = g.human!, open = all.filter((v) => !v.end), done = all.filter((v) => v.end === 'kept' || v.end === 'broken' || (v.end === 'off' && g.turn - (v.ended ?? 0) <= 2)).sort((a, b) => (b.ended ?? 0) - (a.ended ?? 0) || b.id - a.id);
  return [...open, ...done].slice(0, most).map((v): TablePromise => {
    const mine = v.by === me, who = mine ? v.to : v.by, its = open.some((x) => x.by === v.to && x.deal === v.deal && x.late && !x.met);
    // (A promise dies with the country it was made with, and the month is judged as it closes: one that fell since then
    // shows as fallen away at once, with nothing left to press. A pretend Japan's word to a Germany beaten that month.
    // And troops still due where the last enemy the two shared has fallen: a pretend America's two corps for Australia.)
    const gone = !v.end && !M.promiseStands(g, v);
    // (The month is judged as it closes: a place that fell since then says so at once.)
    const troops = v.kind === 'hold' || v.kind === 'lend', there = troops ? M.standing(g, v) : 0, fell = troops && !v.end && !allied(g, me, fieldCtrl(g, g.regions[v.at!]));
    // (Troops to bring are due in the month they were promised for, the month a call's letter names; LATE after it, and judged at the last.)
    // (A favor he owed, once it is settled: saying yes to what was asked for it is not yet his word kept. The promise he gave for it is, in a row of its own.)
    // (And goods sent back, paid ahead for a promise that fell away: a debt paid, and nobody's word kept.)
    const owed = v.kind === 'favor' && mine && !!v.end;
    const badge = owed && v.end === 'kept' ? 'CALLED IN' : v.refund && v.end === 'kept' ? 'SENT BACK' : v.end === 'kept' ? 'KEPT' : v.end === 'broken' ? 'BROKEN' : v.end === 'off' || gone ? 'FELL AWAY' : v.late && !v.met ? 'LATE' : fell ? 'FALLEN' : v.met && !troops && v.kind !== 'ground' ? 'DONE' : v.met ? (there < v.n! ? `${there} OF ${v.n}` : 'IN PLACE') : v.kind === 'goods' ? v.then ? 'WAITS' : `${v.sent ?? 0} OF ${v.months}` : v.kind === 'favor' ? 'OWED' : `${v.kind === 'hold' ? 'UNTIL' : 'BY'} ${M.monthName(v.kind === 'lend' ? v.first : v.last).toUpperCase()}`;
    const tone: Tone = (owed && v.end === 'kept') || (v.refund && v.end === 'kept') || gone ? 'dim' : v.end === 'kept' || (v.met && !v.end && !fell && there * 2 >= (v.n ?? 0)) ? 'good' : v.end === 'broken' ? 'bad' : (v.late || v.met) && !v.end ? 'fair' : 'dim';
    const buttons: TableButton[] = [];
    if (!v.end && !gone && !mine && !v.nudge && v.kind !== 'favor') buttons.push(btn('Remind them', `table:remind:${v.id}`, 'It thinks twice before it goes back on it, and tells you how it stands today.'));
    if (!v.end && !gone && mine && v.kind === 'goods') buttons.push(btn(`Stop the ${v.good === 'pp' ? 'money' : v.good === 'oil' ? 'oil' : 'supplies'}`, `table:stop:${v.id}`, v.refund ? 'It paid you this for a promise that fell away: keeping it breaks your word.' : its ? 'It is late with its own part: nobody can blame you.' : 'It has kept to its side so far: this breaks your word.'));
    if (!v.end && !gone && mine && v.kind === 'ground' && g.regions[v.at!].ctrl === me) buttons.push(btn('Hand it over', `table:give:${v.id}`, `${nm(g, v.to, true)} takes over ${at(g, v.at!)}.`));
    if (v.at !== undefined) buttons.push(btn('Look', `table:look:${v.at}`, 'Looks at the place on the map.'));
    return { id: v.id, nat: who, mine, head: mine ? `YOU TO ${nm(g, who).toUpperCase()}` : bare(g, who).toUpperCase(), badge, tone, text: `${owed ? `A favor you owed it.${v.end === 'kept' ? ' It asked, and you agreed.' : v.end === 'broken' ? ' It asked, and you turned it down.' : ''}` : `${M.pledgeWords(g, v)}.`}${v.kind === 'land' && !v.end && !gone ? ` ${M.landingNow(g, v)}` : ''}${gone ? '' : favorNote(g, v)}`, why: v.end === 'broken' && v.why ? v.why : gone ? goneWhy(g, who) : v.end === 'off' && v.why ? v.why : '', buttons };
  });
}

// ---- The screen, and what is pressed on it ---------------------------------------------------------------------------------------

export function tableView(g: Game, note = '', dirty = false, look = -1, up = true): TableView {
  const m = T.meetingNow(g);
  if (D.open === 'meeting' && !m) D.open = '';
  const v: TableView = {
    // (What is said at the table reads as the news does: "The Soviet Union counts on you.", not "Soviet Union counts on you.")
    open: D.open, note: theWords(note), dirty, look, kicker: `WAR MEETING  \u00B7  ${year(g.turn).toUpperCase()}`, title: '', step: m && D.open === 'meeting' ? m.step : 0, steps: [], leave: btn('LEAVE THE TABLE', 'table:leave', 'You can come back to it until the month ends: press BACK TO THE MEETING under DIPLOMACY.'),
    cards: [], plans: [], caseHead: '', caseNote: '', cases: [], columns: [], when: [], sweetHead: '', sweetNote: '', sweet: [], pay: [], payNote: '', sheetHead: '', sheet: [], flags: [], trust: [], foot: '',
    main: null, side: [], allies: [], asks: [], whereHead: '', where: [], whereNote: '', much: [], wire: null, badge: '', tone: 'dim', badgeWhy: '', letters: [], promises: [], name: null,
  };
  if (D.open === 'meeting' && m) {
    v.steps = ['WHERE WE FIGHT', 'WHO DOES WHAT', 'SHAKE HANDS'].map((t, k) => btn(`${k + 1}  ${t}`, `table:step:${k + 1}`, '', k + 1 < m.step, k + 1 === m.step));
    if (m.step === 1) debate(g, v); else if (m.step === 2) parts(g, v); else handshake(g, v);
  } else if (D.open === 'call') call(g, v);
  else if (D.open === 'word') message(g, v);
  else if (D.open === 'book') book(g, v);
  else if (D.open === 'name' && nameOn(g) && g.human) {
    v.kicker = `WHERE YOU STAND  \u00B7  ${year(g.turn).toUpperCase()}`;
    v.title = `How the world sees ${nm(g, g.human)}`;
    v.leave = btn('CLOSE', 'table:leave', 'Back to the map.');
    v.name = namePage(g, up);
  }
  return v;
}

/** One press on the table. `up` says whether it is the player's month. */
export const tableAct = (g: Game, act: string, up: boolean): TableView => M.steady(g, () => pressed(g, act, up));
function pressed(g: Game, act: string, up: boolean): TableView {
  const p = act.split(':'), me = g.human;
  // (A draft belongs to one war, one seat and one month; what lies open stays open into the same war's next month only. A
  // new war in the same sitting, as another country in the same month, had the last war's ally and half-written word on its table.)
  const seat = me ?? '';
  if (D.seed !== g.seed || D.turn !== g.turn || D.me !== seat) D = { ...blank(), seed: g.seed, me: seat, turn: g.turn, open: D.seed === g.seed && D.me === seat && g.turn > D.turn ? D.open : '' };
  const say = (note: string, dirty = false, look = -1): TableView => tableView(g, note, dirty, look, up);
  // (WHERE YOU STAND is read with or without war meetings: war-name.ts; release 2, row goodname.)
  if (p[1] === 'name') {
    if (!nameOn(g) || me === null) { D.open = ''; return say(''); }
    const r = namePress(g, p, up)!;
    D.open = 'name';
    return say(r.note, r.dirty);
  }
  if (p[1] === 'see' && D.open === 'name' && nameOn(g) && me !== null) return say('');
  if (p[1] === 'leave') { const was = D.open; D.open = ''; return say(was === 'meeting' && T.meetingNow(g) ? 'Your allies wait at the table until the month ends.' : ''); }
  if (!M.meetingOn(g) || me === null) { D.open = ''; return say('War meetings are switched off.'); }
  if (p[1] === 'see') return say('');
  if (!up) { D.open = ''; return say('It is not your month.'); }
  const m = T.meetingNow(g), num = (k: number): number => Number(p[k]);
  switch (p[1]) {
    case 'meet': {
      if (!m) { D.open = 'call'; return say(''); }
      D.open = 'meeting';
      return say('', false, m.plans[m.on].at);
    }
    case 'seat': {
      // (One more to the table; with the seats full, in place of the one who has sat there longest. The last one stays.)
      if (m || !M.alliesOf(g).includes(p[2])) return say('');
      const now = seated(g), k = now.indexOf(p[2]);
      D.seats = k >= 0 ? (now.length > 1 ? now.filter((n) => n !== p[2]) : now) : [...now, p[2]].slice(-M.MEETING.meeting.seats);
      return say('');
    }
    case 'call': {
      const no = m ? null : T.openMeeting(g, seated(g));
      if (no) return say(no);
      D.open = 'meeting'; D.who = '';
      const n = T.meetingNow(g)!;
      return say('', !m, n.plans[n.on].at);
    }
    case 'end': T.leaveMeeting(g); D.open = ''; return say(m ? 'The meeting is over. Nobody holds it against you.' : '');
    case 'word': { const nat = p[2] ?? D.nat; if (nat !== D.nat) { D.nat = nat; D.at = -1; D.foe = ''; D.offers = []; D.more = false; if (D.ask && writeTo(g).includes(nat) && canAsk(g, D.ask)) D.ask = ''; } D.open = 'word'; settleDraft(g); return say('', false, D.at); }
    case 'book': D.open = 'book'; return say('');
    // (A place from the map or another page: the ally that could best strike there with him.)
    case 'with': { if (!M.alliesOf(g).includes(p[2]) || !g.regions[num(3)]) return say(''); D = { ...D, open: 'word', nat: p[2], ask: 'strike', at: num(3), offers: [], more: false }; return say('', false, D.at); }
    case 'ask': if (!asksOf(g).some((a) => a.id === p[2])) return say(''); D.ask = p[2] as Ask; D.at = -1; if (D.ask === 'land') D.foe = ''; D.offers = []; settleDraft(g); return say('', false, D.at);
    case 'at': {
      const id = num(2);
      if (!g.regions[id]) return say('');
      if (D.open === 'meeting') { const no = m?.step === 1 ? T.putPlan(g, id) : null; return say(no ?? '', false, no || m?.step !== 1 ? -1 : id); }
      if (D.ask === 'busy' || D.ask === 'goods') return say('');
      if (D.ask === 'war') {
        const w = J.newWars(g, D.nat).find((y) => y.foes.includes(fieldCtrl(g, g.regions[id])));
        if (!w) return say(`${nm(g, D.nat, true)} could join no war of yours against whoever holds ${at(g, id)}.`);
        D.foe = w.chief; D.offers = [];
        return say('');
      }
      if (D.ask === 'land') {
        const foe = fieldCtrl(g, g.regions[id]);
        if (!M.foesWith(g, me).includes(foe)) return say(`You are not at war with whoever holds ${at(g, id)}.`);
        // (Where an ally's landing goes by the enemy and not by the beach, a place of his on the map names him.)
        if (!M.shoreNow(g, D.nat, id) && M.landFoes(g, D.nat).includes(foe)) { D.foe = foe; D.at = -1; } else D.at = id;
        D.offers = [];
        return say('');
      }
      if (D.ask === 'strike' ? !M.foesWith(g, me).includes(fieldCtrl(g, g.regions[id])) : M.foesWith(g, me).includes(fieldCtrl(g, g.regions[id]))) return say(D.ask === 'strike' ? `You are not at war with whoever holds ${at(g, id)}.` : `${cap(at(g, id))} is in enemy hands.`);
      D.at = id; D.offers = [];
      return say('');
    }
    case 'foe': D.foe = p[2]; if (D.ask === 'land') D.at = -1; D.offers = []; return say('');
    case 'good': if (!GOODS.some((x) => x.good === p[2])) return say(''); D.good = p[2] as M.Good; D.offers = []; return say('');
    case 'amt': D.amt = num(2); return say('');
    case 'n': D.n = num(2); return say('');
    case 'by': D.by = num(2); return say('');
    case 'more': D.more = !D.more; if (!D.more) D.offers = []; return say('');
    case 'lay': { if (!p[2]) return say(''); const x = decode(g, p[2]), k = D.offers.findIndex((y) => same(x, y)); if (k >= 0 && D.offers[k].amt === x.amt) D.offers.splice(k, 1); else if (k >= 0) D.offers[k] = x; else D.offers.push(x); return say(''); }
    case 'agree': {
      const x = termOf(g);
      if (!x) return say('');
      let offers = D.offers, a = M.answer(g, D.nat, [x], offers);
      if (!a.yes && a.price) { offers = [...offers.filter((y) => !a.price!.some((z) => same(y, z))), ...a.price]; a = M.answer(g, D.nat, [x], offers); }
      if (!a.yes || M.shake(g, D.nat, [x], offers) === null) return say(a.words);
      D.offers = []; D.more = false;
      D.open = 'book';
      return say(`You shake hands with ${nm(g, D.nat)}.`, true);
    }
    case 'letter': return say(M.answerLetter(g, num(2), p[3] === '1'), true);
    case 'remind': return say(M.remind(g, num(2)));
    case 'stop': return say(M.stopGoods(g, num(2)) ?? 'Nothing more is sent.', true);
    case 'give': return say(M.handOver(g, num(2)) ?? 'It is handed over.', true);
    case 'look': return say('', false, num(2));
  }
  // The meeting's own.
  if (!m || D.open !== 'meeting') return say(T.whyNoMeeting(g) ?? '');
  const done = (no: string | null, look = -1): TableView => say(no ?? '', false, look);
  switch (p[1]) {
    case 'who': D.who = p[2]; return say('');
    case 'plan': if (m.step === 1 && m.plans[num(2)]) { m.on = num(2); return say('', false, m.plans[m.on].at); } return say('');
    case 'say': return done(T.argue(g, p[2], p[3]));
    case 'settle': D.who = ''; return done(T.settle(g, num(2)));
    case 'job': if (p[2] !== me) D.who = p[2]; return done(T.giveJob(g, p[2], p[3] as T.Job));
    case 'when': return done(T.planMonth(g, num(2)));
    case 'add': if (!p[3]) return say(''); return done(T.addOffer(g, p[2], decode(g, p[3])));
    case 'pay': T.payLater(g, p[2], p[3] === '1'); return say('');
    case 'price': { for (const x of T.standsAt(g, p[2])?.price ?? []) { const L = m.offers[p[2]] ?? []; if (!L.some((y) => same(x, y) && x.amt === y.amt)) T.addOffer(g, p[2], x); } return say(''); }
    case 'hand': return done(T.toHandshake(g));
    case 'step': if (num(2) < m.step) m.step = num(2) as 1 | 2 | 3; return say('');
    case 'back': m.step = 2; D.who = p[2] ?? ''; return say('');
    case 'shake': { const who = T.shakeAll(g); if (who.length) D.open = 'book'; return say(who.length ? `You shake hands with ${listed(who.map((n) => nm(g, n)))}.` : 'Nobody would shake hands on it.', true); }
  }
  return say('');
}

type ListRow = { k: string; t: string; tip: string; /** 1 amber: the list draws it above its plain rows. */ tone?: number };
/**
 * A row's title in the room the chief's list has for one, 34 letters like its other rows: the first wording that fits,
 * or else the last. (A pretend Britain, 26 December 2026: "YOU CANNOT PAY SOVIET UNION THIS MONTH", four letters too
 * wide and without the country's article.)
 */
const LIST_WIDE = 34;
const fit = (...forms: string[]): string => (forms.find((t) => t.length <= LIST_WIDE) ?? forms[forms.length - 1]).toUpperCase();
/** The row on the to-do list: an ally's letter waits for an answer this month, a place he promised is his to hand over, or money he promised is not in his treasury. */
export function tableRow(g: Game): ListRow | null {
  if (!M.meetingOn(g) || g.human === null) return null;
  const l = M.lettersNow(g)[0], m = T.meetingNow(g);
  if (m) return { k: 'page:table:meet', t: 'YOUR ALLIES ARE AT THE TABLE', tip: 'You left the meeting before anybody shook hands. They wait until the month ends.' };
  if (l?.call && !M.askGone(g, l)) return { k: 'page:table:book', t: fit(`${nm(g, l.nat)} calls on you`, `${bare(g, l.nat)} calls on you`), tip: `"${M.letterWords(g, l)}" A press opens the letter. No answer at all is the worst answer.` };
  if (l) return { k: 'page:table:book', t: fit(`${nm(g, l.nat)} writes to you`, `${bare(g, l.nat)} writes to you`), tip: `"${M.letterWords(g, l)}" A press opens the letter.` };
  const v = M.openPledges(g, g.human).find((x) => x.kind === 'ground' && g.regions[x.at!].ctrl === g.human);
  if (v) {
    // (Where the place does not fit beside the ally's name the row says "ground", and its tip names the place.)
    const place = at(g, v.at!), t = fit(`You owe ${nm(g, v.to)} ${place}`, `You owe ${bare(g, v.to)} ${place}`, `You owe ${nm(g, v.to)} ground`, `You owe ${bare(g, v.to)} ground`);
    return { k: 'page:table:book', t, tip: `You promised it${t.endsWith(place.toUpperCase()) ? '' : ` ${place}`}. Hand it over by ${M.monthName(v.last)}, or your word is broken.` };
  }
  return payRow(g);
}
/**
 * Money he promised an ally a month, and his treasury does not hold this month's: nothing goes as the month closes, and
 * the first he heard of it was the news a month on, "Nothing went to France this month: the treasury did not have it."
 * His promises are paid in the order he gave them, each from what the ones before it leave. One that waits for the
 * ally's part, or whose way is shut, takes nothing this month. After a month missed the row is amber: the next one
 * breaks his word. Money he sends back, an ally having paid ahead for a promise of his that fell away, is owed the same way.
 */
function payRow(g: Game): ListRow | null {
  if (!M.meetingOn(g) || g.human === null) return null;
  const had = g.nations[g.human].pp;
  let left = had;
  for (const x of M.openPledges(g, g.human)) {
    if (x.kind !== 'goods' || x.good !== 'pp' || x.then || !M.wayOpen(g, g.human, x.to)) continue;
    if (left < x.amt!) return { k: 'page:table:book', t: fit(`You cannot pay ${nm(g, x.to)} this month`, `You cannot pay ${nm(g, x.to)}`, `You cannot pay ${bare(g, x.to)}`), tip: `${x.refund ? `You owe it back ${M.goodsWords('pp', x.amt!)}${x.months === 1 ? '' : ' a month'}` : `You promised it ${M.goodsWords('pp', x.amt!)} a month`}, and your treasury holds ${M.goodsWords('pp', Math.max(0, left)).replace(' in money', '')}${left < had ? ' after your other promises' : ''}. Nothing goes if it is still short when the month ends. ${x.late ? 'You missed a month already: a second breaks your word.' : 'Miss it twice and your word is broken.'}`, ...(x.late ? { tone: 1 } : {}) };
    left -= x.amt!;
  }
  return null;
}
/**
 * The rows on the to-do list, as the bridge lays them: the one above, and under a letter, a meeting or ground he owes, the
 * money he cannot pay as well. (A pretend Germany, 26 December 2026: Romania's letter lay on the table in the month its
 * treasury was short for Italy, the list said "ROMANIA WRITES TO YOU" and nothing of the money, and the month closed on
 * "Nothing went to Italy this month".)
 */
export function tableRows(g: Game): ListRow[] {
  const first = tableRow(g), pay = first ? payRow(g) : null;
  return first ? (pay && pay.t !== first.t ? [first, pay] : [first]) : [];
}

/**
 * What a run of quiet months stops for besides the row above: a word broken since the headline `from`, an ally's or his
 * own, each as the news's first sentence. A promise kept, or late, stops none: the news and the book tell it.
 */
export function brokenWords(g: Game, from: number): string[] {
  if (!M.meetingOn(g)) return [];
  return g.headlines.slice(from).filter((h) => /(broke its word to you|^You broke your word to )/.test(h.head ?? '')).map((h) => h.text);
}
