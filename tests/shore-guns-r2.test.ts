// The shore guns (release 2; Brian 26 November 2026 03:49Z, "battleships should be able to bombard coastal towns and
// troops near them"; the design director's rulings 0-8, 04:58Z and 05:03Z). Behind one switch, the war's flag
// 'shoreGuns' (stage.json 'shoreGuns', false), held back from the ship list. With it on:
//   ruling 1   the bar to shell reads the raw weight of guns, 10 (one battleship, or four cruisers); the effect still goes
//              by the weight of fire, and the card names each by its own name;
//   ruling 2a  enemy troops in a province's fields can be shelled whoever holds its town; a city or a town only an enemy's;
//   ruling 5   the spotters (troops ashore, eyes in the air) set the share of the effect the shells keep;
//   ruling 6   a gale over the fleet's sea, or a sea the enemy holds, keeps it from standing in;
//   ruling 7   one model of a coast's batteries for the shelling and the harbour attack; battleships pay in readiness,
//              never sunk; heavy shells reach troops under shelter;
//   ruling 8   the computer's admirals aim at their own sight, shell round their own side's towns, and shell the beach of
//              their own staff's crossing.
// Off, every piece is as it was (tests/fleets.test.ts and tests/damage-control-240.test.ts pin that, unchanged).
import { describe, expect, it } from 'vitest';
import stage from '../data/campaign/stage.json';
import { carrierRules } from '../src/campaign/air';
import { wingShare } from '../src/campaign/carriers';
import { FLEET_ATTACK, planFleetAttack } from '../src/campaign/fleetattack';
import {
  SHORE, bombard, coastBatteries, detach, gunWeight, planBombard, rawGuns, setShoreGuns, shoreAI, shoreGunsOn, shoreSpot, whyNotBombard,
} from '../src/campaign/fleets';
import { createGame, relocate } from '../src/campaign/game';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { SIGHT, setFog, sightOf } from '../src/campaign/intel';
import { FLEETS, closedTo, fleetName, sail, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { SHOREGUNS_STAGE } from '../src/campaign/stage';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, orderFleet, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import { setWeather, skyAt } from '../src/campaign/weather';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// (Read as text the way the other tests read a source, Vite's '?raw' import, which tests/ahead/raw.d.ts declares for tsc.)
import shipList from '../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp?raw';

const cap = (t: string): string => t[0].toUpperCase() + t.slice(1);

const B = FLEETS.bombard;
type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Page = { headline: string; note: string; sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] };

/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month (seed 3: September 1939). */
function britain(seed = 3): Game {
  const g = startOpen(createGame(seed, 'UK'));
  for (let m = 0; m < 12; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) return g;
    endHuman(g);
  }
  throw new Error('Britain never went to war');
}
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region, dug = false): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id)!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = dug;
  return c;
}
/** The Home Fleet on patrol in the North Sea, and the war twice over: the switch off, and on. */
function off(on: boolean): { g: Game; home: Fleet; z: number } {
  const g = britain();
  setShoreGuns(g, on);
  const home = named(g, 'Home Fleet');
  const z = zoneOf(g, 'nsea');
  expect(orderFleet(g, home.id, z, 'patrol')).toBe(true);
  return { g, home, z };
}

describe('the switch (ruling 0)', () => {
  it('ships off: no new war carries it, the ship list does not take it, and it is the grand campaign only', () => {
    expect((stage as { shoreGuns?: boolean }).shoreGuns).toBe(false);
    expect(SHOREGUNS_STAGE).toBe(false);
    const g = britain();
    expect(g.flags.shoreGuns).toBeUndefined();
    expect(shoreGunsOn(g)).toBe(false);
    setShoreGuns(g, true);
    expect(g.flags.shoreGuns).toBe(1);
    expect(shoreGunsOn(g)).toBe(true);
    setShoreGuns(g, false);
    expect('shoreGuns' in g.flags).toBe(false);
    const h = createGame(3, 'UK');
    setShoreGuns(h, true);
    expect(shoreGunsOn(h)).toBe(false);
    // Held back: the 3D's ship list neither has a row for it nor switches it on.
    expect(shipList).toMatch(/EKind::CampaignRule/);
    expect(shipList).not.toMatch(/shoreguns/i);
    TC().load(saveGame(g));
    const before = (TC().save() as { text: string }).text;
    expect(TC().r2Ship(['shoregunsrule'])).toBeNull();
    expect((TC().save() as { text: string }).text).toBe(before);
  });

  it('is switched in any month from OPTIONS, and by TC.shoreGuns', () => {
    TC().load(saveGame(britain()));
    const on = TC().act('shoregunsrule:on') as { ok: boolean; note: string };
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/shore guns are on/);
    expect(loadGame((TC().save() as { text: string }).text)!.flags.shoreGuns).toBe(1);
    const no = TC().act('shoregunsrule:off') as { ok: boolean; note: string };
    expect(no.note).toMatch(/shore guns are off/);
    expect(loadGame((TC().save() as { text: string }).text)!.flags.shoreGuns).toBeUndefined();
    expect(TC().shoreGuns(true)).toEqual({ on: true });
    expect(TC().shoreGuns(false)).toEqual({ on: false });
  });

  it('off, a shelling writes nothing new: no spotting, the card\'s old lines', () => {
    const { g, home } = off(false);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const rep = bombard(g, home, r, 'troops')!;
    expect(rep).not.toBeNull();
    expect('spot' in rep).toBe(false);
    expect(rep.lines.map((l) => l.label)).toContain('Guns');
    expect(rep.lines.map((l) => l.label)).not.toContain('Heavy guns');
    expect(rep.lines.map((l) => l.label)).not.toContain('Spotting');
  });
});

describe('the bar to shell reads the raw weight of guns (ruling 1)', () => {
  it('one battleship, or four cruisers, can shell; three cruisers cannot; off, it still takes two battleships', () => {
    for (const on of [false, true]) {
      const { g, home } = off(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      const bb = detach(g, home, { bb: 1 })!, ca3 = detach(g, home, { ca: 3 })!, ca4 = detach(g, home, { ca: 4 })!;
      expect([rawGuns(bb), rawGuns(ca3), rawGuns(ca4)]).toEqual([10, 9, 12]);
      if (!on) {
        for (const f of [bb, ca3, ca4]) expect(whyNotBombard(g, f, r, 'troops')).toBe(`${cap(fleetName(f))} has too few heavy guns to shell a coast: their raw weight is ${rawGuns(f)}, and 20 is needed (two battleships, or seven cruisers).`);
        continue;
      }
      expect(whyNotBombard(g, bb, r, 'troops')).toBeNull();
      expect(whyNotBombard(g, ca4, r, 'troops')).toBeNull();
      expect(whyNotBombard(g, ca3, r, 'troops')).toBe(`${cap(fleetName(ca3))} has too few heavy guns to shell a coast: their raw weight is 9, and ${SHORE.least} is needed (one battleship, or four cruisers).`);
    }
  });

  it('the effect goes by the weight of fire, and the card names the bar and the effect apart', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const bb = detach(g, home, { bb: 1 })!;
    const plan = planBombard(g, bb, r, 'troops');
    expect(plan.why).toBeNull();
    expect(plan.guns).toBeCloseTo(gunWeight(g, bb), 12);
    expect(plan.raw).toBe(10);
    const labels = plan.lines.map((l) => l.label);
    expect(labels).not.toContain('Guns');
    const heavy = plan.lines.find((l) => l.label === 'Heavy guns')!;
    expect(heavy.value).toBe(`Raw weight 10: ${SHORE.least} is needed to shell a coast`);
    expect(heavy.effect).toBe('A battleship counts 10, a cruiser 3, a destroyer 0.4');
    const fire = plan.lines.find((l) => l.label === 'Weight of fire')!;
    expect(fire.value).toBe(`${Math.round(gunWeight(g, bb))}`);
    expect(fire.effect).not.toMatch(/needed/);
  });
});

describe('troops in the fields of a town of his own side (ruling 2(a))', () => {
  it('can be shelled whoever holds the town; the city and the town only where an enemy holds them', () => {
    for (const on of [false, true]) {
      const { g, home } = off(on);
      // Lincolnshire, Britain's, with a German corps in its fields (none of Britain's there: the two never share a field).
      const york = place(g, 'Lincolnshire');
      expect(york.ctrl).toBe('UK');
      expect(york.units.length).toBe(0);
      york.fort = { lv: 3, vs: [] };
      const c = put(g, 'GER', york);
      expect(york.units).toContain(c);
      expect(york.ctrl).toBe('UK');
      if (!on) {
        expect(whyNotBombard(g, home, york, 'troops')).toBe('The enemy does not hold Lincolnshire.');
        continue;
      }
      expect(whyNotBombard(g, home, york, 'troops')).toBeNull();
      expect(whyNotBombard(g, home, york)).toBeNull();
      expect(whyNotBombard(g, home, york, 'city')).toBe('The enemy does not hold Lincolnshire.');
      expect(whyNotBombard(g, home, york, 'town')).toBe('The enemy does not hold Lincolnshire.');
      const plan = planBombard(g, home, york, undefined, 'UK');
      expect(plan.can).toEqual({ troops: true, city: false, town: false });
      expect(plan.what).toBe('troops');
      // The fortress is his own: its batteries do not answer his fleet.
      expect(plan.fort).toBe(0);
      expect(plan.reply).toBe(0);
      const rep = bombard(g, home, york, 'troops', 'UK')!;
      expect(rep.defNat).toBe('GER');
      expect(c.org).toBeLessThan(0.9);
      expect(rep.sunk).toEqual({ bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 });
      expect(g.headlines.some((h) => h.text.includes('shells the German troops at Lincolnshire'))).toBe(true);
      // With no enemy in its fields there is nothing there to shell.
      const anglia = place(g, 'East Anglia');
      expect(whyNotBombard(g, home, anglia)).toBe('East Anglia is not in enemy hands, and no enemy troops stand there.');
    }
  });
});

describe('spotting the fall of shot (ruling 5)', () => {
  it('base alone, more with troops of his side ashore beside the coast, more with aircraft from his carriers', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const bbs = detach(g, home, { bb: 2 })!;
    const P = SHORE.spot;
    const alone = shoreSpot(g, bbs, r, ['GER']);
    expect(alone).toEqual({ spot: P.base, ashore: false, air: null, closed: false });
    // The cut on troops keeps the spotting's share of what it was.
    setShoreGuns(g, false);
    const cutOff = planBombard(g, bbs, r, 'troops').cut;
    const cityOff = planBombard(g, bbs, r, 'city').output;
    setShoreGuns(g, true);
    const plan = planBombard(g, bbs, r, 'troops');
    expect(plan.cut).toBeCloseTo(cutOff * P.base, 12);
    expect(plan.lines.find((l) => l.label === 'Spotting')!.value).toBe('Nobody ashore or overhead to see the fall of shot');
    // The works of a city, a big fixed target, keep half the shortfall.
    expect(cityOff).toBeGreaterThan(0);
    expect(P.works).toBe(0.5);
    expect(planBombard(g, bbs, r, 'city').output).toBeCloseTo(cityOff * (1 - (1 - P.base) * P.works), 12);
    // His troops on the border by land.
    const nb = r.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'GER' && !g.links.some(([a, b]) => (a === r.id && b === x.id) || (a === x.id && b === r.id)))!;
    const ours = put(g, 'UK', nb);
    expect(nb.units).toContain(ours);
    expect(shoreSpot(g, bbs, r, ['GER'])).toEqual({ spot: P.base + P.ashore, ashore: true, air: null, closed: false });
    // Fortress crews are no spotters.
    const kind = ours.kind;
    ours.kind = 'fort';
    expect(shoreSpot(g, bbs, r, ['GER']).ashore).toBe(false);
    ours.kind = kind;
    // His side holds the sky over the coast: eyes in the air without a carrier. An ally's sky counts as his own.
    const sky = g.sky[r.id];
    g.sky[r.id] = { nat: 'UK', turn: g.turn };
    expect(shoreSpot(g, bbs, r, ['GER'])).toEqual({ spot: Math.min(1, P.base + P.ashore + P.air), ashore: true, air: 'sky', closed: false });
    g.sky[r.id] = { nat: 'FRA', turn: g.turn };
    expect(shoreSpot(g, bbs, r, ['GER']).air).toBe(g.nations.FRA.alive && g.nations.FRA.atWar.includes('GER') ? 'sky' : null);
    if (sky) g.sky[r.id] = sky; else delete g.sky[r.id];
    expect(shoreSpot(g, bbs, r, ['GER']).air).toBeNull();
    // The Home Fleet's carriers have their aircraft aboard: eyes in the air.
    expect(home.ships.cv).toBeGreaterThan(0);
    expect(carrierRules(g) ? wingShare(g, home) : 1).toBeGreaterThan(0);
    const both = shoreSpot(g, home, r, ['GER']);
    expect(both).toEqual({ spot: Math.min(1, P.base + P.ashore + P.air), ashore: true, air: 'carrier', closed: false });
    const rep = bombard(g, home, r, 'troops')!;
    expect(rep.spot).toBe(both.spot);
  });

  it('a closed sky over the coast keeps the aircraft down, with the weather on; with it off the sky is not read', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    let closedAt = -1;
    for (let t = 1; t < 80 && closedAt < 0; t++) {
      const h = loadGame(saveGame(g))!;
      h.turn = t;
      setWeather(h, true);
      if (skyAt(h, r.id) === 'closed') closedAt = t;
    }
    expect(closedAt).toBeGreaterThan(0);
    const h = loadGame(saveGame(g))!;
    h.turn = closedAt;
    const fleet = named(h, 'Home Fleet');
    expect(shoreSpot(h, fleet, h.regions[r.id], ['GER']).air).toBe('carrier');
    expect(shoreSpot(h, fleet, h.regions[r.id], ['GER']).closed).toBe(false);
    setWeather(h, true);
    const sp = shoreSpot(h, fleet, h.regions[r.id], ['GER']);
    expect(sp.closed).toBe(true);
    expect(sp.spot).toBe(SHORE.spot.base);
  });
});

describe('a gale, or a sea the enemy holds (ruling 6)', () => {
  it('keeps the ships from standing in, for every side; off, the guns speak as before', () => {
    // Seed 3, September 1939: a gale over the North Sea, once heavy seas blow.
    for (const on of [false, true]) {
      const { g, home } = off(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      setHeavySeas(g, true);
      const why = whyNotBombard(g, home, r, 'troops');
      if (on) expect(why).toBe(`A gale blows over the North Sea: the ${home.name} cannot stand in to the coast this month.`);
      else expect(why).toBeNull();
    }
  });

  it('a sea closed to its nation stops it too', () => {
    for (const on of [false, true]) {
      const { g, home, z } = off(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      const ger = named(g, 'Battle Fleet');
      expect(sail(g, ger, z, 'patrol')).toBe(true);
      ger.ships.bb = 80;
      expect(closedTo(g, z, 'UK')).toBe(true);
      const why = whyNotBombard(g, home, r, 'troops');
      if (on) expect(why).toBe(`The enemy's fleets hold the North Sea: the ${home.name} cannot stand in to the coast this month.`);
      else expect(why).toBeNull();
    }
  });
});

describe('the coast\'s batteries: one model for every use (ruling 7)', () => {
  it('answer the shelling as before on the light ships, and wear the battleships rather than sink them', () => {
    const plans = [false, true].map((on) => {
      const { g, home } = off(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      r.fort = { lv: 4, vs: [] };
      return { g, home, r, plan: planBombard(g, home, r, 'troops') };
    });
    const [p0, p1] = plans.map((x) => x.plan);
    const bat = coastBatteries(plans[1].g, plans[1].r, 'UK');
    expect(bat).toEqual({ lv: 4, guns: 4 * SHORE.batteries.guns, sink: Math.min(SHORE.batteries.most, 4 * SHORE.batteries.guns * SHORE.batteries.sink) });
    expect(p1.fort).toBe(4);
    expect(p1.reply).toBeCloseTo(p0.reply, 12);
    expect(p0.wear).toBeUndefined();
    expect(p1.wear).toBeCloseTo(SHORE.batteries.bbWear * p1.reply, 12);
    expect(p1.ready).toBeCloseTo(p0.ready - p1.wear!, 12);
    expect(p1.lines.find((l) => l.label === 'Shore batteries')!.effect).toMatch(/; the batteries do not sink battleships, but their fire costs the fleet about \d+% more of its readiness$/);
    for (const [k, { g, home, r }] of plans.entries()) {
      const ready = home.ready, bb = home.ships.bb;
      const rep = bombard(g, home, r, 'troops')!;
      expect(home.ships.bb).toBe(bb);
      expect(rep.sunk.bb).toBe(0);
      expect(home.ready).toBeCloseTo(ready - B.ready - (k ? p1.wear! : 0), 12);
      if (k) expect(rep.result).toMatch(bb === 1 ? / The shore batteries hit the battleship but did not sink it, and cost the fleet \d+% more of its readiness\./ : / The shore batteries hit the battleships but sank none of them, and cost the fleet \d+% more of its readiness\./);
      else expect(rep.result).not.toMatch(/hit the battleship/);
    }
    // A fleet with no battleships pays nothing more.
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    r.fort = { lv: 4, vs: [] };
    const light = detach(g, home, { ca: 6, dd: 6 })!;
    expect(planBombard(g, light, r, 'troops').wear).toBe(0);
  });

  it('the harbour attack reads the same batteries with the switch on, and its own figure with it off', () => {
    const g = startOpen(createGame(3, 'GER'));
    for (let k = 0; !humanUp(g) && k < 50; k++) stepAI(g);
    setFog(g, false);
    const battle = named(g, 'Battle Fleet'), home = named(g, 'Home Fleet');
    sail(g, home, home.home, 'port');
    const scapa = g.regions[home.base];
    scapa.fort = { lv: 2, vs: [] };
    expect(planFleetAttack(g, battle.id, home.id, null)!.shore).toBe(2 * FLEET_ATTACK.gunsPerLevel);
    setShoreGuns(g, true);
    expect(planFleetAttack(g, battle.id, home.id, null)!.shore).toBe(coastBatteries(g, scapa, 'GER').guns);
    // One model: a change to the batteries' guns moves the harbour attack and the shelling together.
    const keep = SHORE.batteries.guns;
    try {
      SHORE.batteries.guns = keep * 1.5;
      expect(planFleetAttack(g, battle.id, home.id, null)!.shore).toBeCloseTo(2 * keep * 1.5, 12);
      expect(coastBatteries(g, scapa, 'GER').sink).toBeCloseTo(Math.min(SHORE.batteries.most, 2 * keep * 1.5 * SHORE.batteries.sink), 12);
      setShoreGuns(g, false);
      expect(planFleetAttack(g, battle.id, home.id, null)!.shore).toBe(2 * FLEET_ATTACK.gunsPerLevel);
    } finally {
      SHORE.batteries.guns = keep;
    }
    // Works that serve a side not at war with the fleet do not fire on it.
    expect(coastBatteries(g, scapa, 'UK').lv).toBe(0);
  });

  it('heavy shells reach troops under shelter, by the battleships\' share of the weight', () => {
    for (const on of [false, true]) {
      const { g, home } = off(on);
      const r = place(g, 'Hamburg');
      const c = put(g, 'GER', r, true);
      const plan = planBombard(g, home, r, 'troops');
      expect(plan.lines.some((l) => l.label === 'Heavy shells')).toBe(on);
      const rep = bombard(g, home, r, 'troops')!;
      const share = (home.ships.bb * B.guns.bb) / rawGuns(home);
      const shelter = on ? B.troops.dug + (1 - B.troops.dug) * SHORE.pierce * share : B.troops.dug;
      expect(c.org).toBeCloseTo(0.9 - rep.cut * shelter, 9);
    }
  });
});

describe('the computer\'s admirals (ruling 8(c), 8(d), and their own sight)', () => {
  /** Britain's fleets in harbour, and Germany's Battle Fleet on patrol in the North Sea, stronger there. */
  function germanSea(on: boolean): { g: Game; ger: Fleet; z: number } {
    const g = britain();
    setShoreGuns(g, on);
    setFog(g, true);
    const z = zoneOf(g, 'nsea');
    for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
    const ger = named(g, 'Battle Fleet');
    // (It shelled the Polish coast in Germany's own month: that month's shelling is forgotten for the test.)
    ger.ships.bb = 6; ger.ready = 1;
    delete ger.shelled;
    return { g, ger, z };
  }

  it('shell enemy troops round a coastal town of their own side, with the switch on', () => {
    for (const on of [false, true]) {
      const { g, ger, z } = germanSea(on);
      expect(sail(g, ger, z, 'patrol')).toBe(true);
      const bremen = place(g, 'Bremen');
      expect(bremen.ctrl).toBe('GER');
      put(g, 'UK', bremen);
      shoreAI(g, 'GER');
      const rep = g.shoreReports.find((x) => x.nat === 'GER' && x.region === bremen.id);
      if (!on) { expect(rep).toBeUndefined(); continue; }
      expect(rep).toBeDefined();
      expect(rep!.what).toBe('troops');
      expect(rep!.defNat).toBe('UK');
      expect(rep!.fleet).toBe('Battle Fleet');
    }
  });

  it('shell the beach of their own staff\'s named crossing beforehand, before any other coast', () => {
    for (const on of [false, true]) {
      const { g, ger, z } = germanSea(on);
      expect(sail(g, ger, z, 'patrol')).toBe(true);
      const york = place(g, 'Yorkshire'), bremen = place(g, 'Bremen');
      put(g, 'UK', york);
      // A coast with more divisions to shell: troops of the enemy's round a town of its own side's.
      const many = put(g, 'UK', bremen);
      many.divs = 50;
      g.flags['st:aim:GER'] = york.id + 1;
      g.flags['st:quay:GER'] = bremen.id + 1;
      const from = g.shoreReports.length;
      shoreAI(g, 'GER');
      const rep = g.shoreReports.slice(from).filter((x) => x.nat === 'GER');
      if (!on) { expect(rep.some((x) => x.region === york.id)).toBe(false); continue; }
      expect(rep.map((x) => x.region)).toEqual([york.id]);
      expect(rep[0].what).toBe('troops');
    }
  });

  it('aim at what their own side has seen, as the player does: a beach no German eye is on is not shelled from harbour', () => {
    const { g, ger, z } = germanSea(true);
    for (const f of g.fleets) if (f.nat === 'GER' && f.duty !== 'raid') sail(g, f, f.home, 'port');
    expect(ger.stance).toBe('port');
    const york = place(g, 'Yorkshire'), bremen = place(g, 'Bremen');
    put(g, 'UK', york);
    g.flags['st:aim:GER'] = york.id + 1;
    g.flags['st:quay:GER'] = bremen.id + 1;
    expect(sightOf(g, 'GER')[york.id]).toBe(SIGHT.none);
    const snap = saveGame(g);
    shoreAI(g, 'GER');
    expect(g.shoreReports.some((x) => x.nat === 'GER' && x.region === york.id)).toBe(false);
    // A German squadron at sea in the North Sea, too light to shell, sees its coasts: the Battle Fleet puts out and shells the beach.
    const h = loadGame(snap)!;
    const scouts = named(h, 'Swinemunde Fleet');
    expect(rawGuns(scouts)).toBeLessThan(SHORE.least);
    expect(sail(h, scouts, z, 'patrol')).toBe(true);
    expect(sightOf(h, 'GER')[york.id]).not.toBe(SIGHT.none);
    shoreAI(h, 'GER');
    const rep = h.shoreReports.find((x) => x.nat === 'GER' && x.region === york.id);
    expect(rep).toBeDefined();
    expect(rep!.fleet).toBe('Battle Fleet');
  });
});

describe('a war played with the shore guns on', () => {
  it('the computer\'s admirals shell within the same rules, and every report carries its spotting', () => {
    const g = startOpen(createGame(1, null));
    setShoreGuns(g, true);
    for (let m = 0; m < 14; m++) runTurnAI(g);
    expect(g.shoreReports.length).toBeGreaterThan(0);
    for (const rep of g.shoreReports) {
      expect(['troops', 'town']).toContain(rep.what);
      expect(rep.ships.bb * B.guns.bb + rep.ships.ca * B.guns.ca + rep.ships.dd * B.guns.dd).toBeGreaterThanOrEqual(SHORE.least);
      expect(rep.spot).toBeGreaterThanOrEqual(SHORE.spot.base);
      expect(rep.spot).toBeLessThanOrEqual(1);
      expect(rep.sunk.bb).toBe(0);
      if (rep.what === 'troops') expect(rep.cut).toBeLessThanOrEqual(B.troops.max * 1.16);
      expect(g.regions[rep.region].seas).toContain(rep.zone);
    }
    const keys = g.shoreReports.map((r) => `${r.turn}:${r.region}`);
    expect(new Set(keys).size).toBe(keys.length);
  }, 60_000);
});

describe('the shell card through the bridge (ruling 1, 5, 6, 7)', () => {
  it('on a coast of his own side, the troops\' row carries the flag of the enemy in its fields (ruling 2(a))', () => {
    const { g, home } = off(true);
    const york = place(g, 'Lincolnshire');
    expect(york.ctrl).toBe('UK');
    put(g, 'GER', york);
    TC().load(saveGame(g));
    const card = TC().page(`shell:${home.id}:${york.id}`) as { sections: { rows: { nat: string; title: string }[] }[] };
    expect(card.sections[0].rows.map((x) => [x.title, x.nat])).toEqual([['The troops on the coast', 'GER']]);
    // On an enemy's coast the row is its holder's, as before.
    const hamburg = place(g, 'Hamburg');
    put(g, 'GER', hamburg);
    TC().load(saveGame(g));
    const there = TC().page(`shell:${home.id}:${hamburg.id}`) as { sections: { rows: { nat: string; title: string }[] }[] };
    expect(there.sections[0].rows.find((x) => x.title === 'The troops on the coast')!.nat).toBe(hamburg.ctrl);
  });

  it('names the bar and the effect apart, says the spotting, and gives the gale\'s reason where the ships cannot stand in', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    TC().load(saveGame(g));
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(card.headline).toBe(`Home Fleet: weight of fire ${Math.round(gunWeight(g, home))}`);
    const lines = card.sections[0].rows[0].lines;
    expect(lines.some((l) => l.startsWith('Heavy guns: ') && /Raw weight/.test(l))).toBe(true);
    expect(lines.some((l) => l.startsWith('Weight of fire: '))).toBe(true);
    expect(lines.some((l) => l.startsWith('Spotting: '))).toBe(true);
    expect(lines.some((l) => l.startsWith('Guns: '))).toBe(false);
    // In a gale the card says why, in the rules' words.
    setHeavySeas(g, true);
    TC().load(saveGame(g));
    const gale = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(gale.sections[0].rows).toEqual([]);
    expect(gale.sections[0].text).toBe(`A gale blows over the North Sea: the ${home.name} cannot stand in to the coast this month.`);
    // Off, the card is the card it was.
    setHeavySeas(g, false);
    setShoreGuns(g, false);
    TC().load(saveGame(g));
    const was = TC().page(`shell:${home.id}:${r.id}`) as Page;
    // (the headline names the weight of fire on and off alike: the UI director's words, 26 November 2026 17:57Z)
    expect(was.headline).toBe(`Home Fleet: weight of fire ${Math.round(gunWeight(g, home))}`);
    expect(was.sections[0].rows[0].lines.some((l) => l.startsWith('Guns: '))).toBe(true);
    expect(was.sections[0].rows[0].lines.some((l) => l.startsWith('Spotting: '))).toBe(false);
  });
});
