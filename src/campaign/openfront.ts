// Armies go where they can advance (release 2, behind g.flags.openfront; on in the ship list since 26 December 2026 by this thread's choice for Brian on his word that night, his to drop).
//
// The find (the computer opponent thread, 26 December 2026, from a late World Domination war played on with every
// seat a computer's): a computer Soviet Union with 464 divisions, at war with Britain, stood at 51 in a hundred of
// the world for ten months, trading four or five provinces a month with a dozen British divisions. A staff closing
// up to the front (ai.ts advance) sends each corps to the nearest province of its own that touches enemy ground,
// whether its army may enter that ground or not; and beyond Europe an army enters no province its stores could not
// reach by road (game.ts pastStores: three provinces past a railway or a harbour, cutoff.json). So 165 of its free
// divisions stood in provinces whose every enemy neighbour lay beyond its stores (Bhamo 19, Fort-Lamy 14, Ndele 14,
// Mongo 14, Lungchow 13, Poseh 13), 40 on the stretches where the war could move, and six harbours and cities at
// the edge of that war were held by one corps each, which a main effort does not let leave its place empty
// (ai.ts lastGuard) while empty enemy ground lay in front of it.
//
// The rule: for a computer country, an enemy province beyond its stores with no enemy troops in it draws nobody
// when its army closes up to the front. A stretch of front whose every enemy province is such ground is no front
// for closing up: whoever stands there is behind the front and closes up to the nearest stretch where the army can
// advance or where enemy troops face it. An enemy province beyond the stores where enemy troops stand draws the
// army as before (the first form let it draw nobody either: in eleven ordinary wars Britain then lost a colony
// province here and there, its troops gone from a border the enemy still stood behind); so does one where a dummy
// army of the player's stands that the staff takes for an army (staffchecks.ts). The defence is as it was:
// an enemy corps that comes beside any ground is answered (ai.ts defend). Nothing else is touched: which provinces
// an army may enter, what it attacks, at what odds.
import data from '../../data/campaign/openfront.json';
import type { Game } from './types';

export const OPENFRONT = data as unknown as { leave: string[] };

/** True while the rule is on in this war (the far side's wars only: beyond Europe is where stores end). */
export const openFrontOn = (g: Game): boolean => g.flags.open === 1 && g.flags.openfront === 1;

/** Throws the switch. It keeps nothing of its own in the save, so off is as if it had never been on. Returns whether the war now reads as asked. */
export function setOpenFront(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.openfront = 1; else delete g.flags.openfront;
  return openFrontOn(g) === on;
}

/** Whether the rule serves this country: on, a computer's, alive, not left alone. */
export const openFrontFor = (g: Game, nat: string): boolean => openFrontOn(g) && nat !== g.human && !OPENFRONT.leave.includes(nat) && !!g.nations[nat]?.alive;

/** The Options row's words. */
export function openFrontHelp(g: Game): string {
  return openFrontOn(g)
    ? 'On. A computer country sends its armies to the borders where they can advance or where enemy troops face them, not to empty borders it cannot supply an advance across.'
    : 'Off. A computer country sends its armies to the nearest border, even an empty one it cannot supply an advance across.';
}
