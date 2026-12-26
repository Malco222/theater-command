// Poland's two campaigns ask only that it lasts: to the opening of October 1939, and more than five weeks.
// (Breaking the game on purpose, 26 December 2026, find 60.) The first press of END THE MONTH, which only lets the
// invasion in, brought "VICTORY: THROUGH SEPTEMBER ... still in the war when October 1939 opens" with September's own
// orders still to give. Through the doorway the 3D game uses.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Card { title: string; text: string; kicker?: string }
type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

describe("Poland's campaigns are won when their time is up, not before", () => {
  it('says nothing with September to play, and tells the short campaign before the long one in October', () => {
    const d = TC().starts() as { level: string; depth: string; history: number };
    TC().start({ human: 'POL', view: 'grand', seed: 5, world: true, level: d.level, depth: d.depth, history: d.history, ship: SHIP });
    TC().r2Ship(SHIP);
    const month = (): { date: string; won: Card[] } => {
      const o = TC().endMonth() as { announce: Card[]; view: { date: string } };
      return { date: o.view.date, won: o.announce.filter((c) => c.title.startsWith('VICTORY')) };
    };
    const first = month();
    expect(first).toEqual({ date: 'September 1939', won: [] });
    const second = month();
    expect(second.date).toBe('October 1939');
    expect(second.won.map((c) => [c.title, c.kicker])).toEqual([
      ['VICTORY: THROUGH SEPTEMBER', 'The short campaign \u00B7 September 1939'],
      ['VICTORY: LONGER THAN FIVE WEEKS', 'The long campaign \u00B7 October 1939'],
    ]);
    expect(second.won[1].text).toContain('It is October 1939, and it took you 2 months.');
  });
});
