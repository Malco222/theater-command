// The guards of lost islands come home for good, and a full capital sends the next army on (release 2; the playtest that
// tries to break the game, 26 December 2026, find 8): Japan's Tokyo held 22 corps in June 1945, ten of them the last 600
// men of a guard whose island was lost, and the divisions lifted off the islands were put down there with no look at
// the room, so that nobody could march in to defend it. staff.ts guardsHome, game.ts homeQuay.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../src/campaign/far-rows';
import { addCorps, allied, capitulate, capture, createGame, declareWar, placed, refuge, relocate as place, removeCorps, sendHome } from '../src/campaign/game';
import { menLeft } from '../src/campaign/manpower';
import { rearMonth, startOpen } from '../src/campaign/staff';
import type { Corps, Game } from '../src/campaign/types';

const war = (human: string | null = null): Game => {
  const g = startOpen(createGame(3, human));
  g.turn = 40;
  for (const e of ['USA', 'UK', 'NED', 'AUS', 'NZL']) declareWar(g, 'JAP', e);
  return g;
};
/** A guard post of 750 men raised at a place Japan holds there, then lifted to Tokyo. */
const post = (g: Game, at: string, to = 'Tokyo'): Corps => {
  const r = g.byName[at];
  for (const c of [...r.units]) removeCorps(g, c);
  capture(g, r, 'JAP');
  const c = addCorps(g, 'JAP', `${at} guard detachment`, 'inf', 1, at, { xp: 0.1, est: 0.05, hold: 1, stay: 1 });
  c.str = 0.04;
  if (to !== at) place(g, c, g.byName[to]);
  return c;
};
const news = (g: Game, from: number): string[] => g.headlines.slice(from).map((h) => h.text).filter((t) => /guard posts? (is|are) home|is home from/.test(t));

describe('a guard whose island is lost', () => {
  it('gives its men back to the reserve once it is home, and its name is struck off', () => {
    const g = war('JAP'), posts = ['Leyte', 'Davao', 'Panay'].map((n) => post(g, n));
    const men = menLeft(g, 'JAP'), at = g.headlines.length;
    rearMonth(g, 'JAP');
    expect(posts.every((c) => c.dead || !g.corps.includes(c))).toBe(true);
    expect(g.byName.Tokyo.units.some((c) => posts.includes(c))).toBe(false);
    expect(menLeft(g, 'JAP') - men).toBeGreaterThan(0);
    expect(news(g, at)).toEqual(['3 guard posts are home from places that are lost: their last 1,800 men go back into your reserve.']);
    rearMonth(g, 'JAP');
    expect(news(g, at)).toHaveLength(1);
  });

  it('one by itself is named', () => {
    const g = war('JAP'), at = g.headlines.length;
    post(g, 'Leyte');
    rearMonth(g, 'JAP');
    expect(news(g, at)).toEqual(['Leyte guard detachment is home from a place that is lost: its last 600 men go back into your reserve.']);
  });

  it('stands on where it was put, at home or abroad, and so does every corps that is no post', () => {
    const g = war();
    const abroad = post(g, 'Leyte', 'Leyte'), moved = post(g, 'Davao', 'Leyte');
    const home = addCorps(g, 'JAP', 'Bay guard', 'inf', 1, 'Tokyo', { est: 0.05, hold: 1, stay: 1 }); home.str = 0.05;
    const small = addCorps(g, 'JAP', 'Raiders', 'inf', 1, 'Leyte', { est: 0.05 }); small.str = 0.04; place(g, small, g.byName.Tokyo);
    const big = addCorps(g, 'JAP', 'Leyte garrison', 'inf', 1, 'Leyte', { est: 0.6, hold: 1, stay: 1 }); big.str = 0.5; place(g, big, g.byName.Tokyo);
    rearMonth(g, 'JAP');
    for (const c of [abroad, moved, home, small, big]) expect([c.name, g.corps.includes(c) && !c.dead]).toEqual([c.name, true]);
  });

  it('a post of the home islands goes only when its own place is lost', () => {
    const g = war(), palau = g.byName.Palau;
    for (const c of [...palau.units]) removeCorps(g, c);
    const c = addCorps(g, 'JAP', 'Palau guard', 'inf', 1, 'Palau', { est: 0.05, hold: 1, stay: 1 }); c.str = 0.05;
    expect(c.home).toBe(palau.id);
    place(g, c, g.byName.Tokyo);
    rearMonth(g, 'JAP');
    expect(g.corps.includes(c)).toBe(true);
    capture(g, palau, 'USA');
    rearMonth(g, 'JAP');
    expect(g.corps.includes(c)).toBe(false);
  });
});

describe('an army lifted off and taken home', () => {
  const off = (g: Game): Corps => {
    const r = g.byName.Palau;
    for (const c of [...r.units]) removeCorps(g, c);
    return addCorps(g, 'JAP', 'Lifted division', 'inf', 1, 'Palau', {});
  };
  it('goes to the capital while there is room, and to the nearest harbour of its own country when there is none', () => {
    const g = war(), tokyo = g.byName.Tokyo, from = g.byName.Leyte;
    for (const c of [...tokyo.units]) removeCorps(g, c);
    const c = off(g);
    expect(refuge(g, c, from).name).toBe('Tokyo');
    for (let i = 0; i < 5; i++) addCorps(g, 'JAP', `Home ${i}`, 'inf', 1, 'Tokyo', {});
    const to = refuge(g, c, from);
    expect(to.name).not.toBe('Tokyo');
    expect([to.owner, to.ctrl, !!to.port, !!to.overseas]).toEqual(['JAP', 'JAP', true, false]);
    // With every harbour of its own full it is the capital still.
    for (const r of g.regions) if (r.owner === 'JAP' && r.port && r !== tokyo) while (r.units.filter((u) => u.kind !== 'eng').length < 5) addCorps(g, 'JAP', 'Filler', 'inf', 1, r.id, {});
    expect(refuge(g, c, from).name).toBe('Tokyo');
  });
});

// (Find 29 of the same playtest: a player's Germany took Warsaw from its last defenders in March 1941. Poland fell, and the
// eight German corps on ground that was no longer theirs to stand on walked into Warsaw beside the five that had stormed it.)
describe('armies on the ground of a country that falls', () => {
  const count = (g: Game, at: string, nat: string): number => placed(g, g.byName[at], nat).filter((u) => u.kind !== 'eng').length;
  it('go to the nearest ground of their side with room for them, and into a full place only where none has any', () => {
    const g = startOpen(createGame(3, 'GER')), from = g.byName.Lodz;
    for (const c of [...from.units]) removeCorps(g, c);
    const there = new Map(g.regions.map((r) => [r.id, count(g, r.name, 'GER')]));
    const out = Array.from({ length: 12 }, (_, i) => addCorps(g, 'GER', `Lodz ${i}`, 'inf', 1, 'Lodz', {}));
    for (const c of out) sendHome(g, c);
    expect(out.every((c) => !c.dead && g.regions[c.reg].ctrl === 'GER')).toBe(true);
    for (const r of g.regions) expect([r.name, count(g, r.name, 'GER') <= Math.max(5, there.get(r.id)!)]).toEqual([r.name, true]);
    // The first of them still goes next door.
    expect(from.nb).toContain(out[0].reg);
    // With every place of its own full it is the nearest, as before.
    for (const r of g.regions) if (allied(g, 'GER', r.ctrl) && r.id !== from.id) while (count(g, r.name, 'GER') < 5) addCorps(g, 'GER', 'Filler', 'inf', 1, r.id, {});
    const last = addCorps(g, 'GER', 'Lodz last', 'inf', 1, 'Lodz', {});
    sendHome(g, last);
    expect(from.nb).toContain(last.reg);
  });

  it('and those the navy takes home land at another harbour when the capital is full', () => {
    const g = startOpen(createGame(3, null));
    const had = count(g, 'London', 'UK');
    const men = Array.from({ length: 7 }, (_, i) => addCorps(g, 'UK', `Field army ${i}`, 'inf', 1, 'Bordeaux', {}));
    // (The ground they stand on is a neutral's once France is gone.)
    g.byName.Bordeaux.ctrl = g.byName.Bordeaux.owner = 'SWE';
    capitulate(g, 'FRA', 'GER');
    const home = men.filter((c) => !c.dead && g.corps.includes(c) && g.regions[c.reg].owner === 'UK');
    expect(home.length).toBeGreaterThan(5 - had);
    expect(count(g, 'London', 'UK')).toBeLessThanOrEqual(Math.max(5, had));
  });
});
