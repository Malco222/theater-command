// A war he only watches (JUST WATCH, or his country has fallen for good): what the 3D game finds there.
// Trying to break the game, 26 December 2026: REPORT said "There is no report yet: end a month first" after every month
// that ended, because no page was open to a war without a player, although the month's report was made.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as Record<string, unknown>).TC as any;
const read = (x: unknown): any => (typeof x === 'string' ? JSON.parse(x) : x);

describe('a war he only watches', () => {
  it('has the month\'s report after a month, told from no side, and no other page', () => {
    TC.start({ human: null, view: 'grand', seed: 3, history: 3 });
    expect(read(TC.view()).human ?? null).toBeNull();
    expect(read(TC.view()).pages).toEqual([]);
    TC.endMonth();
    expect(read(TC.view()).pages.map((p: { id: string }) => p.id)).toEqual(['reports']);
    const page = read(TC.page('reports'));
    expect(page.headline).toMatch(/^\d+ reports? from the fronts$/);
    expect(page.sections[0].heading).toBe('THE FRONTS');
    expect(page.sections[0].rows.length).toBeGreaterThan(0);
    expect(JSON.stringify(page)).not.toMatch(/\byour?\b|WAR DIARY/i);
  });
  it('and a war he leads has its report as before', () => {
    TC.start({ human: 'GER', view: 'grand', seed: 3, history: 3 });
    TC.endMonth();
    const page = read(TC.page('reports'));
    expect(page.headline).toMatch(/from (your own fronts|elsewhere)/);
    expect(page.note).toContain('Your own fronts come first');
  });
});
