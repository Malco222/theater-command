// The bridge's refusals say why, in the rules' own words (the Japan playtest of 15 December 2026, finding 8).
//   8  a declaration of war: refused, it says why (already at war, fallen, no such country); warPlan on a fallen country
//      says so; accepted, its note names the countries that go to war with him at once beside the one declared on.
// Japan at the table on the whole-world map, in its first month. Words only: nothing in the war moves.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const bridgeGame = (): Game => loadGame(TC().save().text)!;

let base: string;
beforeAll(() => {
  const g = startOpen(createGame(17, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  base = saveGame(g);
}, 120000);
const fresh = (edit?: (g: Game) => void): Game => { const g = loadGame(base)!; edit?.(g); TC().load(saveGame(g)); return g; };

describe('8: a declaration of war', () => {
  it('refused, says why', () => {
    fresh((g) => { g.nations.NED.alive = false; });
    const china = TC().declare('CHN');
    expect(china.ok).toBe(false);
    expect(china.note).toBe('You are already at war with China.');
    expect(TC().declare('XXX').note).toBe('There is no such country.');
    expect(TC().declare('JAP').note).toBe('A country cannot declare war on itself.');
    const ned = TC().declare('NED');
    expect(ned.ok).toBe(false);
    expect(ned.note).toBe('The Netherlands has fallen: there is no government left to declare war on.');
    const plan = TC().warPlan('NED');
    expect(plan.ok).toBe(false);
    expect(plan.lead).toMatch(/has fallen/);
    expect(plan.lines).toEqual([plan.lead]);
    expect(TC().warPlan('CHN').lead).toBe('You are already at war with China.');
    // A country not yet standing (Vichy France before France falls) has not fallen.
    expect(TC().declare('VIC').note).toBe('Vichy France does not stand as a country now.');
  });

  it('accepted, its note names every country that goes to war with him at once', () => {
    const g = fresh();
    const before = new Set(g.nations.JAP.atWar);
    const out = TC().declare('UK');
    expect(out.ok).toBe(true);
    const joined = bridgeGame().nations.JAP.atWar.filter((n) => n !== 'UK' && !before.has(n));
    expect(joined.length).toBeGreaterThan(0);
    for (const n of joined) expect(out.note).toContain(g.nations[n].name);
    expect(out.note).toMatch(/to war with you at once beside the United Kingdom\./);
  });

  it('names the tie as his own where the country he turns on is his friend', () => {
    fresh();
    expect(TC().warPlan('MAN').friends).toBe("You count among its friends yourself (the protocol of 1932, which puts its defence in Japan's hands).");
    expect(TC().warPlan('MGL').friends).toBe('Its friends: the Soviet Union (the pact of mutual help of 1936).');
  });
});
