// The second front by the map, the second half on the whole world (release 2; the computer opponent thread, 25
// December 2026). src/campaign/secondfront.ts 'plan', world.ts oceanShares, staff.ts planBeside, behind the switch
// g.flags.secondfront. The gate: off, America's shipping crosses the Atlantic at the table's share and every staff
// weighs its landing alone, as before. On, a staff that holds a plan for a second front ships its army across at
// the plan's share until its invasion army stands there, with the Pacific's runs as they were (the Pacific thread's
// terms of that night), and reckons its allies' invasion forces beside its own wave. The states are set by hand on
// the first day's chart; no war is played here. The plan itself, on Europe's chart: second-front-r2.test.ts.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { quayInTheatre, watchFirst, watchRelief } from '../src/campaign/ai';
import { STRENGTH, stands } from '../src/campaign/ashore';
import { addCorps, atWar, createGame, declareWar } from '../src/campaign/game';
import { setOpenings } from '../src/campaign/opening';
import { pacificRuns } from '../src/campaign/pacific';
import { SECONDFRONT, planFromKey, planKey, planOn, setSecondFront } from '../src/campaign/secondfront';
import { OPEN, abroadWatch, lodgment, planBeside, seaBase, startOpen } from '../src/campaign/staff';
import { STACK, type Corps, type Game, type PlanPhase, type Region } from '../src/campaign/types';
import { oceanShares, overseasOf, sailings, shoreOf } from '../src/campaign/world';

const P = SECONDFRONT.plan;
/**
 * The whole world moved by hand to the spring of 1943: Japan at war with America, Britain, the Dutch and the
 * dominions, Germany with America too, and the mainland of France Germany's to hold with nobody on it. Nobody plays.
 */
const war = (on: boolean, turn = 44, seed = 3): Game => {
  const g = startOpen(createGame(seed, null));
  setOpenings(g, true);
  g.turn = turn;
  for (const e of ['USA', 'UK', 'NED', 'AUS', 'NZL']) if (!atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
  if (!atWar(g, 'USA', 'GER')) declareWar(g, 'GER', 'USA');
  g.turn = turn;
  for (const r of g.regions) {
    if (r.owner !== 'FRA' || r.overseas) continue;
    r.ctrl = 'GER';
    for (const u of r.units) u.dead = true;
    r.units = [];
  }
  g.corps = g.corps.filter((c) => !c.dead);
  if (on) expect(setSecondFront(g, true)).toBe(true);
  return g;
};
/** A staff's plan against an enemy, read this month, by hand. */
const plan = (g: Game, nat: string, e: string): void => { g.flags[planKey(nat, e)] = g.turn + 1; g.flags[planFromKey(nat, e)] = g.turn + 1; };
let made = 0;
/** A fresh corps of a country set down in a province, at a share of its men. */
const put = (g: Game, nat: string, at: string, kind = 'inf', str = 1): Corps => {
  const c = addCorps(g, nat, `plan test ${++made}`, kind as Corps['kind'], 1, at, {});
  c.str = str;
  c.hold = false;
  return c;
};
const share = (rows: [string, number][], ocean: string): number => rows.find(([o]) => o === ocean)?.[1] ?? 0;

describe('The second front by the map, the plan: America\'s ships', () => {
  it('off, and on with no plan, the Atlantic run takes the table\'s share', () => {
    const off = war(false), on = war(true);
    const O = overseasOf(off, 'USA')!;
    const base = oceanShares(off, 'USA', O);
    expect(share(base, 'atlantic')).toBe(O.oceans.atlantic);
    expect(O.oceans.atlantic).toBeLessThan(P.atlantic);
    expect(oceanShares(on, 'USA', overseasOf(on, 'USA')!)).toEqual(base);
    // (The flags of a plan are nothing with the rule off.)
    plan(off, 'USA', 'GER');
    expect(planOn(off, 'USA', 'GER')).toBe(false);
    expect(oceanShares(off, 'USA', O)).toEqual(base);
  });

  it('on, a plan against an enemy across the Atlantic raises that run to the plan\'s share, and the Pacific\'s runs stand', () => {
    const off = war(false), g = war(true);
    const O = overseasOf(g, 'USA')!;
    const base = oceanShares(off, 'USA', O);
    plan(g, 'USA', 'GER');
    const now = oceanShares(g, 'USA', O);
    expect(now.map(([o]) => o)).toEqual(base.map(([o]) => o));
    for (const [o, x] of now) expect(x).toBe(o === 'atlantic' ? P.atlantic : share(base, o));
    // (The Pacific's own share of the ships is what it was, run for run.)
    expect(pacificRuns(g, 'USA')).toEqual(pacificRuns(off, 'USA'));
    expect(pacificRuns(g, 'USA').length).toBeGreaterThan(0);
    for (const [o, x] of pacificRuns(g, 'USA')) expect(share(now, o)).toBe(x);
    expect(sailings(g, 'USA', O)).toBeCloseTo(sailings(off, 'USA', O) + (P.atlantic - O.oceans.atlantic) * g.nations.USA.sealift, 9);
    // (The plan gone stale: the table again.)
    g.turn += P.stand;
    expect(oceanShares(g, 'USA', O)).toEqual(oceanShares(Object.assign(off, { turn: g.turn }), 'USA', O));
  });

  it('only for an enemy whose capital stands on the old chart, and never for the player\'s own country', () => {
    const off = war(false), g = war(true);
    const O = overseasOf(g, 'USA')!;
    const base = oceanShares(off, 'USA', O);
    plan(g, 'USA', 'JAP');
    expect(oceanShares(g, 'USA', O)).toEqual(base);
    plan(g, 'USA', 'GER');
    expect(share(oceanShares(g, 'USA', O), 'atlantic')).toBe(P.atlantic);
    // (The player's own ships are his to send: as with the rule off.)
    for (const w of [off, g]) w.human = 'USA';
    expect(share(oceanShares(g, 'USA', O), 'atlantic')).toBe(O.oceans.atlantic);
    expect(oceanShares(g, 'USA', O)).toEqual(oceanShares(off, 'USA', O));
    for (const w of [off, g]) w.human = null;
    // (Germany beaten: nobody stands across the Atlantic, and the table's sum works the Pacific as the table has it.)
    for (const w of [off, g]) w.nations.GER.alive = false;
    expect(oceanShares(g, 'USA', O)).toEqual(oceanShares(off, 'USA', O));
  });

  it('until its invasion army stands across the ocean, and no longer', () => {
    const off = war(false), g = war(true);
    const O = overseasOf(g, 'USA')!;
    const base = oceanShares(off, 'USA', O);
    plan(g, 'USA', 'GER');
    const across = (): number => g.corps.filter((c) => c.nat === 'USA' && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && shoreOf(c.reg) === 0).length;
    expect(shoreOf(g.byName.Cornwall.id)).toBe(0);
    while (across() < P.army - 1) put(g, 'USA', 'Cornwall');
    expect(share(oceanShares(g, 'USA', O), 'atlantic')).toBe(P.atlantic);
    // (Engineers and forts are no part of an invasion army.)
    put(g, 'USA', 'Cornwall', 'eng');
    expect(share(oceanShares(g, 'USA', O), 'atlantic')).toBe(P.atlantic);
    put(g, 'USA', 'Cornwall');
    expect(across()).toBe(P.army);
    expect(oceanShares(g, 'USA', O)).toEqual(base);
  });
});

describe('The second front by the map, the plan: allies under one plan', () => {
  /** A French harbour Germany holds that an American force in Cornwall can reach, and the value of that force there. */
  const beach = (g: Game): Region => g.byName.Brittany;
  const value = (g: Game, nat = 'UK'): number => planBeside(g, nat, 'GER')?.(beach(g)) ?? 0;

  it('no plan of the staff\'s own, the rule off, or the player\'s own country: nothing is reckoned beside its wave', () => {
    const g = war(true);
    for (let k = 0; k < 3; k++) put(g, 'USA', 'Cornwall');
    expect(planBeside(g, 'UK', 'GER')).toBeNull();
    plan(g, 'UK', 'GER');
    plan(g, 'USA', 'GER');
    expect(value(g)).toBeGreaterThan(0);
    g.human = 'UK';
    expect(planBeside(g, 'UK', 'GER')).toBeNull();
    g.human = null;
    setSecondFront(g, false);
    expect(planBeside(g, 'UK', 'GER')).toBeNull();
  });

  it('an ally\'s fit fighting corps on one harbour within a landing of the beach count as they would hold it, a harbourful at most', () => {
    const g = war(true);
    plan(g, 'UK', 'GER');
    plan(g, 'USA', 'GER');
    expect(beach(g).ctrl).toBe('GER');
    const none = value(g);
    const a = put(g, 'USA', 'Cornwall');
    const one = value(g);
    expect(one - none).toBeCloseTo(stands(g, a, beach(g)), 6);
    expect(one).toBeGreaterThan(none);
    // (Guns take no beach, and a corps short of its men is no part of the force.)
    put(g, 'USA', 'Cornwall', 'art');
    put(g, 'USA', 'Cornwall', 'inf', P.fit - 0.1);
    expect(value(g)).toBeCloseTo(one, 6);
    // (No more than a harbour holds, the strongest first.)
    const all = [a];
    for (let k = 0; k < STACK + 2; k++) all.push(put(g, 'USA', 'Cornwall'));
    const top = all.map((u) => stands(g, u, beach(g))).sort((p, q) => q - p).slice(0, Math.min(STACK, (STRENGTH?.months ?? 3) * g.nations.USA.sealift)).reduce((s, x) => s + x, 0);
    expect(value(g) - none).toBeCloseTo(top, 6);
    // (The ally sees the same of Britain's own force, each from its side.)
    expect(value(g, 'USA')).toBeGreaterThanOrEqual(0);
  });

  it('never the corps of an ally the player runs, nor of one not at war with that enemy', () => {
    const g = war(true);
    plan(g, 'UK', 'GER');
    plan(g, 'USA', 'GER');
    const none = value(g);
    for (let k = 0; k < 3; k++) put(g, 'USA', 'Cornwall');
    expect(value(g)).toBeGreaterThan(none);
    g.human = 'USA';
    expect(value(g)).toBeCloseTo(none, 6);
    g.human = null;
    g.nations.USA.atWar = g.nations.USA.atWar.filter((e) => e !== 'GER');
    g.nations.GER.atWar = g.nations.GER.atWar.filter((e) => e !== 'USA');
    expect(value(g)).toBeCloseTo(none, 6);
  });
});

const ids = (g: Game): string[] => Object.keys(g.nations);
/** A corps of so many divisions set down in a province, free to march. */
const corpsOf = (g: Game, nat: string, at: string, divs: number, kind = 'inf'): Corps => {
  const c = addCorps(g, nat, `plan test ${++made}`, kind as Corps['kind'], divs, at, {});
  c.hold = false;
  return c;
};
/** Britain's home army turned on Germany by hand, with or without a plan against him. */
const turned = (g: Game, planned: boolean): void => {
  g.flags['st:foe:UK'] = ids(g).indexOf('GER') + 1;
  g.flags['st:foeAt:UK'] = g.turn;
  if (planned) plan(g, 'UK', 'GER');
};

describe('The second front by the map, the plan: the landing force at home', () => {
  it('the quay is kept while the plan stands: the staff waits plan.wait months for a shut lane before it moves; with no plan, or the rule off, it moves at once', () => {
    const months = (on: boolean, planned: boolean): string[] => {
      const g = war(on);
      turned(g, planned);
      const first = seaBase(g, 'UK')!;
      expect(first.name).not.toBe('London');
      // (The quay it had: London, from which no lane is open to the shores it may land on.)
      g.flags['st:quay:UK'] = g.byName.London.id + 1;
      g.flags['st:quayAt:UK'] = g.turn;
      const out = [first.name];
      for (let m = 0; m <= P.wait!; m++) { out.push(seaBase(g, 'UK')!.name); g.turn++; }
      return out;
    };
    const kept = months(true, true);
    expect(P.wait).toBeGreaterThan(0);
    expect(kept.slice(1, 1 + P.wait!)).toEqual(Array(P.wait).fill('London'));
    expect(kept[1 + P.wait!]).toBe(kept[0]);
    const off = months(false, true);
    expect(off.slice(1)).toEqual(Array(P.wait! + 1).fill(off[0]));
    expect(months(true, false)).toEqual(off);
  });

  it('the watch is relieved only for a staff that fills an invasion quay while its home commands cover the guard it reckons', () => {
    const g = war(true);
    turned(g, true);
    // (No guard reckoned: no floor at home, no relief.)
    expect(watchRelief(g, 'UK')).toBe(false);
    // (Five home commands hold in place on the first day's chart: London, Kent, Hampshire, Yorkshire, Lothian.)
    g.flags['st:guard:UK'] = 5;
    expect(watchRelief(g, 'UK')).toBe(true);
    g.flags['st:guard:UK'] = 6;
    expect(watchRelief(g, 'UK')).toBe(false);
    g.flags['st:guard:UK'] = 1;
    expect(watchRelief(g, 'UK')).toBe(true);
    // (No plan and no reading: no invasion quay. The player's own country. The rule off.)
    delete g.flags[planKey('UK', 'GER')];
    expect(watchRelief(g, 'UK')).toBe(false);
    plan(g, 'UK', 'GER');
    g.human = 'UK';
    expect(watchRelief(g, 'UK')).toBe(false);
    g.human = null;
    expect(watchRelief(g, 'UK')).toBe(true);
    setSecondFront(g, false);
    expect(watchRelief(g, 'UK')).toBe(false);
  });

  it('under a relief a harbour keeps its brigades, a home command stands for the harbour it holds, and a corps stays only until a brigade comes', () => {
    const g = war(true);
    const lancs = g.byName.Lancashire, london = g.byName.London;
    const corps = corpsOf(g, 'UK', 'Lancashire', 3), brigade = corpsOf(g, 'UK', 'Lancashire', 1, 'mg');
    // (No relief: whoever the watch counts, in the order it had them.)
    expect(watchFirst(lancs, 'UK', [corps, brigade], false)).toEqual([corps, brigade]);
    // (A relief: the brigade and nobody a landing force is counted in. With no brigade there yet, the corps.)
    expect(watchFirst(lancs, 'UK', [corps, brigade], true)).toEqual([brigade]);
    expect(watchFirst(lancs, 'UK', [corps], true)).toEqual([corps]);
    // (A corps short of its men is no part of a landing force: it stands the watch and the fit one goes.)
    const thin = corpsOf(g, 'UK', 'Lancashire', 3);
    thin.str = P.fit - 0.1;
    expect(watchFirst(lancs, 'UK', [corps, thin], true)).toEqual([thin]);
    // (London's home command, two divisions that hold in place, is London's watch.)
    const guest = corpsOf(g, 'UK', 'London', 3);
    expect(london.units.some((u) => u.nat === 'UK' && u.hold && u.divs >= 2)).toBe(true);
    expect(watchFirst(london, 'UK', [guest], true)).toEqual([]);
    expect(watchFirst(london, 'UK', [guest], false)).toEqual([guest]);
  });
});

/**
 * Britain at war with Italy on the whole world, Italian Africa left with nobody on it (the oases nobody marched on),
 * and four British corps of two divisions at Alexandria: the army of the Nile with nobody left to fight.
 */
const desert = (on: boolean, since = 30, italians: string | null = null): Game => {
  const g = startOpen(createGame(3, null));
  setOpenings(g, true);
  g.turn = since;
  if (!atWar(g, 'UK', 'ITA')) declareWar(g, 'ITA', 'UK');
  g.turn = 44;
  for (const r of g.regions) if (r.owner === 'ITA' && r.overseas) { for (const u of r.units) u.dead = true; r.units = []; }
  g.corps = g.corps.filter((c) => !c.dead);
  for (let k = 0; k < 4; k++) corpsOf(g, 'UK', 'Alexandria', 2);
  if (italians) corpsOf(g, 'ITA', italians, 2);
  if (on) expect(setSecondFront(g, true)).toBe(true);
  return g;
};
/** The quay Britain's staff names for its army abroad and the enemy it names it against. */
const named = (g: Game): { quay: string | null; foe: string | null } => {
  const quay = seaBase(g, 'UK', 1)?.name ?? null;
  return { quay, foe: ids(g)[(g.flags['st:foe:UK:o'] ?? 0) - 1] ?? null };
};

describe('The second front by the map, the plan: the armies abroad', () => {
  it('off, ground that touches the enemy\'s is all front and none of its harbours is a quay; on, a harbour far from his troops is', () => {
    expect(named(desert(false))).toEqual({ quay: null, foe: null });
    expect(named(desert(true))).toEqual({ quay: 'Alexandria', foe: 'ITA' });
    // (Told to a measuring tool why no quay is named; nothing is told in play.)
    const why: string[] = [];
    abroadWatch.tell = (e) => { if (e.nat === 'UK') why.push(e.why); };
    try { seaBase(desert(false), 'UK', 1); } finally { abroadWatch.tell = null; }
    expect(why.some((w) => /^no lane from \d+ quiet harbours$/.test(w))).toBe(true);
  });

  it('a quay is named for corps that can make a landing force: worn corps and guns are no force', () => {
    // (Every British corps abroad at half its men: a crossing counts none of them, and no quay is named for them.)
    const worn = desert(true);
    for (const c of worn.corps) if (c.nat === 'UK' && worn.regions[c.reg].overseas) c.str = 0.5;
    expect(P.fit).toBeGreaterThan(0.5);
    expect(named(worn)).toEqual({ quay: null, foe: null });
    // (The four at Alexandria filled up again: the quay is theirs.)
    const fit = desert(true);
    for (const c of fit.corps) if (c.nat === 'UK' && fit.regions[c.reg].overseas) c.str = fit.byName.Alexandria.units.includes(c) ? 1 : 0.5;
    expect(named(fit)).toEqual({ quay: 'Alexandria', foe: 'ITA' });
    // (And the same four as artillery: guns take no beach.)
    const guns = desert(true);
    for (const c of guns.corps) if (c.nat === 'UK' && guns.regions[c.reg].overseas) { if (guns.byName.Alexandria.units.includes(c)) c.kind = 'art'; else c.str = 0.5; }
    expect(named(guns).quay).not.toBe('Alexandria');
  });

  it('his troops within plan.clear marches of a harbour: no quay there; far off, it is one', () => {
    expect(P.clear).toBeGreaterThan(3);
    // (Italians at Bardia, four marches from Alexandria: the army of the Nile has work, and a harbour farther off is named.)
    expect(named(desert(true, 30, 'Bardia')).quay).not.toBe('Alexandria');
    // (At Tripoli, the breadth of Libya away.)
    expect(named(desert(true, 30, 'Tripoli'))).toMatchObject({ quay: 'Alexandria', foe: 'ITA' });
  });

  it('on, the map says whether the army abroad has work left, and an enemy fought last month may be named; off, a quiet season is asked', () => {
    // (War with Italy for a month: by the quiet season nobody is named against him.)
    expect(named(desert(false, 43))).toEqual({ quay: null, foe: null });
    expect(named(desert(true, 43))).toEqual({ quay: 'Alexandria', foe: 'ITA' });
  });

  it('a landing on a mainland is the ground within plan.far marches of its harbour: a front farther off is no business of the beach', () => {
    // (Britain ashore in the Cotentin on the first day's chart: France's ground runs from there to the German frontier.)
    const lodged = (on: boolean): Game => { const g = desert(on); g.byName.Cotentin.ctrl = 'UK'; g.flags['st:lodged:UK:o'] = g.byName.Cotentin.id + 1; return g; };
    expect(P.far).toBeGreaterThanOrEqual(15);
    expect(lodgment(lodged(false), 'UK', 1)?.at.name).toBe('Cotentin');
    expect(lodgment(lodged(true), 'UK', 1)?.at.name).toBe('Cotentin');
    // (The same frontier counted as too far: on, the landing is over; off, the table's number is not read.)
    const was = P.far;
    try {
      P.far = 2;
      expect(lodgment(lodged(true), 'UK', 1)).toBeNull();
      expect(lodgment(lodged(false), 'UK', 1)?.at.name).toBe('Cotentin');
      // (No number: no limit.)
      P.far = 0;
      expect(lodgment(lodged(true), 'UK', 1)?.at.name).toBe('Cotentin');
    } finally { P.far = was; }
  });

  it('a landing in a colony overseas is the ground near its harbour: short only against the enemy army next to it, and over once no enemy ground is near', () => {
    const lodged = (on: boolean, italians: string | null = null): Game => { const g = desert(on, 30, italians); g.flags['st:lodged:UK:o'] = g.byName.Berbera.id + 1; return g; };
    const short = (g: Game): boolean | null => lodgment(g, 'UK', 1)?.short ?? null;
    // (Off: fifteen divisions are asked for in Somaliland as for a lodgment in France, with nobody to fight.)
    const off = lodged(false);
    expect(short(off)).toBe(true);
    expect(short(lodged(true))).toBe(false);
    // (On: twice the enemy army next to its ground, open.json 'descent.feed'. Two Italian divisions in the next colony.)
    const on = lodged(true, 'Bender Cassim');
    expect(short(on)).toBe(true);
    corpsOf(on, 'UK', 'Berbera', 3);
    expect(short(on)).toBe(true);
    corpsOf(on, 'UK', 'Berbera', 3);
    expect(short(on)).toBe(false);
    // (His troops at the other end of Africa are no business of this beach.)
    expect(short(lodged(true, 'Tripoli'))).toBe(false);
    // (East Africa in British hands: the landing is over. Off, the ground runs on to Libya, its harbours are those
    // of half a continent, and it is short still.)
    const done = lodged(true, 'Tripoli');
    for (const g of [off, done]) for (const r of g.regions) if (r.owner === 'ITA' && r.overseas && r.name !== 'Tripoli') r.ctrl = 'UK';
    expect(lodgment(done, 'UK', 1)).toBeNull();
    const wide = lodgment(off, 'UK', 1)!;
    expect(wide.short).toBe(true);
    expect(wide.ports.length).toBeGreaterThan(20);
    // (A landing on a mainland is reckoned as it always was.)
    const main = (on: boolean): unknown => { const g = desert(on); g.byName.Marseille.ctrl = 'UK'; g.flags['st:lodged:UK'] = g.byName.Marseille.id + 1; const l = lodgment(g, 'UK'); return l && { short: l.short, ports: l.ports.map((x) => x.name) }; };
    expect(main(true)).toEqual(main(false));
    expect(main(false)).not.toBeNull();
  });

  it('the quay of the army abroad on a theatre\'s ground is a staging place of the theatre\'s own plan; nothing changes with the rule off or no quay named', () => {
    const g = desert(true);
    const tobruk = g.byName.Tobruk, ground = new Set([tobruk.id, g.byName.Alexandria.id]);
    const ph: PlanPhase = { from: 0, to: 99, posture: 'defend' };
    // (No quay named.)
    expect(quayInTheatre(g, 'UK', ph, ground)).toBe(ph);
    tobruk.ctrl = 'UK';
    g.flags['st:quay:UK:o'] = tobruk.id + 1;
    g.flags['st:quayAt:UK:o'] = g.turn;
    const got = quayInTheatre(g, 'UK', ph, ground)!;
    expect(got.staging).toEqual({ Tobruk: OPEN.descent.force });
    expect(got.posture).toBe('defend');
    expect(ph.staging).toBeUndefined();
    // (A staging place of the theatre's already: the larger force stands. No phase: one that defends and keeps the quay.)
    expect(quayInTheatre(g, 'UK', { ...ph, staging: { Tobruk: OPEN.descent.force + 2, Cairo: 1 } }, ground)!.staging).toEqual({ Tobruk: OPEN.descent.force + 2, Cairo: 1 });
    expect(quayInTheatre(g, 'UK', null, ground)).toMatchObject({ posture: 'defend', staging: { Tobruk: OPEN.descent.force } });
    // (A theatre that is leaving, a quay on other ground, a quay named a season ago, a quay lost, the rule off: as it was.)
    const going: PlanPhase = { ...ph, posture: 'redeploy' };
    expect(quayInTheatre(g, 'UK', going, ground)).toBe(going);
    expect(quayInTheatre(g, 'UK', ph, new Set([g.byName.Alexandria.id]))).toBe(ph);
    g.flags['st:quayAt:UK:o'] = g.turn - 3;
    expect(quayInTheatre(g, 'UK', ph, ground)).toBe(ph);
    g.flags['st:quayAt:UK:o'] = g.turn;
    tobruk.ctrl = 'ITA';
    expect(quayInTheatre(g, 'UK', ph, ground)).toBe(ph);
    tobruk.ctrl = 'UK';
    // (A quay beside the theatre: Hurghada on the Red Sea is three marches from Cairo by Minya and the Faiyum, and four
    // from Alexandria. Within three marches of the theatre's ground over friendly ground it is the theatre's to fill;
    // a march farther, or with the roads to it in enemy hands, it is not.)
    const hurghada = g.byName.Hurghada;
    g.flags['st:quay:UK:o'] = hurghada.id + 1;
    expect(quayInTheatre(g, 'UK', ph, new Set([g.byName.Cairo.id]))!.staging).toEqual({ Hurghada: OPEN.descent.force });
    expect(quayInTheatre(g, 'UK', ph, new Set([g.byName.Alexandria.id]))).toBe(ph);
    const roads = hurghada.nb.map((j) => g.regions[j]);
    for (const r of roads) r.ctrl = 'ITA';
    expect(quayInTheatre(g, 'UK', ph, new Set([g.byName.Cairo.id]))).toBe(ph);
    for (const r of roads) r.ctrl = 'UK';
    g.flags['st:quay:UK:o'] = tobruk.id + 1;
    setSecondFront(g, false);
    expect(quayInTheatre(g, 'UK', ph, ground)).toBe(ph);
    expect(quayInTheatre(g, 'UK', null, ground)).toBeNull();
    g.flags['st:quay:UK:o'] = hurghada.id + 1;
    expect(quayInTheatre(g, 'UK', ph, new Set([g.byName.Cairo.id]))).toBe(ph);
  });
});
