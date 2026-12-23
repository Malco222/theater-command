// Bread trains (release 2, bread.ts): what the rules below it ask of the state, kept apart so that squeeze.ts and
// columns.ts can read it without the rule itself.

import data from '../../data/campaign/bread.json';
import type { BreadRun, Game, Region } from './types';

/** The country's own bread for a province it holds, or undefined. */
export const landRun = (g: Game, r: Region): BreadRun | undefined => (g.bread && g.flags.bread === 1 ? g.bread.find((b) => b.reg === r.id && b.by === r.ctrl) : undefined);

/** What is left of the partisans on a province's roads: 1 where no bread arrived last month (always with the switch off). */
export const breadQuiets = (g: Game, r: Region): number => ((landRun(g, r)?.got ?? 0) > 0 ? 1 - data.quiet : 1);

/** An order for a province taken back: nobody squeezes and feeds the same people. */
export function endLandRun(g: Game, reg: number): void {
  if (!g.bread) return;
  g.bread = g.bread.filter((b) => b.reg !== reg);
  if (!g.bread.length) delete g.bread;
}
