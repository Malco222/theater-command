// The way home of an air battle (the air battle tester, 26 December 2026). Once the last bombers have bombed or turned
// back, a defending squadron that can bring no more of them down breaks off for home. Until then it sat on the box to
// the edge of the map, shooting nobody down, and the battle could not wind up while it did: two minutes on the rules'
// clock, near ten of the player's, with nothing falling. Who wins stays as it was, and so do the losses, but for a plane
// or two the gunners would still have got.
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { AirSim } from '../src/battle/air/sim';
import { SKY } from '../src/battle/air/book';
import { airTicket } from '../src/battle/air/ticket';
import type { AirUnit } from '../src/battle/air/types';

const WARS: Record<string, string[]> = { GER: ['UK', 'FRA'], UK: ['GER'], FRA: ['GER'] };

/** The k-th battle of a raid out of the September opening, the staff's own pick of groups. */
function raid(k: number, nat: string, name: string): AirSim {
  const g = startOpen(createGame(7, nat));
  for (const w of WARS[nat]) setWar(g, nat, w);
  g.seed = (7 + 7919 * k) >>> 0;
  g.flags.airBattles = k;
  const t = raidTargets(g, 'bomb', nat).find((x) => planRaid(g, 'bomb', x.id, undefined, nat).place === name)!;
  const s = new AirSim(airTicket(g, 'bomb', t.id, planRaid(g, 'bomb', t.id, undefined, nat).picked, nat).ticket!, { show: false });
  s.ai.att = s.ai.def = true;
  return s;
}

const up = (u: AirUnit): boolean => u.n > 0 && !['gone', 'withdrawn'].includes(u.state);
const homeward = (b: AirUnit): boolean => b.dropped > 0 || !!b.jettisoned || b.job.do === 'home' || b.state === 'routing';

/** Flies it to the end: when the last bomb fell, the last plane, and when the battle began to wind up. */
function fly(s: AirSim) {
  let bombs = 0, down = 0, wound = -1, idle = 0, dropped = 0, n = s.units.reduce((t, u) => t + u.n, 0);
  while (!s.over) {
    s.step();
    const d = s.units.reduce((t, u) => t + u.dropped, 0), left = s.units.reduce((t, u) => t + u.n, 0);
    if (d !== dropped) { dropped = d; bombs = s.t; wound = -1; }
    if (left !== n) { n = left; down = s.t; }
    if (bombs && wound < 0 && s.winding()) wound = s.t;
    // Once every bomber is homeward: a defender still at a box that has lost all it can lose, and at nothing else.
    const boxes = s.units.filter((u) => u.side === 'att' && u.air === 'bmr' && up(u));
    if (boxes.length && boxes.every(homeward)) {
      const most = s.place.law.most;
      const stuck = s.units.some((u) => u.side === 'def' && u.air === 'ftr' && up(u) && u.job.do !== 'home' && u.state !== 'routing' && u.contacts.length > 0
        && u.contacts.every((id) => { const b = s.unit(id); return !!b && b.air === 'bmr' && most * b.n0 <= b.n0 - b.n; }));
      idle = stuck ? idle + 1 : 0;
      expect(idle, `${s.place.name}, battle second ${s.t.toFixed(0)}`).toBeLessThan(5);
    }
  }
  return { bombs, down, wound, end: s.t, level: s.over.level };
}

// The rules the 3D game plays by (Release2Ship.cpp); without them hardly a squadron is left on the way home.
const G = globalThis as { TC_AIRRULES?: string };
const was = G.TC_AIRRULES;
beforeAll(() => { G.TC_AIRRULES = 'units,day,aces,rejoin,crash'; });
afterAll(() => { G.TC_AIRRULES = was; });

describe('the way home of an air battle', () => {
  // Before: 122, 253, 104, 119 and 124 seconds with nothing falling, from the last plane down to the winding up.
  for (const [k, nat, name] of [[1, 'UK', 'Bremen'], [3, 'UK', 'Hesse'], [1, 'FRA', 'Hesse'], [2, 'FRA', 'Rhineland'], [3, 'GER', 'Champagne']] as const) {
    it(`${nat} over ${name}: the last fighters break off once they can bring no more bombers down`, () => {
      const r = fly(raid(k, nat, name));
      expect(r.bombs).toBeGreaterThan(0);
      expect(r.wound).toBeGreaterThan(0);
      expect(r.wound - Math.max(r.bombs, r.down)).toBeLessThan(20);
      expect(r.end - r.wound).toBeLessThanOrEqual(SKY.quiet + 1);
    });
  }

  it('a squadron that breaks off says why: fought out only when it is, else that it can do no more against the bombers', () => {
    let out = 0, left = 0;
    for (const [k, nat, name] of [[1, 'UK', 'Bremen'], [3, 'UK', 'Hesse'], [3, 'GER', 'Champagne']] as const) {
      const s = raid(k, nat, name);
      while (!s.over) {
        s.step();
        for (const e of s.view().events) {
          if (e.what !== 'air:spent') continue;
          const u = s.unit(e.unit!)!;
          if (/ fought (itself|themselves) out /.test(e.text)) { out++; expect(u.vig, e.text).toBeLessThan(SKY.spent); }
          else { left++; expect(e.text).toMatch(/ can do no more against the bombers and heads? for home\.$/); expect(u.vig, e.text).toBeGreaterThanOrEqual(SKY.spent); }
        }
      }
    }
    expect(out).toBeGreaterThan(0);
    expect(left).toBeGreaterThan(0);
  });

  it('while any bomber is still on its way in, a defender keeps what it has for that one', () => {
    const s = raid(1, 'UK', 'Bremen');
    let home = 0;
    while (!s.over) {
      s.step();
      const boxes = s.units.filter((u) => u.side === 'att' && u.air === 'bmr' && up(u));
      if (boxes.length && boxes.every(homeward)) break;
      home = s.units.filter((u) => u.side === 'def' && u.air === 'ftr' && u.job.do === 'home' && u.vig >= SKY.spent).length;
    }
    expect(home).toBe(0);
  });
});
