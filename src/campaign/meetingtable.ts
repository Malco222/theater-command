// The war meeting (release 2, behind g.flags.warmeeting): the player calls his allies together, debates where to strike next,
// gives every country its part, and shakes hands. Brian, 25 December 2026: "host a meeting with your allies", "you can debate
// how you want to attack and fight and who will do what".
//
// Three steps, one after another. (1) Every country puts a place on the map: one to take, or one to hold together where the
// enemy stands stronger than they do. An ally is for a plan or against it by what the
// plan does for it, measured against the plan it came with; the player may argue twice with each, with facts of the war as
// that ally sees them, or with a promise. (2) Each ally gets a part: the main attack, help beside it, keeping the enemy busy
// elsewhere, holding its own line, or none. What it gives and gets lies on a scale (meeting.ts `weigh`), and the player adds to it until it will
// shake hands, or goes without it. (3) The whole plan is read out, with how far each promise can be trusted, and shaken on:
// from there on it is a bargain like any other (meeting.ts).
//
// It is held about twice a year and costs a little political capital, so that it stays an occasion and no monthly chore.

import data from '../../data/campaign/meeting.json';
import type { Game, MeetPlan, PledgeTerm, Region, WarMeeting } from './types';
import { atWar, placeName, theName } from './game';
import { fieldCtrl } from './siege';
import { hashString } from '../core/rng';
import {
  aimOf, alliesOf, amounts, answer, blowAt, brunt, busyFoes, canBring, chanceOf, council, facing, landAsk, landFoes, mineTo, monthName, monthsFor, mostAt, offerWorth, placesFor,
  payOf, placesOfMine, readingOf, shake, shoreAsk, shoreNow, shoresFor, soonest, sweeteners, termWords, threatsTo, trustIn, weigh, wordOf, worthTo, wouldStrike, type Answer,
} from './meeting';
import { meetingOn, openPledges } from './pledges';

const M = data, T = data.table;
const The = (g: Game, nat: string, start = false): string => (nat === 'UK' ? 'Britain' : theName(g.nations[nat], start));
const at = (g: Game, id: number): string => placeName(g.regions[id].name);
const clamp = (x: number, lo: number, hi: number): number => Math.max(lo, Math.min(hi, x));

// ---- Calling one ----------------------------------------------------------------------------------------------------------

/** Why no war meeting can be called now, or null where it can. */
export function whyNoMeeting(g: Game): string | null {
  const me = g.human;
  if (!meetingOn(g) || me === null || !g.nations[me]?.alive) return 'War meetings are switched off.';
  if (g.council?.meet) return 'Your allies are at the table already.';
  if (!alliesOf(g).length) return 'You have no ally in the field that fights an enemy of yours.';
  const last = g.council?.met;
  if (last !== undefined && g.turn - last < M.meeting.every) return `You met in ${monthName(last)}. Your allies come again in ${monthName(last + M.meeting.every)}.`;
  if (g.nations[me].pc < M.meeting.pc) return `It takes ${M.meeting.pc} political capital, and you have ${Math.floor(g.nations[me].pc)}.`;
  return null;
}

/** The month a plan of the player's is set for: the first that one of those at the table could strike in with him. */
const monthOfMine = (g: Game, who: string[]): number => Math.max(g.turn + 1, who.length ? Math.min(...who.map((n) => soonest(g, n))) : 0);
/** A place to hold, as a plan. */
const holdPlan = (g: Game, by: string, id: number, enemy: string): MeetPlan => ({ by, at: id, enemy, month: g.turn + 1, hold: 1 });
/** The landing an ally would promise against an enemy as things stand, or null: its force stands at a quay, and no price is asked here. */
function landing(g: Game, nat: string, enemy: string): PledgeTerm | null {
  if (!landFoes(g, nat).includes(enemy)) return null;
  const x = landAsk(g, enemy);
  return weigh(g, nat, [x], []).stop ? null : x;
}
/** The same at one shore of the Pacific. */
export function landingAt(g: Game, nat: string, id: number): PledgeTerm | null {
  if (!shoreNow(g, nat, id)) return null;
  const x = shoreAsk(g, id);
  return weigh(g, nat, [x], []).stop ? null : x;
}
/** Two places on the same water, or side by side. */
const sameWaters = (g: Game, a: number, b: number): boolean => g.regions[a].nb.includes(b) || g.regions[a].seas.some((s) => g.regions[b].seas.includes(s));
/** A second shore of the same enemy in the Pacific for a plan there: beside its place, or away from it. */
const shoreBy = (g: Game, nat: string, plan: MeetPlan, near: boolean): PledgeTerm | null => {
  const id = shoresFor(g, nat).find((x) => x !== plan.at && fieldCtrl(g, g.regions[x]) === plan.enemy && sameWaters(g, x, plan.at) === near && landingAt(g, nat, x));
  return id === undefined ? null : shoreAsk(g, id);
};
/** The shore an ally's staff has its eye on, where it could promise a landing there: the one worth most to it. */
export function shoreOf(g: Game, nat: string): Region | null {
  const isle = shoresFor(g, nat).find((id) => landingAt(g, nat, id)), out: Region[] = isle === undefined ? [] : [g.regions[isle]];
  for (const e of landFoes(g, nat)) { const r = aimOf(g, nat, e); if (r && landing(g, nat, e)) { out.unshift(r); break; } }
  return out.sort((a, b) => worthTo(g, nat, b) - worthTo(g, nat, a))[0] ?? null;
}
/** The place a country puts on the map: where it would strike next, or what it could lose. An ally names no attack its own staff would not make. */
function planOf(g: Game, nat: string, who: string[]): MeetPlan | null {
  // (An ally asks for help at a place its own army can still stand at: at another it could agree to nothing itself.)
  const danger = threatsTo(g, nat).find((x) => nat === g.human || mostAt(g, nat, x.at, 'hold') > 0), hard = readingOf(g, nat).fear > T.fear;
  if (nat === g.human) {
    // (The one of his that does the most for those at the table, with a fair chance.)
    let best: { id: number; v: number } | null = null;
    for (const id of placesOfMine(g)) {
      const r = g.regions[id], b = blowAt(g, nat, id);
      const v = (worthTo(g, nat, r) + who.reduce((s, x) => s + likes(g, x, id), 0) * 0.5) * (b ? 0.4 + 0.6 * chanceOf(g, nat, b) : 0.45) * (r.cap && !b ? 0.3 : 1);
      if (!best || v > best.v + 1e-9) best = { id, v };
    }
    if (danger && (hard || !best)) return holdPlan(g, nat, danger.at, danger.enemy);
    return best ? { by: nat, at: best.id, enemy: fieldCtrl(g, g.regions[best.id]), month: monthOfMine(g, who) } : null;
  }
  const w = readingOf(g, nat).wish, can = wouldStrike(g, nat), id = w && can.includes(w.target.id) ? w.target.id : can[0];
  // (A shore its landing force could sail for, where that is worth more to it than what lies before its army on land.)
  const shore = hard ? null : shoreOf(g, nat), b = id === undefined ? null : blowAt(g, nat, id);
  if (shore && worthTo(g, nat, shore) * M.land.worth > (b ? worthTo(g, nat, b.target) * chanceOf(g, nat, b) : 0)) return { by: nat, at: shore.id, enemy: fieldCtrl(g, shore), month: soonest(g, nat) };
  if (danger && (hard || id === undefined)) return holdPlan(g, nat, danger.at, danger.enemy);
  return id === undefined ? null : { by: nat, at: id, enemy: fieldCtrl(g, g.regions[id]), month: soonest(g, nat) };
}

/** What an ally could do now if it were asked, in a word each: what the player reads before he calls it to the table. */
export function couldDo(g: Game, nat: string): { full: boolean; strike: number[]; land: string[]; shores: number[]; lend: boolean; hold: boolean; goods: boolean } {
  // (Two promises open, and it makes no third.)
  if (openPledges(g, nat).length >= M.most) return { full: true, strike: [], land: [], shores: [], lend: false, hold: false, goods: false };
  return {
    full: false,
    strike: wouldStrike(g, nat), land: landFoes(g, nat).filter((e) => landing(g, nat, e)), shores: shoresFor(g, nat, 6).filter((id) => landingAt(g, nat, id)).slice(0, 2), lend: placesFor(g, nat, 'lend', 3).some((id) => mostAt(g, nat, id, 'lend') > 0), hold: placesFor(g, nat, 'hold', 1).length > 0,
    goods: (['pp', 'oil', 'sup'] as const).some((good) => { const A = amounts(g, nat, good); return A.length > 0 && !weigh(g, nat, [{ kind: 'goods', good, amt: A[0], months: M.goods.months }], []).stop; }),
  };
}
/** Who comes if the player names nobody: those that could do the most, the larger army first among equals. */
export function guests(g: Game): string[] {
  const all = alliesOf(g).slice(0, T.asked);
  const use = new Map(all.map((n, k) => { const c = couldDo(g, n); return [n, (c.strike.length ? 3 : 0) + (c.land.length || c.shores.length ? 3 : 0) + (c.lend ? 1.5 : 0) + (c.hold ? 1 : 0) + (c.goods ? 0.5 : 0) + (threatsTo(g, n).length ? 1 : 0) - k * 0.4]; }));
  return all.sort((a, b) => use.get(b)! - use.get(a)!).slice(0, M.meeting.seats);
}

/** The places that would lie on the map with these allies at the table: the player's own first, then each of theirs. */
export function plansWith(g: Game, who: string[]): MeetPlan[] {
  const plans: MeetPlan[] = [];
  for (const nat of [g.human!, ...who]) { const p = planOf(g, nat, who); if (p && !plans.some((x) => x.at === p.at)) plans.push(p); }
  return plans;
}
/** What is said where a meeting would sit before an empty map. */
export const NO_PLAN = 'Nobody at this table sees an attack worth making this month, and no line of yours or theirs is in danger.';
/** Calls the meeting: the allies named come (or those that could do the most), and everybody puts a place on the map. */
export function openMeeting(g: Game, named: string[] = []): string | null {
  const no = whyNoMeeting(g);
  if (no) return no;
  const me = g.human!, can = alliesOf(g), asked = named.filter((n) => can.includes(n)).slice(0, M.meeting.seats), who = asked.length ? asked : guests(g), plans = plansWith(g, who);
  if (!plans.length) return NO_PLAN;
  g.nations[me].pc -= M.meeting.pc;
  const B = council(g);
  B.met = g.turn;
  B.meet = { turn: g.turn, who, step: 1, plans, on: 0, swayed: {}, heard: {}, jobs: {}, offers: {} };
  return null;
}
export const meetingNow = (g: Game): WarMeeting | null => (meetingOn(g) && g.council?.meet && g.council.meet.turn === g.turn ? g.council.meet : null);
export function leaveMeeting(g: Game): void { if (g.council) delete g.council.meet; }

/** Puts another place on the map as the player's own plan (he picks it on the map). */
export function putPlan(g: Game, id: number): string | null {
  const m = meetingNow(g), me = g.human!;
  if (!m || m.step !== 1) return 'The talk has moved on.';
  const r = g.regions[id], foe = fieldCtrl(g, r), k = m.plans.findIndex((p) => p.at === id);
  if (k >= 0) { m.on = k; return null; }
  let plan: MeetPlan;
  if (foe === me || m.who.includes(foe)) {
    // (A place of their own: to be held, if an enemy of the player's stands beside it.)
    const near = r.nb.map((j) => fieldCtrl(g, g.regions[j])).find((x) => atWar(g, me, x)), enemy = threatsTo(g, foe).find((x) => x.at === id)?.enemy ?? near;
    if (!enemy || !atWar(g, me, enemy)) return `No enemy stands beside ${at(g, id)}. It needs no holding.`;
    plan = holdPlan(g, me, id, enemy);
  } else if (!atWar(g, me, foe)) return `You are not at war with whoever holds ${at(g, id)}.`;
  else plan = { by: me, at: id, enemy: foe, month: monthOfMine(g, m.who) };
  const mine = m.plans.findIndex((p) => p.by === me);
  if (mine >= 0) { m.plans[mine] = plan; m.on = mine; } else { m.plans.unshift(plan); m.on = 0; }
  return null;
}

// ---- The debate -------------------------------------------------------------------------------------------------------------

/** What a plan does for an ally: ground it could take itself there, weight taken off it, land of its own. */
function likes(g: Game, nat: string, id: number): number {
  const r = g.regions[id], foe = fieldCtrl(g, r), b = blowAt(g, nat, id);
  if (!atWar(g, nat, foe)) return -T.stranger;
  // (A shore of the Pacific its own men could land on.)
  return (b ? worthTo(g, nat, r) * chanceOf(g, nat, b) : shoreNow(g, nat, id) ? worthTo(g, nat, r) * T.isle : 0) + facing(g, nat, foe) * M.relief * T.relief + (r.owner === nat ? worthTo(g, nat, r) * T.home : 0);
}
/** What it does for an ally that a place of their own is held: its own ground, the ground next to it, the enemy's army that is tied there. */
function likesHeld(g: Game, nat: string, plan: MeetPlan): number {
  const r = g.regions[plan.at];
  if (!atWar(g, nat, plan.enemy)) return -T.stranger;
  return (r.ctrl === nat ? worthTo(g, nat, r) * T.stood : 0) + (r.nb.some((j) => g.regions[j].ctrl === nat) ? T.door : 0) + facing(g, nat, plan.enemy) * M.relief * T.relief * 0.5;
}
const gainOf = (g: Game, nat: string, plan: MeetPlan): number => (plan.hold ? likesHeld(g, nat, plan) : likes(g, nat, plan.at));
/** How an ally stands to a plan: for it at nothing or above, against it below. */
export function stanceOn(g: Game, nat: string, plan: MeetPlan, m: WarMeeting | null = meetingNow(g)): number {
  if (plan.by === nat) return T.own;
  const own = m?.plans.find((p) => p.by === nat), R = readingOf(g, nat);
  const mine = own ? Math.min(T.rivalMost, gainOf(g, nat, own) * T.rival) : 0;
  const me = g.human!, b = plan.hold ? null : blowAt(g, me, plan.at);
  // (A plan of the player's that his own staff calls hopeless convinces nobody.)
  const thin = plan.by === me && b && chanceOf(g, me, b) < 0.2 ? T.hopeless : 0;
  return gainOf(g, nat, plan) - mine - thin + (R.loyal - 0.5) * T.loyal - Math.min(T.grudge * 3, mineTo(g, nat)[1] * T.grudge) + (m?.swayed[`${nat}:${plan.at}`] ?? 0);
}

export interface Argument {
  id: string;
  text: string;
  /** Why it counts with this ally, or does not. */
  why: string;
  /** 0 leaves it cold, 1 moves it a little, 2 a lot. */
  force: 0 | 1 | 2;
  /** A promise that goes with it, and is shaken on with the rest. */
  term?: PledgeTerm;
}
/** What the player can still say to an ally for a plan: what is true of the war as that ally sees it, or a promise. The strongest first. */
export function argumentsFor(g: Game, nat: string, plan: MeetPlan): Argument[] {
  const me = g.human!, m = meetingNow(g), R = readingOf(g, nat), r = g.regions[plan.at], P = at(g, plan.at), foe = plan.enemy, F = The(g, foe), F1 = The(g, foe, true), N = The(g, nat, true);
  const out: Argument[] = [], own = m?.plans.find((p) => p.by === nat), face = facing(g, nat, foe), others = (m?.who ?? []).filter((x) => x !== nat);
  if (own && !own.hold && own.at !== plan.at && placesOfMine(g).includes(own.at)) {
    out.push({ id: 'next', text: `"${at(g, own.at)[0].toUpperCase()}${at(g, own.at).slice(1)} is next. You have my word."`, why: `It is what ${The(g, nat)} came for. It becomes a promise of yours.`, force: 2, term: { kind: 'strike', at: own.at, enemy: own.enemy, next: 1, by: g.turn + M.nextIn } });
  }
  if (r.owner === nat && r.owner !== r.ctrl) out.push({ id: 'home', text: `"${P} is yours. I will hand it back."`, why: 'It is its own land. It becomes a promise of yours.', force: 2, term: { kind: 'ground', at: plan.at } });
  const main = brunt(g, nat, foe) >= T.brunt, deep = main && R.fear > T.fear;
  if (plan.hold) {
    const holder = r.ctrl, next = r.nb.find((j) => g.regions[j].ctrl === nat);
    if (holder !== nat) out.push({ id: 'door', text: `"If ${P} falls, ${F} is at your door."`, why: next !== undefined && holder !== nat ? `${at(g, next)[0].toUpperCase()}${at(g, next).slice(1)} lies right behind it.` : face >= T.face ? `The army that takes ${P} turns on it next.` : `${N} is a long way from ${P}.`, force: next !== undefined ? 2 : face >= T.face ? 1 : 0 });
    // (A blow of his own at the same enemy, as a promise: the surest way to take weight off a place.)
    const blow = placesOfMine(g).find((id) => fieldCtrl(g, g.regions[id]) === foe && !g.regions[id].cap);
    if (blow !== undefined && !(m?.offers[nat] ?? []).some((x) => x.kind === 'strike' && x.next)) out.push({ id: 'draw', text: `"I will strike at ${at(g, blow)}, and draw them off."`, why: 'It takes the weight off the place. It becomes a promise of yours.', force: 2, term: { kind: 'strike', at: blow, enemy: foe, next: 1, by: g.turn + M.nextIn } });
    const we = alliesOf(g).concat(me).reduce((s, x) => s + payOf(g, x), 0), they = g.nations[me].atWar.filter((e) => g.nations[e]?.alive).reduce((s, e) => s + payOf(g, e), 0);
    out.push({ id: 'time', text: '"Time is on our side. Hold, and we grow stronger."', why: we > they * 1.1 ? 'Your side builds more than the enemy does.' : `It sees how much ${F} builds.`, force: we > they * 1.1 ? 1 : 0 });
  }
  if (!plan.hold && main && (deep || face >= T.face)) out.push({ id: 'weight', text: `"An attack at ${P} pulls ${F} off your line."`, why: deep ? `${F1} stands on its own land.` : `A good part of ${F}'s army faces it.`, force: deep ? 2 : 1 });
  const pressed = others.find((x) => readingOf(g, x).fear > T.fear && brunt(g, x, foe) >= T.brunt);
  if (pressed && R.fear <= T.fear) out.push({ id: 'pressed', text: `"If ${The(g, pressed)} falls, ${F} turns on you."`, why: `The enemy stands deep in ${The(g, pressed)}'s land.`, force: 1 });
  const b = plan.hold ? null : blowAt(g, me, plan.at);
  if (b && chanceOf(g, me, b) >= 0.6) out.push({ id: 'odds', text: `"My staff is sure of ${P}. We will win there."`, why: 'It likes a battle that is won before it starts.', force: 1 });
  if (r.oil && !plan.hold) out.push({ id: 'oil', text: `"${F1} runs on the oil of ${P}."`, why: 'Every army stops without fuel.', force: 1 });
  // (A place on the way to what it wants itself.)
  if (own && !own.hold && !plan.hold && own.at !== plan.at && own.enemy === foe && r.nb.some((k) => k === own.at || g.regions[k].nb.includes(own.at)))
    out.push({ id: 'road', text: `"From ${P} the road to ${at(g, own.at)} is open."`, why: `${at(g, own.at)[0].toUpperCase()}${at(g, own.at).slice(1)} is what it came for.`, force: 2 });
  if (plan.by === me && !plan.hold) out.push({ id: 'men', text: `"My men go in first. You lose few of yours."`, why: deep ? 'Its men are dying at home already.' : R.corps < T.small ? 'It has few corps, and wants to keep them.' : R.loyal < T.trusty ? 'It likes a war that others fight.' : 'It is not afraid of a fight.', force: !deep && (R.corps < T.small || R.loyal < T.trusty) ? 1 : 0 });
  const with_ = others.find((x) => m && stanceOn(g, x, plan, m) >= 0);
  if (with_) out.push({ id: 'company', text: `"${The(g, with_, true)} is with me already."`, why: 'It does not want to stand alone.', force: 1 });
  const [kept, broken] = mineTo(g, nat);
  if (kept > broken && kept >= 2) out.push({ id: 'word', text: '"I have kept my word to you. Trust me on this."', why: `You kept ${kept} promises to it.`, force: 1 });
  if (!plan.hold && (r.cap || r.vp >= 2)) out.push({ id: 'glory', text: `"The world will remember ${P}."`, why: r.cap ? 'A capital ends wars.' : 'Fame wins no battles.', force: r.cap ? 1 : 0 });
  out.push({ id: 'alone', text: plan.hold ? '"I will stand there alone if I must."' : '"I will go without you if I must."', why: R.loyal >= T.trusty ? 'It does not want to be left out.' : `${N} would not mind.`, force: R.loyal >= T.trusty ? 1 : 0 });
  if (!plan.hold) out.push({ id: 'wait', text: `"If we wait, ${F} digs in."`, why: 'It has heard that one before.', force: 0 });
  const heard = m?.heard[nat] ?? [], left = out.filter((a) => !heard.includes(`${plan.at}:${a.id}`));
  const best = left.filter((a) => a.force > 0).sort((x, y) => y.force - x.force).slice(0, T.cards - 1);
  // (One that leaves it cold always lies among them.)
  return [...best, ...left.filter((a) => !best.includes(a)).sort((x, y) => x.force - y.force)].slice(0, T.cards);
}
const pressesLeft = (m: WarMeeting, nat: string): number => M.meeting.press - (m.heard[nat]?.length ?? 0);

/** Makes a case to an ally for the plan on the table. */
export function argue(g: Game, nat: string, id: string): string | null {
  const m = meetingNow(g);
  if (!m || m.step !== 1 || !m.who.includes(nat)) return 'The talk has moved on.';
  const plan = m.plans[m.on], A = argumentsFor(g, nat, plan).find((x) => x.id === id), key = `${plan.at}:${id}`;
  if (!A || (m.heard[nat] ?? []).includes(key)) return 'It has heard that already.';
  if (pressesLeft(m, nat) <= 0) return `${The(g, nat, true)} has dug in. It will hear no more.`;
  (m.heard[nat] ??= []).push(key);
  const k = `${nat}:${plan.at}`;
  m.swayed[k] = (m.swayed[k] ?? 0) + T.force[A.force];
  if (A.term) (m.offers[nat] ??= []).push(A.term);
  return null;
}

/** The first month everybody who is to strike could do it in: an ally that only holds, lends or pays keeps nobody waiting. */
export function firstMonth(g: Game): number {
  const m = meetingNow(g);
  return Math.max(g.turn + 1, ...(m?.who ?? []).filter((n) => { const k = askOf(g, n, m!.jobs[n] ?? 'none')?.kind; return k === 'strike' || k === 'busy'; }).map((n) => soonest(g, n)));
}

/** Settles on the plan and goes on to who does what. */
export function settle(g: Game, k: number): string | null {
  const m = meetingNow(g);
  if (!m || !m.plans[k]) return 'The talk has moved on.';
  m.on = k; m.step = 2; m.jobs = {};
  const plan = m.plans[k], me = g.human!;
  // (Promises made for another plan fall away with it.)
  for (const nat of m.who) m.offers[nat] = (m.offers[nat] ?? []).filter((x) => x.at !== plan.at || x.kind === 'ground');
  const near = placesOfMine(g);
  if (plan.hold) {
    plan.month = g.turn + 1;
    m.jobs[me] = g.regions[plan.at].ctrl === me ? 'main' : canBring(g, plan.at) > 0 ? 'help' : near.some((id) => fieldCtrl(g, g.regions[id]) === plan.enemy) ? 'pin' : 'none';
  } else {
    plan.month = g.turn + 1;
    m.jobs[me] = near.includes(plan.at) ? 'main' : near.some((id) => fieldCtrl(g, g.regions[id]) === plan.enemy) ? 'pin' : 'none';
  }
  for (const nat of m.who) m.jobs[nat] = firstPart(g, nat);
  if (!plan.hold) plan.month = firstMonth(g);
  return null;
}
/** The part an ally is offered first: the one that does the most for the plan of those it would shake hands on, else the one it comes nearest to. */
function firstPart(g: Game, nat: string): Job {
  const m = meetingNow(g)!, rows = jobsFor(g, nat).filter((j) => j.job !== 'none' && !j.stop && (j.job !== 'main' || m.jobs[g.human!] !== 'main'));
  // (Money or stores are the least of the ways to help: an ally that can stand somewhere is asked for that first.)
  const order: Job[] = ['main', 'help', 'pin', 'hold'], rank = (j: JobRow): number => (j.job === 'help' && askOf(g, nat, 'help')?.kind === 'goods' ? 9 : order.indexOf(j.job));
  const yes = rows.filter((j) => j.sum >= 0).sort((a, b) => rank(a) - rank(b))[0];
  return yes?.job ?? rows.filter((j) => j.sum > -M.price).sort((a, b) => b.sum - a.sum)[0]?.job ?? 'none';
}

// ---- Who does what --------------------------------------------------------------------------------------------------------------

export type Job = 'main' | 'help' | 'pin' | 'hold' | 'none';
/** What an ally would do in a part, as something it can be asked for; null where the part does not exist for it. */
export function askOf(g: Game, nat: string, job: Job): PledgeTerm | null {
  const m = meetingNow(g);
  if (!m || job === 'none') return null;
  const plan = m.plans[m.on], by = plan.hold ? plan.month : Math.max(plan.month, soonest(g, nat)), me = g.human!, holder = g.regions[plan.at].ctrl;
  // (Its own line: the place it holds that this enemy presses most, or the first of its ground beside him.)
  if (job === 'hold') {
    const line = [...threatsTo(g, nat).filter((x) => x.enemy === plan.enemy).map((x) => x.at), ...placesFor(g, nat, 'hold')].find((id) => id !== plan.at && mostAt(g, nat, id, 'hold') > 0);
    return line === undefined || (plan.hold && holder === nat) ? null : { kind: 'hold', at: line, n: stand(g, nat, line), by: g.turn + 1 };
  }
  if (plan.hold) {
    if (job === 'main') return holder === nat && mostAt(g, nat, plan.at, 'hold') > 0 ? { kind: 'hold', at: plan.at, n: stand(g, nat, plan.at), by } : null;
    if (job === 'pin') return landing(g, nat, plan.enemy) ?? shoreBy(g, nat, plan, false) ?? (busyFoes(g, nat).includes(plan.enemy) ? { kind: 'busy', enemy: plan.enemy, by: Math.max(by, soonest(g, nat)) } : null);
    if (holder === nat) return null;
    const n = Math.min(T.lend, mostAt(g, nat, plan.at, 'lend'));
    return n > 0 ? { kind: 'lend', at: plan.at, n, by } : holder === me ? stores(g, nat) : null;
  }
  // (A shore its army cannot march to: it comes from the sea, where its own staff finds the beach. That is the place itself, or help
  // for it, where its staff looks at the same waters; against the same enemy elsewhere it keeps him busy.)
  const sails = blowAt(g, nat, plan.at) ? null : landing(g, nat, plan.enemy), aim = sails ? aimOf(g, nat, plan.enemy) : null;
  const there = !!aim && (aim.id === plan.at || aim.nb.includes(plan.at) || aim.seas.some((s) => g.regions[plan.at].seas.includes(s)));
  // (In the Pacific its staff has a list of shores: the place itself if it is on it, or another of the same enemy's beside it, or far from it.)
  if (job === 'main') return there ? sails : (blowAt(g, nat, plan.at) || !shoreNow(g, nat, plan.at) ? null : shoreAsk(g, plan.at)) ?? { kind: 'strike', at: plan.at, enemy: plan.enemy, by };
  if (job === 'pin') return sails && !there ? sails : shoreBy(g, nat, plan, false) ?? (busyFoes(g, nat).includes(plan.enemy) && !blowAt(g, nat, plan.at) ? { kind: 'busy', enemy: plan.enemy, by } : null);
  // Help: a landing on the same coast, beside whoever attacks the place; an attack beside it, from its own line; else corps for the army that makes the attack; else goods for it.
  if (there) return sails;
  if (blowAt(g, nat, plan.at) && m.jobs[me] === 'main') return { kind: 'strike', at: plan.at, enemy: plan.enemy, by };
  const beside = readingOf(g, nat).blows.filter((b) => b.target.nb.includes(plan.at) && fieldCtrl(g, b.target) === plan.enemy).sort((a, b) => b.odds - a.odds)[0];
  if (beside && chanceOf(g, nat, beside) > 0) return { kind: 'strike', at: beside.target.id, enemy: plan.enemy, by };
  const isle = shoreBy(g, nat, plan, true);
  if (isle) return isle;
  if (m.jobs[me] === 'main') {
    const from = armiesNear(g, plan.at);
    for (const id of from) { const n = Math.min(T.lend, mostAt(g, nat, id, 'lend')); if (n > 0) return { kind: 'lend', at: id, n, by: Math.max(g.turn + 1, by - 1) }; }
    return stores(g, nat);
  }
  return null;
}
/** The corps an ally is asked to keep at a place: one more than stand there, two at the least, and no more than can be there. */
const stand = (g: Game, nat: string, id: number): number => Math.min(mostAt(g, nat, id, 'hold'), Math.max(2, g.regions[id].units.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort').length + 1));
/** Money or stores it could send the player instead: about half of what it can spare. */
function stores(g: Game, nat: string): PledgeTerm | null {
  for (const good of ['pp', 'sup', 'oil'] as const) {
    const A = amounts(g, nat, good), amt = A[Math.floor((A.length - 1) / 2)];
    if (amt === undefined) continue;
    const x: PledgeTerm = { kind: 'goods', good, amt, months: M.goods.months };
    if (!weigh(g, nat, [x], []).stop) return x;
  }
  return null;
}
/** Where the player's armies stand that could make an attack on a place: beside it, or on a quay with its troops, the largest first. */
function armiesNear(g: Game, id: number): number[] {
  const me = g.human!, mine = (k: number): number => g.regions[k].units.filter((c) => c.nat === me && !c.dead && c.kind !== 'fort').length;
  const by = g.regions[id].nb.filter((k) => mine(k) > 0).sort((a, b) => mine(b) - mine(a) || a - b);
  if (by.length) return by;
  return g.regions.filter((r) => r.port && r.seas.some((s) => g.regions[id].seas.includes(s)) && mine(r.id) >= 2).sort((a, b) => mine(b.id) - mine(a.id) || a.id - b.id).map((r) => r.id).slice(0, 3);
}

/** The player's own part, as what he promises every ally that shakes hands. */
export function partOfMine(g: Game): PledgeTerm | null {
  const m = meetingNow(g);
  if (!m) return null;
  const plan = m.plans[m.on], job = m.jobs[g.human!] ?? 'none';
  if (job === 'none' || job === 'hold') return null;
  // (His own place needs no promise that he stands there; a friend's does: so many corps, by the month after next at the latest.)
  if (plan.hold && job === 'main') return null;
  if (plan.hold && job === 'help') { const n = Math.min(T.lend, canBring(g, plan.at)); return n > 0 ? { kind: 'lend', at: plan.at, n, by: plan.month } : null; }
  return job === 'main' || job === 'help' ? { kind: 'strike', at: plan.at, enemy: plan.enemy, by: plan.month } : { kind: 'busy', enemy: plan.enemy, by: Math.max(plan.month, plan.hold ? g.turn + 2 : 0) };
}
/** All that lies on the scale for an ally: the player's part, and what he has added for it. */
export const offersTo = (g: Game, nat: string): PledgeTerm[] => { const m = meetingNow(g), p = partOfMine(g); return m ? [...(p ? [p] : []), ...(m.offers[nat] ?? [])] : []; };
/** What the talk is worth in a bargain: a plan it does not like is dearer, one it was talked round to a little cheaper. */
export function swayOf(g: Game, nat: string): number {
  const m = meetingNow(g);
  if (!m) return 0;
  const plan = m.plans[m.on], s = stanceOn(g, nat, plan, m), talked = m.swayed[`${nat}:${plan.at}`] ?? 0;
  return clamp((s < 0 ? s * T.dislike : 0) + talked * T.talked, -T.most, T.most);
}

export interface JobRow { job: Job; words: string; stop: string | null; sum: number }
/** Every part an ally could play, what it would do in it, and why not. */
export function jobsFor(g: Game, nat: string): JobRow[] {
  const m = meetingNow(g);
  if (!m) return [];
  // (Four at the most: an ally that stands on no front of its own is not told so twice.)
  const plan = m.plans[m.on], holder = g.regions[plan.at].ctrl === nat, able = (job: Job): boolean => { const x = askOf(g, nat, job); return !!x && !weigh(g, nat, [x], []).stop; };
  const third: Job = !able('pin') && askOf(g, nat, 'hold') ? 'hold' : 'pin';
  return (plan.hold ? (holder ? ['main', 'pin', 'none'] : ['help', 'pin', 'hold', 'none'].filter((j) => j !== 'hold' || !!askOf(g, nat, 'hold'))) as Job[] : ['main', 'help', third, 'none'] as Job[]).map((job): JobRow => {
    if (job === 'none') return { job, words: 'Stays out of it', stop: null, sum: 0 };
    const x = askOf(g, nat, job);
    if (!x) return { job, words: '', stop: job === 'pin' ? `No army of its own stands against ${The(g, plan.enemy)} elsewhere.` : plan.hold && job === 'main' ? 'It has no troops near enough to stand there.' : 'It has nothing near enough to help with.', sum: -99 };
    const w = weigh(g, nat, [x], offersTo(g, nat), { sway: swayOf(g, nat) });
    return { job, words: termWords(g, x), stop: w.stop, sum: w.sum };
  });
}

export function giveJob(g: Game, nat: string, job: Job): string | null {
  const m = meetingNow(g);
  if (!m || m.step === 1 || (nat !== g.human && !m.who.includes(nat))) return 'The talk has moved on.';
  if (nat !== g.human && job !== 'none') { const j = jobsFor(g, nat).find((x) => x.job === job); if (!j || j.stop) return j?.stop ?? 'It cannot do that.'; }
  // (One country makes the main attack; whoever had it helps.)
  if (job === 'main' && !m.plans[m.on].hold) for (const k of Object.keys(m.jobs)) if (m.jobs[k] === 'main' && k !== nat) m.jobs[k] = k === g.human ? 'pin' : 'help';
  m.jobs[nat] = job;
  for (const k of m.who) if (m.jobs[k] !== 'none' && !askOf(g, k, m.jobs[k])) m.jobs[k] = 'none';
  if (!m.plans[m.on].hold) m.plans[m.on].month = Math.max(m.plans[m.on].month, firstMonth(g));
  return null;
}

const sameTerm = (a: PledgeTerm, b: PledgeTerm): boolean => a.kind === b.kind && a.at === b.at && a.good === b.good && !!a.next === !!b.next;
/** Adds something to the scale for an ally, changes how much, or takes it off. */
export function addOffer(g: Game, nat: string, x: PledgeTerm): string | null {
  const m = meetingNow(g);
  if (!m || !m.who.includes(nat)) return 'The talk has moved on.';
  const L = (m.offers[nat] ??= []), k = L.findIndex((y) => sameTerm(x, y));
  if (k >= 0 && L[k].amt === x.amt && !!L[k].then === !!x.then) L.splice(k, 1);
  else if (k >= 0) L[k] = x;
  else L.push(x);
  return null;
}
/** Pays goods once the ally has done its part, or up front. */
export function payLater(g: Game, nat: string, later: boolean): void {
  for (const x of meetingNow(g)?.offers[nat] ?? []) if (x.kind === 'goods') { if (later) x.then = 1; else delete x.then; }
}
/** The months the plan can be set for: the first everybody who strikes can make, and those after. */
export const monthsNow = (g: Game): number[] => Array.from({ length: M.ahead }, (_, i) => firstMonth(g) + i);
export function planMonth(g: Game, turn: number): string | null {
  const m = meetingNow(g);
  if (!m) return 'The talk has moved on.';
  if (m.plans[m.on].hold) return 'A place is held from now on.';
  if (!monthsNow(g).includes(turn)) return 'That month is too far off, or too soon.';
  m.plans[m.on].month = turn;
  return null;
}

/** An ally's answer to the part it was given, with all that lies on the scale. Null where it has none. */
export function standsAt(g: Game, nat: string): Answer | null {
  const m = meetingNow(g), x = m ? askOf(g, nat, m.jobs[nat] ?? 'none') : null;
  return m && x ? answer(g, nat, [x], offersTo(g, nat), swayOf(g, nat)) : null;
}
export const ready = (g: Game): string[] => (meetingNow(g)?.who ?? []).filter((n) => standsAt(g, n)?.yes);
/** Why the plan cannot be read out yet, or null. */
export function whyNoHands(g: Game): string | null {
  const m = meetingNow(g);
  if (!m) return 'The talk has moved on.';
  if (!ready(g).length) return 'Nobody at the table will shake on this yet.';
  // (A friend's place is held with that friend or not at all.)
  const plan = m.plans[m.on], holder = g.regions[plan.at].ctrl;
  if (plan.hold && m.who.includes(holder) && !ready(g).includes(holder)) return `${The(g, holder, true)} must agree to stand there first.`;
  return null;
}
export function toHandshake(g: Game): string | null {
  const why = whyNoHands(g);
  if (!why) meetingNow(g)!.step = 3;
  return why;
}
export function backToParts(g: Game): void { const m = meetingNow(g); if (m) m.step = m.step === 3 ? 2 : 1; }

/** Shakes hands with every ally that is ready. Returns who did. The meeting is over. */
export function shakeAll(g: Game): string[] {
  const m = meetingNow(g);
  if (!m) return [];
  const done: string[] = [];
  for (const nat of ready(g)) if (shake(g, nat, [askOf(g, nat, m.jobs[nat])!], offersTo(g, nat), swayOf(g, nat)) !== null) done.push(nat);
  leaveMeeting(g);
  return done;
}

// ---- What the screens say ------------------------------------------------------------------------------------------------------

/** The plan's cover name, dealt from the war's seed and the month. */
export const coverName = (g: Game, plan: MeetPlan): string => T.names[(hashString(`${g.seed}:${plan.at}:${g.turn}`) >>> 0) % T.names.length];

/** What an ally came for, and what it is afraid of, in a line each. */
export function wantsOf(g: Game, nat: string): { wants: string; fears: string } {
  const R = readingOf(g, nat), n = g.nations[nat], danger = threatsTo(g, nat)[0], foe = n.atWar.filter((e) => g.nations[e]?.alive).sort((a, b) => brunt(g, nat, b) - brunt(g, nat, a))[0];
  const cap = n.capital !== undefined && n.capital >= 0 ? at(g, n.capital) : The(g, nat);
  const shore = R.fear > T.fear ? null : shoreOf(g, nat), own = meetingNow(g)?.plans.find((p) => p.by === nat);
  const wants = shore && own?.at === shore.id ? `A landing at ${at(g, shore.id)}` : R.fear > T.fear ? `${foe ? The(g, foe, true) : 'The enemy'} off its own land` : R.wish && wouldStrike(g, nat).includes(R.wish.target.id) ? `${at(g, R.wish.target.id)[0].toUpperCase()}${at(g, R.wish.target.id).slice(1)}, in its own hands` : danger ? `To keep ${at(g, danger.at)}` : 'To hold what it has, and build up';
  const fears = R.fear > T.fear ? `${foe ? The(g, foe, true) : 'The enemy'} at the gates of ${cap}` : R.corps < T.small ? 'Losing the few corps it has' : R.loyal < 0.35 ? 'Dying for somebody else\'s war' : 'Heavy losses for little ground';
  return { wants, fears };
}
/** What would turn an ally that is against the plan: the one argument that does it, or two together. */
export function turnsRound(g: Game, nat: string, plan: MeetPlan): string | null {
  const m = meetingNow(g), s = stanceOn(g, nat, plan);
  if (s >= 0 || !m) return null;
  const left = pressesLeft(m, nat), A = argumentsFor(g, nat, plan).filter((a) => a.force > 0);
  const need = -s, one = A.find((a) => T.force[a.force] >= need);
  if (left <= 0 || !A.length) return 'It has dug in. It will ask a higher price.';
  if (one) return one.id === 'next' ? `Would come round for ${at(g, one.term!.at!)}` : one.id === 'home' ? 'Would come round for its own land' : 'One good argument would do it';
  return left >= 2 && A.length >= 2 && T.force[A[0].force] + T.force[A[1].force] >= need ? 'Would come round, but not with one argument' : 'Too far off to come round. It will ask a higher price.';
}
export const pressLeft = (g: Game, nat: string): number => { const m = meetingNow(g); return m ? pressesLeft(m, nat) : 0; };
export { offerWorth, sweeteners, trustIn, wordOf, openPledges };
