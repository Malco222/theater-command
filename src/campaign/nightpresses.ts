// The new presses and habits of the newcomer's night playtest (26 December 2026), each with a line of its own in
// data/campaign/nightpresses.json. They were built while Brian slept and are not his picks, so each can be taken out
// without undoing a commit: its line is set to false and the rules' bundle built again. (No row of the Options screen:
// they are small, and he is told of them in the morning.)
import NIGHT_ from '../../data/campaign/nightpresses.json';

export const NIGHT = NIGHT_ as {
  /** MOVE THE ARMY, HELD UP ON THE WAY: SEND THE ENGINEERS to a blown bridge (Rules/moves-jams.ts). Without it the row says what is down and who could mend it. */
  engineers: boolean;
  /** The same section: MOVE n CORPS ON out of a full province. */
  moveon: boolean;
  /** SHORES YOU COULD LAND ON: SEND AN AGENT TO LOOK at a shore nobody has seen (Rules/moves-look.ts). */
  agent: boolean;
  /** The same section: the shores a fleet of his could open, with SEND THE FLEET FIRST (seafirst.ts). Without it they stand among those not listed. */
  fleetfirst: boolean;
  /** A GENERAL AWAITS A COMMAND opens a page with one button for all of them (Rules/commands-page.ts). Without it the row opens GENERALS, as before. */
  generals: boolean;
  /** Engineers on the quay sail with a landing at a harbour the enemy is likely to wreck (goodshores.ts). Without it the row and the card still say so. */
  sappersalong: boolean;
  /** Fleets his admirals run stay behind his troops ashore, so that their supplies come in (navy.ts feeds). */
  beachfleet: boolean;
  /** SEND THEM BY SEA offers a foothold with a road to the enemy's capital the next corps while it has room (seareserves.ts). */
  foothold: boolean;
  /** The chief's list says how many months a campaign has left while it waits for a war that is his to start (campaign-bridge.ts clockRow). */
  clock: boolean;
  /** A player's Japan at war: MOVE THE ARMY has a row and a button for each landing its southern army was gathered for (Rules/moves-plan.ts). Without it the forces stand on the page's list of shores with everybody else. */
  planned: boolean;
  /** HELP FOR A TOWN IN DANGER: SHIP THESE n, for a town no road brings help to in time (Rules/moves-ship-help.ts). Without it the list's row still says how many could come by sea, and from where. */
  shiphelp: boolean;
};
