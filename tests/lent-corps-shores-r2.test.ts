// A few corps lent to an ally's front do not take the enemy's beaches off the player's pages (release 2, row wayover;
// src/campaign/navy.ts ownFronts, hisReach, foeShores; wayover.ts). The second playtest of late wars, 26 December 2026:
// one American corps stood at Sumy in the Red Army's line, "could march" from there to the Atlantic, and from January
// 1943 no page of America's named a beach in France for a year.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { addCorps, allied, atWar, createGame, setWar } from '../src/campaign/game';
import { armyReach, foeShores, hisReach, ownFronts } from '../src/campaign/navy';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { waysOver } from '../src/campaign/wayover';
import { WAYOVER } from '../src/campaign/wayoverrule';

/** A new war with this player's own move come. */
function war(me: string): Game {
  const g = startOpen(createGame(7, me));
  for (let i = 0; !humanUp(g) && i < 400; i++) stepAI(g);
  beginHuman(g);
  g.flags.wayover = 1;
  return g;
}
/** A Soviet province that borders the enemy's. */
const line = (g: Game): number => g.regions.find((r) => r.ctrl === 'SOV' && r.nb.some((j) => g.regions[j].ctrl === 'GER'))!.id;
/** America beside Britain and the Soviet Union against a Germany that holds the west of Europe and Poland. */
function america(): Game {
  const g = war('USA');
  for (const r of g.regions) if (['FRA', 'BEL', 'NED', 'LUX', 'POL', 'DEN', 'NOR'].includes(r.ctrl) && !r.overseas) { r.ctrl = 'GER'; for (const u of r.units) u.dead = true; r.units = []; }
  for (const n of ['USA', 'SOV', 'UK']) { g.nations[n].align = 'allies'; if (!atWar(g, n, 'GER')) setWar(g, n, 'GER'); }
  g.nations.USA.sealift = 6;
  for (let i = 0; i < 5; i++) addCorps(g, 'USA', `Corps ${i} in Britain`, 'inf', 3, g.byName.Cornwall.id, {});
  for (let i = 0; i < 6; i++) addCorps(g, 'SOV', `Army ${i}`, 'inf', 6, line(g), {});
  return g;
}
const shores = (g: Game): string[] => foeShores(g, g.human!).map((r) => r.name);
const FRANCE = ['Normandy', 'Brittany', 'Nantes', 'Bordeaux'];

describe('corps lent to an ally\'s front', () => {
  it('leave the beaches of France on the pages, and the way to Germany by sea', () => {
    const g = america();
    expect([allied(g, 'USA', 'SOV'), allied(g, 'USA', 'UK')]).toEqual([true, true]);
    expect(shores(g)).toEqual(expect.arrayContaining(FRANCE));
    addCorps(g, 'USA', 'Corps lent to Russia', 'inf', 3, line(g), {});
    expect(ownFronts(g, 'USA')[line(g)]).toBe(0);
    // (By land it could go all the way, and that is what every page took it to do.)
    expect(armyReach(g, 'USA')[g.byName.Brittany.id]).toBe(1);
    expect(shores(g)).toEqual(expect.arrayContaining(FRANCE));
    const way = waysOver(g).find((w) => w.foe === 'GER');
    expect(way && g.regions[way.beach].seas.length > 0 && way.ashore).toBe(0);
    // (What lies a few marches before that line is still the army's work there, not a landing's.)
    const near = g.regions[line(g)].nb.find((j) => g.regions[j].ctrl === 'GER')!;
    expect([hisReach(g, 'USA')[near], hisReach(g, 'USA', false)[near]]).toEqual([1, 0]);
  }, 120000);

  it('are a front of his own once they are his share of the line, and then his army can march there', () => {
    const g = america();
    for (let i = 0; i < WAYOVER.foothold; i++) addCorps(g, 'USA', `Corps ${i} in Russia`, 'inf', 3, line(g), {});
    expect(ownFronts(g, 'USA')[line(g)]).toBe(1);
    expect(shores(g).filter((n) => FRANCE.includes(n))).toEqual([]);
    expect(waysOver(g).filter((w) => w.foe === 'GER')).toEqual([]);
  }, 120000);

  it('with the way overseas switched off the pages read as before', () => {
    const g = america();
    addCorps(g, 'USA', 'Corps lent to Russia', 'inf', 3, line(g), {});
    g.flags.wayover = 0;
    expect([...hisReach(g, 'USA')]).toEqual([...armyReach(g, 'USA')]);
    expect(shores(g).filter((n) => FRANCE.includes(n))).toEqual([]);
  }, 120000);
});

describe('an army that stands in an ally\'s country in force', () => {
  it('has its front there, however many the ally has: Britain in France in 1940 is sent over no other sea', () => {
    const g = war('UK');
    for (const c of g.corps) if (c.nat === 'UK' && !c.dead) c.dead = true;
    for (const r of g.regions) r.units = r.units.filter((u) => !u.dead);
    for (let i = 0; i < 3; i++) addCorps(g, 'UK', `Corps ${i} in France`, 'inf', 3, g.byName.Lorraine.id, {});
    for (let i = 0; i < 4; i++) addCorps(g, 'UK', `Corps ${i} at home`, 'inf', 3, g.byName.Northumbria.id, {});
    for (let i = 0; i < 9; i++) addCorps(g, 'FRA', `Armée ${i}`, 'inf', 6, g.byName.Lorraine.id, {});
    expect(ownFronts(g, 'UK')[g.byName.Lorraine.id]).toBe(1);
    expect(waysOver(g).filter((w) => w.foe === 'GER')).toEqual([]);
  }, 120000);
});
