/**
 * The word a land battle's result is told by. Display only: no rule reads it.
 *
 * The campaign playtest of 24 December 2026: 51 of its 73 wins were called "Heroic victory", 40 of them on ground the
 * attack card had promised at nine in ten or better, because the rules' level (game.ts, `BattleReport.level`) goes by how
 * far the battle was won and never by who was the stronger. The level itself stays as it is: captured kit, stories and
 * the generals' names read it. What the player reads keeps "Heroic victory" for a win against the odds, by the men each
 * side brought as the report has them, which are the figures his attack card and his result card show him: the attackers
 * beat at least half as many men again as they brought. Any other win as great is a "Decisive victory". Every other
 * level is told as it stands.
 *
 * (Why by the men and not by the rules' own odds: read on three of the playtest's saved wars, 115 wins that great, none
 * was fought below 1.6 to 1 by the rules' weighing, and an attack is an even chance at 1.2 to 1: a word kept for odds
 * against him would never be said. And why half as many again and not one man fewer: the Somme of that playtest, 25,290
 * against 26,062 at 10 to 1, is two armies of a size; Pomorze, one armoured corps of 29,580 through 87,394 Poles, is the
 * day the word is for. Of those 115 it is said of 8.)
 *
 * (Of the attack alone: the rules' level is the attacker's, and no land report of the campaign calls a defence heroic.)
 */
import type { BattleReport } from './types';

type Brought = Pick<BattleReport, 'level'> & { attackers: { men: number }[]; defenders: { men: number }[] };

const brought = (units: { men: number }[]): number => units.reduce((n, u) => n + u.men, 0);

/** How many of the enemy to each of his own men make a great win a heroic one. */
export const OUTNUMBERED = 1.5;

export function shownLevel(r: Brought): BattleReport['level'] {
  return r.level === 'Heroic victory' && brought(r.defenders) < OUTNUMBERED * brought(r.attackers) ? 'Decisive victory' : r.level;
}
