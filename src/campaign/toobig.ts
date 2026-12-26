// The islands a force could sail to this month but for their room (release 2; the Pacific playtest of 24 December 2026,
// J29 and J43: "The 3-division XV Corps at Yokohama did not list Saipan among its beaches at all; only after SPLIT OFF
// made single divisions did Saipan appear ... The reason is told only if you aim at the island"; "its port list
// silently leaves out every small island while a regiment beside it is offered all of them").
//
// Words only: no rule reads this file, and it changes nothing. The by-sea offer leaves such an island out as it always
// did; this says, for the foot of the army tray, which islands are left out for their room alone, so that a player
// who sees no small island offered knows why without aiming at each in turn. It asks the rules' own refusals: a
// landing's last test is the island's room (navy.ts whyNotLand: "asked last, of a force that could otherwise sail"),
// and a friendly harbour's is its quay's room and then the sea between (whyNotQuay, sailWay). An island is named only
// where the men of the force are what it has no room for: never for engineers over their own count, nor for the count
// of corps, each of which keeps the sentence the island gives when it is aimed at.
import { men, placeName } from './game';
import { named } from './arrivalwaits';
import { whyNotBreakUp } from './breakup';
import { islandOf, roomLeft, roomMen, roomRefusal, roomSays } from './islands';
import { sailWay, whyNotLand, whyNotQuay, whyNotShip } from './navy';
import { goingFree } from './postroom';
import { MEN_PER_DIV, type Corps, type Game, type Region } from './types';

/** An island left out of a force's by-sea offer for its room alone, and the men it still has room for. */
export interface TooSmall { region: Region; left: number }

/** The men of a force that take an island's room: its fighting corps, the guard posts that take none left out (postroom.ts). */
function roomTakers(g: Game, r: Region, cs: readonly Corps[]): Corps[] {
  const fighting = cs.filter((c) => c.kind !== 'eng');
  const free = g.flags.postroom === 1 ? goingFree(g, r, cs[0].nat, fighting, true) : null;
  return free ? fighting.filter((c) => !free.has(c)) : fighting;
}
const menOf = (cs: readonly Corps[]): number => cs.reduce((n, c) => n + men(c), 0);

/**
 * The islands of the table that `cs`, in one hand at one port, could go to by sea this month but for their room: an
 * enemy shore the landing is refused for the island's room alone, every older refusal passed (the lift, the sea, the
 * sky); and a friendly harbour within a month's sailing that takes none of the hand's corps, one of them refused for
 * the quay's room alone. Empty with the far side off (no island of the table) and for an empty hand.
 */
export function tooSmallFor(g: Game, cs: Corps[]): TooSmall[] {
  if (!cs.length) return [];
  const nat = cs[0].nat, from = g.regions[cs[0].reg];
  const shores: TooSmall[] = [], quays: TooSmall[] = [];
  // (A corps that can be shipped nowhere this month, having moved or for want of shipping, is told of no harbour.)
  let sails: Set<Corps> | null = null;
  const canSail = (c: Corps): boolean => {
    if (!sails) {
      sails = new Set();
      for (const x of cs) if (g.regions.some((p) => p.id !== x.reg && p.port && whyNotShip(g, x, p) === null)) sails.add(x);
    }
    return sails.has(c);
  };
  for (const r of g.regions) {
    if (r.id === from.id || !r.seas.length || !islandOf(g, r)) continue;
    const left = roomLeft(g, r, nat) * MEN_PER_DIV;
    const why = whyNotLand(g, cs, r);
    if (why !== null && why === (roomRefusal(g, r, cs) ?? roomSays(g, r))) {
      if (menOf(roomTakers(g, r, cs)) > left) shores.push({ region: r, left });
      continue;
    }
    if (why === null || cs.some((c) => whyNotShip(g, c, r) === null)) continue;
    const kept = cs.some((c) => {
      const quay = whyNotQuay(g, c, r);
      return quay !== null && quay === (roomRefusal(g, r, [c]) ?? roomSays(g, r)) && menOf(roomTakers(g, r, [c])) > left
        && !!sailWay(g, c.nat, g.regions[c.reg], r) && canSail(c);
    });
    if (kept) quays.push({ region: r, left });
  }
  // (Ground of his own that the enemy holds first, the island he would take back; then the other shores, then his
  // harbours; within each the island that takes the most of the force first.)
  const rank = (x: TooSmall): number => (shores.includes(x) ? (x.region.owner === nat ? 0 : 1) : 2);
  return [...shores, ...quays].sort((a, b) => rank(a) - rank(b) || b.left - a.left || a.region.id - b.region.id);
}

/** "Saipan (30,000 men)", then "Guam (30,000)"; an island with room for under a thousand more is "(full)". */
const roomOf = (x: TooSmall, first: boolean): string =>
  `${placeName(x.region.name)} (${x.left < 1000 ? 'full' : `${roomMen(x.left, 'down')}${first ? ' men' : ''}`})`;

/**
 * The sentence for the tray's foot: "Not offered for want of room: Saipan (30,000 men), Truk (30,000) and Wake
 * (15,000). The XV Corps has 45,000: split it and send a part." The first three islands are named and the rest
 * counted; one corps is named with its card's own figure, several are "this force"; and the cure is said only where
 * the rules allow it: a split where a corps of the hand can be split, fewer corps where there are several. '' where
 * no island is left out.
 */
export function tooSmallLine(g: Game, cs: Corps[], list: readonly TooSmall[] = tooSmallFor(g, cs)): string {
  if (!cs.length || !list.length) return '';
  const shown = list.slice(0, 3), more = list.length - shown.length;
  let said = false;
  const names = shown.map((x) => { const s = roomOf(x, !said && x.left >= 1000); if (x.left >= 1000) said = true; return s; });
  if (more) names.push(`${more} more island${more === 1 ? '' : 's'}`);
  const isles = names.length === 1 ? names[0] : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`;
  const taking = cs.filter((c) => c.kind !== 'eng');
  const who = taking.length === 1 ? named(taking[0].name, true) : 'This force';
  const split = taking.some((c) => whyNotBreakUp(g, c, [0]) === null), room = list.some((x) => x.left >= 1000);
  const cure = !room ? '' : taking.length === 1 ? (split ? ': split it and send a part' : '')
    : split ? ': send fewer, or split a corps and send a part' : ': send fewer';
  return `Not offered for want of room: ${isles}. ${who} has ${menOf(taking).toLocaleString('en-US')}${cure}.`;
}
