// An army gathering against the player, kept in view (release 2; the Pacific thread's Bolivia of 24 December 2026, a
// player who answers: Brazil's card "An army on your frontier ... It may declare war as soon as in 3 months. Man the
// frontier you share with it and it will think again" in November 1940, war in February, and in December and January
// nothing on his list; nor did the game ever say how much on that frontier would do, or that Brazil's army was twice
// his own).
//
// A staff that takes up a war of its own choosing (ownwars.ts) or a chance it sees (opening.ts) brings its army up for
// some months first, and the country it means is warned the month the army starts (opening.ts pounceTold). This file
// reads, for the player's own staff, what stands behind that warning for as long as the army is up: who, since when,
// from which month war may be declared, and what would hold that staff off as both armies stand today.
//
// It is the other staff's own sum (staff.ts prospect: the front a new war would open, and the odds the choice asks
// before war is declared), made on the map as it stands, for the worst that staff's fog could make of it: it reads troops
// it has counted and not identified anywhere in a band about the truth (intel.ts divisionsBand), so the player is told
// the number that keeps the odds short at the low end of its reading, with a little to spare. So long as that many stand
// there no war is declared, and in a month in which the same staff reads them higher (most months) the odds fall under
// the share at which it stands an army down (staff.ts decide, four fifths of what it asks), and it does. Across the
// sea there is no frontier to weigh: there the other staff lands only where it reckons few troops within a march of a
// harbour (ownwars.ts beachesOf), and what the player is told is which of his harbours it reckons open today.
//
// Display only: nothing here is read by any staff, no flag is written and no dice are thrown. A campaign with no player
// reads nothing of it.
//
// Like the storm warning that stays on the harbour wall until the storm has passed, with the height the wall must have.

import { aside } from './ai';
import { atWar, corpsBase } from './game';
import { INTEL, armyKnown } from './intel';
import { ownPath, pathOptions } from './league';
import { isOpeningOp } from './opening';
import { OWN, beachMost, beachesOf, isOwnOp, shoresOf } from './ownwars';
import { characterOf, opsOf, prospect, type Op } from './staff';
import { STAFF_FOG, genericDiv, underFog } from './staffknows';
import { KIND, TERRAIN_DEF, type Game } from './types';

/** One country's army or ships coming up against the player's country, as his own staff reads it this month. */
export interface Gathering {
  /** Who is bringing its army or its ships up, and the country it would declare war on: the player's, or an ally of his. */
  nat: string; on: string;
  /** A war of its own choosing (ownwars.ts); else a chance it takes while the other is tied down (opening.ts). */
  own: boolean;
  /** Ships and a landing: there is no frontier to weigh. */
  sea: boolean;
  /** The month the army began to come up, and the first month war may be declared. */
  since: number; from: number;
  /**
   * Over a frontier: the divisions more on it that would hold the other staff off, as both armies stand today: with
   * them it does not find the odds it asks, however low it reads his troops. 0 where the frontier holds as it stands.
   * Null where his staff cannot say: a landing, an army still being shipped to a colony beside him, or a war that would
   * be declared on an ally of his.
   */
  more: number | null;
  /** Over a frontier: his provinces on it, the best ground to hold first. A landing: his harbours where the other staff reckons a landing would hold today. */
  at: number[];
  /** A landing: the most divisions within a march of a harbour that the other staff would still land against, as it counts them. */
  most: number;
  /** His field divisions that stand elsewhere and could be brought, and all he has, in whole divisions. */
  free: number; mine: number;
  /** The other army's size as he knows it (intel.ts armyKnown): to the division with its books open to him, else to the nearest ten. */
  theirs: { divs: number; exact: boolean };
  /** True where a path stands open to his country that would give him friends: a league to found or join, an alliance to enter (league.ts pathOptions). */
  friends: boolean;
}

/** The lowest a staff under fog reads troops it has counted and not identified, as a share of the truth (intel.ts divisionsBand, read at its character's place in the band). */
const lowRead = (g: Game, nat: string): number => (underFog(g, nat) ? 1 - INTEL.reports.contact * (1 - (STAFF_FOG.reads[characterOf(g, nat)] ?? 0.5)) : 1);

/** True where his country could still take a path that gives it friends (not the one it is on, and not standing alone). */
function hasPath(g: Game, me: string): boolean {
  try { return ownPath(g, me) && pathOptions(g, me).some((p) => p.ok && !p.now && p.id !== 'alone'); } catch { return false; }
}

/**
 * Every army or fleet that is coming up against the player's country and that he was warned of, the soonest first.
 * Empty where none is, where there is no player, and once war is declared or the army is stood down.
 */
export function gatheringOnPlayer(g: Game): Gathering[] {
  const me = g.human;
  if (!me || !g.nations[me]?.alive) return [];
  const out: Gathering[] = [];
  for (const nat of Object.keys(g.nations)) {
    const cur = g.flags[`st:op:${nat}`];
    if (!cur || nat === me || !g.nations[nat].alive || atWar(g, nat, me)) continue;
    const op: Op | undefined = opsOf(g, nat)[cur - 1];
    if (!op || !isOpeningOp(op) || !op.declare?.length) continue;
    const on: string = op.declare[0];
    // (Told to the player the month the army started: as the country meant, or as one of its allies. opening.ts pounceTold.)
    if (g.flags[`opn:me:${nat}:${on}`] !== 1) continue;
    const since = g.flags[`st:opAt:${nat}`] ?? g.flags[`opn:up:${nat}:${on}`] ?? g.turn;
    const field = g.corps.filter((c) => c.nat === me && !c.dead && c.kind !== 'fort' && c.divs > 0 && c.reg >= 0);
    const all = field.reduce((s, c) => s + c.divs, 0), known = armyKnown(g, nat, me);
    const view: Gathering = { nat, on, own: isOwnOp(op), sea: !!op.sea && op.ratio === undefined, since, from: since + (op.prep ?? 0), more: null, at: [], most: 0, free: Math.floor(all), mine: Math.round(all), theirs: { divs: Math.round(known.divs), exact: known.exact }, friends: hasPath(g, me) };
    out.push(view);
    if (on !== me) continue;
    if (view.sea) {
      // (As that staff reads his army this month, under its own fog: the harbours it would still go for.)
      view.most = Math.floor(beachMost(g, nat) ?? 0);
      view.at = beachesOf(g, nat, me, shoresOf(g, nat).get(me) ?? []).map((r) => r.id);
      continue;
    }
    if (op.ratio === undefined) continue;
    const f = prospect(g, nat, op, (r) => aside(g, r, nat), true);
    const edge = f ? f.edge.filter((id) => g.regions[id].ctrl === me && f.depth[id] === 1) : [];
    if (!f || !edge.length) continue;
    // (The best ground first, then the richest: a division there counts for most in that staff's sum, and is where he would want it.)
    view.at = edge.sort((a, b) => TERRAIN_DEF[g.regions[b].terrain] - TERRAIN_DEF[g.regions[a].terrain] || g.regions[b].vp - g.regions[a].vp || a - b);
    view.free = Math.floor(field.filter((c) => !edge.includes(c.reg)).reduce((s, c) => s + c.divs, 0));
    // (A division is counted as one of the weakest of his field corps, on the poorest ground of that frontier, so that
    // any he brings will do; and that staff takes off the defence what its lead in the air is worth, staff.ts fronts.)
    const own = field.length ? Math.min(...field.map((c) => (corpsBase(g, c) * KIND[c.kind].def) / c.divs)) : genericDiv(g, me) * KIND.inf.def;
    const mine = g.nations[nat].air, his = g.nations[f.key]?.air ?? 0;
    const one = Math.max(0.01, own * Math.min(...edge.map((id) => TERRAIN_DEF[g.regions[id].terrain])) * (1 - 0.2 * ((mine - his) / (mine + his + 1))));
    const mark = op.ratio * lowRead(g, nat) * OWN.player.spare;
    view.more = f.ratio < mark ? 0 : Math.floor((f.def * (f.ratio / mark - 1)) / one) + 1;
  }
  return out.sort((a, b) => a.from - b.from || (a.nat < b.nat ? -1 : 1));
}
