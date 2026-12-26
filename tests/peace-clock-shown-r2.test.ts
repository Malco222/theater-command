// The peace clock counts the month the player is shown (the Pacific playtest of December 2026, America, November 1944
// to January 1945: "It cannot come at you by sea: Yes. It cannot come at you by land: Yes. It has lost more ground to
// you than it has taken from you: Yes. 0 of 6 months." three months running). The count was taken as the months
// turned, before the countries that move ahead of the player had moved: one of them undid for a moment what the count
// needs, the count was struck in silence, and by the player's turn all three read Yes again. The campaign now leaves
// the month to be counted as the player's own month opens (turn.ts beginHuman, last of all), from the readings his
// PEACE TALKS page shows him. Here: the month waits and is counted once; a reading that fails as the months turn and
// holds again by his turn no longer strikes the count; one that holds as the months turn and fails by his turn does,
// and withdraws an offer with its news; a save keeps the month that waits; and a round played through the campaign's
// own doors counts one month.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { capture, createGame, removeCorps } from '../src/campaign/game';
import { parleyCard, parleyMonth, parleyMonths, parleyOffer, parleyOpening, parleyRead, setParley } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

/** Five of the eight cities worth holding that China still has on the first day, its capital apart. */
const INLAND = ['Changsha', 'Kweilin', 'Foochow', 'Sian', 'Kunming'];
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
/** As the months turn in the campaign: the calendar moves on and the month is left to be counted. */
const turns = (g: Game): void => { g.turn++; parleyMonth(g, true); };
/** A whole month with nothing else moving: the months turn, and his own month opens. */
const months = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { turns(g); parleyOpening(g); } };

let japan = '';
beforeAll(() => {
  // A seated Japan on the whole world, Peace by asking on, China losing: the war read once (so what Japan held before
  // the campaign stays out of the count), China's armies worn down, five inland cities fallen since.
  const g = startOpen(createGame(17, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  parleyMonth(g);
  for (const c of g.corps) if (c.nat === 'CHN' && !c.dead) c.str = 0.3;
  take(g, INLAND, 'JAP');
  expect(parleyRead(g, 'JAP', 'CHN').all).toBe(true);
  japan = saveGame(g);
}, 600_000);

describe('the month is counted as the player\'s own month opens', () => {
  it('as the months turn the month waits; his opening counts it once, and a second opening counts nothing', () => {
    const g = loadGame(japan)!;
    const n0 = parleyMonths(g, 'CHN');
    turns(g);
    expect(parleyMonths(g, 'CHN')).toBe(n0);
    parleyOpening(g);
    expect(parleyMonths(g, 'CHN')).toBe(n0 + 1);
    parleyOpening(g);
    expect(parleyMonths(g, 'CHN')).toBe(n0 + 1);
    // (Called by itself, as every older test calls it, the month is counted on the spot.)
    g.turn++;
    parleyMonth(g);
    expect(parleyMonths(g, 'CHN')).toBe(n0 + 2);
    parleyOpening(g);
    expect(parleyMonths(g, 'CHN')).toBe(n0 + 2);
  });

  it('a reading that fails as the months turn and holds again by his turn no longer strikes the count', () => {
    const g = loadGame(japan)!;
    months(g, 2);
    const n = parleyMonths(g, 'CHN');
    expect(n).toBeGreaterThanOrEqual(2);
    // China takes two of the cities back in its own month: as the months turn, it has not lost enough.
    take(g, INLAND.slice(0, 2), 'CHN');
    expect(parleyRead(g, 'JAP', 'CHN').ground).toBe(false);
    turns(g);
    expect(parleyMonths(g, 'CHN')).toBe(n);
    // An army of his side's retakes them before his turn: his page reads three Yes, and the month counts.
    take(g, INLAND.slice(0, 2), 'JAP');
    expect(parleyRead(g, 'JAP', 'CHN').all).toBe(true);
    parleyOpening(g);
    expect(parleyMonths(g, 'CHN')).toBe(n + 1);
    expect(parleyCard(g, 'CHN')!.rows.every((r) => r.met)).toBe(true);
  });

  it('a reading that holds as the months turn and fails by his turn strikes it, where he can see the No; an offer goes with it, and the news says why', () => {
    const g = loadGame(japan)!;
    months(g, 6);
    expect(parleyOffer(g, 'CHN')).toBe(true);
    turns(g);
    expect(parleyOffer(g, 'CHN')).toBe(true);
    take(g, INLAND.slice(0, 2), 'CHN');
    const h = g.headlines.length;
    parleyOpening(g);
    expect(parleyMonths(g, 'CHN')).toBe(0);
    expect(parleyOffer(g, 'CHN')).toBe(false);
    expect(parleyCard(g, 'CHN')!.rows.map((r) => r.met)).toEqual([true, true, false]);
    expect(g.headlines.slice(h).map((x) => x.text).join(' ')).toMatch(/China withdraws/);
  });

  it('a save taken between the two keeps the month that waits', () => {
    const g = loadGame(japan)!;
    const n0 = parleyMonths(g, 'CHN');
    turns(g);
    const h = loadGame(saveGame(g))!;
    parleyOpening(h);
    expect(parleyMonths(h, 'CHN')).toBe(n0 + 1);
    // And a save at his own turn has none: nothing is counted twice.
    const k = loadGame(saveGame(h))!;
    parleyOpening(k);
    expect(parleyMonths(k, 'CHN')).toBe(n0 + 1);
  });

  it('a round played through the campaign\'s own doors counts one month, at his opening', () => {
    const g = loadGame(japan)!;
    const n0 = parleyMonths(g, 'CHN');
    endHuman(g);
    for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
    // The months have turned and every other country has moved: nothing is counted until his month opens.
    expect(parleyMonths(g, 'CHN')).toBe(n0);
    beginHuman(g);
    // Counted from what his page now reads: one month more where all three hold there, none where one does not.
    expect(parleyMonths(g, 'CHN')).toBe(parleyRead(g, 'JAP', 'CHN').all ? n0 + 1 : 0);
  }, 600_000);
});
