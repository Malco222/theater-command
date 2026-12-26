// (Speed, the month's wait: 25 December 2026.) A staff's offensives are kept as flags whose names end in where they are:
// nothing for the main fronts, ':t0', ':t1' and so on for the theatres overseas (staff.ts `effKey` and `onKey`, ai.ts
// THEATRES). Whoever wanted a country's offensives walked every flag of the war for them, several thousand names a time
// in a late month and several times a country. The names there can be are few, so they are asked for by name.
import theatreData from '../../data/campaign/theatres.json';

/** The endings a staff's flags can have: the main fronts first, then each theatre overseas. */
export const WHERES: readonly string[] = ['', ...Object.values(theatreData as Record<string, unknown>).filter((t) => typeof t !== 'string').map((_, k) => `:t${k}`)];
