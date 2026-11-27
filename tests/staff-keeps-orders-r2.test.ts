// The staff keeps to fleets with an order (release 2; the design director's ruling 8, 26 November 2026 05:03Z, on Brian's
// "battleships should be able to bombard coastal towns and troops near them" of 03:49Z): "the staff never borrows a
// fleet that has an order or keeps harbour; a player's order is his." One fault, behind its own switch, the war's flag
// 'staffKeepsOrders' (stage.json 'staffKeepsOrders', false), apart from the shore guns and held back from the ship list.
// Each case is shown as it is on the base with the switch off (cd095d639 does the same: the identity kit says so), and
// mended with it on:
//   (a)     a navy that keeps its harbours (fleets.json 'harbour': the computer's Italy once Mussolini has fallen) puts
//           a surface fleet out to shell a coast (shoreAI), to lay mines (aiMines) or to shadow (aiShadows), and a
//           shadow it set before keeps the sea;
//   (b)     where his admirals run the navy, they shell with a fleet at sea that he ordered himself (shoreAI's at-sea
//           branch tests no keptByHand);
//   task    a task force is his order: they shell with it at sea, and once he hands them the navy afresh (which clears
//           every fleet's own order, 1.5.1) they take it off its job;
//   why     a fleet his admirals said waits in harbour is sent out (to shell, or to fly its carriers' strikes) and its
//           page still says it waits in harbour;
//   B       flying the strike wing of a fleet he has ordered, or of a task force, is borrowing that fleet (the design
//           director, 26 November 2026 17:19Z): the carriers' staff (seaStaff) flies it from where it lies, at sea too;
//           and with the air war handed too, the air staff (airAI's raids) flies it on a raid of its own.
//   item 5  handing him the navy clears every fleet's own order (1.5.1), but a task force stays his, month after month
//           (the design director, 26 November 2026 17:57Z: pinned here);
//   item 6  the shadow relay's fresh squadron (shadow.ts reliefFor) is taken from harbour whatever its orders: a fleet he
//           keeps there by his own order, a task force of his, a surface fleet of a navy that keeps its harbours (the
//           design director, 26 November 2026 17:57Z: the same fault as ruling 8's, read by the same staffLeaves);
//   item 7  the carriers' desk sends a fleet out into a sea its admirals keep their fleets out of, the enemy's bombers
//           commanding it (the design director, 26 November 2026 17:57Z: every sortie reads navalAI's keep-out, navy.ts
//           keptOut; the carriers' sortie is the base game's, so it takes this switch's row); and so do the staff's other
//           sorties, all the base game's: the minelayer (aiMines), the cruisers set on a quarry (aiShadows) and the
//           shadow relay's relief from harbour (reliefFor);
//   review  that keep-out is navalAI's, read where navalAI reads it (the mend review, 27 November 2026): it holds no
//           raider's submarines, which navalAI sails to their station whatever aircraft are over it, and no fleet of a
//           player who keeps the navy in his own hand, where no admirals of his are at work.
import { describe, expect, it } from 'vitest';
import stage from '../data/campaign/stage.json';
import { CARRIERS, airAI } from '../src/campaign/air';
import { seaStaff } from '../src/campaign/carriers';
import { byHand, setDesk } from '../src/campaign/depth';
import { handOver, staffMonth } from '../src/campaign/desks';
import { detach, shoreAI } from '../src/campaign/fleets';
import { fleetWhy, setFleetWhy } from '../src/campaign/fleetwhy';
import { createGame, placeName, relocate, setWar } from '../src/campaign/game';
import { setFog } from '../src/campaign/intel';
import { aiMines, setSeaMines } from '../src/campaign/mines';
import {
  NAVY, airOver, atSea, fleetPower, fleetsOf, keepsHarbour, keptByHand, keptByOrder, keptOut, navalAI, sail, seaSide, setStaffKeepsOrders,
  staffKeepsOrdersOn, staffLeaves,
} from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { SHADOW, aiShadows, setShadow, setShadowRelay, shadowLine, shadowsFollow } from '../src/campaign/shadow';
import { STAFFKEEPSORDERS_STAGE } from '../src/campaign/stage';
import { startOpen } from '../src/campaign/staff';
import { makeTask, onJob, setTaskForce } from '../src/campaign/taskforce';
import { beginHuman, endHuman, humanUp, orderFleet, orderShadowFleet, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// (Read as text the way the other tests read a source, Vite's '?raw' import, which tests/ahead/raw.d.ts declares for tsc.)
import shipList from '../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp?raw';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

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
/** A grand war nobody plays, 1943 by the clock: Britain at war with Germany and Italy, and Mussolini fallen. */
function italyFallen(on: boolean): Game {
  const g = startOpen(createGame(3, null));
  setWar(g, 'GER', 'UK');
  setWar(g, 'ITA', 'UK');
  g.turn = 48;
  g.flags['event:mussolini-falls'] = 48;
  setStaffKeepsOrders(g, on);
  expect(keepsHarbour(g, 'ITA')).toBe(true);
  return g;
}
const sea = (g: Game, name: string): number => g.seas.findIndex((z) => z.name === name);
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id)!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  expect(c.reg).toBe(r.id);
  return c;
}
/** A corps of `nat` set down beside `coast`, on a neighbour cleared of anyone at war with it. */
function beside(g: Game, nat: string, coast: Region): Corps {
  const foe = (u: Corps): boolean => !u.dead && g.nations[nat].atWar.includes(u.nat);
  const n = g.regions[coast.nb.find((j) => !g.regions[j].units.some(foe)) ?? coast.nb[0]];
  const away = g.regions.find((r) => r.ctrl === 'GER' && r.id !== coast.id && r.id !== n.id && !coast.nb.includes(r.id) && !r.seas.length)!;
  for (const u of [...n.units]) if (foe(u)) relocate(g, u, away);
  return put(g, nat, n);
}
/**
 * Britain at war, the navy handed to her admirals (her own month, before they have done its work), German troops on
 * the coast of Schleswig-Holstein with a British corps beside them, and the Home Fleet on patrol in the North Sea.
 */
function handed(on: boolean, kept: 'hand' | 'task' | 'none'): { g: Game; home: Fleet } {
  const g = britain();
  setStaffKeepsOrders(g, on);
  setTaskForce(g, true);
  expect(setDesk(g, 'navy', true)).toBe(true);
  const home = named(g, 'Home Fleet');
  if (kept === 'none') expect(sail(g, home, sea(g, 'North Sea'), 'patrol')).toBe(true);
  else expect(orderFleet(g, home.id, sea(g, 'North Sea'), 'patrol')).toBe(true);
  if (kept === 'task') expect(makeTask(g, home)).toBe(true);
  expect(keptByHand(g, home)).toBe(kept !== 'none');
  const coast = place(g, 'Schleswig-Holstein');
  put(g, 'GER', coast);
  beside(g, 'UK', coast);
  return { g, home };
}
const shelledBy = (g: Game, nat: string): string[] => g.shoreReports.filter((r) => r.nat === nat && r.turn === g.turn).map((r) => r.fleet);

describe('the switch (ruling 8: its own row, apart from the shore guns)', () => {
  it('ships off: no new war carries it, the ship list does not take it, and it is the grand campaign only', () => {
    expect((stage as { staffKeepsOrders?: boolean }).staffKeepsOrders).toBe(false);
    expect(STAFFKEEPSORDERS_STAGE).toBe(false);
    const g = britain();
    expect(g.flags.staffKeepsOrders).toBeUndefined();
    expect(staffKeepsOrdersOn(g)).toBe(false);
    setStaffKeepsOrders(g, true);
    expect(g.flags.staffKeepsOrders).toBe(1);
    expect(staffKeepsOrdersOn(g)).toBe(true);
    // Not the shore guns' switch, nor tied to it.
    expect(g.flags.shoreGuns).toBeUndefined();
    setStaffKeepsOrders(g, false);
    expect('staffKeepsOrders' in g.flags).toBe(false);
    const h = createGame(3, 'UK');
    setStaffKeepsOrders(h, true);
    expect(staffKeepsOrdersOn(h)).toBe(false);
    // Held back: the 3D's ship list neither has a row for it nor switches it on.
    expect(shipList).toMatch(/EKind::CampaignRule/);
    expect(shipList).not.toMatch(/staffkeepsorders/i);
    TC().load(saveGame(g));
    const before = (TC().save() as { text: string }).text;
    expect(TC().r2Ship(['staffkeepsordersrule'])).toBeNull();
    expect((TC().save() as { text: string }).text).toBe(before);
  });

  it('is switched in any month from OPTIONS, and by TC.staffKeepsOrders', () => {
    TC().load(saveGame(britain()));
    const on = TC().act('staffkeepsordersrule:on') as { ok: boolean; note: string };
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Your orders are your own/);
    expect(loadGame((TC().save() as { text: string }).text)!.flags.staffKeepsOrders).toBe(1);
    const no = TC().act('staffkeepsordersrule:off') as { ok: boolean; note: string };
    expect(no.ok).toBe(true);
    expect(no.note).toMatch(/as before/);
    expect(loadGame((TC().save() as { text: string }).text)!.flags.staffKeepsOrders).toBeUndefined();
    expect(TC().staffKeepsOrders(true)).toEqual({ on: true });
    expect(TC().staffKeepsOrders(false)).toEqual({ on: false });
  });

  it('who is left alone: his own order, a task force, and the surface fleets of a navy that keeps harbour; off, nobody new', () => {
    const { g, home } = handed(true, 'task');
    expect(keptByOrder(g, home)).toBe(true);
    // Handed the navy afresh, the fleet's own order is cleared (1.5.1); the task force is still his order.
    delete home.ordered;
    expect(keptByHand(g, home)).toBe(false);
    expect(keptByOrder(g, home)).toBe(true);
    expect(staffLeaves(g, home)).toBe(true);
    setStaffKeepsOrders(g, false);
    expect(keptByOrder(g, home)).toBe(false);
    expect(staffLeaves(g, home)).toBe(false);
    const ita = italyFallen(true);
    for (const f of fleetsOf(ita, 'ITA')) expect(staffLeaves(ita, f), f.name).toBe(f.duty !== 'raid');
    // A computer's fleets carry no order of a player's, and a navy that does not keep harbour is anyone's.
    for (const f of fleetsOf(ita, 'GER')) expect(staffLeaves(ita, f), f.name).toBe(false);
    setStaffKeepsOrders(ita, false);
    for (const f of fleetsOf(ita, 'ITA')) expect(staffLeaves(ita, f)).toBe(false);
  });
});

describe('(a) a navy that keeps its harbours sends no surface fleet out', () => {
  it('to shell: off, the admirals keep the Italian fleet in and then shoreAI sorties it to shell Sidi Barrani; on, it stays in', () => {
    for (const on of [false, true]) {
      const g = italyFallen(on);
      for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
      put(g, 'UK', place(g, 'Sidi Barrani'));
      navalAI(g, 'ITA');
      const first = named(g, '1st Fleet');
      expect(atSea(first)).toBe(false);
      shoreAI(g, 'ITA');
      if (!on) {
        expect(atSea(first)).toBe(true);
        expect(shelledBy(g, 'ITA')).toEqual(['1st Fleet']);
        continue;
      }
      expect(fleetsOf(g, 'ITA').filter((f) => f.duty !== 'raid').some(atSea)).toBe(false);
      expect(shelledBy(g, 'ITA')).toEqual([]);
    }
  });

  it('nor shells with one that is out: a fleet of such a navy at sea is not stood in to a coast', () => {
    for (const on of [false, true]) {
      const g = italyFallen(on);
      for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
      put(g, 'UK', place(g, 'Sidi Barrani'));
      const first = named(g, '1st Fleet');
      expect(sail(g, first, sea(g, 'Libyan Sea'), 'patrol')).toBe(true);
      shoreAI(g, 'ITA');
      expect(shelledBy(g, 'ITA')).toEqual(on ? [] : ['1st Fleet']);
    }
  });

  it('to lay mines: off, a surface fleet sails to lay a field; on, none does (its submarines may)', () => {
    const laid = (on: boolean): string[] => {
      const out: string[] = [];
      for (let t = 48; t < 60; t++) {
        const g = italyFallen(on);
        g.turn = t; g.flags['event:mussolini-falls'] = t;
        setSeaMines(g, true);
        navalAI(g, 'ITA');
        const was = new Map(fleetsOf(g, 'ITA').map((f) => [f.id, atSea(f)]));
        aiMines(g, 'ITA');
        for (const f of fleetsOf(g, 'ITA')) if (f.mined === t && !was.get(f.id)) out.push(`${f.duty}`);
      }
      return out;
    };
    expect(laid(false)).toContain('patrol');
    expect(laid(true).filter((d) => d !== 'raid')).toEqual([]);
  });

  it('to shadow: off, a cruiser fleet is set on the Mediterranean Fleet; on, none is', () => {
    for (const on of [false, true]) {
      const g = italyFallen(on);
      setShadow(g, true);
      const med = named(g, 'Mediterranean Fleet');
      expect(sail(g, med, sea(g, 'Ionian Sea'), 'patrol')).toBe(true);
      navalAI(g, 'ITA');
      const second = named(g, '2nd Fleet');
      expect(atSea(second)).toBe(false);
      aiShadows(g, 'ITA');
      expect(second.shadow).toBe(on ? undefined : med.id);
      expect(atSea(second)).toBe(!on);
    }
  });

  it('and a shadow it set before Mussolini fell comes in; off, it keeps the sea', () => {
    for (const on of [false, true]) {
      const g = italyFallen(on);
      delete g.flags['event:mussolini-falls'];
      setShadow(g, true);
      const med = named(g, 'Mediterranean Fleet');
      expect(sail(g, med, sea(g, 'Ionian Sea'), 'patrol')).toBe(true);
      aiShadows(g, 'ITA');
      const second = named(g, '2nd Fleet');
      expect(second.shadow).toBe(med.id);
      g.flags['event:mussolini-falls'] = 48;
      g.turn++;
      shadowsFollow(g, 'ITA');
      navalAI(g, 'ITA');
      shoreAI(g, 'ITA');
      aiShadows(g, 'ITA');
      expect(second.shadow).toBe(on ? undefined : med.id);
      expect(atSea(second)).toBe(!on);
    }
  });
});

describe('(b) where his admirals run the navy, a fleet he ordered himself is his at sea too', () => {
  it('off, they shell with the Home Fleet he sent to the North Sea; on, they leave it', () => {
    for (const on of [false, true]) {
      const { g, home } = handed(on, 'hand');
      const ready = home.ready;
      staffMonth(g);
      expect(shelledBy(g, 'UK')).toEqual(on ? [] : ['Home Fleet']);
      expect(home.shelled).toBe(on ? undefined : g.turn);
      expect(home.ready === ready).toBe(on);
      expect(home.zone).toBe(sea(g, 'North Sea'));
    }
  });

  it('on, a fleet he has not ordered is theirs as before: they shell with it', () => {
    const { g, home } = handed(true, 'none');
    staffMonth(g);
    expect(shelledBy(g, 'UK')).toEqual(['Home Fleet']);
    expect(home.shelled).toBe(g.turn);
  });
});

describe('a task force is his order (ruling 8)', () => {
  it('at sea: off, his admirals shell with it; on, they leave it', () => {
    for (const on of [false, true]) {
      const { g, home } = handed(on, 'task');
      expect(home.task).toEqual({ zone: sea(g, 'North Sea'), stance: 'patrol' });
      staffMonth(g);
      expect(shelledBy(g, 'UK')).toEqual(on ? [] : ['Home Fleet']);
    }
  });

  it('handed the navy afresh: off, the admirals take it off its job; on, it keeps to its job and they give it no reason', () => {
    for (const on of [false, true]) {
      const g = britain();
      setStaffKeepsOrders(g, on);
      setTaskForce(g, true);
      setFleetWhy(g, true);
      const home = named(g, 'Home Fleet');
      const gap = sea(g, 'Iceland Gap');
      expect(orderFleet(g, home.id, gap, 'patrol')).toBe(true);
      expect(makeTask(g, home)).toBe(true);
      // He hands the navy to his admirals in his own month: every fleet's own order is cleared (1.5.1), and they go to work at once.
      expect(handOver(g, 'navy', true, true)).toBe(true);
      expect(home.ordered).toBeUndefined();
      expect(home.task).toEqual({ zone: gap, stance: 'patrol' });
      if (!on) {
        expect(onJob(home)).toBe(false);
        expect(fleetWhy(g, home)).toMatch(/^Your admirals: it patrols the North Sea/);
        continue;
      }
      expect(onJob(home)).toBe(true);
      expect(home.zone).toBe(gap);
      expect(fleetWhy(g, home)).toBe('');
    }
  });

  it('stays his after the navy is handed over, month after month (item 5, design director 26 Nov 17:57Z): his other fleets\' orders are cleared, the task force is not the admirals\'', () => {
    for (const on of [false, true]) {
      const g = britain();
      setStaffKeepsOrders(g, on);
      setTaskForce(g, true);
      setFleetWhy(g, true);
      const home = named(g, 'Home Fleet');
      const gap = sea(g, 'Iceland Gap');
      expect(orderFleet(g, home.id, gap, 'patrol')).toBe(true);
      expect(makeTask(g, home)).toBe(true);
      // Another fleet he ordered himself, and no task force.
      const other = fleetsOf(g, 'UK').find((f) => f.id !== home.id && f.duty !== 'raid')!;
      expect(orderFleet(g, other.id, atSea(other) ? other.zone : sea(g, 'North Sea'), 'patrol')).toBe(true);
      expect(keptByHand(g, other)).toBe(true);
      expect(handOver(g, 'navy', true, true)).toBe(true);
      // Handing the navy over clears every fleet's own order (1.5.1), on and off alike.
      expect(home.ordered).toBeUndefined();
      expect(other.ordered).toBeUndefined();
      expect(keptByHand(g, other)).toBe(false);
      expect(keptByOrder(g, other)).toBe(false);
      for (let m = 0; m < 3; m++) {
        endHuman(g);
        let guard = 0;
        while (!humanUp(g) && guard++ < 200) stepAI(g);
        beginHuman(g);
        expect(g.fleets.includes(home), `month ${m}`).toBe(true);
        expect(home.task, `month ${m}`).toEqual({ zone: gap, stance: 'patrol' });
        expect(keptByOrder(g, home), `month ${m}`).toBe(on);
        expect(staffLeaves(g, home), `month ${m}`).toBe(on);
        if (!on) continue;
        // His: on its job, or in harbour to refit as a task force does; the admirals give it no reason of theirs.
        expect(home.zone === gap || !atSea(home), `month ${m}: ${home.zone}`).toBe(true);
        expect(fleetWhy(g, home), `month ${m}`).toBe('');
        expect(shelledBy(g, 'UK'), `month ${m}`).not.toContain('Home Fleet');
      }
    }
  });

  it('in harbour after the navy is handed afresh: off, shoreAI sorties it; on, it stays', () => {
    for (const on of [false, true]) {
      const { g, home } = handed(on, 'task');
      // (in harbour, fit, its job out of the way: as a task force waits when it cannot go back to its job)
      expect(sail(g, home, home.home, 'port')).toBe(true);
      delete home.ordered;
      shoreAI(g, 'UK');
      expect(shelledBy(g, 'UK')).toEqual(on ? [] : ['Home Fleet']);
      expect(atSea(home)).toBe(!on);
    }
  });
});

describe('a fleet his admirals send out says why (fleetwhy.ts, ruling 8)', () => {
  /** A German battle fleet far too strong for the Home Fleet on its beat keeps it in; German troops on the Baltic coast, a British corps beside them. */
  function keptIn(on: boolean): { g: Game; home: Fleet } {
    const g = britain();
    setStaffKeepsOrders(g, on);
    setFleetWhy(g, true);
    expect(setDesk(g, 'navy', true)).toBe(true);
    const home = named(g, 'Home Fleet');
    const ger = named(g, 'Battle Fleet');
    expect(sail(g, ger, home.station, 'patrol')).toBe(true);
    ger.ships.bb += 30;
    return { g, home };
  }

  it('sent out to shell: off, its page still says it waits in harbour; on, it says it puts out to shell', () => {
    for (const on of [false, true]) {
      const { g, home } = keptIn(on);
      const coast = g.seas[sea(g, 'Baltic Sea')].coast.map((id) => g.regions[id]).find((r) => r.ctrl === 'GER' && r.nb.length > 0)!;
      put(g, 'GER', coast);
      beside(g, 'UK', coast);
      navalAI(g, 'UK');
      expect(atSea(home)).toBe(false);
      const said = fleetWhy(g, home);
      expect(said).toMatch(/so it waits in harbour\.$/);
      shoreAI(g, 'UK');
      expect(atSea(home)).toBe(true);
      expect(shelledBy(g, 'UK')).toEqual(['Home Fleet']);
      expect(fleetWhy(g, home)).toBe(on ? `Your admirals: it puts out into the Baltic Sea to shell the enemy troops in ${placeName(coast.name)}.` : said);
    }
  });

  it('sent out to fly its carriers\' strikes: off, the same stale reason; on, it says why', () => {
    for (const on of [false, true]) {
      const { g, home } = keptIn(on);
      // (A German squadron identified in the Iceland Gap, off the Home Fleet's beat: its admirals weigh no reason to go
      // there, and the carriers' desk sends it out to strike from the North Atlantic, a sea no enemy bomber commands.
      // The Skagerrak, which German bombers command, is a sea it is no longer sent into with the switch on: item 7, below.)
      const prey = g.fleets.find((f) => f.nat === 'GER' && f.name !== 'Battle Fleet' && f.ships.ca + f.ships.dd > 0)!;
      prey.zone = sea(g, 'Iceland Gap'); prey.stance = 'patrol'; (prey.seen ??= {}).UK = g.turn;
      navalAI(g, 'UK');
      expect(atSea(home)).toBe(false);
      const said = fleetWhy(g, home);
      seaStaff(g, 'UK', 'decks');
      expect(atSea(home)).toBe(true);
      expect(home.zone).toBe(sea(g, 'North Atlantic'));
      expect(keptOut(g, home, home.zone, false)).toBeNull();
      if (on) expect(fleetWhy(g, home)).toMatch(/^Your admirals: it puts out into the North Atlantic so that its carriers' aircraft can strike /);
      else expect(fleetWhy(g, home)).toBe(said);
    }
  });

  it('only with the admirals\' reasons on: with them off nothing is written', () => {
    const { g, home } = keptIn(true);
    setFleetWhy(g, false);
    const coast = g.seas[sea(g, 'Baltic Sea')].coast.map((id) => g.regions[id]).find((r) => r.ctrl === 'GER' && r.nb.length > 0)!;
    put(g, 'GER', coast);
    beside(g, 'UK', coast);
    navalAI(g, 'UK');
    shoreAI(g, 'UK');
    expect(atSea(home)).toBe(true);
    expect(home.why).toBeUndefined();
  });
});

describe('the carriers\' staff flies no strike wing of a fleet with his order (ruling B, design director 26 Nov 17:19Z)', () => {
  it('his hand-ordered carrier fleet at sea, an enemy fleet in reach, the navy with his staff: off, they fly its strike wing; on, nothing flies from it and its wings are untouched', () => {
    for (const kept of ['hand', 'task'] as const) {
      for (const on of [false, true]) {
        const g = britain();
        setStaffKeepsOrders(g, on);
        setTaskForce(g, true);
        expect(setDesk(g, 'navy', true)).toBe(true);
        const home = named(g, 'Home Fleet');
        expect(home.ships.cv).toBeGreaterThan(0);
        expect(orderFleet(g, home.id, sea(g, 'North Sea'), 'patrol')).toBe(true);
        // A task force after he hands the navy afresh: its own order cleared (1.5.1), its job still his order.
        if (kept === 'task') { expect(makeTask(g, home)).toBe(true); delete home.ordered; }
        expect(keptByOrder(g, home)).toBe(on || kept === 'hand');
        const prey = g.fleets.find((f) => f.nat === 'GER' && f.name !== 'Battle Fleet' && f.ships.ca + f.ships.dd > 0)!;
        expect(sail(g, prey, sea(g, 'North Sea'), 'patrol')).toBe(true);
        const wings = g.airFleets.filter((w) => w.ship === home.id);
        expect(wings.some((w) => w.kind === 'bmr')).toBe(true);
        const before = JSON.stringify(wings);
        const reports = g.airReports.length;
        seaStaff(g, 'UK', 'decks');
        const flown = g.airReports.slice(reports).filter((r) => r.attNat === 'UK' && r.att.some((s) => wings.some((w) => w.id === s.id)));
        expect(home.zone).toBe(sea(g, 'North Sea'));
        if (!on) {
          expect(flown.length, kept).toBeGreaterThan(0);
          expect(wings.find((w) => w.kind === 'bmr')!.flew).toBe(g.turn);
          continue;
        }
        expect(flown, kept).toEqual([]);
        expect(JSON.stringify(g.airFleets.filter((w) => w.ship === home.id)), kept).toBe(before);
      }
    }
  });
});

describe('nor does the air staff (ruling B: whichever desk flies it)', () => {
  it('his hand-ordered carrier fleet, a task force the same, the navy and the air war with his staff: off, the air staff flies its wing on a raid; on, nothing flies from it and its wings are untouched', () => {
    for (const kept of ['hand', 'task'] as const) {
      for (const on of [false, true]) {
        const g = britain();
        setStaffKeepsOrders(g, on);
        setTaskForce(g, true);
        expect(setDesk(g, 'navy', true)).toBe(true);
        expect(setDesk(g, 'air', true)).toBe(true);
        const home = named(g, 'Home Fleet');
        expect(home.ships.cv).toBeGreaterThan(0);
        expect(orderFleet(g, home.id, sea(g, 'North Sea'), 'patrol')).toBe(true);
        if (kept === 'task') { expect(makeTask(g, home)).toBe(true); delete home.ordered; }
        expect(staffLeaves(g, home)).toBe(on);
        const wings = g.airFleets.filter((w) => w.ship === home.id);
        expect(wings.some((w) => w.kind === 'bmr')).toBe(true);
        // His land bombers have flown this month: only the carriers' wings are left to lead a raid.
        for (const w of g.airFleets) if (w.nat === 'UK' && w.ship === undefined && w.kind !== 'ftr') w.flew = g.turn;
        const before = JSON.stringify(wings);
        const reports = g.airReports.length;
        airAI(g, 'UK');
        const flown = g.airReports.slice(reports).filter((r) => r.attNat === 'UK' && r.att.some((s) => wings.some((w) => w.id === s.id)));
        if (!on) {
          expect(flown.length, kept).toBeGreaterThan(0);
          continue;
        }
        expect(flown, kept).toEqual([]);
        expect(JSON.stringify(g.airFleets.filter((w) => w.ship === home.id)), kept).toBe(before);
      }
    }
  });
  it('a carrier fleet he has not ordered is the staff\'s as before, on and off: its wing is reset and may fly', () => {
    for (const on of [false, true]) {
      const g = britain();
      setStaffKeepsOrders(g, on);
      expect(setDesk(g, 'navy', true)).toBe(true);
      expect(setDesk(g, 'air', true)).toBe(true);
      const home = named(g, 'Home Fleet');
      expect(sail(g, home, sea(g, 'North Sea'), 'patrol')).toBe(true);
      expect(staffLeaves(g, home)).toBe(false);
      const wing = g.airFleets.find((w) => w.ship === home.id && w.kind === 'bmr')!;
      wing.mission = 'rest';
      airAI(g, 'UK');
      expect(wing.mission, String(on)).not.toBe('rest');
    }
  });
});

describe('the shadow relay takes no relief the staff must leave (item 6, design director 26 Nov 17:57Z)', () => {
  it('a squadron he keeps in harbour by his own order, a task force of his, the cruisers of a navy that keeps its harbours: off, each takes over the shadow; on, none does', () => {
    const took = (on: boolean, kept: 'hand' | 'task' | 'harbour'): boolean => {
      if (kept === 'harbour') {
        // Italy's 2nd Fleet set on the Mediterranean Fleet before Mussolini fell, a fresh Italian cruiser squadron in harbour.
        const g = italyFallen(on);
        delete g.flags['event:mussolini-falls'];
        setShadow(g, true);
        setShadowRelay(g, true);
        const med = named(g, 'Mediterranean Fleet');
        expect(sail(g, med, sea(g, 'Ionian Sea'), 'patrol')).toBe(true);
        aiShadows(g, 'ITA');
        const second = named(g, '2nd Fleet');
        expect(second.shadow).toBe(med.id);
        const spare = detach(g, named(g, '1st Fleet'), { ca: 2 }, '7th Cruiser Division')!;
        expect(atSea(spare)).toBe(false);
        spare.ready = 1;
        const h = loadGame(saveGame(g))!;
        h.turn += SHADOW.relay.months;
        h.flags['event:mussolini-falls'] = 48;
        expect(staffLeaves(h, h.fleets.find((f) => f.id === spare.id)!)).toBe(on);
        shadowsFollow(h, 'ITA');
        expect(h.fleets.find((f) => f.id === second.id)!.shadow).toBeUndefined();
        return h.fleets.some((f) => f.nat === 'ITA' && f.shadow === med.id);
      }
      // His 1st Cruiser Squadron shadows the German Battle Fleet by his order; his 2nd lies fit in harbour.
      const g = britain();
      setStaffKeepsOrders(g, on);
      setTaskForce(g, true);
      setShadow(g, true);
      setShadowRelay(g, true);
      setFog(g, false);
      const home = named(g, 'Home Fleet');
      const sq = detach(g, home, { ca: 2 }, '1st Cruiser Squadron')!;
      const rest = detach(g, home, { ca: 2 }, '2nd Cruiser Squadron')!;
      const battle = named(g, 'Battle Fleet');
      expect(orderShadowFleet(g, sq.id, battle.id)).toBe(true);
      if (kept === 'hand') expect(orderFleet(g, rest.id, rest.home, 'port')).toBe(true);
      else {
        // A task force waiting in harbour, its own order cleared as the navy is handed afresh (1.5.1).
        expect(orderFleet(g, rest.id, sea(g, 'North Sea'), 'patrol')).toBe(true);
        expect(makeTask(g, rest)).toBe(true);
        expect(sail(g, rest, rest.home, 'port')).toBe(true);
        delete rest.ordered;
      }
      expect(atSea(rest)).toBe(false);
      rest.ready = 1;
      expect(staffLeaves(g, rest)).toBe(on);
      const h = loadGame(saveGame(g))!;
      h.turn += SHADOW.relay.months;
      shadowsFollow(h, 'UK');
      expect(h.fleets.find((f) => f.id === sq.id)!.shadow).toBeUndefined();
      return h.fleets.find((f) => f.id === rest.id)!.shadow === battle.id;
    };
    for (const kept of ['hand', 'task', 'harbour'] as const) {
      expect(took(false, kept), `${kept}, off`).toBe(true);
      expect(took(true, kept), `${kept}, on`).toBe(false);
    }
  });
});

describe('the carriers\' sortie reads navalAI\'s keep-out (item 7, design director 26 Nov 17:57Z)', () => {
  // (The carriers' sortie, seaStaff, is the base game's: it runs with the shore guns off. So its mend takes this switch's
  // row: one desk does not override another's hold on a fleet. It reads navalAI's own test, navy.ts keptOut.)
  it('his admirals keep the Home Fleet in; German bombers command the Skagerrak, where German ships lie in reach: off, the carriers\' desk sends it out there to strike; on, it does not', () => {
    for (const on of [false, true]) {
      const g = britain();
      setStaffKeepsOrders(g, on);
      expect(setDesk(g, 'navy', true)).toBe(true);
      const home = named(g, 'Home Fleet');
      const ger = named(g, 'Battle Fleet');
      expect(sail(g, ger, home.station, 'patrol')).toBe(true);
      ger.ships.bb += 30;
      const prey = g.fleets.find((f) => f.nat === 'GER' && f.name !== 'Battle Fleet' && f.ships.ca + f.ships.dd > 0)!;
      const skag = sea(g, 'Skagerrak');
      expect(sail(g, prey, skag, 'patrol')).toBe(true);
      // Germany's bombers over the Skagerrak, by more than the admirals' margin (navy.json air.avoid).
      for (let k = 0; k < 40 && airOver(g, skag, 'UK', true) - airOver(g, skag, 'UK', false) <= NAVY.air.avoid + 5; k++) g.nations.GER.air *= 1.5;
      expect(keptOut(g, home, skag, false)).toBe('air');
      navalAI(g, 'UK');
      expect(atSea(home)).toBe(false);
      // The carriers' own sortie test still lets it out there: its side would be much the stronger with it.
      expect(seaSide(g, skag, 'UK', false).total + fleetPower(g, home)).toBeGreaterThanOrEqual(CARRIERS.ai.sortie * seaSide(g, skag, 'UK', true).total);
      seaStaff(g, 'UK', 'decks');
      if (!on) {
        expect(atSea(home)).toBe(true);
        expect(home.zone).toBe(skag);
        continue;
      }
      expect(home.zone === skag && atSea(home)).toBe(false);
      // Wherever else it may go, it goes only where navalAI's own test lets a fleet go.
      if (atSea(home)) expect(keptOut(g, home, home.zone, false)).toBeNull();
    }
  });
});

describe('the staff\'s other sorties read navalAI\'s keep-out too (item 7, design director 26 Nov 17:57Z: every sortie)', () => {
  // (The minelayer, the shadow and the relay's relief are the base game's sorties, run with the shore guns off: their mend
  // takes this switch's row, as the carriers' does. Each reads navalAI's own test, navy.ts keptOut, for every nation.)
  /** A grand war nobody plays, 1942 by the clock: Britain at war with Germany and Italy, Mussolini still in power. */
  function med(on: boolean, turn = 41): Game {
    const g = startOpen(createGame(3, null));
    setWar(g, 'GER', 'UK');
    setWar(g, 'ITA', 'UK');
    g.turn = turn;
    setStaffKeepsOrders(g, on);
    expect(keepsHarbour(g, 'ITA')).toBe(false);
    return g;
  }
  /** Britain's bombers made to command sea `z` against Italy's fleets, by more than the admirals' margin (navy.json air.avoid). */
  function command(g: Game, z: number): void {
    for (let k = 0; k < 40 && airOver(g, z, 'ITA', true) - airOver(g, z, 'ITA', false) <= NAVY.air.avoid + 5; k++) g.nations.UK.air *= 1.5;
  }

  it('the minelayer: off, Italy\'s admirals send the 1st Fleet to lay off the Mediterranean Fleet\'s harbour though British bombers command that sea; on, no fleet lays there; with no bombers there, it lays there on and off', () => {
    const east = (g: Game): number => sea(g, 'Eastern Mediterranean');
    // The month the admirals lay a field (their own draw, mines.json ai.chance), as the base plays it.
    const laidIn = (g: Game): Fleet[] => fleetsOf(g, 'ITA').filter((f) => f.mined === g.turn);
    let month = -1;
    for (let t = 40; t < 60 && month < 0; t++) {
      const g = med(false, t);
      setSeaMines(g, true);
      aiMines(g, 'ITA');
      if (laidIn(g).some((f) => f.zone === east(g))) month = t;
    }
    expect(month).toBeGreaterThanOrEqual(0);
    for (const bombers of [false, true]) {
      for (const on of [false, true]) {
        const g = med(on, month);
        setSeaMines(g, true);
        const first = named(g, '1st Fleet');
        expect(atSea(first)).toBe(false);
        if (bombers) command(g, east(g));
        expect(keptOut(g, first, east(g), false)).toBe(bombers ? 'air' : null);
        aiMines(g, 'ITA');
        const laid = laidIn(g);
        if (!bombers || !on) {
          expect(laid.map((f) => f.name), `bombers ${bombers}, on ${on}`).toEqual(['1st Fleet']);
          expect(first.zone).toBe(east(g));
          expect(atSea(first)).toBe(true);
          continue;
        }
        expect(laid.some((f) => f.zone === east(g))).toBe(false);
        expect((g.mines ?? []).some((m) => m.nat === 'ITA' && m.z === east(g))).toBe(false);
        // Wherever else a field is laid, it is laid only where navalAI's own test lets a fleet go (a raider's boats it
        // never keeps out: the mend review, 27 Nov).
        for (const f of laid) if (f.duty !== 'raid') expect(keptOut(g, f, f.zone, false)).toBeNull();
      }
    }
  });

  it('the minelayer\'s keep-out is navalAI\'s, so it is a surface fleet\'s: a raider\'s submarines lay where they did, on and off, as navalAI sends that raider into the same sea under the same bombers (the mend review, 27 Nov)', () => {
    // (Italy's Submarine Fleet is given the 1st Fleet's port, so that it reaches the Eastern Mediterranean, and every
    // surface fleet is worn below the admirals' bar to lay (mines.json ai.ready), so that the boats are the layer.)
    const subs = (g: Game): Fleet => fleetsOf(g, 'ITA').find((f) => f.name === 'Submarine Fleet')!;
    const boats = (on: boolean, t: number): Game => {
      const g = med(on, t);
      setSeaMines(g, true);
      const first = named(g, '1st Fleet'), s = subs(g);
      expect(s.duty).toBe('raid');
      s.base = first.base; s.home = first.home; s.port = first.port; s.zone = first.zone;
      for (const f of fleetsOf(g, 'ITA')) if (f.ships.ss === 0) f.ready = 0.6;
      command(g, sea(g, 'Eastern Mediterranean'));
      return g;
    };
    let month = -1;
    for (let t = 40; t < 70 && month < 0; t++) {
      const g = boats(false, t);
      aiMines(g, 'ITA');
      if (subs(g).mined === t) month = t;
    }
    expect(month).toBeGreaterThanOrEqual(0);
    const east = (g: Game): number => sea(g, 'Eastern Mediterranean');
    const fields: string[][] = [];
    for (const on of [false, true]) {
      const g = boats(on, month);
      const s = subs(g);
      expect(keptOut(g, s, east(g), false)).toBe('air');
      aiMines(g, 'ITA');
      expect(s.mined, `on ${on}`).toBe(month);
      expect(s.zone).toBe(east(g));
      expect(atSea(s)).toBe(true);
      fields.push((g.mines ?? []).filter((m) => m.nat === 'ITA').map((m) => g.seas[m.z].name));
    }
    expect(fields[1]).toEqual(fields[0]);
    expect(fields[0]).toContain('Eastern Mediterranean');
    // navalAI, the switch on, sends that same raider (its station there) to raid in that sea under those bombers.
    const g = boats(true, month);
    const s = subs(g);
    s.station = east(g);
    s.ready = 1;
    navalAI(g, 'ITA');
    expect(keptOut(g, s, east(g), false)).toBe('air');
    expect([s.zone, s.stance]).toEqual([east(g), 'raid']);
    // The same for Germany's U-boat Fleet, raiding where it lies under British bombers: it lays where it did, on and off.
    const uboats = (on: boolean, t: number): { g: Game; ub: Fleet } => {
      const h = startOpen(createGame(3, null));
      setWar(h, 'GER', 'UK');
      h.turn = t;
      setStaffKeepsOrders(h, on);
      setSeaMines(h, true);
      for (const f of fleetsOf(h, 'GER')) if (f.duty !== 'raid') f.ready = 0.6;
      const ub = named(h, 'U-boat Fleet');
      expect(ub.duty).toBe('raid');
      const wa = sea(h, 'Western Approaches');
      for (let k = 0; k < 40 && airOver(h, wa, 'GER', true) - airOver(h, wa, 'GER', false) <= NAVY.air.avoid + 5; k++) h.nations.UK.air *= 1.5;
      return { g: h, ub };
    };
    let laidAt = -1;
    for (let t = 40; t < 70 && laidAt < 0; t++) {
      const { g: h, ub } = uboats(false, t);
      aiMines(h, 'GER');
      if (ub.mined === t) laidAt = t;
    }
    expect(laidAt).toBeGreaterThanOrEqual(0);
    const where: string[] = [];
    for (const on of [false, true]) {
      const { g: h, ub } = uboats(on, laidAt);
      expect(atSea(ub)).toBe(true);
      aiMines(h, 'GER');
      expect(ub.mined, `on ${on}`).toBe(laidAt);
      expect(keptOut(h, ub, ub.zone, false)).toBe('air');
      where.push(h.seas[ub.zone].name);
    }
    expect(where[1]).toBe(where[0]);
  });

  it('the shadow: off, Italy\'s 2nd Fleet is set on the Mediterranean Fleet in the Libyan Sea though British bombers command it; on, it is not; with no bombers there, it is on and off', () => {
    for (const bombers of [false, true]) {
      for (const on of [false, true]) {
        const g = med(on);
        setShadow(g, true);
        const fleet = named(g, 'Mediterranean Fleet'), libyan = sea(g, 'Libyan Sea');
        expect(sail(g, fleet, libyan, 'patrol')).toBe(true);
        const second = named(g, '2nd Fleet');
        expect(atSea(second)).toBe(false);
        if (bombers) command(g, libyan);
        expect(keptOut(g, second, libyan, false)).toBe(bombers ? 'air' : null);
        aiShadows(g, 'ITA');
        const set = !bombers || !on;
        expect(second.shadow, `bombers ${bombers}, on ${on}`).toBe(set ? fleet.id : undefined);
        expect(atSea(second) && second.zone === libyan).toBe(set);
        expect(fleetsOf(g, 'ITA').some((f) => f.shadow !== undefined && atSea(f) && f.zone === libyan)).toBe(set);
      }
    }
  });

  it('the relay\'s relief: off, a fresh Italian cruiser squadron takes over the shadow in the Libyan Sea though British bombers now command it; on, none is sent and contact is lost; with no bombers there, it takes over on and off', () => {
    for (const bombers of [false, true]) {
      for (const on of [false, true]) {
        const g = med(on);
        setShadow(g, true);
        setShadowRelay(g, true);
        const fleet = named(g, 'Mediterranean Fleet'), libyan = sea(g, 'Libyan Sea');
        expect(sail(g, fleet, libyan, 'patrol')).toBe(true);
        aiShadows(g, 'ITA');
        const second = named(g, '2nd Fleet');
        expect(second.shadow).toBe(fleet.id);
        const spare = detach(g, named(g, '1st Fleet'), { ca: 2 }, '7th Cruiser Division')!;
        expect(atSea(spare)).toBe(false);
        spare.ready = 1;
        const h = loadGame(saveGame(g))!;
        h.turn += SHADOW.relay.months;
        const relief = h.fleets.find((f) => f.id === spare.id)!;
        if (bombers) command(h, libyan);
        expect(keptOut(h, relief, libyan, false)).toBe(bombers ? 'air' : null);
        expect(staffLeaves(h, relief)).toBe(false);
        shadowsFollow(h, 'ITA');
        expect(h.fleets.find((f) => f.id === second.id)!.shadow).toBeUndefined();
        const took = !bombers || !on;
        expect(relief.shadow, `bombers ${bombers}, on ${on}`).toBe(took ? fleet.id : undefined);
        expect(atSea(relief) && relief.zone === libyan).toBe(took);
        expect(h.fleets.some((f) => f.nat === 'ITA' && f.shadow === fleet.id)).toBe(took);
      }
    }
  });

  it('the relay\'s relief for a shadow he ordered, his navy in his own hand: no admirals\' keep-out is read, so a fresh squadron takes over on and off; with the navy handed to his admirals it is read (the mend review, 27 Nov)', () => {
    // (While he keeps the navy no admirals of his are at work: navalAI returns at its first line, and no keep-out holds
    // any fleet of his. The relay carrying his own order on is his, ruling 8: "a player's order is his".)
    const relay = (on: boolean, desk: boolean): { took: boolean; line: string; news: string[] } => {
      const g = britain();
      setWar(g, 'ITA', 'UK');
      setStaffKeepsOrders(g, on);
      setShadow(g, true);
      setShadowRelay(g, true);
      const mf = named(g, 'Mediterranean Fleet'), libyan = sea(g, 'Libyan Sea');
      expect(sail(g, mf, mf.home, 'port')).toBe(true);
      const seventh = detach(g, mf, { ca: 2 }, '7th Cruiser Squadron')!;
      const fifteenth = detach(g, mf, { ca: 2 }, '15th Cruiser Squadron')!;
      const quarry = named(g, '1st Fleet');
      expect(sail(g, quarry, libyan, 'patrol')).toBe(true);
      expect(orderShadowFleet(g, seventh.id, quarry.id)).toBe(true);
      expect(seventh.zone).toBe(libyan);
      fifteenth.ready = 1;
      const h = loadGame(saveGame(g))!;
      h.turn += SHADOW.relay.months;
      if (desk) expect(setDesk(h, 'navy', true)).toBe(true);
      expect(byHand(h, 'UK', 'navy')).toBe(!desk);
      // Italy's bombers over the Libyan Sea, by more than the admirals' margin (navy.json air.avoid).
      for (let k = 0; k < 40 && airOver(h, libyan, 'UK', true) - airOver(h, libyan, 'UK', false) <= NAVY.air.avoid + 5; k++) h.nations.ITA.air *= 1.5;
      const relief = h.fleets.find((f) => f.id === fifteenth.id)!;
      expect(atSea(relief)).toBe(false);
      expect(keptOut(h, relief, libyan, false)).toBe('air');
      expect(staffLeaves(h, relief)).toBe(false);
      const line = shadowLine(h, h.fleets.find((f) => f.id === seventh.id)!);
      const n = h.headlines.length;
      shadowsFollow(h, 'UK');
      expect(h.fleets.find((f) => f.id === seventh.id)!.shadow).toBeUndefined();
      const took = relief.shadow === quarry.id;
      if (took) {
        expect(relief.zone).toBe(libyan);
        expect(relief.ordered).toBe(true);
      }
      return { took, line, news: h.headlines.slice(n).map((x) => x.text) };
    };
    for (const on of [false, true]) {
      const r = relay(on, false);
      expect(r.took, `his own hand, on ${on}`).toBe(true);
      expect(r.line).toContain('15th Cruiser Squadron, in harbour at');
      expect(r.news.some((x) => x.includes('takes over shadowing') && x.includes('Contact is kept'))).toBe(true);
    }
    // (Handed to his admirals, the relief is theirs to send, and their keep-out holds, as for any staff sortie; whether
    // a relief carrying his order on is his there too is the design director's to say.)
    expect(relay(false, true).took).toBe(true);
    const handed = relay(true, true);
    expect(handed.took).toBe(false);
    expect(handed.line).toContain('no fresh cruiser fleet lies in harbour to take over');
  });
});

describe('it changes nothing else', () => {
  it('a war he plays with the navy handed and no fleet of his own ordering plays the same with it on or off', () => {
    const play = (on: boolean): Game => {
      const g = britain();
      setStaffKeepsOrders(g, on);
      expect(handOver(g, 'navy', true, true)).toBe(true);
      for (let m = 0; m < 3; m++) {
        endHuman(g);
        for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
        beginHuman(g);
      }
      setStaffKeepsOrders(g, false);
      return g;
    };
    expect(saveGame(play(true))).toBe(saveGame(play(false)));
  }, 120_000);
});
