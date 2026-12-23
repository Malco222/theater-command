// Release 2: a wider call-up on the whole world (src/campaign/wider.ts): the seats whose reserve could never fill one
// division, Manchukuo and Mongolia among them, can raise an army if they pay for it.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import { menLeft, menPer, MANPOWER } from '../src/campaign/manpower';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { WIDER, callWider, setWider, widerView } from '../src/campaign/wider';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
let base: Game;

beforeAll(() => {
  TC().start({ human: 'MAN', view: 'grand', seed: 7, world: true, ship: [] });
  base = loadGame((TC().save() as { text: string }).text)! as Game;
}, 180000);

const as = (nat: string): Game => { const g = structuredClone(base); g.human = nat; g.nations[nat].pc = 10; setWider(g, true); return g; };

describe('a wider call-up on the whole world', () => {
  it('has the people of every country but the great powers', () => {
    const none = (TC().grand(1, 7, true) as { nations: { nat: string }[] }).nations.map((n) => n.nat).filter((nat) => WIDER.people[nat] === undefined);
    expect(none.sort()).toEqual(['FRA', 'GER', 'ITA', 'JAP', 'SOV', 'UK', 'USA']);
  });

  it('gives Manchukuo the men for two divisions where its reserve could not fill one', () => {
    const g = as('MAN');
    expect(menLeft(g, 'MAN')).toBeLessThanOrEqual(1);
    expect(MANPOWER.class.MAN).toBeLessThan(0.05);
    expect(callWider(g)).toBe(30000);
    expect(menLeft(g, 'MAN')).toBeGreaterThan(2);
  });

  it('asks a small people for less, by how many they are', () => {
    expect(widerView(as('NZL'))!.men).toBe(16300);
    expect(widerView(as('MGL'))!.men).toBe(8200);
    expect(widerView(as('AUS'))!.men).toBe(30000);
    // New Zealand pays three in a hundred of its income for each call, Manchukuo hardly anything but the capital.
    expect(widerView(as('NZL'))!.loses).toBeCloseTo(3, 5);
    expect(widerView(as('MAN'))!.loses).toBeLessThan(0.2);
  });

  it('counts China\'s men at its own scale', () => {
    const g = as('CHN'), was = menLeft(g, 'CHN');
    const men = callWider(g);
    expect(men).toBeCloseTo(2 * menPer('CHN'), -3);
    expect(menLeft(g, 'CHN') - was).toBeCloseTo(2, 1);
  });
});
