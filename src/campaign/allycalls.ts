// Allies who notice when the player stops pulling his weight (release 2, behind g.flags.goodname, off as shipped).
//
// Brian, 26 December 2026: "if you start fading away you will sometimes be called out by your allies to help or they
// sometimes dont care".
//
// `partsOf` sets what each member of the alliance carries (the enemies that stand against it, its attacks, its defences,
// its raids and sea battles, the promises it keeps) against the size of its army. A player far under his allies' measure
// for some months is fading. Then, as a month closes (`callMonth`, from meeting.ts allyWrites), the ally with its back to
// the wall may call on him, for one thing it needs, in a letter like any other. Whether it does turns on how hard pressed
// it is: one whose own war goes well shrugs, and says so once. How he answers is a deed of his that every country hears
// (goodname.ts): he came, he said not now, he said nothing.
//
// It goes the other way as well (`helpMonth`): an ally that counts him a friend sends goods of its own accord once he is
// the one with his back to the wall.
//
// An ally asks only for what the player's own staff calls possible (meeting.ts wantsOfYou), and nothing here gives an
// order to an army. With the switch off, or without war meetings and messages, nothing is read or written.

import type { AllyLetter, Game, PledgeTerm } from './types';
import { allied, atWar, fieldArmy, headline, newsName } from './game';
import { fieldCtrl } from './siege';
import { patronOf } from './world';
import { atOnce, friendNeed, tiedRead } from './opening';
import { KEEP_REPORTS } from './save';
import { monthly } from './staff';
import { farRoad, marchMonths } from './marches';
import { alliesOf, at, blowAt, canSend, council, foesWith, goodsWords, goodsWorth, landingsOn, meetingOn, monthName, offerWorth, put, threatsTo, wantsOfYou, wayOpen, write } from './meeting';
import { NAME, called, nameBook, nameOn, note, regardOf, viewOf } from './goodname';

const clamp = (x: number, lo: number, hi: number): number => Math.max(lo, Math.min(hi, x));

// ---- Who carries how much -----------------------------------------------------------------------------------------

/** One member's part of a shared war: the divisions it has, what it carries, and its share of the alliance's of both. */
export interface Part { nat: string; army: number; work: number; ofArmy: number; ofWork: number }
export interface Parts {
  /** The player's first, then his allies by the size of their armies. */
  all: Part[];
  /** What he carries for his size, against what his allies carry for theirs: 1 is an even part. */
  even: number;
  /** He is fading: far under their measure, with no good reason for it. And the reason, where he has one. */
  light: boolean;
  full: boolean;
  excuse: string | null;
  /** The months since his own last blow at an enemy of the alliance, where that is why he is fading; else 0. */
  quiet: number;
  /** His allies carry next to nothing themselves these months: the war stands still, and there is no measure to set him against. */
  still: boolean;
  /** The month of his own last blow at an enemy of the alliance, as far as is known; -99 where none is. */
  blow: number;
  /** He carries his share without a blow of his own, by holding most of the alliance's war or while a word of his to an ally stands open: the months since his last blow, where nobody blames him for them and nobody thanks him; else 0. */
  held: number;
  /** A front without a blow of his own is about to count against him: the months left, where that is one or two and nothing else covers him (his alliance stands still, he carries most of its war, a word of his stands open); else 0. */
  soon: number;
}

/** What a country carries of the war against these enemies this month. */
function workOf(g: Game, nat: string, foes: string[]): number {
  const P = NAME.part, from = g.turn - P.look;
  let w = 0;
  for (const e of foes) if (atWar(g, nat, e)) w += tiedRead(g, nat, e).here;
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn >= from; i--) {
    const r = g.reports[i];
    if (r.attNat === nat && foes.includes(r.defNat)) w += P.attack;
    else if (r.defNat === nat && foes.includes(r.attNat)) w += P.defence;
  }
  for (let i = (g.airReports ?? []).length - 1; i >= 0 && g.airReports[i].turn >= from; i--) if (g.airReports[i].attNat === nat && foes.includes(g.airReports[i].defNat)) w += P.raid;
  for (let i = (g.seaReports ?? []).length - 1; i >= 0 && g.seaReports[i].turn >= from; i--) {
    const r = g.seaReports[i];
    if ((r.attNat === nat && foes.includes(r.defNat)) || (r.defNat === nat && foes.includes(r.attNat))) w += P.sea;
  }
  // (A favor he owes, to be named later, is no part of the war yet: the promise he gives when it is called in is. A player who
  // owed one favor counted as carrying two attacks' worth of the war for up to a year, and was never "fading" meanwhile.)
  if (nat === g.human) for (const v of g.council?.pledges ?? []) if (v.by === nat && v.kind !== 'favor' && (!v.end || (v.end === 'kept' && (v.ended ?? 0) >= from))) w += P.pledge;
  return w;
}

/**
 * The month of his last blow at an enemy he shares with his allies: an attack by land, a raid from the air, a battle at sea
 * he sought, or a promise to an ally kept. (A pretend Britain that gave no order for thirty months was never fading: the
 * enemy's attacks on its posts and on its convoys counted as its fighting, so no ally ever wrote to it.)
 */
function lastBlow(g: Game, me: string, foes: string[]): number {
  let t = -99;
  for (let i = g.reports.length - 1; i >= 0; i--) if (g.reports[i].attNat === me && foes.includes(g.reports[i].defNat)) { t = g.reports[i].turn; break; }
  const air = g.airReports ?? [], sea = g.seaReports ?? [];
  for (let i = air.length - 1; i >= 0 && air[i].turn > t; i--) if (air[i].attNat === me && foes.includes(air[i].defNat)) { t = air[i].turn; break; }
  for (let i = sea.length - 1; i >= 0 && sea[i].turn > t; i--) if (sea[i].attNat === me && foes.includes(sea[i].defNat)) { t = sea[i].turn; break; }
  for (const v of g.council?.pledges ?? []) if (v.by === me && v.kind !== 'favor' && v.end === 'kept' && (v.ended ?? -99) > t) t = v.ended!;
  // (And the one the book remembers, where the fights that are kept no longer reach it: `callMonth` writes it down.)
  return Math.max(t, g.goodname?.blow ?? -99);
}

/** Whether the enemy stands in a country's own land: its mainland, or a large island of its own (see `home` in partsOf). */
export const homeInvaded = (g: Game, me: string): boolean =>
  g.regions.some((r) => r.owner === me && !r.overseas && (r.nb.length > 0 || r.vp > 1) && (atWar(g, me, r.ctrl) || r.units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, me, u.nat))));

/** The part each member of the player's alliance carries, or null where he has no ally in the field beside him. */
export function partsOf(g: Game): Parts | null {
  const me = g.human;
  if (!nameOn(g) || !me || !g.nations[me]?.alive) return null;
  const P = NAME.part, allies = alliesOf(g);
  if (!allies.length) return null;
  const foes = g.nations[me].atWar.filter((e) => g.nations[e]?.alive && allies.some((a) => atWar(g, a, e)));
  // (One look at the map for the whole count: every member's staff is asked about every enemy, and in an alliance of thirteen
  // each question made that staff's picture of the war anew. A third of a late month's share of this page's cost.)
  const row = atOnce(g, () => [me, ...allies].map((nat) => ({ nat, army: Math.max(1, fieldArmy(g, nat)), work: workOf(g, nat, foes) })));
  const army = row.reduce((s, x) => s + x.army, 0), work = row.reduce((s, x) => s + x.work, 0);
  const all = row.map((x) => ({ ...x, ofArmy: x.army / army, ofWork: work > 0 ? x.work / work : 0 }));
  const mine = row[0], its = work - mine.work, theirs = army - mine.army > 0 ? its / (army - mine.army) : 0;
  const even = theirs > P.floor ? mine.work / mine.army / theirs : 1;
  const since = Math.min(...foes.map((e) => Math.max(g.flags[`war:${me}:${e}`] ?? -99, g.flags[`war:${e}:${me}`] ?? -99)));
  // (His own country: its mainland, and a large island that counts for its will to fight. A pretend Japan was excused from every
  // call for thirty months because New Zealand held Marcus Island, and another for two years, with 150 corps in the field,
  // because Australia held Iwo Jima: an outpost of one point is not his country. Okinawa is.)
  const home = homeInvaded(g, me);
  // (A circle of his own dominions does not count its mother country's part: a pretend Britain at the head of the League, with
  // four fifths of its army, was told that Canada did not mind.)
  const led = allies.every((a) => patronOf(a) === me);
  const excuse = home ? 'The enemy stands in your own country, and nobody asks more of you.' : g.turn - Math.max(1, since) < P.young ? 'This war is young, and nobody counts yet.' : mine.army < P.least ? 'Your army is small, and nobody asks more of you.' : led ? 'Your allies follow where you lead, and nobody counts your part.' : null;
  // (Holding still is fading too, however much the enemy does to him: no blow of his own for 'quiet' months, and no word given to an ally that is still open.)
  const blow = foes.length ? lastBlow(g, me, foes) : -99;
  // (A word that is still open keeps him from blame, and earns him no praise: a pretend Britain led by its staff, twenty months
  // without a blow of its own, read "PULLING YOUR WEIGHT" for as long as its unkept promise to China stood, and would have
  // been thanked for carrying its part. `gap` is the months themselves.)
  const gap = foes.length && !excuse ? g.turn - Math.max(blow, since) : 0;
  const idle = (g.council?.pledges ?? []).some((v) => v.by === me && !v.end && v.kind !== 'favor') ? 0 : gap;
  // (Nobody fades in a war his allies have stopped fighting too: a pretend America that had beaten Germany and Japan was "fading"
  // for the last eight months of its war, against one small enemy nobody marched on.)
  // (Nor one who carries most of the alliance's fighting, whether he attacks or holds: a pretend Germany that gave no order was
  // "fading" with nine tenths of the Axis's war on its front, and Italy, with eight British divisions before it, called it out.)
  // (He is not blamed for it, and not praised either: the same Germany on the mended rule was thanked every three months for
  // carrying its part, without an order given. Praise takes a blow of his own within the months, `sat`.)
  const still = !(theirs > P.floor), most = work > 0 && mine.work / work >= P.most, sat = idle >= P.quiet, stale = gap >= P.quiet;
  const quiet = !still && !most && sat ? idle : 0;
  // (Nobody carries his part by doing nothing: where the whole alliance stands still, 'even' is 1 and a pretend America was told
  // every three months that it carried its part of the war, with none of the work.)
  const light = !excuse && (even < P.light || quiet > 0);
  // (And a warning before the page turns: a pretend Britain led by its staff read "PULLING YOUR WEIGHT" in its fifth month without
  // a blow of its own, "FADING" in the sixth, and had China's letter in the seventh.)
  const soon = !light && !still && !most && idle === gap && gap < P.quiet && gap >= P.quiet - 2 ? P.quiet - gap : 0;
  return { all, even, light, full: !led && even >= P.full && !stale && mine.work / mine.army > P.floor, excuse, quiet, still, blow, held: !light && !still && stale && even >= P.full ? gap : 0, soon };
}

// ---- The call -----------------------------------------------------------------------------------------------------

/** How an ally's war has gone of late: the places it took from the enemies it shares with him, less the places they took from it. */
export function tideOf(g: Game, nat: string): number {
  const from = g.turn - NAME.part.look, foes = foesWith(g, nat);
  let t = 0;
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn >= from; i--) {
    const r = g.reports[i];
    if (!r.taken) continue;
    if (r.attNat === nat && foes.includes(r.defNat)) t++;
    else if (r.defNat === nat && foes.includes(r.attNat)) t--;
  }
  return t;
}

/**
 * How hard an ally's war presses it, 0 to 1: its home and its capital, the ground the enemy could take from it, and the
 * attacks on it lately. One that is winning ground needs him less: every place it gained of late takes 'tide' off.
 */
export function needOf(g: Game, nat: string): number {
  const T = threatsTo(g, nat)[0], foes = foesWith(g, nat);
  const hit = g.reports.filter((r) => r.defNat === nat && r.turn >= g.turn - 1 && foes.includes(r.attNat)).length;
  const front = (T ? Math.min(1, T.ratio / 5) : 0) + Math.min(0.3, hit * 0.05) - Math.max(0, tideOf(g, nat)) * NAME.calls.tide;
  return clamp(Math.max(friendNeed(g, nat), front), 0, 1);
}

/** His corps that could stand at an ally's place in the two months a call gives him: those there, and those the march planner brings in that time. */
function inReach(g: Game, me: string, id: number, most: number): number {
  let n = 0;
  for (const c of g.corps) {
    if (n >= most) break;
    if (c.nat !== me || c.dead || c.kind === 'fort' || c.hold || c.joint !== undefined || c.leave !== undefined) continue;
    if (c.reg === id) n++;
    else { const way = farRoad(g, c, id); if (way && marchMonths(c, way.cost) <= 2) n++; }
  }
  return n;
}

/** What an ally in need would have him do: his troops beside its own where it is weakest, an attack that takes weight off it, or goods. */
function askOf(g: Game, nat: string, need: number, sure = false): PledgeTerm | null {
  const out: { x: PledgeTerm; v: number }[] = [], me = g.human!, wants = wantsOfYou(g, nat);
  // (`sure`: after a call the war overtook, what no month's fighting can overtake.)
  // (And of a small country, whatever it has that is of some use: a pretend Romania's money was worth too little to
  // Germany for a letter, so Germany's second call asked for troops at Warsaw, and the enemy stood in Warsaw on the day
  // it came, as its first call, for an attack on Volhynia, had been overtaken the month before.)
  const goods = sure ? wants.find((x) => x.kind === 'goods') ?? wantsOfYou(g, nat, true).find((x) => x.kind === 'goods') : undefined;
  if (goods) return goods;
  for (const x of wants) out.push({ x, v: offerWorth(g, nat, x) + (x.kind === 'strike' ? 1.5 : 0) });
  for (const T of threatsTo(g, nat).slice(0, 3)) {
    // (Only troops the roads bring there in the time: a call that named a place over the sea asked Britain for two corps at
    // Kanchow in two months, ten months' march from the nearest. An ally out of his army's reach asks for an attack or for goods.)
    const n = inReach(g, me, T.at, 2);
    if (n < 1) continue;
    // (Nor where the enemy already stands on the ground: Germany called Hungary to Leningrad with the Soviets inside it, and
    // the letter was overtaken on the day it came.)
    if (!allied(g, nat, fieldCtrl(g, g.regions[T.at]))) continue;
    // (Two months from the day the letter lies on his table: his corps have a way to go.)
    const x: PledgeTerm = { kind: 'lend', at: T.at, n, by: g.turn + 3 };
    out.push({ x, v: offerWorth(g, nat, x) + need * 2 });
  }
  return out.sort((a, b) => b.v - a.v)[0]?.x ?? null;
}

/** The month's call, where a player is fading and an ally minds. True where one was written: no other letter comes that month. */
export function callMonth(g: Game): boolean {
  if (!nameOn(g) || !meetingOn(g) || !g.human) return false;
  const B = nameBook(g), C = NAME.calls, P = partsOf(g);
  helpMonth(g);
  if (!P) { delete B.idle; delete B.steady; delete B.shrugged; return false; }
  // (His last blow, kept past the reach of a saved war's fights: a quiet player's page counted his months from the war's first
  // day once the attack he did make had dropped off the list.)
  if (P.blow > (B.blow ?? -99)) B.blow = P.blow;
  if (P.light) B.idle = (B.idle ?? 0) + 1; else { delete B.idle; delete B.shrugged; }
  if (P.full) { B.steady = (B.steady ?? 0) + 1; if (B.steady >= NAME.part.after) { note(g, 'stood'); delete B.steady; } } else delete B.steady;
  if (((B.idle ?? 0) < C.idle && !P.quiet) || council(g).letters?.length || (B.called !== undefined && g.turn - B.called < C.gap)) return false;
  // (One that sees an enemy in him has given up on him.)
  const minded = P.all.slice(1, 6).map((x) => ({ nat: x.nat, need: needOf(g, x.nat) })).filter((x) => regardOf(g, x.nat) !== 'enemy').sort((a, b) => b.need - a.need || (a.nat < b.nat ? -1 : 1));
  if (!minded.length) return false;
  const top = minded[0];
  // (None of them is pressed: nobody minds, and he is told so once. Otherwise the likelier a call, the harder the one that needs him most is pressed.)
  if (top.need >= C.calm && monthly(g, top.nat, g.turn, 'call') >= C.base + C.need * top.need) return false;
  if (top.need < C.calm) {
    if (B.shrugged !== undefined) return false;
    B.shrugged = g.turn;
    const big = minded.map((x) => x.nat).sort((a, b) => fieldArmy(g, b) - fieldArmy(g, a))[0];
    headline(g, 'info', `Your army has done little for ${Math.max(B.idle ?? 0, P.quiet)} months, and ${called(g, big)} does not mind. Its own war goes well without you.`, big, undefined, { head: `${newsName(g.nations[big])} shrugs` });
    return false;
  }
  for (const { nat, need } of minded) {
    if (need < C.calm) break;
    const ask = askOf(g, nat, need, !!B.back);
    if (!ask) continue;
    const turn = g.turn + 1;
    B.called = g.turn;
    delete B.back;
    put(g, { id: council(g).next++, nat, turn, until: turn + C.wait, asks: [ask], gives: [], call: Math.max(1, Math.round(need * 100)) });
    return true;
  }
  return false;
}

/**
 * A call the war has overtaken before he could read it: what the caller asks in its place, which no month's fighting can
 * overtake. Null where he has nothing to send that is of use to it (meeting.ts lettersArrive).
 */
export function callAnew(g: Game, l: AllyLetter): PledgeTerm | null {
  const x = askOf(g, l.nat, (l.call ?? 100) / 100, true);
  return x?.kind === 'goods' ? x : null;
}

/** What an ally asks for when it calls, as a sentence of its own. */
function askWords(g: Game, x: PledgeTerm): string {
  if (x.kind === 'goods') return `If your army cannot come, send me ${goodsWords(x.good!, x.amt!)} a month for ${x.months} months`;
  if (x.kind === 'lend') return `Send me ${x.n === 1 ? 'a corps' : `${x.n} corps`} at ${at(g, x.at!)} by ${monthName(x.by!)}`;
  // (A shore his army cannot reach by land is a landing, and the letter says so.)
  return `${blowAt(g, g.human!, x.at!) || !landingsOn(g) ? 'Attack' : 'Land at'} ${at(g, x.at!)} in ${monthName(x.by!)}`;
}

/**
 * The last word of his that this ally saw kept or broken was broken, and the world still remembers it (a word he has kept
 * to it since makes that good). Its next call says so, and so does its answer to his
 * yes: a pretend Britain led by its staff broke three promises to China in a year, and each letter and each "China counts
 * on you" read as if nothing had happened. (The page WHERE YOU STAND reads it too, for its note on a word he gave.)
 */
export const letDown = (g: Game, nat: string): boolean => (g.goodname?.deeds ?? []).filter((d) => (d.kind === 'broke' || d.kind === 'kept' || d.kind === 'answered') && d.to?.includes(nat)).at(-1)?.kind === 'broke';

/** The call in the ally's own words: what it faces, how long he has been quiet, and what it needs. */
export function callWords(g: Game, l: AllyLetter): string {
  const me = g.human!, foes = foesWith(g, l.nat), faced = Math.round(foes.reduce((s, e) => s + tiedRead(g, l.nat, e).here, 0));
  const lead = foes.map((e) => ({ e, h: tiedRead(g, l.nat, e).here })).sort((a, b) => b.h - a.h)[0];
  const front = faced >= 5 ? `I have ${faced} ${foes.length === 1 || (lead && lead.h > faced * 0.8) ? `of ${called(g, lead.e)}'s divisions`.replace("s's ", "s' ") : 'enemy divisions'} in front of me` : 'I am hard pressed';
  let last = -1;
  // (Only the fights a saved war would keep, before it is saved as after: a pretend Britain of September 1943 that had never
  // attacked Japan read "not attacked at all", and "in more than a year" once the war had been opened again.)
  const fights = g.reports.slice(-KEEP_REPORTS);
  for (let i = fights.length - 1; i >= 0; i--) if (fights[i].attNat === me && foes.includes(fights[i].defNat)) { last = fights[i].turn; break; }
  // (A saved war keeps its last two hundred fights, about a year of a busy one: the third letter of a pretend Britain's war read
  // "has not attacked at all" where the first two had read "since August". Where his last attack lies before what is kept, the
  // letter speaks of the months it knows; "at all" is for a war that began inside them, or a list nothing was cut from.)
  const reach = fights.length >= KEEP_REPORTS ? fights[0].turn : -99;
  // (Where his last blow lies before them, the book remembers its month: the same letter read "in more than a year" in the
  // sitting it came in and "in 9 months" once the war had been saved and opened again.)
  const book = g.goodname?.blow ?? -1;
  if (last < 0 && book > 0 && book < reach) last = book;
  const began = Math.min(...foes.map((e) => Math.max(g.flags[`war:${me}:${e}`] ?? -99, g.flags[`war:${e}:${me}`] ?? -99)));
  // (No blow of his at all that the book knows of, in a war older than the fights that are kept: the months are counted from
  // the war's first day, as his page counts them. A pretend Greece read "no blow at an enemy of your alliance for 13 months"
  // on its page and, a month on, "your army has not attacked in 8 months" in Britain's letter. A blow the book knows inside
  // the kept months was no attack by land, so there the letter still speaks of the months the fights can vouch for.)
  const ago = last > 0 ? g.turn - last : began >= reach ? -1 : Math.max(2, g.turn - (book >= reach ? reach : Math.max(1, began)));
  const quiet = `your army has not attacked ${ago < 0 ? 'at all' : ago > 11 ? 'in more than a year' : last > 0 ? `since ${monthName(last)}` : `in ${ago} months`}`;
  const before = (g.goodname?.deeds ?? []).some((d) => (d.kind === 'silent' || d.kind === 'refused') && d.to?.includes(l.nat));
  return `${letDown(g, l.nat) ? 'You have let me down before. ' : before ? 'I am asking again. ' : ''}${front}, and ${quiet}. ${askWords(g, l.asks[0])}.`;
}

/** His answer: a promise like any other, which the world judges him by; or not now, which an ally in danger remembers. */
export function answerCall(g: Game, l: AllyLetter, yes: boolean): string {
  const me = g.human!, B = council(g), who = newsName(g.nations[l.nat]), danger = l.call! >= NAME.calls.danger * 100;
  if (!yes) {
    note(g, danger ? 'refused' : 'declined', [l.nat]);
    return danger ? `You say not now. ${who} is in danger, and it will remember.` : `You say not now. ${who} is sorry to hear it, and will manage.`;
  }
  const x = l.asks[0], again = letDown(g, l.nat);
  B.pledges.push({ ...write(g, me, l.nat, B.next++, x), call: 1 });
  return again ? `You give your word again. ${who} will believe it when it sees your army.` : `You give your word. ${who} counts on you.`;
}
/**
 * A call the war overtook, and the ally took back (meeting.ts askGone): it is no call made. The ally writes again as soon
 * as it needs him, without the months that lie between two calls, and what was shrugged off before it counts no more.
 */
export function callBack(g: Game, overtaken = true): void {
  const B = nameBook(g);
  if (B.called !== undefined) B.called = g.turn - NAME.calls.gap;
  delete B.shrugged;
  // (And its next call asks for goods where he has any to send: a pretend Hungary's second call, for troops at Leningrad, was
  // overtaken like its first before Hungary had read it. Not where the caller itself is gone, meeting.ts letterStands.)
  if (overtaken) B.back = 1;
}
/** A call he left unanswered. */
export function callLapsed(g: Game, l: AllyLetter): void {
  note(g, 'silent', [l.nat]);
  const who = newsName(g.nations[l.nat]);
  headline(g, 'event', `${who} called on you for help, and you never answered. Other countries have heard of it.`, l.nat, undefined, { head: `${who} waited for your answer` });
}

// ---- The other way round -------------------------------------------------------------------------------------------

/** An ally that counts him a friend sends what he is shortest of, once he is the one hard pressed. */
function helpMonth(g: Game): void {
  const me = g.human!, H = NAME.help, B = nameBook(g);
  if ((B.helped !== undefined && g.turn - B.helped < H.gap) || friendNeed(g, me) < H.from) return;
  let best: { nat: string; x: PledgeTerm; v: number } | null = null;
  // (Nor one he wronged of late, friend though it still counts him: a pretend Germany read "You broke your word to Japan",
  // and the month after "Japan stands by you: it sends you 700 in money a month for 3 months, and asks nothing for it. You
  // kept your word to it, twice." Anything he did to it that is worse than a polite no keeps its gifts at home a while.)
  const sore = (nat: string): boolean => B.deeds.some((d) => g.turn - d.turn < H.sore && NAME.deeds[d.kind].to < NAME.deeds.declined.to && !!d.to?.includes(nat));
  for (const nat of alliesOf(g)) {
    // (Nor one whose goods could not reach him: a pretend Norway read "The Soviet Union stands by you: it sends you 1,500
    // in money a month", nothing came, and two months later "no road or sea lane is open. Its promise falls away".)
    if (regardOf(g, nat) !== 'friend' || needOf(g, nat) >= H.from || sore(nat) || !wayOpen(g, nat, me)) continue;
    for (const good of ['pp', 'oil', 'sup'] as const) {
      const most = canSend(g, nat, good), amt = Math.min(most, Math.max(2, Math.round(most * H.share * 4))), v = amt >= 1 ? goodsWorth(g, me, good, amt, H.months) : 0;
      if (v > (best?.v ?? 0)) best = { nat, x: { kind: 'goods', good, amt: Math.floor(amt), months: H.months }, v };
    }
  }
  if (!best) return;
  B.helped = g.turn;
  const C = council(g), who = newsName(g.nations[best.nat]);
  C.pledges.push({ ...write(g, best.nat, me, C.next++, best.x), met: 1 });
  const why = viewOf(g, best.nat).why.find((r) => r.kind && r.own && r.v > 0);
  headline(g, 'info', `${who} sends you ${goodsWords(best.x.good!, best.x.amt!)} a month for ${H.months} months, and asks nothing for it.${why ? ` ${why.say}.` : ' It counts you as a friend.'}`, best.nat, undefined, { head: `${who} stands by you` });
}
