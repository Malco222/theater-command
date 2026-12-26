// MOVE THE ARMY, "Fresh corps for tired ones" (release 2; the late wars' third round, 26 December 2026): where the front is
// full of corps worn under half their strength while fresh ones wait behind it, who changes places with whom, a press for
// all of them, and the same by itself each month where he has said SEND THEM UP EVERY MONTH. The reckoning and the orders
// are src/campaign/relief.ts.

import { headline, placeName } from '../../../src/campaign/game';
import { aboutMonths, type MarchLine } from '../../../src/campaign/marches';
import { orderRelief, planRelief, type Coming, type Relief } from '../../../src/campaign/relief';
import { planReserves } from '../../../src/campaign/reserves';
import type { Corps, Game } from '../../../src/campaign/types';
import { NOT_UP, cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** The most places the section lists. */
const ROWS = 5;
const at = (g: Game, id: number): string => placeName(g.regions[id].name);
const corpsN = (n: number): string => `${n} corps`;
const pct = (c: Corps): string => `${Math.max(1, Math.round(c.str * 100))}%`;
const some = (g: Game, ids: number[]): string => { const all = [...new Set(ids)]; return listed(all.length > 4 ? [...all.slice(0, 3).map((id) => at(g, id)), `${all.length - 3} more places`] : all.map((id) => at(g, id))); };
const divs = (c: Corps): string => (c.divs === 1 ? 'one division' : `${Math.round(c.divs * 10) / 10} divisions`);

function reliefRow(g: Game, front: number, xs: Relief[], up: boolean): PageRow {
  const r = g.regions[front], more = xs.length - 2;
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  ${xs.length === 1 ? 'one corps changes' : `${corpsN(xs.length)} change`}`,
    lines: [...xs.slice(0, 2).map((x) => `${x.fresh.name}, ${divs(x.fresh)} at full strength, comes from ${at(g, x.fresh.reg)}. ${x.tired.name}, at ${pct(x.tired)}, goes to ${at(g, x.back)}.`), ...(more > 0 ? [`${more === 1 ? 'One more changes' : `${more} more change`} the same way.`] : [])],
    buttons: [{ label: xs.length === 1 ? 'CHANGE THIS ONE' : `CHANGE THESE ${xs.length}`, act: `moves:relief:${front}`, ok: up, tip: up ? `${xs.length === 1 ? 'The tired corps marches' : 'The tired corps march'} back and ${xs.length === 1 ? 'the fresh one takes its place' : 'the fresh ones take their places'}, both this month.` : NOT_UP }, { label: 'GO THERE', act: `goto:region:${front}`, ok: true, tip: 'Looks at the place on the map.' }],
  };
}
const comeWords = (g: Game, xs: Coming[], gone = false): string => `${cap(corpsN(xs.length))} at full strength ${gone ? `${xs.length === 1 ? 'has' : 'have'} set` : xs.length === 1 ? 'sets' : 'set'} off from ${some(g, xs.map((x) => x.c.reg))} to stand behind the front, the last there in ${aboutMonths(Math.max(...xs.map((x) => x.months)))}.`;

export interface ReliefHalf { top: PageButton[]; sections: RoomPage['sections'] }
/** The section and its button: empty where nobody at the front is worn out, or no fresh corps waits for a place. */
export function reliefHalf(s: Game, up: boolean, named: readonly number[] = []): ReliefHalf {
  const p = planRelief(s, planReserves(s, undefined, named)), n = p.swaps.length;
  if (!n && !p.coming.length) return { top: [], sections: [] };
  const by = new Map<number, Relief[]>();
  for (const x of p.swaps) by.set(x.front, [...(by.get(x.front) ?? []), x]);
  const label = n === 1 ? 'CHANGE ONE TIRED CORPS' : n ? `CHANGE ${n} TIRED CORPS` : p.coming.length === 1 ? 'BRING ONE FRESH CORPS CLOSER' : `BRING ${p.coming.length} FRESH CORPS CLOSER`;
  const button: PageButton = { label, act: 'moves:relief', ok: up, tip: up ? `${n ? 'Each tired corps marches back and a fresh one takes its place, both this month. The tired ones take their drafts behind the front.' : ''}${p.coming.length ? `${n ? ' ' : ''}${comeWords(s, p.coming)}` : ''}` : NOT_UP };
  return {
    top: [button],
    sections: [{
      heading: 'FRESH CORPS FOR TIRED ONES',
      text: ['Your front is full, and some of the corps that hold it are under half their strength. Others at full strength wait behind it for a place.', p.coming.length ? comeWords(s, p.coming) : ''].filter(Boolean).join(' '),
      rows: [...by].slice(0, ROWS).map(([front, xs]) => reliefRow(s, front, xs, up)),
    }],
  };
}

/** What a plan carried out did, in a sentence or two; '' where nothing came of it. */
const didWords = (g: Game, d: { swaps: Relief[]; coming: Coming[] }): string => [
  d.swaps.length ? `${cap(corpsN(d.swaps.length))} worn under half their strength ${d.swaps.length === 1 ? 'has' : 'have'} left the front at ${some(g, d.swaps.map((x) => x.front))}, and ${d.swaps.length === 1 ? 'a fresh one holds its place' : 'fresh ones hold their places'}.` : '',
  d.coming.length ? comeWords(g, d.coming, true) : '',
].filter(Boolean).join(' ');

/** A plan carried out, in words; '' where nothing came of it. `came`: corps that reached this month the place he sent them to himself, which stay there. */
function change(s: Game, named: readonly number[], only: number | null, came: readonly number[] = []): { note: string; did: { swaps: Relief[]; coming: Coming[] } } {
  const whole = planRelief(s, planReserves(s, undefined, named)), stay = new Set(came);
  const plan = { ...whole, swaps: whole.swaps.filter((x) => (only === null || x.front === only) && !stay.has(x.fresh.id) && !stay.has(x.tired.id)), coming: only === null ? whole.coming.filter((x) => !stay.has(x.c.id)) : [] };
  // (Where they set off from, kept before they are gone.)
  const from = new Map(plan.coming.map((x) => [x.c.id, { ...x.c }])), did = orderRelief(s, plan);
  return { note: didWords(s, { swaps: did.swaps, coming: did.coming.map((x) => ({ ...x, c: from.get(x.c.id)! })) }), did };
}

/** The least that the chief's list has a word for. */
const ROW_FROM = 2;
/** The row of the chief's list where the front is full: the tired corps that could change places this month, or null under ROW_FROM of them. */
export function reliefRowOf(s: Game, named: readonly number[] = []): { k: string; t: string; tip: string; cls: string; n: number; said: string; late: true } | null {
  const p = planRelief(s, planReserves(s, undefined, named)), n = p.swaps.length;
  if (n < ROW_FROM) return null;
  return {
    k: 'page:moves', t: `${n} TIRED CORPS CAN BE CHANGED`, cls: 'rear', n, late: true, said: `${n} tired corps can change places with fresh ones (MOVE THE ARMY)`,
    tip: `${n} corps at the front, at ${some(s, p.swaps.map((x) => x.front))}, are under half their strength, and fresh ones wait behind them for a place. Open MOVE THE ARMY to let them change places at one press, or once for every month.`,
  };
}

/** The press (`moves:relief`, or `moves:relief:<province>` for one place): what it did. */
export function reliefAct(s: Game, part: string[], named: readonly number[] = []): { ok: boolean; note: string } {
  const { note } = change(s, named, part[2] === undefined ? null : Number(part[2]));
  return note ? { ok: true, note } : { ok: false, note: 'No tired corps can change places there this month.' };
}

/** The same as his month opens, where the corps that wait go up by themselves: the line that says so, or null. */
export function reliefMonth(s: Game, named: readonly number[] = [], came: readonly number[] = []): MarchLine | null {
  const { note, did } = change(s, named, null, came);
  if (!note) return null;
  const region = did.swaps[0]?.front ?? did.coming[0].to;
  headline(s, 'info', note, s.human!, region);
  return { note, region, corps: [...did.swaps.flatMap((x) => [x.fresh.id, x.tired.id]), ...did.coming.map((x) => x.c.id)] };
}
