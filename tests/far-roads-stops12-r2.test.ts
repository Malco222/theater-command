// Japan's war plans leave the history dial's stops 1 and 2 untouched (release 2, src/campaign/roads.ts; the brief of
// 16 December 2026: "Stops 1 and 2 untouched (a test)"). At By the book and Close to history the strike south keeps
// the book's day and history's three enemies. Here a war nobody plays is run on the whole-world map at each of the
// two stops, once with the switch off and once with it on, through the book's strike and three months of its
// landings: the two saves are the same every month but for the switch's own flag, the strike falls the same month
// on America, Britain and the Dutch together, and the rule keeps nothing in the campaign (no road is taken, weighed
// or told). The wars start as the bridge starts them, with the ship list of far-roads-same-save-r2.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { createHash } from 'node:crypto';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { roadTaken, roadsOn, roadsSet } from '../src/campaign/roads';
import { loadGame, saveGame } from '../src/campaign/save';
import { runTurnAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const sha = (text: string): string => createHash('sha256').update(text).digest('hex');
const SEED = 17, MONTHS = 31;
/** The rules that ship ON in Release2Ship.cpp on fdfde960 (its CampaignRule rows with bShips true, in the file's order), copied. */
const SHIP = ['spydroprule', 'spycoverrule', 'spyradiorule', 'dummyrule', 'armsrule', 'swaprule', 'liesrule', 'nicknames', 'marked', 'taskforcerule',
  'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule', 'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule',
  'secondyardrule', 'towntitlesrule', 'bombedbuildingsrule', 'townsgrowrule', 'governorsrule', 'sheltersrule', 'railtownsrule', 'evacworksrule',
  'builderssoldiersrule', 'crewrollrule', 'diaryrule', 'interceptsrule', 'bargainsrule', 'splitsalerule', 'borderwatchrule', 'surplusrule', 'vetcadresrule',
  'rushrule', 'refillrule', 'retrainrule', 'owncorpsrule', 'traitsrule', 'habitsrule', 'handdownrule', 'groupsrule', 'columns', 'logistics:lorryShift',
  'logistics:wagons', 'logistics:dumps', 'seekoncerule', 'rousedrule'];

/** A war nobody plays at a stop of the dial, as the bridge starts it; the switch put on in its first month by the Options row's own act. */
function start(stop: number, on: boolean): Game {
  TC().start({ view: 'grand', human: null, seed: SEED, world: true, history: stop, ship: SHIP.slice() });
  TC().r2Ship(SHIP);
  if (on) expect((TC().act('roadsrule:on') as { ok: boolean }).ok).toBe(true);
  return loadGame((TC().save() as { text: string }).text)!;
}

/** The war's fingerprint each month with the switch's flag struck from the save, the flags the rule kept, and the war itself. */
function play(stop: number, on: boolean): { prints: string[]; kept: string[]; g: Game } {
  const g = start(stop, on);
  expect(g.flags.hist).toBe(stop);
  expect(roadsSet(g)).toBe(on);
  expect(roadsOn(g)).toBe(false);
  const prints: string[] = [], kept = new Set<string>();
  const note = (): void => {
    const copy = loadGame(saveGame(g))!;
    for (const k of Object.keys(copy.flags)) if (k.startsWith('roads')) kept.add(k);
    delete copy.flags.roads;
    prints.push(sha(saveGame(copy)));
  };
  note();
  for (let m = 0; m < MONTHS; m++) { runTurnAI(g); note(); }
  return { prints, kept: [...kept], g };
}

describe('Japan\'s war plans, switched on, changes nothing at the stops that keep the book', () => {
  for (const stop of [1, 2]) {
    it(`stop ${stop}: the same save every month for thirty-one months but for the switch's flag, and the book's strike south on all three`, () => {
      const off = play(stop, false), on = play(stop, true);
      expect(off.kept).toEqual([]);
      expect(on.kept).toEqual(['roads']);
      expect(on.prints).toEqual(off.prints);
      expect(new Set(off.prints).size).toBe(MONTHS + 1);
      // The strike south fell by the book in both, the same month, on history's three (the Dutch fallen, their Indies in British keeping).
      const struck = off.g.flags['st:done:JAP:south'];
      expect(struck).toBeGreaterThan(20);
      expect(struck).toBeLessThanOrEqual(MONTHS - 2);
      expect(on.g.flags['st:done:JAP:south']).toBe(struck);
      for (const g of [off.g, on.g]) {
        expect(roadTaken(g)).toBeNull();
        for (const e of ['USA', 'UK']) expect(g.nations.JAP.atWar, e).toContain(e);
        expect(Math.max(g.flags['war:JAP:USA'] ?? 0, g.flags['war:USA:JAP'] ?? 0)).toBe(Math.max(g.flags['war:JAP:UK'] ?? 0, g.flags['war:UK:JAP'] ?? 0));
      }
    }, 1200000);
  }
});
