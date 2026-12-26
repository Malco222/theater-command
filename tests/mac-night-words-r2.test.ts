// Release 2: two finds of the Mac's night of 24 December 2026 (the pictures of the update of 23 December).
// 1. November 1941's weather page said that nothing flies over Russia, and November's own card had German bombers over
//    Vladimir and Gorky, led by "AIR RAID, WEEK 1". They had flown as December opened, under December's sky.
// 2. The line over the middle of the map as a month opens ran to three lines, month after month, for a cabinet in doubt.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { skyOf, zoneOfRegion } from '../src/campaign/weather';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: any[]) => any>;
const TC = (globalThis as unknown as { TC: Any }).TC;
const saved = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel3-sov-dec1941.save.json', import.meta.url), 'utf8') as string;

describe("a raid of the new month's first days on the card of the month before", () => {
  let g: Game, turn = 0;
  let rows: { line: string; month?: string; report?: { type: string; id: number } }[] = [];
  beforeAll(() => {
    TC.load(saved);
    const mark = monthMark(loadGame(TC.save().text) as Game, 'SOV');
    turn = mark.turn;
    TC.endMonth();
    g = loadGame(TC.save().text) as Game;
    // (the books keep only the newest reports: what is new since the mark is what carries its month or the next)
    const since = (book: { turn: number }[]): number => { const i = book.findIndex((x) => x.turn >= turn); return i < 0 ? book.length : i; };
    rows = monthCard(g, { ...mark, r: since(g.reports), s: since(g.seaReports), a: since(g.airReports), shore: since(g.shoreReports) }, 'SOV', { whole: true }).rows as never; // (whole: as the 3D game asks for it)
  });

  it('says when it came where the sky was closed all the month he played, and nowhere else', () => {
    const raids = rows.filter((r) => r.report?.type === 'air').map((r) => ({ r, a: g.airReports.find((x) => x.id === r.report!.id)! }));
    expect(raids.length).toBeGreaterThan(5);
    let said = 0, open = 0;
    for (const { r, a } of raids) {
      const closed = a.region >= 0 && skyOf(g, zoneOfRegion(g, a.region), turn) === 'closed';
      expect(/ as January opened\.( |$)/.test(r.line)).toBe(closed);
      expect(r.month).toBe(a.turn === turn ? undefined : 'January');
      if (closed) said++; else open++;
    }
    expect(said).toBeGreaterThan(0);
    expect(open).toBeGreaterThan(0);
  });

  it('nothing on the card has bombers over a place whose sky was closed, dated in that month', () => {
    for (const a of g.airReports) if (a.turn === turn && a.region >= 0) expect(skyOf(g, zoneOfRegion(g, a.region), turn)).not.toBe('closed');
  });
});

describe('a cabinet in doubt as the month opens', () => {
  it('is one line on the map; what it holds back stands on its own page', () => {
    const g = loadGame(saved) as Game;
    g.nations.SOV.gov!.trust = 30;
    TC.load(saveGame(g));
    const line = (TC.view().alerts as string[]).find((a) => a.startsWith('The cabinet doubts you'))!;
    expect(line).toBe('The cabinet doubts you and holds back part of your income. Open DIPLOMACY, THE CABINET.');
    expect(line.length).toBeLessThan(100);
    expect(TC.page('cabinet').note).toMatch(/THE CABINET DOUBTS YOU\. It withholds 50% of the political capital .* 8% of the treasury's income/);
    // (The short page shows the first words of the note alone, and the price of the doubts waited behind a button, as the warning
    // that the cabinet is about to fall did: the screens' check, 26 December 2026.)
    const first = (): string => (TC.page as unknown as (id: string, region: number, short: boolean) => { note: string })('cabinet', -1, true).note;
    expect(first()).toMatch(/^THE CABINET DOUBTS YOU\. It withholds 50% /);
    g.nations.SOV.gov!.trust = 1;
    TC.load(saveGame(g));
    expect(first()).toMatch(/^The cabinet's trust is at \d+ or under: if it stays there|^The cabinet trusts you no longer, but your office is secure\. It withholds 50% /);
  });
});
