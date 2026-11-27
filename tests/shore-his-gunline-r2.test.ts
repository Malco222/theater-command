// His own staff's gunline (release 2, the shore guns; the design director's ruling 8(f) for his staff, 27 November 2026
// 04:24Z, the second option): "His staff's gunline is the battles his corps are fighting this month on that coast, read
// at his own sight. There is no new plan (he makes none, 22 Nov) and no forecast." The admirals' reason "It stays on
// patrol ... to give your army's battles on that coast gunfire from the sea." could never show: navalAI writes reasons
// only for his fleets, and his staff's navy desk passed no gunline (desks.ts navy). One rule: turning a set of coastal
// battles into a gunline is gunlineOf's own step (gunfire.ts gunlineFrom), called for the computer's plan's main effort
// and for his battles alike; only the source differs. His source is the battles fought by his corps since his last month,
// as the air staff reads a live front (air.ts raidStaff's `fought`); never a battle he has not yet ordered. It rides in
// the shore guns (an unshipped row); off, there is no gunline, no reason, and the save is the save as shipped.
import { describe, expect, it } from 'vitest';
import { setDesk } from '../src/campaign/depth';
import { staffMonth } from '../src/campaign/desks';
import { setShoreGuns } from '../src/campaign/fleets';
import { fleetWhy, setFleetWhy } from '../src/campaign/fleetwhy';
import { createGame, relocate, resolveBattle } from '../src/campaign/game';
import { foughtBattles, hisGunline } from '../src/campaign/gunfire';
import { atSea, sail } from '../src/campaign/navy';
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
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id && !r.nb.includes(x.reg))!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  expect(c.reg).toBe(r.id);
  return c;
}
/** A German coast on the Home Fleet's own beat, with German troops on it and a British corps on a neighbour. */
function coastOf(g: Game, home: Fleet): { coast: Region; uk: Corps } {
  const coast = g.seas[home.station].coast.map((id) => g.regions[id])
    .find((r) => r.ctrl === 'GER' && r.nb.some((j) => g.regions[j].ctrl === 'GER' && !g.regions[j].seas.length))!;
  expect(coast).toBeTruthy();
  put(g, 'GER', coast);
  const n = g.regions[coast.nb.find((j) => g.regions[j].ctrl === 'GER' && !g.regions[j].seas.length)!];
  for (const u of [...n.units]) if (!u.dead && u.nat !== 'UK') relocate(g, u, g.regions.find((r) => r.ctrl === 'GER' && !r.seas.length && r.id !== n.id && !coast.nb.includes(r.id) && !n.nb.includes(r.id))!);
  const uk = put(g, 'UK', n);
  return { coast, uk };
}
/** Britain's navy handed to her admirals in her own month, the Home Fleet in harbour, her corps having fought on that coast. */
function fought(on: boolean): { g: Game; home: Fleet; coast: Region } {
  const g = britain();
  setShoreGuns(g, on);
  setFleetWhy(g, true);
  expect(setDesk(g, 'navy', true)).toBe(true);
  const home = named(g, 'Home Fleet');
  if (atSea(home)) expect(sail(g, home, home.home, 'port')).toBe(true);
  expect(atSea(home)).toBe(false);
  const { coast, uk } = coastOf(g, home);
  const rep = resolveBattle(g, [uk], coast);
  expect(rep.region).toBe(coast.id);
  return { g, home, coast };
}
const GUNLINE = /to give your army's battles on that coast gunfire from the sea\.$/;

describe("his staff's gunline: the battles his corps have fought on a coast since his last month (ruling 8(f))", () => {
  it('his source: his battles since his last month, never another nation\'s, never an older month\'s', () => {
    const { g, coast } = fought(true);
    expect(foughtBattles(g, 'UK')).toContain(coast.id);
    // (The same battle, a month older than his last month's, is no longer his staff's to read.)
    const rep = g.reports[g.reports.length - 1];
    rep.turn = g.turn - 2;
    expect(foughtBattles(g, 'UK')).not.toContain(coast.id);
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

  it('no battle of his on a coast since his last month: on, no gunline, so his desk passes none, as before', () => {
    const { g } = fought(true);
    expect(hisGunline(g, 'UK')).not.toBeNull();
    for (const r of g.reports) if (r.turn >= g.turn - 1) r.turn = g.turn - 2;
    expect(foughtBattles(g, 'UK')).toEqual([]);
    expect(hisGunline(g, 'UK')).toBeNull();
  });
});
