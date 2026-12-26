// What a peace at a price leaves him with (release 2, Peace at a price; the playtest of 25 December 2026).
//
// "The card is silent on what the ground feeds": paying the Dutch cut Japan's oil from 40 in 100 of what it needs to
// 15, paying Britain its supplies from 89 to 59, and the button named every place and neither. And "who is paid first
// decides who can still be paid, and no card says so": of 24 orders of paying the same four enemies on one day, the
// ones that began with the cheapest left him in two wars for good.
//
// Both are read, not reckoned: the price is paid in a copy of the game, and the books and the other enemies' prices
// are asked of the copy. Nothing in the game in hand is changed. PEACE TALKS asks it for each price as the page opens.
import { CEDE } from './cedepeace';
import { parleyPay, parleyPrices, type ParleyNames } from './parley';
import { stores } from './resources';
import { Rng } from '../core/rng';
import type { Game } from './types';

/** Parts of the game that a peace adds to or replaces and never changes in place: the copy has its own list of the same things. */
const SAME = new Set<string>(['rng', 'capDist', 'supply', 'reach', 'land', 'reports', 'stories', 'intel', 'airReports', 'generals', 'shoreReports', 'seaReports', 'headlines', 'scars', 'wrecks']);

/** A copy of the game to try something in: its corps, provinces, countries, fleets, air groups and marks are its own, with the same ties between them; the map's outlines and the old reports are the game's own. */
export function tryOut(g: Game): Game {
  const seen = new Map<object, object>();
  for (const r of g.regions) for (const o of [r.nb, r.polys, r.seas]) if (o) seen.set(o, o);
  const copy = (o: unknown): unknown => {
    if (o === null || typeof o !== 'object') return o;
    const was = seen.get(o);
    if (was) return was;
    if (Array.isArray(o)) {
      const a: unknown[] = [];
      seen.set(o, a);
      for (const x of o) a.push(copy(x));
      return a;
    }
    if (ArrayBuffer.isView(o)) return o;
    const out: Record<string, unknown> = {};
    seen.set(o, out);
    for (const k of Object.keys(o)) out[k] = copy((o as Record<string, unknown>)[k]);
    return out;
  };
  const twin: Record<string, unknown> = {};
  seen.set(g, twin);
  for (const [k, v] of Object.entries(g)) twin[k] = !SAME.has(k) ? copy(v) : Array.isArray(v) ? [...v] : v && typeof v === 'object' ? { ...v } : v;
  twin.rng = new Rng(g.rng.state);
  return twin as unknown as Game;
}

/** What one price paid leaves him with: a sentence on his oil and one on his supplies where they change, and one on who still names a price. `less`: of the first two, those that leave his forces or his people a good deal shorter. */
export interface AfterPaying { oil: string; sup: string; less: string[]; others: string }

const fill = (t: string, v: Record<string, string | number>): string => t.replace(/\{(\w+)\}/g, (_, k: string) => String(v[k] ?? ''));

/** The game with y's price of today paid: null where it names none. */
function paid(g: Game, y: string): Game | null {
  const h = tryOut(g);
  return parleyPay(h, y, true, false).ok ? h : null;
}

/** `now`: what each enemy asks today (parleyPrices). `listed`: how a list of countries is written, "Britain and America" (`start`: at a sentence's opening). Null where y names no price today, and where its peace moves no ground (nothing of his changes by it). */
export function afterPaying(g: Game, y: string, now: ParleyNames[], listed: (nats: string[], start: boolean) => string): AfterPaying | null {
  const me = g.human, mine = now.find((p) => p.nat === y);
  if (!me || !mine?.moves) return null;
  const h = paid(g, y);
  if (!h) return null;
  const T = CEDE.says, was = stores(g, me), is = stores(h, me);
  const less: string[] = [];
  const book = (good: 'oil' | 'sup'): string => {
    if (!was || !is) return '';
    const a = was[good], b = is[good];
    const share = (k: typeof a): number => (k.need > 1e-9 ? Math.min(100, Math.round((100 * k.made) / k.need)) : 100);
    const from = share(a), to = share(b);
    if (Math.abs(to - from) < CEDE.shift) return '';
    const part = (n: number): string => (n >= 100 ? T.all : n <= 0 ? T.nothing : fill(T.in100, { n }));
    // (How long his depots would last, where they still hold something today.)
    const months = Math.floor(b.months), lasts = to < from && a.months >= 1 && Number.isFinite(b.months) ? (months < 1 ? T.lastsNone : fill(months === 1 ? T.lastsOne : T.lasts, { n: months })) : '';
    const said = `${fill(good === 'oil' ? T.oil : T.supplies, { from: part(from), to: part(to) })}${lasts ? ` ${lasts}` : ''}`;
    if (to <= from - CEDE.shift * 2) less.push(said);
    return said;
  };
  const oil = book('oil'), sup = book('sup');
  // (Who names a price today, or could be paid after it: the ones that sign with y, and the peaces that cost him no ground, are left out.)
  const then = parleyPrices(h, now.filter((p) => p.moves || !p.named).map((p) => p.nat)), after = new Map(then.map((p) => [p.nat, p]));
  const rest = now.filter((p) => p.nat !== y && p.named && p.moves && after.has(p.nat));
  const lost = rest.filter((p) => !after.get(p.nat)!.named).map((p) => p.nat);
  const other = rest.filter((p) => after.get(p.nat)!.named && after.get(p.nat)!.gives !== p.gives).map((p) => p.nat);
  const won = then.filter((p) => p.nat !== y && p.named && now.some((q) => q.nat === p.nat && !q.named)).map((p) => p.nat);
  const why = lost.length ? after.get(lost[0])!.why : '', same = lost.every((n) => after.get(n)!.why === why);
  const others = [
    ...(lost.length ? [fill(lost.length > 1 ? T.thenNoneMany : T.thenNone, { names: listed(lost, false) }) + (same && why === T.noGround ? T.thenNoGround : '.')] : []),
    ...(other.length ? [fill(other.length > 1 ? T.thenOtherMany : T.thenOther, { Names: listed(other, true) })] : []),
    ...(won.length ? [fill(T.thenWon, { Names: listed(won, true) })] : []),
  ].join(' ');
  return { oil, sup, less, others };
}
