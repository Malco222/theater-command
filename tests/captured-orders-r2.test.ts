// Captured orders (release 2; Brian, 23 December 2026 02:52Z, "keep going" on the idea as it was put to him: overrun an
// enemy headquarters and for one month see his real plan as arrows on the map; he can capture yours the same way; the
// computer honestly uses only what it captured, same fog). src/campaign/captured.ts, data/campaign/captured.json,
// behind the switch g.flags.captured. The gate: off, a general lost with his corps takes his orders with him, nothing
// is written and nothing read. On, the country that beat him holds them until the end of the month after: it sees the
// loser's side's provinces round the place, the corps there are identified, a dummy army there is seen through, and
// where the loser is a computer staff and the captor the player, the staff's plan is copied for him to read. The same
// roll that takes the general takes the orders: the war's dice fall as they did.
import { afterEach, describe, expect, it } from 'vitest';
import { CAPTURED, capturedHelp, capturedOn, ordersHeld, ordersSeen, ordersTaken, ordersView, ordersWatch, planArrows, planOf, planWords, setCaptured, ordersWonLine } from '../src/campaign/captured';
import { afterBattle } from '../src/campaign/commanders';
import { allied, atWar, createGame, declareWar } from '../src/campaign/game';
import { SIGHT, corpsKnown, sightOf } from '../src/campaign/intel';
import { loadGame, saveGame } from '../src/campaign/save';
import { fieldCtrl } from '../src/campaign/siege';
import { turnToDate } from '../src/core/ticket';
import { buildDummy, dummiesOf, setDummyRule } from '../src/campaign/spyops';
import { setLiesRule } from '../src/campaign/spyreport';
import { startOpen } from '../src/campaign/staff';
import { setStaffChecks } from '../src/campaign/staffchecks';
import { enemyDummies, setStaffDummy } from '../src/campaign/staffdummy';
import { setStaffFog, staffKnows } from '../src/campaign/staffknows';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { BattleReport, Corps, Game, General, Ghost, OrdersPlan } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

afterEach(() => { ordersWatch.tell = null; });

/**
 * A grand campaign the player leads (seed 3), his first month open, at war with Germany, captured orders on from the
 * war's first day or off: Germany's month came before his, so on, its orders of that month are noted.
 */
function opened(me = 'FRA', on = true, seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  if (on) setCaptured(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, me, 'GER')) declareWar(g, 'GER', me);
  // (The Polish generals Germany took in that first month are not these tests' subject: each starts with no orders in anybody's hands.)
  delete g.intel.taken;
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const field = (g: Game, nat: string, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort');
/** A general of a nation's to lose (any on its list: the orders are his, whichever corps he rode with). */
const general = (g: Game, nat: string): General => {
  const gen = g.generals.find((x) => x.nat === nat && x.status === 'active');
  expect(gen, `a general of ${nat}`).toBeDefined();
  return gen!;
};
/** A battle's report, as much of it as the rule reads. */
const report = (g: Game, at: number, attNat: string, defNat: string): BattleReport => ({
  id: 9001, turn: g.turn, week: 1, region: at, regionName: g.regions[at].name, attNat, defNat, attackers: [], defenders: [],
  lines: [], aPower: 1, dPower: 1, odds: 3, level: 'Decisive victory', taken: true, attLost: 0, defLost: 0, prisoners: 0,
} as unknown as BattleReport);
/** A German-held province beside French ground where a German field corps stands. */
function germanFrontier(g: Game): number {
  const r = g.regions.find((x) => x.ctrl === 'GER' && field(g, 'GER', x.id).length > 0 && x.nb.some((j) => g.regions[j].ctrl === 'FRA'));
  expect(r, 'a German province on the French frontier').toBeDefined();
  return r!.id;
}
/** A French-held province beside German ground where a French field corps stands. */
function frenchFrontier(g: Game): number {
  const r = g.regions.find((x) => x.ctrl === 'FRA' && field(g, 'FRA', x.id).length > 0 && x.nb.some((j) => g.regions[j].ctrl === 'GER'));
  expect(r, 'a French province on the German frontier').toBeDefined();
  return r!.id;
}
/** How many provinces lie between two. */
function steps(g: Game, from: number, to: number): number {
  const d = new Map<number, number>([[from, 0]]);
  let ring = [from];
  while (ring.length && !d.has(to)) {
    const next: number[] = [];
    for (const i of ring) for (const j of g.regions[i].nb) if (!d.has(j)) { d.set(j, d.get(i)! + 1); next.push(j); }
    ring = next;
  }
  return d.get(to) ?? -1;
}
/** The player takes a German general's orders at a place. */
function take(g: Game, at: number): void {
  ordersTaken(g, general(g, 'GER'), field(g, 'GER', at)[0], report(g, at, 'FRA', 'GER'), 'FRA');
}

describe('Captured orders: the switch', () => {
  it('is off as a war opens, and off nothing is written or read', () => {
    const g = opened('FRA', false);
    expect(capturedOn(g)).toBe(false);
    const at = germanFrontier(g), before = saveGame(g), sight = Array.from(sightOf(g));
    take(g, at);
    expect(g.intel.taken).toBeUndefined();
    expect(saveGame(g)).toBe(before);
    expect(Array.from(sightOf(g))).toEqual(sight);
    expect(ordersHeld(g, 'FRA')).toEqual([]);
    expect(ordersView(g)).toEqual([]);
    expect(capturedHelp(g)).toMatch(/are off/);
  });

  it('turned off again forgets every set of orders in anybody\'s hands', () => {
    const g = opened();
    take(g, germanFrontier(g));
    expect(g.intel.taken?.FRA?.length).toBe(1);
    expect(setCaptured(g, false)).toBe(true);
    expect(g.intel.taken).toBeUndefined();
    expect(g.flags.captured).toBeUndefined();
    expect(capturedHelp(g)).toMatch(/are off/);
    expect(setCaptured(g, true)).toBe(true);
    expect(ordersHeld(g, 'FRA')).toEqual([]);
    expect(capturedHelp(g)).toMatch(/are on/);
  });

  it('needs a war between the two, and a captor that is not the loser', () => {
    const g = opened();
    const at = germanFrontier(g), c = field(g, 'GER', at)[0];
    ordersTaken(g, general(g, 'GER'), c, report(g, at, 'GER', 'GER'), 'GER');
    const friend = Object.keys(g.nations).find((n) => n !== 'GER' && g.nations[n].alive && !atWar(g, n, 'GER'))!;
    ordersTaken(g, general(g, 'GER'), c, report(g, at, friend, 'GER'), friend);
    expect(g.intel.taken).toBeUndefined();
  });
});

describe('Captured orders: the player takes a staff\'s', () => {
  it('names the loser\'s side\'s provinces round the place, and no others', () => {
    const g = opened();
    const at = germanFrontier(g);
    take(g, at);
    const o = g.intel.taken!.FRA[0];
    expect(o.from).toBe('GER');
    expect(o.at).toBe(at);
    expect(o.turn).toBe(g.turn);
    expect(o.until).toBe(g.turn + CAPTURED.months);
    expect(o.seen).toContain(at);
    expect(o.seen.length).toBeGreaterThan(1);
    for (const id of o.seen) {
      const r = g.regions[id];
      expect(allied(g, 'GER', fieldCtrl(g, r)) || allied(g, 'GER', r.ctrl), r.name).toBe(true);
      expect(steps(g, at, id), r.name).toBeLessThanOrEqual(CAPTURED.reach);
    }
    expect(ordersSeen(g, 'FRA').sort((a, b) => a - b)).toEqual(o.seen);
  });

  it('shows him those provinces whole until the end of the month after, then no longer', () => {
    const g = opened();
    const at = germanFrontier(g), before = sightOf(g);
    take(g, at);
    const seen = g.intel.taken!.FRA[0].seen, deep = seen.filter((id) => before[id] !== SIGHT.full);
    expect(deep.length, 'a province named that he did not see whole before').toBeGreaterThan(0);
    let s = sightOf(g);
    for (const id of seen) expect(s[id], g.regions[id].name).toBe(SIGHT.full);
    // A man standing there sees the provinces beside it too: one further is seen whole as well.
    const beyond = g.regions.filter((r) => !seen.includes(r.id) && r.nb.some((j) => seen.includes(j)));
    for (const r of beyond) expect(s[r.id], r.name).toBe(SIGHT.full);
    g.turn += CAPTURED.months;
    s = sightOf(g);
    for (const id of seen) expect(s[id], g.regions[id].name).toBe(SIGHT.full);
    g.turn += 1;
    s = sightOf(g);
    for (const id of deep) expect(s[id], g.regions[id].name).toBe(before[id]);
    expect(ordersHeld(g, 'FRA')).toEqual([]);
    expect(ordersView(g)).toEqual([]);
  });

  it('identifies the corps the orders name, as an agent\'s count would', () => {
    const g = opened();
    const at = germanFrontier(g), before = sightOf(g);
    const hidden = (): Corps[] => g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.reg >= 0 && before[c.reg] !== SIGHT.full);
    take(g, at);
    const seen = g.intel.taken!.FRA[0].seen, named = hidden().filter((c) => seen.includes(c.reg));
    expect(named.length, 'German corps named that he did not see whole').toBeGreaterThan(0);
    for (const c of named) {
      expect(corpsKnown(g, c).level, c.name).toBe('exact');
      expect(g.intel.how?.[c.id], c.name).toBe('agent');
    }
    // The orders are a count of that day: the month after next, with the sight gone, a dated report is what is left.
    g.turn += CAPTURED.months + 1;
    const stale = named.filter((c) => sightOf(g)[c.reg] !== SIGHT.full);
    expect(stale.length).toBeGreaterThan(0);
    for (const c of stale) expect(corpsKnown(g, c).level, c.name).toBe('report');
  });

  it('copies the orders the staff last gave, says them in a sentence, and tells him in the month\'s news', () => {
    const g = opened();
    const at = germanFrontier(g), plan = planOf(g, 'GER');
    expect(plan, 'Germany\'s orders of the war\'s first month, noted as it gave them').not.toBeNull();
    expect(plan!.issued).toBe(g.turn);
    expect(plan!.posture).toBe('attack');
    expect(plan!.enemies).toContain('POL');
    const news = g.headlines.length;
    take(g, at);
    const o = g.intel.taken!.FRA[0];
    expect(o.plan).toEqual(plan);
    expect(planWords(g, 'GER', o.plan!)).toMatch(/^Dated September 1939, they show Germany on the offensive against /);
    const line = g.headlines.slice(news).find((h) => h.head?.startsWith('Orders captured'));
    expect(line, 'a titled line of news').toBeDefined();
    expect(line!.text).toContain(planWords(g, 'GER', o.plan!));
    expect(line!.text).toContain(general(g, 'GER').name);
    expect(line!.nat).toBe('GER');
    expect(line!.region).toBe(at);
    const v = ordersView(g);
    expect(v.length).toBe(1);
    expect(v[0].from).toBe('GER');
    expect(v[0].line).toContain(planWords(g, 'GER', o.plan!));
    expect(v[0].seen).toEqual(o.seen);
    expect(v[0].arrows).toEqual(planArrows(g, 'GER', o.plan!));
    // The copy does not follow the staff: what it orders next month is not in his hands.
    const kept = JSON.stringify(o.plan);
    g.intel.issued!.GER.posture = 'defend';
    g.intel.issued!.GER.targets.length = 0;
    expect(JSON.stringify(g.intel.taken!.FRA[0].plan)).toBe(kept);
  });

  it('his own result card says so at once: one sentence on the battle that took them, and on no other', () => {
    const g = opened();
    const at = germanFrontier(g);
    const rep = report(g, at, 'FRA', 'GER');
    expect(ordersWonLine(g, rep), 'a battle that took no orders adds nothing').toBe('');
    const gen = general(g, 'GER');
    ordersTaken(g, gen, field(g, 'GER', at)[0], rep, 'FRA');
    expect(rep.orders).toBe(gen.name);
    const o = g.intel.taken!.FRA[0];
    const line = ordersWonLine(g, rep);
    expect(line).toContain(`${gen.name}'s orders were taken with him`);
    expect(line).toContain(`until the end of ${turnToDate(o.until).label}`);
    expect(line).toContain(`the German army round ${g.regions[at].name}`);
    // (The arrows are named only where the map draws some.)
    expect(/the arrows on it/.test(line)).toBe(planArrows(g, 'GER', o.plan!).length > 0);
    // A second battle at the same place that month takes no second set, and its card says nothing of orders.
    const again = report(g, at, 'FRA', 'GER');
    ordersTaken(g, gen, field(g, 'GER', at)[0], again, 'FRA');
    expect(again.orders).toBeUndefined();
    expect(ordersWonLine(g, again)).toBe('');
    // A staff's capture marks no report (only the player has a result card), and with the switch off nothing is said.
    const his = report(g, frenchFrontier(g), 'GER', 'FRA');
    ordersTaken(g, general(g, 'FRA'), field(g, 'FRA', his.region)[0], his, 'GER');
    expect(his.orders).toBeUndefined();
    setCaptured(g, false);
    expect(ordersWonLine(g, rep)).toBe('');
  });

  it('the 3D result card is given that sentence: the bridge hands it on with every battle, and the card adds it', () => {
    // (The card of a fought battle is built from the report, its price and who paid, never from the note: found when
    // the Mac's picture steps were written. The ribbon that stands for the card on the map reads the same words.)
    const bridge = readFileSync('unreal/TheaterCommand/Rules/campaign-bridge.ts', 'utf8');
    const gives = bridge.match(/price: report \? priceLine\(s, report\) : '',[^\n]*/g) ?? [];
    expect(gives.length).toBe(4);
    // (Since 26 December 2026 with what else a battle decides, a country's fall and the world's: besideCard.)
    for (const g of gives) expect(g).toContain("orders: report ? besideCard(s, report) : '',");
    expect(bridge.match(/^const besideCard = .*$/m)![0]).toContain('ordersWonLine(s, r)');
    const src = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/';
    expect(readFileSync(`${src}CampaignSession.cpp`, 'utf8')).toContain('TryGetStringField(TEXT("orders"), Out.OrdersWon)');
    const card = readFileSync(`${src}CampaignPlayerController.cpp`, 'utf8');
    const at = card.indexOf('Cost += TEXT("  ") + Result.OrdersWon;');
    expect(at).toBeGreaterThan(0);
    expect(card.indexOf('FaceOff.ResultDetail = FText::FromString(Outcome + TEXT("  ") + Cost);')).toBeGreaterThan(at);
  });

  it('orders older than last month\'s are no orders: he reads the armies and no plan', () => {
    const g = opened();
    const at = germanFrontier(g);
    g.turn += 1;
    expect(planOf(g, 'GER')?.issued).toBe(g.turn - 1);
    g.turn += 1;
    expect(planOf(g, 'GER')).toBeNull();
    const news = g.headlines.length;
    take(g, at);
    expect(g.intel.taken!.FRA[0].plan).toBeNull();
    const line = g.headlines.slice(news).find((h) => h.head?.startsWith('Orders captured'))!;
    expect(line.text).not.toMatch(/they show/);
    expect(ordersView(g)[0].line).toMatch(/They name the German armies round /);
    expect(ordersView(g)[0].arrows).toEqual([]);
  });

  it('noting a staff\'s orders as it gives them changes no order: the same month with the switch on and off is the same war', () => {
    const strip = (x: Game): string => {
      const s = JSON.parse(saveGame(x));
      delete s.intel.issued;
      delete s.intel.taken;
      delete s.flags.captured;
      return JSON.stringify(s);
    };
    const month = (x: Game): Game => {
      endHuman(x);
      for (let k = 0; !humanUp(x) && k < 400; k++) stepAI(x);
      return x;
    };
    const on = month(opened('FRA', true)), off = month(opened('FRA', false));
    expect(on.turn).toBe(2);
    expect(Object.keys(on.intel.issued ?? {})).toContain('GER');
    expect(on.intel.issued!.GER.issued).toBe(2);
    expect(off.intel.issued).toBeUndefined();
    expect(off.intel.taken).toBeUndefined();
    expect(strip(on)).toBe(strip(off));
  });

  it('a country at peace on the defensive has no orders noted, and the player never has', () => {
    const g = opened();
    expect(g.intel.issued?.FRA).toBeUndefined();
    for (const [nat, p] of Object.entries(g.intel.issued ?? {})) {
      const idle = p.posture === 'defend' && !g.nations[nat].atWar.length && !p.hold.length && !p.declare.length && !p.landings.length && !p.fast.length;
      expect(idle, nat).toBe(false);
    }
    expect(planOf(g, 'FRA')).toBeNull();
  });

  it('sees through a dummy army the staff set out in a province the orders name', () => {
    const g = opened();
    setDummyRule(g, true);
    setLiesRule(g, true);
    setStaffDummy(g, true);
    const at = germanFrontier(g);
    const ghost: Ghost = { id: 7001, nat: 'GER', reg: at, corps: 3, divs: 9, kind: 'inf', by: 0, turn: g.turn, eyes: true, dummy: g.turn + 3 };
    (g.intel.ghosts ??= []).push(ghost);
    expect(enemyDummies(g, 'GER').map((x) => x.id)).toContain(7001);
    let told = 0;
    ordersWatch.tell = (e) => { told += e.dummies; };
    take(g, at);
    expect(enemyDummies(g, 'GER').filter((y) => !y.out).length).toBe(0);
    const x = g.intel.ghosts!.find((y) => y.id === 7001)!;
    expect(x.out?.how).toBe('orders');
    expect(x.out?.turn).toBe(g.turn);
    expect(x.out?.text).toMatch(/dummy army/);
    expect(told).toBe(1);
  });
});

describe('Captured orders: a staff takes the player\'s', () => {
  it('sees his armies round the place for the month, by the same rule, and reads no plan', () => {
    const g = opened();
    setStaffFog(g, true);
    const at = frenchFrontier(g), c = field(g, 'FRA', at)[0], before = sightOf(g, 'GER');
    const news = g.headlines.length;
    ordersTaken(g, general(g, 'FRA'), c, report(g, at, 'GER', 'FRA'), 'GER');
    const o = g.intel.taken!.GER[0];
    expect(o.from).toBe('FRA');
    expect(o.plan).toBeNull();
    for (const id of o.seen) expect(allied(g, 'FRA', g.regions[id].ctrl) || allied(g, 'FRA', fieldCtrl(g, g.regions[id])), g.regions[id].name).toBe(true);
    const deep = o.seen.filter((id) => before[id] !== SIGHT.full);
    expect(deep.length, 'a French province the German staff did not see whole before').toBeGreaterThan(0);
    const s = sightOf(g, 'GER');
    for (const id of o.seen) expect(s[id], g.regions[id].name).toBe(SIGHT.full);
    // Its own book of reports has the corps there (the enemy under your fog): nothing it did not capture.
    const named = g.corps.filter((u) => u.nat === 'FRA' && !u.dead && deep.includes(u.reg));
    expect(named.length).toBeGreaterThan(0);
    for (const u of named) expect(staffKnows(g, 'GER', u).level, u.name).toBe('exact');
    // He is told, with a title, and it is not his own map that changes.
    const line = g.headlines.slice(news).find((h) => h.head?.startsWith('Your orders are captured'));
    expect(line, 'a titled line of news').toBeDefined();
    expect(line!.text).toContain('German staff');
    expect(ordersView(g)).toEqual([]);
    g.turn += CAPTURED.months + 1;
    const later = sightOf(g, 'GER');
    for (const id of deep) expect(later[id], g.regions[id].name).toBe(before[id]);
  });

  it('sees through a dummy army of his in a province the orders name', () => {
    const g = opened();
    setDummyRule(g, true);
    setStaffChecks(g, true);
    g.nations.FRA.pp = 40;
    const at = frenchFrontier(g);
    expect(buildDummy(g, 'FRA', at)).not.toBeNull();
    expect(dummiesOf(g, 'FRA').length).toBe(1);
    let told = 0;
    ordersWatch.tell = (e) => { told += e.dummies; };
    ordersTaken(g, general(g, 'FRA'), field(g, 'FRA', at)[0], report(g, at, 'GER', 'FRA'), 'GER');
    expect(told).toBe(1);
    expect(dummiesOf(g, 'FRA').length).toBe(0);
    expect(g.headlines.some((h) => /orders the German staff captured/.test(h.text))).toBe(true);
  });
});

describe('Captured orders: between two staffs', () => {
  it('the captor sees and identifies, nobody reads a plan, and the player hears nothing', () => {
    const g = opened();
    setStaffFog(g, true);
    if (!atWar(g, 'GER', 'POL')) declareWar(g, 'GER', 'POL');
    const r = g.regions.find((x) => x.ctrl === 'GER' && field(g, 'GER', x.id).length > 0 && x.nb.some((j) => g.regions[j].ctrl === 'POL'))!;
    const news = g.headlines.length, mine = Array.from(sightOf(g));
    ordersTaken(g, general(g, 'GER'), field(g, 'GER', r.id)[0], report(g, r.id, 'POL', 'GER'), 'POL');
    const o = g.intel.taken!.POL[0];
    expect(o.plan).toBeNull();
    const s = sightOf(g, 'POL');
    for (const id of o.seen) expect(s[id], g.regions[id].name).toBe(SIGHT.full);
    expect(g.headlines.length).toBe(news);
    // Poland is no ally of France's as this war opens, or it is: either way France's own map is the map it was unless they are allied.
    if (!allied(g, 'POL', 'FRA')) expect(Array.from(sightOf(g))).toEqual(mine);
    expect(ordersView(g)).toEqual([]);
  });
});

describe('Captured orders: the same roll that takes the general', () => {
  it('a general taken or killed with his corps loses his orders; one who gets away keeps them', () => {
    const base = opened();
    const at = germanFrontier(base);
    const fates: Record<string, number> = {};
    for (let k = 1; k <= 40; k++) {
      const g = clone(base);
      const c = field(g, 'GER', at)[0], gen = general(g, 'GER');
      gen.corps = c.id;
      c.general = gen.id;
      c.dead = true;
      const rep = report(g, at, 'FRA', 'GER');
      rep.defenders = [{ name: c.name, nat: 'GER', kind: c.kind, divs: c.divs, men: 30000, lost: 30000, fate: 'destroyed' }];
      afterBattle(g, rep, g.regions[at], 3, [], [], [c], [gen], `luck${k}`);
      const taken = g.intel.taken?.FRA?.length ?? 0;
      fates[gen.status] = (fates[gen.status] ?? 0) + 1;
      if (gen.status === 'captured' || gen.status === 'dead') {
        expect(taken, `luck${k}: ${gen.status}`).toBe(1);
        expect(g.intel.taken!.FRA[0].general).toBe(gen.name);
        expect(g.intel.taken!.FRA[0].corps).toBe(c.name);
      } else expect(taken, `luck${k}: ${gen.status}`).toBe(0);
    }
    expect(fates.captured ?? 0, 'some were taken').toBeGreaterThan(0);
    expect(fates.active ?? 0, 'some got away').toBeGreaterThan(0);
  });

  it('with the switch off the same battles end the same way and no orders change hands', () => {
    const on = opened('FRA', true), off = opened('FRA', false);
    const at = germanFrontier(on);
    for (let k = 1; k <= 12; k++) {
      const out = [on, off].map((base) => {
        const g = clone(base);
        const c = field(g, 'GER', at)[0], gen = general(g, 'GER');
        gen.corps = c.id;
        c.general = gen.id;
        c.dead = true;
        const rep = report(g, at, 'FRA', 'GER');
        rep.defenders = [{ name: c.name, nat: 'GER', kind: c.kind, divs: c.divs, men: 30000, lost: 30000, fate: 'destroyed' }];
        afterBattle(g, rep, g.regions[at], 3, [], [], [c], [gen], `luck${k}`);
        return { status: gen.status, taken: g.intel.taken };
      });
      expect(out[1].status, `luck${k}`).toBe(out[0].status);
      expect(out[1].taken).toBeUndefined();
    }
  });
});

describe('Captured orders: the plan in words and arrows', () => {
  const blank = (over: Partial<OrdersPlan>): OrdersPlan => ({ issued: 1, posture: 'defend', name: '', enemies: [], targets: [], main: [], axis: [], gather: [], fast: [], hold: [], declare: [], landings: [], abandon: [], ...over });

  /** A French-held province with German field corps standing in German ground beside it. */
  const faced = (g: Game): number => {
    const own = (j: number): number => field(g, 'GER', j).filter((u) => u.town === undefined).length;
    const r = g.regions.find((x) => x.ctrl === 'FRA' && x.nb.some((j) => allied(g, 'GER', fieldCtrl(g, g.regions[j])) && own(j) > 0));
    expect(r, 'a French province German field corps stand beside').toBeDefined();
    return r!.id;
  };

  it('a blow is drawn from the province beside its target where most of that army stands', () => {
    const g = opened();
    const to = faced(g);
    const doors = g.regions[to].nb.filter((j) => allied(g, 'GER', fieldCtrl(g, g.regions[j])));
    const most = Math.max(...doors.map((j) => field(g, 'GER', j).filter((u) => u.town === undefined).length));
    const p = blank({ posture: 'attack', name: 'The offensive against France', enemies: ['FRA'], targets: [to], main: [to] });
    const arrows = planArrows(g, 'GER', p);
    expect(arrows.length).toBe(1);
    expect(arrows[0].to).toBe(to);
    expect(arrows[0].kind).toBe('blow');
    expect(arrows[0].nat).toBe('GER');
    expect(doors).toContain(arrows[0].from);
    expect(arrows[0].corps).toBe(most);
    expect(planWords(g, 'GER', p)).toMatch(/^Dated September 1939, they show Germany on the offensive against France: the blow is to fall on /);
    expect(planWords(g, 'GER', p)).toContain(g.regions[to].name);
  });

  it('draws no arrow from ground where none of that army\'s own corps stands: an ally\'s bound is the ally\'s to march', () => {
    const g = opened();
    const to = faced(g);
    // Italy's staff names the same place: no Italian corps stands beside it.
    expect(g.regions[to].nb.every((j) => field(g, 'ITA', j).length === 0)).toBe(true);
    expect(planArrows(g, 'ITA', blank({ posture: 'attack', enemies: ['FRA'], targets: [to], main: [to] })).filter((a) => a.to === to)).toEqual([]);
  });

  it('says what is still to take: a blow whose places have fallen presses on to the rest of its bound', () => {
    const g = opened();
    const to = faced(g), own = germanFrontier(g);
    const pressed = planWords(g, 'GER', blank({ posture: 'attack', enemies: ['FRA'], main: [own], targets: [own, to] }));
    expect(pressed).toMatch(/its first objectives are taken, and it presses on towards /);
    expect(pressed).toContain(g.regions[to].name);
    const done = planWords(g, 'GER', blank({ posture: 'attack', enemies: ['FRA'], main: [own], targets: [own] }));
    expect(done).toMatch(/the places it names, .*, are taken\./);
    expect(planWords(g, 'GER', blank({ posture: 'attack', enemies: ['FRA', 'UK', 'SOV'] }))).toBe('Dated September 1939, they show Germany on the offensive against France, the United Kingdom and the Soviet Union: no place is named.');
  });

  it('a target the staff already holds, or has no ground beside any more, draws nothing', () => {
    const g = opened();
    const own = germanFrontier(g);
    expect(planArrows(g, 'GER', blank({ posture: 'attack', targets: [own], main: [own] }))).toEqual([]);
    const far = g.regions.find((r) => r.ctrl === 'FRA' && r.nb.every((j) => !allied(g, 'GER', fieldCtrl(g, g.regions[j]))))!;
    expect(planArrows(g, 'GER', blank({ posture: 'attack', targets: [far.id], main: [far.id] }))).toEqual([]);
  });

  it('never draws more arrows than the rule allows', () => {
    const g = opened();
    const targets = g.regions.filter((r) => r.ctrl === 'FRA' && r.nb.some((j) => allied(g, 'GER', fieldCtrl(g, g.regions[j])))).map((r) => r.id);
    const all = g.regions.filter((r) => !allied(g, 'GER', r.ctrl) && r.nb.some((j) => allied(g, 'GER', fieldCtrl(g, g.regions[j])))).map((r) => r.id);
    expect(all.length).toBeGreaterThan(CAPTURED.arrows);
    expect(targets.length).toBeGreaterThan(0);
    expect(planArrows(g, 'GER', blank({ posture: 'attack', targets: all })).length).toBe(CAPTURED.arrows);
  });

  it('a main effort says when it strikes, a defence what it keeps back, a build-up where it gathers', () => {
    const g = opened();
    const to = frenchFrontier(g), home = germanFrontier(g), cap = g.nations.GER.capital;
    const effort = planWords(g, 'GER', blank({ posture: 'attack', name: 'The spring offensive towards Sedan', enemies: ['FRA'], targets: [to], main: [to], massing: true, strike: 2, last: 4 }));
    expect(effort).toMatch(/^Dated September 1939, they show Germany's main effort, the spring offensive towards Sedan: the blow is to fall on /);
    expect(effort).toMatch(/Its army masses in September 1939 and strikes from October 1939, until December 1939\./);
    const under = planWords(g, 'GER', blank({ posture: 'attack', name: 'The spring offensive towards Sedan', targets: [to], main: [to], strike: 1, last: 3 }));
    expect(under).toMatch(/Its attacks are under way, until /);
    const stand = planWords(g, 'GER', blank({ hold: [{ at: cap, corps: 5 }] }));
    expect(stand).toBe(`Dated September 1939, they show Germany standing on the defensive: no attack is ordered. Five corps at ${g.regions[cap].name} are to be kept back.`);
    const build = planWords(g, 'GER', blank({ posture: 'redeploy', name: 'Building up: the stroke in the west', gather: [home], fast: [home], enemies: ['FRA'] }));
    expect(build).toMatch(/^Dated September 1939, they show a stroke being built up: the stroke in the west\. Its army is gathering round /);
    expect(build).toMatch(/, the fast troops at /);
    const gather = planArrows(g, 'GER', blank({ posture: 'redeploy', gather: [home], fast: [home], enemies: ['FRA'] }));
    expect(gather.length).toBeGreaterThan(0);
    for (const a of gather) { expect(a.from).toBe(home); expect(a.kind).toBe('gather'); expect(g.regions[a.to].ctrl).toBe('FRA'); }
  });

  it('names a landing, ground to be given up and a war to come, and draws the landing', () => {
    const g = opened();
    const shore = g.regions.find((r) => r.ctrl === 'FRA' && r.seas.length > 0)!;
    const from = germanFrontier(g);
    const p = blank({ landings: [{ from, to: shore.id }], abandon: [from], declare: ['SOV'] });
    const w = planWords(g, 'GER', p);
    expect(w).toMatch(/A landing is ordered from the sea at (the )?/);
    expect(w).toContain(`${shore.name}. `);
    expect(w).toContain(`${g.regions[from].name} is to be given up before the road home is cut.`);
    expect(w).toContain('They speak of war with ');
    const a = planArrows(g, 'GER', p);
    expect(a).toEqual([{ from, to: shore.id, nat: 'GER', kind: 'landing', corps: field(g, 'GER', from).filter((u) => u.town === undefined).length }]);
  });
});

describe('Captured orders: kept with the war', () => {
  it('a saved war opens with the orders still in hand', () => {
    const g = opened();
    take(g, germanFrontier(g));
    const again = clone(g);
    expect(again.intel.taken).toEqual(g.intel.taken);
    expect(capturedOn(again)).toBe(true);
    expect(ordersView(again)).toEqual(ordersView(g));
    expect(Array.from(sightOf(again))).toEqual(Array.from(sightOf(g)));
  });

  it('two generals lost in one battle are one set of orders, and a second place the same month says the plan once', () => {
    const g = opened();
    const at = germanFrontier(g), news = g.headlines.length;
    take(g, at);
    take(g, at);
    expect(g.intel.taken!.FRA.length).toBe(1);
    expect(g.headlines.slice(news).filter((h) => h.head?.startsWith('Orders captured')).length).toBe(1);
    const other = g.regions.find((r) => r.id !== at && r.ctrl === 'GER' && field(g, 'GER', r.id).length > 0)!;
    take(g, other.id);
    expect(g.intel.taken!.FRA.length).toBe(2);
    const lines = g.headlines.slice(news).filter((h) => h.head?.startsWith('Orders captured'));
    expect(lines.length).toBe(2);
    expect(lines[0].text).toMatch(/they show Germany/);
    expect(lines[1].text).not.toMatch(/they show Germany/);
    expect(lines[1].text).toMatch(/They are the orders taken /);
    // One plan: its arrows are drawn once.
    const v = ordersView(g);
    expect(v.length).toBe(2);
    expect(v[1].arrows).toEqual([]);
    expect(v[0].arrows).toEqual(planArrows(g, 'GER', g.intel.taken!.FRA[1].plan!));
  });

  it('orders past their month are dropped as new ones come', () => {
    const g = opened();
    const at = germanFrontier(g);
    take(g, at);
    g.turn += CAPTURED.months + 1;
    take(g, at);
    expect(g.intel.taken!.FRA.length).toBe(1);
    expect(g.intel.taken!.FRA[0].turn).toBe(g.turn);
  });
});

describe('Captured orders: the 3D game', () => {
  it('has the switch, the ship row (off until Brian says yes), the Options row and the view the table reads', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', seed: 3 });
    expect(tc.view().captured).toBe(false);
    expect(tc.view().orders).toEqual([]);
    const on = tc.act('capturedrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Captured orders are on: /);
    expect(tc.view().captured).toBe(true);
    const off = tc.act('capturedrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/^Captured orders are off: /);
    expect(tc.view().captured).toBe(false);
    tc.r2Ship(['capturedrule']);
    expect(tc.view().captured).toBe(true);
    const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("capturedorders"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("capturedrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("capturedrule"), TEXT("Captured orders")');
    expect(pc).toContain('else if (Id == TEXT("capturedrule"))');
    expect(pc).toContain('Held->GetView().OrdersArrows');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bCaptured = false;');
    const cs = readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8');
    expect(cs).toContain('TryGetBoolField(TEXT("captured"), Out.bCaptured)');
    expect(cs).toContain('TryGetArrayField(TEXT("orders"), OrdersHeld)');
  });

  it('gives the table each set of orders in hand with its arrows in the watch\'s own shape, and lists them in the intelligence report', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', seed: 3 });
    tc.act('capturedrule:on');
    tc.act('liesrule:on');
    const g = loadGame(tc.save().text)!;
    if (!atWar(g, 'FRA', 'GER')) declareWar(g, 'GER', 'FRA');
    // Germany's orders as its staff would note them: a blow on a French province its own corps stand beside.
    const own = (j: number): number => field(g, 'GER', j).filter((u) => u.town === undefined).length;
    const to = g.regions.find((x) => x.ctrl === 'FRA' && x.nb.some((j) => allied(g, 'GER', fieldCtrl(g, g.regions[j])) && own(j) > 0))!;
    (g.intel.issued ??= {}).GER = { issued: g.turn, posture: 'attack', name: 'The offensive against France', enemies: ['FRA'], targets: [to.id], main: [to.id], axis: [], gather: [], fast: [], hold: [], declare: [], landings: [], abandon: [] };
    take(g, germanFrontier(g));
    expect(tc.load(saveGame(g))).toBeTruthy();
    const v = tc.view();
    expect(v.orders.length).toBe(1);
    expect(v.orders[0].from).toBe('GER');
    expect(v.orders[0].line).toMatch(/they show Germany on the offensive against France: the blow is to fall on /);
    expect(v.orders[0].arrows.length).toBe(1);
    expect(v.orders[0].arrows[0]).toMatchObject({ kind: 'move', to: to.id, nat: 'GER', war: true, divs: null, plan: 'blow' });
    expect(v.orders[0].arrows[0].corps).toBeGreaterThan(0);
    // (The intelligence report is the False reports rule's page: with that rule on, the orders in hand are listed there.)
    const page = tc.page('spyreport', -1);
    expect(page.id).toBe('spyreport');
    const sec = page.sections.find((x: { heading: string }) => x.heading === 'CAPTURED ORDERS');
    expect(sec, 'the report lists the orders in hand').toBeDefined();
    expect(sec.rows.length).toBe(1);
    expect(sec.rows[0].lines[0]).toBe(v.orders[0].line);
    tc.act('capturedrule:off');
    expect(tc.view().orders).toEqual([]);
    expect(tc.page('spyreport', -1).sections.some((x: { heading: string }) => x.heading === 'CAPTURED ORDERS')).toBe(false);
  });
});
