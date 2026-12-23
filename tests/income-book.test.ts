// The damaged towns list asks, for every town, what the country would earn were that town whole. The whole income used
// to be worked out again for each (a tenth of a second and more after every order, late in a war with many towns
// bombed). incomeBook keeps the provinces' pay apart instead, and has to give income's own answer to the last digit.
import { describe, expect, it } from 'vitest';
import { CIVIC, civicSum } from '../src/campaign/buildings';
import { damageKey, setDamage } from '../src/campaign/citydamage';
import { income, incomeBook } from '../src/campaign/economy';
import { createGame } from '../src/campaign/game';
import { damagedTowns, repairGain } from '../src/campaign/repairs';
import { startOpen } from '../src/campaign/staff';
import { setCityDamage, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

/** A grand war after so many staff turns, with town buildings in every third town of each country and two towns in three damaged. */
function war(seed: number, human: string | null, steps: number): Game {
  const g = startOpen(createGame(seed, human));
  setCityDamage(g, true);
  for (let i = 0; i < steps; i++) stepAI(g);
  g.flags['cv:any'] = 1;
  for (const r of g.regions) {
    if (r.id % 3 === 0) for (const l of CIVIC.lines) g.flags[`cv:${l.id}:${r.id}`] = 1 + ((r.id / 3) % 3);
    if (r.id % 3 !== 1) setDamage(g, r, 3 + ((r.id * 13) % 70) + 0.7);
  }
  return g;
}

const NATS = ['GER', 'UK', 'FRA', 'ITA', 'SOV', 'USA', 'SWE', 'ROM'];

describe('the income book', () => {
  it.each([[3, null, 0], [5, 'UK', 0], [7, null, 90]] as [number, string | null, number][])('answers for every damaged town as income does, to the last digit (seed %i, %s, %i staff turns)', (seed, human, steps) => {
    const g = war(seed, human, steps);
    let asked = 0;
    expect(civicSum(g, 'GER').commerce).toBeGreaterThan(0);
    expect(civicSum(g, 'GER').tax).toBeGreaterThan(0);
    for (const nat of NATS) {
      if (!g.nations[nat]?.alive) continue;
      const book = incomeBook(g, nat);
      expect(book.now).toBe(income(g, nat));
      for (const r of g.regions) {
        const was = g.flags[damageKey(r.id)];
        if (r.ctrl !== nat || was === undefined) continue;
        g.flags[damageKey(r.id)] = 0;
        expect(book.again([r])).toBe(income(g, nat));
        g.flags[damageKey(r.id)] = was;
        asked++;
      }
      // (Several towns at once, and the book is as good afterwards as before.)
      const two = g.regions.filter((r) => r.ctrl === nat && g.flags[damageKey(r.id)] !== undefined).slice(0, 2);
      const were = two.map((r) => g.flags[damageKey(r.id)]);
      for (const r of two) g.flags[damageKey(r.id)] = 0;
      expect(book.again(two)).toBe(income(g, nat));
      two.forEach((r, i) => { g.flags[damageKey(r.id)] = were[i]; });
      expect(book.again([])).toBe(income(g, nat));
    }
    expect(asked).toBeGreaterThan(40);
  });

  it('gives the list of damaged towns what each repair asked alone would bring, and leaves the war as it was', () => {
    const g = war(11, 'GER', 0);
    const flags = JSON.stringify(g.flags);
    for (const nat of ['GER', 'UK', 'SOV']) {
      const towns = damagedTowns(g, nat);
      expect(towns.length).toBeGreaterThan(3);
      expect(towns.some((t) => t.lost > 0)).toBe(true);
      for (const t of towns) expect(t.lost).toBe(repairGain(g, nat, [t.region]));
    }
    expect(JSON.stringify(g.flags)).toBe(flags);
  });
});
