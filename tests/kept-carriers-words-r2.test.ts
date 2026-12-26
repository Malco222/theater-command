// A carrier fleet kept under the player's own orders (the Pacific playtest of December 2026, America, August 1943):
// its page said "your admirals leave it to you, wherever it is", and the same month they flew its strike and sank five
// carriers before he had seen the strike's card. The admirals who run the navy fly the strike wing of every carrier
// fleet as his month opens (carriers.ts seaStaff), a kept one too: the page and the panel now say so. A kept fleet
// with no carriers reads as it did (1.5.1).
import { describe, expect, it } from 'vitest';
import { setDesk } from '../src/campaign/depth';
import { createGame } from '../src/campaign/game';
import { fleetsOf } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, fleetOptions, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** Britain's first month of a grand campaign, with the admirals running the navy. */
function admirals(): Game {
  const g = startOpen(createGame(4, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  setDesk(g, 'navy', true);
  beginHuman(g);
  return g;
}
const sails = (g: Game, f: Fleet): boolean => Object.values(f.ships).some((n) => n > 0) && fleetOptions(g, f.id)!.seas.length > 1;

describe('who sails a fleet kept by hand, and who flies its aircraft', () => {
  it('a kept carrier fleet says its aircraft are still flown by the admirals as the month opens; a kept fleet without carriers reads as before', () => {
    const g = admirals();
    const decks = fleetsOf(g, 'UK').find((f) => f.ships.cv > 0 && sails(g, f))!, guns = fleetsOf(g, 'UK').find((f) => f.ships.cv === 0 && sails(g, f))!;
    expect(decks).toBeTruthy();
    expect(guns).toBeTruthy();
    TC().load(saveGame(g));
    const note = (f: Fleet): string => (TC().page(`fleet:${f.id}`) as { note: string }).note;
    const lines = (f: Fleet): string => (TC().force('fleet', f.id) as { lines: string[] }).lines.join(' ');
    for (const f of [decks, guns]) {
      expect(note(f)).toMatch(/Your admirals sail it each month/);
      const to = fleetOptions(g, f.id)!.seas.find((z) => !z.here)!.zone;
      expect((TC().forceOrder(`fleet:${f.id}:${to}:patrol`) as { ok: boolean }).ok).toBe(true);
    }
    const said = 'Under your own orders: your admirals leave it where you send it. They still fly its aircraft at ships in reach as each month opens, before your own orders.';
    expect(note(decks)).toContain(said);
    expect(lines(decks)).toContain(said);
    expect(note(guns)).toContain('Under your own orders: your admirals leave it to you, wherever it is.');
    expect(note(guns)).not.toContain('fly its aircraft');
  });
});
