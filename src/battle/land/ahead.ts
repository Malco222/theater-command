// A copy of a land battle to run ahead of it (release 2, the land rule row `quickpass`): the same fight, to the last
// roll of the dice, with no men drawn, so that the way past a quiet stretch knows where it leads before the battle
// itself has gone there (LiveBattle.scout). A second of it costs a fortieth of a second with the drawn men.
//
// Like a scout sent down the road: he comes back and says what lies ahead, and the column has not moved a step.

import type { LandBattle } from './sim';

/** A thing copied with all it holds, each shared thing once; those in `keep`, and anything that is no plain data, as they are. */
function copied<T>(root: T, keep: ReadonlySet<unknown>): T {
  const done = new Map<object, unknown>();
  const of = (o: unknown): unknown => {
    if (o === null || typeof o !== 'object' || keep.has(o)) return o;
    const was = done.get(o);
    if (was !== undefined) return was;
    if (ArrayBuffer.isView(o)) { const c = (o as Uint8Array).slice(); done.set(o, c); return c; }
    if (o instanceof Map) { const c = new Map<unknown, unknown>(); done.set(o, c); for (const [k, v] of o) c.set(of(k), of(v)); return c; }
    if (o instanceof Set) { const c = new Set<unknown>(); done.set(o, c); for (const v of o) c.add(of(v)); return c; }
    const c = (Array.isArray(o) ? new Array(o.length) : Object.create(Object.getPrototypeOf(o))) as Record<string, unknown>;
    done.set(o, c);
    for (const k of Object.keys(o)) c[k] = of((o as Record<string, unknown>)[k]);
    return c;
  };
  return of(root) as T;
}

/** The battle as it stands, to be fought on by itself: neither touches the other. Its ticket and its field, which no fight changes, are shared. */
export function aheadOf(b: LandBattle): LandBattle {
  const { drill } = b;
  b.drill = null;
  try { return copied(b, new Set<unknown>([b.ticket, b.field])); } finally { b.drill = drill; }
}
