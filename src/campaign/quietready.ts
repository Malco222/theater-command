/**
 * (Release 2, "run the quiet months".) Which deliveries stop a run. A run stopped for everything he had ordered, so a
 * country that raises a corps a month, or builds a hall in every town, had no quiet months left; and with the shorter
 * building times of the 24th of December that would be nearly every month. So a run stops for a unit that is the first
 * of its kind he has (his first tank corps, his first carrier, his first factory at home), and for anything at all when
 * nothing else of his is left on order, since the next order is then his to give. The rest is counted, and told on the
 * card the run ends on. What the staff ordered on its own desk is its own business: it stops nothing and is not told.
 * Reads only.
 */
import { cityOrders, worksWord, type OrderLine } from './orders';
import type { DeskId } from './depth';
import type { Game } from './types';

/** An order as the hand-over's mark keeps it. */
export type OnOrder = Pick<OrderLine, 'id' | 'what' | 'sign' | 'label' | 'plural' | 'holds'>;

/** The desk that gives an order of this kind: town buildings are the towns', the rest is recruitment's. */
const deskFor = (what: string): DeskId => (what === 'civic' ? 'towns' : 'build');

/** Everything he has on order himself, a line an order: nothing of a desk his staff runs. */
export function ownOrders(g: Game, nat: string, staffRuns: (desk: DeskId) => boolean): OnOrder[] {
  return cityOrders(g, nat).filter((c) => !c.spied).flatMap((c) => c.lines).filter((l) => !staffRuns(deskFor(l.what))).map((l) => ({ id: l.id, what: l.what, sign: l.sign, label: l.label, plural: l.plural, holds: l.holds }));
}

/** How much of this kind he has today, in what one order brings: corps, squadrons of ships, wings, factories. Infinity for what is never a first (forts, guns, halls). */
function has(g: Game, nat: string, o: OnOrder): number {
  if (o.what === 'corps') return g.corps.filter((c) => c.nat === nat && !c.dead && (o.sign === 'para' ? !!c.airborne : c.kind === o.sign && !c.airborne)).length;
  if (o.what === 'ship') return g.fleets.filter((f) => f.nat === nat).reduce((n, f) => n + ((f.ships as unknown as Record<string, number>)[o.sign] ?? Infinity), 0) / Math.max(1, o.holds);
  if (o.what === 'air') return g.airFleets.filter((f) => f.nat === nat).reduce((n, f) => n + (o.sign === 'bmr' ? f.bmr : f.ftr), 0) / Math.max(1, o.holds);
  if (o.what === 'work' && o.sign === 'factory') return g.regions.filter((r) => r.ctrl === nat && r.owner === nat).reduce((n, r) => n + r.fac, 0);
  return Infinity;
}

/** What came of the orders of the hand-over: the ones that stop a run, and the ones that are only counted. */
export function readyNow(g: Game, nat: string, before: OnOrder[], staffRuns: (desk: DeskId) => boolean): { stops: OnOrder[]; told: OnOrder[] } {
  const now = ownOrders(g, nat, staffRuns), on = new Set(now.map((o) => o.id));
  const done = before.filter((o) => !on.has(o.id) && !staffRuns(deskFor(o.what)));
  if (!now.length) return { stops: done, told: [] };
  const kind = (o: OnOrder): string => `${o.what}:${o.sign}`;
  const first = (o: OnOrder): boolean => has(g, nat, o) <= done.filter((x) => kind(x) === kind(o)).length;
  return { stops: done.filter(first), told: done.filter((o) => !first(o)) };
}

/** What a run passed, counted a kind: "Ready in those months: 3 infantry corps and 2 commerce buildings." '' for nothing. */
export function readyLine(all: OnOrder[]): string {
  const by = new Map<string, { n: number; o: OnOrder }>();
  for (const o of all) { const x = by.get(o.label); if (x) x.n++; else by.set(o.label, { n: 1, o }); }
  const said = [...by.values()].sort((a, b) => b.n - a.n).map(({ n, o }) => (o.what === 'fort' || o.sign === 'aa' || o.sign === 'field' || o.sign === 'lights' || o.sign === 'rifles' ? worksWord(o) : `${n === 1 ? 'one' : n} ${n === 1 ? o.label : o.plural}`));
  if (!said.length) return '';
  const shown = said.slice(0, 4), over = said.length - shown.length;
  if (over > 0) shown.push('more');
  return `Ready in those months: ${shown.length > 1 ? `${shown.slice(0, -1).join(', ')} and ${shown[shown.length - 1]}` : shown[0]}.`;
}
