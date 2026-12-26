// THE NEWS of the month's report (the page behind R), in a month without a declaration of war, a fall or an event: it falls
// back on the month's lesser lines, and those of another country's staff are not the player's to read. (The Pacific playtest
// of 24 December 2026, letter E: "The Mobile Fleet moves its base to Attu to cover the landing at Anchorage", in the news of
// an America it had not attacked yet.)
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { allied } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Line { kind: string; text: string; nat: string | null; head: string }
interface Month { headlines: Line[]; events: { kind: string; text: string }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const news = (): string => (TC().page('reports') as { sections: { heading: string; text: string }[] }).sections.find((x) => x.heading === 'THE NEWS')?.text ?? '';
const WEIGHTY = ['fall', 'war', 'goal', 'honour', 'event', 'letter'];

// The switches the 3D game ships ON, with which its wars are fought.
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

describe("the month's report", () => {
  it('tells a month without weighty news by his own side\'s lines, never by another staff\'s', () => {
    const door = TC().starts() as { level: string; depth: string; history: string };
    TC().start({ human: 'ITA', view: 'grand', seed: 5, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
    TC().r2Ship(SHIP);
    let quiet = 0;
    for (let i = 0; i < 12 && !quiet; i++) {
      const m = TC().endMonth() as Month;
      if (m.headlines.some((h) => WEIGHTY.includes(h.kind) || h.head)) continue;
      const g = loadGame((TC().save() as { text: string }).text)!, theirs = m.headlines.filter((h) => h.kind === 'info' && h.nat && !allied(g, h.nat, 'ITA'));
      if (!theirs.length) continue;
      quiet++;
      for (const h of theirs) { expect(m.events.map((e) => e.text)).not.toContain(h.text); expect(news()).not.toContain(h.text); }
      // (What his own side did that month is told, as far as the list goes.)
      const ours = m.headlines.filter((h) => !theirs.includes(h));
      expect(m.events.map((e) => e.text)).toEqual(ours.slice(0, 12).map((h) => h.text));
    }
    expect(quiet).toBe(1);
  }, 120000);
});
