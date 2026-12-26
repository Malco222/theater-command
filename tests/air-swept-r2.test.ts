// A fight for the sky ends when nobody is left to fight for it (the air battle tester, 26 December 2026). Until then a
// sweep that had cleared the sky early circled it until its fuel ran out: over Paris, October 1943, 81 defenders were
// down or gone by battle second 131 and the 870 raiders flew on to second 888, some 25 minutes of the player's time. The
// verdict goes by the losses, so it stays as it was.
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { AirSim } from '../src/battle/air/sim';
import { SKY } from '../src/battle/air/book';
import { airTicket } from '../src/battle/air/ticket';
import type { AirUnit } from '../src/battle/air/types';

/** The French sweep over Baden out of the September opening, with only so many of the defending squadrons. */
function sweep(defenders: number, k = 0): AirSim {
  const g = startOpen(createGame(7, 'FRA'));
  setWar(g, 'FRA', 'GER');
  g.seed = (7 + 7919 * k) >>> 0;
  g.flags.airBattles = k;
  const t = raidTargets(g, 'superiority', 'FRA').find((x) => planRaid(g, 'superiority', x.id, undefined, 'FRA').place === 'Baden')!;
  const s = new AirSim(airTicket(g, 'superiority', t.id, planRaid(g, 'superiority', t.id, undefined, 'FRA').picked, 'FRA').ticket!, { show: false });
  s.ai.att = s.ai.def = true;
  let kept = 0;
  for (const u of s.units) if (u.side === 'def' && kept++ >= defenders) { u.n = 0; u.state = 'gone'; }
  return s;
}

const up = (u: AirUnit): boolean => u.n > 0 && !['gone', 'withdrawn'].includes(u.state);
const homeward = (u: AirUnit): boolean => !up(u) || u.job.do === 'home' || u.state === 'routing';
// The rules the 3D game plays by (Release2Ship.cpp), night raids flown among them.
const G = globalThis as { TC_AIRRULES?: string; TC_FLY?: string };
const was = G.TC_AIRRULES, flew = G.TC_FLY;
beforeAll(() => { G.TC_AIRRULES = 'units,day,aces,rejoin,crash'; G.TC_FLY = 'night'; });
afterAll(() => { G.TC_AIRRULES = was; G.TC_FLY = flew; });

describe('a night raid on its way home', () => {
  // Before: up to 135 seconds with a single night fighter behind the stream and next to nothing falling.
  for (const k of [0, 1, 2]) it(`a lone night fighter makes one last pass and breaks off (battle ${k})`, () => {
    const g = startOpen(createGame(7, 'GER'));
    setWar(g, 'GER', 'FRA');
    g.seed = (7 + 7919 * k) >>> 0;
    g.flags.airBattles = k;
    const t = raidTargets(g, 'night', 'GER').find((x) => planRaid(g, 'night', x.id, undefined, 'GER').place === 'Burgundy')!;
    const s = new AirSim(airTicket(g, 'night', t.id, planRaid(g, 'night', t.id, undefined, 'GER').picked, 'GER').ticket!, { show: false });
    s.ai.att = s.ai.def = true;
    // One night fighter, with a third of an aircraft's worth of fight for the 300 bombers.
    const up1 = s.units.filter((u) => u.side === 'def' && u.air === 'ftr'), kept = up1.length;
    for (const u of up1.slice(1)) { u.n = 0; u.state = 'gone'; }
    for (const u of up1.slice(0, 1)) { const f = 0.35 / u.kit.bmr; u.n = 1; u.kit = { ftr: u.kit.ftr * f, bmr: 0.35 }; u.kit0 *= f; }
    (s as unknown as { nightKit: number }).nightKit = 0.35;
    expect(kept).toBeGreaterThan(0);
    let bombed = -1, wound = -1;
    while (!s.over) {
      s.step();
      const boxes = s.units.filter((u) => u.side === 'att' && u.air === 'bmr');
      if (bombed < 0 && boxes.every((b) => !up(b) || b.dropped > 0 || b.jettisoned || homeward(b))) bombed = s.t;
      if (bombed >= 0 && wound < 0 && s.winding()) wound = s.t;
    }
    expect(bombed).toBeGreaterThan(0);
    expect(wound).toBeGreaterThan(0);
    expect(wound - bombed).toBeLessThan(5);
  });
});

describe('a fight for the sky with nobody left to fight', () => {
  for (const [defenders, k] of [[1, 1], [1, 4], [1, 7], [2, 0]]) {
    it(`winds up once the last of ${defenders} defending squadron${defenders > 1 ? 's' : ''} is down or going home (battle ${k})`, () => {
      const s = sweep(defenders, k);
      expect(s.units.some((u) => u.air === 'bmr')).toBe(false);
      let clear = -1, wound = -1;
      while (!s.over) {
        s.step();
        const empty = s.units.every((u) => (u.side === 'def' ? homeward(u) : true)) && !s.units.some((u) => up(u) && u.contacts.length > 0);
        clear = empty ? (clear < 0 ? s.t : clear) : -1;
        if (s.winding()) wound = wound < 0 ? s.t : wound; else wound = -1;
      }
      expect(clear).toBeGreaterThan(0);
      expect(wound - clear).toBeLessThan(1);
      expect(s.over.seconds - clear).toBeLessThanOrEqual(SKY.quiet + 1);
      expect(s.over.how).toBe('objective');
    });
  }

  it('goes on while a defending squadron is still in the fight or still to take off', () => {
    const s = sweep(99);
    while (!s.over) {
      s.step();
      const left = s.units.some((u) => u.side === 'def' && !homeward(u)), out = s.units.some((u) => u.side === 'att' && !homeward(u));
      if (left && out) expect(s.winding(), `battle second ${s.t.toFixed(0)}`).toBe(false);
    }
  });
});
