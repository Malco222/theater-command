// Japan's seat file with the far switch off (release 2, 24 November 2026): nothing of it is laid, so the goals of
// today's game stand as they were. America's long goal is Germany's fall alone, and there is no Japan to play.
import { describe, expect, it } from 'vitest';
import { FAR_LAID } from '../src/campaign/far-rows';
import { GOALS } from '../src/campaign/goals';
import { TECH } from '../src/campaign/tech';

describe("Japan's seat file with the switch off", () => {
  it('is not laid: no goals for Japan, and America keeps Victory in Europe', () => {
    expect(FAR_LAID).toEqual([]);
    expect(GOALS.JAP).toBeUndefined();
    expect(GOALS.USA.long).toMatchObject({ title: 'Victory in Europe', beaten: ['GER'], by: 76 });
    // (Release 2, 22 December 2026: the 24 middle-sized countries and Luxembourg have goals of their own; Japan still has none here.)
    const smaller = ['ARG', 'BEL', 'BRA', 'BUL', 'CAN', 'CHL', 'COL', 'DEN', 'ESP', 'FIN', 'GRE', 'HUN', 'IRL', 'LUX', 'MEX', 'NED', 'NOR', 'PER', 'POR', 'ROM', 'SUI', 'SWE', 'TUR', 'VEN', 'YUG'];
    expect(Object.keys(GOALS).sort()).toEqual([...smaller, 'FRA', 'GER', 'ITA', 'POL', 'SOV', 'UK', 'USA'].sort());
  });

  it('and the technology tree has no row for Japan', () => {
    expect(TECH.start.JAP).toBeUndefined();
    expect(TECH.slots.JAP).toBeUndefined();
    expect(TECH.ai.order.JAP).toBeUndefined();
    expect(Object.keys(TECH.start)).toHaveLength(17);
  });
});
