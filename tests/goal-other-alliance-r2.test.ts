// A goal's town in the hands of the other alliance (the newcomer's playtest of 26 December 2026, night round): Italy, at
// peace beside Germany, read of Cairo "it counts the day the United Kingdom is your ally". A war is the way there.
import { describe, expect, it } from 'vitest';
import { AIMS } from '../src/campaign/aims';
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

/** A country at peace in the given month of its campaign, with an aim open beside its goal. */
const peaceful = (nat: string, turn: number): Game => {
  TC().start({ human: nat, view: 'grand', seed: 4, world: true, level: 'colonel', depth: 'theatre' });
  const g = loadGame((TC().save() as { text: string }).text)! as Game;
  g.turn = turn;
  for (const k of ['aim:at', 'aim:end', 'aim:peace']) delete g.flags[k];
  Object.assign(g.flags, { 'aim:on': 1, 'aim:open': 1, 'aim:row': AIMS.ladder.find((r) => r.id === 'research')!.n, 'aim:need': 90, 'aim:laid': turn, 'aim:by': turn + 6 });
  return g;
};
/** The same, with that country's enemy to be a quarter as strong as it was. */
const stronger = (nat: string, turn: number, foe: string): Game => { const g = peaceful(nat, turn); for (const c of g.corps) if (c.nat === foe) c.divs /= 4; return g; };
const told = (g: Game): { t: string; tip: string } | undefined => {
  TC().load(saveGame(g));
  return (TC().view() as { todo: { t: string; tip: string }[] }).todo.find((r) => /^(LAST OBJECTIVE|YOUR GOAL)/.test(r.t));
};

// The Soviet Union by hand, the same night: Finland beaten in August 1940, then thirteen quiet months in which nothing said that
// the long campaign, "Berlin is in Allied hands", waits for a war of the player's own.
describe('a great power at peace whose campaign asks for a city of the other side', () => {
  it('reads of that war on its goals page', () => {
    TC().load(saveGame(peaceful('SOV', 14)));
    expect(line('Berlin')).toBe('Held by Germany, one of the Axis powers: it counts the day you take it. That war is yours to start, in DIPLOMACY.');
  }, 60000);
  it('is told of it on the list after a year, once its army is as large as theirs', () => {
    const row = told(stronger('SOV', 14, 'GER'))!;
    expect(row.t).toBe('LAST OBJECTIVE: BERLIN');
    expect(row.tip).toContain('That war is yours to start: open DIPLOMACY.');
    expect(row.tip).toMatch(/Germany has \d+ divisions in the field to your \d+, and yours have nobody to fight\.$/);
    const weak = peaceful('SOV', 14);
    for (const c of weak.corps) if (c.nat === 'SOV') c.divs /= 10;
    expect(told(weak)).toBeUndefined();
  }, 60000);
  it('is left alone in its first year', () => { expect(told(stronger('SOV', 12, 'GER'))).toBeUndefined(); }, 60000);
  // (24 December 2026: "neutral America is not told to march on Paris".)
  it('says nothing to a neutral America of Paris, which France holds', () => { expect(told(stronger('USA', 14, 'FRA'))).toBeUndefined(); }, 60000);
});
