import type { Game } from './types';

/**
 * (Speed, 26 December 2026.) A look at the war: while a question that changes nothing is answered (the picture every
 * order ends with, a page, a province's card), what several of its parts ask of the same books is worked out once and
 * kept to the end of the question. The picture asked for the towns' books fifteen times over, for one country's stores
 * and lanes twice, for the search of each sea by every fleet in it, for the player's sight of the map up to fourteen
 * times. Nothing in such a question moves anything the war stands on, so nothing kept can go stale while it lasts: the
 * look is dropped as the question returns, no order is ever given inside one, and the answers are the ones asking
 * afresh gives (tests/one-look.test.ts asks both ways).
 *
 * Two rules for whoever keeps something here. What is handed out is shared: nobody writes into it, or it is handed out
 * as a copy. And a reading that changes the war for the moment of asking (what would he earn with this town repaired?)
 * asks inside `whatIf`: nothing kept is read there, and nothing it finds is kept. Whoever writes a new one (change it,
 * ask, put it back) wraps the asking so; tests/one-look-pages.test.ts opens every page with each kept thing worked out
 * afresh beside it, and names the one that was forgotten.
 */
export class Look {
  private readonly kept = new Map<string, unknown>();
  private readonly of = new Map<object, Map<string, unknown>>();
  constructor(readonly g: Game) {}
  /** What `work` gives, worked out the first time it is asked for under this name. A reading that fails is not kept: it fails again. */
  once<T>(name: string, work: () => T): T { return keep(this.kept, name, work); }
  /** The same, of one thing of the war (a province, a corps, a fleet). */
  onceOf<T>(thing: object, name: string, work: () => T): T {
    let own = this.of.get(thing);
    if (!own) this.of.set(thing, (own = new Map()));
    return keep(own, name, work);
  }
}
function keep<T>(kept: Map<string, unknown>, name: string, work: () => T): T {
  const was = kept.get(name);
  if (was !== undefined || kept.has(name)) {
    if (watch !== null) { const w = watch; whatIf(() => w(name, was, work)); }
    return was as T;
  }
  const v = work();
  kept.set(name, v);
  return v;
}

/** For the tests alone: told of every kept thing as it is handed out again, with the work that finds it afresh. */
export type LookWatch = (name: string, kept: unknown, work: () => unknown) => void;
let watch: LookWatch | null = null;
export function watchLooks(w: LookWatch | null): void { watch = w; }

let open: Look | null = null;
/** The look being taken at this war, or null outside one. A question about another war (a copy) is asked afresh. */
export const lookAt = (g: Game): Look | null => (open !== null && open.g === g ? open : null);
/** Answers a question that changes nothing as one look. Inside another look at the same war it adds nothing. */
export function looking<T>(g: Game, f: () => T): T {
  if (lookAt(g)) return f();
  const was = open;
  open = new Look(g);
  try { return f(); } finally { open = was; }
}
/** Asks something of a war changed for the moment of asking. */
export function whatIf<T>(f: () => T): T {
  const was = open;
  open = null;
  try { return f(); } finally { open = was; }
}

/**
 * The names of the war's flags, for a reading that goes through them all. The one thing the picture itself writes is the
 * admiral's chart's last sighting of each enemy fleet ('sight:<fleet>'): one struck off since the names were taken is
 * still named, and a new one is not, so nobody but the chart goes by them here.
 */
export function flagNames(g: Game): readonly string[] {
  const L = lookAt(g);
  return L ? L.once('flags', () => Object.keys(g.flags)) : Object.keys(g.flags);
}
