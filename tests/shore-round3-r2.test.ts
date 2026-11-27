// The shore guns, round 3 (release 2): the design director's rulings of 26 November 2026 17:57Z on the builders' nine
// readings, on Brian's "battleships should be able to bombard coastal towns and troops near them" (03:49Z). Each is
// behind the switch the ruling names ('shoreGuns' here; 'staffKeepsOrders' in tests/staff-keeps-orders-r2.test.ts);
// off, every war plays as it did:
//   item 1  ruling 8(e)'s jobs: a fleet its admirals send to blockade a port its army stands round, or to cover the
//           homeland against an invasion across that sea, as its staff's own plan names that job for it (navalAI's
//           reasons for its sea; navy.ts NamedJobs), keeps the readiness for it after a shelling, as on the named
//           crossing (the same 0.4-after test);
//   item 7  every sortie reads navalAI's keep-out through the same function (navy.ts keptOut): shoreAI's, with the shore
//           guns on (the carriers' sortie runs in the base game, so it takes staffKeepsOrders' row).
import { describe, expect, it } from 'vitest';
import { createGame, relocate, setWar } from '../src/campaign/game';
import { SHORE, rawGuns, setShoreGuns, shoreAI } from '../src/campaign/fleets';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { setFog } from '../src/campaign/intel';
import { FLEETS, NAVY, airOver, atSea, fleetPower, homeAt, keptOut, navalAI, sail, seaSide, zoneOf, type NamedJobs } from '../src/campaign/navy';
import { besieged, besiegerOf, feeders } from '../src/campaign/siege';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month (seed 3: September 1939). */
let britainSave = '';
function britain(): Game {
  if (!britainSave) {
    const g = startOpen(createGame(3, 'UK'));
    for (let m = 0; m < 12 && !britainSave; m++) {
      let guard = 0;
      while (!humanUp(g) && guard++ < 200) stepAI(g);
      beginHuman(g);
      if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) britainSave = saveGame(g);
      else endHuman(g);
    }
    if (!britainSave) throw new Error('Britain never went to war');
  }
  return loadGame(britainSave)!;
}
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
const linked = (g: Game, a: number, b: number): boolean => g.links.some(([x, y]) => (x === a && y === b) || (x === b && y === a));
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id && !x.town)!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  expect(c.reg).toBe(r.id);
  return c;
}
const shelledBy = (g: Game, nat: string, from = 0): Fleet['name'][] => g.shoreReports.slice(from).filter((r) => r.nat === nat).map((r) => r.fleet);

/**
 * Britain's fleets in harbour, Germany's surface fleets in harbour but a squadron too light to shell at sea in the North
 * Sea (its eyes on the coast), British troops in Yorkshire with a German corps beside them: a coast both the base game's
 * admirals and the shore guns' shell, from a sortie of the Battle Fleet. No crossing is named.
 */
function sortie(on: boolean): { g: Game; ger: Fleet; z: number; york: Region } {
  const g = britain();
  setShoreGuns(g, on);
  setHeavySeas(g, false);
  setFog(g, true);
  const z = zoneOf(g, 'nsea');
  for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA' || (f.nat === 'GER' && f.duty !== 'raid')) sail(g, f, f.home, 'port');
  for (const k of Object.keys(g.flags)) if (k.startsWith('st:aim:') || k.startsWith('st:quay:')) delete g.flags[k];
  const scouts = named(g, 'Swinemunde Fleet');
  expect(rawGuns(scouts)).toBeLessThan(SHORE.least);
  expect(sail(g, scouts, z, 'patrol')).toBe(true);
  const ger = named(g, 'Battle Fleet');
  ger.ships.bb = 6; ger.ready = 1;
  delete ger.shelled;
  expect(atSea(ger)).toBe(false);
  const york = place(g, 'Yorkshire');
  const nb = york.nb.map((j) => g.regions[j]).find((x) => !linked(g, york.id, x.id) && x.ctrl === 'UK')!;
  put(g, 'UK', york);
  put(g, 'GER', nb);
  return { g, ger, z, york };
}
/** Britain's bombers command the North Sea: her aircraft over it outweigh Germany's by more than navy.json air.avoid. */
function bombers(g: Game, z: number): void {
  for (let k = 0; k < 40 && airOver(g, z, 'GER', true) - airOver(g, z, 'GER', false) <= NAVY.air.avoid + 5; k++) g.nations.UK.air *= 1.5;
  expect(airOver(g, z, 'GER', true) - airOver(g, z, 'GER', false)).toBeGreaterThan(NAVY.air.avoid);
}

describe('every sortie reads navalAI\'s keep-out, by its one function (item 7, design director 26 Nov 17:57Z)', () => {
  it('keptOut is navalAI\'s own test: the bombers\' margin, a fleet lately struck in the sea, and neither over a homeland invaded with a fighting chance', () => {
    const { g, ger, z } = sortie(false);
    expect(keptOut(g, ger, z, false)).toBeNull();
    bombers(g, z);
    expect(keptOut(g, ger, z, false)).toBe('air');
    expect(keptOut(g, ger, z, true)).toBeNull();
    const h = sortie(false);
    h.ger.struck = [h.g.turn, 1, h.z];
    expect(keptOut(h.g, h.ger, h.z, false)).toBe('struck');
    expect(keptOut(h.g, h.ger, h.z, true)).toBeNull();
    // (A sea the fleet was struck in long ago, or another sea, keeps it out no longer.)
    h.ger.struck = [h.g.turn - 99, 1, h.z];
    expect(keptOut(h.g, h.ger, h.z, false)).toBeNull();
    // homeAt: the homeland invaded across the sea, with half the enemy's strength or more there.
    expect(homeAt(h.g, 'GER', h.z, 10, 10)).toBe(false);
  });

  it('shoreAI\'s sortie: off, the Battle Fleet puts out into a sea the enemy\'s bombers command to shell; on, it stays in', () => {
    for (const on of [false, true]) {
      const { g, ger, z, york } = sortie(on);
      // With the sea clear of bombers, both shell Yorkshire from a sortie.
      const h = loadGame(saveGame(g))!;
      const was = h.shoreReports.length;
      shoreAI(h, 'GER');
      expect(h.shoreReports.slice(was).filter((r) => r.nat === 'GER').map((r) => [r.fleet, r.region]), `clear, ${on}`).toEqual([['Battle Fleet', york.id]]);
      bombers(g, z);
      // The sortie's own test still lets it out: its side would be the stronger there with it.
      expect(seaSide(g, z, 'GER', false).total + fleetPower(g, ger)).toBeGreaterThanOrEqual(FLEETS.ai.sortie * seaSide(g, z, 'GER', true).total);
      const from = g.shoreReports.length;
      shoreAI(g, 'GER');
      if (!on) {
        expect(shelledBy(g, 'GER', from)).toEqual(['Battle Fleet']);
        expect(atSea(ger)).toBe(true);
        continue;
      }
      expect(keptOut(g, ger, z, false)).toBe('air');
      expect(shelledBy(g, 'GER', from)).toEqual([]);
      expect(atSea(ger)).toBe(false);
    }
  });
});

describe('the jobs the staff\'s own plan names for a fleet: a blockade, the homeland\'s cover (item 1, design director 26 Nov 17:57Z)', () => {
  /** Britain's fleets in harbour, no crossing named, Germany's Battle Fleet on patrol in the North Sea, fit. */
  function northSea(): { g: Game; ger: Fleet; z: number } {
    const g = britain();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    setFog(g, true);
    const z = zoneOf(g, 'nsea');
    for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:aim:') || k.startsWith('st:quay:')) delete g.flags[k];
    const ger = named(g, 'Battle Fleet');
    ger.ships.bb = 6; ger.ready = 1;
    delete ger.shelled;
    expect(sail(g, ger, z, 'patrol')).toBe(true);
    return { g, ger, z };
  }
  /** Whether the Battle Fleet shells a coast at readiness `ready`, after navalAI has named its jobs (or with `jobs` given). */
  const shells = (g: Game, ger: Fleet, ready: number, jobs: NamedJobs): number[] => {
    const h = loadGame(saveGame(g))!;
    const f = h.fleets.find((x) => x.id === ger.id)!;
    f.ready = ready;
    const from = h.shoreReports.length;
    shoreAI(h, 'GER', null, jobs);
    return h.shoreReports.slice(from).filter((x) => x.fleet === f.name).map((x) => x.region);
  };

  it('a blockade: the admirals send the Battle Fleet to close the Skagerrak off Oslo, which German troops stand round; it keeps the readiness for it after a shelling', () => {
    const { g, ger } = northSea();
    // Germany at war with Norway, a German corps in the fields of Oslo, whose town the Norwegians hold and feed by sea.
    setWar(g, 'GER', 'NOR');
    const oslo = place(g, 'Oslo');
    const away = g.regions.find((x) => x.ctrl === 'NOR' && x.id !== oslo.id && !oslo.nb.includes(x.id))!;
    for (const u of [...oslo.units]) relocate(g, u, away);
    put(g, 'GER', oslo);
    expect(besieged(g, oslo) && besiegerOf(g, oslo) === 'GER' && feeders(g, oslo).length > 0).toBe(true);
    const skag = zoneOf(g, 'skag');
    expect(oslo.seas).toEqual([skag]);
    // (A battle fleet the admirals give a patrol's duties: only such a fleet is sent to blockade.)
    ger.duty = 'patrol';
    const jobs: NamedJobs = new Map();
    navalAI(g, 'GER', undefined, null, jobs);
    expect(ger.zone).toBe(skag);
    expect(atSea(ger)).toBe(true);
    expect(jobs.get(ger.id)).toEqual({ zone: skag, jobs: ['blockade'] });
    // Under the bar after the shelling (0.45 less 0.1): held back for the blockade. Over it: it shells a coast of the
    // Skagerrak (the Norwegians round Oslo, or the defences of the town).
    expect(shells(g, ger, 0.45, jobs)).toEqual([]);
    const coast = shells(g, ger, 0.55, jobs);
    expect(coast.length).toBe(1);
    expect(g.regions[coast[0]].seas).toContain(skag);
    // The job is the fleet's, as its staff's plan named it: the same fleet on the same sea with no job named for it shells.
    expect(shells(g, ger, 0.45, new Map())).toEqual(coast);
  });

  it('the homeland\'s cover: the enemy holds a coast of Germany\'s on the North Sea, and the Battle Fleet sent to cover it keeps the readiness for it', () => {
    const { g, ger, z } = northSea();
    const bremen = place(g, 'Bremen');
    for (const u of [...bremen.units]) relocate(g, u, g.regions.find((r) => r.ctrl === 'GER' && !r.seas.length && r.id !== bremen.id)!);
    bremen.ctrl = 'UK';
    put(g, 'UK', bremen);
    const nb = bremen.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'GER' && !linked(g, bremen.id, x.id))!;
    put(g, 'GER', nb);
    expect(homeAt(g, 'GER', z, 1, 0)).toBe(true);
    const jobs: NamedJobs = new Map();
    navalAI(g, 'GER', undefined, null, jobs);
    expect(ger.zone).toBe(z);
    expect(jobs.get(ger.id)?.zone).toBe(z);
    expect(jobs.get(ger.id)?.jobs).toContain('invasion');
    expect(shells(g, ger, 0.45, jobs)).toEqual([]);
    expect(shells(g, ger, 0.55, jobs)).toEqual([bremen.id]);
    expect(shells(g, ger, 0.45, new Map())).toEqual([bremen.id]);
  });

  it('a fleet sent for nothing but its usual beat names no job; and the admirals name none with the shore guns off', () => {
    const { g, ger } = northSea();
    const jobs: NamedJobs = new Map();
    navalAI(g, 'GER', undefined, null, jobs);
    expect(jobs.has(ger.id)).toBe(false);
    // Off, the month's orders are the same, whether a record is asked for or not: the record writes nothing in the game.
    const a = northSea().g, b = loadGame(saveGame(a))!;
    setShoreGuns(a, false); setShoreGuns(b, false);
    navalAI(a, 'GER');
    navalAI(b, 'GER', undefined, null, new Map());
    expect(saveGame(b)).toBe(saveGame(a));
  });
});
