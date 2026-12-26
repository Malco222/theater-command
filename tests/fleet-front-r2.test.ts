// Fleets go back to the front (release 2; the Pacific thread, 25 December 2026). src/campaign/fleetfront.ts, read by
// navy.ts frontHarbour in the admirals' month (navalAI), behind the switch g.flags.fleetfront, on as shipped (off in these tests until one switches it on).
//
// The gate. Off, a fleet that withdrew from a bombed harbour, or that the war has left behind, lies where it went to the
// end of the war. On, it goes back: to the harbour it was driven from first, else to a harbour with a town or works
// from which it reaches at least twice as much of the enemy, a month's voyage away at most, never under an enemy
// airfield's bombers, under enemy carriers only where its side's ships are the stronger, not in the four months after
// a withdrawal, and never out of the war it faces. The scenes are the opening of the grand campaign with the war
// called between two countries. What it does to whole wars is measured outside the suite (the ship list row tells it).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { setDesk } from '../src/campaign/depth';
import { FLEETFRONT, fleetFrontHelp, fleetFrontOn, leftHarbour, noteWithdrawn, restsFromFront, setFleetFront } from '../src/campaign/fleetfront';
import { createGame, declareWar } from '../src/campaign/game';
import { setStop } from '../src/campaign/history';
import { enemyInReach, frontHarbour, navalAI, outOfStrikes, rebase, strikeThreat, voyageMonths } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Fleet, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Any = any;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const fleet = (g: Game, nat: string, name: string): Fleet => g.fleets.find((f) => f.nat === nat && f.name === name)!;
const at = (g: Game, f: Fleet): string => g.regions[f.base].name;
const place = (g: Game, name: string) => g.regions[g.byName[name].id];

/** A computer world at its opening (September 1939), the dial at its free stop, America and Japan at war, America's Pacific Fleet at San Diego. */
function opening(on = true, war = true): { g: Game; pf: Fleet } {
  const g = startOpen(createGame(3, null));
  setStop(g, 3, true);
  if (war) declareWar(g, 'JAP', 'USA');
  if (on) expect(setFleetFront(g, true)).toBe(true);
  const pf = fleet(g, 'USA', 'Pacific Fleet');
  expect(at(g, pf)).toBe('San Diego');
  return { g, pf };
}
/** Japan's carriers put to sea in Hawaiian waters, found by America's side this month. */
const raiders = (g: Game, pf: Fleet, cv: number): Fleet => {
  const mf = fleet(g, 'JAP', 'Mobile Fleet');
  for (const k of Object.keys(mf.ships) as (keyof Fleet['ships'])[]) mf.ships[k] = 0;
  mf.ships.cv = cv; mf.ready = 1;
  mf.zone = place(g, 'Pearl Harbor').seas[0]; mf.stance = 'patrol';
  mf.seen = { [pf.nat]: g.turn };
  return mf;
};

describe('the switch', () => {
  it('the act turns it on and off in any month, says what it does, and leaves no marks', () => {
    TC().start({ human: 'SOV', view: 'grand', seed: 3, world: true });
    expect(TC().act('fleetfrontrule:on').note).toMatch(/moves its base forward again/);
    const g = opening().g;
    noteWithdrawn(g, 7, 12);
    expect(leftHarbour(g, 7)).toBe(12);
    expect(setFleetFront(g, false)).toBe(true);
    expect(fleetFrontOn(g)).toBe(false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('ff:') || k.startsWith('fh:'))).toEqual([]);
    expect(fleetFrontHelp(g)).toMatch(/switched off/);
    noteWithdrawn(g, 7, 12);
    expect(leftHarbour(g, 7)).toBe(-1);
  }, 300000);

  it('off, the admirals\' month is the same to the letter and the fleet lies where it was', () => {
    const { g, pf } = opening(false);
    expect(frontHarbour(g, pf)).toBeNull();
    navalAI(g, 'USA');
    expect(at(g, pf)).toBe('San Diego');
    const h = opening(true).g;
    setFleetFront(h, false);
    navalAI(h, 'USA');
    expect(saveGame(h)).toBe(saveGame(g));
  }, 300000);
});

describe('where a fleet goes', () => {
  it('a fleet with none of the enemy in its reach goes to a real harbour nearer him, with news', () => {
    const { g, pf } = opening();
    expect(enemyInReach(g, pf, place(g, 'San Diego')).seas).toBe(0);
    const to = frontHarbour(g, pf)!;
    expect(to.vp + to.fac).toBeGreaterThan(0);
    expect(voyageMonths(g, pf, to)).toBeLessThanOrEqual(1);
    expect(enemyInReach(g, pf, to).seas).toBeGreaterThan(0);
    navalAI(g, 'USA');
    expect(at(g, pf)).toBe(to.name);
    expect(g.headlines.some((h) => h.nat === 'USA' && h.text.includes(`moves its base from San Diego forward to ${to.name}`))).toBe(true);
  }, 300000);

  it('back to the harbour it was driven from first, once it has rested four months', () => {
    const { g, pf } = opening();
    const pearl = place(g, 'Pearl Harbor').id;
    expect(frontHarbour(g, pf)!.id).not.toBe(pearl);
    noteWithdrawn(g, pf.id, pearl);
    for (let i = 0; i < FLEETFRONT.rest; i++) { expect(restsFromFront(g, pf.id)).toBe(true); expect(frontHarbour(g, pf)).toBeNull(); g.turn++; }
    expect(frontHarbour(g, pf)!.id).toBe(pearl);
    navalAI(g, 'USA');
    expect(at(g, pf)).toBe('Pearl Harbor');
    expect(g.headlines.some((h) => /returns from San Diego to Pearl Harbor, the harbor it was driven from/.test(h.text))).toBe(true);
  }, 300000);

  it('a fleet with the enemy well within its reach stays', () => {
    const { g, pf } = opening();
    const mid = place(g, 'Midway');
    expect(rebase(g, pf, mid, true)).toBe(true);
    const now = enemyInReach(g, pf, mid);
    expect(now.seas).toBeGreaterThan(0);
    expect(now.out).toBeLessThan(FLEETFRONT.edge);
    expect(frontHarbour(g, pf)).toBeNull();
  }, 300000);

  it('under enemy carriers only where its side is the stronger', () => {
    const { g, pf } = opening();
    const pearl = place(g, 'Pearl Harbor');
    g.turn += FLEETFRONT.rest; noteWithdrawn(g, pf.id, pearl.id); g.turn += FLEETFRONT.rest;
    raiders(g, pf, 12);
    expect(outOfStrikes(g, pearl, strikeThreat(g, pf))).toBe(false);
    expect(frontHarbour(g, pf)?.id).not.toBe(pearl.id);
    raiders(g, pf, 1);
    expect(outOfStrikes(g, pearl, strikeThreat(g, pf))).toBe(false);
    expect(frontHarbour(g, pf)?.id).toBe(pearl.id);
  }, 300000);
});

describe('who stays', () => {
  it('a fleet keeps to the war its harbour faces: at war with Germany alone the Pacific Fleet stays in the Pacific', () => {
    const { g, pf } = opening(true, false);
    if (!g.nations.USA.atWar.includes('GER')) declareWar(g, 'GER', 'USA');
    expect(g.nations.USA.atWar).not.toContain('JAP');
    expect(frontHarbour(g, pf)).toBeNull();
    const af = fleet(g, 'USA', 'Atlantic Fleet');
    const to = frontHarbour(g, af);
    if (to) expect(to.seas.some((z) => FLEETFRONT.coast.includes(g.seas[z].key))).toBe(false);
  }, 300000);

  it('a raider, a tied fleet and Japan\'s main fleet are left alone', () => {
    const { g, pf } = opening();
    expect(frontHarbour(g, pf)).not.toBeNull();
    pf.tied = true; expect(frontHarbour(g, pf)).toBeNull(); pf.tied = false;
    const duty = pf.duty; pf.duty = 'raid'; expect(frontHarbour(g, pf)).toBeNull(); pf.duty = duty;
    const line = g.fleets.filter((f) => f.nat === 'JAP').sort((a, b) => b.ships.bb - a.ships.bb)[0];
    expect(frontHarbour(g, line)).toBeNull();
    expect(frontHarbour(g, pf)).not.toBeNull();
  }, 300000);

  it('the player\'s fleets go only where his admirals run his navy, and never one he has ordered himself', () => {
    const g = startOpen(createGame(3, 'USA'));
    setStop(g, 3, true);
    declareWar(g, 'JAP', 'USA');
    setFleetFront(g, true);
    const pf = fleet(g, 'USA', 'Pacific Fleet'), from = at(g, pf);
    setDesk(g, 'navy', false);
    navalAI(g, 'USA');
    expect(at(g, pf)).toBe(from);
    setDesk(g, 'navy', true);
    pf.ordered = true;
    navalAI(g, 'USA');
    expect(at(g, pf)).toBe(from);
    delete pf.ordered;
    navalAI(g, 'USA');
    expect(at(g, pf)).not.toBe(from);
  }, 300000);
});
