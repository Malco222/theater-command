// Own water on the 3D's release 2 ship list (ownwaterrule): a grand war takes it once when the list names it, a switch he
// turns off afterwards stays off, and a list that does not name it leaves the war without it.
import { describe, expect, it } from 'vitest';
import { ownWaterOn } from '../src/battle/sea/ticket';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Calls = {
  start: (o: unknown) => unknown; save: () => unknown; r2Ship: (ids: string[]) => unknown; act: (id: string) => unknown;
};
const TC = (): Calls => (globalThis as unknown as { TC: Calls }).TC;
const read = (): Game => loadGame((TC().save() as { text: string }).text)!;

describe('own water on the ship list', () => {
  it('is taken once, and stays off once he turns it off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 11 });
    TC().r2Ship(['nicknames']);
    expect(ownWaterOn(read())).toBe(false);
    expect(TC().r2Ship(['ownwaterrule'])).not.toBeNull();
    expect(ownWaterOn(read())).toBe(true);
    TC().act('ownwaterrule:off');
    expect(ownWaterOn(read())).toBe(false);
    expect(TC().r2Ship(['ownwaterrule'])).toBeNull();
    expect(ownWaterOn(read())).toBe(false);
  });
});
