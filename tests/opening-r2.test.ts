// Openings (release 2; Brian, 16 December 2026: "if they see your bogged down in one thearter they might try and take
// advantage of it else where", "support your allies"). src/campaign/opening.ts: two pure readings, tiedDown and
// helpsAlly, from what the watcher knows: the true map with 'The enemy under your fog' off, its own picture with it on.
import { describe, expect, it } from 'vitest';
import { AGAINST, HERE, LATELY, WATCHING, friendOf, helpRead, helpsAlly, tiedDown, tiedRead } from '../src/campaign/opening';
import { setStaffFog } from '../src/campaign/staffknows';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { atWar, createGame, fieldArmy } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

/** A war nobody plays (seed 3), so many months in: by the ninth Germany is fighting in the west. */
function war(months: number, fog = false): Game {
  const g = startOpen(createGame(3, null as unknown as string));
  for (let m = 0; m < months; m++) runTurnAI(g);
  if (fog) setStaffFog(g, true);
  return g;
}

describe('tiedDown', () => {
  it('is nothing for an army with no other war, and for a country that is not there', () => {
    const g = war(1);
    const idle = Object.keys(g.nations).find((n) => g.nations[n].alive && g.nations[n].atWar.length === 0 && fieldArmy(g, n) > 3)!;
    expect(tiedDown(g, 'GER', idle)).toBe(0);
    expect(tiedDown(g, 'GER', 'GER')).toBe(0);
    expect(tiedDown(g, 'GER', 'NOWHERE')).toBe(0);
  });

  it('reads an army at war elsewhere as taken up, by whom, and never writes or rolls anything', () => {
    for (const fog of [false, true]) {
      const g = war(8, fog);
      expect(atWar(g, 'GER', 'FRA')).toBe(true);
      const before = saveGame(g);
      const r = tiedRead(g, 'SOV', 'GER');
      expect(r.tied).toBeGreaterThan(0.3);
      expect(r.tied).toBeLessThanOrEqual(1);
      expect(r.away).toBeCloseTo(Object.values(r.against).reduce((s, v) => s + v, 0), 9);
      expect(Object.keys(r.against).every((e) => e !== 'SOV' && atWar(g, 'GER', e))).toBe(true);
      expect(r.here + r.away).toBeLessThanOrEqual(r.army * 1.6);
      expect(tiedDown(g, 'SOV', 'GER')).toBe(r.tied);
      expect(tiedRead(g, 'SOV', 'GER')).toEqual(r);
      expect(saveGame(g)).toBe(before);
    }
  });

  it('under the fog the watcher goes by what it can know: an army hidden from it may change its make-up and the reading stays', () => {
    const g = war(8, true);
    const r = tiedRead(g, 'SOV', 'GER');
    const sight = sightOf(g, 'SOV');
    const hidden = g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.reg >= 0 && sight[c.reg] === SIGHT.none);
    expect(hidden.length).toBeGreaterThan(0);
    for (const c of hidden) { c.kind = 'arm'; c.xp = 1; c.org = 0.4; }
    expect(tiedRead(g, 'SOV', 'GER')).toEqual(r);
    // The army's size it goes by is the one anyone may know: to the nearest ten divisions.
    expect(r.army % 10).toBe(0);
  });

  it('a quiet front counts by half: an army that only watches is easier to take away', () => {
    const g = war(8);
    const r = tiedRead(g, 'SOV', 'GER');
    for (const e of Object.keys(r.against)) g.nations.GER.lastFight[e] = g.turn - LATELY - 1;
    // (What stands beside another enemy's ground counts by half; what is only held far away counts as it did.)
    const after = tiedRead(g, 'SOV', 'GER');
    expect(after.away).toBeLessThan(r.away);
    expect(after.away).toBeGreaterThanOrEqual(r.away * WATCHING - 1e-6);
    expect(HERE).toBeLessThanOrEqual(AGAINST + 1);
  });
});

describe('helpsAlly', () => {
  it('is nothing where no friend fights the target or anyone it stands behind', () => {
    const g = war(1);
    const idle = Object.keys(g.nations).find((n) => g.nations[n].alive && g.nations[n].atWar.length === 0 && !friendOf(g, n, 'FRA') && !friendOf(g, n, 'POL') && n !== 'ITA')!;
    expect(helpsAlly(g, 'ITA', 'ITA')).toBe(0);
    expect(helpRead(g, 'ITA', idle).friend === null || helpRead(g, 'ITA', idle).direct === false).toBe(true);
  });

  it('names the friend a blow would help most, and is worth more the more of the target\'s army is on that friend', () => {
    for (const fog of [false, true]) {
      const g = war(8, fog);
      expect(friendOf(g, 'ITA', 'GER')).toBe(true);
      const before = saveGame(g);
      const h = helpRead(g, 'ITA', 'FRA');
      expect(h.friend).toBe('GER');
      expect(h.direct).toBe(true);
      expect(h.help).toBeGreaterThan(0.25);
      expect(h.help).toBeLessThanOrEqual(1);
      expect(helpsAlly(g, 'ITA', 'FRA')).toBe(h.help);
      expect(saveGame(g)).toBe(before);
    }
  });
});
