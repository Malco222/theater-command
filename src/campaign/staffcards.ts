// The staff prepares (release 2; Brian, 15 December 2026 13:54Z, "do all 3": the computer opponent plans like a
// general with what December added). Until now the unit cards' orders were the player's alone: a computer staff sent
// no replacements ahead of the drafts, rushed nothing, raised nothing round veterans and formed no battle group.
// Under this switch ('staffCards', on in the release 2 list, with an Options row to turn it off) a computer staff
// gives four of those orders for its own country, by the player's rules and at the player's prices (unitcards.ts),
// each only while that order's own switch is on too. The figures are in data/campaign/staffcards.json.
//
// - It tops up the corps of its blow. With the month's moves made, worn corps of its strike force are sent their
//   replacements at once (Refill from the card): the capital's guard while the enemy is near, the corps beside the
//   target of its main effort while a strike month is still to come, and the corps beside a place its plan attacks
//   this month. They reach them as its next month opens, before the blow goes in again.
// - Its tanks do not go without infantry (Battle groups). As its month opens, a tank corps that stands in contact with
//   the enemy takes a division from the best corps on foot beside it that can spare one, and keeps it while the two
//   are apart or the enemy is near: the division goes where the tanks go. And where the corps its roads carry into
//   an attack fall short of the odds it asks, corps left with no room on those roads lend a division to a corps of
//   the other arm beside them that has room, if that makes the odds. A lent division comes home as the staff's month
//   opens, wherever both corps stand together again with no enemy next door.
// - It rushes what it has forming while the enemy stands near its capital (Rush orders), with all it has; at war
//   otherwise only with money its bank could not have held.
// - It raises a new corps round veterans (Veteran cadres) where a seasoned corps stands whole and out of contact.
//
// What a staff knows of the enemy it reads at its own sight (intel.ts sightOf), never the truth. It decides by what
// stands on the field and in its treasury this month, never by the calendar. Nothing here runs for the player's own
// country, whoever keeps his desks. Off, nothing is ordered and no field is set: a war with the switch off is the
// war it was. (A lent division already forward still comes home when both corps stand together.)

import data from '../../data/campaign/staffcards.json';
import { assess, atWar, fights, hostileUnits } from './game';
import { PRODUCTION, buildPick, corpsCost, lineFactories } from './economy';
import { SIGHT, sightOf } from './intel';
import { planAt } from './plannow';
import { fieldCtrl } from './siege';
import { effortsOf, oddsAs } from './staff';
import { isTeam } from './teams';
import {
  asStaff, battleGroupsOn, endGroup, groupOf, lendOnTrial, orderLend, orderRefill, orderRush, orderVetCorps, refillOn, refillTerms, rushOn, rushPrice,
  staffCardsOn, vetCadresOn, whyNoLend, whyNoRefill, whyNoRush,
} from './unitcards';
import type { Build, Corps, Game, Kind, Region } from './types';

export const STAFF_CARDS = data as unknown as { near: number; refill: { short: number; keep: number; most: number }; cadre: { minStr: number } };

export { staffCardsOn };

/** The Options switch. Off, a computer staff gives no more of these orders; replacements already paid for still go out. */
export function setStaffCards(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.staffCards = on ? 1 : 0;
  return staffCardsOn(g);
}

/**
 * For the tests and the measuring harness: told of every order a staff gives under this rule (`what`: 'refill' with the
 * corps and why it was picked, 'rush' with the order, 'cadre' with the new order and the corps that gave, 'group' with
 * the corps that lends and the one it lends to, 'back' with the two a division came home between). Nothing in the
 * game listens.
 */
export const staffWatch: { tell: ((e: { nat: string; what: 'refill' | 'rush' | 'cadre' | 'group' | 'back'; corps?: Corps; to?: Corps; build?: Build; why?: 'capital' | 'effort' | 'plan' | 'idle'; paid?: number }) => void) | null } = { tell: null };

/** A corps that stands in the field. */
const afield = (c: Corps): boolean => !c.dead && c.town === undefined;

/**
 * True while the enemy stands near a staff's capital: a fighting corps of a country it is at war with, in the field,
 * within 'near' provinces of it by land, as far as the staff can see. False for a country with no capital of its own.
 */
export function capitalNear(g: Game, nat: string, sight: Uint8Array = sightOf(g, nat)): boolean {
  const n = g.nations[nat];
  if (!n?.alive || n.capital < 0 || !n.atWar.length) return false;
  const seen = new Set<number>([n.capital]);
  let ring = [n.capital];
  for (let d = 0; d <= STAFF_CARDS.near; d++) {
    const next: number[] = [];
    for (const id of ring) {
      const r = g.regions[id];
      if (sight[id] !== SIGHT.none && hostileUnits(g, r, nat).some((u) => afield(u) && fights(u))) return true;
      for (const j of r.nb) if (!seen.has(j)) { seen.add(j); next.push(j); }
    }
    ring = next;
  }
  return false;
}

/** True where an enemy the staff can see stands in the field next door to this province. */
const inContact = (g: Game, nat: string, r: Region, sight: Uint8Array): boolean =>
  r.nb.some((j) => sight[j] !== SIGHT.none && hostileUnits(g, g.regions[j], nat).some(afield));

/**
 * The worn corps of a staff's strike force, in the order it would fill them: the capital's guard while the enemy is
 * near ('capital'), the corps beside the target of a main effort that has a strike month still to come ('effort'),
 * and the corps beside a place the month's plan attacks ('plan': where the plan names no places, only those that
 * fought this month). In each the most experienced first.
 */
export function strikeForce(g: Game, nat: string): { c: Corps; why: 'capital' | 'effort' | 'plan' }[] {
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length) return [];
  const sight = sightOf(g, nat);
  const rank = new Map<number, 0 | 1 | 2>();
  const put = (c: Corps, k: 0 | 1 | 2): void => { if (c.nat === nat && !c.dead && !isTeam(c) && (rank.get(c.id) ?? 9) > k) rank.set(c.id, k); };
  // (Its guns and its fortress troops with the corps that fight; the engineers and the support brigades wait for the drafts.)
  if (n.capital >= 0 && capitalNear(g, nat, sight)) for (const c of g.corps) if (c.reg === n.capital && (fights(c) || c.kind === 'art' || c.kind === 'fort')) put(c, 0);
  for (const e of effortsOf(g, nat)) {
    if (g.turn < e.from || g.turn >= e.to) continue;
    for (const j of g.regions[e.target]?.nb ?? []) for (const c of g.regions[j].units) if (afield(c) && (fights(c) || c.kind === 'art')) put(c, 1);
  }
  for (const c of g.corps) {
    if (c.nat !== nat || !afield(c) || !(fights(c) || c.kind === 'art') || rank.has(c.id)) continue;
    const plan = planAt(g, nat, c.reg);
    if (!plan?.attack || (!plan.only && !c.fought)) continue;
    const at = g.regions[c.reg].nb.some((j) => {
      const r = g.regions[j];
      return (!plan.only || plan.only.has(r.name)) && sight[j] !== SIGHT.none && atWar(g, nat, fieldCtrl(g, r)) && hostileUnits(g, r, nat).some(afield);
    });
    if (at) put(c, 2);
  }
  const why = ['capital', 'effort', 'plan'] as const;
  return g.corps.filter((c) => rank.has(c.id)).sort((a, b) => rank.get(a.id)! - rank.get(b.id)! || b.xp - a.xp || a.id - b.id).map((c) => ({ c, why: why[rank.get(c.id)!] }));
}

/**
 * With its month's moves made, a staff sends replacements at once to the worn corps of its strike force (ai.ts runAI,
 * before the month's new orders, so that the corps of the blow are filled before new ones are bought). Returns how
 * many were sent. Nothing with either switch off, or for the player's country.
 */
export function staffRefills(g: Game, nat: string): number {
  if (!refillOn(g)) return 0;
  return asStaff(g, nat, () => {
    const n = g.nations[nat], R = STAFF_CARDS.refill;
    let sent = 0;
    for (const { c, why } of strikeForce(g, nat)) {
      if (sent >= R.most) break;
      const t = refillTerms(g, c);
      if (t.men < R.short * c.divs - 1e-9 || n.pp - t.price < (why === 'capital' ? 0 : R.keep)) continue;
      if (whyNoRefill(g, c) !== null || orderRefill(g, c.id) !== null) continue;
      sent++;
      staffWatch.tell?.({ nat, what: 'refill', corps: c, why, paid: t.price });
    }
    return sent;
  }) ?? 0;
}

/**
 * With its month's new orders placed, a staff rushes what it has forming (ai.ts runAI, after the factory policy): with
 * the enemy near its capital every corps on order, the soonest first, as far as the treasury goes; at war otherwise,
 * only with money it could not have kept for its next corps anyway. Returns the months cut. Nothing with either
 * switch off, or for the player's country.
 */
export function staffRushes(g: Game, nat: string): number {
  if (!rushOn(g)) return 0;
  return asStaff(g, nat, () => {
    const n = g.nations[nat];
    if (!n.atWar.length || n.capital < 0) return 0;
    const near = capitalNear(g, nat);
    // (What it keeps otherwise: its reserve and the price of the corps its factory policy would order next.)
    const floor = near ? 0 : PRODUCTION.aiReserve + corpsCost(g, nat, buildPick(g, nat, lineFactories(g, nat), n.capital).kind);
    let cut = 0;
    const forming = n.queue.filter((b) => b.what === 'corps' && b.kind !== 'eng' && !isTeam({ kind: b.kind ?? '' })).sort((a, b) => a.eta - b.eta || a.id - b.id);
    for (const b of forming) {
      while (whyNoRush(g, nat, b) === null) {
        const price = rushPrice(g, nat, b);
        if (n.pp - price < floor || orderRush(g, nat, b.id) !== null) break;
        cut++;
        staffWatch.tell?.({ nat, what: 'rush', build: b, why: near ? 'capital' : 'idle', paid: price });
      }
    }
    return cut;
  }) ?? 0;
}

/**
 * The factory policy's new corps (economy.ts aiProduction), raised round veterans where the staff has a seasoned
 * corps to give them: one that stands whole, in the field, with no enemy next door. Returns the order, or null where
 * it was not raised so (the policy then orders it as it always did). Nothing with either switch off.
 */
export function staffRaises(g: Game, nat: string, kind: Kind, region: number): Build | null {
  if (!vetCadresOn(g)) return null;
  return asStaff(g, nat, () => {
    const sight = sightOf(g, nat);
    const spare = (c: Corps): boolean => afield(c) && c.str >= STAFF_CARDS.cadre.minStr * (c.full ?? 1) && !c.hold && !inContact(g, nat, g.regions[c.reg], sight);
    const b = orderVetCorps(g, nat, kind, region, undefined, spare);
    if (b) staffWatch.tell?.({ nat, what: 'cadre', build: b, corps: g.corps.find((c) => c.id === b.vet) });
    return b;
  }) ?? null;
}

/**
 * As a staff's month opens (ai.ts runAI, before anyone moves): a division it lent comes home wherever both corps
 * stand together with no enemy next door (and wherever they stand together at all, once either switch is off). Run
 * whatever the switch says, so a war in which it was turned off is put in order; a staff that never lent has nothing
 * to call back.
 */
export function staffCallsBack(g: Game, nat: string): number {
  if (g.flags.open !== 1 || nat === g.human) return 0;
  let back = 0, sight: Uint8Array | null = null;
  const keeps = staffCardsOn(g) && battleGroupsOn(g);
  for (const c of g.corps) {
    if (c.nat !== nat || c.dead || !c.lent) continue;
    const pair = groupOf(g, c);
    if (!pair || pair.from.reg !== pair.to.reg) continue;
    if (keeps && inContact(g, nat, g.regions[c.reg], (sight ??= sightOf(g, nat)))) continue;
    endGroup(g, pair.to, false);
    back++;
    staffWatch.tell?.({ nat, what: 'back', corps: pair.from, to: pair.to });
  }
  return back;
}

/**
 * As a staff's month opens, with its lent divisions home (ai.ts runAI, before anyone moves): each of its tank corps
 * that stands in the field in contact with the enemy, with no division of another arm with it, takes one from a corps
 * on foot beside it that keeps two or more of its own: the most seasoned and the fullest first. Returns the battle
 * groups formed. Nothing with either switch off, or for the player's country.
 */
export function staffPairs(g: Game, nat: string): number {
  if (!battleGroupsOn(g)) return 0;
  return asStaff(g, nat, () => {
    const weight = (c: Corps): number => c.str * (0.85 + 0.4 * c.xp);
    const free = (c: Corps): boolean => c.nat === nat && afield(c) && fights(c) && !c.lent && c.lending === undefined;
    let made = 0, sight: Uint8Array | null = null;
    for (const to of g.corps) {
      if (!free(to) || to.kind !== 'arm') continue;
      const r = g.regions[to.reg];
      if (!inContact(g, nat, r, (sight ??= sightOf(g, nat)))) continue;
      const from = r.units.filter((c) => free(c) && c.kind !== 'arm' && c.divs >= 3 && whyNoLend(g, c, to) === null).sort((a, b) => weight(b) - weight(a) || a.id - b.id)[0];
      if (!from || orderLend(g, from.id, to.id) !== null) continue;
      made++;
      staffWatch.tell?.({ nat, what: 'group', corps: from, to });
    }
    return made;
  }) ?? 0;
}

/**
 * The battle groups that would carry an attack (ai.ts attacks): `pool` is the force the roads carry at the target and
 * `free` every corps that could have gone, and the pool's odds fall short of `need`. Corps of `free` with no room on
 * the roads lend a division each to a corps of the other arm beside them in the pool, the strongest first, until the
 * card reads `need` or better. Only weighed here: the corps are left as they stood. Returns the lends to order and the
 * odds they make, or null where they would not make the odds (or with a switch off).
 */
export function staffGroups(g: Game, nat: string, pool: Corps[], free: Corps[], target: Region, need: number): { odds: number; pairs: [number, number][] } | null {
  if (!battleGroupsOn(g) || !staffCardsOn(g)) return null;
  const inPool = new Set(pool.map((c) => c.id));
  const spare = free.filter((c) => !inPool.has(c.id) && fights(c) && c.divs >= 2 && c.lending === undefined && !c.lent);
  if (!spare.length) return null;
  return asStaff(g, nat, () => {
    const weight = (c: Corps): number => c.str * (0.85 + 0.4 * c.xp);
    const undo: (() => void)[] = [], pairs: [number, number][] = [], used = new Set<number>();
    let odds = 0;
    for (const to of pool) {
      if (!fights(to) || to.lent || to.lending !== undefined) continue;
      for (const from of spare.filter((c) => !used.has(c.id) && c.reg === to.reg).sort((a, b) => weight(b) - weight(a) || a.id - b.id)) {
        const back = lendOnTrial(g, from, to);
        if (!back) continue;
        undo.push(back); used.add(from.id); pairs.push([from.id, to.id]);
        break;
      }
      if (pairs.length && pairs[pairs.length - 1][1] === to.id) {
        odds = oddsAs(g, nat, assess(g, pool, target).odds, target);
        if (odds >= need) break;
      }
    }
    while (undo.length) undo.pop()!();
    return pairs.length && odds >= need ? { odds, pairs } : null;
  }) ?? null;
}

/** Orders the battle groups an attack was weighed with (ai.ts attacks, as the attack goes in). Returns how many formed. */
export function staffLends(g: Game, nat: string, pairs: [number, number][]): number {
  return asStaff(g, nat, () => {
    let made = 0;
    for (const [from, to] of pairs) {
      if (orderLend(g, from, to) !== null) continue;
      made++;
      staffWatch.tell?.({ nat, what: 'group', corps: g.corps.find((c) => c.id === from), to: g.corps.find((c) => c.id === to) });
    }
    return made;
  }) ?? 0;
}
