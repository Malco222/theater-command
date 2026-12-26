// An enemy army that has just come up beside his (release 2; the small countries' playtest of 25 December 2026, find 18).
//
// Greece, August 1941: eleven German divisions stood new at Macedonia, beside Salonika's seven, and the chief's list said
// "NEXT AIM: TAKE TIRANA" and "NOTHING IS ON ORDER". A month later Salonika, Thrace and Thessaly were gone. The home
// alarms begin when the enemy stands on his ground, or can come to his capital (danger.ts); a run of quiet months stops
// for enemy troops where none stood, and the list of a month he plays himself said nothing. So:
//   enemyBeside   as he hands a month over: how much of the enemy he can see beside his ground, and where;
//   noteArrivals  as the next one opens: where an army's weight more stands there than did;
//   arrivals      the provinces where so much more has come up that it now outweighs his side there and would have a real
//                 chance of taking the place, the dearest first.
// It is told in the month it happens and while it is true: once he has brought up enough, the row is gone. All of it is
// what his own side can see (his sightOf). The marks are flags, dated, in the player's own save; no computer country reads them.
//
// And a town away from home that nothing else names (the campaign playtest of the same day, find 42). Japan takes Burma with
// corps of one division, so no army's weight ever came up beside Rangoon: it fell twice with the enemy in sight next door
// and no word, and so did Algiers, Tunis, Mandalay, Medan and Kunming, ten towns in eight wars. The chance does the work,
// not the three divisions: of 36 towns the enemy had a chance in three of taking, 14 were lost within two months, and of
// 12 below that none was. So a town of his worth a point that is no home ground is told while that is so (`stands`), a government's in exile too.
//
// (Played again that evening: Mandalay, Medan, Bangalore and Calcutta were lost or shut in without a word, for what stood
// next door was a single tank regiment, a quarter of a division, and a town with nobody in it needs no more; Singapore stood
// four months at 54 to 60 chances in a hundred, since 1.20 divisions are no "quarter more" than its coast guns' one. And no
// place under 70 fell. So for such a town the chance alone decides. Ten British and Japanese wars counted, 145 months of
// such towns: the old rule told 78, of which 34 were lost within two months, and this one tells 75, of which 40 were; of the
// 21 it leaves out 4 were lost, of the 18 it adds 10.)
import { threatTo } from './alarms';
import { allied, assess, chanceOn, fights, limitAttackers } from './game';
import { sightOf } from './intel';
import { armyOf } from './joint';
import { flagNames } from './look';
import { besieged, fieldCtrl, previewStorm, stormers } from './siege';
import { humanUp, onEve } from './turn';
import type { Corps, Game, Region } from './types';

/** So many divisions more than a month ago make an army that has come up; fewer is a front's coming and going. */
export const ARRIVED_LEAST = 3;
/** ... and it is told only where all he sees there weighs this much against what his side has in the place. */
export const ARRIVED_OVER = 1.25;
/**
 * ... and where what he sees there would have this chance or better of taking the place. Divisions alone cried wolf: "a
 * stronger enemy beside Moscow" stood for 28 divisions against 22 that had no chance at all, and Japan had the row for
 * China's many weak corps in nine months of fourteen. (Counted in six wars of 4 to 24 months: of 64 arrivals 16
 * places were lost within two months, every one at 39 chances in a hundred or more; of the 27 below 33 none was.)
 */
export const ARRIVED_CHANCE = 1 / 3;

/**
 * Help that brings the enemy's chance below this is worth sending. (The same playtest's replays, three dice each: one corps to
 * Rangoon in January 1941 left Japan 57 chances in a hundred, and Rangoon and Mandalay stood in all three; one to Algiers
 * left Germany 78, and it fell in all three, as without.)
 */
export const HELP_HOLDS = 0.6;

/** The mark of a province an army came up beside: the month it did, and where most of it came to. */
const CAME = 'came:';
const weigh = (cs: Corps[], who: (c: Corps) => boolean): number => cs.reduce((n, c) => (!c.dead && who(c) ? n + c.divs * c.str : n), 0);

/** The enemy he can see beside his ground, by the province it stands in, in divisions at full strength. Nothing is written. */
export function enemyBeside(g: Game, seen?: Uint8Array): Map<number, number> {
  const out = new Map<number, number>(), me = g.human;
  if (!me || !g.nations[me]?.alive || !g.nations[me].atWar.length) return out;
  const foe = threatTo(g, me), sight = seen ?? sightOf(g, me);
  for (const r of g.regions) {
    if (!sight[r.id] || !r.nb.some((j) => g.regions[j].ctrl === me)) continue;
    const w = weigh(r.units, foe);
    if (w > 0) out.set(r.id, w);
  }
  return out;
}

/** What his side has in a province to hold it with: its fighting corps and its fort troops, in the field and in the town. `troops`: without the men of the fortress. */
export const holders = (g: Game, nat: string, r: Region, troops = false): number => weigh([...r.units, ...(r.garr ?? [])], (c) => allied(g, nat, c.nat) && (fights(c) || (!troops && c.kind === 'fort')));

/** As his month opens: the provinces of his beside which an army's weight of the enemy has come up since he handed the last one over (`before`, enemyBeside of then; `held`, his ground of then). */
export function noteArrivals(g: Game, before: Map<number, number>, held: Set<number>): void {
  for (const k of Object.keys(g.flags)) if (k.startsWith(CAME)) delete g.flags[k];
  const now = enemyBeside(g), more = (j: number): number => (now.get(j) ?? 0) - (before.get(j) ?? 0);
  if (!now.size) return;
  for (const id of held) {
    const r = g.regions[id];
    if (r.ctrl !== g.human || r.nb.reduce((n, j) => n + more(j), 0) < ARRIVED_LEAST) continue;
    g.flags[CAME + id] = g.turn * 100000 + r.nb.reduce((a, j) => (more(j) > more(a) ? j : a), r.nb[0]);
  }
}

/** A province of his beside which an enemy army came up this month that his side there is no match for. */
export interface Arrival {
  region: number;
  /** Where most of it came to, and whose that is. */
  from: number;
  by: string;
  /** All he can see beside the place, and what his side has in it, in divisions at full strength. */
  weight: number;
  held: number;
  /** The chance the best army among them would have of taking it, or null where the position cannot be read without writing to it. */
  chance: number | null;
  /** No army came up beside it this month: a town away from home that the enemy next door could take all the same. */
  stands?: true;
  /** What his side has there is the men of its fortress alone. */
  guns?: true;
}

/**
 * The dearest town of his beside such a place that is worth more than it and that less than one division holds: where the
 * enemy goes next (the second night of whole campaigns, 26 December 2026: four German divisions in Thrace, "a stronger enemy
 * beside Izmir", and Istanbul lost in the same month with a third of a division in it and no word). One that has the enemy's
 * arrival of its own (`told`) is not said twice. Null for none.
 */
export function nextBehind(g: Game, region: number, told: ReadonlySet<number>): Region | null {
  const me = g.human!, r = g.regions[region];
  const open = r.nb.map((j) => g.regions[j]).filter((x) => x.ctrl === me && x.vp > r.vp && !told.has(x.id) && fieldCtrl(g, x) === me && !besieged(g, x) && holders(g, me, x) < 1);
  return open.sort((a, b) => b.vp - a.vp || holders(g, me, a) - holders(g, me, b) || a.id - b.id)[0] ?? null;
}

/** The best chance an enemy army he can see beside a province would have against what stands there now. `more`: with these corps of his in it as well. Nothing is written, no dice are thrown. */
export function chanceAgainst(g: Game, r: Region, seen: Uint8Array, more: Corps[] = []): number | null {
  if (g.supplyDirty) return null; // (A forecast draws the supply picture afresh where it is stale; a row may not.)
  const at = more.length ? { ...r, units: [...r.units, ...more.filter((c) => !r.units.includes(c)).map((c) => ({ ...c, reg: r.id, dug: false }))] } : r;
  const foe = threatTo(g, g.human!), armies = new Map<string, Corps[]>();
  for (const j of r.nb) if (seen[j]) for (const c of g.regions[j].units) if (!c.dead && foe(c) && c.kind !== 'fort') armies.set(armyOf(c), [...(armies.get(armyOf(c)) ?? []), c]);
  let best = 0;
  for (const cs of armies.values()) {
    const going = limitAttackers(g, cs, at);
    if (!going.some(fights)) continue;
    const a = assess(g, going, at);
    best = Math.max(best, chanceOn(a.odds, a.dice));
  }
  return best;
}

/**
 * The chance the army round a besieged town of his would have if it stormed the town with all it has there, against what
 * stands inside now (the campaign playtest of 26 December 2026, find 4: CALCUTTA IS BESIEGED said only that the town "cannot
 * be starved" while two Japanese corps had 74 to 90 chances in a hundred to storm it; it fell in 5 of 6 next months). Null where
 * nobody there can storm. Nothing is written, no dice are thrown.
 */
export function stormAgainst(g: Game, r: Region): number | null {
  if (g.supplyDirty || !besieged(g, r)) return null;
  const foe = threatTo(g, g.human!), camps = new Set(r.units.filter((c) => !c.dead && foe(c) && c.kind !== 'fort').map(armyOf));
  let best: number | null = null;
  for (const nat of camps) {
    const a = previewStorm(g, stormers(g, r, nat), r);
    if (a) best = Math.max(best ?? 0, chanceOn(a.odds, a.dice));
  }
  return best;
}
/** From this chance on a besieged town of his is one he can lose next month: red. */
export const STORM_RED = 0.5;

/** A town away from home is told where the enemy beside it has this chance or better of taking it, however few stand there: what his own staff calls a good attack (goodattacks.ts SURE). */
export const STANDS_CHANCE = 0.7;
/** ... and one of the great harbors and cities, worth so many points, from ARRIVED_CHANCE on, where that enemy outweighs the troops in it: the men of a fortress, whose guns face the sea, are left out. */
export const STANDS_DEAR = 3;

/** The arrivals of this month, the capital first, then by what the place is worth; and after them the towns away from home that the enemy next door could take (`stands`), dearest first. */
export function arrivals(g: Game, seen?: Uint8Array): Arrival[] {
  const me = g.human;
  if (!me || !humanUp(g) || onEve(g) || !g.nations[me]?.atWar.length) return [];
  const out: Arrival[] = [], sight = seen ?? sightOf(g, me), now = enemyBeside(g, sight), foe = threatTo(g, me);
  if (!now.size) return [];
  const beside = (r: Region): number => r.nb.reduce((n, j) => n + (now.get(j) ?? 0), 0);
  const tell = (r: Region, from: number, stands?: true): void => {
    if (fieldCtrl(g, r) !== me || besieged(g, r)) return;
    const there = g.regions[from]?.units.filter((c) => !c.dead && foe(c)).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id) ?? [];
    const weight = beside(r), held = holders(g, me, r), troops = holders(g, me, r, true);
    if (!now.has(from) || !there.length || (!stands && (weight < ARRIVED_LEAST || weight < held * ARRIVED_OVER))) return;
    const chance = chanceAgainst(g, r, sight);
    const told = stands ? chance !== null && (chance >= STANDS_CHANCE || (r.vp >= STANDS_DEAR && chance >= ARRIVED_CHANCE && weight >= troops)) : chance === null || chance >= ARRIVED_CHANCE;
    if (told) out.push({ region: r.id, from, by: there[0].nat, weight, held, chance, ...(stands ? { stands } : {}), ...(held >= 0.1 && troops < 0.1 ? { guns: true as const } : {}) });
  };
  for (const k of flagNames(g)) {
    if (!k.startsWith(CAME) || Math.floor(g.flags[k] / 100000) !== g.turn) continue;
    const r = g.regions[Number(k.slice(CAME.length))];
    if (r) tell(r, g.flags[k] % 100000);
  }
  const came = new Set(out.map((x) => x.region));
  for (const r of g.regions) {
    if (r.vp < 1 || r.ctrl !== me || came.has(r.id) || (r.owner === me && !r.overseas) || !r.nb.some((j) => now.has(j))) continue;
    tell(r, r.nb.reduce((a, j) => ((now.get(j) ?? 0) > (now.get(a) ?? 0) ? j : a), r.nb[0]), true);
  }
  const cap = g.nations[me].capital, at = (x: Arrival): Region => g.regions[x.region];
  return out.sort((a, b) => Number(!!a.stands) - Number(!!b.stands) || Number(b.region === cap) - Number(a.region === cap) || Number(at(b).cap) - Number(at(a).cap) || at(b).vp - at(a).vp || at(b).fac - at(a).fac || b.weight / (b.held + 1) - a.weight / (a.held + 1) || a.region - b.region);
}
