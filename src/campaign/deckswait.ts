// Your own carriers wait for you (release 2; the Pacific playtest of 24 December 2026, America's war, note A43).
//
// In that war the player kept the Pacific Carrier Fleet under his own orders, and its page said so: "your admirals
// leave it to you, wherever it is". In August 1943 the month card led with "The Mobile Fleet is struck from the air:
// Five carriers, 1 cruiser and 6 destroyers of the Mobile Fleet are sunk." His admirals had flown the strike as his
// month opened, before he saw the map: "the biggest sea battle of the Pacific war was decided for me, by a staff the
// page says has stepped back, and I never saw the strike card". The admirals who run the navy fly the strike wing of
// every carrier fleet as his month opens (carriers.ts seaStaff, from desks.ts), a kept one too; a wing that has flown
// cannot be given a strike of his own that month, so with the admirals at the navy's desk he could never plan one.
//
// Where this rule reads, the aircraft of a carrier fleet he keeps under his own orders wait for him. The admirals fly
// nothing from it as his month opens; the chief's list says when it has ships in reach that the admirals would strike;
// he plans the strike himself, with its card, from the fleet's aircraft; and if he ends the month with none planned,
// the admirals fly it then, from wherever he has sent the fleet (turn.ts endHuman). Nothing is lost by leaving it to
// them. A computer's carriers, the player's fleets his admirals sail, and a navy he runs wholly by hand are as before.
//
// (Played on 25 December 2026: "It feels like my own decision", and four things to mend. He could not hold the
// aircraft back: the order to rest and refit was his only "no", and his air staff took it away every month. It now
// stands until he changes it (deckstaff.ts decksAtRest). The row for shipping, a strike worth a fifth of a percent of
// a month's production that the admirals fly anyway, is gone; the row that is left opens the strike's own card; and
// where the fleet in reach has carriers the row says so.)
//
// This file is a leaf: the switch, the words and the one question. What waits and what is flown late is deckstaff.ts.
import data from '../../data/campaign/deckswait.json';
import { byHand } from './depth';
import type { Fleet, Game } from './types';

export const DECKSWAIT = data as unknown as {
  says: Record<'on' | 'off' | 'who' | 'rowFleet' | 'rowCarriers' | 'rowHarbour' | 'rowMany' | 'rowTip' | 'whatFleet' | 'whatCarriers' | 'whatHarbour' | 'found' | 'reported' | 'late' | 'atFleet' | 'atHarbour' | 'atTrade', string>;
};

/** The switch as set (the flag 'deckswait'; Options row "Your own carriers wait for you"). */
export const decksWaitSet = (g: Game): boolean => g.flags.deckswait === 1;

/** Sets the switch. */
export function setDecksWait(g: Game, on: boolean): void {
  if (on) g.flags.deckswait = 1;
  else delete g.flags.deckswait;
}

/** True where the rule reads: the switch on, in the grand campaign. */
export const decksWaitOn = (g: Game): boolean => decksWaitSet(g) && g.flags.open === 1;

/**
 * True for a carrier fleet whose aircraft wait for the player where the rule reads: his own, with carriers, kept under
 * his own orders, while his admirals run the navy's desk. (A navy he runs wholly by hand is his already.)
 */
// (Kept under his own orders: navy.ts keptByHand, asked here in its own words so that this file stays a leaf.)
export const decksWait = (g: Game, f: Fleet): boolean => decksWaitOn(g) && f.ships.cv > 0 && f.ordered === true && f.nat === g.human && !byHand(g, f.nat, 'navy');

export const decksWaitSays = (on: boolean): string => (on ? DECKSWAIT.says.on : DECKSWAIT.says.off);
