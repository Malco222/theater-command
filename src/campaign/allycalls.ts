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
import { atWar, fieldArmy, headline, newsName } from './game';
import { friendNeed, tiedRead } from './opening';
import { monthly } from './staff';
import { alliesOf, at, canBring, canSend, council, foesWith, goodsWords, goodsWorth, meetingOn, monthName, offerWorth, put, threatsTo, wantsOfYou, write } from './meeting';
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
  if (nat === g.human) for (const v of g.council?.pledges ?? []) if (v.by === nat && (!v.end || (v.end === 'kept' && (v.ended ?? 0) >= from))) w += P.pledge;
  return w;
}

/** The part each member of the player's alliance carries, or null where he has no ally in the field beside him. */
export function partsOf(g: Game): Parts | null {
  const me = g.human;
  if (!nameOn(g) || !me || !g.nations[me]?.alive) return null;
  const P = NAME.part, allies = alliesOf(g);
  if (!allies.length) return null;
  const foes = g.nations[me].atWar.filter((e) => g.nations[e]?.alive && allies.some((a) => atWar(g, a, e)));
  const row = [me, ...allies].map((nat) => ({ nat, army: Math.max(1, fieldArmy(g, nat)), work: workOf(g, nat, foes) }));
  const army = row.reduce((s, x) => s + x.army, 0), work = row.reduce((s, x) => s + x.work, 0);
  const all = row.map((x) => ({ ...x, ofArmy: x.army / army, ofWork: work > 0 ? x.work / work : 0 }));
  const mine = row[0], its = work - mine.work, theirs = army - mine.army > 0 ? its / (army - mine.army) : 0;
  const even = theirs > P.floor ? mine.work / mine.army / theirs : 1;
  const since = Math.min(...foes.map((e) => Math.max(g.flags[`war:${me}:${e}`] ?? -99, g.flags[`war:${e}:${me}`] ?? -99)));
  const home = g.regions.some((r) => r.owner === me && !r.overseas && (atWar(g, me, r.ctrl) || r.units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, me, u.nat))));
  const excuse = home ? 'The enemy stands in your own country, and nobody asks more of you.' : g.turn - Math.max(1, since) < P.young ? 'This war is young, and nobody counts yet.' : mine.army < P.least ? 'Your army is small, and nobody asks more of you.' : null;
  return { all, even, light: !excuse && even < P.light, full: even >= P.full, excuse };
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

/** What an ally in need would have him do: his troops beside its own where it is weakest, an attack that takes weight off it, or goods. */
function askOf(g: Game, nat: string, need: number): PledgeTerm | null {
  const out: { x: PledgeTerm; v: number }[] = [];
  for (const x of wantsOfYou(g, nat)) out.push({ x, v: offerWorth(g, nat, x) + (x.kind === 'strike' ? 1.5 : 0) });
  for (const T of threatsTo(g, nat).slice(0, 3)) {
    const n = Math.min(2, canBring(g, T.at));
    if (n < 1) continue;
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
  if (P.light) B.idle = (B.idle ?? 0) + 1; else { delete B.idle; delete B.shrugged; }
  if (P.full) { B.steady = (B.steady ?? 0) + 1; if (B.steady >= NAME.part.after) { note(g, 'stood'); delete B.steady; } } else delete B.steady;
  if ((B.idle ?? 0) < C.idle || council(g).letters?.length || (B.called !== undefined && g.turn - B.called < C.gap)) return false;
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
    headline(g, 'info', `Your army has done little for ${B.idle} months, and ${called(g, big)} does not mind. Its own war goes well without you.`, big, undefined, { head: `${newsName(g.nations[big])} shrugs` });
    return false;
  }
  for (const { nat, need } of minded) {
    if (need < C.calm) break;
    const ask = askOf(g, nat, need);
    if (!ask) continue;
    const turn = g.turn + 1;
    B.called = g.turn;
    put(g, { id: council(g).next++, nat, turn, until: turn + C.wait, asks: [ask], gives: [], call: Math.max(1, Math.round(need * 100)) });
    return true;
  }
  return false;
}

/** What an ally asks for when it calls, as a sentence of its own. */
function askWords(g: Game, x: PledgeTerm): string {
  if (x.kind === 'goods') return `If your army cannot come, send me ${goodsWords(x.good!, x.amt!)} a month for ${x.months} months`;
  if (x.kind === 'lend') return `Send me ${x.n === 1 ? 'a corps' : `${x.n} corps`} at ${at(g, x.at!)} by ${monthName(x.by!)}`;
  return `Attack ${at(g, x.at!)} in ${monthName(x.by!)}`;
}

/** The call in the ally's own words: what it faces, how long he has been quiet, and what it needs. */
export function callWords(g: Game, l: AllyLetter): string {
  const me = g.human!, foes = foesWith(g, l.nat), faced = Math.round(foes.reduce((s, e) => s + tiedRead(g, l.nat, e).here, 0));
  const lead = foes.map((e) => ({ e, h: tiedRead(g, l.nat, e).here })).sort((a, b) => b.h - a.h)[0];
  const front = faced >= 5 ? `I have ${faced} ${foes.length === 1 || (lead && lead.h > faced * 0.8) ? `of ${called(g, lead.e)}'s divisions`.replace("s's ", "s' ") : 'enemy divisions'} in front of me` : 'I am hard pressed';
  let last = -1;
  for (let i = g.reports.length - 1; i >= 0; i--) if (g.reports[i].attNat === me && foes.includes(g.reports[i].defNat)) { last = g.reports[i].turn; break; }
  const quiet = last > 0 && g.turn - last <= 24 ? `your army has not attacked since ${monthName(last)}` : 'your army has not attacked at all';
  const before = (g.goodname?.deeds ?? []).some((d) => (d.kind === 'silent' || d.kind === 'refused') && d.to?.includes(l.nat));
  return `${before ? 'I am asking again. ' : ''}${front}, and ${quiet}. ${askWords(g, l.asks[0])}.`;
}

/** His answer: a promise like any other, which the world judges him by; or not now, which an ally in danger remembers. */
export function answerCall(g: Game, l: AllyLetter, yes: boolean): string {
  const me = g.human!, B = council(g), who = newsName(g.nations[l.nat]), danger = l.call! >= NAME.calls.danger * 100;
  if (!yes) {
    note(g, danger ? 'refused' : 'declined', [l.nat]);
    return danger ? `You say not now. ${who} is in danger, and it will remember.` : `You say not now. ${who} is sorry to hear it, and will manage.`;
  }
  const x = l.asks[0];
  B.pledges.push({ ...write(g, me, l.nat, B.next++, x), call: 1 });
  return `You give your word. ${who} counts on you.`;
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
  for (const nat of alliesOf(g)) {
    if (regardOf(g, nat) !== 'friend' || needOf(g, nat) >= H.from) continue;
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
