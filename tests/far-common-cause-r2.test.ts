// Release 2: a common enemy, on the whole world (src/campaign/commoncause.ts). A computer's China stands with the
// Allies once Japan fights them; a player's China is told that it may, in the news, the to-do list and DIPLOMACY.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import { monthlyDiplomacy } from '../src/campaign/diplomacy';
import { bloc, declareWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface View { todo: { k: string; t: string; tip: string }[] }
interface Office { path: { lead: string; options: { id: string; ok: boolean; text: string }[] } }
let base: Game;

beforeAll(() => {
  TC().start({ human: 'CHN', view: 'grand', seed: 7, world: true, ship: [] });
  base = loadGame((TC().save() as { text: string }).text)! as Game;
}, 180000);

/** The month after Japan has gone to war with Britain. */
function after(human: string | null): Game {
  const g = structuredClone(base);
  g.human = human;
  declareWar(g, 'JAP', 'UK');
  g.turn++;
  monthlyDiplomacy(g);
  return g;
}

describe('a player\'s China beside the Allies', () => {
  it('is told of the choice the month Britain fights Japan too, and is not moved by itself', () => {
    const g = after('CHN');
    expect(bloc(g.nations.CHN)).toBeNull();
    const told = g.headlines.filter((h) => /The Allies would take China in\./.test(h.text));
    expect(told).toHaveLength(1);
    expect(told[0].text).toContain('Britain is at war with Japan, as you are.');
    expect(told[0].nat).toBe('CHN');
    TC().load(saveGame(g));
    const row = (TC().view() as View).todo.find((t) => t.k === 'diplomacy')!;
    expect(row.t).toBe('THE ALLIES WOULD TAKE YOU IN');
    const path = (TC().diplomacy() as Office).path;
    expect(path.lead).toContain('Britain is at war with Japan, as you are.');
    expect(path.options.find((o) => o.id === 'allies')?.ok).toBe(true);
    // (China has its war already: the side's words never say that it is at war with nobody.)
    expect(path.options.find((o) => o.id === 'allies')?.text).toMatch(/It brings no new war until you declare it or the Axis does\.$/);
  });

  it('stands with them of itself when nobody leads it', () => {
    const g = after(null);
    expect(bloc(g.nations.CHN)).toBe('allies');
    expect(g.headlines.some((h) => /would take .* in\./.test(h.text))).toBe(false);
  });
});
