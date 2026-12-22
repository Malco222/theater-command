// ODDS-4 (the land playtest of 15 December 2026; known fault of 27 November 07:50Z): the attack card's anti-tank guns
// and the tanks' armour edge went by the calendar year. Two tank corps against two infantry corps, both of the same kit,
// read better than 2 to 1 in 1940 and worse than even in 1944, from the year alone. The campaign card's switch
// "Anti-tank guns by research" (gunsbyresearchrule, ON in release 2) puts each defending corps' own guns at the step
// its nation has researched and measures the attacker's tank rows against the rows that step was written against.
// Off is today's card to the figure.
import { describe, expect, it } from 'vitest';
import { customSandbox, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { previewAttack } from '../src/campaign/turn';
import { gunRung, gunsByResearchOn, setGunsByResearch, SUPPORT } from '../src/campaign/support';
import { createGame } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const turnOf = (year: number, month: number): number => { const t = (year - 1939) * 12 + (month - 1) - 7; return t >= 1 ? t : t + 12; };
const side = (nat: string, kit: number, buys: Record<string, number>) => ({ nat, kit, train: 1, buys });
const spec = (me: ReturnType<typeof side>, them: ReturnType<typeof side>): CustomSpec => ({ domain: 'land', place: 'pomorze', size: 'great', role: 'att', seed: 1, me, them }) as CustomSpec;
const YEARS = [1939, 1940, 1941, 1942, 1943, 1944, 1945];
/** The card's odds for that battle in September of each year, the switch as given. */
const byYear = (s: CustomSpec, on: boolean): number[] => YEARS.map((y) => {
  const box = customSandbox(s)!;
  if (on) expect(setGunsByResearch(box.g, true)).toBe(true);
  box.g.turn = turnOf(y, 9);
  return Math.round(previewAttack(box.g, box.att, box.target)!.odds * 1000) / 1000;
});

const TANKS = spec(side('GER', 3, { arm: 2 }), side('FRA', 3, { inf: 2 }));
const OLD_TANKS = spec(side('GER', 1, { arm: 2 }), side('FRA', 3, { inf: 2 }));
const NEW_TANKS = spec(side('GER', 4, { arm: 2 }), side('FRA', 1, { inf: 2 }));
const MIXED = spec(side('GER', 3, { arm: 1, inf: 2 }), side('FRA', 3, { inf: 2 }));

describe('Anti-tank guns by research, off: today\'s card to the figure', () => {
  it('the playtester\'s card by year (2 tank corps against 2 infantry corps at kit 3) and three more', () => {
    expect(byYear(TANKS, false)).toEqual([2.105, 2.105, 1.615, 1.152, 0.998, 0.807, 0.807]);
    expect(byYear(OLD_TANKS, false)).toEqual([1.302, 1.302, 0.958, 0.647, 0.544, 0.417, 0.417]);
    expect(byYear(NEW_TANKS, false)).toEqual([2.353, 2.353, 2.269, 1.709, 1.522, 1.288, 1.288]);
    expect(byYear(MIXED, false)).toEqual([1.99, 1.99, 1.93, 1.867, 1.845, 1.816, 1.816]);
  });
});

describe('Anti-tank guns by research, on: by the armies\' own research, never the year', () => {
  it('the same battle at the same kit reads the same in every year', () => {
    expect(byYear(TANKS, true)).toEqual(YEARS.map(() => 1.615));
    expect(byYear(MIXED, true)).toEqual(YEARS.map(() => 1.93));
  });
  it('better tanks against older guns win more of their edge back, and older tanks against newer guns less', () => {
    const [older, same, newer] = [byYear(OLD_TANKS, true)[0], byYear(TANKS, true)[0], byYear(NEW_TANKS, true)[0]];
    expect(older).toBe(0.958);
    expect(newer).toBe(2.353);
    expect(older).toBeLessThan(same);
    expect(same).toBeLessThan(newer);
  });
  it('a corps stands on the highest rung its nation holds: Anti-tank guns, then Submachine guns and mortars', () => {
    expect(SUPPORT.antiTank.rungs).toEqual([['antitank', 1939], ['smg', 1941]]);
    const rung = (kit: number) => { const box = customSandbox(spec(side('GER', 3, { arm: 2 }), side('FRA', kit, { inf: 2 })))!; return gunRung(box.g, 'FRA'); };
    expect(rung(1)).toEqual({ step: [0, 0.2], against: 0 });
    expect(rung(2)).toEqual({ step: [0.2, 0.5], against: 1 });
    expect(rung(4)).toEqual({ step: [0.2, 0.5], against: 1 });
    // (a nation with neither row has no guns of its own)
    const box = customSandbox(TANKS)!;
    box.g.nations.FRA.tech!.done = box.g.nations.FRA.tech!.done.filter((id) => id !== 'antitank' && id !== 'smg');
    expect(gunRung(box.g, 'FRA')).toBeNull();
  });
});

describe('the switch', () => {
  it('is the grand campaign\'s only, and set in any month', () => {
    const g: Game = createGame(5, 'GER');
    expect(setGunsByResearch(g, true)).toBe(false);
    const box = customSandbox(TANKS)!;
    expect(gunsByResearchOn(box.g)).toBe(false);
    expect(setGunsByResearch(box.g, true)).toBe(true);
    expect(setGunsByResearch(box.g, false)).toBe(false);
    expect(box.g.flags.gunsByResearch).toBeUndefined();
  });
  it('the 3D ship list turns it on once, the Options row turns it off, and it stays off', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 11 });
    const read = (): Game => loadGame((TC().save() as { text: string }).text)!;
    expect(gunsByResearchOn(read())).toBe(false);
    expect(TC().r2Ship(['gunsbyresearchrule'])).not.toBeNull();
    expect(gunsByResearchOn(read())).toBe(true);
    const r = TC().act('gunsbyresearchrule:off') as { ok: boolean; view: { gunsByResearch: boolean } };
    expect(r.ok).toBe(true);
    expect(r.view.gunsByResearch).toBe(false);
    expect(TC().r2Ship(['gunsbyresearchrule'])).toBeNull();
    expect(gunsByResearchOn(read())).toBe(false);
  });
});
