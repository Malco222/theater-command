// Squeezing occupied land (release 2, squeeze.ts; Brian, 22 December 2026 02:54Z, "go"): more money, supplies and oil
// from an occupied province now, against the people's anger: a share of all it gives, partisans on the roads and at the
// railways, and help for the army that comes to free them. The same for every country. Behind its own switch.
import { describe, expect, it } from 'vitest';
import { partisansAt } from '../src/campaign/columns';
import { BUDGET, PRODUCTION, provinceYield } from '../src/campaign/economy';
import { assess, createGame } from '../src/campaign/game';
import { fieldYield } from '../src/campaign/resources';
import { railCut } from '../src/campaign/rails';
import { loadGame, saveGame } from '../src/campaign/save';
import {
  SQUEEZE, aiSqueeze, angerOf, angerWord, betterFed, easeLand, hardness, occupiedLand, occupiedRow, occupies, offTheLand, peopleHelp, setSqueeze, squeezeAll, squeezeLand, squeezeMonth, squeezed, strikeChance,
  whyNotSqueeze,
} from '../src/campaign/squeeze';
import { startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** A war with Warsaw in German hands for a year, and no troops in it. */
function held(seed = 4): { g: Game; r: Region } {
  const g = startOpen(createGame(seed, null));
  setSqueeze(g, true);
  const r = g.regions.find((x) => x.owner === 'POL' && x.fac > 0 && x.ctrl === 'POL')!;
  r.units = []; r.ctrl = 'GER'; r.since = 1; g.turn = 13;
  return { g, r };
}

describe('the switch', () => {
  it('off, nothing is taken and a war of computers is the war without it, to the byte', () => {
    const run = (touch: boolean): string => {
      const g = startOpen(createGame(7, null));
      if (touch) { setSqueeze(g, true); g.occ = { 3: { by: 'GER', since: 1, anger: 50 } }; setSqueeze(g, false); }
      while (g.turn < 6) runTurnAI(g);
      return saveGame(g);
    };
    expect(run(true)).toBe(run(false));
  });
  it('is kept in a saved war', () => {
    const { g, r } = held();
    squeezeLand(g, 'GER', r.id); squeezeMonth(g);
    const h = loadGame(saveGame(g))!;
    expect(h.occ).toEqual(g.occ);
    expect(angerOf(h, h.regions[r.id])).toBe(angerOf(g, r));
  });
});

describe('taking more', () => {
  it('is only for ground whose people are neither his own nor an ally\'s', () => {
    const { g, r } = held();
    expect(whyNotSqueeze(g, 'GER', r.id)).toBeNull();
    expect(whyNotSqueeze(g, 'GER', g.nations.GER.capital)).toMatch(/are your own/);
    expect(whyNotSqueeze(g, 'UK', r.id)).toMatch(/do not hold/);
    r.ctrl = 'UK';
    expect(occupies(g, 'UK', r)).toBe(false);
  });
  it('gives more money, oil and food now', () => {
    const { g, r } = held();
    expect(PRODUCTION.occupiedIncome).toBe(BUDGET.occupied); // occupiedRow reads both by the one share
    const before = provinceYield(g, r).total, row = occupiedRow(g, r);
    expect(squeezeLand(g, 'GER', r.id)).toBeNull();
    const now = provinceYield(g, r).total;
    expect(now / before).toBeCloseTo((BUDGET.occupied + SQUEEZE.money) / BUDGET.occupied);
    expect(row.other).toBeCloseTo(now);
    expect(occupiedRow(g, r).other).toBeCloseTo(before);
    const well = g.regions.find((x) => x.oil && x.owner === 'ROM')!;
    well.units = []; well.ctrl = 'GER';
    const oil = fieldYield(g, well);
    squeezeLand(g, 'GER', well.id);
    expect(fieldYield(g, well)).toBeGreaterThan(oil);
  });
  it('feeds the troops there when their columns are caught, and them alone', () => {
    const { g, r } = held();
    const c = g.corps.find((x) => x.nat === 'GER' && !x.dead)!, d = g.corps.find((x) => x.nat === 'GER' && x !== c && !x.dead)!;
    g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
    c.reg = r.id; r.units = [c];
    expect(offTheLand(g, c, 0.5)).toBe(0.5);
    squeezeLand(g, 'GER', r.id);
    expect(offTheLand(g, c, 0.5)).toBeCloseTo(1 - 0.5 * (1 - SQUEEZE.column));
    expect(betterFed(g, c)).toBeCloseTo(1 + SQUEEZE.rest);
    expect(offTheLand(g, d, 0.5)).toBe(0.5);
    expect(betterFed(g, d)).toBe(1);
  });
});

describe('the anger', () => {
  it('grows while more is taken, eats into what comes in, and lasts after the order is lifted', () => {
    const { g, r } = held();
    const bare = provinceYield(g, r).total;
    squeezeLand(g, 'GER', r.id);
    const first = provinceYield(g, r).total;
    for (let k = 0; k < 8; k++) { squeezeMonth(g); g.turn++; }
    expect(angerOf(g, r)).toBeGreaterThan(SQUEEZE.from);
    expect(angerWord(angerOf(g, r))).toBe('ANGRY');
    expect(provinceYield(g, r).total).toBeLessThan(first);
    expect(easeLand(g, 'GER', r.id)).toBeNull();
    expect(squeezed(g, r)).toBe(false);
    expect(provinceYield(g, r).total).toBeLessThan(bare); // the loan is paid back
    const was = angerOf(g, r);
    for (let k = 0; k < Math.ceil(was / SQUEEZE.ease); k++) { squeezeMonth(g); g.turn++; }
    expect(g.occ).toBeUndefined();
  });
  it('a few months of it pay and two years cost more than they bring', () => {
    // Summed over the province's money alone, the months of anger afterwards counted in.
    const sum = (months: number): number => {
      const { g, r } = held();
      const bare = provinceYield(g, r).total;
      let t = 0;
      squeezeLand(g, 'GER', r.id);
      for (let k = 0; k < 90; k++) {
        if (k === months) easeLand(g, 'GER', r.id);
        t += provinceYield(g, r).total / bare - 1;
        r.units = []; for (const key of Object.keys(g.flags)) if (/^(ruin|rail)/.test(key)) delete g.flags[key];
        squeezeMonth(g); g.turn++;
      }
      return t;
    };
    expect(sum(5)).toBeGreaterThan(0.5);
    expect(sum(24)).toBeLessThan(0);
  });
  it('feeds the partisans on the roads and at the railway, less where a garrison stands', () => {
    const { g, r } = held();
    const calm = partisansAt(g, 'GER', r.id);
    squeezeLand(g, 'GER', r.id);
    g.occ![r.id].anger = 90;
    expect(partisansAt(g, 'GER', r.id)).toBeGreaterThan(calm);
    const open = strikeChance(g, r);
    expect(open).toBeCloseTo(SQUEEZE.strike * 0.9);
    const c = g.corps.find((x) => x.nat === 'GER' && !x.dead)!;
    r.units = [c];
    expect(strikeChance(g, r)).toBeLessThan(open);
    r.units = [];
    let hits = 0;
    for (let k = 0; k < 12; k++) { squeezeMonth(g); g.turn++; if (railCut(g, r.id)) { hits++; break; } }
    expect(hits).toBe(1);
    g.occ![r.id].anger = 30;
    expect(strikeChance(g, r)).toBe(0);
  });
  it('helps the army that comes to free them, and is gone with the occupier', () => {
    const { g, r } = held();
    squeezeLand(g, 'GER', r.id);
    g.occ![r.id].anger = 100;
    expect(peopleHelp(g, 'POL', r)).toBeCloseTo(1 + SQUEEZE.help);
    expect(peopleHelp(g, 'GER', r)).toBe(1);
    const c = g.corps.find((x) => x.nat === 'POL' && !x.dead)!;
    const a = assess(g, [c], r);
    expect(a.lines.find((l) => l.label === 'The people')?.effect).toBe('Attack up 10%');
    r.ctrl = 'POL';
    expect(angerOf(g, r)).toBe(0);
    squeezeMonth(g);
    expect(g.occ).toBeUndefined();
  });
});

describe('the whole of it at once', () => {
  it('squeezes and eases every occupied province with one order', () => {
    const { g } = held();
    for (const r of g.regions.filter((x) => x.owner === 'POL')) r.ctrl = 'GER';
    const land = occupiedLand(g, 'GER');
    expect(land.length).toBeGreaterThan(3);
    expect(squeezeAll(g, 'GER', true)).toBe(land.length);
    expect(squeezeAll(g, 'GER', false)).toBe(land.length);
    expect(g.occ).toBeUndefined(); // lifted the same month: no harm done
  });
});

describe('the computer countries', () => {
  it('squeeze by the same rules, each as hard as this war made it', () => {
    const a = startOpen(createGame(3, null)), b = startOpen(createGame(9, null));
    expect(hardness(a, 'GER')).not.toBe(hardness(b, 'GER'));
    for (const g of [a, b]) for (const n of ['GER', 'SOV', 'JPN']) { expect(hardness(g, n)).toBeGreaterThanOrEqual(SQUEEZE.ai.least); expect(hardness(g, n)).toBeLessThanOrEqual(SQUEEZE.ai.most); }
  });
  it('take more when they are short and ease off when the anger has grown too great', () => {
    const { g } = held();
    for (const r of g.regions.filter((x) => x.owner === 'POL')) { r.ctrl = 'GER'; r.since = 1; }
    g.nations.GER.pp = 0;
    let most = 0;
    for (let k = 0; k < 14; k++) { aiSqueeze(g, 'GER'); most = Math.max(most, occupiedLand(g, 'GER').filter((r) => squeezed(g, r)).length); squeezeMonth(g); g.turn++; }
    expect(most).toBeGreaterThan(0);
    const stop = SQUEEZE.ai.stop + SQUEEZE.ai.span * hardness(g, 'GER') + SQUEEZE.month;
    for (const o of Object.values(g.occ ?? {})) expect(o.anger).toBeLessThanOrEqual(stop);
  });
  it('take nothing more along the roads of their own supply columns', () => {
    const { g } = held();
    for (const r of g.regions.filter((x) => x.owner === 'POL')) { r.ctrl = 'GER'; r.since = 1; }
    g.nations.GER.pp = 0;
    const land = occupiedLand(g, 'GER'), road = land.slice(0, 3).map((r) => r.id);
    expect(land.length).toBeGreaterThan(3);
    g.columns = { GER: [{ path: road, divs: 3, lorries: 300, lost: 0, share: 1, hits: [] }] };
    expect(squeezeLand(g, 'GER', road[0])).toBeNull(); // (one ordered before the lorries came that way is lifted)
    for (let k = 0; k < 14; k++) { aiSqueeze(g, 'GER'); for (const id of road) expect(squeezed(g, g.regions[id])).toBe(false); squeezeMonth(g); g.turn++; }
    expect(Object.keys(g.occ ?? {}).length).toBeGreaterThan(0);
  });
  it('leave the player\'s own land to the player', () => {
    const { g, r } = held();
    g.human = 'GER'; g.nations.GER.pp = 0;
    for (let k = 0; k < 6; k++) { aiSqueeze(g, 'GER'); g.turn++; }
    expect(squeezed(g, r)).toBe(false);
  });
});
