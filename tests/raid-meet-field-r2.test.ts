// The fighters that meet a raid the player orders come from their airfield (release 2; Brian, 26 December 2026: "Have the
// defense fighters come from the airfield around the city not the city center"). The map is told which province's airfield
// they are based at with the flight it draws; before, only the raids already flown said so.
import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as Record<string, unknown>).TC as any;

describe('the flight the map draws when a raid is ordered', () => {
  it('names the airfield of the fighters that will meet it, and none where nobody rises', () => {
    const g = startOpen(createGame(1, 'UK'));
    expect(TC.load(saveGame(g))).not.toBeNull();
    const now = loadGame(TC.save().text)!; // (the groups as the game holds them once it is loaded)
    let met = 0;
    for (const group of g.airFleets.filter((f) => f.nat === 'UK' && f.bmr >= 1)) {
      for (const region of g.regions) {
        if (met >= 12) break;
        const given = TC.act(`air:${group.id}:bomb:${region.id}`);
        if (!given.ok || !given.fly) continue;
        expect(given.fly.region).toBe(region.id);
        if (given.fly.meet) {
          expect(now.airFleets.some((f) => f.nat === given.fly.meet && f.base === given.fly.meetFrom && f.ftr >= 1)).toBe(true);
          met++;
        } else expect(given.fly.meetFrom).toBe(-1);
      }
    }
    expect(met).toBeGreaterThan(0);
  });
});
