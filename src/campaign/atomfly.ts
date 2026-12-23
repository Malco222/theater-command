// The atomic project's one hook into the air war, kept in a file of its own that imports nothing but types.
//
// turn.ts sets `raid` as it loads, and atom.ts calls it when a staff's armed strike flies. While the hook lived in atom.ts
// the order the files happened to load in decided whether it existed yet: a test that reached atom.ts first (through
// airwar.ts) met turn.ts halfway and failed with "Cannot set properties of undefined", and about twenty air test files
// could not load at all. A file with no imports of its own is always whole before anything that reads it, whatever the
// order, so the hook is here now. The game itself loads through the bridge and was never affected.
import type { Game } from './types';

/** Hooked by turn.ts: flies a staff's armed raid at once through the air war's own raid (airwar.ts launchRaid). */
export const atomFly: { raid?: (g: Game, nat: string, region: number, groups: number[]) => boolean } = {};
