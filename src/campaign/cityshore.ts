// Cities are not stormed from the sea (release 2; built 24 December 2026, OFF until the owner answers). Found by
// playing Japan through a whole Pacific war by hand that day: in the month war was declared, two formations landed
// straight into Manila, which two divisions held, at 2.9 to 1, and the Philippines were over in one press. A landing in
// the month a war opens fights at its full strength and is met by nobody at sea (navy.ts surpriseOn), so a held city,
// the hardest ground there is, was the easiest prize on the map.
//
// Where this rule reads, no force lands from the sea in a city (a province whose ground is 'urban') while enemy troops
// stand in it, where the city has ground beside it to come by: a land neighbour held by the force's own side or by an
// enemy of its own. The force lands on a shore beside the city and marches in. An empty city is walked into from its
// quay as before; a city alone on its rock, or with only a neutral's ground round it, is stormed from the sea as
// before, there being no other way in; airborne troops drop as before. It reads who stands where, never a date.
//
// One refusal in navy.ts whyNotLand, which every landing passes, the player's and a computer staff's alike; and one
// list in ai.ts landings, so that a landing a staff's plan names for a shut city goes ashore beside it.
//
// (The playtest by hand of 25 December 2026.) The refusal is asked last, of a force that could otherwise sail there,
// so that it tells a player no more of a city than his landing card would: asked first it answered from any port on
// earth whether Tokyo was held. And it names to him only the shores beside the city that this force's own landing
// card lets it reach, the best card first (never "the least held first", which gave true strengths away); where the
// force can reach none of them it says so, with what bars the first.
//
// Behind the flag 'cityshore', in the grand campaign at the stops the table names, on the chart that reaches the far
// side (as secondwave.ts reads). It keeps nothing: a save has no new field. With the switch off nothing here is read.
//
// A leaf beside navy.ts: it calls game.ts's functions only when it is asked, never as the files load.

import data from '../../data/campaign/cityshore.json';
import type { Game, Region } from './types';
import { allied, atWar, placeName } from './game';
import { stopOf } from './history';
import { farOn } from './world';

interface Rules { stops: number[]; names: number; says: Record<string, string> }
export const CITYSHORE = data as unknown as Rules;

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));

/** The switch as set (the options row). */
export const cityShoreSet = (g: Game): boolean => g.flags.cityshore === 1;
/** Switches the rule on or off in a campaign under way. It keeps nothing: troops already ashore stay there. */
export function setCityShore(g: Game, on: boolean): boolean {
  if (on) g.flags.cityshore = 1;
  else delete g.flags.cityshore;
  return cityShoreSet(g);
}
/** True where the rule reads: the switch on, in the grand campaign, at the stops the table names, on the whole-world chart. */
export const cityShoreOn = (g: Game): boolean => g.flags.cityshore === 1 && g.flags.open === 1 && CITYSHORE.stops.includes(stopOf(g)) && farOn(g);

/** The switch's own words. */
export const cityShoreSays = (on: boolean): string => (on ? CITYSHORE.says.on : CITYSHORE.says.off);

/** The enemy divisions that stand in a province, as this country counts its enemies. */
const heldBy = (g: Game, nat: string, r: Region): number => r.units.reduce((n, u) => n + (!u.dead && atWar(g, u.nat, nat) ? u.divs : 0), 0);
/** The ground beside a province that a country could come by: held by its own side, or by an enemy of its own. */
const ways = (g: Game, nat: string, r: Region): Region[] => r.nb.map((i) => g.regions[i]).filter((x) => allied(g, nat, x.ctrl) || atWar(g, nat, x.ctrl));

/**
 * True where a city is shut to a country's landings from the sea: its ground is a city's, enemy troops of that country
 * stand in it, and there is ground beside it to come by. Never with the switch off.
 */
export function cityShut(g: Game, nat: string, to: Region): boolean {
  return cityShoreOn(g) && to.terrain === 'urban' && to.units.some((u) => !u.dead && atWar(g, u.nat, nat)) && ways(g, nat, to).length > 0;
}

/**
 * The enemy shores beside a city that is shut to a country, where a force could land in its place: on a coast, held by
 * an enemy of that country, and not themselves shut. The one the fewest enemy divisions hold comes first, then as the
 * map lists them: a staff's order. `plain`: as the map lists them, for a sentence said to a player, who is not to
 * read strengths out of an order. Empty where the city is not shut.
 */
export function shoresBeside(g: Game, nat: string, to: Region, plain = false): Region[] {
  if (!cityShut(g, nat, to)) return [];
  const out = ways(g, nat, to).filter((x) => x.seas.length > 0 && atWar(g, nat, x.ctrl) && !cityShut(g, nat, x));
  return plain ? out.sort((a, b) => a.id - b.id) : out.sort((a, b) => heldBy(g, nat, a) - heldBy(g, nat, b) || a.id - b.id);
}

/**
 * The shores a staff tries for a landing its plan names: the plan's own, in the plan's order, and after them the shores
 * beside any of them that is a city shut to it, the least held first. The plan's own list where none is shut.
 */
export function planShores(g: Game, nat: string, names: string[]): string[] {
  if (!cityShoreOn(g)) return names;
  const beside = [...new Set(names.flatMap((name) => { const r = g.byName[name]; return r ? shoresBeside(g, nat, r).map((x) => x.name) : []; }))].filter((name) => !names.includes(name));
  return beside.length ? [...names, ...beside] : names;
}

const listOf = (names: string[], last: string): string => (names.length > 1 ? `${names.slice(0, -1).join(', ')} ${last} ${names[names.length - 1]}` : names[0] ?? '');
const anyOf = (names: string[]): string => listOf(names, 'or');

/** What a force's own landing card says of a shore beside a shut city: why it cannot land there, or null and how good a landing it is (the lower the better). */
export interface BesideCard { why: string | null; rank: number }

/**
 * Why a force of this country may not land from the sea in this place, in a sentence, or null: the place is a city
 * that is shut to it. It says how to come at the city: by the ground its own side already holds beside it, by a shore
 * beside it, or by land from further off. `card`, for a sentence said to a player: what the force's own landing card
 * says of a shore (navy.ts besideCard). With it only the shores the force can land on are named, the best card first;
 * where it can land on none, the sentence names them as the map lists them and says what bars the first. Without it
 * (a computer staff, which reads no sentence) the shores beside the city, the least held first.
 */
export function cityShutLine(g: Game, nat: string, to: Region, card?: (x: Region) => BesideCard): string | null {
  if (!cityShut(g, nat, to)) return null;
  const S = CITYSHORE.says;
  const holder = to.units.find((u) => !u.dead && atWar(g, u.nat, nat))!.nat;
  const own = ways(g, nat, to).filter((x) => allied(g, nat, x.ctrl)), shores = shoresBeside(g, nat, to, !!card);
  const names = (rs: Region[]): string[] => rs.slice(0, CITYSHORE.names).map((x) => placeName(x.name));
  let how: string;
  if (own.length) how = fill(S.march, { near: anyOf(names(own)) });
  else if (!shores.length) how = S.round;
  else if (!card) how = fill(S.beside, { near: anyOf(names(shores)) });
  else {
    const asked = shores.map((x, i) => ({ x, i, ...card(x) }));
    const open = asked.filter((a) => a.why === null).sort((a, b) => a.rank - b.rank || a.i - b.i).map((a) => a.x);
    how = open.length ? fill(S.beside, { near: anyOf(names(open)) })
      : fill(shores.length > 1 ? S.none : S.noneOne, { near: listOf(names(shores), 'and'), shore: placeName(asked[0].x.name), why: asked[0].why ?? '' });
  }
  return fill(S.shut, { Holder: g.nations[holder]?.adj ?? 'Enemy', place: placeName(to.name), how });
}
