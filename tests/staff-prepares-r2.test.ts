// The staff prepares (release 2; Brian, 15 December 2026 13:54Z, "do all 3": the computer opponent plans like a
// general with what December added). src/campaign/staffcards.ts, data/campaign/staffcards.json, behind the switch
// 'staffCards'. The gate: off, no computer staff gives a unit card order and no field of theirs is set; on, each order
// is the player's own by the player's rules and prices, given only for a computer's own country and only by its staff;
// the staff's choices are the ones its rule names; the 3D game's switch, ship row and Options row name the same thing.
import { describe, expect, it } from 'vitest';
import { STAFF_CARDS, capitalNear, setStaffCards, staffCallsBack, staffCardsOn, staffGroups, staffLends, staffPairs, staffRaises, staffRefills, staffRushes, staffWatch, strikeForce } from '../src/campaign/staffcards';
import {
  CADRE, REFILL, RUSH, asStaff, orderLend, orderRefill, orderRush, orderVetCorps, refillMonth, refillTerms, rushPrice, setBattleGroups, setRefill, setRush, setVetCadres,
  whyNoLend, whyNoRefill,
} from '../src/campaign/unitcards';
import { PRODUCTION, aiProduction, corpsCost, orderCorps } from '../src/campaign/economy';
import { assess, atWar, createGame, declareWar, hostileUnits, relocate } from '../src/campaign/game';
import { planSet } from '../src/campaign/plannow';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Kind, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const NAT = 'GER';
const CARDS = ['refill', 'rushOrders', 'vetCadres', 'battleGroups'];

/** A grand campaign the player leads as Britain, his first month open: Germany is a computer staff. 'on': the staff's switch. */
function opened(on = true, seed = 3, cards: string[] = CARDS): Game {
  const g = startOpen(createGame(seed, 'UK'));
  if (cards.includes('refill')) setRefill(g, true);
  if (cards.includes('rushOrders')) setRush(g, true);
  if (cards.includes('vetCadres')) setVetCadres(g, true);
  if (cards.includes('battleGroups')) setBattleGroups(g, true);
  if (on) setStaffCards(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
const capital = (g: Game): number => g.nations[NAT].capital;
/** A country Germany is at war with (Poland is made one if it has none yet), an enemy province on the border with enemy troops in the field, and Germany's province beside it. */
function front(g: Game): { foe: string; target: Region; from: Region } {
  if (!g.nations[NAT].atWar.length) declareWar(g, NAT, 'POL');
  const cap = capital(g);
  const far = (r: Region): boolean => r.id !== cap && !r.nb.includes(cap) && !r.nb.some((j) => g.regions[j].nb.includes(cap));
  const target = g.regions.find((r) => atWar(g, NAT, r.ctrl) && hostileUnits(g, r, NAT).some((u) => u.town === undefined) && r.nb.some((j) => g.regions[j].ctrl === NAT && far(g.regions[j])));
  expect(target, 'an enemy province on the border with troops in the field').toBeDefined();
  return { foe: target!.ctrl, target: target!, from: g.regions[target!.nb.find((j) => g.regions[j].ctrl === NAT && far(g.regions[j]))!] };
}
/** One of Germany's corps of this arm, standing in the field in that province, in supply. */
function corpsAt(g: Game, kind: Kind, at: number, not: number[] = [], divs = kind === 'arm' ? 2 : 3): Corps {
  const c = g.corps.find((x) => x.nat === NAT && !x.dead && x.kind === kind && x.town === undefined && !x.elite && !x.vol && !x.raised && x.joint === undefined && x.leave === undefined && !not.includes(x.id));
  expect(c, `a ${kind} corps`).toBeDefined();
  relocate(g, c!, g.regions[at]);
  c!.ap = c!.apMax; c!.fought = false; c!.supplied = true; c!.str = 1; c!.org = 1; c!.divs = divs; c!.hold = false;
  delete c!.lent; delete c!.lending; delete c!.refill; delete c!.cadreAt;
  return c!;
}
/** Sets an enemy corps down two marches from Germany's capital, on ground with none of Germany's troops in the field. */
function raid(g: Game, foe: string): Region {
  const cap = capital(g);
  const two = g.regions.find((r) => r.id !== cap && r.ctrl === NAT && !r.nb.includes(cap) && r.nb.some((j) => g.regions[j].nb.includes(cap)))!;
  for (const u of [...two.units]) if (!atWar(g, u.nat, NAT)) relocate(g, u, g.regions[cap]);
  const raider = g.corps.find((c) => c.nat === foe && !c.dead && c.town === undefined && c.kind === 'inf');
  expect(raider, 'an enemy corps').toBeDefined();
  relocate(g, raider!, two);
  expect(two.units).toContain(raider);
  return two;
}
/** Every order the staffs give while `run` runs. */
function heard<T>(run: () => T): { out: T; told: { nat: string; what: string; why?: string; corps?: Corps; to?: Corps }[] } {
  const told: { nat: string; what: string; why?: string; corps?: Corps; to?: Corps }[] = [];
  staffWatch.tell = (e) => told.push(e);
  try { return { out: run(), told }; } finally { staffWatch.tell = null; }
}
/** A province of Germany's two or more marches from every enemy: no enemy stands next door to it. */
function quiet(g: Game): Region {
  const r = g.regions.find((x) => x.ctrl === NAT && x.owner === NAT && x.id !== capital(g) && !x.nb.some((j) => hostileUnits(g, g.regions[j], NAT).length > 0) && !hostileUnits(g, x, NAT).length);
  expect(r, 'a quiet province').toBeDefined();
  return r!;
}

describe('the switch', () => {
  it('is off until set, sets only in a grand campaign, and is kept with the war', () => {
    const g = opened(false);
    expect(staffCardsOn(g)).toBe(false);
    expect(setStaffCards(g, true)).toBe(true);
    expect(staffCardsOn(loadGame(saveGame(g))!)).toBe(true);
    expect(setStaffCards(g, false)).toBe(false);
    const old = createGame(3, 'UK');
    expect(setStaffCards(old, true)).toBe(false);
    expect(old.flags.staffCards).toBeUndefined();
  });

  it('off, a staff gives none of the orders and sets nothing', () => {
    const g = opened(false);
    const { from } = front(g);
    const worn = corpsAt(g, 'inf', from.id);
    worn.str = 0.5; worn.fought = true;
    const tank = corpsAt(g, 'arm', from.id), foot = corpsAt(g, 'inf', from.id, [worn.id]);
    planSet(g, NAT, -1, null, { attack: true, only: null });
    g.nations[NAT].pp = 90;
    orderCorps(g, NAT, 'inf', capital(g));
    const before = saveGame(g);
    const { told } = heard(() => { staffCallsBack(g, NAT); staffPairs(g, NAT); staffRefills(g, NAT); staffRushes(g, NAT); expect(staffRaises(g, NAT, 'inf', capital(g))).toBeNull(); });
    expect(told).toEqual([]);
    expect(staffGroups(g, NAT, [foot], [foot, tank], front(g).target, 0.01)).toBeNull();
    expect(saveGame(g)).toBe(before);
  });

  it('on, the orders are still nobody else\'s: outside its own rule no order reaches a computer\'s corps, and its staff never orders for the player', () => {
    const g = opened(true);
    const { from } = front(g);
    const worn = corpsAt(g, 'inf', from.id);
    worn.str = 0.5;
    const tank = corpsAt(g, 'arm', from.id), foot = corpsAt(g, 'inf', from.id, [worn.id]);
    g.nations[NAT].pp = 90;
    // The player's own acts name a corps by its number: a computer's corps takes none of them.
    expect(whyNoRefill(g, worn)).toMatch(/Only your own corps/);
    expect(orderRefill(g, worn.id)).toMatch(/Only your own corps/);
    expect(orderLend(g, foot.id, tank.id)).toMatch(/Only your own corps/);
    const b = orderCorps(g, NAT, 'inf', capital(g))!;
    expect(orderRush(g, NAT, b.id)).toMatch(/Only your own orders/);
    expect(orderVetCorps(g, NAT, 'inf', capital(g))).toBeNull();
    // Its staff gives them in its own rule alone.
    expect(asStaff(g, NAT, () => whyNoRefill(g, worn))).toBeNull();
    expect(asStaff(g, NAT, () => whyNoLend(g, foot, tank))).toBeNull();
    // And never for the player's country, whoever asks.
    expect(asStaff(g, 'UK', () => 1)).toBeNull();
    const mine = g.corps.find((c) => c.nat === 'UK' && !c.dead && c.town === undefined)!;
    mine.str = 0.4; mine.fought = true;
    planSet(g, 'UK', -1, null, { attack: true, only: null });
    const { told } = heard(() => { staffCallsBack(g, 'UK'); staffPairs(g, 'UK'); staffRefills(g, 'UK'); staffRushes(g, 'UK'); staffRaises(g, 'UK', 'inf', g.nations.UK.capital); });
    expect(told).toEqual([]);
    expect(mine.refill).toBeUndefined();
  });
});

describe('it tops up the corps of its blow', () => {
  it('sends replacements to the worn corps beside a place its plan attacks, at the player\'s price, and they arrive whole as its month opens', () => {
    const g = opened(true);
    const { from, target } = front(g);
    const worn = corpsAt(g, 'inf', from.id), whole = corpsAt(g, 'inf', from.id, [worn.id]);
    worn.str = 0.6; worn.fought = true;
    whole.str = 0.9; whole.fought = true; // short of a tenth: under the staff's bar
    planSet(g, NAT, -1, null, { attack: true, only: new Set([target.name]) });
    const n = g.nations[NAT];
    n.pp = 60;
    const terms = asStaff(g, NAT, () => refillTerms(g, worn))!;
    expect(terms.price).toBeCloseTo(REFILL.premium * PRODUCTION.replacementCost * 0.4 * worn.divs, 1);
    expect(strikeForce(g, NAT).find((x) => x.c.id === worn.id)?.why).toBe('plan');
    const { out, told } = heard(() => staffRefills(g, NAT));
    expect(out).toBeGreaterThanOrEqual(1);
    expect(told.some((e) => e.what === 'refill' && e.corps?.id === worn.id && e.why === 'plan')).toBe(true);
    expect(worn.refill?.paid).toBe(terms.price);
    expect(whole.refill).toBeUndefined();
    expect(n.pp).toBeLessThanOrEqual(60 - terms.price + 1e-9);
    // The order survives a save, and the men reach it as the month opens.
    const again = loadGame(saveGame(g))!;
    expect(again.corps.find((c) => c.id === worn.id)!.refill?.paid).toBe(terms.price);
    refillMonth(g, NAT, () => true);
    expect(worn.str).toBeCloseTo(1, 5);
  });

  it('where the plan names no places, only the corps that fought this month are its blow; a plan on the defensive tops up nobody', () => {
    const g = opened(true);
    const { from } = front(g);
    const fought = corpsAt(g, 'inf', from.id), idle = corpsAt(g, 'inf', from.id, [fought.id]);
    fought.str = 0.6; fought.fought = true;
    idle.str = 0.6;
    g.nations[NAT].pp = 90;
    planSet(g, NAT, -1, null, { attack: false, only: null });
    expect(strikeForce(g, NAT).filter((x) => x.why === 'plan')).toEqual([]);
    planSet(g, NAT, -1, null, { attack: true, only: null });
    const force = strikeForce(g, NAT);
    expect(force.some((x) => x.c.id === fought.id)).toBe(true);
    expect(force.some((x) => x.c.id === idle.id)).toBe(false);
  });

  it('keeps its floor in the treasury, and sends no more than its figure a month', () => {
    const g = opened(true);
    const { from, target } = front(g);
    planSet(g, NAT, -1, null, { attack: true, only: new Set([target.name]) });
    const n = g.nations[NAT];
    const ids: number[] = [];
    for (let k = 0; k < STAFF_CARDS.refill.most + 2; k++) { const c = corpsAt(g, 'inf', from.id, ids); c.str = 0.6; ids.push(c.id); }
    const price = asStaff(g, NAT, () => refillTerms(g, g.corps.find((c) => c.id === ids[0])!))!.price;
    // One short of the floor: nothing goes.
    n.pp = STAFF_CARDS.refill.keep + price - 0.2;
    expect(staffRefills(g, NAT)).toBe(0);
    n.pp = 500;
    for (const c of g.corps) if (c.nat === NAT && !ids.includes(c.id)) c.str = c.full ?? 1; // only these are worn
    expect(staffRefills(g, NAT)).toBe(STAFF_CARDS.refill.most);
    expect(g.corps.filter((c) => c.nat === NAT && c.refill).length).toBe(STAFF_CARDS.refill.most);
  });

  it('fills the capital\'s guard first while the enemy is near, with all the treasury holds', () => {
    const g = opened(true);
    const { foe, from, target } = front(g);
    const cap = capital(g);
    const guard = corpsAt(g, 'inf', cap), spear = corpsAt(g, 'inf', from.id, [guard.id]);
    guard.str = 0.5; guard.xp = 0.1;
    spear.str = 0.5; spear.xp = 0.9; spear.fought = true;
    planSet(g, NAT, -1, null, { attack: true, only: new Set([target.name]) });
    expect(capitalNear(g, NAT)).toBe(false);
    expect(strikeForce(g, NAT).some((x) => x.why === 'capital')).toBe(false);
    // An enemy corps two marches from the capital.
    raid(g, foe);
    guard.str = 0.5; // (the capital took in the troops that stood where the raider is: the guard is still the worn one)
    expect(capitalNear(g, NAT)).toBe(true);
    const force = strikeForce(g, NAT);
    expect(force[0].why).toBe('capital');
    expect(force.find((x) => x.c.id === guard.id)?.why).toBe('capital');
    // With money for one alone, and under the floor it keeps for the others, the guard is the one filled.
    const price = asStaff(g, NAT, () => refillTerms(g, guard))!.price;
    for (const c of g.corps) if (c.nat === NAT && c.id !== guard.id && c.id !== spear.id) c.str = (c.full ?? 1);
    expect(price).toBeGreaterThan(0);
    g.nations[NAT].pp = price + 0.5;
    expect(staffRefills(g, NAT)).toBe(1);
    expect(guard.refill).toBeDefined();
    expect(spear.refill).toBeUndefined();
  });

  it('fills the corps beside its main effort\'s target while a strike month is still to come', () => {
    const g = opened(true);
    const { from, target } = front(g);
    const massed = corpsAt(g, 'inf', from.id);
    massed.str = 0.7;
    planSet(g, NAT, -1, null, { attack: false, only: null });
    expect(strikeForce(g, NAT).some((x) => x.c.id === massed.id)).toBe(false);
    // A main effort named this month (staff.ts effortOf reads these): it masses now and strikes for two months.
    g.flags[`st:eff:${NAT}`] = target.id + 1; g.flags[`st:eff0:${NAT}`] = target.id + 1; g.flags[`st:effAt:${NAT}`] = g.turn; g.flags[`st:effTo:${NAT}`] = g.turn + 2;
    expect(strikeForce(g, NAT).find((x) => x.c.id === massed.id)?.why).toBe('effort');
    // In its last month nothing sent could arrive in time.
    g.flags[`st:effTo:${NAT}`] = g.turn;
    expect(strikeForce(g, NAT).some((x) => x.c.id === massed.id)).toBe(false);
  });
});

describe('its tanks do not go without infantry', () => {
  it('a tank corps in contact takes a division from the best infantry beside it that keeps two; out of contact none is lent', () => {
    const g = opened(true);
    const { from } = front(g);
    const back = quiet(g);
    const tank = corpsAt(g, 'arm', back.id), foot = corpsAt(g, 'inf', back.id), small = corpsAt(g, 'inf', back.id, [foot.id], 2);
    small.xp = 0.9; foot.xp = 0.3;
    for (const c of g.corps) if (c.nat === NAT && c.kind === 'arm' && c.id !== tank.id) c.hold = true, relocate(g, c, g.regions[capital(g)]);
    expect(heard(() => staffPairs(g, NAT)).told.filter((e) => e.to?.id === tank.id)).toEqual([]);
    for (const c of [tank, foot, small]) relocate(g, c, from);
    const { told } = heard(() => staffPairs(g, NAT));
    const made = told.find((e) => e.to?.id === tank.id)!;
    expect(made.what).toBe('group');
    // The two-division corps keeps both of its own, however good it is.
    expect(made.corps!.id).toBe(foot.id);
    expect(foot.divs).toBe(2);
    expect(foot.lending).toBe(tank.id);
    expect(tank.lent?.kind).toBe('inf');
    expect(small.divs).toBe(2);
    // Formed once: a second month finds nothing more to do with them.
    expect(heard(() => staffPairs(g, NAT)).told.filter((e) => e.to?.id === tank.id || e.corps?.id === foot.id)).toEqual([]);
    // It is the player's battle group: the card counts the division with the tanks (and not with the switch off).
    const { target } = front(g);
    const withIt = assess(g, [tank], target).odds;
    g.flags.battleGroups = 0;
    expect(assess(g, [tank], target).odds).toBeLessThan(withIt);
  });

  it('the division stays forward while the enemy is next door or the two are apart, and comes home where both stand out of contact', () => {
    const g = opened(true);
    const { from } = front(g);
    const tank = corpsAt(g, 'arm', from.id), foot = corpsAt(g, 'inf', from.id);
    expect(asStaff(g, NAT, () => orderLend(g, foot.id, tank.id))).toBeNull();
    expect(staffCallsBack(g, NAT)).toBe(0); // together, in contact
    const back = quiet(g);
    relocate(g, tank, back);
    expect(staffCallsBack(g, NAT)).toBe(0); // apart
    expect(tank.lent).toBeDefined();
    relocate(g, foot, back);
    const { out, told } = heard(() => staffCallsBack(g, NAT));
    expect(out).toBe(1);
    expect(told[0].what).toBe('back');
    expect(foot.divs).toBe(3);
    expect(foot.lending).toBeUndefined();
    expect(tank.lent).toBeUndefined();
  });

  it('switched off, a division already forward comes home wherever both stand together, enemy or no', () => {
    const g = opened(true);
    const { from } = front(g);
    const tank = corpsAt(g, 'arm', from.id), foot = corpsAt(g, 'inf', from.id);
    expect(asStaff(g, NAT, () => orderLend(g, foot.id, tank.id))).toBeNull();
    setStaffCards(g, false);
    expect(staffCallsBack(g, NAT)).toBe(1);
    expect(foot.divs).toBe(3);
  });

  it('short of the odds, a corps with no room on the roads lends a division to one that has: weighed without a mark, ordered as the attack goes in', () => {
    const g = opened(true);
    const { from, target } = front(g);
    const lead = corpsAt(g, 'inf', from.id), spare = corpsAt(g, 'arm', from.id);
    const alone = assess(g, [lead], target).odds;
    const before = saveGame(g);
    // Odds it cannot make: nothing is ordered, nothing is touched.
    expect(staffGroups(g, NAT, [lead], [lead, spare], target, 99)).toBeNull();
    expect(saveGame(g)).toBe(before);
    // Odds the lent tanks make.
    const plan = staffGroups(g, NAT, [lead], [lead, spare], target, alone * 1.02);
    expect(plan).not.toBeNull();
    expect(plan!.pairs).toEqual([[spare.id, lead.id]]);
    expect(plan!.odds).toBeGreaterThan(alone);
    expect(saveGame(g)).toBe(before);
    // A corps that is in the attack itself lends nothing.
    expect(staffGroups(g, NAT, [lead, spare], [lead, spare], target, 99)).toBeNull();
    const { out, told } = heard(() => staffLends(g, NAT, plan!.pairs));
    expect(out).toBe(1);
    expect(told[0]).toMatchObject({ what: 'group' });
    expect(spare.divs).toBe(1);
    expect(lead.lent?.kind).toBe('arm');
    expect(assess(g, [lead], target).odds).toBeCloseTo(plan!.odds, 6);
  });
});

describe('it rushes what is forming while the enemy is near its capital', () => {
  it('cuts every month the rule allows, the soonest corps first, with all the treasury holds; quiet, it rushes only with money it could not have kept', () => {
    const g = opened(true);
    const { foe } = front(g);
    const cap = capital(g);
    const n = g.nations[NAT];
    n.pp = 500;
    const b = orderCorps(g, NAT, 'inf', cap)!;
    const months = b.eta - b.ordered, most = Math.min(Math.floor(RUSH.most * months + 1e-9), months - 1);
    expect(most).toBeGreaterThanOrEqual(1);
    const price = asStaff(g, NAT, () => rushPrice(g, NAT, b))!;
    // Quiet, and short of what its next corps and its reserve take: it waits.
    n.pp = PRODUCTION.aiReserve + price;
    expect(staffRushes(g, NAT)).toBe(0);
    expect(b.rush).toBeUndefined();
    // The enemy two marches from the capital: all it has goes on it.
    raid(g, foe);
    n.pp = price * most;
    const eta = b.eta;
    const { out, told } = heard(() => staffRushes(g, NAT));
    expect(out).toBe(most);
    expect(b.eta).toBe(eta - most);
    expect(n.pp).toBeCloseTo(0, 5);
    expect(told.every((e) => e.what === 'rush' && e.why === 'capital')).toBe(true);
  });

  it('at war and quiet, money over its reserve and its next corps\' price buys time', () => {
    const g = opened(true);
    front(g);
    const n = g.nations[NAT];
    n.pp = 500;
    const b = orderCorps(g, NAT, 'inf', capital(g))!;
    expect(capitalNear(g, NAT)).toBe(false);
    n.pp = 400;
    const { out, told } = heard(() => staffRushes(g, NAT));
    expect(out).toBeGreaterThanOrEqual(1);
    expect(b.rush).toBe(out);
    expect(told.every((e) => e.why === 'idle')).toBe(true);
    expect(n.pp).toBeGreaterThanOrEqual(PRODUCTION.aiReserve + Math.min(corpsCost(g, NAT, 'inf'), corpsCost(g, NAT, 'arm')) - 1e-9);
  });
});

describe('it raises a new corps round veterans', () => {
  it('takes the men from a seasoned corps standing whole and out of contact, never from one at the front', () => {
    const g = opened(true);
    const { from } = front(g);
    const cap = capital(g);
    const n = g.nations[NAT];
    for (const c of g.corps) if (c.nat === NAT) c.xp = Math.min(c.xp, CADRE.minXp - 0.1);
    const atFront = corpsAt(g, 'inf', from.id);
    atFront.xp = 0.9;
    n.pp = 500;
    // Its only seasoned corps is in the line: the corps is not raised so.
    expect(staffRaises(g, NAT, 'inf', cap)).toBeNull();
    const rear = corpsAt(g, 'inf', quiet(g).id, [atFront.id]);
    rear.xp = 0.7;
    const pp = n.pp;
    const { out: b, told } = heard(() => staffRaises(g, NAT, 'inf', cap));
    expect(b).not.toBeNull();
    expect(b!.vet).toBe(rear.id);
    expect(told[0]).toMatchObject({ what: 'cadre' });
    expect(rear.str).toBeCloseTo(1 - CADRE.str, 6);
    expect(atFront.str).toBe(1);
    // The same corps at the same price.
    expect(pp - n.pp).toBeCloseTo(corpsCost(g, NAT, 'inf'), 1);
    // A worn veteran gives nobody.
    const c2 = corpsAt(g, 'inf', quiet(g).id, [atFront.id, rear.id]);
    c2.xp = 0.8; c2.str = STAFF_CARDS.cadre.minStr - 0.05;
    expect(staffRaises(g, NAT, 'inf', cap)).toBeNull();
  });

  it('the factory policy raises its next corps so, and with veteran cadres switched off raises it as it always did', () => {
    for (const vets of [true, false]) {
      const g = opened(true, 3, vets ? CARDS : CARDS.filter((k) => k !== 'vetCadres'));
      front(g);
      const n = g.nations[NAT];
      const rear = corpsAt(g, 'inf', quiet(g).id);
      rear.xp = 0.7;
      // Past its mobilisation, with the bank full: it orders.
      g.turn += 60;
      n.pp = PRODUCTION.aiBank[1];
      const had = n.queue.length;
      // (Its special formation comes first when it can be had; the bank is filled again for the corps after it.)
      for (let k = 0; k < 2; k++) { n.pp = PRODUCTION.aiBank[1]; aiProduction(g, NAT); }
      const fresh = n.queue.slice(had).filter((b) => b.what === 'corps' && b.cadre === undefined && !b.elite);
      expect(fresh.length, 'a new corps on order').toBeGreaterThanOrEqual(1);
      expect(fresh.some((b) => b.vet !== undefined)).toBe(vets);
    }
  });
});

describe('a war', () => {
  it('off, no computer corps or order ever carries a unit card\'s mark; on, the staffs use them, each for its own country, and never for the player\'s', () => {
    const marks = (g: Game): number => g.corps.filter((c) => c.nat !== g.human && (c.refill || c.lent || c.lending !== undefined || c.cadreAt !== undefined)).length
      + Object.keys(g.nations).filter((k) => k !== g.human).reduce((s, k) => s + g.nations[k].queue.filter((b) => b.rush || b.vet !== undefined).length, 0);
    const play = (on: boolean): { g: Game; told: { nat: string; what: string }[]; seen: number } => {
      const g = opened(on, 1);
      let seen = 0;
      const { told } = heard(() => {
        for (let m = 0; m < 14; m++) {
          endHuman(g);
          for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
          beginHuman(g);
          seen += marks(g);
        }
      });
      return { g, told, seen };
    };
    const off = play(false);
    expect(off.told).toEqual([]);
    expect(off.seen).toBe(0);
    const on = play(true);
    expect(on.told.length).toBeGreaterThan(0);
    expect(on.seen).toBeGreaterThan(0);
    expect(on.told.some((e) => e.nat === 'UK')).toBe(false);
    expect(on.g.corps.some((c) => c.nat === 'UK' && (c.refill || c.lent || c.lending !== undefined))).toBe(false);
    expect(new Set(on.told.map((e) => e.what)).has('refill')).toBe(true);
  }, 240000);

  it('a war nobody plays runs on with every staff using them', () => {
    const g = startOpen(createGame(2, null));
    for (const set of [setRefill, setRush, setVetCadres, setBattleGroups, setStaffCards]) set(g, true);
    const { told } = heard(() => { for (let m = 0; m < 12; m++) runTurnAI(g); });
    expect(told.length).toBeGreaterThan(0);
    // No battle group is left half-made: every lent division has its lender, and every lender its division.
    for (const c of g.corps) {
      if (c.dead) continue;
      if (c.lent) expect(g.corps.some((x) => x.id === c.lent!.from && !x.dead && x.lending === c.id)).toBe(true);
      if (c.lending !== undefined) expect(g.corps.some((x) => x.id === c.lending && !x.dead && x.lent?.from === c.id)).toBe(true);
    }
    for (const k of Object.keys(g.nations)) expect(g.nations[k].pp).toBeGreaterThan(-200);
  }, 240000);
});

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

describe('the 3D game: the ship list and Options', () => {
  it('ships on once; Options turns it off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    const v = TC().r2Ship(['preparesrule']);
    expect(v.staffPrepares).toBe(true);
    const off = TC().act('preparesrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/is off/);
    expect(off.view.staffPrepares).toBe(false);
    expect(TC().r2Ship(['preparesrule'])).toBeNull();
    const on = TC().act('preparesrule:on');
    expect(on.note).toMatch(/is on/);
    expect(on.view.staffPrepares).toBe(true);
  });

  it('the player\'s own acts cannot reach a computer\'s corps through it', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    TC().r2Ship(['preparesrule', 'refillrule', 'groupsrule']);
    const g = loadGame(TC().save().text)!;
    const worn = g.corps.find((c) => c.nat === NAT && !c.dead && c.town === undefined && c.kind === 'inf')!;
    worn.str = 0.5; worn.supplied = true;
    g.nations[NAT].pp = 90;
    expect(TC().load(saveGame(g))).not.toBeNull();
    const r = TC().act(`refill:${worn.id}`);
    expect(r.ok).toBe(false);
    expect(r.note).toMatch(/Only your own corps|not your month/);
    expect(loadGame(TC().save().text)!.corps.find((c) => c.id === worn.id)!.refill).toBeUndefined();
  });

  it('the Options row, the view field and the ship list name the same switch', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), vh = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("staffprepares"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("preparesrule"\), true,/);
    expect(pc).toContain('Add(TEXT("preparesrule"), TEXT("The enemy prepares")');
    expect(pc).toContain('Now.bStaffPrepares ? TEXT("ON") : TEXT("OFF"), Now.bStaffPrepares');
    expect(pc).toContain('else if (Id == TEXT("preparesrule"))');
    expect(cs).toContain('TryGetBoolField(TEXT("staffPrepares"), Out.bStaffPrepares)');
    expect(vh).toContain('bool bStaffPrepares = false;');
  });
});
