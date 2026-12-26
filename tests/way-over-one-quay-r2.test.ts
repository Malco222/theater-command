// The way to an enemy overseas: one harbour gathers one force (release 2, wayover.ts).
//
// The campaign playtester's America of September 1943 (the seventh round's own saved war, Europe and the Americas) is at
// war with Germany and Italy and can march to neither. With the row on, MOVE THE ARMY showed THE WAY TO GERMANY (the
// West Country to Jutland, three marches from Berlin) and under it THE WAY TO ITALY: the same five corps from the same
// harbour to Friesland, "nine marches from Rome". The second was the first again under another name.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { waysOver } from '../src/campaign/wayover';
import { loadGame } from '../src/campaign/save';

const read = (p: string): string => readFileSync(new URL(p, import.meta.url), 'utf8');
// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (): any => (globalThis as any).TC;
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
interface Page { headline: string; sections: { heading: string; text: string; rows?: { title: string; lines: string[] }[] }[] }

describe('the way to an enemy overseas names one way for one harbour', () => {
  it('America of September 1943 is shown the way to Germany, and not the same crossing again as the way to Italy', () => {
    TC().load(read('../unreal/TheaterCommand/Tools/map_feel/feel7-usa-sep1943.save.json'));
    TC().r2Ship([...new Set([...SHIP, 'wayoverrule'])]);
    const g = loadGame(TC().save().text)!;
    expect([g.human, TC().view().date, TC().view().wayover]).toEqual(['USA', 'September 1943', true]);
    expect(['GER', 'ITA'].every((n) => g.nations.USA.atWar.includes(n))).toBe(true);
    const ways = waysOver(g);
    // (Nantes since 26 December 2026: Jutland, three marches from Berlin, has no harbour to feed an army through.)
    expect(ways.map((w) => [w.foe, g.regions[w.quay].name, g.regions[w.beach].name, w.hops])).toEqual([['GER', 'West Country', 'Nantes', 10]]);
    // (no two ways from one quay, whatever the enemies)
    expect(new Set(ways.map((w) => w.quay)).size).toBe(ways.length);
    const page = TC().page('moves') as Page;
    expect(page.sections.filter((s) => s.heading.startsWith('THE WAY TO ')).map((s) => s.heading)).toEqual(['THE WAY TO GERMANY']);
    expect(page.headline.startsWith('A way to Germany by sea')).toBe(true);
  }, 120000);
});
