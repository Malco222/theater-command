/**
 * NEXT ARMY (Version 82; the design director's ruling 88, on Brian's ask of 2026-11-16: "you need a way to cycle
 * through your units that have moves left that you haven't used yet so you dont miss them").
 *
 * The round is every army of the player's that he may order and that still has a move. An army here is a province:
 * his corps in the field there. The untouched come first and those at the front before those in the rear, then the
 * nearest, and each is visited once a round.
 *
 * Left out of the round: a corps on a kept march, a corps ordered to dig in, an engineer corps with work in hand, a
 * fortress, a garrison inside a town's walls, a corps away on leave, and a corps told to STAND THIS MONTH. That last
 * is the one small order that lets a round end: it lasts until the next month opens, and a second press takes it back.
 *
 * It is the player's own book-keeping and nothing more: no rule reads it and no computer country uses it, so no war
 * that nobody plays can move. It is kept with the saved game in one flag for each corps:
 *   stood:ID            the month it was told to stand and where, as MONTH * 100000 + the region's id + 1
 *
 * HOLD THIS LINE (release 2; Brian, 16 December 2026: the campaign "very choppy, clunky"; the plan he said "yes to all"
 * to: "'Hold this line' orders that last. Armies you've posted stay posted and stop asking for orders every month").
 * The same small order without the month in it: an army told to hold stays out of the round until he gives it another
 * order (a march, work for its engineers, a train or a ship: anything that takes it from the province), or takes the
 * order back. One thing ends it for him: an army posted where no enemy stood next door asks for orders again in the
 * month the enemy comes there, and the list says why. An army told to hold beside the enemy holds beside the enemy.
 * It is book-keeping as STAND THIS MONTH is, with its own flag for each corps and its own flag for the month it woke:
 *   held:ID             where it was told to hold, and whether the enemy was next door: (the region's id + 1) * 2 + 1 or 0
 *   woke:ID             the month the enemy came next door and where, as MONTH * 100000 + the region's id + 1
 * And the order to gather at a harbour for a landing (seareserves.ts), which keeps the staff from sending the corps on:
 *   camp:ID             the month it is there and where, as MONTH * 100000 + the region's id + 1
 *
 * An army that hides and waits for a storm (release 2, stormwait.ts) has its order too, and is left out of the round.
 *
 * The two numbers (ruling 88(c) as amended by ruling 101(e)): the round is every army with a move, but the count that
 * keeps NEXT ARMY bright and holds the light from END THE MONTH is only the armies at the front not yet touched, and
 * any army raised this month that has had no order. The rear is a second, quieter number: the other armies not yet
 * touched. Tab visits them after the front, and they never keep END THE MONTH dark. A country at peace opens with
 * END THE MONTH lit. (An army that has marched part of its month stays in the round while it can still go somewhere,
 * after all the untouched, and is in neither number: it has had an order.)
 *
 * What an interface calls:
 *   armyRound(g)             the armies still wanting an order, in the round's order
 *   roundCount(g)            the two numbers beside NEXT ARMY: bright (it holds the light) and quiet (the rear's)
 *   nextArmy(g, seen, from)  the army to show next, given those already visited this round and where the eye is
 *   standArmy(g, reg, on)    STAND THIS MONTH for the army in that province, or taking it back
 *   armyStands(g, reg)       'all', 'some' or 'none' of the army there is standing this month (null: nothing to stand)
 *   frontIdle(g)             the armies at the front that have not moved at all and have no orders (the question)
 *   settleStands(g)          as the player's month opens: last month's marks are forgotten, and a line the enemy has reached wakes
 *   holdArmy(g, reg, on)     HOLD THIS LINE for the army in that province, or taking it back
 *   armyHolds(g, reg)        'all', 'some' or 'none' of the army there holds its line (null: nothing that could)
 *   wokenArmies(g)           the armies whose line the enemy reached this month and that still wait for an order
 *   rearToPost(g)            the armies in the rear that could be told to hold and are not holding yet
 *   heldArmies(g)            the armies that hold their line
 *   holdRear(g)              HOLD THIS LINE for every army in the rear at one press (the armies it posted)
 *   releaseHolds(g)          every order to hold taken back at one press (the armies it freed)
 */
import { atWar } from './game';
import { sightOf } from './intel';
import { lookAt } from './look';
import { marchOf } from './marches';
import { seatHook } from './musterhooks';
import { fieldCtrl } from './siege';
import { waitsForStorm } from './stormwait';
import { canOrder, humanUp, onEve } from './turn';
import type { Corps, Game } from './types';

const key = (id: number): string => `stood:${id}`;
const stamp = (g: Game, c: Corps): number => g.turn * 100000 + c.reg + 1;

/** True for a corps told to stand this month, while it is still where it was told. */
export const standsThisMonth = (g: Game, c: Corps): boolean => g.flags[key(c.id)] === stamp(g, c);

const heldKey = (id: number): string => `held:${id}`;
const wokeKey = (id: number): string => `woke:${id}`;
/** The mark beside an order to hold that was given because nothing was worth doing there (openground.ts, the playtest of 24 December 2026, find 10): it goes with the order. */
export const lullKey = (id: number): string => `lull:${id}`;

/** True for a corps told to hold its line, while it is still where it was told and has no other standing order. */
export const holdsLine = (g: Game, c: Corps): boolean => {
  const v = g.flags[heldKey(c.id)];
  return v !== undefined && v >> 1 === c.reg + 1 && !c.job && marchOf(g, c) < 0;
};

/** The same, where the order is his own: not one that was given only because nothing was worth doing there (lullKey). */
export const postedByHim = (g: Game, c: Corps): boolean => holdsLine(g, c) && g.flags[lullKey(c.id)] >> 1 !== c.reg + 1;

/**
 * The war as it would stand with every order to hold taken back; the war itself where none stands. For readings alone: a
 * front his armies hold for want of anything better is a front that stands still, and no army has left it. (The campaign
 * playtest of 25 December 2026: one press on HOLD, and the list no longer named the way round a front that had stood
 * still for months, for the armies it told to hold no longer waited for orders.)
 */
export function unheld(g: Game): Game {
  const held = g.corps.filter((c) => !c.dead && c.nat === g.human && holdsLine(g, c));
  if (!held.length) return g;
  const flags = { ...g.flags };
  for (const c of held) { delete flags[heldKey(c.id)]; delete flags[lullKey(c.id)]; }
  return { ...g, flags };
}

/** A corps the player could tell to hold its line: his to order, in the field, with no standing order of another kind. A spent month is no bar: he marches it to its post and tells it to hold there. */
const couldHold = (g: Game, c: Corps): boolean => canOrder(g, c) && c.kind !== 'fort' && c.town === undefined && !c.job && marchOf(g, c) < 0;

/** A corps that has neither moved nor fought this month. */
const fresh = (c: Corps): boolean => c.ap >= c.apMax && !c.fought;

/** A corps the player could still tell to stand: his to order, in the field, with a move left, and no standing order of another kind. */
function couldStand(g: Game, c: Corps): boolean {
  const L = lookAt(g);
  return L ? L.onceOf(c, 'stand', () => standNow(g, c)) : standNow(g, c);
}
function standNow(g: Game, c: Corps): boolean {
  if (!canOrder(g, c) || c.kind === 'fort' || c.town !== undefined || c.ap <= 0) return false;
  if (c.digs || c.job || marchOf(g, c) >= 0) return false;
  // (Until 26 December 2026 this asked, of a corps that had marched part of its month, whether its reach held any place: it
  // always holds the one it stands in, so the answer was always yes, and the reach was worked out for nothing.)
  return true;
}

/** A corps of the player's that still wants an order this month. */
export const wantsOrder = (g: Game, c: Corps): boolean => couldStand(g, c) && !standsThisMonth(g, c) && !holdsLine(g, c) && !waitsForStorm(g, c);

/**
 * True where the army there stands beside the enemy: the province, or one next door, is held by a country the player
 * is at war with (his army round an enemy town stands in the enemy's own province), or an enemy army he can see
 * stands in one of them. The second is a siege seen from the other side: while a town of his own holds out, the
 * ground round it keeps its own side's colour with the enemy's army on it. And the same the other way about (the campaign
 * playtest of 24 December 2026, on round five): next door to an enemy town that his own side stands round is no front.
 * Germany, November 1941: 33 of 73 corps stood beside Lwow, Minsk and Kiev with the war gone on past them, counted
 * neither at the front nor in the rear, while one corps at Mogilev faced sixteen.
 */
export function atFront(g: Game, reg: number): boolean {
  const me = g.human;
  if (!me) return false;
  const near = [reg, ...g.regions[reg].nb];
  if (near.some((j) => { const r = g.regions[j]; return !!r.ctrl && atWar(g, me, r.ctrl) && (j === reg || atWar(g, me, fieldCtrl(g, r))); })) return true;
  let sight: Uint8Array | null = null;
  return near.some((j) => g.regions[j].units.some((c) => !c.dead && atWar(g, me, c.nat)) && !!(sight ??= sightOf(g, me))[j]);
}

export interface RoundArmy {
  /** The province it stands in. */
  reg: number;
  /** Its corps that still want an order. */
  corps: number[];
  /** Some of them have neither moved nor fought this month. */
  untouched: boolean;
  /** It stands beside the enemy. */
  front: boolean;
  /** A corps of it was raised this month and has had no order yet (never the armies a campaign opens with). */
  raised: boolean;
  /** It keeps NEXT ARMY bright and holds the light from END THE MONTH: untouched at the front, or newly raised. */
  bright: boolean;
}

const rank = (a: RoundArmy): number => (a.bright ? 0 : 4) + (a.untouched ? 0 : 2) + (a.front ? 0 : 1);

/**
 * The player's armies that still want an order: the untouched first, the front before the rear. Empty when it is not his month.
 * `worth` (the 3D game; the campaign playtest of 24 December 2026, find 10: 22 armies waited in Russia, most with no fair
 * attack and no open ground beside them): the provinces whose army has something worth doing (openground.ts frontNow). An
 * army at the front that is not among them is not bright: Tab goes to it after those that are, and it holds no light.
 */
export function armyRound(g: Game, worth?: ReadonlySet<number>): RoundArmy[] {
  const L = lookAt(g), all = L ? L.once('round', () => armiesWaiting(g)) : armiesWaiting(g);
  return all.map((a) => ({ ...a, bright: (a.front && a.untouched && (!worth || worth.has(a.reg))) || a.raised })).sort((a, b) => rank(a) - rank(b) || a.reg - b.reg);
}
/** Those armies, in the map's order, each still to be told whether it is bright. */
function armiesWaiting(g: Game): Omit<RoundArmy, 'bright'>[] {
  if (!g.human || !humanUp(g) || onEve(g)) return [];
  const out: Omit<RoundArmy, 'bright'>[] = [];
  // (The month a campaign opens every corps is new: none of them is "raised this month".)
  const opening = g.corps.every((c) => c.nat !== g.human || c.dead || c.born === g.turn);
  for (const r of g.regions) {
    const cs = r.units.filter((c) => wantsOrder(g, c));
    if (!cs.length) continue;
    const untouched = cs.some(fresh), front = atFront(g, r.id), raised = !opening && cs.some((c) => c.born === g.turn && fresh(c));
    out.push({ reg: r.id, corps: cs.map((c) => c.id), untouched, front, raised });
  }
  return out;
}

/** The two numbers beside NEXT ARMY. */
export interface RoundCount {
  /** Armies at the front not yet touched, and armies raised this month with no order yet: they keep NEXT ARMY bright and hold the light from END THE MONTH. */
  bright: number;
  /** The rear's quieter number, the other armies not yet touched: Tab visits them after the bright, and they never hold the light. */
  quiet: number;
  /** Of the bright, those that stand beside the enemy (the others are newly raised, in the rear). */
  front: number;
}
export function roundCount(g: Game, worth?: ReadonlySet<number>): RoundCount {
  const all = armyRound(g, worth);
  const bright = all.filter((a) => a.bright);
  // (With `worth`, the armies at the front that have nothing to do are in neither number: the quiet one is the rear's by its words.)
  return { bright: bright.length, quiet: all.filter((a) => !a.bright && a.untouched && !a.front).length, front: bright.filter((a) => a.front).length };
}

/**
 * The bright count in words, the same beside NEXT ARMY and in the question before END THE MONTH (the design
 * director's ruling 111(f)): "10 at the front and 1 newly raised". One kind alone is named alone: "10 at the front".
 */
export function roundWords(c: RoundCount): string {
  const raised = c.bright - c.front;
  return c.front && raised ? `${c.front} at the front and ${raised} newly raised` : c.front ? `${c.front} at the front` : raised ? `${raised} newly raised` : '';
}

/**
 * The headline of the question before END THE MONTH, in words true of every army counted (ruling 116): an army that
 * has fought with one corps has had an order, but it still has moves left. "11 armies still have moves left: 10 at the
 * front and 1 newly raised"; one kind alone: "3 armies at the front still have moves left".
 */
export function roundQuestion(c: RoundCount): string {
  const n = c.bright, raised = n - c.front;
  if (c.front && raised) return `${n} armies still have moves left: ${roundWords(c)}`;
  return `${n} ${n === 1 ? 'army' : 'armies'} ${c.front ? 'at the front' : 'newly raised'} still ${n === 1 ? 'has' : 'have'} moves left`;
}

export interface NextArmy {
  /** The army to show, or null when every army has its orders. */
  army: RoundArmy | null;
  /** The provinces visited this round, this one included. */
  seen: number[];
  /** True when the round had been gone through and starts again with this army. */
  again: boolean;
}

/**
 * The army to show next: of those not yet visited this round, the first by the round's order and then the nearest
 * to where the eye is (`from`, on the map's own scale; `span` is the map's width where it wraps east to west).
 * When all have been visited the round starts again.
 */
export function nextArmy(g: Game, seen: readonly number[], from: { x: number; y: number } | null, span = 0, worth?: ReadonlySet<number>): NextArmy {
  const all = armyRound(g, worth);
  if (!all.length) return { army: null, seen: [], again: false };
  let left = all.filter((a) => !seen.includes(a.reg));
  const again = !left.length;
  if (again) left = all;
  const far = (a: RoundArmy): number => {
    if (!from) return 0;
    const r = g.regions[a.reg];
    let dx = Math.abs(r.x - from.x);
    if (span > 0) dx = Math.min(dx, span - dx);
    return Math.hypot(dx, r.y - from.y);
  };
  const best = left.map((a) => ({ a, d: far(a) })).sort((p, q) => rank(p.a) - rank(q.a) || p.d - q.d || p.a.reg - q.a.reg)[0].a;
  return { army: best, seen: [...(again ? [] : seen.filter((k) => all.some((a) => a.reg === k))), best.reg], again };
}

/** How much of the army in a province is standing this month; null where it has nothing that could be told to. */
export function armyStands(g: Game, reg: number): 'all' | 'some' | 'none' | null {
  const cs = g.regions[reg]?.units.filter((c) => couldStand(g, c)) ?? [];
  if (!cs.length) return null;
  const n = cs.filter((c) => standsThisMonth(g, c)).length;
  return n === cs.length ? 'all' : n ? 'some' : 'none';
}

/** STAND THIS MONTH for the army in a province (`on`), or taking the order back. Returns the corps it changed. */
export function standArmy(g: Game, reg: number, on: boolean): number {
  let n = 0;
  for (const c of g.regions[reg]?.units ?? []) {
    if (!couldStand(g, c) || standsThisMonth(g, c) === on) continue;
    if (on) g.flags[key(c.id)] = stamp(g, c); else delete g.flags[key(c.id)];
    n++;
  }
  return n;
}

/**
 * The armies at the front that have not moved at all and have no orders: what END THE MONTH asks about, once.
 * An army he has marched a corps into, or fought with, has had his eye and is not counted.
 */
export function frontIdle(g: Game): number[] {
  return armyRound(g).filter((a) => a.front && g.regions[a.reg].units.every((c) => !canOrder(g, c) || c.kind === 'fort' || fresh(c))).map((a) => a.reg);
}

/** How much of the army in a province holds its line; null where it has nothing that could be told to. */
export function armyHolds(g: Game, reg: number): 'all' | 'some' | 'none' | null {
  const cs = g.regions[reg]?.units.filter((c) => couldHold(g, c)) ?? [];
  if (!cs.length) return null;
  const n = cs.filter((c) => holdsLine(g, c)).length;
  return n === cs.length ? 'all' : n ? 'some' : 'none';
}

/** HOLD THIS LINE for the army in a province (`on`), or taking the order back. Returns the corps it changed. */
export function holdArmy(g: Game, reg: number, on: boolean): number {
  let n = 0;
  if (!g.regions[reg]) return n;
  const front = on && atFront(g, reg) ? 1 : 0;
  for (const c of g.regions[reg].units) {
    if (!couldHold(g, c) || holdsLine(g, c) === on) continue;
    if (on) g.flags[heldKey(c.id)] = (c.reg + 1) * 2 + front; else delete g.flags[heldKey(c.id)];
    delete g.flags[wokeKey(c.id)];
    delete g.flags[lullKey(c.id)];
    n++;
  }
  return n;
}

/**
 * (Release 2; the plan's part 5, for the great powers: "Armies you've posted stay posted and stop asking for orders
 * every month". The Soviet Union opens with twenty-one armies that ask and none of them beside an enemy: posting them
 * one card at a time is forty presses.) The armies in the rear that could be told to hold and are not all holding
 * yet: no ground of a country he is at war with lies next door. Empty when it is not his month.
 */
export function rearToPost(g: Game): number[] {
  if (!g.human || !humanUp(g) || onEve(g)) return [];
  const out: number[] = [];
  for (const r of g.regions) if (r.units.some((c) => couldHold(g, c) && !holdsLine(g, c)) && !atFront(g, r.id)) out.push(r.id);
  return out;
}

/** The provinces where a corps of the player's holds its line. */
export function heldArmies(g: Game): number[] {
  if (!g.human) return [];
  const out: number[] = [];
  for (const r of g.regions) if (r.units.some((c) => canOrder(g, c) && holdsLine(g, c))) out.push(r.id);
  return out;
}

/** HOLD THIS LINE for every army in the rear, at one press: the provinces it posted. The front is never posted for him. */
export function holdRear(g: Game): number[] {
  return rearToPost(g).filter((reg) => holdArmy(g, reg, true) > 0);
}

/** Every order to hold taken back at one press: the provinces whose army waits for orders again. */
export function releaseHolds(g: Game): number[] {
  return heldArmies(g).filter((reg) => holdArmy(g, reg, false) > 0);
}

/**
 * The armies whose line the enemy reached as this month opened and that still wait for an order: what the list tells
 * him once, in the month it happens. One he has since moved, stood or told to hold again is not named.
 */
export function wokenArmies(g: Game): number[] {
  if (!g.human || !humanUp(g) || onEve(g)) return [];
  const out: number[] = [];
  for (const r of g.regions) if (r.units.some((c) => g.flags[wokeKey(c.id)] === stamp(g, c) && fresh(c) && wantsOrder(g, c))) out.push(r.id);
  return out;
}

/** For so many months after it came a corps gathered at a harbour for a landing (seareserves.ts) waits there, and is not sent up to a front. */
export const CAMP_WAITS = 6;
const campKey = (id: number): string => `camp:${id}`;
/** Marks a corps sent to a harbour to gather for a landing, there in so many months: kept with the war in one flag, MONTH * 100000 + the region's id + 1, and forgotten CAMP_WAITS months after (settleStands). */
export function gatherHere(g: Game, c: Corps, region: number, months: number): void { g.flags[campKey(c.id)] = (g.turn + months) * 100000 + region + 1; }
/**
 * Whether it stands where it was sent to gather for a landing. (The newcomer's playtest of 26 December 2026, America against Japan:
 * SHIP 9 CORPS OUT brought them to Petropavlovsk to land on Japan, and the month they came SEND 10 CORPS UP marched them off
 * through Manchuria to China's front, five months away.)
 */
export const gathers = (g: Game, c: Corps): boolean => { const v = g.flags[campKey(c.id)]; return v !== undefined && v % 100000 === c.reg + 1 && g.turn <= Math.floor(v / 100000) + CAMP_WAITS; };
/**
 * Whether it stands on a quay to sail: gathered there for a landing, or a landing force of the southern army of a player's Japan (roads.ts).
 * A press that orders many corps at once leaves it there: SEND n CORPS UP, ATTACK AT n PLACES and TAKE n OPEN PROVINCES.
 */
export const waitsToSail = (g: Game, c: Corps): boolean => gathers(g, c) || !!seatHook.waits?.(g, c);

/**
 * As the player's month opens: the marks of earlier months are forgotten. An order to hold is forgotten where its
 * corps is gone, has left the province or has been given work or a march; one given where no enemy stood next door
 * ends in the month the enemy comes there (the provinces are returned, and marked for the list); one given beside the
 * enemy is kept as a rear order once the front has moved away, so that it too wakes if the enemy comes back.
 */
export function settleStands(g: Game): number[] {
  const woke = new Set<number>();
  let byId: Map<number, Corps> | null = null;
  for (const k of Object.keys(g.flags)) {
    if (k.startsWith('stood:') || k.startsWith('woke:')) { if (Math.floor(g.flags[k] / 100000) !== g.turn) delete g.flags[k]; continue; }
    // (The corps he gathered at a harbour for a landing, for CAMP_WAITS months.)
    if (k.startsWith('camp:')) { if (g.turn > Math.floor(g.flags[k] / 100000) + CAMP_WAITS) delete g.flags[k]; continue; }
    if (!k.startsWith('held:')) continue;
    byId ??= new Map(g.corps.map((c) => [c.id, c]));
    const c = byId.get(Number(k.slice(5))), v = g.flags[k];
    if (!c || c.dead || !g.human || (c.nat !== g.human && c.joint !== g.human) || v >> 1 !== c.reg + 1 || c.job || marchOf(g, c) >= 0 || c.kind === 'fort' || c.town !== undefined) { delete g.flags[k]; continue; }
    const front = atFront(g, c.reg);
    if (front && !(v & 1)) { delete g.flags[k]; g.flags[wokeKey(c.id)] = stamp(g, c); woke.add(c.reg); }
    else if (!front && (v & 1)) g.flags[k] = v - 1;
  }
  return [...woke].sort((a, b) => a - b);
}
