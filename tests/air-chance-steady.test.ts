// "Your chance now" before a shot is fired (the air battle tester, 26 December 2026). It took the place of the escorts
// this very second for the way they will cover the bombers through the whole battle: over Rouen, May 1942, the defender
// read 55%, 13% and 55% again with nobody in sight of anybody, and 5% as the escort turned on his first fighters.
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { AirSim } from '../src/battle/air/sim';
import { airTicket, raidGroups } from '../src/battle/air/ticket';

const G = globalThis as { TC_AIRRULES?: string };
const was = G.TC_AIRRULES;
beforeAll(() => { G.TC_AIRRULES = 'units,day,aces,rejoin,crash'; });
afterAll(() => { G.TC_AIRRULES = was; });

/** Germany's raid on Alsace: two bomber groups and a fighter group, against the French fighters. */
function alsace(seed: number): AirSim {
  const g = startOpen(createGame(7, 'GER'));
  setWar(g, 'GER', 'FRA');
  const target = raidTargets(g, 'bomb', 'GER').find((x) => g.regions[x.id].name === 'Alsace')!.id;
  const { ticket, why } = airTicket(g, 'bomb', target, raidGroups(g, 'bomb', target, 'GER'), 'GER');
  if (!ticket) throw new Error(why ?? 'no ticket');
  const s = new AirSim({ ...ticket, seed }, { show: false });
  s.ai.att = s.ai.def = true;
  return s;
}

describe('the chance on the screen', () => {
  it('stands still until the two sides have met', () => {
    for (const seed of [1, 2, 3]) {
      const s = alsace(seed), first = s.staffChance();
      let widest = 0;
      while (!s.over && !s.units.some((u) => u.contacts.length)) {
        s.step();
        widest = Math.max(widest, Math.abs(s.staffChance() - first));
      }
      expect(s.over).toBeNull();
      expect(s.t).toBeGreaterThan(60);
      expect(widest).toBeLessThan(0.02);
    }
  });

  it('still falls for the raider where fighters are at a box its escort has left', () => {
    const s = alsace(1);
    const met = (): boolean => s.units.some((u) => u.air === 'bmr' && u.contacts.some((i) => s.units.find((v) => v.id === i)?.air === 'ftr'));
    while (!s.over && !met()) s.step();
    expect(s.over).toBeNull();
    const escorts = s.units.filter((u) => u.side === 'att' && u.air === 'ftr'), places = escorts.map((u) => ({ x: u.x, y: u.y, contacts: u.contacts }));
    const box = s.units.find((u) => u.air === 'bmr' && u.contacts.length)!;
    escorts.forEach((u) => { u.x = box.x; u.y = box.y; u.band = box.band; });
    const near = s.staffChance();
    escorts.forEach((u) => { u.x = box.x + 30_000; u.contacts = []; });
    const gone = s.staffChance();
    escorts.forEach((u, i) => Object.assign(u, places[i]));
    expect(gone).toBeLessThan(near);
  });
});
