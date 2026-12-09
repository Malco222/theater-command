// Three more ideas for a town (release 2; Brian 9 December 2026 20:49Z "yes to add", confirmed 23:02Z: each ON with its
// own Options switch; src/campaign/buildings.ts, data/campaign/buildings.json '_next').
// 1. Towns that grow: a busy home town opens a new building plot after so many months.
// 2. Town governors: a builder (sooner), a merchant (more money) or a hard-liner (order), paid once, a few per country.
// 3. Air-raid shelters: dug once, they halve the chance a raid brings one of the town's buildings down.
// Off, nothing of any of them is read.
import { describe, expect, it } from 'vitest';
import {
  CIVIC, appointGovernor, bombBuildings, buyShelter, civicAI, civicPrice, civicSum, governorName, governorOf, governorsMost, governorsOf,
  growTowns, growthOf, grownAt, hallShare, hardLinerAt, hasShelter, plotsOf, setBombed, setGovernors, setShelters, setTownsGrow,
  townMoney, whyNotGovernor, whyNotShelter,
} from '../src/campaign/buildings';
import { openDamage } from '../src/campaign/citydamage';
import { createGame } from '../src/campaign/game';
import { MORALE, moraleMonth } from '../src/campaign/morale';
import { startOpen } from '../src/campaign/staff';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const grand = (human = 'GER'): Game => startOpen(createGame(5, human));
const capital = (g: Game, nat: string): Region => g.regions[g.nations[nat].capital];
const setLevel = (g: Game, line: string, r: Region, lv: number): void => {
  g.flags['cv:any'] = 1;
  if (lv > 0) g.flags[`cv:${line}:${r.id}`] = lv; else delete g.flags[`cv:${line}:${r.id}`];
};
const LINES = ['market', 'school', 'hall', 'camp', 'hospital', 'farm'];
/** Every plot of the town built, at this level. */
const fillTown = (g: Game, r: Region, lv: number): void => { const n = plotsOf(g, r); for (let i = 0; i < n; i++) setLevel(g, LINES[i], r, lv); };

describe('three more ideas for a town, switched off', () => {
  it('reads nothing: no growth, no governors, no shelters', () => {
    const g = grand();
    const b = capital(g, 'GER');
    fillTown(g, b, 3);
    const plots = plotsOf(g, b);
    g.flags[`cvg:${b.id}`] = 2;
    g.flags[`gov:${b.id}`] = 2;
    g.flags[`govn:${b.id}`] = Object.keys(g.nations).indexOf('GER') + 1;
    g.flags[`cvs:${b.id}`] = 1;
    expect(plotsOf(g, b)).toBe(plots);
    expect(grownAt(g, b.id)).toBe(0);
    expect(growthOf(g, b.id)).toBeNull();
    for (let k = 0; k < 20; k++) expect(growTowns(g, 'GER')).toEqual([]);
    expect(governorOf(g, b)).toBeNull();
    expect(governorsOf(g, 'GER')).toEqual([]);
    expect(whyNotGovernor(g, 'GER', b.id, 'merchant')).toMatch(/switched off/);
    expect(hasShelter(g, b.id)).toBe(false);
    expect(whyNotShelter(g, 'GER', b.id)).toMatch(/switched off/);
    const l = CIVIC.lines.find((x) => x.id === 'school')!;
    expect(civicPrice(g, l, b.id, 1).months).toBe(l.months[0]);
  });
});

describe('towns that grow', () => {
  it('a busy home town opens a plot after the months it needs, up to the most', () => {
    const g = grand();
    const b = capital(g, 'GER');
    setTownsGrow(g, true);
    const plots = plotsOf(g, b);
    // one plot still free: not busy, no counting
    for (let i = 0; i < plots - 1; i++) setLevel(g, LINES[i], b, 3);
    expect(growthOf(g, b.id)).toMatchObject({ grown: 0, counting: false });
    for (let k = 0; k < CIVIC.grow.months + 2; k++) growTowns(g, 'GER');
    expect(grownAt(g, b.id)).toBe(0);
    // every plot built, but at level 1: still not busy
    fillTown(g, b, 1);
    expect(growthOf(g, b.id)!.counting).toBe(false);
    // at level 2 on average it counts
    fillTown(g, b, CIVIC.grow.levels);
    expect(growthOf(g, b.id)!.counting).toBe(true);
    for (let k = 0; k < CIVIC.grow.months - 1; k++) expect(growTowns(g, 'GER').some((x) => x.region === b.id)).toBe(false);
    expect(growthOf(g, b.id)).toMatchObject({ counted: CIVIC.grow.months - 1, left: 1 });
    const grew = growTowns(g, 'GER').find((x) => x.region === b.id)!;
    expect(grew.words).toMatch(/has grown: a new building plot is open there\./);
    expect(plotsOf(g, b)).toBe(plots + 1);
    expect(grownAt(g, b.id)).toBe(1);
    // the new plot is free, so the town is no longer busy until it is built on
    expect(growthOf(g, b.id)!.counting).toBe(false);
    // build on every plot again and it grows again, up to the most
    for (let round = 0; round < 4; round++) {
      fillTown(g, b, CIVIC.grow.levels);
      for (let k = 0; k < CIVIC.grow.months; k++) growTowns(g, 'GER');
    }
    expect(grownAt(g, b.id)).toBe(CIVIC.grow.most);
    expect(growthOf(g, b.id)!.full).toBe(true);
    // switched off, the plots are not counted (and come back on again)
    setTownsGrow(g, false);
    expect(plotsOf(g, b)).toBe(plots);
    setTownsGrow(g, true);
    expect(plotsOf(g, b)).toBe(plots + CIVIC.grow.most);
  });

  it('a town held by an enemy does not grow', () => {
    const g = grand();
    const b = capital(g, 'GER');
    setTownsGrow(g, true);
    fillTown(g, b, 3);
    b.ctrl = 'FRA';
    for (let k = 0; k < CIVIC.grow.months + 1; k++) { growTowns(g, 'GER'); growTowns(g, 'FRA'); }
    expect(grownAt(g, b.id)).toBe(0);
  });
});

describe('town governors', () => {
  it('a country keeps one and one more for every few home towns; each paid once', () => {
    const g = grand();
    setGovernors(g, true);
    const n = g.nations.GER, b = capital(g, 'GER');
    n.pp = 500;
    const home = g.regions.filter((r) => r.ctrl === 'GER' && r.owner === 'GER');
    const most = governorsMost(g, 'GER');
    expect(most).toBe(CIVIC.governors.least + Math.floor(home.length / CIVIC.governors.per));
    const before = n.pp;
    expect(appointGovernor(g, 'GER', b.id, 'merchant')).toBe(true);
    expect(n.pp).toBeCloseTo(before - CIVIC.governors.cost, 6);
    expect(governorOf(g, b)).toBe('merchant');
    expect(whyNotGovernor(g, 'GER', b.id, 'merchant')).toMatch(/already governs/);
    // a name from the country's list, the same each time it is read
    expect(governorName(g, b)).toMatch(/\S+ \S+/);
    expect(governorName(g, b)).toBe(governorName(g, b));
    // fill the rest
    for (const r of home) if (governorsOf(g, 'GER').length < most && !governorOf(g, r)) appointGovernor(g, 'GER', r.id, 'builder');
    expect(governorsOf(g, 'GER')).toHaveLength(most);
    const spare = home.find((r) => !governorOf(g, r))!;
    expect(whyNotGovernor(g, 'GER', spare.id, 'builder')).toMatch(/Every governor your country can keep is named/);
    // replacing one where one serves is always allowed
    expect(whyNotGovernor(g, 'GER', b.id, 'builder')).toBeNull();
    expect(appointGovernor(g, 'GER', b.id, 'builder')).toBe(true);
    expect(governorOf(g, b)).toBe('builder');
  });

  it('a builder puts buildings up in two-thirds of the time; a merchant makes the town pay more', () => {
    const g = grand();
    setGovernors(g, true);
    const b = capital(g, 'GER');
    g.nations.GER.pp = 500;
    const l = CIVIC.lines.find((x) => x.id === 'school')!;
    const plain = civicPrice(g, l, b.id, 2).months;
    appointGovernor(g, 'GER', b.id, 'builder');
    expect(civicPrice(g, l, b.id, 2).months).toBe(Math.max(1, Math.round(plain * CIVIC.governors.builder.time)));
    if (plain >= 3) expect(civicPrice(g, l, b.id, 2).months).toBeLessThan(plain);
    setLevel(g, 'market', b, 2);
    setLevel(g, 'hall', b, 1);
    const money = townMoney(g, b), commerce = civicSum(g, 'GER').commerce;
    appointGovernor(g, 'GER', b.id, 'merchant');
    expect(townMoney(g, b) / money).toBeCloseTo(1 + CIVIC.governors.merchant.money, 6);
    expect(civicSum(g, 'GER').commerce).toBeGreaterThan(commerce);
  });

  it('a hard-liner holds morale in his town and makes conquered ground pay more; he goes when the town changes hands', () => {
    const g = grand();
    setGovernors(g, true);
    const b = capital(g, 'GER');
    g.nations.GER.pp = 500;
    expect(appointGovernor(g, 'GER', b.id, 'hard')).toBe(true);
    expect(hardLinerAt(g, b)).toBe(true);
    // a shaken corps in his town feels it; a confident one does not need it
    const c = g.corps.find((x) => x.nat === 'GER' && !x.dead)!;
    c.reg = b.id;
    c.mor = MORALE.level - 0.2;
    moraleMonth(g, c, { owed: 0, cold: false });
    expect((c.mw ?? []).some((e) => e[0] === 'governor')).toBe(true);
    c.mor = MORALE.level + 0.2;
    moraleMonth(g, c, { owed: 0, cold: false });
    expect((c.mw ?? []).some((e) => e[0] === 'governor')).toBe(false);
    // conquered ground: a French town held by Germany with a German hard-liner pays a larger share
    const paris = capital(g, 'FRA');
    paris.ctrl = 'GER';
    const share = hallShare(g, paris);
    expect(appointGovernor(g, 'GER', paris.id, 'hard')).toBe(true);
    expect(hallShare(g, paris)).toBeCloseTo(share + CIVIC.governors.hard.occupied, 6);
    // it changes hands: no governor any more, for either side
    paris.ctrl = 'FRA';
    expect(governorOf(g, paris)).toBeNull();
    expect(governorsOf(g, 'GER')).not.toContain(paris.id);
  });
});

describe('air-raid shelters', () => {
  it('need bombed buildings and a town, are paid once, and halve the chance a raid brings a building down', () => {
    const g = grand();
    setShelters(g, true);
    const b = capital(g, 'GER');
    g.nations.GER.pp = 500;
    expect(whyNotShelter(g, 'GER', b.id)).toMatch(/Bombed buildings is off/);
    openDamage(g, true);
    setBombed(g, true);
    expect(whyNotShelter(g, 'GER', b.id)).toBeNull();
    const count = (): number => {
      let hits = 0;
      for (let k = 0; k < 240; k++) {
        setLevel(g, 'market', b, 2);
        for (const l of CIVIC.lines) delete g.flags[`cvr:${l.id}:${b.id}`];
        if (bombBuildings(g, b, CIVIC.bombed.full + k)) hits++;
      }
      return hits;
    };
    const open = count();
    const before = g.nations.GER.pp;
    expect(buyShelter(g, 'GER', b.id)).toBe(true);
    expect(g.nations.GER.pp).toBeCloseTo(before - CIVIC.shelters.cost, 6);
    expect(hasShelter(g, b.id)).toBe(true);
    expect(whyNotShelter(g, 'GER', b.id)).toMatch(/has its shelters/);
    const dug = count();
    expect(dug / open).toBeGreaterThan(CIVIC.shelters.cut * 0.6);
    expect(dug / open).toBeLessThan(CIVIC.shelters.cut * 1.4);
  });
});

describe('the computer', () => {
  it('digs shelters where it was bombed lately and names governors in its richest towns', () => {
    const g = grand('GER');
    openDamage(g, true);
    setBombed(g, true);
    setShelters(g, true);
    setGovernors(g, true);
    const fra = g.nations.FRA, paris = capital(g, 'FRA');
    setLevel(g, 'market', paris, 2);
    g.flags[`dmgt:${paris.id}`] = g.turn; // bombed this month (citydamage.ts' lastHit)
    fra.pp = 900;
    g.flags['cvb:FRA'] = 200;
    civicAI(g, 'FRA', 0);
    expect(governorsOf(g, 'FRA')).toEqual([paris.id]);
    expect(governorOf(g, paris)).toBe('merchant');
    expect(hasShelter(g, paris.id)).toBe(true);
    // one a month: a second French town is not given a governor in the same month
    civicAI(g, 'FRA', 0);
    expect(governorsOf(g, 'FRA').length).toBeLessThanOrEqual(governorsMost(g, 'FRA'));
  });
});

describe('the BUILD board and the switches (3D bridge)', () => {
  it('ships ON through the release 2 list; the board offers a governor and shelters and says how the town grows', () => {
    TC().start({ human: 'GER', view: 'grand', world: true, from: 1 });
    const v = TC().r2Ship(['secondyardrule', 'towntitlesrule', 'bombedbuildingsrule', 'townsgrowrule', 'governorsrule', 'sheltersrule']);
    expect(v).not.toBeNull();
    expect(v).toMatchObject({ townsGrow: true, governors: true, shelters: true });
    const b = TC().buildBoard(-1);
    expect(b.grown).toBe(0);
    expect(b.grow).toMatch(/grows a new plot after 9 months/);
    const keys = b.extras.map((x: { key: string }) => x.key);
    expect(keys).toContain('governor');
    const gov = b.extras.find((x: { key: string }) => x.key === 'governor');
    expect(gov).toMatchObject({ has: false, says: '' });
    expect(gov.line).toMatch(/^None here yet\. You have named 0 of the \d+ your country can keep\.$/);
    expect(gov.choices.map((c: { label: string }) => c.label)).toEqual(['BUILDER', 'MERCHANT', 'HARD-LINER']);
    expect(gov.choices[1]).toMatchObject({ cost: CIVIC.governors.cost * 100, on: false });
    const r = TC().act(gov.choices[1].act, b.region);
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(/a merchant, now governs/);
    const after = TC().buildBoard(-1).extras.find((x: { key: string }) => x.key === 'governor');
    expect(after).toMatchObject({ has: true, says: '' });
    expect(after.choices[1].on).toBe(true);
    expect(after.line).toMatch(/a merchant: the town earns more\./);
    // the yard is one of the same row of things
    expect(keys).toContain('yard');
    const yard = b.extras.find((x: { key: string }) => x.key === 'yard');
    expect(yard.choices[0]).toMatchObject({ label: 'SECOND YARD', cost: CIVIC.yard.cost * 100 });
    // shelters where bombed buildings is on (it needs damaged cities)
    const sh = TC().buildBoard(-1).extras.find((x: { key: string }) => x.key === 'shelter');
    expect(sh.choices[0]).toMatchObject({ label: 'SHELTERS', cost: CIVIC.shelters.cost * 100 });
    expect(TC().act(sh.choices[0].act, b.region).ok).toBe(true);
    expect(TC().buildBoard(-1).extras.find((x: { key: string }) => x.key === 'shelter')).toMatchObject({ has: true, says: 'AIR-RAID SHELTERS DUG' });
    // switched off from OPTIONS: gone from the board
    expect(TC().act('governorsrule:off', -1).view.governors).toBe(false);
    expect(TC().buildBoard(-1).extras.some((x: { key: string }) => x.key === 'governor')).toBe(false);
    expect(TC().act('townsgrowrule:off', -1).view.townsGrow).toBe(false);
    expect(TC().buildBoard(-1).grow).toBe('');
    expect(TC().act('sheltersrule:off', -1).view.shelters).toBe(false);
  });
});
