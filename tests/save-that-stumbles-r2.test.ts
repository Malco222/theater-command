// A save that can be read and then stumbles as it is laid out leaves the war in play alone, and orders no button gives are
// refused (release 2; the playtester who tries to break the game, 26 December 2026, finds 6 and 7: 14 of 162 damaged saves
// left a broken war in play for the next save to write, and a fleet sent out under no known order broke its page for good).
import { beforeAll, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const text = (): string => (TC().save() as { text: string }).text;
interface Done { ok: boolean; note: string }

let war = '';
beforeAll(() => {
  TC().start({ human: 'UK', seed: 5, view: 'grand' });
  TC().endMonth();
  war = text();
}, 60_000);

describe('a damaged save', () => {
  it('is refused with the war in play untouched, also where it is only found out as it is laid', () => {
    const whole = JSON.parse(war) as Record<string, unknown>;
    const spoiled: string[] = [];
    let late = 0;
    for (const key of Object.keys(whole)) {
      for (const [name, value] of [['gone', undefined], ['null', null], ['{}', {}], ['[]', []]] as const) {
        const hurt = JSON.stringify({ ...whole, [key]: value });
        let reads = false;
        try { reads = !!loadGame(hurt); } catch { reads = false; }
        let back: unknown = null;
        try { back = TC().load(hurt); } catch { spoiled.push(`${key} ${name}: stumbles`); }
        if (back) { TC().load(war); continue; }
        if (reads) late++;
        if (text() !== war) { spoiled.push(`${key} ${name}: the war in play is not what it was`); TC().load(war); }
      }
    }
    expect(spoiled).toEqual([]);
    expect(late, 'none is found out late: this tests nothing').toBeGreaterThan(0);
  }, 120_000);
});

describe('an order no button gives', () => {
  it('is refused in words, and every page still opens', () => {
    TC().load(war);
    const g = loadGame(war)!;
    const fleet = g.fleets.find((f) => f.nat === 'UK' && Object.values(f.ships).some((n) => n > 0))!;
    for (const order of [`fleet:${fleet.id}:${fleet.zone}:-1`, `fleet:${fleet.id}:0:__proto__`, `fleetshell:${fleet.id}:1000000000:troops`, 'raise:research:__proto__', 'raise:research:constructor']) {
      const done = TC().act(order) as Done;
      expect(done.ok, order).toBe(false);
      expect(done.note, order).not.toBe('');
    }
    for (const page of [`fleet:${fleet.id}`, 'forces', 'moves', 'home']) expect(TC().page(page), page).toBeTruthy();
    expect((TC().landingPlan([], 5) as { why?: string }).why).toBe('No corps chosen.');
    expect(() => TC().landOn([], 5)).not.toThrow();
  });
});
