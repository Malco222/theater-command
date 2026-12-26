// Aces and veteran bomber crews (switch 'aces', rules.ts; Brian, 11 December 2026, the rules helper's item 22: "some
// way to see when an ace is in the battle or a veteran bombing crew ... they should also perform better ... distinct
// difference").
//
// An air group's best pilots come from its own record: the victories it has (stories.ts storyAir: an escort's kills,
// a defender's bombers and escorts brought down), its best pilots' shares of them (data/battle/air-aces.json: the
// 56th Fighter Group's top ace had about 4% of its victories), and five or more make an ace. Each has a name of his
// air force (made up, never a real man's), kept by the campaign while he lives (Game.flags: 'ace:<group>:<slot>' the
// group's victories when the slot was last filled, 'aceK:<group>:<slot>' those he scored in the battles he was seen
// in, 'aceN:<group>:<slot>' how many have held it). In the battle he scores at many times a common pilot's rate, is
// named when he scores and if he falls, and is painted on his group's lead aircraft (the view's extra.ace, which the
// 3D game already paints: AirFeed.cpp, AirBattleTally.cpp). A veteran bomber crew (half its tour flown) shoots better
// and holds its box tighter. Each side's whole quality is the raid card's already (its worth): this moves who does a
// side's fighting, never how much (sim.ts layAces shares it out), so the card holds.

import data from '../../../data/battle/air-aces.json';
import { hashString } from '../../core/rng';
import type { AirFleet, Game } from '../../campaign/types';

interface Names { ranks: string[]; first: string[]; last: string[] }
interface AceBook {
  share: number[]; slots: number; least: number; most: number;
  rate: { r0: number; rPer: number; rMax: number }; fell: number;
  vet: { from: number; guns: number; hold: number; risk: number; lines: number };
  names: Record<string, Names>; sameAs: Record<string, string>;
}
export const ACES: AceBook = data as unknown as AceBook;

/** An ace as a battle's ticket carries him: his group (campaign id) and slot in it, his name, his victories before this battle, and his rate over a common pilot's. */
export interface AirAce { corps: number; slot: number; name: string; kills: number; r: number }

/** What a battle hands back of its aces: each one seen, what he scored, and whether he fell (and if so whether he got back). */
export interface AceBack { corps: number; slot: number; name: string; scored: number; fell: boolean; back: boolean }

/** How many times a common pilot's rate an ace with this many victories scores at. */
export const aceRate = (kills: number): number => Math.min(ACES.rate.rMax, ACES.rate.r0 + ACES.rate.rPer * Math.max(0, kills - ACES.least));

/** The rate he has left in this battle: it falls with each victory as his rounds go, to nothing at the most one man can score. */
export const aceLeft = (a: { r: number; scored: number }): number => a.r * Math.max(0, 1 - a.scored / ACES.most);

/** An ace's name, his air force's rank and a name of its own, the same for the same key. */
export function aceName(nat: string, key: string): string {
  const N = ACES.names[nat] ?? ACES.names[ACES.sameAs[nat] ?? ''] ?? ACES.names.UK;
  const h = hashString(`ace:${key}`), h2 = hashString(`ace2:${key}`);
  return `${N.ranks[h % N.ranks.length]} ${N.first[(h >>> 8) % N.first.length]} ${N.last[h2 % N.last.length]}`;
}

/** A group's victories, as its record keeps them: the enemy it has brought down as an escort and as a defender. */
const victories = (f: AirFleet): number => (f.rec?.kills ?? 0) + (f.rec?.saved ?? 0);

/**
 * A fighter group's aces for a battle: each slot's pilot from its share of the group's victories since the slot was
 * last filled, with those he was seen to score, if five or more.
 */
export function acesOf(g: Game, f: AirFleet, nat: string): AirAce[] {
  const V = victories(f), out: AirAce[] = [];
  for (let k = 0; k < Math.min(ACES.slots, ACES.share.length); k++) {
    const base = g.flags[`ace:${f.id}:${k}`] ?? 0, more = g.flags[`aceK:${f.id}:${k}`] ?? 0, held = g.flags[`aceN:${f.id}:${k}`] ?? 0;
    const kills = Math.floor(Math.max(0, V - base) * ACES.share[k]) + more;
    if (kills < ACES.least) continue;
    out.push({ corps: f.id, slot: k, name: aceName(nat, `${g.seed}:${f.id}:${k}:${held}`), kills, r: Math.round(aceRate(kills) * 100) / 100 });
  }
  return out;
}

/**
 * The campaign books what a fought battle saw of its aces: each one's victories that day kept as his; one killed
 * leaves his slot to a new man, who starts from the group's victories now (one who bailed out and got back keeps it).
 */
export function bookAces(g: Game, seen: AceBack[]): void {
  for (const a of seen) {
    const f = g.airFleets.find((x) => x.id === a.corps);
    if (a.fell && !a.back) {
      g.flags[`ace:${a.corps}:${a.slot}`] = f ? victories(f) : 0;
      g.flags[`aceK:${a.corps}:${a.slot}`] = 0;
      g.flags[`aceN:${a.corps}:${a.slot}`] = (g.flags[`aceN:${a.corps}:${a.slot}`] ?? 0) + 1;
    } else if (a.scored > 0) g.flags[`aceK:${a.corps}:${a.slot}`] = (g.flags[`aceK:${a.corps}:${a.slot}`] ?? 0) + a.scored;
  }
}

const ordinal = (k: number): string => `${k}${k % 100 >= 11 && k % 100 <= 13 ? 'th' : k % 10 === 1 ? 'st' : k % 10 === 2 ? 'nd' : k % 10 === 3 ? 'rd' : 'th'}`;

/** An ace scores: "Hptm. Karl Brandt of I./JG 1 shoots down a B-17 of the 303rd Bomb Group: his 24th." */
export const aceScoredWords = (name: string, group: string, victim: string, kills: number): string => `${name} of ${group} shoots down ${victim}: his ${ordinal(kills)}.`;

/** An ace falls: killed, or shot down and back to fly again. */
export const aceFellWords = (name: string, group: string, kills: number, back: boolean): string =>
  back ? `${name} of ${group}, an ace with ${kills} victories, is shot down, but gets out and will fly again.` : `${name} of ${group}, an ace with ${kills} victories, is shot down and killed.`;

/** A veteran crew's gunners score, or a veteran crew goes down. */
export const vetScoredWords = (bomber: string, crew: number, flown: string, victim: string): string => `The gunners of ${bomber}, a veteran crew of ${crew} ${flown}s, shoot down ${victim}.`;
export const vetFellWords = (bomber: string, crew: number, flown: string): string => `${bomber} goes down: a veteran crew, ${crew} ${flown}s flown.`;

/** How many aces the after card names, the best first. */
const ACES_NAMED = 3;
/** How many of the veteran crews lost the after card names. */
const VETS_NAMED = 4;

/** The after card's account of the aces and the veteran crews (at most three lines). */
export function aceLines(o: { aces: (AceBack & { group: string; kills: number })[]; vets: { flew: number; lost: string[]; shot?: number } }): string[] {
  const out: string[] = [];
  const list = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
  const up = o.aces.filter((a) => !a.fell || a.back);
  // Those with something to tell one by one, the best first; the others together.
  const did = up.filter((a) => a.scored || a.fell).sort((a, b) => b.scored - a.scored), idle = up.filter((a) => !a.scored && !a.fell);
  const who = (a: AceBack & { group: string }): string => `${a.name} (${a.group})`;
  // (A great raid has a dozen aces up: the three best by name, the others' victories in one figure.)
  const best = did.length > ACES_NAMED + 1 ? did.slice(0, ACES_NAMED) : did, rest = did.slice(best.length), more = rest.reduce((n, a) => n + a.scored, 0);
  const told = [
    did.length ? list([...best.map((a) => `${who(a)} ${a.scored ? `shot down ${a.scored}, now ${a.kills}` : `scored nothing, still ${a.kills}`}${a.fell ? ', shot down but safe' : ''}`),
      ...(rest.length ? [`${rest.length} others ${more ? `shot down ${more} between them` : 'scored nothing'}`] : [])]) : '',
    idle.length ? (idle.length > ACES_NAMED ? `${idle.length} scored nothing` : `${list(idle.map(who))} scored nothing`) : '',
  ].filter(Boolean);
  if (told.length) out.push(`Aces: ${told.join('; ')}.`);
  const dead = o.aces.filter((a) => a.fell && !a.back);
  if (dead.length) out.push(`Killed: ${list(dead.map((a) => `${a.name} (${a.group}), ${a.kills} victories`))}.`);
  const shot = o.vets.shot ? `, their gunners shot down ${o.vets.shot}` : '';
  // (A big raid loses dozens: a few by name, the most flown first as the battle hands them over, and the rest as a number.)
  const lost = o.vets.lost, few = lost.length > VETS_NAMED + 1 ? [...lost.slice(0, VETS_NAMED), `${lost.length - VETS_NAMED} more`] : lost;
  if (o.vets.flew) out.push(`Veteran crews: ${o.vets.flew} flew, ${o.vets.flew - lost.length} came home${shot}${lost.length ? `; lost ${list(few)}` : ''}.`);
  return out;
}
