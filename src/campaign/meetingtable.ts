// The war meeting (release 2, behind g.flags.warmeeting): the player calls his allies together, debates where to strike next,
// gives every country its part, and shakes hands. Brian, 25 December 2026: "host a meeting with your allies", "you can debate
// how you want to attack and fight and who will do what".
//
// Three steps, one after another. (1) Every country puts a place on the map. An ally is for a plan or against it by what the
// plan does for it, measured against the plan it came with; the player may argue twice with each, with facts of the war as
// that ally sees them, or with a promise. (2) Each ally gets a part: the main attack, help beside it, keeping the enemy busy
// elsewhere, or none. What it gives and gets lies on a scale (meeting.ts `weigh`), and the player adds to it until it will
// shake hands, or goes without it. (3) The whole plan is read out, with how far each promise can be trusted, and shaken on:
// from there on it is a bargain like any other (meeting.ts).
//
// It is held about twice a year and costs a little political capital, so that it stays an occasion and no monthly chore.

import data from '../../data/campaign/meeting.json';
import type { Game, MeetPlan, PledgeTerm, WarMeeting } from './types';
import { atWar, placeName, theName } from './game';
import { fieldCtrl } from './siege';
import { hashString } from '../core/rng';
import {
  alliesOf, answer, brunt, busyFoes, chanceOf, council, facing, mineTo, monthName, monthsFor, mostAt, offerWorth, placesFor, placesOfMine, readingOf,
  shake, soonest, sweeteners, termWords, trustIn, weigh, wordOf, worthTo, blowAt, type Answer,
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
/** The place a country would strike at next: an ally's own wish; the player's best chance. */
function planOf(g: Game, nat: string): MeetPlan | null {
  if (nat === g.human) {
    // (The one of his that does the most for those at the table, with a fair chance.)
    const who = alliesOf(g).slice(0, M.meeting.seats);
    let best: { id: number; v: number } | null = null;
    for (const id of placesOfMine(g)) {
      const r = g.regions[id], b = blowAt(g, nat, id);
      const v = (worthTo(g, nat, r) + who.reduce((s, x) => s + likes(g, x, id), 0) * 0.5) * (b ? 0.4 + 0.6 * chanceOf(g, nat, b) : 0.45) * (r.cap && !b ? 0.3 : 1);
      if (!best || v > best.v + 1e-9) best = { id, v };
    }
    return best ? { by: nat, at: best.id, enemy: fieldCtrl(g, g.regions[best.id]), month: monthOfMine(g, who) } : null;
  }
  const w = readingOf(g, nat).wish;
  const id = w?.target.id ?? placesFor(g, nat, 'strike', 1)[0];
  return id === undefined ? null : { by: nat, at: id, enemy: fieldCtrl(g, g.regions[id]), month: soonest(g, nat) };
}

/** Calls the meeting: the largest allies come, and everybody puts a place on the map. */
export function openMeeting(g: Game): string | null {
  const no = whyNoMeeting(g);
  if (no) return no;
  const me = g.human!, who = alliesOf(g).slice(0, M.meeting.seats), plans: MeetPlan[] = [];
  for (const nat of [me, ...who]) { const p = planOf(g, nat); if (p && !plans.some((x) => x.at === p.at)) plans.push(p); }
  if (!plans.length) return 'Neither you nor your allies have an enemy within reach. There is nothing to plan yet.';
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
  const foe = fieldCtrl(g, g.regions[id]);
  if (!atWar(g, me, foe)) return `You are not at war with whoever holds ${at(g, id)}.`;
  const k = m.plans.findIndex((p) => p.at === id);
  if (k >= 0) { m.on = k; return null; }
  const mine = m.plans.findIndex((p) => p.by === me), plan = { by: me, at: id, enemy: foe, month: monthOfMine(g, m.who) };
  if (mine >= 0) { m.plans[mine] = plan; m.on = mine; } else { m.plans.unshift(plan); m.on = 0; }
  return null;
}

// ---- The debate -------------------------------------------------------------------------------------------------------------

/** What a plan does for an ally: ground it could take itself there, weight taken off it, land of its own. */
function likes(g: Game, nat: string, id: number): number {
  const r = g.regions[id], foe = fieldCtrl(g, r), b = blowAt(g, nat, id);
  if (!atWar(g, nat, foe)) return -T.stranger;
  return (b ? worthTo(g, nat, r) * chanceOf(g, nat, b) : 0) + facing(g, nat, foe) * M.relief * T.relief + (r.owner === nat ? worthTo(g, nat, r) * T.home : 0);
}
/** How an ally stands to a plan: for it at nothing or above, against it below. */
export function stanceOn(g: Game, nat: string, plan: MeetPlan, m: WarMeeting | null = meetingNow(g)): number {
  if (plan.by === nat) return T.own;
  const own = m?.plans.find((p) => p.by === nat), R = readingOf(g, nat);
  const mine = own ? Math.min(T.rivalMost, likes(g, nat, own.at) * T.rival) : 0;
  const me = g.human!, b = blowAt(g, me, plan.at);
  // (A plan of the player's that his own staff calls hopeless convinces nobody.)
  const thin = plan.by === me && b && chanceOf(g, me, b) < 0.2 ? T.hopeless : 0;
  return likes(g, nat, plan.at) - mine - thin + (R.loyal - 0.5) * T.loyal - Math.min(T.grudge * 3, mineTo(g, nat)[1] * T.grudge) + (m?.swayed[`${nat}:${plan.at}`] ?? 0);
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
  if (own && own.at !== plan.at && placesOfMine(g).includes(own.at)) {
    out.push({ id: 'next', text: `"${at(g, own.at)[0].toUpperCase()}${at(g, own.at).slice(1)} is next. You have my word."`, why: `It is what ${The(g, nat)} came for. It becomes a promise of yours.`, force: 2, term: { kind: 'strike', at: own.at, enemy: own.enemy, next: 1, by: g.turn + M.nextIn } });
  }
  if (r.owner === nat && r.owner !== r.ctrl) out.push({ id: 'home', text: `"${P} is yours. I will hand it back."`, why: 'It is its own land. It becomes a promise of yours.', force: 2, term: { kind: 'ground', at: plan.at } });
  const main = brunt(g, nat, foe) >= T.brunt, deep = main && R.fear > T.fear;
  if (main && (deep || face >= T.face)) out.push({ id: 'weight', text: `"An attack at ${P} pulls ${F} off your line."`, why: deep ? `${F1} stands on its own land.` : `A good part of ${F}'s army faces it.`, force: deep ? 2 : 1 });
  const pressed = others.find((x) => readingOf(g, x).fear > T.fear && brunt(g, x, foe) >= T.brunt);
  if (pressed && R.fear <= T.fear) out.push({ id: 'pressed', text: `"If ${The(g, pressed)} falls, ${F} turns on you."`, why: `The enemy stands deep in ${The(g, pressed)}'s land.`, force: 1 });
  const b = blowAt(g, me, plan.at);
  if (b && chanceOf(g, me, b) >= 0.6) out.push({ id: 'odds', text: `"My staff is sure of ${P}. We will win there."`, why: 'It likes a battle that is won before it starts.', force: 1 });
  if (r.oil) out.push({ id: 'oil', text: `"${F1} runs on the oil of ${P}."`, why: 'Every army stops without fuel.', force: 1 });
  // (A place on the way to what it wants itself.)
  if (own && own.at !== plan.at && own.enemy === foe && r.nb.some((k) => k === own.at || g.regions[k].nb.includes(own.at)))
    out.push({ id: 'road', text: `"From ${P} the road to ${at(g, own.at)} is open."`, why: `${at(g, own.at)[0].toUpperCase()}${at(g, own.at).slice(1)} is what it came for.`, force: 2 });
  if (plan.by === me) out.push({ id: 'men', text: `"My men go in first. You lose few of yours."`, why: deep ? 'Its men are dying at home already.' : R.corps < T.small ? 'It has few corps, and wants to keep them.' : R.loyal < T.trusty ? 'It likes a war that others fight.' : 'It is not afraid of a fight.', force: !deep && (R.corps < T.small || R.loyal < T.trusty) ? 1 : 0 });
  const with_ = others.find((x) => m && stanceOn(g, x, plan, m) >= 0);
  if (with_) out.push({ id: 'company', text: `"${The(g, with_, true)} is with me already."`, why: 'It does not want to stand alone.', force: 1 });
  const [kept, broken] = mineTo(g, nat);
  if (kept > broken && kept >= 2) out.push({ id: 'word', text: '"I have kept my word to you. Trust me on this."', why: `You kept ${kept} promises to it.`, force: 1 });
  if (r.cap || r.vp >= 2) out.push({ id: 'glory', text: `"The world will remember ${P}."`, why: r.cap ? 'A capital ends wars.' : 'Fame wins no battles.', force: r.cap ? 1 : 0 });
  out.push({ id: 'alone', text: '"I will go without you if I must."', why: R.loyal >= T.trusty ? 'It does not want to be left out.' : `${N} would not mind.`, force: R.loyal >= T.trusty ? 1 : 0 });
  out.push({ id: 'wait', text: `"If we wait, ${F} digs in."`, why: 'It has heard that one before.', force: 0 });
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

/** Settles on the plan and goes on to who does what. */
export function settle(g: Game, k: number): string | null {
  const m = meetingNow(g);
  if (!m || !m.plans[k]) return 'The talk has moved on.';
  m.on = k; m.step = 2; m.jobs = {};
  const plan = m.plans[k], me = g.human!;
  // (Promises made for another plan fall away with it.)
  for (const nat of m.who) m.offers[nat] = (m.offers[nat] ?? []).filter((x) => x.at !== plan.at || x.kind === 'ground');
  plan.month = Math.max(...m.who.map((n) => soonest(g, n)));
  m.jobs[me] = placesOfMine(g).includes(plan.at) ? 'main' : placesOfMine(g).some((id) => fieldCtrl(g, g.regions[id]) === plan.enemy) ? 'pin' : 'none';
  for (const nat of m.who) {
    const best = jobsFor(g, nat).filter((j) => j.job !== 'none' && !j.stop && (j.job !== 'main' || m.jobs[me] !== 'main') && (j.sum >= 0 || askOf(g, nat, j.job)?.kind !== 'goods')).sort((a, b) => b.sum - a.sum)[0];
    m.jobs[nat] = best?.job ?? 'none';
  }
  return null;
}

// ---- Who does what --------------------------------------------------------------------------------------------------------------

export type Job = 'main' | 'help' | 'pin' | 'none';
/** What an ally would do in a part, as something it can be asked for; null where the part does not exist for it. */
export function askOf(g: Game, nat: string, job: Job): PledgeTerm | null {
  const m = meetingNow(g);
  if (!m || job === 'none') return null;
  const plan = m.plans[m.on], by = plan.month, me = g.human!;
  if (job === 'main') return { kind: 'strike', at: plan.at, enemy: plan.enemy, by };
  if (job === 'pin') return busyFoes(g, nat).includes(plan.enemy) && !blowAt(g, nat, plan.at) ? { kind: 'busy', enemy: plan.enemy, by } : null;
  // Help: an attack beside the place, from its own line; else corps for the army that makes the attack; else goods for it.
  if (blowAt(g, nat, plan.at) && m.jobs[me] === 'main') return { kind: 'strike', at: plan.at, enemy: plan.enemy, by };
  const beside = readingOf(g, nat).blows.filter((b) => b.target.nb.includes(plan.at) && fieldCtrl(g, b.target) === plan.enemy).sort((a, b) => b.odds - a.odds)[0];
  if (beside && chanceOf(g, nat, beside) > 0) return { kind: 'strike', at: beside.target.id, enemy: plan.enemy, by };
  if (m.jobs[me] === 'main') {
    const from = armiesNear(g, plan.at);
    for (const id of from) { const n = Math.min(T.lend, mostAt(g, nat, id, 'lend')); if (n > 0) return { kind: 'lend', at: id, n, by: Math.max(g.turn + 1, by - 1) }; }
    for (const good of ['pp', 'sup', 'oil'] as const) for (const amt of [10, 5]) { const x: PledgeTerm = { kind: 'goods', good, amt, months: M.goods.months }; if (!weigh(g, nat, [x], []).stop) return x; }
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
  if (job === 'none') return null;
  return job === 'main' || job === 'help' ? { kind: 'strike', at: plan.at, enemy: plan.enemy, by: plan.month } : { kind: 'busy', enemy: plan.enemy, by: plan.month };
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
  return (['main', 'help', 'pin', 'none'] as Job[]).map((job): JobRow => {
    if (job === 'none') return { job, words: 'Stays out of it', stop: null, sum: 0 };
    const x = askOf(g, nat, job);
    if (!x) return { job, words: '', stop: job === 'pin' ? `No army of its own stands against ${The(g, m.plans[m.on].enemy)} elsewhere.` : 'It has nothing near enough to help with.', sum: -99 };
    const w = weigh(g, nat, [x], offersTo(g, nat), { sway: swayOf(g, nat) });
    return { job, words: termWords(g, x), stop: w.stop, sum: w.sum };
  });
}

export function giveJob(g: Game, nat: string, job: Job): string | null {
  const m = meetingNow(g);
  if (!m || m.step === 1 || (nat !== g.human && !m.who.includes(nat))) return 'The talk has moved on.';
  if (nat !== g.human && job !== 'none') { const j = jobsFor(g, nat).find((x) => x.job === job); if (!j || j.stop) return j?.stop ?? 'It cannot do that.'; }
  // (One country makes the main attack; whoever had it helps.)
  if (job === 'main') for (const k of Object.keys(m.jobs)) if (m.jobs[k] === 'main' && k !== nat) m.jobs[k] = k === g.human ? 'pin' : 'help';
  m.jobs[nat] = job;
  for (const k of m.who) if (m.jobs[k] !== 'none' && !askOf(g, k, m.jobs[k])) m.jobs[k] = 'none';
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
export function planMonth(g: Game, turn: number): string | null {
  const m = meetingNow(g);
  if (!m) return 'The talk has moved on.';
  if (!m.who.some((n) => monthsFor(g, n).includes(turn))) return 'That month is too far off, or too soon.';
  m.plans[m.on].month = Math.max(turn, ...m.who.filter((n) => m.jobs[n] !== 'none').map((n) => soonest(g, n)));
  return null;
}

/** An ally's answer to the part it was given, with all that lies on the scale. Null where it has none. */
export function standsAt(g: Game, nat: string): Answer | null {
  const m = meetingNow(g), x = m ? askOf(g, nat, m.jobs[nat] ?? 'none') : null;
  return m && x ? answer(g, nat, [x], offersTo(g, nat), swayOf(g, nat)) : null;
}
export const ready = (g: Game): string[] => (meetingNow(g)?.who ?? []).filter((n) => standsAt(g, n)?.yes);
export function toHandshake(g: Game): string | null {
  const m = meetingNow(g);
  if (!m) return 'The talk has moved on.';
  if (!ready(g).length) return 'Nobody at the table will shake on this yet.';
  m.step = 3;
  return null;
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
  const R = readingOf(g, nat), n = g.nations[nat], foe = n.atWar.filter((e) => g.nations[e]?.alive).sort((a, b) => brunt(g, nat, b) - brunt(g, nat, a))[0];
  const cap = n.capital !== undefined && n.capital >= 0 ? at(g, n.capital) : The(g, nat);
  const wants = R.fear > T.fear ? `${foe ? The(g, foe, true) : 'The enemy'} off its own land` : R.wish ? `${at(g, R.wish.target.id)[0].toUpperCase()}${at(g, R.wish.target.id).slice(1)}, in its own hands` : 'To hold what it has, and build up';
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
