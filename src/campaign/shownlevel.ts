/**
 * The word a land battle's result is told by. Display only: no rule reads it.
 *
 * The campaign playtest of 24 December 2026: 51 of its 73 wins were called "Heroic victory", 40 of them on ground the
 * attack card had promised at nine in ten or better, because the rules' level (game.ts, `BattleReport.level`) goes by how
 * far the battle was won and never by who was the stronger. The level itself stays as it is: captured kit, stories and
 * the generals' names read it. What the player reads keeps "Heroic victory" for a win against the odds, by the men each
 * side brought as the report has them: the attackers were fewer than the defenders. Any other win as great is a
 * "Decisive victory". Every other level is told as it stands.
 *
 * (Of the attack alone: the rules' level is the attacker's, and no land report of the campaign calls a defence heroic.)
 */
import type { BattleReport } from './types';

type Brought = Pick<BattleReport, 'level'> & { attackers: { men: number }[]; defenders: { men: number }[] };

const brought = (units: { men: number }[]): number => units.reduce((n, u) => n + u.men, 0);

export function shownLevel(r: Brought): BattleReport['level'] {
  return r.level === 'Heroic victory' && brought(r.attackers) >= brought(r.defenders) ? 'Decisive victory' : r.level;
}
