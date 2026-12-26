// The same figure on every page that shows it (the reading of 82 saved wars, 26 December 2026): MONEY and TOWNS TO BUILD
// UP named different towns as the quickest to earn, what came in less what the forces cost was one off from what was
// left, and where a border watch takes its share of the income a town's gain was told too high.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { ledger } from '../src/campaign/economy';
import { loadGame, saveGame } from '../src/campaign/save';
import { townBooks, townGain } from '../src/campaign/townworth';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: any[]) => any>;
const TC = (globalThis as unknown as { TC: Any }).TC;
const EARNS = ['market', 'farm', 'hall'];
const france = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/capitalcard-fra-jun1940.save.json', import.meta.url), 'utf8') as string;

describe('the same figures on every page', () => {
  it('what comes in, less what the forces cost, is what is left, on the plate and on the MONEY page, whatever is behind the point', () => {
    const wars = [() => TC.load(france), ...['GER', 'UK', 'SOV', 'ITA', 'SWE', 'HUN', 'ROM', 'BEL'].map((human) => () => TC.start({ human, seed: 7, view: 'grand' }))];
    for (const open of wars) {
      open();
      const plate = TC.view().treasury, book = TC.ledger();
      expect(plate.gross - plate.upkeep).toBe(plate.net);
      expect(book.gross - book.upkeepTotal).toBe(book.net);
      expect([plate.gross, plate.upkeep, plate.net]).toEqual([book.gross, book.upkeepTotal, book.net]);
    }
  });

  it("MONEY's quickest ways to earn are those that stand first on TOWNS TO BUILD UP", () => {
    TC.load(france);
    const ways = TC.ledger().ways.filter((w: any) => EARNS.includes(w.line));
    const rows = TC.page('towns').sections[0].rows.filter((r: any) => /^(Commerce|Farming|Administration): /.test(r.title));
    const months = (said: string): number => Number(/^(?:Pays back in )?(\d+) months\b/.exec(said)?.[1]);
    expect(rows.length).toBeGreaterThan(0);
    expect(rows[0].title).toContain(ways[0].town);
    expect(months(ways[0].back)).toBe(months(rows[0].lines.find((l: string) => l.startsWith('Pays back in ')) ?? ''));
    expect(ways.map((w: any) => w.cost / w.gain)).toEqual(ways.map((w: any) => w.cost / w.gain).sort((a: number, b: number) => a - b));
  });

  it('a country that pays a border watch from its income is told what a building leaves it, as its ledger would show it', () => {
    TC.start({ human: 'SWE', seed: 7, view: 'grand' });
    const g = loadGame(TC.save().text)!;
    g.flags.borderwatch = 1;
    g.flags['watch:SWE'] = 1;
    const before = ledger(g, 'SWE'), books = townBooks(g, 'SWE'), home = g.nations.SWE.capital;
    expect(before.upkeep.find((l) => l.key === 'watch')!.amount).toBeGreaterThan(0);
    const told = townGain(g, 'SWE', books, g.regions[home], 'market');
    g.flags['cv:any'] = 1;
    g.flags[`cv:market:${home}`] = (g.flags[`cv:market:${home}`] ?? 0) + 1;
    // (the watch's own bill is counted to the hundredth of a point, a unit of the player's money)
    expect(Math.abs(ledger(g, 'SWE').net - before.net - told)).toBeLessThan(0.011);
    expect(told).toBeGreaterThan(0.1);
    TC.load(saveGame(g));
  });
});
