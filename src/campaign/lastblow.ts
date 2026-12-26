// The province that ends a war (release 2; the second night of whole campaigns, 26 December 2026).
//
// Japan had taken Chungking by August 1940 and beaten the last Chinese corps soon after. From October to the next September
// its list had one row, THE ROAD TO CHENGTU IS OPEN, which said that an army there would go hungry; the staff's press left
// the place alone for the same reason, and eleven months went by with 87 corps standing still until China wore out by
// itself. One corps sent into the empty province ended the war the same day. In a second war of Japan's it was the same for
// seven months. So whoever offers ground reads here whether its loss is the one the enemy cannot bear.
//
// The question is the fall's own check (game.ts collapseTo), asked as if the province were his today. It changes nothing.
import { atWar, collapseTo, homeOf } from './game';
import type { Game } from './types';

/** The enemy that gives up the moment this province is in his hands, or null: it would fight on, or gives up as things stand. */
export function lastBlow(g: Game, me: string, to: number): string | null {
  const r = g.regions[to], nat = r ? homeOf(g, r) : null, was = r?.ctrl;
  if (!nat || nat === g.human || !g.nations[nat]?.alive || !atWar(g, me, nat) || !atWar(g, me, was) || collapseTo(g, nat, me)) return null;
  r.ctrl = me;
  try { return collapseTo(g, nat, me) ? nat : null; } finally { r.ctrl = was; }
}
