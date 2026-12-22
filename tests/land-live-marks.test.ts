// What a live ground battle tells the screen of a block's fire (src/battle/land/live.ts landUnitOut): a gun found by its
// fire but not yet located, on which fire is half aimed (LAND.hide.locate; the battle screen's FIRE SEEN), and a block of
// his own firing on cover to flush out what may hide there (LAND.hide.search; FIRING INTO COVER). The recording's bridge
// sent both and the live feed neither, so in a battle played live the player was never told.
import { describe, expect, it } from 'vitest';
import { landUnitOut, livePiece } from '../src/battle/land/live';
import { unitOut } from '../unreal/TheaterCommand/Rules/battle-bridge';

const L = livePiece('normandy-1944', 11, { me: 'att' });
const foe = L.sim.units.find((u) => u.side === 'def')!, own = L.sim.units.find((u) => u.side === 'att')!;

describe('the live feed says what a block\'s fire is worth', () => {
  it('a block found by its fire is vague until it is located, as the recording has it', () => {
    expect(landUnitOut(foe, 10).vague).toBeUndefined();
    foe.unloc = 20;
    for (const t of [10, 19.9]) { expect(landUnitOut(foe, t).vague).toBe(1); expect(unitOut(foe, t).vague).toBe(1); }
    expect(landUnitOut(foe, 20).vague).toBeUndefined();
    delete foe.unloc;
  });

  it('says nothing of it for a block he has not met', () => {
    foe.unloc = 20;
    expect(landUnitOut(foe, 10, false)).not.toHaveProperty('vague');
    delete foe.unloc;
  });

  it('his own firing into cover say so, the enemy\'s do not', () => {
    own.search = [101.26, 202]; foe.search = [101.26, 202];
    expect(landUnitOut(own, 10, true, true).search).toEqual([101.3, 202]);
    expect(landUnitOut(foe, 10, true, false)).not.toHaveProperty('search');
    delete own.search; delete foe.search;
  });
});
