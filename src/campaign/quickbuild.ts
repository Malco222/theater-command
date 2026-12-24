// Quick building (release 2; Brian, 24 December 2026, 13:02Z to 13:10Z: "I want the player to be able to build what they
// want based on how they want to attack or defend", "one, two and three turns max", "some of the larger cities should be
// able to make multiple units at one time", "I also don't want every smaller country to not have a factory or the ability
// to make a factory so they can't get better units"). The numbers are in data/campaign/quickbuild.json.
//
// This leaf holds the switch, the numbers and what follows from them alone; it imports types and data only, so any file
// of the rules can ask it whatever order they load in. Where things are built (a city's lines) is in lines.ts.
//
//   - Every order takes one, two or three turns, a better unit one more than its simpler kin (13:21Z: "heavy tanks or
//     advanced units take 1 more turn"); battleships and carriers six.
//   - A factory builds one thing at a time, a town trains one unit of foot or crews at a time, a shipyard has as many
//     slips as its level: a big city builds several at once, and a turn faster.
//   - Trucks, guns, tanks and fighters need one factory, bombers and heavy tanks two.
//   - Every country starts with a factory, and may build more, cheaply while it has few.
//   - Every country can raise heavy tanks, not Germany alone, once it has researched them.
//   - The research that unlocks a unit takes three turns. Tanks can be bought abroad ready-made.
//   - A captured town's factories work for the country that holds it, once the town has settled.
//
// One rule for every country, the computer's too. Off, nothing of it is read and a saved war goes on to the letter.

import data from '../../data/campaign/quickbuild.json';
import type { Game, Kind } from './types';

export const QUICK = data as unknown as {
  most: number;
  turns: Record<string, number>;
  special: number;
  needs: Record<string, number>;
  heavy: { factories: number; tech: string; unit: { id: string; label: string; word: string; kind: Kind; divs: number; cost: number; months: number; most: number; attack: number; defence: number; text: string } };
  big: { factories: number; faster: number };
  research: number;
  roads: Record<string, number>;
  first: { cost: number; step: number };
  start: { factories: number; chest: number };
  court: { all: number; player: number; also: string[] };
  abroad: { price: number; divs: number; turns: number };
  harbours: string[];
  history: number;
};

/** The switch 'Quick building': a grand campaign with the flag set. */
export const quick = (g: Game): boolean => g.flags.quick === 1 && g.flags.open === 1;

/** The turns an order of this kind takes: `was`, its old time, with the switch off. */
export const quickTurns = (g: Game, item: string, was: number): number => (quick(g) ? QUICK.turns[item] ?? Math.min(was, QUICK.most) : was);

/** The factories a city must have to build this: `was`, as it stood, with the switch off. */
export const quickNeeds = (g: Game, item: string, was: number): number => (quick(g) ? QUICK.needs[item] ?? was : was);

/**
 * True where a country's aircraft works are its factories, whatever the record says of its aircraft industry (ruling
 * 213(d)'s months). At the strictest stops of the history dial the record still decides, as it does for the rest.
 */
export const worksAreFactories = (g: Game): boolean => quick(g) && (g.flags.hist ?? QUICK.history) >= QUICK.history;

/** The turns one of a nation's special formations takes: one more than its kind (heavy tanks beside tanks, Guards beside infantry). */
export const specialTurns = (g: Game, kind: string, was: number): number => (quick(g) ? Math.min(QUICK.most, (QUICK.turns[kind] ?? was) + QUICK.special) : was);
