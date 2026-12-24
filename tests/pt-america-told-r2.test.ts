// "America is told what happens" (the playtest of 24 December 2026, played as the United States on the whole world).
// Wording, news and figures shown only: nothing in this file's mends changes what happens in a war, and each test
// that could tell reads the campaign's own numbers before and after to say so.
//  1. The patience card (src/campaign/roused.ts rousedView): there on day one; in the second person to the player who
//     is America; rounded down; no "278 months"; and a card that says what holds once America stands in an alliance.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { closeDiplomacy, monthlyDiplomacy } from '../src/campaign/diplomacy';
import { atWar, bloc, createGame, setWar } from '../src/campaign/game';
import { ROUSED, rousedAt, rousedOn, rousedView, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';

const K = 'roused:USA';
const month = (g: Game): void => { monthlyDiplomacy(g); closeDiplomacy(g); };
const said = (g: Game, re: RegExp): number => g.headlines.filter((h) => re.test(h.text)).length;
/** Germany is given ground of another's worth at least this many victory points. */
function conquer(g: Game, by: string, of: string, vp: number): number {
  let got = 0;
  for (const r of g.regions) {
    if (got >= vp) break;
    if (r.owner !== of || r.ctrl !== of || !r.vp) continue;
    r.ctrl = by;
    got += r.vp;
  }
  return got;
}

let base: string;
beforeAll(() => {
  // The whole world, seated as the United States; Germany and Italy at war with Britain.
  const g = startOpen(createGame(3, 'USA'));
  setWar(g, 'GER', 'UK');
  setWar(g, 'ITA', 'UK');
  base = saveGame(g);
}, 240000);
/** The campaign afresh, patience on, seated as told (the card is a pure reading: the seat is all it asks of). */
const war = (human: string | null = 'USA', turn = 2): Game => { const g = loadGame(base)!; g.turn = turn; g.human = human; setRoused(g, true); return g; };

describe('1. the patience card', () => {
  it('is there on day one, before anything has been counted, and writes nothing', () => {
    const g = war();
    expect(rousedOn(g)).toBe(true);
    expect(g.flags[`${K}:at`]).toBeUndefined();
    const flags = JSON.stringify(g.flags);
    const v = rousedView(g)!;
    expect(v).not.toBeNull();
    expect(v.at).toBe(0);
    expect(v.lines[0]).toBe("Your people's patience: 0 of 100 used up.");
    expect(v.lines).toContain('The count opens next month.');
    expect(v.short).toMatch(/^Your people's patience: 0 of 100 used up/);
    expect(JSON.stringify(g.flags)).toBe(flags);
    // and once the month has opened the count, the line about its opening is gone
    month(g);
    expect(g.flags[`${K}:at`]).toBe(2);
    expect(rousedView(g)!.lines).not.toContain('The count opens next month.');
    // a war that takes the switch late: the card shows on its first day what the count will open with
    const late = war('USA', 20);
    conquer(late, 'GER', 'FRA', 40);
    const shown = rousedView(late)!.at;
    late.turn = 21;
    month(late);
    expect(late.flags[`${K}:at`]).toBe(21);
    expect(shown).toBeGreaterThan(0);
  });

  it('speaks to America\'s own player in the second person, and of America to everybody else', () => {
    const mine = war('USA', 12), theirs = war('GER', 12);
    for (const g of [mine, theirs]) {
      conquer(g, 'GER', 'FRA', 40);
      g.flags[K] = 30; g.flags[`${K}:at`] = 2; g.flags[`${K}:mark:protest`] = 5; g.flags[`${K}:ships`] = 2;
    }
    const a = rousedView(mine)!, b = rousedView(theirs)!;
    expect(a.lines.join(' ')).not.toMatch(/\bAmerica\b|\bAmerican\b|\bits\b|Washington|undefined|NaN|\{/);
    expect(a.lines[0]).toBe("Your people's patience: 30 of 100 used up.");
    expect(a.lines.join(' ')).toMatch(/Your ships sunk so far: 2\./);
    expect(a.lines.join(' ')).toMatch(/At this pace you are in the war in about \d+ months\./);
    expect(a.lines.join(' ')).toMatch(/Still ahead: .*at 50 your warships escort the convoys, and more of your ships are sunk; at 75 you arm in earnest; at 100 you join the Allies\./);
    expect(a.lines.join(' ')).toMatch(/War made on you by the Axis uses it up at once\./);
    expect(a.short).toMatch(/^Your people's patience: 30 of 100 used up, about \d+ months left at this pace\.$/);
    expect(b.lines[0]).toBe("America's patience: 30 of 100 used up.");
    expect(b.lines.join(' ')).toMatch(/American ships sunk so far: 2\./);
    expect(b.lines.join(' ')).toMatch(/At this pace America is in the war in about \d+ months\./);
    expect(b.lines.join(' ')).toMatch(/at 75 it arms in earnest; at 100 it joins the Allies\./);
    expect(b.short).toMatch(/^America's patience: 30 of 100 used up, about \d+ months left at this pace\.$/);
    // the same figures either way
    expect([a.at, a.rise, a.months, a.ships, a.marks.map((m) => m.at)]).toEqual([b.at, b.rise, b.months, b.ships, b.marks.map((m) => m.at)]);
    // and with nobody holding ground, his own choice is named
    const calm = war('USA', 12);
    calm.flags[K] = 0; calm.flags[`${K}:at`] = 2;
    expect(rousedView(calm)!.lines.join(' ')).toMatch(/At this pace it never runs out: war comes only if you declare it, or it is brought to you\./);
  });

  it('rounds down: 99.68 is 99 of 100 while America is at peace, and a mark not yet passed is not shown as reached', () => {
    const g = war('GER', 12);
    conquer(g, 'GER', 'FRA', 40);
    g.flags[K] = 99.68; g.flags[`${K}:at`] = 2;
    const v = rousedView(g)!;
    expect(bloc(g.nations.USA)).toBeNull();
    expect(v.lines[0]).toBe("America's patience: 99 of 100 used up.");
    expect(v.at).toBe(99.6);
    g.flags[K] = 24.96;
    const w = rousedView(g)!;
    expect(w.lines[0]).toBe("America's patience: 24 of 100 used up.");
    expect(w.marks[0].at).toBe(ROUSED.marks.forward > 24.96 ? ROUSED.marks.forward : 25);
    expect(w.lines.join(' ')).toMatch(/at 25 Washington protests/);
    g.flags[K] = 100;
    expect(rousedView(g)!.lines[0]).toBe("America's patience: 100 of 100 used up.");
    expect(rousedAt(g)).toBe(100);
  });

  it('names no count of months beyond eight years', () => {
    const g = war('GER', 12);
    // a hold that wears a little more than cools: hundreds of months at this pace
    const need = ROUSED.calm / ROUSED.perVP;
    let got = 0;
    for (const r of g.regions) {
      if (got > need) break;
      if (r.owner !== 'FRA' || r.ctrl !== 'FRA' || !r.vp) continue;
      r.ctrl = 'GER'; got += r.vp;
    }
    g.flags[K] = 1; g.flags[`${K}:at`] = 2;
    const v = rousedView(g)!;
    if (v.months > ROUSED.card.manyYears) {
      expect(v.lines.join(' ')).toMatch(/At this pace America is not in the war for many years\./);
      expect(v.lines.join(' ')).not.toMatch(/about \d+ months/);
      expect(v.short).toBe("America's patience: 1 of 100 used up, and not for many years at this pace.");
    }
    // (and whatever the map above came to: the rule in the card's own figures)
    const slow = war('USA', 12);
    conquer(slow, 'GER', 'FRA', 40);
    slow.flags[K] = 1; slow.flags[`${K}:at`] = 2;
    const s = rousedView(slow)!;
    expect(s.months).toBeGreaterThan(0);
    expect(/about \d+ months/.test(s.lines.join(' '))).toBe(s.months <= ROUSED.card.manyYears);
    expect(ROUSED.card.manyYears).toBe(96);
  });

  it('once America stands in an alliance its own player is told what holds; everybody else sees no card, as before', () => {
    const g = war('USA', 12);
    conquer(g, 'GER', 'FRA', 40);
    g.flags[K] = 99.5; g.flags[`${K}:at`] = 2; g.flags[`${K}:by:GER`] = 80;
    month(g);
    expect(g.nations.USA.align).toBe('allies');
    expect(atWar(g, 'USA', 'GER')).toBe(true);
    const v = rousedView(g)!;
    expect(v.over).toBe(true);
    expect(v.lines[0]).toMatch(/^Your people's patience counts for nothing more: you stand with the Allies, at war with .*Germany/);
    // Japan stands outside the Axis and has not been fought: that war is named as his to declare
    if (!atWar(g, 'USA', 'JAP') && g.nations.JAP.alive) {
      expect(v.lines).toContain("You are at peace with Japan: that war is yours to declare, or Japan's to bring.");
      expect(v.short).toMatch(/You are at peace with Japan/);
    }
    expect(v.lines.join(' ')).not.toMatch(/undefined|NaN|\{/);
    g.human = 'GER';
    expect(rousedView(g)).toBeNull();
    g.human = null;
    expect(rousedView(g)).toBeNull();
    expect(said(g, /patience is at an end/)).toBe(1);
  });
});
