// The save keeps every air raid of the months the rules look back over (save.ts keepAir), not the last eighty alone.
// Found by the break-it playtest of 26 December 2026: the Soviet Union of 1946, some 45 raids a month, was told after a
// load that it carried twice its share of the war, and the same war played on without one said an even share.
import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { KEEP_AIR_MONTHS, KEEP_SEA, keepAir, loadGame, saveGame } from '../src/campaign/save';
import { NAME } from '../src/campaign/goodname';
import type { AirReport, Game } from '../src/campaign/types';

const raids = (g: Game, turn: number, n: number): void => { for (let i = 0; i < n; i++) g.airReports.push({ turn, week: 1, attNat: 'GER', defNat: 'UK', region: -1, zone: 0, att: [], def: [] } as unknown as AirReport); };
const war = (): Game => { const g = createGame(1, 'GER'); g.turn = 20; return g; };

describe('air raids in a save', () => {
  it('keeps every raid of the last months in a busy war, and the last eighty in a quiet one', () => {
    const busy = war();
    for (let t = 10; t <= 20; t++) raids(busy, t, 45);
    expect(keepAir(busy)).toBe(45 * (KEEP_AIR_MONTHS + 1));
    const back = loadGame(saveGame(busy))!;
    const lately = (g: Game): number => g.airReports.filter((r) => r.turn >= g.turn - KEEP_AIR_MONTHS).length;
    expect(lately(back)).toBe(lately(busy));
    const quiet = war();
    for (let t = 10; t <= 20; t++) raids(quiet, t, 10);
    expect(keepAir(quiet)).toBe(KEEP_SEA);
    expect(loadGame(saveGame(quiet))!.airReports.length).toBe(KEEP_SEA);
  });
  it('reaches as far back as the rule that counts a country\'s part in the war', () => {
    expect(KEEP_AIR_MONTHS).toBeGreaterThanOrEqual(NAME.part.look);
  });
});
