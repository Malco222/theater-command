// A fight for the sky with nobody left in it (the air battles played as a newcomer would, 26 December 2026). Once every
// group of the defence is down or has landed, the raid's fighters turn for home: until then they circled an empty sky to
// the last of their fuel, five hundred of them for ten battle minutes over the one flight they had met. Who wins and what
// it cost stay what they were.
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { AirSim } from '../src/battle/air/sim';
import { SKY } from '../src/battle/air/book';
import { airTicket } from '../src/battle/air/ticket';
import type { AirUnit } from '../src/battle/air/types';

/** The k-th sweep of `nat` out of the September opening over the first defended place, met by one group of `met` fighters. */
function sweep(k: number, nat: string, foe: string, met: number): AirSim {
  const g = startOpen(createGame(7, nat));
  setWar(g, nat, foe);
  g.seed = (7 + 7919 * k) >>> 0;
  g.flags.airBattles = k;
  for (const t of raidTargets(g, 'superiority', nat)) {
    const ids = planRaid(g, 'superiority', t.id, undefined, nat).picked;
    const ticket = ids.length ? airTicket(g, 'superiority', t.id, ids, nat).ticket : null;
    if (!ticket?.def.forces.length) continue;
    ticket.def.forces = ticket.def.forces.slice(0, 1).map((f) => ({ ...f, men: met }));
    const s = new AirSim(ticket, { show: false });
    s.ai.att = s.ai.def = true;
    return s;
  }
  throw new Error('no defended place to sweep');
}

const out = (u: AirUnit): boolean => u.state === 'gone' || u.state === 'withdrawn';

/** Flies it to the end: when the last defender was down or had landed, and what the raid's groups were told to do then. */
function fly(s: AirSim) {
  let clean = 0, jobs: string[] = [];
  while (!s.over) {
    s.step();
    if (clean || !s.units.every((u) => u.side === 'att' || out(u))) continue;
    clean = s.t;
    jobs = s.units.filter((u) => u.side === 'att' && !out(u) && u.state !== 'routing').map((u) => u.job.do);
  }
  const lost = s.units.map((u) => u.n0 - u.n);
  return { clean, jobs, lost, end: s.t, level: s.over.level, winner: s.over.winner, said: s.history().filter((e) => e.what === 'air:swept').map((e) => e.text) };
}

// The rules the 3D game plays by (Release2Ship.cpp).
const G = globalThis as { TC_AIRRULES?: string };
const was = G.TC_AIRRULES;
beforeAll(() => { G.TC_AIRRULES = 'units,day,aces,rejoin,crash'; });
afterAll(() => { G.TC_AIRRULES = was; });

describe('a sky swept clean', () => {
  it.each([[1, 'GER', 'FRA'], [2, 'GER', 'FRA'], [1, 'FRA', 'GER'], [2, 'FRA', 'GER']] as const)('sweep %i of %s over %s: the raid turns for home, and nothing else changes', (k, nat, foe) => {
    const now = fly(sweep(k, nat, foe, 6));
    // The same dice with the raid left to circle, as it did.
    const left = sweep(k, nat, foe, 6);
    (left as unknown as { sweptClean: () => void }).sweptClean = () => {};
    const then = fly(left);
    expect(now.clean).toBeGreaterThan(0);
    expect(now.jobs.length).toBeGreaterThan(0);
    expect(now.jobs.every((j) => j === 'home')).toBe(true);
    expect(now.end - now.clean).toBeLessThanOrEqual(SKY.quiet + 1);
    expect(then.end - then.clean).toBeGreaterThan(SKY.quiet + 60);
    expect([now.winner, now.level, now.lost]).toEqual([then.winner, then.level, then.lost]);
    expect(now.said).toEqual([`No enemy fighter is left over ${foe === 'FRA' ? 'Alsace' : 'the Saar'}: your fighters turn for home.`]);
  });

  it('tells a defender of his own in his own words', () => {
    const s = sweep(1, 'GER', 'FRA', 6);
    s.ticket.att.human = false;
    s.ticket.def.human = true;
    expect(fly(s).said).toEqual(['None of your fighters is left over Alsace: the German fighters turn for home.']);
  });

  it('says nothing while a defender is up', () => {
    const r = fly(sweep(1, 'GER', 'FRA', 175));
    expect(r.clean).toBe(0);
    expect(r.said).toEqual([]);
  });
});
