// A strike on a fleet at sea flown by the player in the campaign (release 2; the row flyShips). Brian, 24 November 2026:
// "i want every air battle playable". The rules for it are ruling 238's and were flown 772 times by the air battle tester
// on 26 December 2026; here is the door: TC.airKinds, the raid card's look, the battle to its end, and the ships it sank
// struck off the campaign's fleet.
import { afterEach, describe, expect, it } from 'vitest';
import { airAct } from '../src/campaign/airpages';
import { syncWings } from '../src/campaign/carriers';
import { createGame } from '../src/campaign/game';
import { zoneOf } from '../src/campaign/navy';
import { setBerths } from '../src/campaign/berths';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game, ShipClass } from '../src/campaign/types';
import { AirSim } from '../src/battle/air/sim';
import { airTicket, flyKinds, raidGroups, STRIKE_MOST } from '../src/battle/air/ticket';
import { battleCalls } from '../unreal/TheaterCommand/Rules/battle-bridge';

const CLASSES: ShipClass[] = ['bb', 'cv', 'ca', 'dd', 'ss'];
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
const afloat = (f: Fleet): number => CLASSES.reduce((n, c) => n + f.ships[c], 0);

/** Britain at war with Germany: the Home Fleet, six carriers in it, and the German Battle Fleet in the open Atlantic. */
const SEA: string = (() => {
  const g = startOpen(createGame(3, 'UK'));
  for (let m = 0; m < 12; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) break;
    endHuman(g);
  }
  const home = named(g, 'Home Fleet'), foe = named(g, 'Battle Fleet');
  home.ships.cv = 6;
  for (const f of [home, foe]) { f.zone = zoneOf(g, 'natl'); f.stance = 'patrol'; f.lane = undefined; }
  syncWings(g);
  return saveGame(g);
})();

function rig() {
  const g = loadGame(SEA)!, foe = named(g, 'Battle Fleet'), ids = raidGroups(g, 'fleet', foe.id, 'UK');
  const TC = battleCalls({ game: () => g, attack: () => null, raid: (k, tg, who, f) => airAct(g, `raid:${k}:${tg}:${who.join('.')}`, f) });
  return { g, foe, ids, TC };
}

afterEach(() => { flyKinds([]); });

describe('a strike on a fleet at sea, flown by the player', () => {
  it('the switch off: the staff flies it, in the words it always had', () => {
    const { TC, foe, ids } = rig();
    const r = TC.airLook('fleet', foe.id, ids);
    expect(r.ticket).toBeNull();
    expect((r as { why: string }).why).toMatch(/Only day raids and fights for the sky can be fought out so far/);
    expect(TC.airStart('fleet', foe.id, ids)).toBeNull();
  });

  it('on: the raid card has its battle, over a sea that knows where it lies, and asking for it moves nothing', () => {
    const { g, TC, foe, ids } = rig(), before = saveGame(g);
    expect(TC.airKinds(['ground', 'night', 'fleet', 'harbour']).kinds).toEqual(['ground', 'night', 'fleet', 'harbour']);
    const t = TC.airLook('fleet', foe.id, ids).ticket!;
    expect(t.title).toBe('The strike on the Battle Fleet');
    expect(t.place.ships!.pieces.length).toBe(afloat(foe));
    // (the North Atlantic: the scene's sun stands over it by this)
    expect(t.place.lat!).toBeGreaterThan(40);
    expect(t.place.lat!).toBeLessThan(70);
    expect(t.place.lon!).toBeGreaterThan(-60);
    expect(t.place.lon!).toBeLessThan(0);
    expect(saveGame(g)).toBe(before);
    // The recorder's own tickets are as they were, to the byte.
    flyKinds([]);
    const asked = airTicket(g, 'fleet', foe.id, ids, 'UK', { ships: true }).ticket!;
    flyKinds(['fleet']);
    expect(JSON.stringify(airTicket(g, 'fleet', foe.id, ids, 'UK', { ships: true }).ticket)).toBe(JSON.stringify(asked));
    expect(asked.place).not.toHaveProperty('lat');
    const { lat: _lat, lon: _lon, ...rest } = t.place;
    expect(JSON.stringify(rest.ships)).toBe(JSON.stringify(asked.place.ships));
  });

  it('flown to its end, the ships he saw go down are gone from the campaign\'s fleet', () => {
    const { g, TC, foe, ids } = rig();
    TC.airKinds(['fleet']);
    const was = afloat(foe), st = TC.airStart('fleet', foe.id, ids)!;
    expect(st).toBeTruthy();
    TC.battleSpeed(4);
    let v: any = null;
    for (let k = 0; k < 3000 && !(v && v.over); k++) v = TC.battleTick(5);
    expect(v.over).toBeTruthy();
    const down = (v.ships.pieces as { sunk?: unknown }[]).filter((p) => p.sunk).length;
    const before = g.airReports.length, out: any = TC.battleEnd();
    expect(out.ok).toBe(true);
    expect(g.airReports.length).toBe(before + 1);
    expect(down).toBeGreaterThan(0);
    expect(was - afloat(foe)).toBe(down);
    expect(out.after.lost.att.bmr).toBeGreaterThan(0);
  }, 120_000);

  it('a hundred escorts strung out over an ocean are no fleet to strike: the staff flies it', () => {
    const { TC, foe, ids } = rig();
    TC.airKinds(['fleet']);
    foe.ships.dd = STRIKE_MOST + 40;
    const r = TC.airLook('fleet', foe.id, ids);
    expect(r.ticket).toBeNull();
    expect((r as { why: string }).why).toMatch(/spread out over the whole sea/);
  });

  it('the same fleet in its own harbor: a bay on that province\'s coast, and the ships he saw go down gone from it', () => {
    const { g, TC, foe } = rig();
    foe.stance = 'port'; foe.zone = -1 as never;
    const ids = raidGroups(g, 'harbour', foe.base, 'UK'), name = g.regions[foe.base].name;
    // The switch off: the staff flies it, as before.
    expect(TC.airLook('harbour', foe.base, ids).ticket).toBeNull();
    TC.airKinds(['harbour']);
    const t = TC.airLook('harbour', foe.base, ids).ticket!;
    expect(t.title).toMatch(/^The raid on the harbour of /);
    expect(t.title).toContain(name);
    expect(t.place.ships!.stage).toBeNull();
    expect(t.place.harbour!.yard.length).toBeGreaterThan(20);
    expect(t.place.lat!).toBeGreaterThan(50);
    expect(t.place.lat!).toBeLessThan(58);
    const inPort = () => g.fleets.filter((f) => f.base === foe.base && f.stance === 'port').reduce((n, f) => n + afloat(f), 0);
    const was = inPort(), st = TC.airStart('harbour', foe.base, ids)!;
    expect(st).toBeTruthy();
    TC.battleSpeed(4);
    let v: any = null;
    for (let k = 0; k < 3000 && !(v && v.over); k++) v = TC.battleTick(5);
    expect(v.over).toBeTruthy();
    const down = (v.ships.pieces as { sunk?: unknown }[]).filter((p) => p.sunk).length, out: any = TC.battleEnd();
    expect(out.ok).toBe(true);
    expect(was - inPort()).toBe(down);
  }, 120_000);

  it("a raid on a harbor opens at the raid card's chance: its luck is not told before the first bomb", () => {
    const { g, foe } = rig();
    setBerths(g, true);
    foe.stance = 'port'; foe.zone = -1 as never;
    flyKinds(['harbour']);
    // (the weakest wing that has a real fight for it: a sure thing would show nothing)
    const cards = raidGroups(g, 'harbour', foe.base, 'UK').map((id) => airTicket(g, 'harbour', foe.base, [id], 'UK').ticket!);
    const ticket = cards.filter((t) => t).sort((a, b) => Math.abs(a.place.chance - 0.5) - Math.abs(b.place.chance - 0.5))[0];
    expect(ticket!.place.ships!.law.berths).toBeTruthy();
    const opens = (luck: number): AirSim => {
      const t = structuredClone(ticket!);
      delete t.place.cloud; // (the day over the target is known there alone: air-strikes-flown's own matter, not the luck's)
      for (const c of CLASSES) t.place.ships!.law.berths!.luck[c] = luck;
      return new AirSim(t, { show: false });
    };
    const poor = opens(0.5), good = opens(1.8);
    expect(poor.staffChance()).toBe(good.staffChance());
    expect(Math.abs(poor.staffChance() - ticket!.place.chance)).toBeLessThan(0.02);
    expect(poor.staffChance()).toBeGreaterThan(0.02); // (neither lost nor won before it begins)
    expect(poor.staffChance()).toBeLessThan(0.98);
    // Once bombs have fallen the raid's luck shows in what they hit, and counts.
    const awaits = (s: AirSim, dropped: number): number => {
      const sea = (s as unknown as { sea: { dropped: number; prospects(total: number): [number, number][] } }).sea;
      sea.dropped = dropped;
      return sea.prospects(12).reduce((t, [worth, p]) => t + worth * p, 0);
    };
    expect(awaits(poor, 0)).toBe(awaits(good, 0));
    expect(awaits(poor, 2)).toBeLessThan(awaits(good, 2));
  }, 120_000);
});
