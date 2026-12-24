// How long a landing force cut off on an island lasts (release 2; the campaign playtest, 22 December 2026). Italy,
// November 1940: a corps two months cut off at Rhodes sailed for Cyprus at three quarters of its strength and order,
// and the card promised it "about three months on what it carries". It was gone in the second. Three is what a fresh
// corps lasts (Version 76). A landing's own card now reckons from the corps that would sail: their order today, less
// what the crossing and the fight take (navy.ts holdFor). The gate: a fresh force on a quiet crossing is told what it
// was always told, the months promised are the months the rules give the corps once ashore, and asking changes nothing.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, atWar, createGame, monthsUnfed, setWar } from '../src/campaign/game';
import { landCorps, monthsLong, planLanding, sail, seaHold, surfaceShips } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Corps, Game, Region } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: { load(t: string): unknown; save(): { text: string }; landingPlan(ids: number[], to: number): { verdict: string; under: string; lines: string[] } } }).TC;

/** Italy the player's and at war with Britain and France, whose fleets lie in harbour: corps of its own in this order, in Sicily for Malta under its own battle fleet or at Rhodes for Cyprus under nothing, with no army on the island or this one. */
function quay(orders: number[], o: { fleet?: boolean; guard?: number; divs?: number } = {}): { g: Game; cs: Corps[]; to: Region } {
  const g = startOpen(createGame(3, null));
  g.human = 'ITA';
  setWar(g, 'ITA', 'UK');
  setWar(g, 'ITA', 'FRA');
  const to = g.byName[o.fleet ? 'Malta' : 'Cyprus'];
  for (const c of g.corps) if (c.reg === to.id) { to.units.splice(to.units.indexOf(c), 1); c.dead = true; }
  g.corps = g.corps.filter((c) => !c.dead);
  if (o.guard) addCorps(g, 'UK', 'Island Guard', 'inf', o.guard, to.id, {});
  for (const f of g.fleets) if (atWar(g, f.nat, 'ITA')) sail(g, f, f.home, 'port');
  if (o.fleet) {
    // The battle fleet off the beach: the crossing is covered, and he could still bring twice as much and close that sea.
    const f = g.fleets.find((k) => k.nat === 'ITA' && surfaceShips(k) > 0)!;
    f.base = -1; f.home = to.seas[0]; f.zone = to.seas[0]; f.stance = 'patrol';
  }
  const cs = orders.map((org) => { const c = addCorps(g, 'ITA', `Corps from the Quay ${g.nextCorps}`, 'inf', o.divs ?? 3, g.byName[o.fleet ? 'Sicily' : 'Rhodes'].id, {}); c.org = org; return c; });
  return { g, cs, to };
}
const beach = (h: { lines: { label: string; effect?: string }[] }): string => h.lines.find((l) => l.label === 'The sea behind the beach')!.effect!;
const order = (cs: Corps[]): number => cs.reduce((s, c) => s + c.divs * c.org, 0) / cs.reduce((s, c) => s + c.divs, 0);

describe('how long a landing force lasts cut off on an island', () => {
  it('tells a fresh force on a quiet crossing what it was always told', () => {
    const { g, cs, to } = quay([1], { fleet: true });
    const p = planLanding(g, cs, to), h = p.hold!;
    expect(p.why).toBeNull();
    expect([h.island, h.open, h.months, h.rested]).toEqual([true, false, 3, undefined]);
    expect(h).toEqual(seaHold(g, 'ITA', p.path, to));
    expect(beach(h)).toBe('cut off, the force can hold out for about three months on what it carries');
  });

  it('promises a worn force the months it would have once ashore, and says what a rest would add', () => {
    const want = [[0.74, 2, 'two months'], [0.42, 1, 'a month']] as const;
    for (const [org, months, words] of want) {
      const { g, cs, to } = quay([org], { fleet: true });
      const p = planLanding(g, cs, to), h = p.hold!;
      expect([h.months, h.rested]).toEqual([months, 3]);
      expect(beach(h)).toBe(`cut off, the force can hold out for about ${words} on what it carries`);
      expect(landCorps(g, cs, to).taken).toBe(true);
      expect(monthsUnfed(order(cs))).toBe(months);
    }
  });

  it('counts what a hard crossing takes, which no rest gives back', () => {
    const { g, cs, to } = quay([1]);
    const p = planLanding(g, cs, to), h = p.hold!;
    expect(p.risk).toBeGreaterThan(0.67);
    expect([h.months, h.rested]).toEqual([2, undefined]);
    landCorps(g, cs, to);
    expect(monthsUnfed(order(cs))).toBe(2);
  });

  it('counts what the fight for the beach takes, and weighs several corps together', () => {
    const { g, cs, to } = quay([1, 0.8, 0.8], { fleet: true, guard: 0.3, divs: 6 });
    const p = planLanding(g, cs, to), h = p.hold!;
    expect(p.defended).toBe(true);
    // Over an empty beach the same corps would have three months in them; the fight costs them the third.
    expect([h.months, h.rested]).toEqual([2, 3]);
    const free = quay([1, 0.8, 0.8], { fleet: true, divs: 6 });
    expect(planLanding(free.g, free.cs, free.to).hold!.months).toBe(3);
    expect(landCorps(g, cs, to).taken).toBe(true);
    expect(monthsUnfed(order(cs))).toBe(2);
  });

  it('says so on the card, and changes nothing by being asked', () => {
    const { g, cs, to } = quay([0.74], { fleet: true });
    const was = saveGame(g);
    planLanding(g, cs, to);
    expect(saveGame(g)).toBe(was);
    // (The bridge opens the player's month as it loads, and a month in harbour is a rest: worn again before the card is asked.)
    TC.load(was);
    const opened = JSON.parse(TC.save().text) as Game;
    opened.corps.find((c) => c.id === cs[0].id)!.org = 0.74;
    TC.load(JSON.stringify(opened));
    const card = TC.landingPlan(cs.map((c) => c.id), to.id);
    expect(card.verdict).toBe('Ashore, but on its own');
    expect(card.under).toMatch(/Cut off, it can hold out for about two months on what it carries, this month counted: until \w+ ends, or about three if it rests before it sails\./);
    expect(card.lines.join('\n')).toContain('the force can hold out for about two months on what it carries');
    expect([monthsLong(1), monthsLong(3)]).toEqual(['a month', 'three months']);
  });
});
