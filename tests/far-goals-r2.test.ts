// Release 2: goals for the twelve seats of the whole world that had nothing to win (data/campaign/far-goals.json, laid
// by far-rows.ts while the far side is on). Brian's pick of 22 December 2026 gave the 51 countries of his map
// something to play for; Japan had its goals from November. The kinds of check, and how a goal is judged, are pinned
// in small-goals-r2.test.ts: here it is only that the rows fit the whole map and ask for something the player does.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import { rowById } from '../src/campaign/bargains';
import { FAR_LAID } from '../src/campaign/far-rows';
import { GOALS, GOAL_KEYS, SHARED, goalChecks, goalEnds, goalOf, goalState, openGoals } from '../src/campaign/goals';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Page { headline: string; sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] }

const OWN = ['AUS', 'CHN', 'MAN', 'MGL', 'NZL', 'SAF', 'THA'], SMALL = ['AFG', 'LBR', 'NEP', 'SAU', 'YEM'];
let base: Game;
let seats: string[];

/** The first day of the whole world with another country in the seat. */
function seat(nat: string): Game {
  const g = structuredClone(base);
  for (const k of Object.keys(g.flags)) if (k.startsWith('goal:')) delete g.flags[k];
  g.human = nat;
  openGoals(g, nat, 1);
  return g;
}

beforeAll(() => {
  seats = (TC().grand(1, 7, true) as { nations: { nat: string }[] }).nations.map((n) => n.nat);
  TC().start({ human: 'THA', view: 'grand', seed: 7, world: true, ship: ['bargainsrule'] });
  TC().r2Ship(['bargainsrule']);
  base = loadGame((TC().save() as { text: string }).text)! as Game;
}, 180000);

describe('goals for the whole world\'s other seats', () => {
  it('leave no seat of the whole map without something to win', () => {
    expect(FAR_LAID).toContain('far-goals');
    expect(seats.length).toBe(64);
    expect(seats.filter((n) => !GOALS[n] && !SHARED.nations.includes(n))).toEqual([]);
    for (const n of OWN) expect(Object.keys(GOALS[n]).sort(), n).toEqual([...GOAL_KEYS].sort());
    for (const n of SMALL) expect(SHARED.nations.filter((x) => x === n), n).toEqual([n]);
    expect(SHARED.nations.filter((n) => GOALS[n])).toEqual([]);
  });

  it('name places, countries and contracts of this map, with one time limit each', () => {
    for (const nat of [...OWN, ...SMALL]) {
      const g = seat(nat);
      for (const key of GOAL_KEYS) {
        const goal = goalOf(g, nat, key)!, at = `${nat} ${key}`;
        expect(goalState(g, key), at).toBe('open');
        expect(`${goal.title} ${goal.text}`, at).not.toMatch(/[{}]/);
        for (const name of [...(goal.hold ?? []), ...(goal.own ?? [])]) expect(g.byName[name], `${at}: ${name}`).toBeDefined();
        // (every place asked for is named in the sentence the player reads, and so is every count)
        for (const name of goal.own ?? []) if (!goal.text.includes(name)) expect(key, `${at}: ${name} is not in the words`).toBe('none');
        if (goal.div !== undefined && OWN.includes(nat)) expect(goal.text, at).toContain(`${goal.div} divisions`);
        for (const id of [...(goal.beaten ?? []), ...(goal.ashore?.in ?? [])]) expect(g.nations[id], `${at}: ${id}`).toBeDefined();
        for (const id of goal.trade ?? []) expect(rowById(g, id)?.seller, `${at}: ${id}`).toBe(nat);
        expect([goal.by, goal.until, goal.outlast].filter((x) => x !== undefined).length, at).toBe(1);
      }
      expect(goalEnds(goalOf(g, nat, 'short')!), nat).toBeLessThanOrEqual(goalEnds(goalOf(g, nat, 'long')!));
    }
  });

  it('are none of them in hand on the first day', () => {
    for (const nat of [...OWN, ...SMALL]) {
      const g = seat(nat);
      for (const key of GOAL_KEYS) expect(goalChecks(g, nat, goalOf(g, nat, key)!).every((c) => c.done), `${nat} ${key}`).toBe(false);
    }
  });

  it('stand on the objectives page of the seat, three campaigns with their time and what each still needs', () => {
    TC().start({ human: 'CHN', view: 'grand', seed: 7, world: true });
    const p = TC().page('goals') as Page;
    expect(p.sections.length).toBe(3);
    const said = JSON.stringify(p);
    for (const key of GOAL_KEYS) expect(said).toContain(GOALS.CHN[key]!.title.toUpperCase());
    expect(said).not.toMatch(/undefined|NaN|\[object/);
  }, 120000);

  // (The Pacific thread's China played by hand, 26 December 2026: "THE MOUNTAINS HOLD: THE CHANCE IS GONE" stood over
  // three facts that all read "done". The card shows three facts, and the fourth thing the campaign asks, 72 divisions
  // under arms, was the one not done.)
  it('say on the card of a campaign lost what was not done first, and how far the count got', () => {
    const row = GOALS.CHN.short!, until = row.until;
    try {
      // (Decided when the second month opens instead of January 1942: a goal whose time is past on the first day is not in play.)
      row.until = 1;
      TC().start({ human: 'CHN', view: 'grand', seed: 7, world: true });
      const e = TC().endMonth() as { announce: { title: string; text: string; facts?: { label: string; value: string }[] }[] };
      const card = e.announce.find((c) => c.title === 'THE MOUNTAINS HOLD: THE CHANCE IS GONE');
      expect(card).toBeTruthy();
      expect(card!.text).toBe('Chungking, Changsha and Kunming are under your flag when 1942 opens, with 72 divisions under arms. It was not to be: the short campaign is lost.');
      expect(card!.facts!.length).toBe(3);
      expect(card!.facts![0].label).toBe('72 divisions under arms');
      expect(card!.facts![0].value).toMatch(/^only \d+$/);
      expect(Number(card!.facts![0].value.slice(5))).toBeLessThan(72);
      expect(card!.facts!.slice(1)).toEqual([{ label: 'Chungking', value: 'done' }, { label: 'Changsha', value: 'done' }]);
    } finally { row.until = until; }
  }, 180000);
});
