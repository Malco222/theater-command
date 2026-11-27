// The sea scene's record of a shelling (release 2, the shore guns; the sea scene thread's ask of 26 November 2026, the
// navy rulings of 13:47Z): ShoreReport.look, written only while the 3D's scene record is on (fleets.ts shoreScene, which
// the screen sets with TC.shoreSceneOn before the start, as the submarine scene's record is set). Look only: no rule
// reads it. Off, nothing is written and every save is as before; on, every save is the same once the record is stripped.
import { afterEach, describe, expect, it } from 'vitest';
import hullData from '../data/campaign/hulls.json';
import { hashString } from '../src/core/rng';
import { skyHeld, skyOver } from '../src/campaign/air';
import { setDesk } from '../src/campaign/depth';
import { SHORE, bombard, detach, heavyShare, planBombard, setShoreGuns, shoreAI, shoreScene } from '../src/campaign/fleets';
import { createGame, relocate } from '../src/campaign/game';
import { inGale, setHeavySeas } from '../src/campaign/heavyseas';
import { hullAt, type HullRow } from '../src/campaign/hulls';
import { FLEETS, sail, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { SHORESCENE_ENV } from '../src/campaign/stage';
import { beginHuman, endHuman, humanUp, orderFleet, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region, ShoreLook, ShoreReport } from '../src/campaign/types';
import { setWeather, skyAt } from '../src/campaign/weather';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const B = FLEETS.bombard;
type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

afterEach(() => { shoreScene.on = false; });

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
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id)!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  return c;
}
/** The Home Fleet on patrol in the North Sea, with the shore guns on or off. */
function northSea(on: boolean): { g: Game; home: Fleet } {
  const g = britain();
  setShoreGuns(g, on);
  const home = named(g, 'Home Fleet');
  expect(orderFleet(g, home.id, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
  return { g, home };
}
/** Every look in a save's text, and the save with them taken out. */
const looks = (text: string): ShoreLook[] => ((JSON.parse(text).shoreReports ?? []) as ShoreReport[]).flatMap((r) => (r.look ? [r.look] : []));
const stripped = (text: string): string => {
  const d = JSON.parse(text);
  for (const r of (d.shoreReports ?? []) as ShoreReport[]) delete r.look;
  return JSON.stringify(d);
};
/** The battleship names the record gives a fleet in a month, in its order (read here from the data itself). */
function rowsOf(g: Game, nat: string, fleet: string): string[] {
  const rows = ((hullData as unknown as { navies: Record<string, { bb?: HullRow[] }> }).navies[nat]?.bb ?? []);
  return rows.flatMap((r, i) => ((r.from ?? 1) <= g.turn && g.flags[`hull:${nat}:bb:${i}`] === undefined && hullAt(r, g.turn).fleet === fleet ? [hullAt(r, g.turn).name] : []));
}

describe('the record\'s switch', () => {
  it('is off unless the screen turns it on: a shelling writes no look, and the save has none', () => {
    expect(SHORESCENE_ENV).toBe(false);
    expect(shoreScene.on).toBe(false);
    for (const on of [false, true]) {
      const { g, home } = northSea(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      const rep = bombard(g, home, r, 'troops')!;
      expect(rep).not.toBeNull();
      expect('look' in rep).toBe(false);
      expect(saveGame(g)).not.toMatch(/"look"/);
    }
  });

  it('is the viewer\'s, outside the save: TC.shoreSceneOn sets it, and a load does not change it', () => {
    TC().load(saveGame(britain()));
    expect(TC().shoreSceneOn(true)).toEqual({ on: true });
    expect(shoreScene.on).toBe(true);
    TC().load(saveGame(britain()));
    expect(shoreScene.on).toBe(true);
    expect(TC().shoreSceneOn(false)).toEqual({ on: false });
    expect(shoreScene.on).toBe(false);
  });
});

describe('his own shelling, through the bridge', () => {
  it('writes look with every field, and the act\'s answer carries the report\'s id', () => {
    for (const on of [false, true]) {
      const { g, home } = northSea(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      r.fort = { lv: 3, vs: [] };
      home.ships.ca = Math.max(home.ships.ca, 4);
      home.ships.dd = Math.max(home.ships.dd, 6);
      const ships = { ...home.ships };
      const plan = planBombard(g, home, r, 'troops');
      expect(plan.why).toBeNull();
      TC().load(saveGame(g));
      TC().shoreSceneOn(true);
      const out = TC().act(`fleetshell:${home.id}:${r.id}:troops`) as { ok: boolean; shell: number; report: number };
      TC().shoreSceneOn(false);
      expect(out.ok).toBe(true);
      expect(out.shell).toBe(r.id);
      const h = loadGame((TC().save() as { text: string }).text)!;
      const rep = h.shoreReports.find((x) => x.id === out.report)!;
      expect(rep).toBeDefined();
      expect(rep.id).toBe(Math.max(...h.shoreReports.map((x) => x.id)));
      expect(rep.region).toBe(r.id);
      const look = rep.look!;
      expect(look.fleetId).toBe(home.id);
      expect(look.by).toBe('hand');
      // fired: every battleship, cruiser and destroyer that stood in, battleships first; the battleships named from the record.
      expect(look.fired.map((s) => s.cls)).toEqual([...Array(ships.bb).fill('bb'), ...Array(ships.ca).fill('ca'), ...Array(ships.dd).fill('dd')]);
      const names = rowsOf(g, 'UK', 'Home Fleet').slice(0, ships.bb);
      expect(names.length).toBeGreaterThan(0);
      expect(look.fired.filter((s) => s.cls === 'bb').map((s) => s.name ?? null)).toEqual([...names, ...Array(ships.bb - names.length).fill(null)]);
      expect(look.fired.some((s) => s.cls !== 'bb' && 'name' in s)).toBe(false);
      // (mm and guns wait for the historian's bores: no row carries them, so none is written.)
      expect(look.fired.some((s) => 'mm' in s || 'guns' in s)).toBe(false);
      expect(look.split).toEqual({ bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 });
      expect(look.fort).toEqual({ level: 3, fired: true });
      expect(look.outcome.sunk).toEqual(rep.sunk);
      expect(look.outcome.sunk.bb).toBe(0);
      // (The troops put at Hamburg are in the open, and the most of the corps there: their share is the whole cut. Under
      // shelter it is less: below.)
      expect(look.outcome.share).toBe(rep.cut);
      expect(look.outcome.share).toBeGreaterThan(0);
      expect(look.outcome.share).toBeLessThanOrEqual(B.troops.max * 1.15 + 1e-12);
      const shipsLost = rep.sunk.ca + rep.sunk.dd, kept = look.outcome.kept.ca + look.outcome.kept.dd;
      expect(look.outcome.kept.bb + look.outcome.kept.cv + look.outcome.kept.ss).toBe(0);
      expect(shipsLost + kept).toBeLessThanOrEqual(ships.ca + ships.dd);
      if (on) expect(look.outcome.struck).toBeCloseTo(plan.wear!, 12);
      else expect('struck' in look.outcome).toBe(false);
      expect('hour' in look.conditions).toBe(false);
      expect(look.conditions.sea).toBe('normal');
      if (on) {
        expect(look.conditions.spot).toBe(rep.spot);
        expect(look.conditions.spot).toBe(plan.spot!.spot);
        expect(look.conditions.air).toBe(plan.spot!.closed ? null : plan.spot!.air);
      } else {
        expect('spot' in look.conditions).toBe(false);
        expect('air' in look.conditions).toBe(false);
      }
      expect(look.conditions.sky).toBe(skyOver(g, r.id) === null ? (skyHeld(g, 'UK', r.id, 'GER') ? 'held' : null) : skyOver(g, r.id) === 'UK' ? 'won' : null);
      expect(look.seed).toBe(hashString(`shore:${g.seed}:${g.turn}:${home.id}:${r.id}`));
      expect('salvos' in look).toBe(false);
      // The same war, month, fleet and coast give the same seed; no war die is drawn for it.
      expect(rep.look).toEqual(look);
    }
  });

  it('a refused order answers report -1, and makes no report', () => {
    const { g, home } = northSea(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    TC().load(saveGame(g));
    TC().shoreSceneOn(true);
    const first = TC().act(`fleetshell:${home.id}:${r.id}:troops`) as { ok: boolean; report: number };
    expect(first.ok).toBe(true);
    // (Its guns have spoken this month: a second order is refused.)
    const out = TC().act(`fleetshell:${home.id}:${r.id}:troops`) as { ok: boolean; report: number };
    expect(out.ok).toBe(false);
    expect(out.report).toBe(-1);
    expect(loadGame((TC().save() as { text: string }).text)!.shoreReports.filter((x) => x.region === r.id && x.turn === g.turn).map((x) => x.id)).toEqual([first.report]);
  });
});

describe('the share the rules applied, and the sea', () => {
  it('troops: the share laid on the corps the guns chiefly fell on (most divisions), after its shelter, as its organisation lost it; on and off', () => {
    shoreScene.on = true;
    for (const on of [false, true]) {
      for (const dugChief of [true, false]) {
        const { g, home } = northSea(on);
        const r = place(g, 'Hamburg');
        // Only two German corps at Hamburg: one of three divisions, one of one; the dug-in one is the larger or the smaller.
        const away = g.regions.find((x) => x.ctrl === 'GER' && x.id !== r.id && !r.nb.includes(x.id) && !x.seas.length)!;
        for (const u of [...r.units]) if (!u.dead && u.nat === 'GER') relocate(g, u, away);
        const big = put(g, 'GER', r), small = put(g, 'GER', r);
        big.divs = 3; small.divs = 1;
        (dugChief ? big : small).dug = true;
        expect(r.units.filter((u) => !u.dead && u.nat === 'GER').map((u) => u.id).sort()).toEqual([big.id, small.id].sort());
        const shelterOf = B.troops.dug + (on ? (1 - B.troops.dug) * SHORE.pierce * heavyShare(home) : 0);
        const rep = bombard(g, home, r, 'troops')!;
        expect(rep).not.toBeNull();
        expect(rep.cut).toBeGreaterThan(0);
        // (Each fell from 0.9, and no cut reaches the floor of organisation from there.)
        expect(0.9 - rep.cut).toBeGreaterThan(B.troops.floor);
        const lost = (c: Corps): number => 0.9 - c.org;
        const look = rep.look!;
        expect(look.outcome.share, `on ${on}, the chief dug in ${dugChief}`).toBeCloseTo(lost(big), 12);
        expect(look.outcome.share).toBeCloseTo(rep.cut * (dugChief ? shelterOf : 1), 12);
        // The two corps took different shares: the other's is not the one written.
        expect(lost(small)).toBeCloseTo(rep.cut * (dugChief ? 1 : shelterOf), 12);
        if (dugChief) expect(look.outcome.share).toBeLessThan(rep.cut);
        else expect(look.outcome.share).toBe(rep.cut);
        // (The report itself is as before: its cut is the shelling's share in the open.)
        expect(rep.cut).toBeLessThanOrEqual(B.troops.max * 1.15 + 1e-12);
      }
    }
  });

  it('a town\'s defences: the share of a bombardment in full laid on its works; a city: its output stopped', () => {
    shoreScene.on = true;
    const { g, home } = northSea(true);
    const r = g.seas[home.zone].coast.map((id) => g.regions[id]).find((x) => x.ctrl === 'GER' && planBombard(g, home, x, 'town', 'UK').can.town)!;
    expect(r).toBeDefined();
    const plan = planBombard(g, home, r, 'town', 'UK');
    const town = bombard(g, home, r, 'town', 'UK')!;
    expect(town).not.toBeNull();
    // (The share the plan forecast, before the draw of +-15%: the report's lies within it, at most a bombardment in full.)
    expect(town.look!.outcome.share).toBeGreaterThanOrEqual(plan.town!.share * 0.85 - 1e-12);
    expect(town.look!.outcome.share).toBeLessThanOrEqual(Math.min(1, plan.town!.share * 1.15 + 1e-12));
    expect(town.look!.outcome.share).toBeGreaterThan(0);
    expect(town.look!.conditions.sky).toBe(skyOver(g, r.id) === 'UK' ? 'won' : skyOver(g, r.id) === null && skyHeld(g, 'UK', r.id, r.ctrl) ? 'held' : null);
    const { g: g2, home: home2 } = northSea(true);
    const city = bombard(g2, home2, place(g2, 'Hamburg'), 'city')!;
    expect(city).not.toBeNull();
    expect(city.look!.outcome.share).toBe(city.output);
    expect(city.look!.outcome.share).toBeGreaterThan(0);
    expect(city.look!.outcome.share).toBeLessThanOrEqual(B.city.max);
  });

  it('the sky as the air rules read it: won by his side, closed by the weather; the eyes in the air with it', () => {
    shoreScene.on = true;
    // Won: a British fight for the sky over Hamburg won this month, and a squadron of one battleship with no carrier.
    const { g, home } = northSea(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    g.sky[r.id] = { nat: 'UK', turn: g.turn };
    const sq = detach(g, home, { bb: 1 })!;
    const won = bombard(g, sq, r, 'troops')!;
    expect(won.look!.conditions.sky).toBe('won');
    expect(won.look!.conditions.air).toBe('sky');
    // Closed: the weather on, in a month its sky is closed over Hamburg; the Home Fleet's carriers' aircraft stay down.
    const snap = saveGame(northSea(true).g);
    let closedAt = -1;
    for (let t = 1; t < 80 && closedAt < 0; t++) {
      const x = loadGame(snap)!;
      x.turn = t;
      setWeather(x, true);
      if (skyAt(x, place(x, 'Hamburg').id) === 'closed') closedAt = t;
    }
    expect(closedAt).toBeGreaterThan(0);
    const h = loadGame(snap)!, fleet = named(h, 'Home Fleet');
    h.turn = closedAt;
    setWeather(h, true);
    const at = place(h, 'Hamburg');
    put(h, 'GER', at);
    const shut = bombard(h, fleet, at, 'troops')!;
    expect(shut).not.toBeNull();
    expect(shut.look!.conditions.sky).toBe('closed');
    expect(shut.look!.conditions.air).toBeNull();
    expect(shut.look!.conditions.spot).toBe(shut.spot);
  });

  it('a gale over the fleet\'s sea: with the shore guns off a fleet shells in one, and the record says so', () => {
    shoreScene.on = true;
    const start = northSea(false).g;
    put(start, 'GER', place(start, 'Hamburg'));
    const snap = saveGame(start);
    let gale = 0, fair = 0;
    for (let t = 1; t <= 60 && !(gale && fair); t++) {
      const g = loadGame(snap)!, home = named(g, 'Home Fleet'), r = place(g, 'Hamburg');
      g.turn = t;
      setHeavySeas(g, true);
      const rep = bombard(g, home, r, 'troops');
      expect(rep).not.toBeNull();
      expect(rep!.look!.conditions.sea).toBe(inGale(g, home.zone) ? 'gale' : 'normal');
      if (inGale(g, home.zone)) gale++; else fair++;
    }
    expect(gale).toBeGreaterThan(0);
    expect(fair).toBeGreaterThan(0);
  });
});

describe('whose shelling it was', () => {
  it('his staff\'s, with the navy desk handed to them; a computer\'s otherwise', () => {
    shoreScene.on = true;
    const { g, home } = northSea(true);
    expect(setDesk(g, 'navy', true)).toBe(true);
    const lincs = place(g, 'Lincolnshire');
    expect(lincs.ctrl).toBe('UK');
    put(g, 'GER', lincs);
    const from = g.shoreReports.length;
    shoreAI(g, 'UK');
    const ours = g.shoreReports.slice(from).filter((x) => x.nat === 'UK');
    expect(ours.length).toBeGreaterThan(0);
    for (const rep of ours) expect(rep.look!.by).toBe('staff');
    for (const rep of ours) expect(g.fleets.find((f) => f.id === rep.look!.fleetId)!.name).toBe(rep.fleet);
    expect(ours.map((x) => x.look!.fleetId)).toContain(home.id);
    // Germany's Battle Fleet on patrol in the North Sea, shelling the British troops round Bremen: the computer's.
    for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
    const ger = named(g, 'Battle Fleet');
    ger.ships.bb = 6; ger.ready = 1;
    delete ger.shelled;
    expect(sail(g, ger, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
    const bremen = place(g, 'Bremen');
    put(g, 'UK', bremen);
    shoreAI(g, 'GER');
    const theirs = g.shoreReports.find((x) => x.nat === 'GER' && x.region === bremen.id)!;
    expect(theirs).toBeDefined();
    expect(theirs.look!.by).toBe('ai');
    expect(theirs.look!.fleetId).toBe(ger.id);
    // The record puts fewer than six battleships in the Battle Fleet this early: those it names come first, the rest unnamed.
    const bb = theirs.look!.fired.filter((s) => s.cls === 'bb');
    const names = rowsOf(g, 'GER', 'Battle Fleet');
    expect(names.length).toBeGreaterThan(0);
    expect(names.length).toBeLessThan(6);
    expect(bb.map((s) => s.name ?? null)).toEqual([...names, ...Array(6 - names.length).fill(null)]);
  });

  it('a squadron the record has no row for fires unnamed', () => {
    shoreScene.on = true;
    const { g, home } = northSea(true);
    const sq = detach(g, home, { bb: 1 })!;
    expect(sq.name).not.toBe('Home Fleet');
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const rep = bombard(g, sq, r, 'troops')!;
    expect(rep.look!.fired).toEqual([{ cls: 'bb' }]);
  });
});

describe('the record moves nothing', () => {
  it('a war played month by month with it on is, once it is stripped, the war with it off; off, no save has a look', () => {
    for (const guns of [true, false]) {
      const a = startOpen(createGame(1, null));
      setShoreGuns(a, guns);
      const b = loadGame(saveGame(a))!;
      for (let m = 0; m < 14; m++) {
        runTurnAI(a);
        shoreScene.on = true;
        runTurnAI(b);
        shoreScene.on = false;
        const ta = saveGame(a), tb = saveGame(b);
        expect(ta).not.toMatch(/"look"/);
        expect(stripped(tb)).toBe(ta);
        // (On, every report the save keeps carries its look.)
        expect(looks(tb).length).toBe((JSON.parse(tb).shoreReports ?? []).length);
      }
      // (Nobody plays this war: every shelling is a computer's. With the shore guns on, its admirals shell within 14 months.)
      if (guns) expect(b.shoreReports.length).toBeGreaterThan(0);
      for (const rep of b.shoreReports) {
        const l = rep.look!;
        expect(l.by).toBe('ai');
        expect(l.fired.length).toBeGreaterThan(0);
        expect(l.fired.every((x) => x.cls === 'bb' || x.cls === 'ca' || x.cls === 'dd')).toBe(true);
        expect(l.outcome.sunk.bb).toBe(0);
        expect(l.outcome.share).toBeGreaterThanOrEqual(0);
        expect(l.outcome.share).toBeLessThanOrEqual(1);
        expect('spot' in l.conditions).toBe(guns);
      }
    }
  }, 240_000);
});
