// A date lifts nobody across the sea (25 December 2026, from a war played by hand as America, the playtest's mend 4).
//
// As found: the Hawaiian Division, sent to Manila and besieged there at 69%, was gone one June with no word. The
// army's schedule makes the 24th and 25th Infantry Divisions out of it on Oahu (far-shores.json, tests/far-oahu), and
// took its men wherever it stood; the month's news said "2 new formations join your army ... at no cost to you". A
// computer's America lost the division the same way off Etorofu, the island it had just taken.
//
// Now a row of the formations list made from corps on the board takes men only from those of them that stand where it
// forms or on ground touching that by land. One that stands elsewhere is left whole. With none of them there the row
// waits and is asked again each month; the player is told once that it waits, and told what was made from what when
// it forms. With every corps at its place, as in every war before, nothing is read differently (tests/far-oahu).
//
// As the game ships: the offers rule is off (stage.ts OFFERS_STAGE), so the split is made by the schedule.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { createGame, removeCorps, startPhase } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Corps, Game } from '../src/campaign/types';

const HD = 'Hawaiian Division', D24 = '24th Infantry Division', D25 = '25th Infantry Division';
const G298 = '298th Infantry (Hawaii National Guard)';
const months = (g: Game, from: number, to: number): void => { for (let t = from; t <= to; t++) { g.turn = t; startPhase(g, 'USA'); } };
const named = (g: Game, name: string): Corps | undefined => g.corps.find((c) => c.nat === 'USA' && !c.dead && c.name === name);
const at = (g: Game, name: string): string | undefined => { const c = named(g, name); return c ? g.regions[c.reg].name : undefined; };
const waits = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('formwait:'));
// (What he is told of Oahu's rows: the two new lines, and the older line for new formations where it names one of the four.)
const told = (g: Game, from: number): string[] => g.headlines.filter((h) => h.turn >= from
  && (/reorganises|schedule would form/.test(h.text) || (/joins? your army/.test(h.text) && /Hawaiian|298th|24th Infantry|25th Infantry|Honolulu|Pearl Harbor/.test(h.text)))).map((h) => h.text);
/** A war to September 1941 with the division sent away by hand. */
const away = (human: string | null, to: string, who = [HD]): Game => {
  const g = startOpen(createGame(5, human));
  months(g, 2, 25);
  for (const nm of who) named(g, nm)!.reg = g.byName[to].id;
  return g;
};

describe('the ground: Oahu is two provinces that touch', () => {
  it('Honolulu is beside Pearl Harbor by land, Manila is not', () => {
    const g = startOpen(createGame(5, null));
    expect(g.byName['Pearl Harbor'].nb).toContain(g.byName.Honolulu.id);
    expect(g.byName['Pearl Harbor'].nb).not.toContain(g.byName.Manila.id);
  });
});

describe('with every corps at its place nothing is read differently', () => {
  it("a computer's America: the split of October 1941 as before, and no row waits", () => {
    const g = startOpen(createGame(5, null));
    months(g, 2, 26);
    expect([at(g, D25), at(g, D24), named(g, HD), named(g, G298)]).toEqual(['Honolulu', 'Pearl Harbor', undefined, undefined]);
    expect(waits(g)).toEqual([]);
  });

  it("a player's America is told what was made from what, and no longer that two formations joined at no cost", () => {
    const g = startOpen(createGame(5, 'USA'));
    months(g, 2, 26);
    expect([at(g, D25), at(g, D24), named(g, HD), named(g, G298)]).toEqual(['Honolulu', 'Pearl Harbor', undefined, undefined]);
    expect(told(g, 26)).toEqual([
      `Your army reorganises this month by its own schedule: the ${D25} at Honolulu and the ${D24} at Pearl Harbor are formed from the men of the ${G298} and ${HD}, which are stood down. No new men join.`]);
    expect(waits(g)).toEqual([]);
  });

  it('the division on the other half of the island is at its place', () => {
    const g = away('USA', 'Honolulu');
    months(g, 26, 26);
    expect([at(g, D25), at(g, D24), named(g, HD)]).toEqual(['Honolulu', 'Pearl Harbor', undefined]);
    expect(waits(g)).toEqual([]);
  });
});

describe('the Hawaiian Division at Manila in the month of the split', () => {
  for (const human of ['USA', null]) {
    it(`${human ? "a player's" : "a computer's"} America: it stays whole at Manila, the 25th is made of the 298th alone and the 24th waits`, () => {
      const g = away(human, 'Manila');
      const was = named(g, HD)!.str, guard = named(g, G298)!.str;
      months(g, 26, 26);
      expect(at(g, HD)).toBe('Manila');
      // (One month's fill may have come to it; nothing was taken.)
      expect(named(g, HD)!.str).toBeGreaterThanOrEqual(was);
      expect(named(g, D24)).toBeUndefined();
      expect(named(g, G298)).toBeUndefined();
      expect(at(g, D25)).toBe('Honolulu');
      expect(named(g, D25)!.str).toBeGreaterThanOrEqual(guard);
      expect(named(g, D25)!.str).toBeLessThan(guard + 0.06);
      expect(waits(g)).toHaveLength(1);
      expect(g.flags[waits(g)[0]]).toBe(26);
      if (human) expect(told(g, 26)).toEqual([
        `Your army's schedule would form the ${D24} at Pearl Harbor this month from the men of the ${HD}. It stands at Manila, so nobody is taken: the new formation waits until it is back at Pearl Harbor.`,
        `Your army reorganises this month by its own schedule: the ${D25} forms at Honolulu from the men of the ${G298}, which is stood down. No new men join.`]);
      else expect(told(g, 26)).toEqual([]);
    });
  }

  it('he is told once, the row is asked again each month, and a saved war keeps the wait', () => {
    const g = away('USA', 'Manila');
    months(g, 26, 29);
    expect(told(g, 27)).toEqual([]);
    expect([at(g, HD), named(g, D24)]).toEqual(['Manila', undefined]);
    const back = loadGame(saveGame(g))!;
    expect(waits(back)).toEqual(waits(g));
    months(back, 30, 31);
    expect([at(back, HD), named(back, D24)]).toEqual(['Manila', undefined]);
  });

  it('brought back to Oahu, the 24th forms from it that month: its share is taken, the rest keeps the old name, and he is told', () => {
    const g = away('USA', 'Manila');
    months(g, 26, 29);
    const hd = named(g, HD)!;
    hd.reg = g.byName.Honolulu.id;
    hd.str = 0.78;
    months(g, 30, 30);
    expect(at(g, D24)).toBe('Pearl Harbor');
    expect(waits(g)).toEqual([]);
    // (0.65 of it went to the 24th; one month's fill came to both after.)
    expect(named(g, D24)!.str).toBeGreaterThanOrEqual(0.65);
    expect(named(g, D24)!.str).toBeLessThan(0.71);
    expect(named(g, HD)!.str).toBeGreaterThanOrEqual(0.13 - 1e-9);
    expect(named(g, HD)!.str).toBeLessThan(0.2);
    expect(told(g, 30)).toEqual([
      `Your army reorganises this month by its own schedule: the ${D24} forms at Pearl Harbor from the men of the ${HD}, which keeps the rest. No new men join.`]);
    // And it is made once: the month after nothing more is taken.
    const left = named(g, HD)!.str;
    months(g, 31, 31);
    expect(named(g, HD)!.str).toBeGreaterThanOrEqual(left);
    expect(g.corps.filter((c) => c.nat === 'USA' && !c.dead && c.name === D24)).toHaveLength(1);
  });

  it('lost at Manila while its row waits, the 24th never comes and the wait ends', () => {
    const g = away(null, 'Manila');
    months(g, 26, 27);
    expect(waits(g)).toHaveLength(1);
    removeCorps(g, named(g, HD)!);
    months(g, 28, 28);
    expect(waits(g)).toEqual([]);
    expect(named(g, D24)).toBeUndefined();
  });

  it('with Oahu lost while its row waits, the wait ends and the division fights on under its own name', () => {
    const g = away(null, 'Manila');
    months(g, 26, 27);
    for (const nm of ['Pearl Harbor', 'Honolulu']) g.byName[nm].ctrl = 'JAP';
    months(g, 28, 28);
    expect(waits(g)).toEqual([]);
    expect([at(g, HD), named(g, D24)]).toEqual(['Manila', undefined]);
  });
});

describe('both of the 25th\'s corps away', () => {
  it('both rows wait, he is told of each once with where the first of them stands, and each forms as its corps come back', () => {
    const g = away('USA', 'Manila', [HD, G298]);
    months(g, 26, 26);
    expect([named(g, D25), named(g, D24), at(g, HD), at(g, G298)]).toEqual([undefined, undefined, 'Manila', 'Manila']);
    expect(waits(g)).toHaveLength(2);
    expect(told(g, 26)).toEqual([
      `Your army's schedule would form the ${D25} at Honolulu this month from the men of the ${G298} and ${HD}. None of them stands there (the ${G298} is at Manila), so nobody is taken: the new formation waits until one of them is back at Honolulu.`,
      `Your army's schedule would form the ${D24} at Pearl Harbor this month from the men of the ${HD}. It stands at Manila, so nobody is taken: the new formation waits until it is back at Pearl Harbor.`]);
    // The 298th comes home: the 25th is made of it alone; the 24th still waits for the division.
    named(g, G298)!.reg = g.byName['Pearl Harbor'].id;
    months(g, 27, 27);
    expect([at(g, D25), named(g, G298), named(g, D24), at(g, HD)]).toEqual(['Honolulu', undefined, undefined, 'Manila']);
    expect(waits(g)).toHaveLength(1);
    expect(told(g, 27)).toEqual([
      `Your army reorganises this month by its own schedule: the ${D25} forms at Honolulu from the men of the ${G298}, which is stood down. No new men join.`]);
  });
});
