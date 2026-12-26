// The month of a player whose country has fallen (release 2; the playtests of late wars, 26 December 2026, find E and
// its second round). He steps back and watches, and the strip that tells such a month held the lesser lines of other
// countries' staffs ("XX Bomber Command is no more") or nothing at all: a Germany of 1944 sat through fifty-four months
// so. The strip opens with what a watcher asks now: who took ground from whom, and, in the month after the fall and
// twice a year from then on, whether anybody is left who could set his country free.

import { majorsOf } from '../../../src/campaign/diplomacy';
import { placeName, theName } from '../../../src/campaign/game';
import { NEW_BASES } from '../../../src/campaign/newsfold';
import { inWords } from '../../../src/campaign/rifles';
import type { Game } from '../../../src/campaign/types';
import { cap, listed } from './page-words';

/** The countries whose gains a line names, and the places it names of each. */
const TAKERS = 3, PLACES = 2;
/** The months between two reminders that nobody can free his country. */
const AGAIN = 6;

/** Who took ground this month and from whom, the largest gain first; '' where no province changed hands in the fighting. `had`: who held each province as the month was ended. */
export function groundLine(s: Game, had: readonly string[]): string {
  const took = new Map<string, number[]>();
  // (Ground an ally hands over, or that goes home to a country set free, is nobody's gain at a front.)
  for (const r of s.regions) if (r.ctrl !== had[r.id] && s.nations[r.ctrl]?.atWar.includes(had[r.id])) took.set(r.ctrl, [...(took.get(r.ctrl) ?? []), r.id]);
  const all = [...took].sort((a, b) => b[1].length - a[1].length).slice(0, TAKERS);
  return all.map(([nat, ids], i) => {
    const from = [...new Set(ids.map((id) => had[id]))].map((n) => theName(s.nations[n]));
    const names = [...ids].sort((a, b) => Number(!!s.regions[b].cap) - Number(!!s.regions[a].cap) || (s.regions[b].vp ?? 0) - (s.regions[a].vp ?? 0)).slice(0, PLACES).map((id) => placeName(s.regions[id].name));
    const what = ids.length <= PLACES ? listed(names) : `${inWords(ids.length)} provinces, ${listed(names)} among them,`;
    return `${i ? theName(s.nations[nat]) : cap(theName(s.nations[nat]))} took ${what} from ${listed(from)}`;
  }).join('; ') + (all.length ? '.' : '');
}

/** That nobody is left who could set his country free; '' while somebody could, or where the country never comes back anyway. */
export function nobodyFrees(s: Game, lost: string): string {
  const me = s.nations[lost], seat = s.regions[me?.capital ?? -1], holder = seat ? s.nations[seat.ctrl] : undefined;
  if (!me || !holder || me.alive || Object.values(s.nations).some((n) => n.alive && n.atWar.includes(holder.id))) return '';
  return `Nobody is at war with ${theName(holder)}, which holds ${placeName(seat.name)}: as things stand nobody can set ${theName(me)} free. You can watch on, or start another war from the main menu.`;
}

/** What the strip of a month opens with for a player whose country has fallen. `more`: whether the month has other news. (The month now open is two on from the fall in the first month he watches.) */
export function watchersMonth(s: Game, had: readonly string[], lost: string, more: boolean): string[] {
  const out = [groundLine(s, had), (s.turn - (s.nations[lost]?.fellOn?.turn ?? s.turn)) % AGAIN === 2 ? nobodyFrees(s, lost) : ''].filter(Boolean);
  return out.length || more ? out : ['A quiet month in the world: no ground changed hands.'];
}

/** From how many declarations of war by one country, or on one country, in a month they are one line, and how many names it gives. */
const WARS = 3, NAMED = 3;
const DECLARES = /^(.+?) declares war on (.+?)\.(?: (.+))?$/;
/** What a watcher is told before the other events: a country out of the war, or back in it. */
const TURNS = /\barmistice\b|\bis liberated\b|\bis free again\b|\bpeace\b|\blays? down (?:its|their) arms\b|\bchanges sides\b/;

/**
 * The world's news in the order a watcher asks for it. The strip shows him five lines of a month and nothing else, and they
 * went to air groups that changed airfields, to a corps' second honour and, the month Spain came in, to "Spain declares
 * war on Guatemala" and twenty-one lines like it, while Italy's armistice and France set free were not told (the late
 * wars of 26 December 2026). Falls and wars come first, then who left the war or came back, then the rest of the events, and
 * the armies' honours last; a country's fall is told without its capital's, and declarations by one or on one are a line.
 */
export function watchersNews<T extends { kind: string; text: string; nat: string | null }>(s: Game, news: readonly T[]): T[] {
  const great = majorsOf(s), size = (n: string): number => { const id = Object.values(s.nations).find((x) => theName(x) === n || x.name === n)?.id ?? ''; return great.includes(id) ? 0 : 1; };
  const named = (xs: string[]): string => { const o = [...xs].sort((a, b) => size(a) - size(b)); return o.length > NAMED + 1 ? `${o.slice(0, NAMED).join(', ')} and ${inWords(o.length - NAMED)} more countries` : listed(o); };
  const out: (T | null)[] = news.filter((h) => !NEW_BASES.test(h.text));
  // A country that fell, by the line that says so: its capital's own line says the same.
  for (const h of out) if (h?.kind === 'fall' && / capitulates to /.test(h.text)) out.forEach((x, i) => { if (x && x !== h && x.kind === 'fall' && x.nat === h.nat) out[i] = null; });
  const wars = out.flatMap((h, i) => { const m = h?.kind === 'war' ? DECLARES.exec(h.text) : null; return m ? [{ i, by: m[1], on: m[2], more: m[3] ?? '' }] : []; });
  for (const side of ['by', 'on'] as const) for (const one of new Set(wars.map((w) => w[side]))) {
    const same = wars.filter((w) => w[side] === one && out[w.i]);
    if (same.length < WARS) continue;
    const text = side === 'by' ? `${one} declares war on ${named(same.map((w) => w.on))}.` : `${cap(named(same.map((w) => w.by)))} declare war on ${one}.`;
    same.forEach((w, k) => { out[w.i] = k ? null : { ...out[w.i]!, text: [text, same.find((x) => x.more)?.more ?? ''].filter(Boolean).join(' ') }; });
  }
  const rank = (h: T): number => (h.kind === 'fall' ? 0 : h.kind === 'war' ? 1 : h.kind === 'event' ? (TURNS.test(h.text) ? 2 : 4) : h.kind === 'goal' ? 3 : 5);
  return out.filter((h): h is T => !!h).sort((a, b) => rank(a) - rank(b));
}

/**
 * A nation's month as THE MONTH'S REPORT tells it, each sentence once. (Its raids, landings and bombardments are told one
 * after the other, and each brings its own: "Merchant shipping losses cost Italy 0.4% of a month's production" stood twice
 * running, "They fight the weaker for it until they have rested" up to four times.) Short ones may come again.
 */
export function eachOnce(text: string): string {
  const said = new Set<string>();
  return text.split(/(?<=[.!?]) (?=[A-Z])/).filter((x) => { const again = x.length > 24 && said.has(x); said.add(x); return !again; }).join(' ');
}

/**
 * The same over the month's own steps, told one country after the other while the player watches: a whole sentence that an
 * earlier step has said word for word isn't said again. (The check of every screen, 26 December 2026, find 17: "They fight
 * the weaker for it until they have rested" came after every shelling.) A step with nothing else to say keeps its words.
 */
export function onceInAMonth(steps: Record<string, unknown>[], key: string): void {
  const said = new Set<string>();
  for (const x of steps) {
    const text = x[key];
    if (typeof text !== 'string' || !text.trim()) continue;
    const left = text.trim().split(/(?<=[.!?]) (?=[A-Z])/).filter((t) => { const again = t.length > 24 && said.has(t); said.add(t); return !again; });
    if (left.length) x[key] = left.join(' ');
  }
}
