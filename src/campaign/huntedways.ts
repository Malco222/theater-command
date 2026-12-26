// What a crossing between friendly harbours would cost, said before the order (release 2; the Pacific playtest of
// 24 December 2026, A25: "Men are lost on an Atlantic crossing with no warning before the order ... 3,592 men in two
// months. Before the order nothing warned: the list of ports marks no danger ... The rule already knows the risk of
// each sea ... Expected on the port row or the order").
//
// Words only: no rule reads this file, and it changes nothing. A sailing between friendly harbours has no card: it
// goes at the second click, and what the crossing cost was said only once the men were lost. This is the sentence the
// map says over a harbour of the by-sea offer while the army is still in hand: the seas of that crossing the enemy's
// ships and aircraft are at work in, and the share of the men it would cost by the rules' own reckoning (navy.ts
// crossingRisk along the way the ships would take, sailWay, and the share `intercept.loss` of a corps that is caught:
// what shipCorps then takes). A landing has its card, which says the same of its own crossing.
import { NAVY, crossingRisk, sailWay, seaRisk } from './navy';
import { seaWhat } from './sea-words';
import type { Corps, Game, Region } from './types';

/** A crossing is spoken of from one man in two hundred: the figure is said in whole men of a hundred, and under that it would read "0 in 100". */
const SAID = 0.005;

const listOf = (a: string[]): string => (a.length <= 1 ? a.join('') : `${a.slice(0, -1).join(', ')} and ${a[a.length - 1]}`);

/** The share of its men a corps of `nat` would lose on the crossing from one coast to another this month, by the way its ships would take; 0 where no way leads there. */
export function crossingShare(g: Game, nat: string, from: Region, to: Region): number {
  const path = from.id === to.id ? null : sailWay(g, nat, from, to);
  return path ? NAVY.intercept.loss * crossingRisk(g, nat, path) : 0;
}

/**
 * One crossing, for the map's word over a harbour on offer before the order: "The crossing runs through the Western
 * Approaches: about 2 in 100 of the men could be lost to enemy ships and aircraft on the way." The two worst seas of
 * the way are named and the rest counted. '' where the crossing would cost under one man in two hundred, and where
 * no way by sea leads there.
 */
export function crossingWarn(g: Game, cs: readonly Corps[], to: Region): string {
  if (!cs.length) return '';
  const nat = cs[0].nat, from = g.regions[cs[0].reg];
  if (!from || from.id === to.id) return '';
  const path = sailWay(g, nat, from, to);
  if (!path) return '';
  const share = NAVY.intercept.loss * crossingRisk(g, nat, path);
  if (share < SAID) return '';
  const hunted = path.map((z) => ({ z, risk: seaRisk(g, z, nat) })).filter((x) => x.risk > 0).sort((a, b) => b.risk - a.risk || a.z - b.z);
  const shown = hunted.slice(0, 2).map((x) => seaWhat(g.seas[x.z].name)), more = hunted.length - shown.length;
  if (more) shown.push(`${more} more hunted sea${more === 1 ? '' : 's'}`);
  return `The crossing runs through ${listOf(shown)}: about ${Math.max(1, Math.round(share * 100))} in 100 of the men could be lost to enemy ships and aircraft on the way.`;
}
