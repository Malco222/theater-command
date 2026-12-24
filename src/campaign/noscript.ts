// Anything goes has no script (release 2; Brian, 24 December 2026 13:01Z: "In the anything goes version, make sure the
// historical parts you keep bringing up about when countries actually attack as well as the size of their armies. Don't
// apply to that. I want that game mode to be like a sandbox where it's completely different and not tied to historical
// timelines and events.").
//
// This leaf holds the switch and nothing else, and imports types alone, so any file of the rules can ask it whatever
// order they load in. It answers yes only in a grand campaign played at the last stop of the history dial (Anything
// goes) with the switch on: at stops 1 to 4, in the scenarios, and with the switch off, every gate that asks it stands
// as it stood, and a saved war goes on to the letter.
//
//   noScript(g)   true where nothing may be read off history's calendar or history's army lists. A dated gate asks it
//                 and opens; what stands in the date's place is that gate's own affair (forces, money, a chance).
//
// The strengths every country starts with there, and how armies then grow, are in sandbox.ts and data/campaign/sandbox.json.

import type { Game } from './types';

const K = 'noscript';
/** The last stop of the history dial, Anything goes (history.json). */
export const ANYTHING = 5;

/** The switch as it stands in this campaign, whatever stop it is played at. */
export const noscriptSet = (g: Game): boolean => g.flags[K] === 1;
/** True where no gate may be read off history's calendar: the switch on, in a grand campaign at Anything goes. */
export const noScript = (g: Game): boolean => g.flags[K] === 1 && g.flags.open === 1 && g.flags.hist === ANYTHING;
