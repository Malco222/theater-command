// The landing card says that the harbour it means to take may be wrecked as it falls (release 2; the campaign playtest
// of 24 December 2026, the landings). A British force at Cotentin starved in its second month: Cherbourg had been
// blown up as it fell, no ship could feed the force for three months, and the card had said only "the supply ships
// reach the force". The line says what the rules hold for every harbour taken from an enemy (prizes.ts burnChance and
// PRIZES.burn), nothing of what stands there: tanks and airborne troops leave the demolition parties less time, and
// engineers ashore mend the quays sooner. A shore with no harbour, and a friend's or his own harbour, read as before.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, allied, atWar, createGame, setWar } from '../src/campaign/game';
import { seaHold } from '../src/campaign/navy';
import { PRIZES, hasPrize } from '../src/campaign/prizes';
import { startOpen } from '../src/campaign/staff';
import type { Game, Region } from '../src/campaign/types';

const war = (): Game => { const g = startOpen(createGame(3, null)); g.human = 'UK'; if (!atWar(g, 'UK', 'GER')) setWar(g, 'UK', 'GER'); g.flags.sieges = 1; return g; };
const line = (g: Game, to: Region): { label: string; value: string | number; effect?: string } | undefined =>
  seaHold(g, 'UK', [to.seas[0]], to).lines.find((l) => l.label.startsWith('The harbour at '));

describe('the landing card and a harbour that may be wrecked', () => {
  it('an enemy harbour: the card says what a wrecked one costs and what makes it less likely', () => {
    const g = war();
    const to = g.regions.find((r) => r.ctrl === 'GER' && r.port && r.seas.length > 0)!;
    expect(hasPrize(g, to, 'harbour')).toBe(true);
    const l = line(g, to)!;
    expect(l.label).toBe(`The harbour at ${to.name}`);
    expect(l.value).toBe('may be wrecked');
    expect(PRIZES.burn.months.harbour).toBe(3);
    expect(l.effect).toBe('if its defenders blow up the quays as they go, no ship feeds the force through them for about 3 months: tanks or airborne troops in the landing leave them less time for it, and an engineer corps ashore has the quays working in about half the time');
  });

  it('says the same whatever stands there: the line reads the rules, not the garrison', () => {
    const g = war();
    const to = g.regions.find((r) => r.ctrl === 'GER' && r.port && r.seas.length > 0)!;
    const before = line(g, to);
    addCorps(g, 'GER', 'Harbour Guard', 'inf', 3, to.id, {});
    expect(line(g, to)).toEqual(before);
  });

  it('a friend\'s harbour, his own, and a shore with none carry no such line', () => {
    const g = war();
    const friend = g.regions.find((r) => r.ctrl !== 'UK' && allied(g, 'UK', r.ctrl) && r.port && r.seas.length > 0)!;
    const own = g.regions.find((r) => r.ctrl === 'UK' && r.port && r.seas.length > 0)!;
    const bare = g.regions.find((r) => r.ctrl === 'GER' && !r.port && r.seas.length > 0)!;
    expect(line(g, friend)).toBeUndefined();
    expect(line(g, own)).toBeUndefined();
    expect(line(g, bare)).toBeUndefined();
    expect(seaHold(g, 'UK', [bare.seas[0]], bare).lines.some((l) => l.label === 'A harbour')).toBe(true);
  });
});
