// The war diary's month is the month card's month (the campaign playtest, 24 December 2026, find 11), through the rules'
// doorway the 3D game plays by. The card tells everything from the opening of the player's month to the opening of his
// next, the moves of the countries before him among it; the diary went by the calendar, so a German attack on Greece
// stood on August's card and in September's entry. And three sentences filled 192 quiet months of 196.
import { describe, expect, it } from 'vitest';
import { DIARY, diaryEntry, setDiary } from '../src/campaign/diary';
import { createGame, placeName } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { tag: string; place: string; region: number; figures: { label: string }[] }
interface Bridge {
  start(o: object): unknown;
  r2Ship(acts: string[]): unknown;
  save(): { text: string };
  endMonth(): { month: { lead: { region: number; report: number } | null; rows: Row[] } | null };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;
const war = (): Game => loadGame(TC.save().text)!;

describe('the diary and the month card tell the same month', () => {
  it('a battle on the card of a month is told in that month\'s entry, though the enemy moved before him', () => {
    // France from April 1940: Germany moves before her, so its attacks fall as the month turns, before hers opens.
    TC.start({ view: 'grand', human: 'FRA', from: 8, seed: 1 });
    TC.r2Ship(['diaryrule']);
    let early = 0;
    for (let k = 0; k < 5; k++) {
      const n0 = war().reports.length;
      const card = TC.endMonth().month;
      const g = war();
      if (!card || !g.human) break;
      const text = g.stories.diary![g.stories.diary!.length - 1].text;
      // His own corps' battles of the card's month, from its reports: what the two of them have to tell from.
      const his = g.reports.slice(n0).filter((r) => !r.yielded && [...r.attackers, ...r.defenders].some((u) => u.nat === 'FRA' && !u.guard));
      const onCard = new Set([card.lead?.region, ...card.rows.map((r) => r.region)]);
      for (const r of his) expect(onCard.has(r.region), r.regionName).toBe(true);
      if (his.length) expect(his.some((r) => text.includes(r.regionName) || text.includes(placeName(r.regionName))), text).toBe(true);
      early += his.filter((r) => r.turn === g.turn).length;
      const later = g.reports.slice(0, n0).filter((r) => !his.some((x) => x.region === r.region));
      if (his.length) for (const r of later) expect(text).not.toContain(` ${r.regionName}`);
    }
    expect(early).toBeGreaterThan(0);
  });
});

describe('the diary\'s first entry', () => {
  it('is September 1939, with the battles of the war\'s first days in it, and nothing is set down for August', () => {
    TC.start({ view: 'grand', human: 'POL', seed: 1 });
    TC.r2Ship(['diaryrule']);
    TC.endMonth(); // (the eve of the war; his first month opens on the German attack)
    const g = war();
    expect([g.turn, g.human]).toEqual([1, 'POL']);
    expect(g.stories.diary ?? []).toEqual([]);
    const his = g.reports.filter((r) => !r.yielded && r.defenders.some((u) => u.nat === 'POL' && !u.guard));
    expect(his.length).toBeGreaterThan(0);
    g.turn = 2;
    const entry = diaryEntry(g)!;
    expect(entry.startsWith('September 1939. ')).toBe(true);
    expect(his.some((r) => entry.includes(placeName(r.regionName))), entry).toBe(true);
  });
});

describe('the diary\'s quiet months', () => {
  it('no quiet sentence comes back within ten entries, and a month in which a country fell tells of it', () => {
    const g = startOpen(createGame(17, 'TUR'));
    setDiary(g, true);
    for (let m = 0; m < 14; m++) runTurnAI(g);
    const book = g.stories.diary!;
    expect(book.length).toBeGreaterThan(10);
    const quiet = book.map((e) => DIARY.quiet.find((q) => e.text.endsWith(q)) ?? null);
    quiet.forEach((q, i) => { if (q) expect(quiet.slice(Math.max(0, i - DIARY.quietGap), i), q).not.toContain(q); });
    // No country's fall is told in two entries.
    const gone = g.passings.filter((p) => p.kind === 'fell').map((p) => g.nations[p.nat].name);
    for (const n of gone) expect(book.filter((e) => e.text.includes(n)).length, n).toBeLessThan(2);
    // Poland's fall, the first of the war, is in the entry of the month his card tells it in.
    const poland = book.find((e) => e.text.includes('Poland'));
    expect(poland, JSON.stringify(book)).toBeDefined();
    const fell = g.passings.find((p) => p.nat === 'POL' && p.kind === 'fell')!;
    expect(poland!.t).toBe(g.order.indexOf(fell.by) < g.order.indexOf('TUR') && fell.turn > 1 ? fell.turn - 1 : fell.turn);
    expect(loadGame(saveGame(g))!.stories.diary).toEqual(book);
  });
});
