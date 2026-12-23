// The enemy's air staffs under your fog (release 2; Brian, 16 December 2026: "have the other countries go off what they
// can see or know with spies or intel from their allies" and "have the same type of fog of war impact"; 24 November:
// "you should be able to bomb a german city but you dont know what your up against without doing recon").
// src/campaign/airfog.ts skiesReckoned and the fog on raids, behind g.flags.staffFog and g.flags.rfog. The gate: off,
// every staff reads the true map as before; on, it bases its fighters by the fields its side sees, the groups it met
// and the load the other fields on the map have as a rule, and weighs a harbour strike as it weighs a raid.
import { beforeAll, describe, expect, it } from 'vitest';
import { STAFF_FOG, setStaffFog } from '../src/campaign/staffknows';
import { raidFogOn, skiesReckoned, switchRaidFog } from '../src/campaign/airfog';
import { airAI, airfieldsHold } from '../src/campaign/air';
import { sightOf } from '../src/campaign/intel';
import { fieldKnown } from '../src/campaign/fieldstate';
import { allied, atWar, createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { stepAI } from '../src/campaign/turn';
import type { AirFleet, AirReport, Game } from '../src/campaign/types';

const clone = (g: Game): Game => loadGame(saveGame(g))!;
/** The enemy's land groups on fields this country does not know (fieldstate.ts fieldKnown: not in full sight, no agent there). */
const hidden = (g: Game, nat: string): AirFleet[] => {
  const s = sightOf(g, nat);
  return g.airFleets.filter((f) => f.ship === undefined && f.base >= 0 && f.ftr + f.bmr > 0 && atWar(g, nat, f.nat) && !fieldKnown(g, nat, f.base, s));
};
const bases = (g: Game, nat: string): string => g.airFleets.filter((f) => f.nat === nat).map((f) => `${f.id}@${f.base}`).join(' ');

let war: Game;
beforeAll(() => {
  // A war nobody plays, seed 3, four months in: Britain and France against Germany.
  war = startOpen(createGame(3, null));
  setStaffFog(war, true);
  switchRaidFog(war, true);
  while (war.turn < 5) stepAI(war);
}, 120000);

describe('what an air staff reckons with', () => {
  it('reads the true map with the switch off, and in the player\'s own seat', () => {
    const g = clone(war);
    expect(skiesReckoned(g, 'UK')).not.toBeNull();
    g.human = 'UK';
    expect(skiesReckoned(g, 'UK')).toBeNull();
    g.human = null;
    setStaffFog(g, false);
    expect(skiesReckoned(g, 'UK')).toBeNull();
  });

  it('counts a group on a field in its sight as it is, and names none out of it', () => {
    const g = clone(war);
    // (France, with the German frontier in sight, knows some German fields; Britain, across the sea, none of them.)
    const s = sightOf(g, 'FRA');
    const list = skiesReckoned(g, 'FRA')!;
    const seen = g.airFleets.filter((f) => f.ship === undefined && f.ftr + f.bmr > 0 && atWar(g, 'FRA', f.nat) && fieldKnown(g, 'FRA', f.base, s));
    expect(seen.length).toBeGreaterThan(0);
    expect(hidden(g, 'FRA').length).toBeGreaterThan(0);
    expect(hidden(g, 'UK').length).toBeGreaterThan(3);
    for (const f of seen) expect(list.some((x) => x.how === 'seen' && x.name === f.name && x.base === f.base && x.ftr === f.ftr && x.bmr === f.bmr)).toBe(true);
    for (const nat of ['FRA', 'UK']) for (const f of hidden(g, nat)) expect(skiesReckoned(g, nat)!.some((x) => x.how === 'seen' && x.name === f.name)).toBe(false);
  });

  it('gives every other airfield on the map its usual load, whatever stands on it', () => {
    const g = clone(war);
    g.airReports = [];
    const was = JSON.stringify(skiesReckoned(g, 'UK')!.filter((x) => x.how === 'field'));
    const list = hidden(g, 'UK');
    for (const f of list) { f.base = list[0].base; f.ftr *= 3; f.bmr *= 3; }
    expect(JSON.stringify(skiesReckoned(g, 'UK')!.filter((x) => x.how === 'field'))).toBe(was);
    const berlin = g.nations.GER.capital;
    const at = skiesReckoned(g, 'UK')!.find((x) => x.base === berlin)!;
    expect(at.ftr + at.bmr).toBeCloseTo(airfieldsHold(g, berlin) * STAFF_FOG.air.fill.capital, 5);
  });

  it('remembers for three months the field a group it met flew from, and what it went home with', () => {
    const g = clone(war);
    // (A German group on a field neither Britain nor France knows.)
    const both = hidden(g, 'UK').filter((x) => x.nat === 'GER' && hidden(g, 'FRA').includes(x));
    const f = both[0];
    const target = g.regions.find((r) => r.ctrl === 'UK' && !r.overseas)!;
    const rep = { id: 1, turn: g.turn, mission: 'bomb', region: target.id, zone: -1, attNat: 'GER', defNat: 'UK', att: [{ nat: 'GER', fleet: f.name, id: f.id, base: f.base, leader: null, ftr: 40, bmr: 100, lostFtr: 5, lostBmr: 20 }], def: [] } as unknown as AirReport;
    g.airReports = [rep];
    const from = f.base;
    f.base = both.find((x) => x.base !== from)!.base;
    const met = skiesReckoned(g, 'UK')!.filter((x) => x.how === 'met');
    expect(met.map((x) => [x.base, x.ftr, x.bmr])).toEqual([[from, 35, 80]]);
    // (An ally at war beside it reads the same report; a country the raid did not touch does not.)
    expect(allied(g, 'FRA', 'UK')).toBe(true);
    expect(skiesReckoned(g, 'FRA')!.some((x) => x.how === 'met')).toBe(true);
    expect(skiesReckoned(g, 'GER')!.some((x) => x.how === 'met')).toBe(false);
    rep.turn = g.turn - STAFF_FOG.air.met;
    expect(skiesReckoned(g, 'UK')!.some((x) => x.how === 'met')).toBe(false);
  });
});

describe('the marked cards, in the air', () => {
  /** Britain's air month, with every hidden German group gathered on one field at three times its strength, or as it stands. */
  const month = (fog: boolean, marked: boolean): string => {
    const g = clone(war);
    setStaffFog(g, fog); switchRaidFog(g, fog);
    if (!fog) g.intel.airSeen = {};
    if (marked) { const list = hidden(g, 'UK'), near = list.find((x) => x.ftr > 0) ?? list[0]; for (const f of list) { f.base = near.base; f.ftr *= 3; f.bmr *= 3; } }
    airAI(g, 'UK');
    return bases(g, 'UK');
  };
  it('with the true map its fighters go where the hidden aircraft are; under the fog they cannot', () => {
    expect(month(false, true)).not.toBe(month(false, false));
    expect(month(true, true)).toBe(month(true, false));
  });
});

describe('Scout before you raid, the switch', () => {
  it('goes on and off in any month of a grand campaign, and notes what is in sight at once', () => {
    const g = clone(war);
    g.human = 'FRA';
    expect(switchRaidFog(g, false)).toBe(true);
    expect(raidFogOn(g)).toBe(false);
    delete g.intel.airSeen;
    expect(switchRaidFog(g, true)).toBe(true);
    expect(raidFogOn(g)).toBe(true);
    expect(Object.keys((g.intel.airSeen as Record<string, object> | undefined)?.FRA ?? {}).length).toBeGreaterThan(0);
    const past = createGame(3, 'FRA');
    expect(switchRaidFog(past, true)).toBe(false);
  });
});
