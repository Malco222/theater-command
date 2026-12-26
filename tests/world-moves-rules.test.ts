// The rules' half of tc.UI.WorldMoves (release 2, the 3D game; its own half is held by world-moves.test.ts). Late in a war
// on the whole world a month's end takes seconds. Between two countries the rules tell the game how many have had their
// month, and END THE MONTH counts them: "31 of 62 countries", with a line under it that goes by how long they take. Held
// here: the count is right, it changes no war, and a fault in the listener stays outside the rules.
import { afterEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const world = globalThis as Record<string, unknown>;
// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = world.TC as any;

/** Three months ended from January 1940 on, and the war after them as its save tells it. */
function played(listener?: unknown): { save: string; steps: number[] } {
  if (listener === undefined) delete world.TC_HOST_MONTH_PROGRESS;
  else world.TC_HOST_MONTH_PROGRESS = listener;
  TC.start({ view: 'grand', human: 'SWE', from: 5, seed: 1 });
  const steps = [0, 0, 0].map(() => TC.endMonth().steps.length as number);
  return { save: TC.save().text as string, steps };
}

afterEach(() => { delete world.TC_HOST_MONTH_PROGRESS; });

describe('the countries counted while a month is played', () => {
  it('counts from none to all of them, one at a time, each month anew', () => {
    const told: [number, number, number][] = [];
    played((moved: number, of: number, share: number) => { told.push([moved, of, share]); });
    const months: [number, number, number][][] = [];
    for (const t of told) {
      if (t[0] === 0) months.push([]);
      months[months.length - 1].push(t);
    }
    // (first the war's opening, played up to his own first month: only those before him. The game shows no count then.)
    expect(months).toHaveLength(4);
    for (const month of months.slice(1)) {
      const of = month[0][1];
      expect(of).toBeGreaterThan(20);
      expect(month.map(([moved]) => moved)).toEqual(Array.from({ length: month.length }, (_, k) => k));
      expect(month.every(([, all]) => all === of)).toBe(true);
      // (all of them, but for a country that fell before its turn came)
      expect(month[month.length - 1][0]).toBeGreaterThanOrEqual(of - 2);
      // The wait's share, whole thousandths, goes up with every country, a great power's step far longer than a small one's.
      const shares = month.map(([, , share]) => share);
      const steps = shares.slice(1).map((share, k) => share - shares[k]);
      expect(shares[0]).toBe(0);
      expect(shares.every((share) => Number.isInteger(share) && share <= 1000)).toBe(true);
      expect(Math.min(...steps)).toBeGreaterThan(0);
      expect(Math.max(...steps)).toBeGreaterThan(5 * Math.min(...steps));
      if (month.length === of + 1) expect(shares[shares.length - 1]).toBe(1000);
    }
  });

  it('is the same war to the letter with a listener, with none, and with one that fails', () => {
    const none = played();
    expect(none.steps.some((n) => n > 0)).toBe(true);
    expect(played(() => 'an answer nobody reads')).toEqual(none);
    expect(played(() => { throw new Error('the picture is gone'); })).toEqual(none);
    expect(played('not a function')).toEqual(none);
  });
});
