// How many aircraft the 3D game's battle in the air draws (Brian, 25 December 2026: "why is the bomber movie showing
// only a few bombers?"; his rule of 22 November: the numbers on the screen are the units really brought). The book's
// budget, SKY.look.all, lets one model stand for several aircraft once more than 150 are up: over Bremen, 24 B-17s for
// 48. The Battle rules card's row "Every aircraft drawn" (flyFullRaid) raises it to SKY.look.full, told once before
// each battle (TC.airDrawn, the battle bridge). Off, the budget is the book's and the battle is today's to the byte.
//
// Looks only. It is no rule and so no part of airRules(): the same battle has the same losses, bombs and verdict
// whatever is drawn (tests/battle-air-scale.test.ts).

import { SKY } from './book';

let full = false;

/** Told whether every aircraft is drawn, keeps it for the battles opened from then on; either way answers the budget. */
export function airDrawn(to?: boolean): number {
  if (to !== undefined) full = to;
  return full ? SKY.look.full : SKY.look.all;
}
