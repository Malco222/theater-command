// A player's China on BUILD (the newcomer's playtest of the night of 26 December 2026): "Infantry corps, 1 division" stood lit
// there, and every press of it was refused for want of the rifles of a whole corps ("this corps takes 63,900 and 25,800 are in
// store"). Its store is counted by size, so what the card promises the press does.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it, vi } from 'vitest';
// (China is a country of the whole world's map: the bridge reads the switch as it loads.)
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Raise { key: string; label: string; ok: boolean; why: string; act: string }
/** The rules the update ships with, as Release2Ship.cpp lists them. */
const SHIP: string[] = [];
const cpp: string = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8');
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const inf = (): Raise => (TC().page('home') as { home: { raise: Raise[] } }).home.raise.find((x) => x.key === 'corps:inf')!;

describe('a corps of the size its rifles arm', () => {
  it('is raised by the press that offers it, until the store is empty', () => {
    TC().start({ human: 'CHN', from: 1, view: 'grand', seed: 7, world: true, quick: true });
    TC().r2Ship(SHIP);
    // (Its first months bring in the rifles of a division each, long before those of a whole corps.)
    for (let i = 0; i < 2 && !inf().ok; i++) TC().endMonth();
    let raised = 0;
    for (let i = 0; i < 12; i++) {
      const card = inf();
      if (!card.ok) { expect(card.why).toMatch(/rifles|men/i); break; }
      const done = TC().act(card.act, -1) as { ok: boolean; note: string };
      expect(done.ok, `${card.label}: ${done.note}`).toBe(true);
      raised++;
    }
    expect(raised).toBeGreaterThan(0);
    expect(inf().ok).toBe(false);
  }, 120000);
});
