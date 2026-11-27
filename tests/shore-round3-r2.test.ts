// The shore guns, round 3 (release 2): the design director's rulings of 26 November 2026 17:57Z on the builders' nine
// readings, on Brian's "battleships should be able to bombard coastal towns and troops near them" (03:49Z). Each is
// behind the switch the ruling names ('shoreGuns' here; 'staffKeepsOrders' in tests/staff-keeps-orders-r2.test.ts);
// off, every war plays as it did:
//   item 1  ruling 8(e)'s jobs: a fleet its admirals send to blockade a port its army stands round, or to cover the
//           homeland against an invasion across that sea, as its staff's own plan names that job for it (navalAI's
//           reasons for its sea; navy.ts NamedJobs), keeps the readiness for it after a shelling, as on the named
//           crossing (the same 0.4-after test);
//   item 2  the battleships' wear is bbWear (2) x the batteries' reply after the fleet's damage control, in a shelling,
//           the gunfire from the sea and a harbour attacked (as built; pinned here);
//   item 3  ruling 7's one model of a coast's batteries in the attack on a fleet in a defended harbour (fleetattack.ts):
//           harm by class, as in the shelling and the gunfire from the sea; the batteries' share of the defence sinks
//           no battleship and wears its fleet instead, the cruisers and destroyers as before, on the card and in the fight;
//   item 4  the staff shells its named beach every month the crossing stays named, and stops the month it is not: the
//           flags st:aim and st:quay are the whole of it, and shoreAI keeps no count of months of its own;
//   item 7  every sortie reads navalAI's keep-out through the same function (navy.ts keptOut): shoreAI's, with the shore
//           guns on (the carriers' sortie runs in the base game, so it takes staffKeepsOrders' row);
//   item 8  the sky over a coast is held only if it is held against each foe whose troops are shelled, each read through
//           air.ts skyHeld (fleets.ts shoreSpot, as round 2 built it; its test stays in tests/shore-eyes-r2.test.ts, "with
//           troops of more than one nation shelled, the sky must be held against every one of them").
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { createGame, relocate, setWar } from '../src/campaign/game';
import { SHORE, batteriesHarm, bombard, coastBatteries, planBombard, rawGuns, setShoreGuns, shoreAI } from '../src/campaign/fleets';
import { assess } from '../src/campaign/game';
import { orderFleetAttack, planFleetAttack } from '../src/campaign/fleetattack';
import { shares } from '../src/campaign/seaplan';
import { SHIP_RESEARCH, dcOf, techOf } from '../src/campaign/tech';
import { CARRIERS } from '../src/campaign/air';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { setFog } from '../src/campaign/intel';
import { FLEETS, NAVY, airOver, atSea, fleetPower, homeAt, keptOut, navalAI, sail, seaSide, zoneOf, type NamedJobs } from '../src/campaign/navy';
import { besieged, besiegerOf, feeders } from '../src/campaign/siege';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, orderFleet, stepAI } from '../src/campaign/turn';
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

describe('the batteries of a harbour attacked harm by class (item 3, design director 26 Nov 17:57Z)', () => {
  /** Germany at the table in her own month; the Home Fleet in Scapa Flow under a strong fortress; the Battle Fleet, ten battleships, sent at it. */
  let germanySave = '';
  function scapa(on: boolean): { g: Game; battle: Fleet; home: Fleet; r: Region } {
    if (!germanySave) {
      const g0 = startOpen(createGame(3, 'GER'));
      for (let k = 0; !humanUp(g0) && k < 50; k++) stepAI(g0);
      germanySave = saveGame(g0);
    }
    const g = loadGame(germanySave)!;
    setFog(g, false);
    setShoreGuns(g, on);
    const battle = named(g, 'Battle Fleet'), home = named(g, 'Home Fleet');
    sail(g, home, home.home, 'port');
    battle.ships.bb = 10; battle.ready = 1;
    const r = g.regions[home.base];
    r.fort = { lv: 8, vs: [] };
    return { g, battle, home, r };
  }

  it('the share: the battleships sink only at the part that is not the batteries\', and the rest wears the fleet, twice the reply after its damage control', () => {
    const { g } = scapa(true);
    const p = 0.4, share = 0.25, dc = dcOf(g, 'GER');
    const h = batteriesHarm(g, 'GER', share, p);
    expect(h.bb).toBeCloseTo(p * (1 - share), 12);
    expect(h.reply).toBeCloseTo((p * share) / dc, 12);
    expect(h.wear).toBeCloseTo(SHORE.batteries.bbWear * h.reply, 12);
    // Batteries that were the whole of the defence would sink no battleship at all.
    expect(batteriesHarm(g, 'GER', 1, p).bb).toBe(0);
  });

  it('the card: the same batteries, fewer battleships likely lost, the cruisers and destroyers as before, and the wear said; off, the card it was', () => {
    const off = scapa(false), on = scapa(true);
    const p0 = planFleetAttack(off.g, off.battle.id, off.home.id, null)!, p1 = planFleetAttack(on.g, on.battle.id, on.home.id, null)!;
    expect(p1.shore).toBe(coastBatteries(on.g, on.r, 'GER').guns);
    expect(p1.shore).toBe(p0.shore);
    expect(p1.theirs.total).toBeCloseTo(p0.theirs.total, 9);
    expect(p1.win).toBe(p0.win);
    expect(p0.wear).toBeUndefined();
    expect(p1.wear!).toBeGreaterThan(0);
    for (const c of ['cv', 'ca', 'dd'] as const) expect(p1.likely.ours[c], c).toBe(p0.likely.ours[c]);
    expect(p1.likely.ours.bb).toBeLessThanOrEqual(p0.likely.ours.bb);
    expect(p1.likely.theirs).toEqual(p0.likely.theirs);
    expect(p1.range.ours[1].bb).toBeLessThanOrEqual(p0.range.ours[1].bb);
    const line = (p: typeof p0): string => p.lines.find((l) => l.label === 'Shore batteries')!.effect!;
    expect(line(p0)).toBe(`Worth ${Math.round(p0.shore)} to the defence`);
    expect(line(p1)).toMatch(new RegExp(`^Worth ${Math.round(p1.shore)} to the defence\\. They sink no battleship: their fire on the battleships is likely to cost the Battle Fleet about \\d+% more of its readiness$`));
  });

  it('the fight: the same dice, the cruisers and destroyers and the enemy\'s losses as before, no more battleships lost, and the fleet worn by the batteries\' share', () => {
    const off = scapa(false), on = scapa(true);
    const bb = off.battle.ships.bb;
    const r0 = orderFleetAttack(off.g, off.battle.id, off.home.id)!.report!, r1 = orderFleetAttack(on.g, on.battle.id, on.home.id)!.report!;
    expect(r1.odds).toBe(r0.odds);
    expect(r1.won).toBe(r0.won);
    expect(r1.dPower).toBeCloseTo(r0.dPower, 9);
    expect(r1.def.map((x) => x.sunk)).toEqual(r0.def.map((x) => x.sunk));
    for (const c of ['cv', 'ca', 'dd', 'ss'] as const) expect(r1.att[0].sunk[c], c).toBe(r0.att[0].sunk[c]);
    expect(r1.att[0].sunk.bb).toBeLessThanOrEqual(r0.att[0].sunk.bb);
    expect(on.battle.ships.bb).toBe(bb - r1.att[0].sunk.bb);
    const share = on.r.fort!.lv * SHORE.batteries.guns / r1.dPower;
    const wear = batteriesHarm(on.g, 'GER', share, shares(r1.odds).ours).wear;
    expect(wear).toBeGreaterThan(0);
    expect(on.battle.ready).toBeCloseTo(Math.max(0, off.battle.ready - wear), 12);
    const line = (r: typeof r0): string => r.lines.find((l) => l.label === 'Shore batteries')!.effect!;
    expect(line(r0)).toBe(`Worth ${on.r.fort!.lv * SHORE.batteries.guns} to the defence`);
    expect(line(r1)).toBe(`${line(r0)}. They sank no battleship: their fire on the battleships cost the Battle Fleet ${Math.round(wear * 100)}% of readiness`);
  });

  it('the battleships\' losses fall by the batteries\' share, over many fights', () => {
    let lost0 = 0, lost1 = 0;
    for (let t = 0; t < 12; t++) {
      const off = scapa(false), on = scapa(true);
      off.g.turn += t; on.g.turn += t;
      lost0 += orderFleetAttack(off.g, off.battle.id, off.home.id)!.report!.att[0].sunk.bb;
      lost1 += orderFleetAttack(on.g, on.battle.id, on.home.id)!.report!.att[0].sunk.bb;
    }
    expect(lost0).toBeGreaterThan(0);
    expect(lost1).toBeLessThan(lost0);
  });
});

describe('the named beach is shelled every month the crossing stays named (item 4, design director 26 Nov 17:57Z)', () => {
  it('month after month while the flags stand, past any half year of its own, and not the month the crossing is no longer named', () => {
    const g = britain();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    setFog(g, true);
    const z = zoneOf(g, 'nsea');
    for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:aim') || k.startsWith('st:quay')) delete g.flags[k];
    const ger = named(g, 'Battle Fleet');
    ger.ships.bb = 6;
    expect(sail(g, ger, z, 'patrol')).toBe(true);
    // British troops on the beach of Yorkshire, and no German army beside it: the beach is the only reason to shell it.
    const york = place(g, 'Yorkshire'), bremen = place(g, 'Bremen');
    put(g, 'UK', york);
    expect(york.nb.some((j) => g.regions[j].units.some((u) => !u.dead && u.nat === 'GER'))).toBe(false);
    g.flags['st:aim:GER'] = york.id + 1;
    g.flags['st:aimAt:GER'] = g.turn;
    g.flags['st:quay:GER'] = bremen.id + 1;
    const month = (): number[] => {
      g.turn++;
      ger.ready = 1;
      const from = g.shoreReports.length;
      shoreAI(g, 'GER');
      return g.shoreReports.slice(from).filter((r) => r.nat === 'GER' && r.fleet === ger.name).map((r) => r.region);
    };
    // Nine months running, the flags standing: the beach every month (the half year a beach stays named is takeAim's,
    // which gives the beach up by deleting the flags; shoreAI counts nothing of its own).
    for (let m = 0; m < 9; m++) expect(month(), `month ${m}`).toEqual([york.id]);
    // The staff no longer names the crossing: no shelling of the beach that month.
    delete g.flags['st:aim:GER'];
    expect(month()).toEqual([]);
    // Named again, shelled again at once.
    g.flags['st:aim:GER'] = york.id + 1;
    expect(month()).toEqual([york.id]);
    // The quay given up is the crossing given up too.
    delete g.flags['st:quay:GER'];
    expect(month()).toEqual([]);
  });
});

describe('the battleships\' wear is twice the batteries\' reply after damage control (item 2, design director 26 Nov 17:57Z)', () => {
  const R = SHIP_RESEARCH()!;
  let was = false;
  beforeEach(() => { was = R.dc.on; });
  afterEach(() => { R.dc.on = was; });
  /** Damage control researched by a nation, with its switch on (ruling 240). */
  const give = (g: Game, nat: string): void => { R.dc.on = true; const t = techOf(g, nat)!; if (!t.done.includes('damagecontrol')) t.done.push('damagecontrol'); };

  it('a shelling: bbWear x the batteries\' share of the light ships after damage control, forecast and paid alike', () => {
    const g = britain();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const home = named(g, 'Home Fleet');
    expect(orderFleet(g, home.id, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    r.fort = { lv: 4, vs: [] };
    const plain = planBombard(g, home, r, 'troops');
    expect(dcOf(g, 'UK')).toBe(1);
    give(g, 'UK');
    const dc = dcOf(g, 'UK');
    expect(dc).toBe(CARRIERS.strike.dc);
    expect(dc).toBeGreaterThan(1);
    const sink = coastBatteries(g, r, 'UK').sink;
    const plan = planBombard(g, home, r, 'troops');
    expect(plan.reply).toBeCloseTo(sink / dc, 12);
    expect(plan.wear!).toBeCloseTo(SHORE.batteries.bbWear * (sink / dc), 12);
    expect(plan.wear!).toBeCloseTo(plain.wear! / dc, 12);
    const ready = home.ready;
    bombard(g, home, r, 'troops');
    expect(home.ready).toBeCloseTo(ready - FLEETS.bombard.ready - plan.wear!, 12);
  });

  it('the gunfire from the sea in a battle at Bremen: the same figure', () => {
    const g = britain();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const home = named(g, 'Home Fleet');
    expect(home.zone).toBe(zoneOf(g, 'nsea'));
    const r = place(g, 'Bremen');
    const uk = g.corps.find((c) => c.name === 'Northern Command')!;
    relocate(g, uk, place(g, 'Hanover'));
    const ger = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !g.regions[c.reg].seas.length)!;
    relocate(g, ger, r);
    r.fort = { lv: 4, vs: [] };
    give(g, 'UK');
    const dc = dcOf(g, 'UK');
    const k = assess(g, [uk], r).sea!.att.fleets.find((x) => x.id === home.id)!;
    expect(k.sink).toBe(coastBatteries(g, r, 'UK').sink);
    expect(k.reply).toBeCloseTo(k.sink / dc, 12);
    expect(k.wear).toBeCloseTo(SHORE.batteries.bbWear * (k.sink / dc), 12);
  });

  it('a harbour attacked: the batteries\' share of the fight\'s losses, after damage control, the same way', () => {
    const g = britain();
    setShoreGuns(g, true);
    give(g, 'UK');
    const dc = dcOf(g, 'UK');
    for (const [share, p] of [[0.2, 0.5], [0.35, 0.18], [0.1, 0.03]]) {
      const h = batteriesHarm(g, 'UK', share, p);
      expect(h.reply).toBeCloseTo((p * share) / dc, 12);
      expect(h.wear).toBeCloseTo(SHORE.batteries.bbWear * h.reply, 12);
    }
    expect(SHORE.batteries.bbWear).toBe(2);
  });
});
