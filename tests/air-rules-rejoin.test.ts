// A fighter group takes up its next task by itself (switch 'rejoin', src/battle/air/rules.ts). Without it only a side
// the computer flies gives its groups new tasks: one the player sent at an enemy followed that enemy home once it was
// beaten, or circled where it was, while the bombers flew on alone, and an escort whose bombers were gone circled too.
// On, in the player's hand: a raid's group goes back to what it did before, a defender's turns on the next raider still
// coming on; an order that stands is never touched. A battle both staffs fly is the same to the byte either way.
import { afterEach, describe, expect, it } from 'vitest';
import { AirSim } from '../src/battle/air/sim';
import { airRules, airRulesOff } from '../src/battle/air/rules';
import type { AirPlace, AirUnit } from '../src/battle/air/types';
import type { FieldEvent, FieldTicket } from '../src/battle/core/types';

type Ticket = FieldTicket<AirPlace>;
const ticket = async (escorted = true, defence = 2): Promise<Ticket> => {
  const m = await import(/* @vite-ignore */ ['..', 'tools', 'air-record', 'spread'].join('/')) as { bremen: (e: boolean, d?: number) => { t: Ticket } };
  return m.bremen(escorted, defence).t;
};
const linesOf = (s: AirSim): FieldEvent[] => (s as unknown as { log: FieldEvent[] }).log;
const on = { units: true, day: true, aces: true };
const beaten = (u?: AirUnit): boolean => !u || u.state === 'gone' || u.state === 'withdrawn' || u.state === 'routing' || u.job.do === 'home';
const flies = (u: AirUnit): boolean => u.air === 'ftr' && !beaten(u) && u.job.do !== 'wait';
const near = (s: AirSim, u: AirUnit, side: 'att' | 'def', air: 'ftr' | 'bmr'): AirUnit | undefined =>
  s.units.filter((e) => e.side === side && e.air === air && !beaten(e) && e.job.do !== 'wait' && s.sees(u.side, e)).sort((a, b) => Math.hypot(a.x - u.x, a.y - u.y) - Math.hypot(b.x - u.x, b.y - u.y))[0];

/** The raid with one side in the player's hand; every fighter group of it sent at the nearest enemy once, some seconds into the fight. */
function sentOnce(t: Ticket, side: 'att' | 'def', seed: number, each?: (s: AirSim, sent: Map<number, number>) => void): { s: AirSim; sent: Map<number, number> } {
  const s = new AirSim({ ...structuredClone(t), seed }, { show: true }), sent = new Map<number, number>();
  s.ai.att = side !== 'att'; s.ai.def = side !== 'def';
  let met = -1, g = 0;
  while (!s.over && g++ < 200_000) {
    s.step();
    if (met < 0 && s.units.some((u) => u.side === side && u.air === 'ftr' && u.contacts.length)) met = s.t;
    if (met >= 0 && !sent.size && s.t > met + 6) for (const u of s.units.filter((x) => x.side === side && flies(x))) {
      const e = near(s, u, side === 'att' ? 'def' : 'att', 'ftr');
      if (e && s.command({ do: 'attack', units: [u.id], target: e.id }, side)) sent.set(u.id, e.id);
    }
    each?.(s, sent);
  }
  return { s, sent };
}

afterEach(() => airRulesOff());

describe('a fighter group whose task is over', () => {
  it('goes back to its bombers once the enemy it was sent at is beaten, and says so; off, it never does', async () => {
    const t = await ticket();
    let back = 0, told = 0, stuck = 0;
    for (const seed of [11, 12, 13]) {
      airRules({ ...on, rejoin: true });
      const since = new Map<number, number>();
      const { s } = sentOnce(t, 'att', seed, (x, sent) => {
        for (const [id, foe] of sent) {
          const u = x.unit(id)!;
          if (!flies(u) || !beaten(x.unit(foe))) { since.delete(id); continue; }
          if (u.job.do === 'escort') { back++; sent.delete(id); continue; }
          // (never more than one round of the staff's thought, 6 s, without a task)
          if (!since.has(id)) since.set(id, x.t);
          expect(x.t - since.get(id)!).toBeLessThan(6.2);
        }
      });
      told += linesOf(s).filter((e) => (e.what as string) === 'air:rejoin').length;
      for (const e of linesOf(s).filter((x) => (x.what as string) === 'air:rejoin')) expect(e.text).toMatch(/ goe?s? back to the bombers\.$/);
      airRulesOff(); airRules(on);
      const old = sentOnce(t, 'att', seed, (x, sent) => { for (const [id, foe] of sent) { const u = x.unit(id)!; if (flies(u) && beaten(x.unit(foe)) && u.job.do === 'intercept') stuck++; } });
      expect(linesOf(old.s).some((e) => (e.what as string) === 'air:rejoin')).toBe(false);
    }
    expect(back).toBeGreaterThan(0);
    expect(told).toBeGreaterThan(0);
    expect(stuck).toBeGreaterThan(0);
  }, 120_000);

  it('turns on the next raider in the defence, and never sits idle while one it can see comes on', async () => {
    airRules({ ...on, rejoin: true });
    const { s } = sentOnce(await ticket(), 'def', 21, (x) => {
      if (Math.round(x.t * 10) % 60) return;
      for (const u of x.units.filter((v) => v.side === 'def' && flies(v))) if (u.job.do === 'intercept') expect(x.unit(u.job.on)).toBeDefined();
    });
    expect(linesOf(s).some((e) => (e.what as string) === 'air:next')).toBe(true);
  }, 120_000);

  it('keeps an order that stands: a place to hold, a hunt', async () => {
    const t = await ticket();
    for (const order of ['hold', 'air:hunt'] as const) {
      airRules({ ...on, rejoin: true });
      const s = new AirSim({ ...structuredClone(t), seed: 31 }, { show: true });
      s.ai.att = false;
      while (!s.over && s.t < 30) s.step();
      const u = s.units.find((x) => x.side === 'att' && flies(x))!;
      expect(s.command({ do: order, units: [u.id] }, 'att')).toBe(true);
      const given = u.job;
      let g = 0, kept = 0;
      while (!s.over && g++ < 3000 && flies(u)) { expect(u.job).toBe(given); kept++; s.step(); }
      expect(kept).toBeGreaterThan(100);
    }
  }, 120_000);

  it('changes nothing in a battle both staffs fly', async () => {
    const t = await ticket();
    const fly = (rejoin: boolean): string => {
      airRulesOff(); airRules({ ...on, rejoin });
      const s = new AirSim({ ...structuredClone(t), seed: 41 }, { show: true });
      s.ai.att = true; s.ai.def = true;
      let g = 0;
      while (!s.over && g++ < 200_000) s.step();
      return JSON.stringify([linesOf(s), s.score(), s.over]);
    };
    expect(fly(true)).toBe(fly(false));
  }, 120_000);
});
