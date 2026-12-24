// An army for two oceans (release 2, behind g.flags.twooceans, off as shipped).
//
// The find (the Pacific playtest of 24 December 2026, note J69, and the computer opponent thread's trace of it the
// same day): the computer's America hardly lands on Japan's shores. In the war Brian's playtester fought as Japan it
// had the worth of 20 divisions in October 1941 and of 24 in January 1945, with its treasury full; played by hand it
// had 80 by the end of 1943. It had stopped raising an army altogether.
//
// Why. A staff an ocean away from every enemy raises corps only as far ahead as its ships will carry them (world.ts
// armyIdle: a guard at home and a few months' sailings). The count is of corps, whatever is left in them. When the
// Philippines and the islands fell, what remained of their garrisons was lifted home: the 41st and 51st Divisions of
// the Philippine Army, the North Luzon Force, a base command of a few hundred men. Those rows can never fill up past
// a part of a corps (types.ts `full`), and the ferry (ai.ts) carries nobody under seven tenths of a whole one. So
// they stood on the West Coast for the rest of the war, the home was full by the count, and nothing more was raised:
// for Europe no more than for the Pacific.
//
// With this on, for every computer staff that ships its army across an ocean:
//   - a remnant (a corps that can never be more than TWO.whole of a whole one) stands in the guard at home and is
//     not counted as the army waiting to sail: not in what is raised, nor in what already waits at the quay;
//   - no more is a corps that has crossed the Pacific. As built every corps on a mainland beyond the old chart counted
//     as the army at home, whoever's land it was (that was the Americas alone when the count was written): with six
//     corps at Nikolayevsk and Petropavlovsk and two at Darwin in December 1944 America raised nobody more;
//   - the ocean whose ships have waited longest has the first call on the next corps that forms. As built the Atlantic's
//     quay is always served first, so the Pacific's ships stood empty (their bank full) for years at a time;
//   - the Pacific's army is built up where there is room for one: a harbour that takes only one corps more (an atoll)
//     is passed over for the next on the same lane;
//   - a shore whose sea the enemy's fleet keeps closed three months running gives its place in the landing plan to
//     the next one for three months, as a shore over the staff's risk limit already does (ai.ts hop, HOP_STUCK), and
//     the corps named for it are free for the others meanwhile;
//   - no corps is brought up to a far harbour for a shore whose sea is closed to the troopships that month: the corps
//     stay together at the base, where they make a wave. As built they were sent off one by one, each to the harbour
//     nearest some shore behind Japan's fleet, and stood there on hold for three months.
// Nothing in it follows the calendar, and nothing reads more than the staff read before: its own corps, its own
// harbours and the seas it is told are closed. The player's country is his own to raise and to ship.
//
// With the switch off nothing here is read or written.

import data from '../../data/campaign/twooceans.json';
import type { Corps, Game, Region } from './types';

export const TWO: { whole: number; shut: number; room: number } = data as unknown as { whole: number; shut: number; room: number };

/** The switch as set. */
export const twoOceansOn = (g: Game): boolean => g.flags.twooceans === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. Off takes its marks with it. */
export function setTwoOceans(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.twooceans = 1;
  else {
    delete g.flags.twooceans;
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:hopShut')) delete g.flags[k];
  }
  return twoOceansOn(g) === on;
}

/** A corps that can never fill up to a whole one: with the switch on, a guard at home and no part of the army that sails. */
export const remnant = (g: Game, c: Corps): boolean => twoOceansOn(g) && (c.full ?? 1) < TWO.whole;

/** Ground where a corps of a country's is no longer its army at home: somebody else's, with the switch on (world.ts armyIdle; the ferry's own count of the home army never took it in). */
export const shippedOut = (g: Game, nat: string, r: Region): boolean => twoOceansOn(g) && r.owner !== nat;

/**
 * A month's ocean runs with the one whose ships have waited longest first (ai.ts ferry): its sailings unused, its
 * 'bank', over what its share of the shipping adds to them in a month. Level runs keep their order. The bank stops
 * filling at two corps on either ocean, and the Pacific's quarter of the shipping takes three times as long to fill
 * it: so with both full the Pacific's has waited longer.
 */
export const longestWaiting = <T extends { ocean: string; share: number }>(g: Game, nat: string, runs: T[]): T[] => {
  const waited = (r: T): number => (g.flags[`fy:${nat}:${r.ocean}`] ?? 0) / Math.max(r.share, 1e-6);
  return [...runs].sort((a, b) => waited(b) - waited(a));
};

/** What the switch does as it now stands, for the note under it. */
export const twoOceansHelp = (g: Game): string => (twoOceansOn(g)
  ? 'An army for two oceans is on: computer America goes on raising corps for Europe and the Pacific however many beaten garrisons have come home, sends the next one to the ocean whose ships have waited longest, and tries another shore when a sea stays closed to its ships.'
  : 'An army for two oceans is off: a computer country across the ocean counts every beaten garrison that has come home as part of its army, and stops raising corps when the count is full.');
