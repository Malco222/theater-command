// His own staff's gunline (release 2, the shore guns; the design director's ruling 8(f) for his staff, 27 November 2026
// 04:24Z, the second option): "His staff's gunline is the battles his corps are fighting this month on that coast, read
// at his own sight. There is no new plan (he makes none, 22 Nov) and no forecast." The admirals' reason "It stays on
// patrol ... to give your army's battles on that coast gunfire from the sea." could never show: navalAI writes reasons
// only for his fleets, and his staff's navy desk passed no gunline (desks.ts navy). One rule: turning a set of coastal
// battles into a gunline is gunlineOf's own step (gunfire.ts gunlineFrom), called for the computer's plan's main effort
// and for his battles alike; only the source differs. His source is the battles fought by his corps this month or the
// last, kept while a corps of his still stands there to fight it, as the air staff reads a live front (air.ts raidStaff's
// `fought` read against its `front`); never a battle he has not yet ordered. It rides in the shore guns (an unshipped
// row); off, there is no gunline and no reason. (The whole save with the switch off: the identity kit.)
import { describe, expect, it } from 'vitest';
import { setDesk } from '../src/campaign/depth';
import { staffMonth } from '../src/campaign/desks';
import { setShoreGuns } from '../src/campaign/fleets';
import { fleetWhy, setFleetWhy } from '../src/campaign/fleetwhy';
import { createGame, relocate, resolveBattle } from '../src/campaign/game';
import { foughtBattles, hisGunline } from '../src/campaign/gunfire';
import { atSea, keptOut, sail } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';

let save = '';
/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month (seed 3). */
function britain(): Game {
  if (!save) {
    const g = startOpen(createGame(3, 'UK'));
    for (let m = 0; m < 12 && !save; m++) {
      let guard = 0;
      while (!humanUp(g) && guard++ < 200) stepAI(g);
      beginHuman(g);
      if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) save = saveGame(g);
      else endHuman(g);
    }
    if (!save) throw new Error('Britain never went to war');
  }
  return loadGame(save)!;
}
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
const sea = (g: Game, name: string): number => g.seas.findIndex((z) => z.name === name);
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id && !r.nb.includes(x.reg))!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  expect(c.reg).toBe(r.id);
  return c;
}
/**
 * A German coast with German troops on it and a British corps on an inland German neighbour: on the Home Fleet's own
 * beat ('beat'), or on a sea in its reach that is not its beat ('away': the Skagerrak, where it does not go of itself).
 */
function coastOf(g: Game, home: Fleet, at: 'beat' | 'away'): { coast: Region; uk: Corps } {
  const z = at === 'beat' ? home.station : sea(g, 'Skagerrak');
  const coast = g.seas[z].coast.map((id) => g.regions[id])
    .find((r) => r.ctrl === 'GER' && (at === 'beat' || !r.seas.includes(home.station)) && r.nb.some((j) => g.regions[j].ctrl === 'GER' && !g.regions[j].seas.length))!;
  expect(coast).toBeTruthy();
  put(g, 'GER', coast);
  const n = g.regions[coast.nb.find((j) => g.regions[j].ctrl === 'GER' && !g.regions[j].seas.length)!];
  for (const u of [...n.units]) if (!u.dead && u.nat !== 'UK') relocate(g, u, g.regions.find((r) => r.ctrl === 'GER' && !r.seas.length && r.id !== n.id && !coast.nb.includes(r.id) && !n.nb.includes(r.id))!);
  const uk = put(g, 'UK', n);
  return { coast, uk };
}
/** Britain's navy handed to her admirals in her own month, the Home Fleet in harbour, her corps having fought on that coast. */
function fought(on: boolean, at: 'beat' | 'away' = 'beat'): { g: Game; home: Fleet; coast: Region; uk: Corps } {
  const g = britain();
  setShoreGuns(g, on);
  setFleetWhy(g, true);
  expect(setDesk(g, 'navy', true)).toBe(true);
  const home = named(g, 'Home Fleet');
  if (atSea(home)) expect(sail(g, home, home.home, 'port')).toBe(true);
  expect(atSea(home)).toBe(false);
  const { coast, uk } = coastOf(g, home, at);
  const rep = resolveBattle(g, [uk], coast);
  expect(rep.region).toBe(coast.id);
  return { g, home, coast, uk };
}
const GUNLINE = /to give your army's battles on that coast gunfire from the sea\.$/;

describe("his staff's gunline: the battles his corps are fighting on a coast (ruling 8(f))", () => {
  it('his source: his battles of this month or the last, never another nation\'s, never an older month\'s', () => {
    const { g, coast } = fought(true);
    expect(foughtBattles(g, 'UK')).toContain(coast.id);
    // (The same battle, booked two months back, is no longer his staff's to read.)
    const rep = g.reports[g.reports.length - 1];
    rep.turn = g.turn - 2;
    expect(foughtBattles(g, 'UK')).not.toContain(coast.id);
    rep.turn = g.turn - 1;
    expect(foughtBattles(g, 'UK')).toContain(coast.id);
    rep.turn = g.turn;
    // (Not his: a battle his corps had no part in.)
    expect(foughtBattles(g, 'FRA')).not.toContain(coast.id);
    expect(foughtBattles(g, 'GER')).toContain(coast.id);
  });

  it('the one step: the seas off his coastal battles, at his own sight, with the computer\'s weight and fit', () => {
    for (const on of [false, true]) {
      const { g, home, coast } = fought(on);
      const line = hisGunline(g, 'UK');
      if (!on) { expect(line).toBeNull(); continue; }
      expect(line).not.toBeNull();
      for (const z of coast.seas) expect(line!.seas.has(z)).toBe(true);
      expect(line!.seas.has(home.station)).toBe(true);
      expect(line!.fits(home, home.station)).toBe(true);
    }
  });

  it('with the navy handed to his staff: off, no gunline and no such reason; on, the fleet is weighed for that sea and its page says why', () => {
    for (const on of [false, true]) {
      const { g, home } = fought(on);
      staffMonth(g);
      const said = fleetWhy(g, home);
      if (!on) { expect(said).not.toMatch(GUNLINE); continue; }
      expect(atSea(home)).toBe(true);
      expect(home.zone).toBe(home.station);
      expect(said, said).toMatch(GUNLINE);
    }
  });

  it('behaviour, not words: off his beat, on, the fleet stands off his army\'s coast; off, it keeps its usual beat', () => {
    for (const on of [false, true]) {
      const { g, home, coast } = fought(on, 'away');
      const z = sea(g, 'Skagerrak');
      expect(coast.seas.includes(home.station)).toBe(false);
      // (A sea the enemy's bombers do not command, so the admirals' keep-out lets the fleet in: Germany's air force is
      // taken down after the battle, on and off alike. With it at full strength, keptOut holds every fleet out of it.)
      g.nations.GER.air = 0;
      expect(keptOut(g, home, z, false)).toBeNull();
      staffMonth(g);
      const said = fleetWhy(g, home);
      if (on) { expect(home.zone, said).toBe(z); expect(said).toMatch(GUNLINE); }
      else { expect(home.zone, said).not.toBe(z); expect(said).not.toMatch(GUNLINE); }
    }
  });

  it('a battle his corps have left is no longer theirs: marched away, or dead, no gunline (the review, 27 Nov)', () => {
    for (const how of ['marched', 'dead'] as const) {
      const { g, coast, uk } = fought(true, 'away');
      expect(foughtBattles(g, 'UK')).toContain(coast.id);
      if (how === 'marched') relocate(g, uk, g.regions.find((r) => r.ctrl === 'UK' && !r.seas.length && !coast.nb.includes(r.id))!);
      else uk.dead = true;
      // (No other British corps on that coast or beside it.)
      expect(g.corps.some((c) => c.nat === 'UK' && !c.dead && (c.reg === coast.id || coast.nb.includes(c.reg)))).toBe(false);
      expect(foughtBattles(g, 'UK'), how).not.toContain(coast.id);
      expect(hisGunline(g, 'UK'), how).toBeNull();
    }
  });

  it('the month as played: fought in his month, read as his next month opens (staffMonth at beginHuman)', () => {
    const { g, home, coast, uk } = fought(true, 'beat');
    // (His corps is made strong enough to stand through the German month beside the coast: the window is what is read.)
    uk.divs = 40; uk.str = 1; uk.org = 1;
    const t = g.turn;
    endHuman(g);
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    expect(g.turn).toBe(t + 1);
    expect(uk.dead).toBe(false);
    expect(uk.reg === coast.id || coast.nb.includes(uk.reg)).toBe(true);
    // (The battle of his last month, booked at turn t, is read at turn t + 1.)
    expect(g.reports.some((r) => r.turn === t && r.region === coast.id)).toBe(true);
    expect(foughtBattles(g, 'UK')).toContain(coast.id);
    expect(fleetWhy(g, home), fleetWhy(g, home)).toMatch(GUNLINE);
  });

  it('no battle of his on a coast this month or the last: on, no gunline, so his desk passes none, as before', () => {
    const { g } = fought(true);
    expect(hisGunline(g, 'UK')).not.toBeNull();
    for (const r of g.reports) if (r.turn >= g.turn - 1) r.turn = g.turn - 2;
    expect(foughtBattles(g, 'UK')).toEqual([]);
    expect(hisGunline(g, 'UK')).toBeNull();
  });
});
