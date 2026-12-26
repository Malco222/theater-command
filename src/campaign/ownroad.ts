// Leaving an alliance, going it alone, and leading a circle of one's own (release 2, behind g.flags.goodname, off as shipped).
//
// Brian, 26 December 2026: "to make it feel like your apart of an alliance if you want to be or go it alone?".
//
// A player in an alliance may give notice, and goes when it has run (he can take it back until then), or walk out
// overnight. Either way his allies take their troops home and he takes his, ground of theirs he holds goes back, and the
// promises between them are off; walked out on, they count them broken, and the world remembers which it was
// (goodname.ts). A mother country's dominions that do not see an enemy in it go with it, where there is no League yet: they
// found one with it, and it leads a circle of its own.
//
// Alone, nobody calls on him and nobody comes. His wars are still his, but he answers for himself: an enemy that takes his
// word, and has another war to fight, lets him out of the war between them (`askOut`). He trades with neutrals of both
// leanings (diplomacy.ts tradePartners). And he may join an alliance again, or found or join the League (league.ts
// pathOptions), with whoever does not see an enemy in him.
//
// None of history's events moves a country that goes its own way (league.ts ownPath reads g.flags.ownroad). With the switch
// off nothing here answers and nothing is written.

import type { Corps, Game, Region } from './types';
import { allied, atWar, bloc, fieldArmy, headline, newsName, placeName, relocate, removeCorps, roomless, sameSide, theName } from './game';
import { signPeace } from './diplomacy';
import { tiedRead } from './opening';
import { fits } from './islands';
import { chartDist2 } from './wrap';
import { siegeSweep } from './siege';
import { patronOf } from './world';
import { tiedPair } from './far';
import { LEAGUE, enrol, leagueFounded, leagueMembers } from './league';
import { dropPromises } from './meeting';
import { turnToDate } from '../core/ticket';
import { NAME, called, list, nameBook, nameOn, note, regardOf, trustIn } from './goodname';

const monthOf = (turn: number): string => turnToDate(turn).label;

/** The alliance the player stands in, in words, or null. */
export function allianceOf(g: Game): { id: 'axis' | 'allies' | 'league'; name: string } | null {
  const b = g.human && g.nations[g.human]?.alive ? bloc(g.nations[g.human]) : null;
  return b ? { id: b, name: b === 'axis' ? 'the Axis' : b === 'allies' ? 'the Allies' : LEAGUE.name } : null;
}
/** True for a player who goes his own way: he left an alliance, or chose to stand alone. */
export const alone = (g: Game): boolean => nameOn(g) && !!g.human && g.nations[g.human]?.alive === true && allianceOf(g) === null;

/** True for a player who can make his own peace: alone, or at the head of the circle he founded when he left his alliance. */
export const ownWay = (g: Game): boolean => alone(g) || (nameOn(g) && !!g.human && g.nations[g.human]?.alive === true && g.flags.ownroad === 1 && g.goodname?.alone !== undefined && allianceOf(g)?.id === 'league');

/** Why he cannot leave today, or null where he can. */
export function whyNotLeave(g: Game): string | null {
  if (!nameOn(g) || !g.human || !g.nations[g.human]?.alive) return 'There is no alliance to leave.';
  return allianceOf(g) ? null : 'You stand in no alliance.';
}

/** The countries that would no longer be his allies. */
const comrades = (g: Game): string[] => Object.values(g.nations).filter((n) => n.id !== g.human && n.alive && !n.dormant && sameSide(g, g.human!, n.id)).map((n) => n.id).sort();

/** The dominions that would go with him, and found a League with him at its head: none where there is a League already. */
export function followers(g: Game): string[] {
  const me = g.human!;
  if (leagueFounded(g) || allianceOf(g)?.id === 'league') return [];
  return comrades(g).filter((id) => patronOf(id) === me && regardOf(g, id) !== 'enemy');
}

/** Gives notice, or takes it back. */
export function giveNotice(g: Game): string {
  const a = allianceOf(g);
  if (whyNotLeave(g) || !a) return 'There is no alliance to leave.';
  const B = nameBook(g);
  if (B.notice) return `You leave ${a.name} in ${monthOf(B.notice.due)}.`;
  B.notice = { due: g.turn + NAME.leave.notice, from: a.id };
  headline(g, 'event', `${newsName(g.nations[g.human!])} gives notice: it leaves ${a.name} in ${monthOf(B.notice.due)}.`, g.human!, undefined, { head: `You give notice to ${a.name}` });
  return `You have told your allies. You leave ${a.name} in ${monthOf(B.notice.due)}, and can still change your mind.`;
}
export function takeBack(g: Game): string {
  const B = nameBook(g), a = allianceOf(g);
  if (!B.notice || !a) return 'You have given no notice.';
  delete B.notice;
  headline(g, 'info', `${newsName(g.nations[g.human!])} stays with ${a.name} after all.`, g.human!);
  return `You stay with ${a.name}.`;
}
/** Walks out the same day. */
export function walkOut(g: Game): string {
  const a = allianceOf(g);
  if (whyNotLeave(g) || !a) return 'There is no alliance to leave.';
  go(g, true);
  return `You have left ${a.name}. Your old allies woke up to the news.`;
}
/** As a month opens: notice that has run its course. */
export function roadMonth(g: Game): void {
  if (!nameOn(g) || !g.human) return;
  ownPeaces(g);
  const B = g.goodname;
  if (!B?.notice) return;
  if (allianceOf(g)?.id !== B.notice.from) { delete B.notice; return; }
  if (g.turn >= B.notice.due) go(g, false);
}

/** Troops standing on ground that is no longer a friend's go home, or where they have no home left, to the nearest friend. */
function goHome(g: Game, nat: string, from: Region): void {
  for (const c of [...from.units]) {
    if (c.nat !== nat || c.dead) continue;
    const near = (ok: (r: Region) => boolean): Region | null => {
      let best: Region | null = null, bd = Infinity;
      for (const r of g.regions) {
        if (r === from || !ok(r) || !fits(g, r, nat, [c], { rows: r.units.filter((u: Corps) => !roomless(g, u)).length })) continue;
        const d = chartDist2(g, r, from);
        if (d < bd) { bd = d; best = r; }
      }
      return best;
    };
    const to = near((r) => r.ctrl === nat && !r.units.some((u) => !u.dead && atWar(g, nat, u.nat))) ?? near((r) => allied(g, nat, r.ctrl) && !r.units.some((u) => !u.dead && atWar(g, nat, u.nat)));
    if (to) relocate(g, c, to); else removeCorps(g, c);
  }
}

function go(g: Game, overnight: boolean): void {
  const me = g.human!, M = g.nations[me], a = allianceOf(g)!, were = comrades(g), with_ = followers(g), B = nameBook(g);
  const left = were.filter((x) => !with_.includes(x));
  dropPromises(g, overnight ? 'broken' : 'off');
  M.league = false;
  M.align = 'independent';
  M.opinion = M.home = 0;
  g.flags[`step:${me}`] = g.turn;
  g.flags.ownroad = 1;
  B.alone = g.turn;
  delete B.notice; delete B.idle; delete B.steady; delete B.shrugged;
  const was = (B.was ??= {});
  for (const x of left) was[x] = g.turn;
  note(g, overnight ? 'walked' : 'left', left);
  if (with_.length) {
    g.flags['league:born'] = g.turn;
    for (const id of [me, ...with_]) enrol(g, g.nations[id]);
  }
  // Ground goes back to whose it is, and nobody stays on the other's soil.
  for (const r of g.regions) {
    if (r.ctrl === me && r.owner !== me && left.includes(r.owner)) { r.ctrl = r.owner; r.since = g.turn; }
    else if (r.owner === me && left.includes(r.ctrl)) { r.ctrl = me; r.since = g.turn; }
  }
  for (const r of g.regions) {
    for (const nat of new Set(r.units.filter((u) => !u.dead && u.nat !== r.ctrl).map((u) => u.nat))) {
      if (((nat === me || with_.includes(nat)) && left.includes(r.ctrl)) || ((r.ctrl === me || with_.includes(r.ctrl)) && left.includes(nat))) goHome(g, nat, r);
    }
  }
  siegeSweep(g);
  g.supplyDirty = true;
  const who = newsName(M);
  headline(g, 'war', `${who} leaves ${a.name}${overnight ? ' overnight, without a word to its allies' : ', as it said it would'}. Its armies go home, and theirs with them.`, me, undefined, { head: `${who} leaves ${a.name}` });
  if (with_.length) headline(g, 'war', `${list(with_.map((x) => theName(g.nations[x], x === with_[0])))} ${with_.length === 1 ? 'goes' : 'go'} with ${called(g, me)}. Together they found ${LEAGUE.full}, and ${called(g, me)} leads it.`, me);
}

/** What leaving would do, for the page that asks him whether he means it. Nothing is changed. */
export interface LeaveForecast { from: string; due: number; allies: string[]; with: string[]; back: number; home: number; theirs: number; promises: number; wars: string[] }
export function leaveForecast(g: Game): LeaveForecast | null {
  const a = allianceOf(g);
  if (whyNotLeave(g) || !a) return null;
  const me = g.human!, w = followers(g), left = comrades(g).filter((x) => !w.includes(x));
  let back = 0, home = 0, theirs = 0;
  for (const r of g.regions) {
    if (r.ctrl === me && r.owner !== me && left.includes(r.owner)) back++;
    for (const u of r.units) if (!u.dead && u.kind !== 'fort') { if (u.nat === me && left.includes(r.ctrl)) home++; else if (r.ctrl === me && left.includes(u.nat)) theirs++; }
  }
  return { from: a.name, due: g.goodname?.notice?.due ?? g.turn + NAME.leave.notice, allies: left, with: w, back, home, theirs, promises: (g.council?.pledges ?? []).filter((v) => !v.end).length, wars: g.nations[me].atWar.filter((e) => g.nations[e]?.alive) };
}

// ---- A peace of his own, signed inside an alliance ----------------------------------------------------------------------

/**
 * The allies a peace of his own with this enemy would leave fighting it: those in his alliance that are at war with it and
 * have its divisions in front of them, or any of them where it is a great power. (An enemy nobody is really fighting,
 * a leftover war, is nobody's grievance.)
 */
export function leftFighting(g: Game, e: string): string[] {
  const me = g.human;
  if (!nameOn(g) || !me || !g.nations[e]?.alive) return [];
  const big = fieldArmy(g, e) >= NAME.part.least * 4;
  // (A dominion signs when its mother country signs, and holds nothing against it.)
  return Object.values(g.nations).filter((n) => n.id !== me && n.alive && !n.dormant && patronOf(n.id) !== me && allied(g, me, n.id) && atWar(g, n.id, e) && (big || tiedRead(g, n.id, e).here >= 1)).map((n) => n.id);
}

/** Up to three countries by name and the rest counted (a fourth alone is named too), as a sentence begins or goes on. */
const some = (g: Game, xs: string[], cap = false): string => { const ns = xs.map((x, k) => called(g, x, cap && k === 0)); return ns.length > 4 ? `${ns.slice(0, 3).join(', ')} and ${ns.length - 3} more` : list(ns); };
/** True for an ally that went to war with this enemy because he asked it to (joinwar.ts goesToWar). */
const broughtIn = (g: Game, ally: string, e: string): boolean => g.goodname?.brought?.[`${ally}:${e}`] !== undefined;

/** What a peace with this enemy would do to his name, for the page that asks him to sign: one sentence or two, or null where nobody would mind. Reads only. */
export function peaceName(g: Game, e: string): string | null {
  const left = leftFighting(g, e).sort((a, b) => fieldArmy(g, b) - fieldArmy(g, a));
  if (!left.length) return null;
  const asked = left.filter((x) => broughtIn(g, x, e)), rest = left.filter((x) => !asked.includes(x));
  if (asked.length) return `Your name: ${some(g, asked, true)} went to war with ${called(g, e)} because you asked, and would not forget that you left ${asked.length === 1 ? 'it' : 'them'} there.${rest.length ? ` ${some(g, rest, true)} ${rest.length === 1 ? 'fights' : 'fight'} on too.` : ''}`;
  return `Your name: ${some(g, left)} ${left.length === 1 ? 'fights' : 'fight'} on against ${called(g, e)}, and will remember that you made your own peace.`;
}

/**
 * As a month closes: a war of his that ended while allies of his fight that enemy on is a peace of his own, wherever it was
 * signed (the peace talks, a price in ground, the peace button), and each of them counts it. (The break-it playtest of 26
 * December 2026: Britain, in the Allies, bought its peace with Japan while America, Australia and China fought on, and all
 * of them went on counting it a friend.) A country that has left its alliance is judged as it signs (askOut).
 */
function ownPeaces(g: Game): void {
  const me = g.human!, B = nameBook(g), now = g.nations[me]?.alive ? g.nations[me].atWar.filter((e) => g.nations[e]?.alive) : [];
  // (A country that has fallen made no peace of its own: its wars ended with it, and nobody holds that against it.)
  if (!g.nations[me]?.alive || g.nations[me].dormant) { delete B.foes; delete B.brought; return; }
  // (And a peace signed in a war the book never saw: one saved before this rule came on, whose first month has no list
  // of his enemies yet, or one begun and ended inside a month. The break-it playtest, 26 December 2026: Britain, May 1942,
  // in a war saved before the update, bought its peace with Japan before any month closed; the page had just said his
  // allies would remember it, and nothing was written. The peace talks' own mark says when he signed; it is read only.)
  const signed: string[] = [];
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:truce:') || g.flags[k] < g.turn - 1) continue;
    const [, , a, b] = k.split(':'), e = a === me ? b : b === me ? a : '';
    if (e && !B.foes?.includes(e)) signed.push(e);
  }
  for (const e of [...(B.foes ?? []), ...signed]) {
    if (now.includes(e) || !g.nations[e]?.alive) continue;
    const left = leftFighting(g, e).filter((x) => !B.deeds.some((d) => (d.kind === 'sidePeace' || d.kind === 'leftIn') && d.to?.includes(x) && g.turn - d.turn < NAME.alone.rest * 2)).sort((a, b) => fieldArmy(g, b) - fieldArmy(g, a));
    if (!left.length) continue;
    // (One that went to war because he asked it to remembers it longest: Britain asked the Soviet Union into its war with Japan
    // and bought its own peace the month Moscow declared.)
    const asked = left.filter((x) => broughtIn(g, x, e)), rest = left.filter((x) => !asked.includes(x));
    if (asked.length) note(g, 'leftIn', asked);
    if (rest.length) note(g, 'sidePeace', rest);
    for (const x of asked) delete B.brought![`${x}:${e}`];
    const first = asked.length ? `${some(g, asked, true)} went to war with ${called(g, e)} because you asked, and ${asked.length === 1 ? 'fights' : 'fight'} it without you now. ${asked.length === 1 ? 'It' : 'They'} will not forget it.${rest.length ? ` ${some(g, rest, true)} ${rest.length === 1 ? 'fights' : 'fight'} on too.` : ''}`
      : `${some(g, left, true)} ${left.length === 1 ? 'fights' : 'fight'} on against ${called(g, e)} without you. Your peace with ${called(g, e)} was yours alone, and your allies will remember it.`;
    headline(g, 'event', first, left[0], undefined, { head: asked.length ? `You left ${called(g, asked[0])} in your war` : `Your allies fight on against ${called(g, e)}` });
  }
  if (now.length) B.foes = now; else delete B.foes;
  // (A war an ally was asked into that is over, for it or for good, is nobody's grievance any more.)
  if (B.brought) { for (const k of Object.keys(B.brought)) { const [a, e] = k.split(':'); if (!g.nations[a]?.alive || !g.nations[e]?.alive || !atWar(g, a, e)) delete B.brought[k]; } if (!Object.keys(B.brought).length) delete B.brought; }
}

// ---- A way out of a war ----------------------------------------------------------------------------------------------

/** Whether an enemy would let a player who goes his own way out of the war between them, and why or why not. Nothing is changed. */
export function wouldLetGo(g: Game, e: string): { ok: boolean; why: string } {
  const me = g.human!, E = g.nations[e], A = NAME.alone, no = (why: string): { ok: boolean; why: string } => ({ ok: false, why });
  if (!ownWay(g) || !E?.alive || !atWar(g, me, e)) return no('There is no war to end.');
  const since = Math.max(g.flags[`war:${me}:${e}`] ?? 1, g.flags[`war:${e}:${me}`] ?? 1);
  // (A dominion answers as its mother country does, and signs when it signs.)
  const mother = patronOf(e);
  if (mother && g.nations[mother]?.alive && atWar(g, me, mother)) return no(`It follows ${called(g, mother)} in this, and ${called(g, mother)} is still at war with you.`);
  if (g.turn - since < A.young) return no('This war has only begun.');
  if (trustIn(g, e) < A.trust) return no('It does not take your word.');
  let held = 0, mine = 0, seat = '';
  for (const r of g.regions) {
    const v = (r.vp || 0) + 0.25;
    if (r.owner === me && r.ctrl === e) { held += v; if (!seat || r.vp > 0) seat = r.name; } else if (r.owner === e && r.ctrl === me) mine += v;
  }
  if (held - mine > A.ground) return no(`It holds ${seat}, and will not give your ground back.`);
  // (Nobody lets a conqueror off: what he took from countries that fell, or from others that still fight him, he must first lose or give up.
  // Ground of a country he never fought is not what he took: Britain keeps Iceland, the Congo and the Dutch Indies for its
  // beaten allies, and was called a conqueror for it, with no way to give them back.)
  let took = 0, prize = '', from = '', top = -1;
  for (const r of g.regions) {
    if (r.ctrl !== me || r.owner === me || r.owner === e) continue;
    const O = g.nations[r.owner];
    if (!O || (O.alive && !atWar(g, me, r.owner))) continue;
    if (!O.alive && g.flags[`war:${me}:${r.owner}`] === undefined && g.flags[`war:${r.owner}:${me}`] === undefined) continue;
    took += (r.vp || 0) + 0.25;
    if ((r.vp || 0) > top) { top = r.vp || 0; prize = r.name; from = r.owner; }
  }
  // (Whose it was is said, and what he can do about it: a pretend America of 26 December 2026 was told by Germany "You hold
  // Kwajalein. It makes no peace with a country that keeps what it took." Kwajalein was Japan's, and Japan let him go that month.)
  if (took > A.taken) return no(`You hold ${placeName(prize)}, taken from ${called(g, from)}. It makes no peace with a country that keeps what it took.${g.nations[from].alive ? ` Settle with ${called(g, from)} first.` : ''}`);
  const others = E.atWar.filter((x) => x !== me && g.nations[x]?.alive && !g.nations[x].dormant && fieldArmy(g, x) >= NAME.part.least);
  if (!others.length) return no('It has no other war to fight, and all its army for you.');
  const here = tiedRead(g, me, e).here, ours = Math.max(1, fieldArmy(g, me));
  if (here > ours * A.over) return no('Its army has the better of yours, and it knows it.');
  return { ok: true, why: `It has ${list(others.slice(0, 3).map((x) => called(g, x)))} to fight, and would sooner have you out of it.` };
}

/** Asks an enemy to let him go. The war ends the same day where it agrees: each takes home what is its own. */
export function askOut(g: Game, e: string): string {
  const me = g.human!, B = nameBook(g), who = called(g, e, true), last = B.asked?.[e];
  if (last !== undefined && g.turn - last < NAME.alone.rest) return `${who} has given its answer. Ask again in ${monthOf(last + NAME.alone.rest)}.`;
  const w = wouldLetGo(g, e);
  if (!w.ok) { if (atWar(g, me, e)) (B.asked ??= {})[e] = g.turn; return `${who} says no. ${w.why}`; }
  // (A client state leaves the war with its patron: far.ts.)
  const pairs = [e, ...g.nations[me].atWar.filter((x) => x !== e && g.nations[x]?.alive && (tiedPair(g, x, e) || patronOf(x) === e))];
  const fought = Object.keys(B.was ?? {}).filter((x) => g.nations[x]?.alive && atWar(g, x, e));
  // (The circle he leads signs with him: its members went to this war as one, and leave it as one.)
  const mine = [me, ...(g.nations[me].league ? leagueMembers(g).map((n) => n.id).filter((x) => x !== me) : [])];
  for (const x of pairs) for (const m of mine) {
    if (!atWar(g, m, x) || !signPeace(g, m, x)) continue;
    for (const k of ['st:on', 'st:pushed', 'st:rest', 'tie', 'duty']) { delete g.flags[`${k}:${m}:${x}`]; delete g.flags[`${k}:${x}:${m}`]; }
    if (g.flags.parley === 1) g.flags[`parley:truce:${[m, x].sort().join(':')}`] = g.turn;
  }
  siegeSweep(g);
  g.supplyDirty = true;
  // (Leaving a war is one thing done to an old ally, however many enemies he signs with in the same half year.)
  const fresh = fought.filter((x) => !B.deeds.some((d) => d.kind === 'ownPeace' && d.to?.includes(x) && g.turn - d.turn < NAME.alone.rest * 2));
  if (fresh.length) note(g, 'ownPeace', fresh);
  headline(g, 'war', `${called(g, me, true)} and ${called(g, e)} are at peace. Each takes its armies home.`, me, undefined, { head: `Your war with ${called(g, e)} is over` });
  return `${who} agrees. The war between you is over.`;
}

/** What joining an alliance is to his old allies, read as he joins it (league.ts takePath): turning on those that fight it, if he left them lately. */
export function joinedSide(g: Game): void {
  if (!nameOn(g) || !g.human) return;
  const B = nameBook(g), b = bloc(g.nations[g.human]);
  if (b !== 'league') delete g.flags.ownroad;
  delete B.alone; delete B.notice;
  const on = Object.keys(B.was ?? {}).filter((x) => g.nations[x]?.alive && g.turn - B.was![x] < NAME.leave.again && bloc(g.nations[x]) !== b && g.nations[x].atWar.some((e) => g.nations[e]?.alive && bloc(g.nations[e]) === b));
  if (on.length) note(g, 'turned', on);
}
/** Why the leader of an alliance will not have him, or null. */
export function shutOut(g: Game, leader: string): string | null {
  if (!nameOn(g) || !g.human || leader === g.human || atWar(g, g.human, leader)) return null;
  if (regardOf(g, leader) === 'enemy') return `${called(g, leader, true)} sees you as an enemy and will not have you.`;
  // (The alliance he left does not take him back the same day: its members wait 'back' months from the day he went. A pretend
  // Britain gave notice, left and joined the Allies again three times in nine months.)
  const b = bloc(g.nations[leader]), was = g.goodname?.was ?? {};
  const went = Math.max(-99, ...Object.keys(was).filter((x) => g.nations[x]?.alive && bloc(g.nations[x]) === b).map((x) => was[x]));
  if (!b || g.turn - went >= NAME.leave.back) return null;
  return `You left ${b === 'axis' ? 'the Axis' : b === 'allies' ? 'the Allies' : LEAGUE.name} in ${monthOf(went)}. ${called(g, leader, true)} will not have you back before ${monthOf(went + NAME.leave.back)}.`;
}
