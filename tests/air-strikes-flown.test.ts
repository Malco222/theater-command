// A strike on a fleet at sea flown by the player in the campaign (release 2; the row flyShips). Brian, 24 November 2026:
// "i want every air battle playable". The rules for it are ruling 238's and were flown 772 times by the air battle tester
// on 26 December 2026; here is the door: TC.airKinds, the raid card's look, the battle to its end, and the ships it sank
// struck off the campaign's fleet.
import { afterEach, describe, expect, it } from 'vitest';
import { airAct } from '../src/campaign/airpages';
import { afterCard, type FoughtAir } from '../src/campaign/airfought';
import { syncWings } from '../src/campaign/carriers';
import { createGame } from '../src/campaign/game';
import { fleetHulls } from '../src/campaign/hulls';
import { zoneOf } from '../src/campaign/navy';
import { setBerths } from '../src/campaign/berths';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game, ShipClass } from '../src/campaign/types';
import { Rng } from '../src/core/rng';
import { SKY } from '../src/battle/air/book';
import { ShipBook, type ShipNews } from '../src/battle/air/ships';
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

  it('the strike wing comes as what it flies: torpedo planes and dive bombers, each by its own name', () => {
    const { TC, foe, ids } = rig();
    TC.airKinds(['fleet']);
    const v: any = TC.airStart('fleet', foe.id, ids)!;
    const mine = (v.view.units as { name: string; side: string; strike?: string }[]).filter((u) => u.side === 'att').map((u) => u.name);
    expect(mine).toContain('Home Fleet carrier fighters');
    expect(mine).toContain('Home Fleet torpedo planes');
    expect(mine).toContain('Home Fleet dive bombers');
    expect(mine.some((n) => / strike wing$/.test(n))).toBe(false);
  });

  it('the fleet steams closed up, its big ships some 750 m apart: near enough for bombs that fall among them', () => {
    const { TC, foe, ids } = rig();
    TC.airKinds(['fleet']);
    foe.ships = { ...foe.ships, cv: 2, bb: 4, ca: 6, dd: 24, ss: 0 };
    const P = TC.airLook('fleet', foe.id, ids).ticket!.place.ships!.pieces, big = P.filter((p) => p.cls !== 'dd' && p.cls !== 'ss');
    const off = (a: { x: number; y: number }, b: { x: number; y: number }): number => Math.hypot(a.x - b.x, a.y - b.y);
    expect(big.length).toBe(12);
    for (const p of big) {
      const next = Math.min(...big.filter((x) => x !== p).map((x) => off(x, p)));
      expect(next).toBeGreaterThan(550);
      expect(next).toBeLessThan(1_100);
    }
    // (no two of any class in one another's way; the whole of it 8 km across at the most, where it was 13)
    for (const p of P) expect(Math.min(...P.filter((x) => x !== p).map((x) => off(x, p)))).toBeGreaterThan(200);
    expect(Math.max(...P.map((p) => Math.max(...P.map((x) => off(x, p)))))).toBeLessThan(8_000);
  });

  it('level bombers strike the ships under their own lane, as many as the law gives them wherever they fly', () => {
    const { TC, foe, ids } = rig(), T = SKY.target;
    TC.airKinds(['fleet']);
    foe.ships = { ...foe.ships, cv: 0, bb: 5, ca: 8, dd: 20, ss: 0 };
    const place = TC.airLook('fleet', foe.id, ids).ticket!.place.ships!, lanes = [-1_500, 0, 1_500];
    const tally = (N: ShipNews[]): string => N.filter((x) => x.what === 'air:ship-sunk').map((x) => x.piece.cls).sort().join();
    let hits = 0, near = 0, sunk = 0;
    for (let seed = 1; seed <= 40; seed++) {
      const book = (): ShipBook => new ShipBook(structuredClone(place), new Rng(seed), new Rng(seed + 500), 600);
      const a = book(), b = book(), over: ShipNews[] = [], plain: ShipNews[] = [];
      a.aim(lanes.map((lane, k) => ({ corps: k + 1, n: 200, lane })));
      b.aim(lanes.map((lane, k) => ({ corps: k + 1, n: 200, lane })));
      lanes.forEach((lane, k) => {
        const at = { x: T.x + lane, y: T.y }, now = a.drop(200 * (k + 1), 'bomb', k, k + 1, at);
        over.push(...now);
        plain.push(...b.drop(200 * (k + 1), 'bomb', k, k + 1));
        // (one of a class with none in reach is struck where she lies: the 3D game has another box's bomb do it)
        for (const x of now.filter((n) => n.what === 'air:ship-hit')) { hits++; near += Math.hypot(x.piece.x - at.x, x.piece.y - at.y) <= 1_250 ? 1 : 0; }
      });
      expect(tally(over)).toBe(tally(plain));
      sunk += over.filter((x) => x.what === 'air:ship-sunk').length;
    }
    expect(hits).toBeGreaterThan(40);
    expect(sunk).toBeGreaterThan(10);
    expect(near / hits).toBeGreaterThan(0.85);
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

  it('none sunk: the card says of the ships what he saw, that none was hit, one, or several', () => {
    const said = (struck?: number): string => {
      const { g, foe, ids } = rig(), lost: FoughtAir['lost'] = {};
      for (const id of ids) lost[id] = { ftr: 0, bmr: 0, back: 0 };
      const fought: FoughtAir = { lost, dropped: 40, sunk: { [foe.id]: { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 } }, ...(struck === undefined ? {} : { struck }) };
      airAct(g, `raid:fleet:${foe.id}:${ids.join('.')}`, fought);
      const rep = g.airReports.reduce((x, y) => (y.id > x.id ? y : x));
      expect(afterCard(g, rep, fought).lines).toContain(rep.result);
      return rep.result;
    };
    // (the screen's "No ship hit" stood over "Ships of the Battle Fleet were hit" or "did the Battle Fleet little harm")
    expect(said(0)).toBe('No ship of the Battle Fleet was hit.');
    expect(said(1)).toBe('One ship of the Battle Fleet was hit, but not sunk.');
    expect(said(3)).toBe('Ships of the Battle Fleet were hit, but none was sunk.');
    expect(said()).toBe('Ships of the Battle Fleet were hit, but none was sunk.'); // (a battle from before it was counted)
  });

  it('its battleships and carriers go by name, and the card after the battle marks the very ones he saw go down', () => {
    const { g, TC, foe, ids } = rig();
    TC.airKinds(['fleet']);
    foe.ships = { ...foe.ships, cv: 0, bb: 2, ca: 1, dd: 2, ss: 0 };
    const before = saveGame(g), st: any = TC.airStart('fleet', foe.id, ids)!;
    expect(saveGame(g)).toBe(before);
    type Piece = { name: string | null; cls: ShipClass; sunk?: unknown };
    const big = (P: Piece[]): Piece[] => P.filter((p) => p.cls === 'bb' || p.cls === 'cv');
    const names = big(st.view.ships.pieces).map((p) => p.name);
    expect(names.length).toBe(2);
    expect(names.every(Boolean)).toBe(true);
    expect(new Set(names).size).toBe(2);
    expect((st.view.ships.pieces as Piece[]).filter((p) => p.cls === 'ca' || p.cls === 'dd').every((p) => p.name === null)).toBe(true);
    TC.battleSpeed(4);
    let v: any = null;
    const said: string[] = [];
    for (let k = 0; k < 3000 && !(v && v.over); k++) {
      v = TC.battleTick(1);
      for (const e of v.events ?? []) if (e.what === 'air:ship-sunk') said.push(e.text);
    }
    const down = big(v.ships.pieces).filter((p) => p.sunk).map((p) => p.name!).sort();
    expect(down.length).toBeGreaterThan(0);
    for (const n of down) expect(said.some((x) => x.startsWith('The ') && x.includes(` ${n} `)), n).toBe(true);
    const card = (TC.battleEnd() as any).after.lines.join(' ');
    for (const n of down) expect(card).toMatch(new RegExp(`(battleship|battlecruiser|carrier) ${n}\\b.* sunk\\.`));
    const row = g.airReports[g.airReports.length - 1].ships!.find((x) => x.fleet === foe.name)!;
    expect(row.hulls!.map((h) => h.name).sort()).toEqual(down);
    // The ships he left afloat keep their names the next month.
    const left = names.filter((n) => !down.includes(n!));
    expect(fleetHulls(g, foe.nat, foe.name, 'bb', 9, new Set()).concat(fleetHulls(g, foe.nat, foe.name, 'cv', 9, new Set())).map((h) => h.name)).toEqual(expect.arrayContaining(left));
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
