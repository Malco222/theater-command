// An island that goes back and forth gets a stronger guard each time it is fought for (release 2, 22 December 2026).
//
// On whole-world wars of 60 months Wake changed hands up to ten times and Midway six, about every second month: a
// division took the island, a base command of some 1,000 men came, the division sailed on, and the next boatload from
// the other side took it back. So an island taken from the sea a second time gets a guard of a third (0.35) of the
// largest force that has landed there, whoever landed it, from its owner's reserve: staff.ts againGuard, far-shores.json
// 'open.rear.again'. By cause and never by a date, one rule for every country, the player's own included.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import '../src/campaign/far-rows';
import shores from '../data/campaign/far-shores.json';
import { addCorps, assess, capture, createGame, declareWar, removeCorps } from '../src/campaign/game';
import { setStop } from '../src/campaign/history';
import { drawMen, menLeft } from '../src/campaign/manpower';
import { landCorps, landingOpts } from '../src/campaign/navy';
import { setShoreFree } from '../src/campaign/pacific';
import { againGuard, rearMonth, rearWatch, startOpen } from '../src/campaign/staff';
import type { Corps, Game, Region } from '../src/campaign/types';

const AGAIN = (shores as any).open.rear.again as { share: number; name: string; says: string };
const r2 = (x: number): number => Math.round(x * 100) / 100, r3 = (x: number): number => Math.round(x * 1000) / 1000;

const war = (human: string | null = null): Game => {
  const g = startOpen(createGame(3, human));
  setShoreFree(g, true);
  g.turn = 40;
  for (const e of ['USA', 'UK', 'NED', 'AUS', 'NZL']) declareWar(g, 'JAP', e);
  return g;
};
/** The island as a battle leaves it: nobody on it but `nat`, and `nat`'s. */
const give = (g: Game, name: string, nat: string): Region => {
  const r = g.byName[name];
  for (const c of [...r.units]) removeCorps(g, c);
  capture(g, r, nat);
  return r;
};
/** A force of `worth` divisions put ashore on an island nobody guards, as landCorps does it, from its quay. */
const land = (g: Game, nat: string, from: string, to: string, worth: number): Corps => {
  const c = addCorps(g, nat, `Test force ${g.turn} ${nat}`, 'inf', 1, from, { xp: 0.3 });
  c.str = worth; c.org = 1;
  g.nations[nat].sealift = 20;
  // (The seas swept: what the crossing costs is not what is asked here.)
  for (const f of g.fleets) if (f.nat !== nat) for (const k of Object.keys(f.ships)) (f.ships as Record<string, number>)[k] = 0;
  const L = landCorps(g, [c], g.byName[to]);
  expect(L.why ?? '', `${nat} to ${to}`).toBe('');
  expect(L.taken).toBe(true);
  return c;
};
type Told = { nat: string; at: string; name: string; worth: number };
const told: Told[] = [];
const listen = (): void => { told.length = 0; rearWatch.tell = (e) => { told.push({ nat: e.nat, at: e.at.name, name: e.corps.name, worth: r3(e.worth) }); }; };
afterEach(() => { rearWatch.tell = null; });

/** Wake lost to Japan and taken back by America: the second taking, with the American force still ashore. */
const twice = (human: string | null = null): { g: Game; wake: Region; force: Corps } => {
  const g = war(human);
  give(g, 'Wake', 'USA'); give(g, 'Kwajalein', 'JAP');
  land(g, 'JAP', 'Kwajalein', 'Wake', 0.3);
  g.turn = 42;
  const wake = g.byName.Wake;
  for (const c of [...wake.units]) removeCorps(g, c);
  const force = land(g, 'USA', 'Pearl Harbor', 'Wake', 0.9);
  g.turn = 43;
  return { g, wake, force };
};

describe('the first taking keeps the usual guard', () => {
  it('Wake, taken once by 0.3 of a division: the marks are kept, and the base force that comes is the usual 0.05', () => {
    const g = war();
    give(g, 'Wake', 'USA'); give(g, 'Kwajalein', 'JAP');
    land(g, 'JAP', 'Kwajalein', 'Wake', 0.3);
    const wake = g.byName.Wake;
    expect([g.flags[`isleTook:${wake.id}`], g.flags[`isleForce:${wake.id}`]]).toEqual([1, 0.3]);
    expect(againGuard(g, wake)).toBe(0);
    listen();
    g.turn = 41; rearMonth(g, 'JAP');
    expect(told.filter((t) => t.at === 'Wake').map((t) => t.worth)).toEqual([0.05]);
  });
});

describe('taken back, it gets a third of the largest force that has landed there', () => {
  it('Wake, taken back by 0.9 of a division: a guard of a third of that the month after, beside the force that has not yet sailed, its men from the reserve', () => {
    const { g, wake, force } = twice();
    expect(g.flags[`isleTook:${wake.id}`]).toBe(2);
    const w = r2(AGAIN.share * g.flags[`isleForce:${wake.id}`]!);
    expect(g.flags[`isleForce:${wake.id}`]).toBe(0.9);
    expect(againGuard(g, wake)).toBe(w);
    const before = menLeft(g, 'USA');
    listen();
    rearMonth(g, 'USA');
    expect(told.filter((t) => t.at === 'Wake')).toEqual([{ nat: 'USA', at: 'Wake', name: 'Wake base command', worth: w }]);
    // (Wake has room for one division: the guard may stand over it by its own men while the force is still there.)
    expect(force.reg).toBe(wake.id);
    expect(before - menLeft(g, 'USA')).toBeGreaterThanOrEqual(w - 1e-6);
    // Once for each taking.
    g.turn = 44; rearMonth(g, 'USA');
    expect(told.filter((t) => t.at === 'Wake')).toHaveLength(1);
  });

  it('and it holds against the boatload that used to walk in: 0.3 of a division has under the odds a staff asks', () => {
    const { g, wake, force } = twice();
    rearMonth(g, 'USA');
    removeCorps(g, force);
    const c = addCorps(g, 'JAP', 'Boatload', 'inf', 1, 'Kwajalein', { xp: 0.3 }); c.str = 0.3;
    expect(assess(g, [c], wake, landingOpts(g, [c], wake)).odds).toBeLessThan(1);
    // A whole division still has a chance: the island is harder to take, and no fortress.
    c.str = 1;
    expect(assess(g, [c], wake, landingOpts(g, [c], wake)).odds).toBeGreaterThan(1);
  });

  it('a country whose reserve cannot give that many sends its usual guard', () => {
    const { g } = twice();
    drawMen(g, 'USA', menLeft(g, 'USA') - 0.2);
    expect(r2(menLeft(g, 'USA'))).toBe(0.2);
    listen();
    rearMonth(g, 'USA');
    expect(told.filter((t) => t.at === 'Wake').map((t) => t.worth)).toEqual([0.075]);
  });
});

describe('one rule for everybody', () => {
  it('New Zealand, which has no table of its own, leaves nobody behind a first taking and a garrison behind a second', () => {
    const g = war();
    give(g, 'Kwajalein', 'JAP'); give(g, 'Eniwetok', 'NZL');
    land(g, 'NZL', 'Eniwetok', 'Kwajalein', 0.8);
    const kwaj = g.byName.Kwajalein;
    listen();
    g.turn = 41; rearMonth(g, 'NZL');
    expect(told).toEqual([]);
    give(g, 'Kwajalein', 'JAP');
    g.turn = 42;
    for (const c of [...kwaj.units]) removeCorps(g, c);
    land(g, 'NZL', 'Eniwetok', 'Kwajalein', 0.6);
    g.turn = 43; rearMonth(g, 'NZL');
    expect(told).toEqual([{ nat: 'NZL', at: 'Kwajalein', name: 'Kwajalein garrison', worth: 0.28 }]);
  });

  it("a player's country gets it too, and his month's report says how many men and where", () => {
    const { g } = twice('USA');
    const n = g.headlines.length;
    const men = (Math.round(againGuard(g, g.byName.Wake) * 150) * 100).toLocaleString('en-US');
    expect(men).toMatch(/^4,[78]00$/);
    rearMonth(g, 'USA');
    expect(g.headlines.slice(n).map((h) => h.text)).toContain(AGAIN.says.replace('{men}', men).replace('{place}', 'Wake'));
  });

  it("at the record's own stops nothing comes from here", () => {
    const { g } = twice();
    setStop(g, 1, true);
    listen();
    rearMonth(g, 'USA');
    expect(told).toEqual([]);
  });
});

describe('a guard of more than a division', () => {
  /** Wake lost to Japan and taken back, with nine divisions' men the most that ever landed there. */
  const nine = (): { g: Game; at: Region } => {
    const { g, wake } = twice();
    g.flags[`isleForce:${wake.id}`] = 9;
    // (Room and men enough: the island's own room is not what is asked here.)
    for (const c of [...wake.units]) removeCorps(g, c);
    return { g, at: wake };
  };

  it('is as many divisions as its men fill, none above its full strength', () => {
    const { g, at } = nine();
    const w = againGuard(g, at);
    expect(w).toBe(3.15);
    listen();
    rearMonth(g, 'USA');
    const c = at.units.find((u) => u.name === 'Wake base command')!;
    expect(told.filter((t) => t.at === 'Wake').map((t) => t.worth)).toEqual([w]);
    expect([c.divs, r3(c.str), r3(c.full!)]).toEqual([4, r3(w / 4), r3(w / 4)]);
  });

  it('one that an older save holds as a single division far over its strength is put right, man for man', () => {
    const g = war();
    const kauai = g.byName.Kauai, old = addCorps(g, 'USA', 'Kauai base command', 'inf', 1, 'Kauai', { xp: 0.1, hold: 1, stay: 1 });
    old.str = 3.15;
    const other = addCorps(g, 'USA', 'Test guard', 'inf', 1, 'Kauai', { xp: 0.1, est: 0.4, hold: 1, stay: 1 });
    other.str = 0.4;
    const men = menLeft(g, 'USA');
    rearMonth(g, 'USA');
    expect(kauai.units).toContain(old);
    expect([old.divs, r3(old.str * old.divs)]).toEqual([4, 3.15]);
    expect(old.str).toBeLessThan(1);
    expect([other.divs, other.str]).toEqual([1, 0.4]);
    // (The month's own guards apart, nobody is drawn for it.)
    expect(men - menLeft(g, 'USA')).toBeLessThan(1);
    rearMonth(g, 'USA');
    expect(old.divs).toBe(4);
  });
});
