// The month of a player whose country has fallen (release 2; the playtests of late wars, 26 December 2026, find E and
// its second round). He steps back and watches, and the strip that tells such a month held the lesser lines of other
// countries' staffs ("XX Bomber Command is no more") or nothing at all: a Germany of 1944 sat through fifty-four months
// so. The strip opens with what a watcher asks now: who took ground from whom, and, in the month after the fall and
// twice a year from then on, whether anybody is left who could set his country free.

import { placeName, theName } from '../../../src/campaign/game';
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
