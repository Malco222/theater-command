// No market halls on atolls (the newcomer's playtest of 26 December 2026, night round): Japan's staff, told to build the towns
// up every month, put up market halls at Ulithi, on Marcus Island and in the Eastern Marshalls. src/campaign/townworth.ts.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { whyNotCivic } from '../src/campaign/buildings';
import { islandOf } from '../src/campaign/islands';
import { loadGame } from '../src/campaign/save';
import { lookAtTowns } from '../src/campaign/townworth';

const TC = (): any => (globalThis as any).TC;

describe('the buildings worth their price', () => {
  it('leave the atolls out, which he can still build on himself, and keep the towns of the home islands', () => {
    TC().start({ human: 'JAP', seed: 31, view: 'grand', world: true, level: 'colonel', depth: 'theatre' });
    const g = loadGame(TC().save().text)!, isle = g.byName['Marcus Island'];
    const all = lookAtTowns(g, 'JAP', { men: false, farms: 3 } as never), at = (id: number): boolean => !!islandOf(g, g.regions[id])?.islet;
    expect(at(isle.id)).toBe(true);
    expect(all.all.length).toBeGreaterThan(10);
    expect(all.all.filter((o) => at(o.region)).map((o) => `${o.label} at ${g.regions[o.region].name}`)).toEqual([]);
    expect(all.all.some((o) => o.region === g.byName.Okinawa.id || o.region === g.byName.Sendai.id)).toBe(true);
    expect(whyNotCivic(g, 'JAP', isle, 'market')).toBeNull();
    expect(all.free.has(isle.id)).toBe(true);
  });
});
