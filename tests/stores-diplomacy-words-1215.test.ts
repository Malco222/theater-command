// Two readings of the Japan playtest of 15 December 2026 (findings 14 and 15), words only: the depots' size is said
// as what they hold at this month's rate of use (it moves with the month's use, so a bare figure read as a jump); and
// the diplomacy page's powers give their divisions to a tenth, with whether he is at war with each and whether he can
// declare war on it said plainly beside the 3D's own 'war' (which is the second).
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

beforeAll(() => {
  const g = startOpen(createGame(3, 'GER'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  TC().load(saveGame(g));
}, 120000);

describe('the words of the stores and of diplomacy', () => {
  it("the depots hold what they hold at this month's rate of use", () => {
    const st = TC().view().stores;
    expect(st.oil.tip).toMatch(/^Oil: [\d,.]+ in the depots, which hold [\d,.]+ at this month's rate of use\./);
  });

  it('the powers: divisions to a tenth, at war and can declare said plainly', () => {
    const d = TC().diplomacy();
    expect(d.powers.length).toBeGreaterThan(2);
    for (const p of d.powers as { nat: string; divs: number; war: boolean; canDeclare: boolean; atWar: boolean }[]) {
      expect(Math.round(p.divs * 10) / 10).toBe(p.divs);
      expect(p.canDeclare).toBe(p.war);
      if (p.atWar) expect(p.canDeclare).toBe(false);
    }
    expect(d.powers.some((p: { nat: string; atWar: boolean }) => p.nat === 'POL' && p.atWar)).toBe(true);
  });
});
