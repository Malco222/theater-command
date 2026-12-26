// The 3D game's start page and the war's first lines count an army the same way (the screens' tester, 26 December 2026:
// the page said "30 corps", the war that opened from it "75 divisions in 20 armies"). Pinned here: for every country
// asked, the page's figures are the ones its briefing says after the start, and the 3D game reads and prints them.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Seat { nat: string; corps: number; divs: number; armies: number }
const words = (n: number, one: string, many: string): string => `${n.toLocaleString('en-US')} ${n === 1 ? one : many}`;
const source = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${name}`, import.meta.url), 'utf8') as string;

describe('the start page counts an army as the war does', () => {
  it('in divisions and armies, the same figures as the first lines', () => {
    const seats = (TC().grand(1, 1939, true) as { nations: Seat[] }).nations;
    const asked = ['GER', 'POL', 'USA', 'HUN', 'LUX'].filter((nat) => seats.some((n) => n.nat === nat));
    expect(asked.length).toBeGreaterThan(3);
    for (const nat of asked) {
      const seat = seats.find((n) => n.nat === nat)!;
      TC().start({ human: nat, view: 'grand', seed: 1939, world: true });
      const told = JSON.stringify(TC().briefing());
      if (seat.corps) expect(told, nat).toContain(`${words(seat.divs, 'division', 'divisions')} in ${words(seat.armies, 'army', 'armies')}`);
      expect(seat.armies, nat).toBeLessThanOrEqual(seat.corps);
    }
  }, 600000);

  it('and the 3D game prints them', () => {
    expect(source('CampaignSession.cpp')).toMatch(/TryGetNumberField\(TEXT\("divs"\), Nation\.Divisions\)[\s\S]{0,80}TryGetNumberField\(TEXT\("armies"\), Nation\.Armies\)/);
    expect(source('CampaignPlayerController.cpp')).toContain('TEXT("%d %s in %d %s"), Nation.Divisions');
  });
});
