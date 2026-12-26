// A goal's town in the hands of the other alliance (the newcomer's playtest of 26 December 2026, night round): Italy, at
// peace beside Germany, read of Cairo "it counts the day the United Kingdom is your ally". A war is the way there.
import { describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const line = (town: string): string => {
  const p = TC().page('goals') as { sections: { rows: { title: string; lines: string[] }[] }[] };
  return p.sections.flatMap((x) => x.rows).find((r) => r.title.endsWith(town))!.lines.join(' ');
};
const italy = (align: 'axis' | 'leaning_axis' | 'independent'): void => {
  TC().start({ human: 'ITA', view: 'grand', seed: 4, world: true, level: 'colonel', depth: 'theatre' });
  const g = loadGame((TC().save() as { text: string }).text)! as Game;
  g.nations.ITA.align = align;
  TC().load(saveGame(g));
};

describe('a town of a goal that the other alliance holds', () => {
  it('counts the day he takes it, and the page says where that war begins', () => {
    italy('axis');
    expect(line('Cairo')).toBe('Held by the United Kingdom, of the other alliance: it counts the day you take it. That war is yours to start, in DIPLOMACY.');
    expect(line('Athens')).toBe('Held by Greece, no enemy of yours: it counts the day Greece is your ally, or the day you take it in a war of your own.');
  }, 60000);
  // (Japan, October 1940: Singapore, Batavia and Palembang "count the day the United Kingdom is your ally", with the southern army waiting to be called.)
  it('is said too of a country that leans to one side', () => {
    italy('leaning_axis');
    expect(line('Cairo')).toBe('Held by the United Kingdom, one of the Allies: it counts the day you take it. That war is yours to start, in DIPLOMACY.');
  }, 60000);
  it('is said as before of a country that stands apart from both', () => {
    italy('independent');
    expect(line('Cairo')).toBe('Held by the United Kingdom, no enemy of yours: it counts the day the United Kingdom is your ally.');
  }, 60000);
});
