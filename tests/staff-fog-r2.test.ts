// The enemy under your fog (release 2; Brian, 16 December 2026: "have the other countries go off what they can see or
// know with spies or intel from their allies" and "i dont want them to have an advantage vs the player and have the
// same type of fog of war impact"). src/campaign/staffknows.ts, data/campaign/stafffog.json, behind the switch
// g.flags.staffFog. The gate: off, every computer staff reads the true map as before and nothing here is read or
// written. On, a staff reads an enemy army by the player's own rules of sight: a corps its side has identified as it
// is, a stale report inside its band, the rest of an army in full sight as an estimate, a count two provinces off,
// nothing beyond; allies share reports; and what it cannot see it reckons from public facts alone.
import { describe, expect, it } from 'vitest';
import { STAFF_FOG, armyReckoned, locatedBy, reckonSeen, setStaffFog, staffEye, staffEyes, staffFogOn, staffIdentified, staffKnows, underFog, unseenSpread } from '../src/campaign/staffknows';
import { INTEL, SIGHT, armyKnown, corpsKnown, divisionsBand, identify, oddsBand, sightOf } from '../src/campaign/intel';
import { allied, assess, atWar, createGame, declareWar, fieldArmy, hostileUnits } from '../src/campaign/game';
import { oddsAs } from '../src/campaign/ai';
import { STRENGTH, reckon } from '../src/campaign/ashore';
import { SIZE_SMALL, fleetFound } from '../src/campaign/carriers';
import { atSea, fleetPower, fleetReach, fleetReckoned, fleetSpotted, fleetsOf, navalAI, seaReckoned, seaSide, surfaceShips } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { characterOf, fronts, startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, FoeAgent, Fleet, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A grand campaign France leads (seed 3), her first month open, at war with Germany. */
function opened(on = true, me = 'FRA', seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, me, 'GER')) declareWar(g, 'GER', me);
  if (on) setStaffFog(g, true);
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const eyeOf = (g: Game, nat: string) => staffEye(g, nat, characterOf(g, nat))!;
/** French field corps standing where Germany's side sees this much. */
const frenchAt = (g: Game, sight: number): Corps[] => {
  const s = sightOf(g, 'GER');
  return g.corps.filter((c) => c.nat === 'FRA' && !c.dead && c.kind !== 'fort' && c.reg >= 0 && s[c.reg] === sight);
};
const sums = (g: Game, nat: string): string => fronts(g, nat).map((f) => `${f.key}:${f.edge.length}:${f.def.toFixed(6)}:${f.threat.toFixed(6)}:${f.ratio.toFixed(6)}`).join('|');

describe('the switch', () => {
  it('is off in a new grand campaign, goes on and off in any month, and is kept by the save', () => {
    const g = opened(false);
    expect(staffFogOn(g)).toBe(false);
    expect(staffEye(g, 'GER', 'bold')).toBeNull();
    expect(setStaffFog(g, true)).toBe(true);
    expect(staffFogOn(clone(g))).toBe(true);
    expect(underFog(g, 'GER')).toBe(true);
    // Never the player's own country, and not with the fog of war lifted: then both sides see all.
    expect(underFog(g, 'FRA')).toBe(false);
    g.flags.nofog = 1;
    expect(underFog(g, 'GER')).toBe(false);
    delete g.flags.nofog;
    staffIdentified(g, hostileUnits(g, g.regions[frenchAt(g, SIGHT.full)[0].reg], 'GER'), 'GER');
    expect(Object.keys(g.intel.staffKnown?.GER ?? {}).length).toBeGreaterThan(0);
    expect(Object.keys(clone(g).intel.staffKnown?.GER ?? {}).length).toBeGreaterThan(0);
    expect(setStaffFog(g, false)).toBe(true);
    expect(g.intel.staffKnown).toBeUndefined();
  });

  it('off, a staff reads the true map exactly as before and keeps no reports', () => {
    const g = opened(false);
    const before = sums(g, 'GER');
    const c = frenchAt(g, SIGHT.none)[0] ?? g.corps.find((x) => x.nat === 'FRA' && !x.dead)!;
    expect(corpsKnown(g, c, 'GER')).toEqual({ level: 'exact', age: 0 });
    expect(staffKnows(g, 'GER', c)).toEqual({ level: 'exact', age: 0 });
    identify(g, [c], 'GER');
    expect(g.intel.staffKnown).toBeUndefined();
    expect(staffEyes(g, 'GER')).toEqual([]);
    expect(sums(g, 'GER')).toBe(before);
    const target = g.regions[frenchAt(g, SIGHT.full)[0].reg];
    expect(oddsAs(g, 'GER', 1.7, target)).toBe(1.7);
  });

  it('is an act of the bridge and a row of the 3D game', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', seed: 3 });
    expect(tc.view().staffFog).toBe(false);
    expect(tc.act('stafffogrule:on').ok).toBe(true);
    expect(tc.view().staffFog).toBe(true);
    expect(tc.act('stafffogrule:off').ok).toBe(true);
    expect(tc.view().staffFog).toBe(false);
    const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("stafffog"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("stafffogrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("stafffogrule"), TEXT("The enemy under your fog")');
    expect(pc).toContain('else if (Id == TEXT("stafffogrule"))');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bStaffFog = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("staffFog"), Out.bStaffFog)');
  });
});

describe('what a staff knows of a corps', () => {
  it('nothing until its side identifies it; then exactly that month, a stale report for the months the player keeps one, then nothing again', () => {
    const g = opened();
    const c = frenchAt(g, SIGHT.full)[0];
    expect(staffKnows(g, 'GER', c).level).toBe('none');
    expect(corpsKnown(g, c, 'GER').level).toBe('none');
    identify(g, [c], 'GER');
    expect(staffKnows(g, 'GER', c)).toEqual({ level: 'exact', age: 0 });
    g.turn += 1;
    expect(staffKnows(g, 'GER', c)).toEqual({ level: 'report', age: 1 });
    g.turn += INTEL.reports.keep;
    expect(staffKnows(g, 'GER', c).level).toBe('none');
  });

  it('allies share their reports, and the player shares his with a computer ally', () => {
    const g = opened();
    const ger = g.corps.find((x) => x.nat === 'GER' && !x.dead && x.kind !== 'fort' && g.intel.known?.[x.id] === undefined)!;
    const friend = Object.keys(g.nations).find((n) => n !== 'FRA' && g.nations[n].alive && allied(g, n, 'FRA'));
    expect(friend).toBeDefined();
    expect(staffKnows(g, friend!, ger).level).toBe('none');
    // The player's own report book (intel.ts) is read by his computer ally.
    identify(g, [ger], 'FRA');
    expect(staffKnows(g, friend!, ger).level).toBe('exact');
    // And a third country, no ally of either, learns nothing from it.
    const other = Object.keys(g.nations).find((n) => g.nations[n].alive && !allied(g, n, 'FRA') && !allied(g, n, 'GER') && n !== 'GER')!;
    expect(staffKnows(g, other, ger).level).toBe('none');
  });

  it('its own agent on foreign ground is its eyes there, as the player\'s agent is his', () => {
    const g = opened();
    const far = frenchAt(g, SIGHT.none)[0];
    expect(far).toBeDefined();
    const spy: FoeAgent = { id: 1, nat: 'GER', reg: far.reg, kind: 'watch', strike: g.turn + 2 };
    (g.intel.foes ??= []).push(spy);
    expect(staffEyes(g, 'GER')).toEqual([far.reg]);
    expect(sightOf(g, 'GER')[far.reg]).toBe(SIGHT.full);
    // The player's own sight is not touched by it.
    const mine = sightOf(g, 'FRA');
    setStaffFog(g, false);
    expect(sightOf(g, 'GER')[far.reg]).toBe(SIGHT.none);
    expect([...sightOf(g, 'FRA')]).toEqual([...mine]);
  });
});

describe('what a staff reckons with in a province', () => {
  it('in full sight an army nobody has identified is an estimate inside the player\'s own band, read as infantry', () => {
    const g = opened();
    const c = frenchAt(g, SIGHT.full)[0];
    const r = g.regions[c.reg];
    const eye = eyeOf(g, 'GER');
    const rows = reckonSeen(g, eye, r, (u) => u.nat === 'FRA');
    const est = rows.find((x) => x.how === 'estimate')!;
    expect(est).toBeDefined();
    expect(est.corps).toBeNull();
    const list = r.units.filter((u) => u.nat === 'FRA' && !u.dead && u.kind !== 'fort');
    const band = divisionsBand(g, r.id, 'FRA', list);
    expect(est.n).toBe(list.length);
    expect(est.divs).toBeGreaterThanOrEqual(band.lo - 1e-9);
    expect(est.divs).toBeLessThanOrEqual(band.hi + 1e-9);
    expect(est.divs).toBeCloseTo(band.lo + STAFF_FOG.reads[characterOf(g, 'GER')] * (band.hi - band.lo), 9);
    // Identified, the same corps are read as they are.
    identify(g, list, 'GER');
    const known = reckonSeen(g, eyeOf(g, 'GER'), r, (u) => u.nat === 'FRA').filter((x) => x.corps && x.corps.kind !== 'fort');
    expect(known.length).toBe(list.length);
    expect(known.every((x) => x.how === 'exact' && x.mul === 1)).toBe(true);
  });

  it('two provinces off it is a count, and beyond that nothing', () => {
    const g = opened();
    const eye = eyeOf(g, 'GER');
    const glimpsed = frenchAt(g, SIGHT.glimpse)[0];
    if (glimpsed) {
      const rows = reckonSeen(g, eye, g.regions[glimpsed.reg], (u) => u.nat === 'FRA');
      expect(rows.some((x) => x.how === 'count' && x.corps === null && x.n >= 1)).toBe(true);
      expect(rows.some((x) => x.how === 'estimate')).toBe(false);
    }
    const hidden = frenchAt(g, SIGHT.none)[0];
    expect(reckonSeen(g, eye, g.regions[hidden.reg], (u) => u.nat === 'FRA')).toEqual([]);
  });

  it('what stands out of its sight changes nothing it reads: tanks, veterans and a general\'s orders deep behind the line are his secret', () => {
    const g = opened();
    const hidden = frenchAt(g, SIGHT.none);
    expect(hidden.length).toBeGreaterThan(0);
    const fogged = sums(g, 'GER');
    setStaffFog(g, false);
    const truth = sums(g, 'GER');
    setStaffFog(g, true);
    for (const c of hidden) { c.kind = 'arm'; c.xp = 1; c.org = 1; c.hold = true; }
    expect(sums(g, 'GER')).toBe(fogged);
    setStaffFog(g, false);
    // (The true map does change wherever one of them stands behind a front of Germany's.)
    const after = sums(g, 'GER');
    const behind = fronts(g, 'GER').some((f) => hidden.some((c) => f.depth[c.reg] > 0));
    if (behind) expect(after).not.toBe(truth);
  });

  it('what it cannot see it reckons from public facts: the army as anyone may know it, less what is in sight, spread over ground out of sight', () => {
    const g = opened();
    const eye = eyeOf(g, 'GER');
    const known = armyKnown(g, 'FRA', 'GER');
    expect(known.exact).toBe(false);
    expect(armyReckoned(g, eye, 'FRA')).toBe(known.divs);
    expect(Math.abs(known.divs - fieldArmy(g, 'FRA'))).toBeLessThanOrEqual(INTEL.estimate.round / 2 + 1e-9);
    const located = locatedBy(g, eye).get('FRA') ?? 0;
    const spread = unseenSpread(g, eye, 'FRA');
    let sum = 0;
    for (const [id, divs] of spread) {
      const r: Region = g.regions[id];
      expect(r.ctrl).toBe('FRA');
      expect(eye.sight[id]).toBe(SIGHT.none);
      expect(divs).toBeGreaterThan(0);
      sum += divs;
    }
    expect(sum).toBeCloseTo(Math.max(0, known.divs - located), 6);
  });
});

describe('the odds of an attack', () => {
  it('are read inside the player\'s own band of odds for that target, and exactly once every defender is identified', () => {
    const g = opened();
    const c = frenchAt(g, SIGHT.full)[0];
    const target = g.regions[c.reg];
    const force = g.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind !== 'fort' && target.nb.includes(x.reg)).slice(0, 3);
    expect(force.length).toBeGreaterThan(0);
    const odds = assess(g, force, target).odds;
    const band = oddsBand(g, hostileUnits(g, target, 'GER'), odds, target.id, 'GER');
    expect(band.exact).toBe(false);
    const read = oddsAs(g, 'GER', odds, target);
    expect(read).toBeGreaterThanOrEqual(band.lo - 1e-9);
    expect(read).toBeLessThanOrEqual(band.hi + 1e-9);
    identify(g, hostileUnits(g, target, 'GER'), 'GER');
    expect(oddsAs(g, 'GER', odds, target)).toBe(odds);
    // The player's own country is never read this way.
    expect(oddsAs(g, 'FRA', 1.3, target)).toBe(1.3);
  });
});

describe('a landing', () => {
  /** A harbour of France's own country that Germany's side cannot see, with French field corps within the reckoning's reach. */
  const beach = (g: Game): Region => {
    const s = sightOf(g, 'GER');
    const r = g.regions.find((x) => x.ctrl === 'FRA' && x.owner === 'FRA' && !x.overseas && x.port && x.seas.length > 0 && s[x.id] === SIGHT.none && x.nb.every((j) => s[j] === SIGHT.none));
    expect(r).toBeTruthy();
    return r!;
  };
  const wave = (g: Game): Corps[] => g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind === 'inf').slice(0, 3);

  it('off, the test of strength is the one it was: no eye, and the same reckoning to the last figure', () => {
    const g = opened(false);
    const at = beach(g);
    expect(STRENGTH).toBeTruthy();
    expect(staffEye(g, 'GER', characterOf(g, 'GER'))).toBeNull();
    expect(JSON.stringify(reckon(g, 'GER', at, wave(g), 0, undefined, undefined, undefined, null))).toBe(JSON.stringify(reckon(g, 'GER', at, wave(g))));
  });

  it('on, a staff reckons a beach it cannot see from what it reckons to stand there, and the defender\'s secrets stay his', () => {
    const g = opened();
    const at = beach(g), w = wave(g);
    const read = (): string => { const R = reckon(g, 'GER', at, w, 0, undefined, undefined, undefined, eyeOf(g, 'GER'))!; return `${R.theirs.toFixed(6)}:${R.divs.theirs.toFixed(6)}:${R.chance.toFixed(6)}`; };
    const fogged = read();
    const truth = reckon(g, 'GER', at, w)!;
    // It does not take an unseen coast to be empty: France's army out of sight is reckoned to stand somewhere.
    expect(reckon(g, 'GER', at, w, 0, undefined, undefined, undefined, eyeOf(g, 'GER'))!.theirs).toBeGreaterThan(0);
    // Tanks and veterans out of its sight change the truth and not what it reckons.
    const hidden = frenchAt(g, SIGHT.none);
    expect(hidden.length).toBeGreaterThan(0);
    for (const c of hidden) { c.kind = 'arm'; c.xp = 1; c.org = 1; }
    expect(read()).toBe(fogged);
    expect(reckon(g, 'GER', at, w)!.theirs).toBeGreaterThan(truth.theirs);
    // Its own side's corps it knows as they are: the force counts the same either way.
    expect(reckon(g, 'GER', at, w, 0, undefined, undefined, undefined, eyeOf(g, 'GER'))!.force).toBe(reckon(g, 'GER', at, w)!.force);
  });

  it('an army it has in sight is counted as it knows it: the corps its side identified at their own figures', () => {
    const g = opened();
    const c = frenchAt(g, SIGHT.full)[0];
    const at = g.regions[c.reg];
    const eye = (): ReturnType<typeof eyeOf> => eyeOf(g, 'GER');
    const before = reckon(g, 'GER', at, [], 0, undefined, undefined, undefined, eye())!;
    // Every French corps in Germany's full sight is identified: the staff's figures for them are then the true ones.
    for (const x of frenchAt(g, SIGHT.full)) staffIdentified(g, [x], 'GER');
    const after = reckon(g, 'GER', at, [], 0, undefined, undefined, undefined, eye())!;
    expect(after.corps).toBeGreaterThan(0);
    expect(after.theirs).not.toBe(before.theirs);
  });

  it('what it cannot see it places by what every newspaper prints: at home and on the fronts before the colonies', () => {
    const U = STAFF_FOG.unseen;
    expect(U.home).toBeGreaterThan(U.far);
    expect(U.capital).toBeGreaterThan(U.front);
    const g = opened();
    const eye = eyeOf(g, 'GER');
    const spread = unseenSpread(g, eye, 'UK');
    const plain = (overseas: boolean): number[] => [...spread].filter(([id]) => { const r = g.regions[id]; return r.owner === 'UK' && !!r.overseas === overseas && r.id !== g.nations.UK.capital; }).map(([, d]) => d);
    const home = plain(false), far = plain(true);
    expect(home.length).toBeGreaterThan(0);
    expect(far.length).toBeGreaterThan(0);
    // (A province near a front weighs more than either: take the least of each, which is one away from every front.)
    expect(Math.min(...home)).toBeGreaterThan(Math.min(...far));
    expect(Math.min(...home) / Math.min(...far)).toBeCloseTo(U.home / U.far, 6);
    expect(spread.get(g.nations.UK.capital) ?? 0).toBeGreaterThan(Math.max(...home.filter((d) => Math.abs(d - Math.min(...home)) < 1e-9)));
  });
});

describe('at sea', () => {
  /** Every sea where Germany's side would have this French fleet, put to sea there, known this well. */
  const hides = (g: Game, f: Fleet, known: 'none' | 'report'): number[] => {
    const was = { zone: f.zone, stance: f.stance }, out: number[] = [];
    f.stance = 'patrol';
    for (const z of g.seas) { f.zone = z.id; if (fleetFound(g, f, 'GER') === known) out.push(z.id); }
    f.zone = was.zone; f.stance = was.stance;
    return out;
  };
  /** A French fleet of surface ships put to sea where Germany's side knows it this well. */
  const french = (g: Game, known: 'none' | 'report'): Fleet => {
    for (const f of fleetsOf(g, 'FRA').filter((x) => surfaceShips(x) > 0)) for (const z of hides(g, f, known)) { f.zone = z; f.stance = 'patrol'; return f; }
    throw new Error(`no sea where Germany has a French fleet '${known}'`);
  };
  const orders = (g: Game): string => { navalAI(g, 'GER'); return fleetsOf(g, 'GER').map((f) => `${f.id}:${f.stance}:${f.zone}`).join('|'); };

  it('off, an admiral weighs every enemy fleet and every sea as it is', () => {
    const g = opened(false);
    french(g, 'none');
    for (const f of g.fleets) { expect(fleetReckoned(g, f, 'GER')).toBe(fleetPower(g, f)); expect(fleetSpotted(g, f, 'GER')).toBe(true); }
    for (const z of g.seas) expect(seaReckoned(g, z.id, 'GER')).toEqual(seaSide(g, z.id, 'GER', true));
  });

  it('a fleet nobody has found is not there as far as he knows, and moves none of his ships', () => {
    const g = opened();
    const f = french(g, 'none');
    expect(fleetSpotted(g, f, 'GER')).toBe(false);
    expect(fleetReckoned(g, f, 'GER')).toBe(0);
    expect(seaReckoned(g, f.zone, 'GER').ships).toBeLessThan(seaSide(g, f.zone, 'GER', true).ships);
  });

  it('he sends no ship after a fleet nobody has found, where an admiral who sees the true map would', () => {
    // French destroyers alone in a sea beside the beat of the German Baltic fleet, which is tied to no station here.
    const at = (on: boolean, z: number | null): Game => {
      const g = opened(on);
      for (const f of fleetsOf(g, 'GER')) f.tied = false;
      const f = fleetsOf(g, 'FRA').find((x) => surfaceShips(x) > 0)!;
      f.ships = { bb: 0, cv: 0, ca: 0, dd: z === null ? 0 : 12, ss: 0 };
      if (z !== null) { f.zone = z; f.stance = 'patrol'; }
      return g;
    };
    const base = opened();
    const small = fleetsOf(base, 'FRA').find((x) => surfaceShips(x) > 0)!;
    small.ships = { bb: 0, cv: 0, ca: 0, dd: 12, ss: 0 };
    const beats = new Set(fleetsOf(base, 'GER').filter((f) => f.duty === 'patrol').flatMap((f) => base.seas[f.station].adj));
    const seas = hides(base, small, 'none').filter((z) => beats.has(z));
    const drawn = seas.filter((z) => orders(at(false, z)) !== orders(at(false, null)));
    expect(drawn.length).toBeGreaterThan(0);
    const quiet = orders(at(true, null));
    for (const z of drawn) expect(orders(at(true, z))).toBe(quiet);
  });

  it('a fleet he has only a report of he takes for what the player\'s word for it says, however strong or worn it is', () => {
    const g = opened();
    const f = french(g, 'report');
    f.ships = { bb: 0, cv: 0, ca: 2, dd: 8, ss: 0 };
    const small = fleetReckoned(g, f, 'GER');
    expect(small).toBeGreaterThan(0);
    // The same word for up to 'a small fleet', and neither its readiness nor its admiral shows.
    const ready = f.ready;
    f.ready = 0.3;
    expect(fleetReckoned(g, f, 'GER')).toBeCloseTo(small, 9);
    f.ready = ready;
    f.ships.dd = SIZE_SMALL - 2;
    expect(fleetFound(g, f, 'GER')).toBe('report');
    expect(fleetReckoned(g, f, 'GER') / small).toBeGreaterThan(0.8);
    expect(fleetReckoned(g, f, 'GER') / small).toBeLessThan(1.2);
    f.ships.dd = SIZE_SMALL + 10;
    expect(fleetReckoned(g, f, 'GER')).toBeGreaterThan(2 * small);
  });

  it('a fleet his side was in contact with this month he weighs as it is, and so does his ally', () => {
    const g = opened();
    const f = french(g, 'none');
    f.seen = { ...(f.seen ?? {}), GER: g.turn };
    expect(fleetReckoned(g, f, 'GER')).toBe(fleetPower(g, f));
    // The player's own country never reads through this, whoever gives its fleets their orders.
    const g2 = g.fleets.find((x) => x.nat === 'GER' && atSea(x) && surfaceShips(x) > 0) ?? g.fleets.find((x) => x.nat === 'GER')!;
    expect(fleetReckoned(g, g2, 'FRA')).toBe(fleetPower(g, g2));
  });
});
