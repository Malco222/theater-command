// Fight on from the colonies (release 2, src/campaign/exile.ts; found by playing the Netherlands, 22 December 2026: the
// campaign ended in May 1940 with the whole East Indies untouched). With the switch on, a player whose home country
// falls plays on from his colonies; with it off his campaign ends as it always has.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { km } from '../src/campaign/air';
import { canRaise, deliver, income, orderCorps, provinceYield } from '../src/campaign/economy';
import { aimView, layAim, setNextAim } from '../src/campaign/aims';
import { fallWarning, homeAlarms, redAlarm } from '../src/campaign/danger';
import { EXILE, abroad, colonyLarder, exileMonth, homeComing, inExile, newHomeWorth, seatAfter, seatFor, seatsMoved, setExile } from '../src/campaign/exile';
import { GOALS } from '../src/campaign/goals';
import { SEAT_LEAST, seatGuard, seatIsLast, seaThreat } from '../src/campaign/lastseat';
import { attacksNow, readAgain } from '../src/campaign/goodattacks';
import { orderMarch } from '../src/campaign/marches';
import { planReserves, reservesOf, sendReserves } from '../src/campaign/reserves';
import { seatLeftOpen } from '../src/campaign/seat';
import { openingForce } from '../src/campaign/turn';
import { addCorps, allied, armySize, atWar, capitulate, capture, checkCollapse, computeSupply, createGame, declareWar, homeLost, homeOf, homeTaken, removeCorps, setWar, victorOf } from '../src/campaign/game';
import { classNow, homeShare } from '../src/campaign/manpower';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';

interface Bridge { load(text: string): unknown; save(): { text: string }; view(): Record<string, any>; act(a: string): { ok: boolean; note?: string }; page(id: string): Record<string, any>; endMonth(): Record<string, any>; previewAttack(ids: number[], to: number, open: boolean): Record<string, any> }
const TC = (globalThis as unknown as { TC: Bridge }).TC;

/** A war on the whole-world map with `nat` in the player's hands, at war with Germany. */
function seated(nat: string, on = true): Game {
  const g = startOpen(createGame(17, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'GER', nat)) declareWar(g, 'GER', nat);
  setExile(g, on);
  computeSupply(g);
  return g;
}
const text: Record<string, string> = {};
/** A fresh copy of that war for each test. */
const war = (nat: string, on = true): Game => { const g = loadGame(text[nat])!; setExile(g, on); computeSupply(g); return g; };
beforeAll(() => { for (const nat of ['NED', 'DEN', 'FRA', 'UK', 'BEL', 'POR']) text[nat] = saveGame(seated(nat)); }, 300_000);

const home = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.owner === nat && !r.overseas);
const isles = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.owner === nat && r.overseas);
const men = (g: Game, nat: string): number => g.corps.filter((c) => c.nat === nat).length;

describe('the home country falls', () => {
  it('with the switch off the campaign ends, colonies or no colonies', () => {
    const g = war('NED', false);
    capitulate(g, 'NED', 'GER');
    expect(g.nations.NED.alive).toBe(false);
    expect(inExile(g, 'NED')).toBe(false);
  });

  it('with it on the government sails for Batavia, and what is overseas is still his', () => {
    const g = war('NED');
    const n = g.nations.NED, old = n.capital, pp = (n.pp = 20);
    expect(seatsMoved(g)).toEqual([]);
    const there = g.corps.filter((c) => c.nat === 'NED' && g.regions[c.reg].overseas).map((c) => c.id);
    expect(there.length).toBeGreaterThan(5);
    expect(men(g, 'NED')).toBeGreaterThan(there.length);
    capitulate(g, 'NED', 'GER');
    expect(n.alive).toBe(true);
    expect(inExile(g, 'NED')).toBe(true);
    expect(g.regions[n.capital].name).toBe('Batavia');
    expect(g.regions.filter((r) => r.owner === 'NED' && r.cap).map((r) => r.name)).toEqual(['Batavia']);
    // (for the map, whose capital marks come from its own file: the capital left, and the seat now)
    expect(seatsMoved(g)).toEqual([{ nat: 'NED', from: old, to: n.capital }]);
    expect(home(g, 'NED').every((r) => r.ctrl === 'GER')).toBe(true);
    expect(isles(g, 'NED').every((r) => r.ctrl === 'NED')).toBe(true);
    // The army at home is lost, the army of the Indies is not.
    expect(g.corps.filter((c) => c.nat === 'NED').map((c) => c.id)).toEqual(there);
    expect(g.airFleets.every((f) => f.nat !== 'NED' || g.regions[f.base].overseas)).toBe(true);
    expect(n.pp).toBeCloseTo(pp * EXILE.gold, 5);
    expect(n.queue).toEqual([]);
    expect(g.flags['exhome:NED']).toBe(old);
    expect(g.headlines.at(-1)!.text).toBe('The Netherlands is lost, but the war is not. The Dutch government sails for Batavia and fights on from there. The army at home has laid down its arms.');
    // Still at war with whom he was, and not beaten again as the next month opens.
    expect(atWar(g, 'NED', 'GER')).toBe(true);
    checkCollapse(g, 'NED', 'GER');
    expect(n.alive).toBe(true);
  });

  it('ground at home where an ally still stands is the ally’s to hold', () => {
    const g = war('FRA');
    const r = home(g, 'FRA').find((x) => !x.cap && !x.units.some((u) => u.nat !== 'FRA'))!;
    for (const u of [...r.units]) removeCorps(g, u);
    addCorps(g, 'UK', 'Test Expedition', 'inf', 2, r.name, {});
    capitulate(g, 'FRA', 'GER');
    expect(r.ctrl).toBe('UK');
    expect(g.regions[g.nations.FRA.capital].overseas).toBe(true);
    // No armistice, and no government at Vichy: this France fights on from Africa.
    expect(g.regions.some((x) => x.ctrl === 'VIC')).toBe(false);
  });

  it('only for a country with something to sail to, and only for the player’s own', () => {
    // (Denmark has Iceland and Greenland: too little to lead a war from.)
    const den = war('DEN');
    expect(seatFor(den, 'DEN')).toBeNull();
    capitulate(den, 'DEN', 'GER');
    expect(den.nations.DEN.alive).toBe(false);
    const g = war('DEN');
    declareWar(g, 'GER', 'NED');
    capitulate(g, 'NED', 'GER');
    expect(g.nations.NED.alive).toBe(false);
  });

  it('a country with no army overseas finds the colony’s own troops at its new seat, and only such a country', () => {
    const g = war('BEL');
    expect(g.corps.some((c) => c.nat === 'BEL' && g.regions[c.reg].overseas)).toBe(false);
    capitulate(g, 'BEL', 'GER');
    const own = g.corps.filter((c) => c.nat === 'BEL');
    expect(own.map((c) => [c.name, c.kind, c.divs, c.str, c.reg])).toEqual([['Force Publique (the Belgian Congo)', 'inf', 1, 1, g.nations.BEL.capital]]);
    expect(own[0].xp).toBeLessThan(0.1);
    expect(g.headlines.at(-1)!.text).toMatch(/The army at home has laid down its arms\. The Force Publique is all the army it has left\.$/);
    computeSupply(g);
    expect(own[0].supplied).toBe(true);
    // Fewer provinces, fewer men.
    const p = war('POR');
    for (const r of isles(p, 'POR').slice(0, 15)) r.ctrl = 'UK';
    const held = isles(p, 'POR').filter((r) => r.ctrl === 'POR').length;
    capitulate(p, 'POR', 'GER');
    const few = p.corps.filter((c) => c.nat === 'POR');
    expect(few).toHaveLength(1);
    expect(few[0].name).toBe('Portuguese colonial troops');
    expect(few[0].str).toBeCloseTo(Math.max(EXILE.muster.least, EXILE.muster.each * held), 5);
    expect(p.headlines.at(-1)!.text).toContain('The Portuguese colonial troops are all the army it has left.');
    // The government moves on: nobody new reports to it.
    const n = own.length;
    declareWar(g, 'JAP', 'BEL');
    capture(g, g.regions[g.nations.BEL.capital], 'JAP');
    expect(inExile(g, 'BEL')).toBe(true);
    expect(g.corps.filter((c) => c.nat === 'BEL').length).toBeLessThanOrEqual(n);
  });

  it('never for a port with an enemy at its gates', () => {
    const g = war('NED');
    declareWar(g, 'JAP', 'NED');
    const bat = g.byName.Batavia, next = g.regions[bat.nb.find((j) => g.regions[j].overseas)!];
    for (const u of [...next.units]) removeCorps(g, u);
    addCorps(g, 'JAP', 'Test Landing Force', 'inf', 2, next.name, {});
    const seat = seatFor(g, 'NED')!;
    expect(seat.port).toBe(true);
    expect(seat.name).not.toBe('Batavia');
  });
});

describe('a country that does not give in', () => {
  it('Britain, its islands lost and its army whole, is led from the Empire from the next month', () => {
    const go = (on: boolean): Game => {
      const g = war('UK', on);
      const cap = g.regions[g.nations.UK.capital];
      for (const r of home(g, 'UK')) if (r !== cap) r.ctrl = 'GER';
      exileMonth(g, 'UK');
      expect(inExile(g, 'UK'), 'not while London stands').toBe(false);
      cap.ctrl = 'GER';
      exileMonth(g, 'UK');
      expect(g.nations.UK.alive).toBe(true);
      return g;
    };
    expect(inExile(go(false), 'UK')).toBe(false);
    const g = go(true);
    expect(inExile(g, 'UK')).toBe(true);
    const seat = g.regions[g.nations.UK.capital];
    expect(seat.overseas && seat.port && seat.ctrl === 'UK').toBe(true);
    // And on from there, should that port fall too.
    seat.ctrl = 'GER';
    exileMonth(g, 'UK');
    expect(g.regions[g.nations.UK.capital].ctrl).toBe('UK');
    expect(g.nations.UK.capital).not.toBe(seat.id);
  });
});

describe('the colonies are the country', () => {
  it('they pay him, less than the country he lost did, and raise him corps in their ports', () => {
    const g = war('NED');
    const before = income(g, 'NED'), java = g.byName.Soerabaja;
    const far = provinceYield(g, java).total;
    expect(canRaise(g, 'NED', java)).toBe(false);
    capitulate(g, 'NED', 'GER');
    expect(provinceYield(g, java).total).toBeGreaterThan(2 * far);
    expect(income(g, 'NED')).toBeGreaterThan(0.3 * before);
    expect(income(g, 'NED')).toBeLessThan(before);
    expect(canRaise(g, 'NED', java)).toBe(true);
    const inland = isles(g, 'NED').find((r) => !r.port && !r.cap)!;
    expect(canRaise(g, 'NED', inland)).toBe(false);
    expect(homeShare(g, 'NED')).toBeCloseTo(EXILE.men, 5);
    expect(classNow(g, 'NED')).toBeGreaterThan(0);
    expect(armySize(g, 'NED')).toBeGreaterThan(0);
    expect(abroad(g, 'NED', java)).toBe(false);
  });

  // (The small countries' playtest of 25 December 2026: ordered in Batavia, formed at Curacao, on the other side of the world.)
  it('a corps ordered where there is no room forms at the nearest place his roads lead to, and the news says so', () => {
    const g = war('NED');
    capitulate(g, 'NED', 'GER');
    const seat = g.regions[g.nations.NED.capital], far = g.byName['Curacao'];
    g.nations.NED.pp = 200;
    expect(orderCorps(g, 'NED', 'inf', seat.id)).not.toBeNull();
    while (seat.units.length < 5) addCorps(g, 'NED', `Guard ${seat.units.length}`, 'inf', 1, seat.id, {});
    const had = new Set(g.corps.map((c) => c.id));
    g.nations.NED.queue[0].eta = g.turn;
    deliver(g, 'NED');
    const formed = g.corps.filter((c) => !had.has(c.id));
    expect(formed).toHaveLength(1);
    const at = g.regions[formed[0].reg];
    expect(far.ctrl).toBe('NED');
    expect(at.id).not.toBe(far.id);
    const steps = (from: Region): number => { const seen = new Map([[from.id, 0]]); for (const [id, d] of seen) for (const j of g.regions[id].nb) if (!seen.has(j) && allied(g, 'NED', g.regions[j].ctrl)) seen.set(j, d + 1); return seen.get(at.id) ?? 999; };
    expect(steps(seat)).toBeLessThan(5);
    expect(g.headlines.at(-1)!.text).toContain(`has finished forming at ${at.name}, the nearest place with room to Batavia, and is ready for orders.`);
    // With every place that Java's roads lead to full, the next island over takes it, and not the Caribbean.
    const reached = new Set([seat.id]);
    for (const id of reached) for (const j of g.regions[id].nb) if (allied(g, 'NED', g.regions[j].ctrl)) reached.add(j);
    expect(reached.has(far.id)).toBe(false);
    for (const id of reached) while (canRaise(g, 'NED', g.regions[id]) && g.regions[id].units.length < 5) addCorps(g, 'NED', `Guard ${id}`, 'inf', 1, id, {});
    g.nations.NED.pp = 200;
    expect(orderCorps(g, 'NED', 'inf', seat.id)).not.toBeNull();
    const before = new Set(g.corps.map((c) => c.id));
    g.nations.NED.queue[0].eta = g.turn;
    deliver(g, 'NED');
    const over = g.corps.filter((c) => !before.has(c.id));
    expect(over).toHaveLength(1);
    expect(reached.has(over[0].reg)).toBe(false);
    expect(km(g, seat.id, over[0].reg)).toBeLessThan(3000);
    expect(km(g, seat.id, far.id)).toBeGreaterThan(10_000);
  });

  // (The same playtest: four red rows for Holland and Rotterdam every month of the war, and not one quiet month could be skipped.)
  it('the lost home country raises no alarm every month, until his side stands on it again', () => {
    const g = war('NED');
    capitulate(g, 'NED', 'GER');
    const lost = home(g, 'NED')[0];
    addCorps(g, 'GER', 'Garrison', 'inf', 3, lost.id, {});
    expect(homeAlarms(g, 'NED')).toEqual([]);
    TC.load(saveGame(g));
    const needs = (globalThis as unknown as { TC: { needsYou(): { reasons: { key: string }[] } } }).TC.needsYou();
    expect(needs.reasons.map((r) => r.key)).not.toContain('danger');
    capture(g, home(g, 'NED')[1], 'NED');
    expect(homeAlarms(g, 'NED').map((a) => a.region)).toContain(lost.id);
  });

  // (A war as France, August 1940 to September 1941: Corsica never fell, and Paris, Lyon, Lille and 33 more places stood red all year.)
  it('an island of the home country still held brings back only the alarms of the ground beside it', () => {
    const g = war('FRA');
    const isle = home(g, 'FRA').find((r) => r.name === 'Corsica')!;
    capitulate(g, 'FRA', 'GER');
    expect(inExile(g, 'FRA')).toBe(true);
    for (const r of home(g, 'FRA')) if (r.ctrl === 'FRA' && r !== isle) capture(g, r, 'GER');
    if (isle.ctrl !== 'FRA') capture(g, isle, 'FRA');
    const paris = home(g, 'FRA').find((r) => r.name === 'Paris')!, beside = paris.nb.map((j) => g.regions[j]).find((r) => r.owner === 'FRA')!;
    addCorps(g, 'GER', 'Garrison', 'inf', 3, paris.id, {});
    computeSupply(g);
    const rows = (): number[] => homeAlarms(g, 'FRA').map((a) => a.region), near = (id: number): boolean => g.regions[id].nb.some((j) => allied(g, 'FRA', g.regions[j].ctrl));
    expect(rows()).not.toContain(paris.id);
    expect(rows().every(near)).toBe(true);
    capture(g, beside, 'FRA');
    expect(rows()).toContain(paris.id);
    expect(rows().every(near)).toBe(true);
  });

  it('they feed their own garrisons, on their own ground only, and hunger does not take them', () => {
    const hungry = (g: Game): string[] => { computeSupply(g); return g.corps.filter((c) => c.nat === 'NED' && g.regions[c.reg].overseas && !c.supplied).map((c) => g.regions[c.reg].name); };
    const off = war('NED', false);
    expect(hungry(off).length, 'the fault: an army that lives there starves there').toBeGreaterThan(5);
    const on = war('NED');
    expect(hungry(on)).toEqual([]);
    capitulate(on, 'NED', 'GER');
    expect(hungry(on)).toEqual([]);
    // Over the border there is no larder.
    const own = new Set(colonyLarder(on, 'NED'));
    expect([...own].every((id) => on.regions[id].owner === 'NED')).toBe(true);
    // A country whose armies go overseas in its own ships is fed by them.
    expect(colonyLarder(on, 'UK')).toEqual([]);
    expect(colonyLarder(on, 'ITA')).toEqual([]);
    expect(colonyLarder(off, 'NED')).toEqual([]);
  });

  it('he falls for good when the new capital and enough of them are taken, and not before', () => {
    const g = war('NED');
    capitulate(g, 'NED', 'GER');
    declareWar(g, 'JAP', 'NED');
    expect(homeLost(g, 'NED')).toBe(0);
    expect(homeTaken(g, 'NED')).toBe(0);
    expect(homeOf(g, g.byName.Batavia)).toBe('NED');
    const take = (r: Region): void => { for (const u of [...r.units, ...(r.garr ?? [])]) if (u.nat === 'NED') removeCorps(g, u); capture(g, r, 'JAP'); };
    // The outer islands alone do not end it, nor does Batavia while most of the rest is his: the seat moves on.
    const outer = isles(g, 'NED').filter((r) => !r.vp).slice(0, 6);
    for (const r of outer) take(r);
    expect(g.regions[g.nations.NED.capital].name).toBe('Batavia');
    g.nations.NED.pp = 10;
    take(g.byName.Batavia);
    expect(g.nations.NED.alive).toBe(true);
    const second = g.regions[g.nations.NED.capital];
    expect(second.port && second.overseas && second.ctrl === 'NED').toBe(true);
    expect(g.headlines.some((h) => h.text === `Batavia is lost. The Dutch government moves to ${second.name} and fights on from there.`)).toBe(true);
    expect(g.nations.NED.pp).toBeCloseTo(10 * EXILE.gold, 5);
    expect(victorOf(g, 'NED')).toBe('JAP');
    // Past half of them the next loss of the seat is the end.
    for (const r of isles(g, 'NED')) { if (homeLost(g, 'NED') > 0.55) break; if (r.ctrl === 'NED' && !r.cap) take(r); }
    expect(g.nations.NED.alive).toBe(true);
    expect(seatFor(g, 'NED')).toBeNull();
    take(g.regions[g.nations.NED.capital]);
    expect(g.nations.NED.alive).toBe(false);
  });
});

describe('the way home', () => {
  it('his side frees the old capital, and the government goes home', () => {
    const g = war('FRA');
    const old = g.nations.FRA.capital;
    capitulate(g, 'FRA', 'GER');
    expect(homeComing(g, 'FRA')).toBe(false);
    expect(seatsMoved(g)).toEqual([{ nat: 'FRA', from: old, to: g.nations.FRA.capital }]);
    const paris = g.regions[old], next = g.regions[paris.nb.find((j) => g.regions[j].owner === 'FRA' && !g.regions[j].overseas)!];
    for (const r of [paris, next]) { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); r.ctrl = 'UK'; }
    expect(allied(g, 'FRA', 'UK')).toBe(true);
    expect(homeComing(g, 'FRA')).toBe(true);
    expect(g.nations.FRA.capital).toBe(old);
    expect([paris.ctrl, next.ctrl]).toEqual(['FRA', 'FRA']);
    expect(inExile(g, 'FRA')).toBe(false);
    expect(Object.keys(g.flags).some((k) => /^ex(ile|home):/.test(k))).toBe(false);
    expect(g.regions.filter((r) => r.owner === 'FRA' && r.cap).map((r) => r.id)).toEqual([old]);
    expect(seatsMoved(g)).toEqual([]);
    expect(g.headlines.at(-1)!.text).toMatch(/^France is free again\. The French government comes home from /);
  });

  /** The Netherlands led from Batavia, and its home ground in the hands `hold` says, the conqueror beaten there by the Red Army. */
  const freed = (hold: (r: Region, k: number) => string): Game => {
    const g = war('NED');
    capitulate(g, 'NED', 'GER');
    for (const [k, r] of home(g, 'NED').entries()) { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); r.prev = 'GER'; r.ctrl = hold(r, k); }
    if (!atWar(g, 'SOV', 'GER')) setWar(g, 'SOV', 'GER');
    g.nations.SOV.align = 'allies_cobelligerent';
    g.nations.NED.league = true;
    // (No German army stands beside the freed ground.)
    for (const r of home(g, 'NED')) for (const j of r.nb) for (const u of [...g.regions[j].units, ...(g.regions[j].garr ?? [])]) if (u.nat === 'GER') removeCorps(g, u);
    return g;
  };
  // (The small countries' playtest of 25 December 2026: a Netherlands in the League led its war from Batavia. The Red Army
  // freed Holland, Belgium and France came back from their fall, and the one country that never gave in did not.)
  it('a power that is no ally of his, but beat the conqueror, hands the country back, and what it frees later too', () => {
    const g = freed(() => 'SOV'), old = g.flags['exhome:NED'];
    expect([allied(g, 'NED', 'SOV'), atWar(g, 'NED', 'SOV')]).toEqual([false, false]);
    const red = addCorps(g, 'SOV', 'Rifle Corps', 'inf', 3, old, {});
    exileMonth(g, 'NED');
    expect(inExile(g, 'NED')).toBe(false);
    expect(g.nations.NED.capital).toBe(old);
    expect(home(g, 'NED').map((r) => r.ctrl)).toEqual(home(g, 'NED').map(() => 'NED'));
    expect(g.headlines.slice(-3).map((h) => h.text)).toEqual([
      'The Soviet Union drove the enemy out of Holland, Rotterdam and 3 more provinces and hands them back to you.',
      'The Soviet corps at Holland goes home: the province has changed hands.',
      'The Netherlands is free again. The Dutch government comes home from Batavia.']);
    expect(g.regions[red.reg].ctrl).toBe('SOV');

    // A part of it still in German hands comes back the month after it is freed.
    const h = freed((r) => (r.name === 'Friesland' ? 'GER' : 'SOV')), last = h.byName['Friesland'];
    exileMonth(h, 'NED');
    expect([inExile(h, 'NED'), last.ctrl]).toEqual([false, 'GER']);
    last.prev = 'GER'; last.ctrl = 'SOV';
    exileMonth(h, 'NED');
    expect(last.ctrl).toBe('NED');
    expect(h.headlines.at(-1)!.text).toBe('The Soviet Union drove the enemy out of Friesland and hands it back to you.');

    // Not from the hands of an enemy, nor of a friend of one, nor while the enemy stands beside it.
    const kept = (x: Game): boolean => { exileMonth(x, 'NED'); return inExile(x, 'NED') && home(x, 'NED').every((r) => r.ctrl !== 'NED'); };
    expect(kept(freed(() => 'GER'))).toBe(true);
    expect(kept(freed(() => 'ITA'))).toBe(true);
    const near = freed(() => 'SOV'), east = near.byName['Gelderland'], over = east.nb.find((j) => near.regions[j].ctrl === 'GER')!;
    addCorps(near, 'GER', 'Rearguard', 'inf', 3, over, {});
    exileMonth(near, 'NED');
    expect([east.ctrl, near.byName['Holland'].ctrl, inExile(near, 'NED')]).toEqual(['SOV', 'NED', false]);
    for (const u of [...near.regions[over].units]) removeCorps(near, u);
    exileMonth(near, 'NED');
    expect(east.ctrl).toBe('NED');
  });

  // (Their replay of the same day: the card led with "The front moves forward from Friesland to Rotterdam: five provinces
  // taken", or with Hollandia lost to Japan, and the two lines of news stood nowhere on it.)
  it('the month\'s card tells it as a liberation and leads with it, and no front counts it as won', () => {
    const g = freed(() => 'SOV'), lost = g.byName['Medan'], mark = monthMark(g);
    exileMonth(g, 'NED');
    // (And a far town lost the same month, which led before.)
    lost.prev = 'NED'; lost.ctrl = 'JAP'; lost.since = g.turn;
    const c = monthCard(g, mark, 'NED', { whole: true }), lead = c.lead!, rows = c.rows.map((r) => `${r.place} ${r.tag} ${r.line}`);
    expect([lead.tag, lead.tone, lead.head, lead.kind]).toEqual(['FREED', 'good', 'The Netherlands is free again', 'LIBERATION']);
    expect(lead.follows).toBe('The Dutch government comes home from Batavia. The Soviet Union drove the enemy out of Holland, Rotterdam and 3 more provinces and hands them back to you.');
    expect([lead.join, lead.facts]).toEqual([{ word: 'by', name: 'the Soviet Union' }, [{ n: '5', label: 'provinces handed back' }]]);
    expect(rows.some((r) => r.startsWith('Medan LOST'))).toBe(true);
    expect(rows.filter((r) => /Holland|Rotterdam|Friesland|front|free again/.test(r))).toEqual([]);
    expect(c.boxes.find((b) => b.key === 'provinces')!.sub).toBe('5 won · 1 lost');
  });

  // (Their third note: Belgium, a member of the Allies, went home in May 1944 under "The German front: six provinces taken
  // without a battle". What his allies free is his from that day, with the enemy as its last holder.)
  it('and so where his own allies freed it for him', () => {
    const g = war('BEL');
    capitulate(g, 'BEL', 'GER');
    const mark = monthMark(g), n = home(g, 'BEL').length;
    for (const r of home(g, 'BEL')) { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); r.prev = 'GER'; r.ctrl = 'BEL'; r.since = g.turn; }
    exileMonth(g, 'BEL');
    expect(inExile(g, 'BEL')).toBe(false);
    const c = monthCard(g, mark, 'BEL', { whole: true }), lead = c.lead!;
    expect([lead.tag, lead.head, lead.facts]).toEqual(['FREED', 'Belgium is free again', [{ n: String(n), label: 'provinces freed' }]]);
    expect([lead.join, lead.follows]).toEqual([undefined, 'The Belgian government comes home from Matadi.']);
    expect(c.rows.filter((r) => /front|without a battle/.test(`${r.place} ${r.line}`))).toEqual([]);
  });

  it('a part that comes back later is a row of its own, in the words of its news', () => {
    const g = freed((r) => (r.name === 'Friesland' ? 'GER' : 'SOV')), last = g.byName['Friesland'];
    const first = monthMark(g);
    exileMonth(g, 'NED');
    const c = monthCard(g, first, 'NED', { whole: true }).lead!;
    expect(c.follows).toMatch(/hands them back to you\. One province of your home country is still in other hands\.$/);
    expect(c.facts).toEqual([{ n: '4', label: 'provinces handed back' }, { n: '1', label: 'still to free' }]);
    last.prev = 'GER'; last.ctrl = 'SOV'; g.turn++;
    const mark = monthMark(g);
    exileMonth(g, 'NED');
    const m = monthCard(g, mark, 'NED', { whole: true }), row = [m.lead, ...m.rows].find((r) => r?.tag === 'FREED')!;
    expect([row.place, row.head, row.line]).toEqual(['Friesland', 'The Soviet Union hands Friesland back to you', 'The Soviet Union drove the enemy out of Friesland and hands it back to you.']);
  });

  it('and his country has the big card that France and Belgium have', () => {
    const g = freed(() => 'SOV');
    TC.load(saveGame(g));
    const e = TC.endMonth(), own = e.announce.filter((a: { nat: string }) => a.nat === 'NED');
    expect(own.map((a: { title: string }) => a.title)).toEqual(['THE NETHERLANDS IS FREE']);
    expect(own[0].text).toContain('The Dutch government comes home from Batavia. The Soviet Union drove the enemy out of ');
    expect([own[0].good, own[0].region]).toEqual([true, g.flags['exhome:NED']]);
    expect(e.month.lead.headline).toBe('The Netherlands is free again');
  }, 120_000);
});

// (The same playtest, find 17: "VICTORY: THE CANAL LINE. Brussels is still Belgian when July 1940 opens. It is done" beside
// "Belgium is lost, but the war is not". A campaign is judged as the month opens, and Germany moves before Belgium does.)
it('a campaign won as the month opened says on its card what was lost of it before the player\'s turn', () => {
  const g = war('BEL'), kept = GOALS.BEL.long, B = g.byName['Brussels'], from = B.nb.map((j) => g.regions[j]).find((r) => r.owner === 'BEL')!;
  for (const r of [B, ...B.nb.map((j) => g.regions[j])]) for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
  from.prev = 'BEL'; from.ctrl = 'GER';
  for (let k = 0; k < 4; k++) addCorps(g, 'GER', `Panzer ${k + 1}`, 'arm', 3, from.id, {});
  try {
    GOALS.BEL.long = { title: 'The canal line', text: 'Brussels is still Belgian when the month opens.', own: ['Brussels'], until: g.turn };
    TC.load(saveGame(g));
    const e = TC.endMonth(), after = loadGame(TC.save().text)!;
    expect(after.byName['Brussels'].ctrl).toBe('GER');
    const card = e.announce.find((a: { title: string }) => a.title === 'VICTORY: THE CANAL LINE');
    expect(card.text).toContain('Brussels is still Belgian when the month opens. It is done. The enemy took Brussels in the weeks after, but the campaign was won by then. The long campaign is won.');
    expect(card.facts.map((f: { value: string }) => f.value)).toEqual(['done, lost since']);
  }
  finally { GOALS.BEL.long = kept; }
}, 120_000);

// (The small countries' playtest of 25 December 2026, finds 15 and 16: led from Batavia, December 1942. One press of
// SEND n CORPS UP left one corps of five in the city under the words "Guards stay at your capital"; two Japanese corps
// landed there the month after, the campaign was over, and no warning had said that it hung on that city.)
describe('the last seat of a government in exile', () => {
  /** The Netherlands led from Batavia, at war with Japan, all of the Indies but Java, Lampung and a post on Borneo lost, `n` divisions in the city and three Japanese ones across the sea. */
  const java = (n: number, lost = (r: Region): boolean => !['Batavia', 'Bandoeng', 'Semarang', 'Soerabaja', 'Oosthaven', 'Sintang'].includes(r.name), sees = true): Game => {
    const g = war('NED');
    capitulate(g, 'NED', 'GER');
    if (!atWar(g, 'JAP', 'NED')) setWar(g, 'JAP', 'NED');
    for (const r of isles(g, 'NED')) {
      for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
      if (lost(r)) { r.prev = 'NED'; r.ctrl = 'JAP'; }
    }
    const seat = g.byName['Batavia'];
    for (let k = 0; k < Math.floor(n); k++) addCorps(g, 'NED', `KNIL ${k + 1}`, 'inf', 1, seat.id, {});
    if (n % 1) addCorps(g, 'NED', 'KNIL depot', 'inf', 1, seat.id, {}).str = n % 1;
    for (let k = 0; k < 3; k++) addCorps(g, 'JAP', `Rikugun ${k + 1}`, 'inf', 1, g.byName['Pontianak'].id, {});
    // (A post inland that sees who stands in that harbour.)
    if (sees) addCorps(g, 'NED', 'Sintang post', 'inf', 1, g.byName['Sintang'].id, {}).str = 0.15;
    else g.byName['Sintang'].ctrl = 'JAP';
    computeSupply(g);
    return g;
  };

  it('is the last where no port is left that could take the government with this one lost, and the next seat is not promised', () => {
    const g = java(5);
    expect([g.regions[g.nations.NED.capital].name, homeLost(g, 'NED') > 1 - EXILE.hold]).toEqual(['Batavia', true]);
    expect([seatIsLast(g, 'NED'), seatAfter(g, 'NED')]).toEqual(['sure', null]);
    // With the whole of the Indies his, the government goes on from the next port.
    const all = java(5, () => false);
    expect([seatIsLast(all, 'NED'), seatAfter(all, 'NED')?.name]).toEqual([null, seatFor(all, 'NED')?.name]);
    // Short of the half without the seat and past it with the seat: the last one, though seatFor still names a port.
    const some = java(5, () => false), seat = some.byName['Batavia'], worth = isles(some, 'NED').reduce((n, r) => n + newHomeWorth(r), 0);
    for (const r of isles(some, 'NED')) if (r !== seat && r.name !== 'Soerabaja' && (homeLost(some, 'NED') * worth + newHomeWorth(r)) / worth <= 0.5) r.ctrl = 'JAP';
    expect(homeLost(some, 'NED')).toBeLessThanOrEqual(0.5);
    expect([seatFor(some, 'NED')?.name, seatAfter(some, 'NED'), seatIsLast(some, 'NED')]).toEqual(['Soerabaja', null, 'sure']);
    // And only for the player's own country, in exile.
    expect(seatIsLast(war('NED'), 'NED')).toBeNull();
  });

  it('is said once while it is well held, and is a red warning with a row of its own while a landing could take it', () => {
    const held = java(5), w = fallWarning(held)!;
    expect(seaThreat(held, 'NED')).toMatchObject({ nat: 'JAP', at: held.byName['Pontianak'].id, corps: 5, open: false, last: 'sure' });
    expect([w.level, w.head, w.note]).toEqual(['reach', 'If Batavia falls, your campaign ends', 'Keep your best troops at Batavia.']);
    expect(w.sub).toBe('Japanese troops at Pontianak can land at Batavia next month, and 5 corps hold it. No other port is left to lead from.');
    expect([redAlarm(held), homeAlarms(held), fallWarning(held, 'NED', true)]).toEqual([false, [], null]);

    const thin = java(0.5), t = fallWarning(thin, 'NED', true)!, [row] = homeAlarms(thin);
    expect([t.level, t.head, t.note, redAlarm(thin)]).toEqual(['fall', 'The Netherlands can fall next month', 'Bring more troops to Batavia this month.', true]);
    expect(t.sub).toMatch(/^Japanese troops at Pontianak can land at Batavia next month, and only one corps holds it\. No other port is left to lead from: if Batavia falls, your campaign ends\./);
    expect([row.case, row.region, row.by, row.lines[1]]).toEqual(['open', thin.byName['Batavia'].id, 'JAP', 'No other port is left to lead from: if Batavia falls, your campaign ends.']);

    // Where he cannot see into a harbour, only that their ships can come: enough for the word, not for the alarm.
    const dark = java(5, undefined, false);
    expect(seaThreat(dark, 'NED')).toMatchObject({ nat: 'JAP', at: -1, open: false });
    expect(fallWarning(dark)!.sub).toBe('Japanese ships can bring troops to Batavia next month, and 5 corps hold it. No other port is left to lead from.');

    // Nobody who could come over the sea, and nothing is said of a landing.
    const quiet = java(5);
    quiet.nations.JAP.sealift = 0; quiet.nations.GER.sealift = 0; quiet.nations.ITA.sealift = 0;
    expect([seaThreat(quiet, 'NED'), redAlarm(quiet), homeAlarms(quiet), /can land at|can bring troops/.test(fallWarning(quiet)?.sub ?? '')]).toEqual([null, false, [], false]);
  });

  it('and the news of a new seat says so where it is the last', () => {
    const g = java(5, () => false), islands = isles(g, 'NED'), worth = islands.reduce((n, r) => n + newHomeWorth(r), 0), next = g.byName['Soerabaja'];
    // As much of the rest lost as leaves him under the half without Batavia, and over it without Soerabaja too.
    let gone = newHomeWorth(g.byName['Batavia']);
    for (const r of islands) if (r !== next && r.name !== 'Batavia' && (gone + newHomeWorth(r)) / worth <= 0.5) { r.prev = 'NED'; r.ctrl = 'JAP'; gone += newHomeWorth(r); }
    for (const u of [...g.byName['Batavia'].units]) if (u.nat === 'NED') removeCorps(g, u);
    capture(g, g.byName['Batavia'], 'JAP');
    expect([g.regions[g.nations.NED.capital].name, seatIsLast(g, 'NED')]).toEqual(['Soerabaja', 'sure']);
    expect(g.headlines.some((h) => h.text === 'Batavia is lost. The Dutch government moves to Soerabaja and fights on from there. No other port is left to lead from: if Soerabaja falls, your campaign ends.')).toBe(true);
  });

  it('keeps the troops a landing would have to beat when the rest is sent to the front', () => {
    const g = java(5), city = g.byName['Batavia'], beach = g.byName['Semarang'];
    addCorps(g, 'NED', 'Semarang garrison', 'inf', 1, beach.id, {});
    const need = seatGuard(g, 'NED'), now = reservesOf(g)!, stay = now.stays.filter((x) => x.region === city.id).flatMap((x) => x.corps);
    expect(need).toBeGreaterThanOrEqual(SEAT_LEAST);
    expect(stay.reduce((n, c) => n + c.divs * c.str, 0)).toBeGreaterThanOrEqual(Math.min(5, need));
    expect(now.waiting.every((c) => c.reg !== beach.id)).toBe(true);
    // With the Indies his, one guards the city as at any capital, and the rest may go.
    const all = java(5, () => false);
    expect(seatGuard(all, 'NED')).toBe(0);
    expect(reservesOf(all)!.stays.filter((x) => x.region === city.id && x.why === 'capital').flatMap((x) => x.corps)).toHaveLength(1);
  });

  // (Find 20 of the same: from August 1942 on SEND stripped Batavia while other ports were left, and from October, when it
  // was the last, it brought nobody, though two corps stood at Semarang.)
  it('keeps three divisions while other ports are left too, and is filled up first when it has fewer', () => {
    const g = java(5, (r) => r.name === 'Pontianak'), city = g.byName['Batavia'];
    expect([seatIsLast(g, 'NED'), seaThreat(g, 'NED'), seatGuard(g, 'NED')]).toEqual([null, null, SEAT_LEAST]);
    const kept = reservesOf(g)!.stays.filter((x) => x.region === city.id && x.why === 'capital').flatMap((x) => x.corps);
    expect(kept.reduce((n, c) => n + c.divs * c.str, 0)).toBe(SEAT_LEAST);
    expect(fallWarning(g)?.sub ?? '').not.toMatch(/land at Batavia/);

    const thin = java(0.5), beach = thin.byName['Semarang'], next = thin.byName['Bandoeng'];
    for (const r of [beach, next]) for (let k = 0; k < 2; k++) addCorps(thin, 'NED', `${r.name} ${k + 1}`, 'inf', 1, r.id, {});
    const plan = planReserves(thin)!, [first] = plan.goals;
    expect([first.front.region, first.front.seat! >= SEAT_LEAST, first.send.map((x) => thin.regions[x.c.reg].name).sort()]).toEqual([thin.byName['Batavia'].id, true, ['Bandoeng', 'Semarang']]);
    TC.load(saveGame(thin));
    const page = TC.page('moves'), row = page.sections.flatMap((x: { rows?: { title: string; lines: string[] }[] }) => x.rows ?? []).find((x: { title: string }) => x.title.startsWith('Batavia'));
    expect(row.title).toBe('Batavia  \u00B7  2 corps');
    expect(row.lines[1]).toBe('Your government sits there, and the enemy can land. Too few troops hold it to throw a landing back.');
    expect(sendReserves(thin, plan).goals[0].front.region).toBe(thin.byName['Batavia'].id);
    // (Find 25: Batavia empty, the enemy two marches off, and two corps next door "guard your capital: Bandoeng".) They go in.
    const near = java(1), town = near.byName['Bandoeng'];
    for (let k = 0; k < 4; k++) addCorps(near, 'NED', `Bandoeng ${k + 1}`, 'inf', 1, town.id, {});
    addCorps(near, 'JAP', 'Palembang force', 'inf', 1, near.byName['Palembang'].id, {});
    computeSupply(near);
    const asks = seatGuard(near, 'NED'), home = planReserves(near)!, to = home.goals.find((x) => x.front.region === near.byName['Batavia'].id)!;
    const come = to.send.filter((x) => x.c.reg === town.id).length, rest = home.now.stays.filter((x) => x.region === town.id && x.why === 'capital').flatMap((x) => x.corps).length;
    expect([come, come + 1 >= asks, come < asks, rest]).toEqual([Math.ceil(asks) - 1, true, true, 4 - come]);
    // Held by enough, it asks for nobody.
    expect(planReserves(java(5))!.now.room.every((f) => !f.seat)).toBe(true);
  }, 60_000);

  // (Find 23: Batavia asked for three divisions and kept three, one of them under orders for Padang, and stood with two.)
  it('and a corps under orders to march away counts for no guard there', () => {
    const g = java(5), city = g.byName['Batavia'], cs = city.units.filter((u) => u.nat === 'NED'), weigh = (list: typeof cs): number => list.reduce((n, c) => n + c.divs * c.str, 0);
    const before = seaThreat(g, 'NED')!, asked = seatGuard(g, 'NED');
    cs[0].ap = 0;
    expect(orderMarch(g, cs[0], g.byName['Soerabaja'].id)).toMatchObject({ kept: true, moved: 0 });
    const now = seaThreat(g, 'NED')!;
    expect([now.corps, now.own, now.odds > before.odds]).toEqual([4, 4, true]);
    expect(seatGuard(g, 'NED')).toBeCloseTo(asked, 6);
    const stay = reservesOf(g)!.stays.filter((x) => x.region === city.id && x.why === 'capital').flatMap((x) => x.corps);
    expect(stay.includes(cs[0])).toBe(false);
    expect(weigh(stay)).toBeGreaterThanOrEqual(Math.min(4, asked));
  }, 60_000);

  it('and no attack takes them along: the list and the card keep them at home, and the card says what his own order would do', () => {
    // Bandoeng, beside the city, is lost to one Japanese corps; eight divisions stand in Batavia.
    const beside = (n: number): Game => {
      const g = java(n), there = g.byName['Bandoeng'];
      for (const u of [...there.units]) removeCorps(g, u);
      there.prev = 'NED'; there.ctrl = 'JAP';
      addCorps(g, 'JAP', 'Bandoeng garrison', 'inf', 1, there.id, {}).str = 0.3;
      computeSupply(g);
      return g;
    };
    const g = beside(8), city = g.byName['Batavia'], target = g.byName['Bandoeng'];
    const need = seatGuard(g, 'NED'), inCity = city.units.filter((u) => u.nat === 'NED'), weigh = (cs: typeof city.units): number => cs.reduce((n, c) => n + c.divs * c.str, 0);
    expect([need >= SEAT_LEAST, weigh(inCity)]).toEqual([true, 8]);
    const all = seatLeftOpen(g, 'NED', inCity, target)!;
    expect([all.beside, all.road, all.sea?.nat]).toEqual([undefined, undefined, 'JAP']);
    expect(weigh(all.stay!)).toBeGreaterThanOrEqual(need);
    expect(weigh(all.stay!) - all.stay![0].divs).toBeLessThan(need);
    expect(seatLeftOpen(g, 'NED', inCity.filter((c) => !all.stay!.includes(c)), target)).toBeNull();
    const row = attacksNow(g).find((x) => x.at === target.id)!;
    expect(row.corps.length).toBeGreaterThan(0);
    expect(weigh(inCity.filter((c) => !row.corps.includes(c.id)))).toBeGreaterThanOrEqual(need);
    // One picked by hand: the staff brings in others from the city, and leaves the guard there.
    const opened = openingForce(g, [inCity[0]], target).corps;
    expect(weigh(inCity.filter((c) => !opened.includes(c)))).toBeGreaterThanOrEqual(need);
    // The whole of a smaller garrison on his own order: his to say, and told in red.
    const small = beside(4);
    // (Find 22: Bandoeng, his own town next door, 88% with Batavia's corps and nothing without them, and the page of every
    // place his armies could take did not name it.) The row stands, and the press for the safe ones leaves it alone.
    const none = beside(3), called = attacksNow(none).find((x) => x.at === target.id)!;
    expect([called.seat, called.sure, called.chance >= 0.7]).toEqual([true, false, true]);
    expect(readAgain(none, called)).toMatchObject({ seat: true, sure: false, corps: called.corps });
    // (Find 24: that row took all three, and with Bandoeng won the campaign was over the month after.) One will do, so one goes.
    expect([called.corps.length, called.guard]).toEqual([1, 2]);
    expect(row.seat).toBeUndefined();
    TC.load(saveGame(none));
    const page = TC.page('moves'), said = page.sections.flatMap((x: { rows?: { title: string; lines: string[] }[] }) => x.rows ?? []).find((x: { title: string }) => /BANDOENG/i.test(x.title));
    expect(said.lines.join(' ')).toContain('It takes troops out of Batavia, where your government sits and the enemy can land, so it is yours to call.');
    TC.load(saveGame(small));
    const card = TC.previewAttack(small.byName['Batavia'].units.map((c) => c.id), target.id, false);
    expect(card.empties.red).toBe(true);
    expect(card.empties.text).toContain('Japanese troops at Pontianak can land at Batavia next month. No other port is left to lead from: if Batavia falls, your campaign ends.');
  }, 60_000);
});

// (The same playtest: Belgium's army sat in the Congo from 1942 on with "New research" for an aim.)
describe('the next aim of a country that has lost its homeland', () => {
  it('is the way home: the capital it left, with the nearest ground of its side and whether its corps are there', () => {
    const g = war('NED');
    capitulate(g, 'NED', 'GER');
    expect(setNextAim(g, true)).toBe(true);
    const old = g.regions[g.flags['exhome:NED']];
    expect(layAim(g, 'NED')).toBe('The way home');
    const v = aimView(g, 'NED');
    expect([v.id, v.text.startsWith('Amsterdam is in your hands, or an ally\'s, by the end of '), v.label, v.done]).toEqual(['home', true, "Amsterdam in your hands or an ally's", false]);
    // Alone against Germany it is told what would open the way; with Britain on its side, which harbour lies nearest.
    expect(v.line).toBe('In the hands of Germany. No harbour near it is on your side: an ally who holds one could open the way (DIPLOMACY).');
    g.nations.NED.league = g.nations.UK.league = true;
    expect([allied(g, 'NED', 'UK'), aimView(g, 'NED').line]).toEqual([true,
      'In the hands of Germany. No road leads there from your side\'s ground yet. The harbour nearest to it is Dover, and a landing of your side\'s can open the way. None of your 11 corps is there yet: bring some by road or by rail. You have no ships to bring them by sea.']);
    // (On this map the Dutch keep no harbour for a yard. With troopships of its own the line says BY SEA again.)
    g.nations.NED.sealift = 1;
    expect(aimView(g, 'NED').line).toContain('bring some by road, by rail or BY SEA.');
    g.nations.NED.sealift = 0;
    // An ally takes it, and the aim is won; and it is never laid twice running.
    old.prev = 'GER'; old.ctrl = 'UK';
    expect([aimView(g, 'NED').done, aimView(g, 'NED').line]).toEqual([true, 'Held by the United Kingdom.']);
    old.ctrl = 'GER';
    delete g.flags['aim:open'];
    expect(layAim(g, 'NED')).not.toBe('The way home');
    // At home there is no such aim.
    const home = war('NED');
    setNextAim(home, true);
    expect(layAim(home, 'NED')).not.toBe('The way home');
  }, 60_000);
});

describe('what the player reads', () => {
  it('the warning says he plays on, not that his campaign ends', () => {
    const near = (on: boolean) => {
      const g = war('NED', on);
      for (const r of home(g, 'NED')) if (!r.cap && r.nb.length) { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); r.ctrl = 'GER'; }
      const w = fallWarning(g)!;
      expect(w).not.toBeNull();
      return `${w.text} ${w.sub} ${w.frame?.sentence ?? ''}`;
    };
    expect(near(false)).toContain('our campaign ends');
    const told = near(true);
    expect(told).not.toContain('our campaign ends');
    expect(told).not.toContain('gives in');
    expect(told).toMatch(/is lost/);
    expect(told).toMatch(/our government sails for Batavia to fight on from there/);
  });

  it('the month card gives it the first band, before a great power that enters the war', () => {
    const g = war('NED');
    const mark = monthMark(g, 'NED');
    // (Three red bands' worth in one month, as in May 1940 played on: the card shows two.)
    declareWar(g, 'ITA', 'FRA');
    declareWar(g, 'GER', 'BEL');
    capitulate(g, 'NED', 'GER');
    const bands = monthCard(g, mark, 'NED').bands.map((b) => b.head);
    expect(bands).toHaveLength(2);
    expect(bands[0]).toBe('The Netherlands is lost, but the war is not');
  });

  it('the map moves the capital\'s mark with the government (C++ rows, NOT COMPILED where they were written)', () => {
    // (The Mac's pictures of 24 December 2026: Holland fought on from Batavia and Batavia wore no capital's mark. The
    // map marked capitals from its own file of provinces alone, CampaignMapData.cpp "cap".)
    const dir = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/';
    expect(readFileSync(`${dir}CampaignView.h`, 'utf8') as string).toContain('TArray<FIntPoint> SeatsMoved;');
    const session = readFileSync(`${dir}CampaignSession.cpp`, 'utf8') as string;
    expect(session).toContain('Object->TryGetArrayField(TEXT("seats"), SeatRows)');
    expect(session).toContain('Out.SeatsMoved.Add(FIntPoint(FMath::RoundToInt32(From), FMath::RoundToInt32(To)));');
    const plates = readFileSync(`${dir}CampaignPlayerController.cpp`, 'utf8') as string;
    expect(plates).toContain('for (const FIntPoint& Moved : View.SeatsMoved)');
    expect(plates).toContain('Plate.bCapital = (Spot.Tier == 0 && !bSeatGone) || bSeatHere;');
    expect(plates).toContain('if (Spot.Tier > State && !bSeatHere && !FarKept.Contains(Spot.Region))');
  });

  it('the switch, the saved war and a month played on from Batavia', () => {
    TC.load(text.NED);
    expect(TC.view().seats).toEqual([]);
    expect(TC.act('exilerule:off')).toMatchObject({ ok: true, note: EXILE.says.off });
    expect(TC.view().exile).toBe(false);
    expect(TC.act('exilerule:on')).toMatchObject({ ok: true, note: EXILE.says.on });
    const g = loadGame(TC.save().text)!;
    capitulate(g, 'NED', 'GER');
    const kept = saveGame(g);
    expect(saveGame(loadGame(kept)!)).toBe(kept);
    TC.load(kept);
    const v = TC.view();
    expect(v.exile).toBe(true);
    // (the map's capital mark: Amsterdam's is Batavia's while the government is away; the C++ rows that read it are named below)
    expect(v.seats).toEqual(seatsMoved(g));
    expect(v.seats).toHaveLength(1);
    expect(g.regions[v.seats[0].to].name).toBe('Batavia');
    TC.endMonth();
    const h = loadGame(TC.save().text)!;
    expect(h.nations.NED.alive).toBe(true);
    expect(h.regions[h.nations.NED.capital].name).toBe('Batavia');
    expect(h.corps.filter((c) => c.nat === 'NED' && !c.supplied)).toEqual([]);
  });
});
