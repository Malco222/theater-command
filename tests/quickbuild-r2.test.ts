// Quick building (release 2, src/campaign/quickbuild.ts and lines.ts; Brian, 24 December 2026): every unit in one to
// three turns, a better one a turn more than its simpler kin, one thing at a time in each factory, a factory for every
// country and a short road to tanks, heavy tanks and gun crews for all.
import { describe, expect, it } from 'vitest';
import arsenal from '../data/campaign/arsenal.json';
import { addCorps, assess, createGame } from '../src/campaign/game';
import { offers, orderOffer, setQuick, type Offer } from '../src/campaign/arsenal';
import { BUDGET, cancelBuild, canRaiseKind, corpsKinds, courtOf, orderCorps, specOf } from '../src/campaign/economy';
import { freeLines, linesAt, busyLines } from '../src/campaign/lines';
import { QUICK } from '../src/campaign/quickbuild';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { antiTankParts } from '../src/campaign/support';
import { monthsFor, techById } from '../src/campaign/tech';
import { specialsOf } from '../src/campaign/traits';
import type { Game } from '../src/campaign/types';

const war = (nat = 'GER', on = true): Game => { const g = startOpen(createGame(7, nat)); if (on) setQuick(g, true); return g; };
const offer = (g: Game, nat: string, key: string, sel = -1): Offer => { const o = offers(g, nat, sel).find((x) => x.key === key); if (!o) throw new Error(`no offer ${key}`); return o; };
const learn = (g: Game, nat: string, ...ids: string[]): void => { g.nations[nat].tech!.done.push(...ids); };

describe('the switch', () => {
  it('is off unless it is set, and off no unit, price or time moves', () => {
    const a = war('GRE', false), b = war('GRE', false);
    setQuick(b, false);
    expect(saveGame(b)).toBe(saveGame(a));
    expect(offers(a, 'GRE').some((o) => o.key === 'corps:at' || o.key === 'elite:heavy' || o.key === 'abroad:arm')).toBe(false);
    expect(offer(a, 'GRE', 'corps:inf').months).toBe(specOf(a, 'inf')!.months);
    expect(specOf(a, 'inf')!.months).toBeGreaterThan(3);
  });
  it('goes on and off again, and gives its first factory and chest once, over a save too', () => {
    const g = war('GRE', false), n = g.nations.GRE, cap = g.regions[n.capital], had = n.pp;
    expect(cap.fac).toBe(0);
    setQuick(g, true);
    expect(cap.fac).toBe(QUICK.start.factories);
    expect(n.pp).toBe(had + QUICK.start.chest);
    setQuick(g, false); setQuick(g, true);
    expect(cap.fac).toBe(QUICK.start.factories);
    const back = loadGame(saveGame(g))!;
    setQuick(back, true);
    expect(back.regions[n.capital].fac).toBe(QUICK.start.factories);
    expect(back.nations.GRE.pp).toBe(n.pp);
  });
  it('gives a great power no gift', () => {
    const a = war('GER', false), pp = a.nations.GER.pp, fac = a.regions.map((r) => r.fac);
    setQuick(a, true);
    expect(a.nations.GER.pp).toBe(pp);
    expect(a.regions.filter((r) => r.owner === 'GER').every((r) => r.fac === fac[r.id])).toBe(true);
  });
});

describe('building times', () => {
  it('one to three turns for everything, battleships and carriers six', () => {
    const g = war('USA');
    for (const o of offers(g, 'USA')) expect(o.months, o.key).toBeLessThanOrEqual(['ship:bb', 'ship:cv'].includes(o.key) ? 6 : 3);
    expect(QUICK.turns.bb).toBe(6);
    expect(QUICK.turns.cv).toBe(6);
  });
  it('a better unit takes one turn more than its simpler kin', () => {
    const T = QUICK.turns;
    for (const [plain, better] of [['mot', 'arm'], ['inf', 'para'], ['ftr', 'bmr'], ['dd', 'ca'], ['mg', 'art']]) expect(T[better], better).toBe(T[plain] + 1);
    // Heavy tanks beside tanks, in a city without the four factories that speed both.
    const g = war('ROM');
    learn(g, 'ROM', 'tanks', 'mediums', 'heavies');
    g.regions[g.nations.ROM.capital].fac = 2;
    expect(offer(g, 'ROM', 'corps:arm').months).toBe(2);
    expect(offer(g, 'ROM', 'elite:heavy').months).toBe(3);
  });
  it('a city of four factories is a turn faster with what a factory makes, never under one', () => {
    const g = war('GER'), at = g.nations.GER.capital;
    expect(g.regions[at].fac).toBeGreaterThanOrEqual(QUICK.big.factories);
    expect(offer(g, 'GER', 'corps:arm', at).months).toBe(QUICK.turns.arm - 1);
    expect(offer(g, 'GER', 'corps:mot', at).months).toBe(1);
    expect(offer(g, 'GER', 'corps:inf', at).months).toBe(1);
    expect(offer(g, 'GER', 'para', at).months).toBe(QUICK.turns.para);
  });
  it('research that unlocks a unit takes three turns', () => {
    const g = war('GRE');
    expect(monthsFor(techById('tanks')!, g.turn, g)).toBe(3);
    expect(monthsFor(techById('airborne')!, g.turn, g)).toBe(3);
    expect(monthsFor(techById('heavies')!, g.turn, g)).toBe(QUICK.roads.heavies);
    expect(monthsFor(techById('tanks')!, g.turn)).toBeGreaterThan(3);
  });
});

describe('one unit in each factory', () => {
  it('a city of four factories takes four orders of tanks, the fifth goes to the next city', () => {
    const g = war('GER'), at = g.nations.GER.capital, r = g.regions[at];
    r.fac = 4; g.nations.GER.pp = 2000;
    for (let i = 0; i < 4; i++) expect(orderCorps(g, 'GER', 'arm', at), `order ${i + 1}`).not.toBeNull();
    expect(busyLines(g, 'GER').get(at)!.works).toBe(4);
    expect(freeLines(g, 'GER', r, 'works')).toBe(0);
    expect(orderCorps(g, 'GER', 'arm', at)).toBeNull();
    const next = offer(g, 'GER', 'corps:arm', at);
    expect(next.at).not.toBe(at);
    expect(next.why).toBeNull();
    // The town still trains a unit of foot beside them, one at a time.
    expect(orderCorps(g, 'GER', 'inf', at)).not.toBeNull();
    expect(orderCorps(g, 'GER', 'mg', at)).toBeNull();
    // An order called off frees its line.
    cancelBuild(g, 'GER', g.nations.GER.queue.find((b) => b.kind === 'arm')!.id);
    expect(freeLines(g, 'GER', r, 'works')).toBe(1);
  });
  it('a country with one factory reads when it is free again', () => {
    const g = war('ROM'), at = g.nations.ROM.capital;
    g.nations.ROM.pp = 500;
    expect(linesAt(g, 'ROM', g.regions[at]).works).toBe(1);
    expect(orderOffer(g, 'ROM', 'air:ftr', at)).not.toBeNull();
    expect(offer(g, 'ROM', 'corps:art', at).why).toMatch(/busy|free/i);
  });
});

describe('a road to better units for every country', () => {
  it('every country has a factory on the first day, or ground to put one on', () => {
    const g = war('GRE');
    const bare = Object.values(g.nations).filter((n) => n.alive && !n.dormant && n.capital >= 0 && g.regions[n.capital].owner === n.id && !g.regions.some((r) => r.owner === n.id && r.ctrl === n.id && r.fac > 0)).map((n) => n.id);
    expect(bare).toEqual([]);
  });
  it('the capital of a smaller power pays more, and most where the player runs it', () => {
    const g = war('GRE'), pay = (h: Game) => ['GRE', 'SWE', 'GER', 'ITA'].map((id) => courtOf(h, id));
    expect(pay(g)).toEqual([QUICK.court.player, QUICK.court.all, BUDGET.capital, BUDGET.capital]);
    expect(pay(war('ITA'))).toEqual([QUICK.court.all, QUICK.court.all, BUDGET.capital, QUICK.court.player]);
    expect(pay(war('GER'))).toEqual([QUICK.court.all, QUICK.court.all, BUDGET.capital, BUDGET.capital]);
    expect(pay(war('GRE', false))).toEqual([BUDGET.capital, BUDGET.capital, BUDGET.capital, BUDGET.capital]);
  });

  it('a small country pays less for its first factories', () => {
    const g = war('GRE'), full = (arsenal as unknown as { works: { factory: { cost: number } } }).works.factory.cost;
    const at = g.nations.GRE.capital, first = offer(g, 'GRE', 'work:factory', at).cost;
    expect(first).toBeLessThan(full);
    g.nations.GRE.pp = 500;
    expect(orderOffer(g, 'GRE', 'work:factory', at)).not.toBeNull();
    expect(offer(g, 'GRE', 'work:factory', at).cost).toBe(Math.min(full, first + QUICK.first.step));
  });
  it('with the Tank arm researched it builds tanks at home; before that it may buy a division abroad', () => {
    const g = war('GRE'); g.nations.GRE.pp = 500;
    expect(offer(g, 'GRE', 'corps:arm').tech).toBe('tanks');
    const o = offer(g, 'GRE', 'abroad:arm');
    expect(o.why).toBeNull();
    const b = orderOffer(g, 'GRE', 'abroad:arm')!;
    expect(b.kind).toBe('arm');
    expect(b.divs).toBe(QUICK.abroad.divs);
    learn(g, 'GRE', 'tanks');
    expect(offer(g, 'GRE', 'corps:arm').why).toBeNull();
  });
  it('heavy tanks are for all, after their research, in a city with two factories', () => {
    const g = war('GRE'), n = g.nations.GRE; n.pp = 900;
    expect(specialsOf(g, 'GRE').map((u) => u.id)).toEqual(['evzones', 'heavy']);
    learn(g, 'GRE', 'tanks', 'mediums');
    expect(offer(g, 'GRE', 'elite:heavy').tech).toBe('heavies');
    learn(g, 'GRE', 'heavies');
    expect(offer(g, 'GRE', 'elite:heavy').why).toMatch(/2 factories/);
    g.regions[n.capital].fac = 2;
    const b = orderOffer(g, 'GRE', 'elite:heavy')!;
    expect(b).toMatchObject({ kind: 'arm', elite: 'heavy', name: 'I Heavy Tank Corps' });
    // Its own Evzones are numbered and counted apart.
    expect(orderOffer(g, 'GRE', 'elite')!.elite).toBe('evzones');
    expect(offer(g, 'GRE', 'elite:heavy').note).toMatch(/1 of 4/);
  });
  it('Germany has one card for its heavy tanks, not two', () => {
    const keys = offers(war('GER'), 'GER').map((o) => o.key);
    expect(keys.filter((k) => k.startsWith('elite'))).toEqual(['elite']);
  });
  it('a captured factory builds tanks for the country that holds the town, once the town has settled', () => {
    const g = war('GER');
    const r = g.regions.find((x) => x.owner === 'POL' && x.fac > 0)!;
    r.ctrl = 'GER'; r.since = g.turn;
    for (const u of r.units) u.dead = true;
    r.units = [];
    expect(canRaiseKind(g, 'GER', r, 'arm')).toBe(false);
    r.since = g.turn - 12;
    expect(canRaiseKind(g, 'GER', r, 'arm')).toBe(true);
    expect(canRaiseKind(g, 'GER', r, 'inf')).toBe(false);
  });
});

describe('gun crews', () => {
  it('machine guns, mortars and anti-tank guns: one turn each, no factory, in every country', () => {
    const g = war('SUI'); g.nations.SUI.pp = 200;
    expect(corpsKinds(g)).toEqual(expect.arrayContaining(['mg', 'mor', 'at']));
    for (const k of ['mg', 'mor', 'at']) {
      const o = offer(g, 'SUI', `corps:${k}`);
      expect(o.why, k).toBeNull();
      expect(o.months, k).toBe(1);
    }
    expect(orderOffer(g, 'SUI', 'corps:at')!.name).toBe('1st Anti-Tank Brigade');
  });
  it('an anti-tank brigade blunts a tank attack on the card, and is named there', () => {
    const g = war('GER');
    const pol = g.corps.find((c) => c.nat === 'POL' && c.kind === 'inf' && !c.dead)!, at = g.regions[pol.reg];
    const mine = g.corps.filter((c) => c.nat === 'GER' && !c.dead);
    const tanks = mine.filter((c) => c.kind === 'arm').slice(0, 1), foot = mine.filter((c) => c.kind === 'inf').slice(0, 1);
    const before = assess(g, [...tanks, ...foot], at);
    addCorps(g, 'POL', 'Test anti-tank brigade', 'at', 1, at.id, {});
    const after = assess(g, [...tanks, ...foot], at);
    expect(after.faced!.antiTank!.strength).toBeGreaterThan(before.faced!.antiTank!.strength + 0.15);
    expect(after.faced!.toll.tanks).toBeGreaterThan(before.faced!.toll.tanks);
    expect(antiTankParts(after.faced!.antiTank!)).toContain('an anti-tank brigade');
    expect(after.A).toBeLessThan(before.A);
  });
});
