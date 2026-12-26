// Three things the air battle tester met in raids on troops, 26 December 2026.
// 1. A raid of fighters alone, none of them with the reach to go down on the troops, turned for home as the battle opened:
//    a raid its card gave 99 in 100 was over in four seconds with nothing done, and lost. The staff's own raid fights the
//    defenders with them, so the battle does too: they fight for the sky over the troops.
// 2. "Your chance now" read what the strafers carry before they have met anybody, which is all of it: 50 fighters against
//    1,500 opened at "almost certain" where the raid card says 1 in 100. It opens at the raid card's chance.
// 3. A raid was called over, and won, with fighters a few kilometers behind it that would have turned it.
import { afterAll, afterEach, beforeAll, describe, expect, it } from 'vitest';
import { raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { AirSim } from '../src/battle/air/sim';
import { SKY } from '../src/battle/air/book';
import { airTicket, flyKinds, raidGroups } from '../src/battle/air/ticket';
import type { AirUnit } from '../src/battle/air/types';

const G = globalThis as { TC_AIRRULES?: string };
const was = G.TC_AIRRULES;
beforeAll(() => { G.TC_AIRRULES = 'units,day,aces,rejoin,crash'; });
afterAll(() => { G.TC_AIRRULES = was; });
afterEach(() => { flyKinds([]); });

/** France's raid on the German army in the Saar: with 'only', by its fighters or its bombers alone, 'most' groups of them. */
function saar(k: number, only?: 'ftr' | 'bmr', most = 99) {
  const g = startOpen(createGame(7, 'FRA'));
  setWar(g, 'FRA', 'GER');
  g.seed = (7 + 7919 * k) >>> 0;
  g.flags.airBattles = k;
  const target = raidTargets(g, 'ground', 'FRA').find((x) => g.regions[x.id].name === 'Saar')!.id;
  const of = (id: number) => g.airFleets.find((f) => f.id === id)!;
  const ids = raidGroups(g, 'ground', target, 'FRA').filter((id) => !only || of(id)[only] > 0).slice(0, most);
  flyKinds(['ground']);
  const { ticket, why } = airTicket(g, 'ground', target, ids, 'FRA');
  if (!ticket) throw new Error(why ?? 'no ticket');
  return ticket;
}
const men = (s: AirSim, side: 'att' | 'def'): number => s.units.filter((u) => u.side === side).reduce((t, u) => t + u.n0 - u.n, 0);

describe('raids on troops by fighters alone', () => {
  it('fighters without the reach to strafe fight for the sky over the troops', () => {
    let lost = 0;
    for (let k = 0; k < 3; k++) {
      const t = saar(k, 'ftr');
      t.place.marks!.law.reach = [];
      const s = new AirSim(t, { show: false });
      s.ai.att = s.ai.def = true;
      s.step();
      expect(s.units.filter((u) => u.side === 'att').every((u) => u.job.do === 'hunt')).toBe(true);
      while (!s.over) s.step();
      expect(s.t).toBeGreaterThan(60);
      expect(s.view().contact).not.toBeNull();
      lost += men(s, 'att') + men(s, 'def');
    }
    expect(lost).toBeGreaterThan(0);
  });

  it('they turn for home once no defender is left to fight', () => {
    const t = saar(0, 'ftr');
    t.place.marks!.law.reach = [];
    const s = new AirSim(t, { show: false });
    s.ai.att = s.ai.def = true;
    for (let i = 0; i < 20; i++) s.step();
    for (const u of s.units) if (u.side === 'def') u.job = { do: 'home' };
    const from = s.t;
    while (!s.over) s.step();
    expect(s.t - from).toBeLessThan(SKY.quiet);
    expect(s.history().some((e) => e.what === 'air:swept')).toBe(true);
  });

  it('the battle opens at the raid card\'s chance, however strong the defense', () => {
    for (const [only, most] of [[undefined, 99], ['ftr', 99], ['ftr', 1], ['bmr', 99]] as const) {
      const t = saar(0, only, most);
      const s = new AirSim(t, { show: false });
      expect(Math.abs(s.staffChance() - t.place.chance), `${only ?? 'all'}, ${most}`).toBeLessThan(0.02);
    }
  });
});

describe('fighters close behind a raid on its way home', () => {
  /** The defenders held on the ground until the last bomb, then sent up ten kilometers beside the raid. */
  function late(chance: number): { s: AirSim; bombs: number; met: number } {
    const s = new AirSim(saar(0, 'bmr'), { show: false });
    s.ai.att = s.ai.def = true;
    s.staffChance = () => chance;
    const up = (u: AirUnit): boolean => !['gone', 'withdrawn'].includes(u.state);
    const def = s.units.filter((u) => u.side === 'def'), att = s.units.filter((u) => u.side === 'att');
    let bombs = 0, met = 0;
    while (!s.over) {
      if (!bombs) for (const u of def) u.job = { do: 'wait' };
      s.step();
      if (!bombs && att.every((u) => !up(u) || u.dropped > 0)) {
        bombs = s.t;
        const box = att.find(up)!;
        for (const u of def) { u.x = box.x + 18_000; u.y = box.y - 16_000; u.band = u.to = box.band; u.job = { do: 'intercept', on: box.id }; }
      }
      if (bombs && !met && def.some((u) => u.contacts.length)) met = s.t;
    }
    return { s, bombs, met };
  }
  it('are waited for where they can turn the result, and not where they can change nothing', () => {
    const doubt = late(0.05), sure = late(0.95);
    expect(doubt.bombs).toBeGreaterThan(0);
    expect(doubt.met).toBeGreaterThan(doubt.bombs);
    expect(sure.met).toBe(0);
    expect(sure.s.t).toBeLessThan(doubt.s.t);
  });
});
