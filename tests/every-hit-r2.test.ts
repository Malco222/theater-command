// Every bomber counts against ships (release 2, src/campaign/everyhit.ts; the air battle tester, 26 December 2026). A
// strike at sea could sink no more than 35 % of the ships it found: a ship alone got away two times in three from any
// number of bombers, and over a carrier with four destroyers 190 bombers sank her less often than 60. On, each class has
// its own limit. Off, every figure is what it was.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { flyKinds, airTicket, raidGroups } from '../src/battle/air/ticket';
import { planRaid } from '../src/campaign/airwar';
import { shipHitsBy, type ShipLaw } from '../src/campaign/air';
import { setBerths } from '../src/campaign/berths';
import { syncWings } from '../src/campaign/carriers';
import { EVERYHIT, everyHitOn, everyHitSet, setEveryHit } from '../src/campaign/everyhit';
import { createGame } from '../src/campaign/game';
import { zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, ShipClass } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as any).TC;
type Have = Partial<Record<ShipClass, number>>;
const law = (have: Have, on: boolean, spoil = 0, naval = 1): ShipLaw => ({
  harbour: false, naval, spoil, again: 1, found: 1, surprise: false, have: { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0, ...have }, fleets: [], ...(on ? { atSea: EVERYHIT.sea } : {}),
});

/** Britain at war with Germany: the Home Fleet with six carriers, and one German battleship alone in the open Atlantic. */
const SEA: string = (() => {
  const g = startOpen(createGame(3, 'UK'));
  for (let m = 0; m < 12; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) break;
    endHuman(g);
  }
  const home = g.fleets.find((f) => f.name === 'Home Fleet')!, foe = g.fleets.find((f) => f.name === 'Battle Fleet')!;
  home.ships.cv = 6;
  foe.ships = { bb: 1, cv: 0, ca: 0, dd: 0, ss: 0 };
  for (const f of [home, foe]) { f.zone = zoneOf(g, 'natl'); f.stance = 'patrol'; f.lane = undefined; }
  syncWings(g);
  return saveGame(g);
})();
const foeOf = (g: Game) => g.fleets.find((f) => f.name === 'Battle Fleet')!;
const chance = (g: Game): number => { const id = foeOf(g).id; return planRaid(g, 'fleet', id, raidGroups(g, 'fleet', id, 'UK'), 'UK').success; };

afterEach(() => { flyKinds([]); });

describe('the law of hits at sea', () => {
  const FLEETS: Have[] = [{ cv: 1 }, { bb: 1 }, { dd: 1 }, { ca: 2 }, { cv: 1, dd: 4 }, { bb: 2, dd: 4 }, { bb: 1, ca: 1, dd: 8 }, { cv: 4, bb: 2, ca: 3, dd: 12 }, { cv: 9, bb: 5, ca: 13, dd: 28 }];
  it('one bomber more never sinks less, of any class', () => {
    for (const have of FLEETS) {
      let was = shipHitsBy(law(have, true), 0);
      for (let n = 1; n <= 900; n += 3) {
        const now = shipHitsBy(law(have, true), n);
        for (const c of ['bb', 'cv', 'ca', 'dd'] as const) {
          expect(now.sunk[c], `${JSON.stringify(have)} ${n} ${c}`).toBeGreaterThanOrEqual(was.sunk[c] - 1e-12);
          expect(now.sunk[c]).toBeLessThanOrEqual((have[c] ?? 0) + 1e-12);
        }
        was = now;
      }
    }
    // As it was: over a carrier with four destroyers three times the bombers sank her half as often.
    const old = (n: number): number => shipHitsBy(law({ cv: 1, dd: 4 }, false, 0.3), n).sunk.cv;
    expect(old(60)).toBeGreaterThan(0.75);
    expect(old(190)).toBeLessThan(0.45);
  });

  it('a ship alone can be sunk; a small strike on a great fleet does what it did', () => {
    expect(shipHitsBy(law({ cv: 1 }, false), 190).sunk.cv).toBeCloseTo(0.35, 6);
    expect(shipHitsBy(law({ cv: 1 }, true), 190).sunk.cv).toBeGreaterThan(0.97);
    expect(shipHitsBy(law({ dd: 1 }, true), 190).sunk.dd).toBeCloseTo(0.6, 6);
    const big: Have = { cv: 4, bb: 2, ca: 3, dd: 12 }, a = shipHitsBy(law(big, false, 0.3), 60), b = shipHitsBy(law(big, true, 0.3), 60);
    for (const c of ['bb', 'cv', 'ca', 'dd'] as const) expect(Math.abs(a.sunk[c] - b.sunk[c])).toBeLessThan(0.01);
    expect(b.hits).toBe(a.hits);
  });

  it('stands closer to the record than before: the ships strikes of 1941 to 1945 sank', () => {
    const REAL: [string, Have, number, number, Have][] = [ // (what lay there, the bombers over it, what the crews are worth, what went down)
      ['Prince of Wales and Repulse', { bb: 2, dd: 4 }, 85, 0.6, { bb: 2 }], ['Cornwall and Dorsetshire', { ca: 2 }, 53, 1, { ca: 2 }], ['Hermes', { cv: 1, dd: 1 }, 80, 1, { cv: 1, dd: 1 }],
      ['Shoho', { cv: 1, ca: 4, dd: 1 }, 75, 1, { cv: 1 }], ['Musashi', { bb: 5, ca: 12, dd: 15 }, 180, 1, { bb: 1 }],
      ['Cape Engano', { cv: 4, bb: 2, ca: 3, dd: 8 }, 340, 1, { cv: 4, dd: 1 }], ['Yamato', { bb: 1, ca: 1, dd: 8 }, 260, 1, { bb: 1, ca: 1, dd: 4 }],
    ];
    const worth = { bb: 150, cv: 150, ca: 40, dd: 10, ss: 10 };
    const off = (on: boolean): number => REAL.reduce((t, [, have, n, naval, real]) => { const x = shipHitsBy(law(have, on, 0, naval), n).sunk; return t + (['bb', 'cv', 'ca', 'dd'] as const).reduce((q, c) => q + Math.abs(x[c] - (real[c] ?? 0)) * worth[c], 0); }, 0);
    expect(off(true)).toBeLessThan(0.75 * off(false));
    const y = shipHitsBy(law({ bb: 1, ca: 1, dd: 8 }, true), 260).sunk, e = shipHitsBy(law({ cv: 4, bb: 2, ca: 3, dd: 8 }, true), 340).sunk;
    expect(y.bb).toBeGreaterThan(0.85);
    expect(e.cv).toBeGreaterThan(3.5);
  });
});

describe('in the campaign', () => {
  it("off, nothing is read and the save is what it was; on, the raid card's chance over a battleship alone rises", () => {
    const g = loadGame(SEA)!, was = chance(g), before = saveGame(g);
    expect(everyHitSet(g)).toBe(false);
    expect(setEveryHit(g, true)).toBe(true);
    expect(everyHitOn(g)).toBe(true);
    const now = chance(g);
    expect(was).toBeLessThan(0.4);
    expect(now).toBeGreaterThan(was + 0.3);
    setEveryHit(g, false);
    expect(chance(g)).toBe(was);
    expect(saveGame(g)).toBe(before);
  });

  it('the battle the player flies has the same law, and a harbor keeps its own with the first ship of a class at risk', () => {
    const g = loadGame(SEA)!, foe = foeOf(g);
    flyKinds(['fleet', 'harbour']);
    const look = (kind: 'fleet' | 'harbour', target: number) => airTicket(g, kind, target, raidGroups(g, kind, target, 'UK'), 'UK').ticket!.place.ships!.law;
    expect(look('fleet', foe.id)).not.toHaveProperty('atSea');
    setEveryHit(g, true);
    expect(look('fleet', foe.id).atSea).toEqual(EVERYHIT.sea);
    foe.stance = 'port'; foe.zone = -1 as never; foe.ships = { bb: 0, cv: 0, ca: 0, dd: 1, ss: 0 };
    for (const f of g.fleets) if (f !== foe && f.base === foe.base) f.stance = 'patrol';
    setBerths(g, true);
    const alone = look('harbour', foe.base);
    expect(alone).not.toHaveProperty('atSea');
    expect(alone.berths!.alone).toEqual(EVERYHIT.harbour.alone);
    const even = { ...alone, have: { bb: 0, cv: 0, ca: 0, dd: 1, ss: 0 }, berths: { ...alone.berths!, luck: { bb: 1, cv: 1, ca: 1, dd: 1, ss: 1 } } };
    expect(shipHitsBy(even, 5000).sunk.dd).toBeCloseTo(0.75, 2);
    expect(shipHitsBy({ ...even, berths: { ...even.berths, alone: undefined } }, 5000).sunk.dd).toBeCloseTo(0.4, 2);
    // Many of a class: the harbor's own share of them is the limit, as before.
    const many = { ...even, have: { bb: 0, cv: 0, ca: 0, dd: 30, ss: 0 } };
    expect(shipHitsBy(many, 400).sunk.dd).toBe(shipHitsBy({ ...many, berths: { ...many.berths, alone: undefined } }, 400).sunk.dd);
  });
});

describe('the switch', () => {
  it('act everyhitrule:on and :off in any month, in plain words, and the ship list turns it on for a new war', () => {
    TC.load(SEA);
    const before = TC.save().text;
    expect(TC.view().everyhit).toBe(false);
    expect(TC.act('everyhitrule:on')).toMatchObject({ ok: true, note: EVERYHIT.says.on });
    expect(TC.view().everyhit).toBe(true);
    expect(TC.act('everyhitrule:off')).toMatchObject({ ok: true, note: EVERYHIT.says.off });
    expect(TC.save().text).toBe(before);
    TC.r2Ship(['everyhitrule']);
    expect(TC.view().everyhit).toBe(true);
    for (const note of [EVERYHIT.says.on, EVERYHIT.says.off]) expect(note).not.toMatch(/everyhit|\bflag|undefined|NaN|\u2014|harbour/);
  });

  it("the Options row, the picture's field and the ship list name the same switch", () => {
    const src = (p: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string;
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("everyhit"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("everyhitrule"\), (true|false), TEXT\("Every bomber counts/);
    expect(pc).toContain('Add(TEXT("everyhitrule"), TEXT("Every bomber counts against ships")');
    expect(pc).toContain('Now.bEveryHit ? TEXT("ON") : TEXT("OFF"), Now.bEveryHit);');
    expect(pc).toContain('Id == TEXT("everyhitrule") ? Now.bEveryHit');
    expect(pc).toContain('|| Id == TEXT("everyhitrule")');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("everyhit"), Out.bEveryHit)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bEveryHit = false;');
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("everyhitrule"), TEXT("sea") }');
  });
});
