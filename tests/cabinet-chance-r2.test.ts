// The cabinet, the danger warning, the air staff and the month's card say things the way the rest of the game does (the
// screens' tester, 26 December 2026, points 21, 23 and 24): a chance and not "1.8 to 1", a small raid without its
// percents, and no "It cost 0 aircraft".
import { describe, expect, it } from 'vitest';
import { chanceWords } from '../src/campaign/government';
import { raidStory } from '../src/campaign/monthcard';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

describe('a chance in words', () => {
  it('is the attack card\'s own figure, with no odds in it', () => {
    expect(chanceWords(0)).toBe('next to no chance');
    expect(chanceWords(0.004)).toBe('next to no chance');
    expect(chanceWords(0.417)).toBe('a chance of about 42%');
    expect(chanceWords(0.997)).toBe('all but certain success');
  });
  it('is what PROMISE A TOWN shows', () => {
    const bridge = readFileSync('unreal/TheaterCommand/Rules/campaign-bridge.ts', 'utf8') as string;
    expect(bridge).toContain("t.chance < 0.005 ? 'no chance yet' : `chance ${Math.min(99, Math.round(t.chance * 100))}%`");
  });
});

describe('what a raid came to, on the month\'s card', () => {
  const tail = ' Hong Kong took 1% more damage and is now 4% in ruins: its factories and its pay are down by as much until it is repaired.';
  it('is one plain sentence where it did next to nothing', () => {
    const plain = 'Little harm was done: its factories work on almost as before.';
    expect(raidStory(`The bombing stopped less than 1% of Hong Kong's output for a month: less than 0.1% of British production.${tail}`)).toBe(plain);
    expect(raidStory("The bombing did not stop any of the Ruhr's output.")).toBe(plain);
    expect(raidStory("The bombing stopped 3% of Hong Kong's output for a month: 0.2% of British production.")).toBe(plain);
  });
  it('says what the town lost where that is much, and that much of it lies in ruins', () => {
    expect(raidStory("The bombing stopped 40% of Krakow's output for a month: 0.6% of German production. Krakow took 6% more damage and is now 23% in ruins: its factories and its pay are down by as much until it is repaired."))
      .toBe('Its factories lose 40% of their output for a month. 23% of the city lies in ruins.');
  });
  it('leaves the words of a raid that did more as the report has them', () => {
    for (const said of ["The bombing stopped 24% of Hamburg's output for a month: 1.3% of German production.",
      "The bombing stopped 9% of Hamburg's output for a month: 0.4% of German production. A factory was wrecked outright: it earns nothing until engineers rebuild it.",
      'The railway through Lyon is cut: no train runs until engineers relay it.', 'No bombers got through.']) expect(raidStory(said)).toBe(said);
  });
});

describe('the air staff\'s line', () => {
  it('says that every aircraft came home, and never "It cost 0 aircraft"', () => {
    const desks = readFileSync('src/campaign/desks.ts', 'utf8') as string;
    expect(desks).toContain("Math.round(L.ours) ? `It cost ${plural(Math.round(L.ours), 'aircraft', 'aircraft')}` : 'Every aircraft came home'");
  });
});
