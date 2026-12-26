// Fight on from the colonies (release 2; built switched off on 22 December 2026). Brian's rule for the whole game: no
// historical handcuffs.
//
// A country gives in when its capital, its home provinces and its army are gone, and a player's campaign ended with it.
// In a player's Netherlands that was May 1940, nine months in, with the whole East Indies, the army there and the fleet
// untouched. On the whole-world map that is a war half fought.
//
// So where the player's home country falls while he holds ground of his own overseas, his government sails to the best
// port of it and leads the war from there. What was at home is lost: the army that stood there, the aircraft on its
// fields, the corps still forming and a share of the treasury. What he had overseas, at sea or on an ally's ground stays
// his, so an army shipped out in time is an army saved. From then on the colonies are the country: they pay him, his
// corps are raised in their ports. A country with no army overseas (Belgium, Portugal) finds the colony's own troops
// mustered at the new seat. A seat that is taken moves to the next port while he holds more than half of them,
// and he falls for good when it is lost with less than that. If his side frees the old capital the government goes home.
//
// The player's own country only: a computer's country that falls passes its colonies to a keeper, as before. The numbers
// and the words are in data/campaign/exile.json. Flags, so it is saved with the campaign:
//   exile        the switch
//   exile:<nat>  the month the government sailed
//   exhome:<nat> the capital it left (the province's number)
import data from '../../data/campaign/exile.json';
import NATIONS from '../../data/campaign/nations.json';
import { handedOver, holdersNow } from './buildings';
import { COLLAPSE, addCorps, allied, armySize, atWar, bloc, capitalDistances, goHome, headline, homeLost, homeOf, landApart, placeName, pluralName, removeCorps, theName } from './game';
import { capitalThreat } from './liberation';
import { besieged, garrisonOf } from './siege';
import type { Corps, Game, Region } from './types';
import { FAR_FIRST, farOn } from './world';

interface Rules {
  least: number; gone: number; hold: number; purse: number; works: number; court: number; men: number; gold: number;
  muster: { under: number; each: number; least: number; xp: number; names: Record<string, string>; name: string };
  says: { on: string; off: string };
  lines: { sails: string; muster: string; moves: string; last: string; back: string; gives: string; ends: string };
}
export const EXILE = data as unknown as Rules;

/** The switch as set (the options row). */
export const exileSet = (g: Game): boolean => g.flags.exile === 1;
/** Switches it on or off in a campaign under way. A government already overseas stays there. */
export function setExile(g: Game, on: boolean): boolean {
  if (on) g.flags.exile = 1;
  else delete g.flags.exile;
  g.supplyDirty = true;
  return exileSet(g);
}

/** True while a country is led from its colonies. */
export const inExile = (g: Game, nat: string): boolean => g.flags[`exile:${nat}`] !== undefined;
/** Whether a province is overseas for its country: a colony, unless the government sits in the colonies. */
export const abroad = (g: Game, nat: string, r: Region): boolean => !!r.overseas && !inExile(g, nat);
/** The ground a country led from its colonies stands or falls by, and what each province of it weighs. */
export const newHome = (nat: string, r: Region): boolean => r.owner === nat && !!r.overseas;
export const newHomeWorth = (r: Region): number => 1 + r.vp;

/**
 * The colonies that feed the troops standing in them, for the supply picture (game.ts computeSupply): those of a
 * country that came to the war with no shipping for an army. Whoever garrisons them was raised there and lives off the
 * land, as the Dutch army of the Indies did. Without this a player's Netherlands lost every garrison from Medan to
 * Ambon to hunger three months after Germany marched in, with the nearest enemy an ocean away. It feeds them on that
 * ground alone: an army that goes over the border needs a port or a capital behind it like any other. Countries whose
 * armies go overseas in their own ships (Britain, America, Japan, Italy) are fed by those ships, or go hungry.
 */
export const colonyLarder = (g: Game, nat: string): number[] => colonyLarders(g)(nat);
/** colonyLarder for one country after another while nothing moves: the provinces are gone through once for them all. */
export function colonyLarders(g: Game): (nat: string) => number[] {
  if (!exileSet(g) || !farOn(g)) return () => NONE;
  let by: Map<string, number[]> | null = null;
  return (nat) => {
    if (g.nations[nat].seaSupply || ((NATIONS as Record<string, { sealift?: number }>)[nat]?.sealift ?? 0) > 0) return NONE;
    if (!by) {
      by = new Map();
      for (let id = FAR_FIRST; id < g.regions.length; id++) {
        const r = g.regions[id];
        if (!r.overseas || r.owner !== r.ctrl || besieged(g, r)) continue;
        const l = by.get(r.owner);
        if (l) l.push(id); else by.set(r.owner, [id]);
      }
    }
    return by.get(nat) ?? NONE;
  };
}
const NONE: number[] = [];

const fill = (text: string, words: Record<string, string>): string => text.replace(/\{(\w+)\}/g, (_, k: string) => words[k] ?? '');

/** What lies round a port in his own colonies, `STEPS` provinces deep: a seat needs a country behind it. */
const STEPS = 5;
function behind(g: Game, nat: string, at: Region): number {
  const seen = new Set([at.id]);
  let ring = [at], sum = 0;
  for (let k = 0; k <= STEPS && ring.length; k++) {
    const next: Region[] = [];
    for (const r of ring) {
      sum += newHomeWorth(r) + r.fac;
      for (const j of r.nb) if (!seen.has(j) && newHome(nat, g.regions[j]) && g.regions[j].ctrl === nat) { seen.add(j); next.push(g.regions[j]); }
    }
    ring = next;
  }
  return sum;
}

/**
 * Where the player's government would sail if his capital fell today, or null: the switch off, a country that is not
 * his, too little left overseas, or, for one led from its colonies already, half of them lost. The best free port, by
 * the town itself, the colony behind it and the troops in it; never one with an enemy army round it or beside it.
 */
export function seatFor(g: Game, nat: string): Region | null {
  if (!exileSet(g) || nat !== g.human || !farOn(g) || g.flags.open !== 1) return null;
  if (g.flags.laydown === 0) return null; // (laydown.ts: his country lays down its arms at this moment, on his word, and no government sails on)
  if (inExile(g, nat) && homeLost(g, nat) > 1 - EXILE.hold) return null;
  const mine = g.regions.filter((r) => newHome(nat, r) && r.ctrl === nat);
  if (mine.length < EXILE.least) return null;
  const foe = (r: Region): boolean => r.units.some((u) => !u.dead && atWar(g, u.nat, nat));
  const worth = (r: Region): number => 3 * r.vp + 2 * r.fac + (r.fort ? 1 : 0) + behind(g, nat, r) / 5 + r.units.reduce((s, u) => s + (u.nat === nat && !u.dead ? 0.5 * u.divs * u.str : 0), 0);
  const ports = mine.filter((r) => r.port && r.id !== g.nations[nat].capital && !besieged(g, r) && !foe(r) && !r.nb.some((j) => foe(g.regions[j])));
  return ports.map((r) => ({ r, w: worth(r) })).sort((a, b) => b.w - a.w || a.r.id - b.r.id)[0]?.r ?? null;
}

/** What the seat of a government in exile weighs in the ground it stands or falls by, while his side still holds it: a share, 0 to 1. */
export function seatShare(g: Game, nat: string): number {
  const seat = g.regions[g.nations[nat].capital];
  if (!inExile(g, nat) || !seat || homeOf(g, seat) !== nat || !allied(g, nat, seat.ctrl)) return 0;
  let all = 0;
  for (const r of g.regions) if (homeOf(g, r) === nat) all += newHomeWorth(r);
  return all ? newHomeWorth(seat) / all : 0;
}

/**
 * Where the government would sail with its present seat lost. For one at home that is `seatFor`. For one in exile the seat
 * goes with the rest: in January 1943 Batavia itself, and a beach beside it, carried the Indies past the half, and the
 * warnings had promised Soerabaja (the small countries' playtest of 25 December 2026, find 16). `more` is the share of his colonies
 * reckoned lost besides.
 */
export function seatAfter(g: Game, nat: string, more = 0): Region | null {
  const seat = g.regions[g.nations[nat]?.capital];
  if (seat && inExile(g, nat) && allied(g, nat, seat.ctrl)) {
    if (homeLost(g, nat) + seatShare(g, nat) + more > 1 - EXILE.hold) return null;
    if (g.regions.filter((r) => newHome(nat, r) && r.ctrl === nat && r !== seat).length < EXILE.least) return null;
  }
  return seatFor(g, nat);
}

/**
 * The colonies' own troops report to a government that has no army overseas: one division at its new seat, as strong as
 * the colonies are wide. Belgium's Congo and Portugal's Africa start the war with nobody on the map, and a player led
 * from there waited half a year for his first soldier. Null where he has troops enough (exile.json `muster`).
 */
function muster(g: Game, nat: string, seat: Region): Corps | null {
  const M = EXILE.muster;
  if (g.corps.reduce((s, c) => s + (c.nat === nat && !c.dead ? c.divs * c.str : 0), 0) >= M.under) return null;
  const held = g.regions.filter((r) => newHome(nat, r) && r.ctrl === nat).length;
  const name = M.names[nat] ?? fill(M.name, { adj: g.nations[nat].adj });
  const c = addCorps(g, nat, name, 'inf', 1, seat.id, { xp: M.xp });
  c.str = Math.min(1, Math.max(M.least, M.each * held));
  return c;
}

/** What the news of a new seat adds where no other port could take the government after it (Belgium's Matadi from the first day). */
const lastWords = (g: Game, nat: string, seat: Region): string =>
  seatAfter(g, nat) || COLLAPSE.capital + COLLAPSE.home * (homeLost(g, nat) + seatShare(g, nat)) < g.nations[nat].resilience ? '' : ` ${fill(EXILE.lines.last, { seat: seat.name })}`;

function moveSeat(g: Game, nat: string, to: Region): void {
  const n = g.nations[nat];
  for (const r of g.regions) if (r.owner === nat && r.cap && r !== to) r.cap = false;
  to.cap = true;
  n.capital = to.id;
  g.capDist[nat] = capitalDistances(g, to.id);
  g.supplyDirty = true;
}

/**
 * The player's home country falls to `by`: his government sails, if it has anywhere to go. True where it did, and the
 * country fights on; false where it falls as it always has (game.ts capitulate goes on).
 */
export function sailAway(g: Game, nat: string, by: string): boolean {
  const seat = seatFor(g, nat);
  if (!seat) return false;
  const n = g.nations[nat], was = holdersNow(g), old = n.capital, home = theName(n, true);
  if (inExile(g, nat)) {
    // The seat in the colonies is lost and most of them are not: the government moves on, as Java's ports fell one by one.
    if (n.pp > 0) n.pp *= EXILE.gold;
    moveSeat(g, nat, seat);
    headline(g, 'fall', `${fill(EXILE.lines.moves, { old: g.regions[old].name, adj: n.adj, seat: seat.name })}${lastWords(g, nat, seat)}`, nat, seat.id, { arm: 'land', won: by, lost: nat });
    return true;
  }
  const atHome = (r: Region): boolean => r.owner === nat && !r.overseas && !landApart(g, r);
  // What stood at home lays down its arms with it (as an army does that surrenders with its country: no memorial wall).
  for (const c of [...g.corps]) if (c.nat === nat && atHome(g.regions[c.reg])) removeCorps(g, c);
  g.airFleets = g.airFleets.filter((f) => f.nat !== nat || f.ship !== undefined || !atHome(g.regions[f.base]));
  n.queue = [];
  if (n.pp > 0) n.pp *= EXILE.gold;
  // The ground at home is the victor's, but for what an ally's troops still hold.
  for (const r of g.regions) {
    if (!atHome(r) || r.ctrl !== nat) continue;
    for (const k of ['siege', 'sgby', 'sgm', 'sgs', 'guard']) delete g.flags[`${k}:${r.id}`];
    const stays = [...r.units, ...garrisonOf(r)].find((u) => !u.dead && u.nat !== nat && atWar(g, u.nat, by));
    r.prev = r.ctrl; r.ctrl = stays ? stays.nat : by; r.since = g.turn;
  }
  g.flags[`exile:${nat}`] = g.turn;
  g.flags[`exhome:${nat}`] = old;
  moveSeat(g, nat, seat);
  const own = muster(g, nat, seat);
  // Its army is what it has now: it is not weighed against the one it lost at home.
  n.armyPeak = armySize(g, nat);
  const left = own ? ` ${fill(EXILE.lines.muster, { troops: `The ${own.name.replace(/\s*\(.*$/, '')}`, is: pluralName(own.name) ? 'are' : 'is' })}` : '';
  headline(g, 'fall', `${fill(EXILE.lines.sails, { Home: home, adj: n.adj, seat: seat.name })}${left}${lastWords(g, nat, seat)}`, nat, seat.id, { arm: 'land', won: by, lost: nat });
  handedOver(g, was);
  return true;
}

/**
 * The governments that sit away from their own capital, for a map: the capital each left and the town it sits in now.
 * A map that marks capitals from its own file of provinces moves the mark by this (the Mac's pictures of 24 December
 * 2026: Holland fought on from Batavia and Batavia wore no capital's mark). Empty with nobody in exile.
 */
export function seatsMoved(g: Game): { nat: string; from: number; to: number }[] {
  const out: { nat: string; from: number; to: number }[] = [];
  for (const nat of Object.keys(g.nations)) {
    const from = g.flags[`exhome:${nat}`], n = g.nations[nat];
    if (from === undefined || !inExile(g, nat) || !n?.alive || !g.regions[from] || !g.regions[n.capital] || n.capital === from) continue;
    out.push({ nat, from, to: n.capital });
  }
  return out;
}

/**
 * (The small countries' playtest of 25 December 2026.) Home ground of the player's that a power took from his enemy which is
 * not his ally, and would hand back to a fallen country (liberation.ts whyNotFreedBy asks the same of it): one in an
 * alliance, at peace with him, no friend of anyone he is at war with, with no enemy of its own in the province or beside it.
 * A player's Netherlands in the League led its war from Batavia; the Red Army drove the Germans out of Holland in August
 * 1943, and Belgium, France and Norway, which had given in, came back, while the one country that never had stayed Soviet
 * for good. Yugoslavia's Slovenia, taken back from Italy in 1944, stayed Soviet too. An ally's hand gives ground back as it
 * is taken (game.ts capture), and only a fallen country was given it by anyone else's. The player's country alone: between
 * two countries of the computer's nothing is changed.
 */
function freedFor(g: Game, nat: string, r: Region): boolean {
  const by = r.ctrl, H = g.nations[by], took = r.prev ? g.nations[r.prev] : undefined;
  if (by === nat || !H?.alive || !bloc(H) || allied(g, nat, by) || atWar(g, nat, by)) return false;
  // (Taken from one who was his enemy, and not from him, nor from one he has made his peace with.)
  if (!took || took.id === nat || took.id === by || (took.alive && !atWar(g, nat, took.id))) return false;
  if (g.nations[nat].atWar.some((e) => allied(g, by, e)) || besieged(g, r)) return false;
  const foe = capitalThreat(g, r, by);
  return !foe.inIt && !foe.next;
}
/** As the player's month opens: every such power hands his ground back, in one line of news each, and its corps there go home. */
function handedBack(g: Game, nat: string): void {
  if (g.flags.open !== 1) return;
  const by = new Map<string, Region[]>();
  for (const r of g.regions) if (r.owner === nat && !r.overseas && freedFor(g, nat, r)) by.set(r.ctrl, [...(by.get(r.ctrl) ?? []), r]);
  if (!by.size) return;
  const was = holdersNow(g);
  for (const [who, rs] of by) {
    const names = rs.map((r) => placeName(r.name)), said = names.length < 4 ? names : [...names.slice(0, 2), `${names.length - 2} more provinces`];
    headline(g, 'event', fill(EXILE.lines.gives, { By: theName(g.nations[who], true), places: said.length > 1 ? `${said.slice(0, -1).join(', ')} and ${said[said.length - 1]}` : said[0], them: rs.length > 1 ? 'them' : 'it' }), nat, rs[0].id);
    for (const r of rs) { r.prev = r.ctrl; r.ctrl = nat; r.since = g.turn; }
  }
  for (const rs of by.values()) for (const r of rs) goHome(g, r);
  g.supplyDirty = true;
  handedOver(g, was);
}

/** As its month opens: the old capital is in its own side's hands again, and the government goes home. */
export function homeComing(g: Game, nat: string): boolean {
  if (!inExile(g, nat)) return false;
  const old = g.regions[g.flags[`exhome:${nat}`]], n = g.nations[nat];
  if (!old || !n?.alive || !allied(g, nat, old.ctrl) || besieged(g, old)) return false;
  const from = g.regions[n.capital], was = holdersNow(g);
  // What his allies have freed of the country is his again; what the enemy still holds is still to be won.
  for (const r of g.regions) if (r.owner === nat && !r.overseas && r.ctrl !== nat && allied(g, nat, r.ctrl) && !besieged(g, r)) { r.prev = r.ctrl; r.ctrl = nat; r.since = g.turn; }
  delete g.flags[`exile:${nat}`];
  delete g.flags[`exhome:${nat}`];
  moveSeat(g, nat, old);
  n.armyPeak = armySize(g, nat);
  headline(g, 'event', fill(EXILE.lines.back, { Home: theName(n, true), adj: n.adj, seat: from?.name ?? '' }), nat, old.id);
  handedOver(g, was);
  return true;
}

/**
 * A country led from its colonies has fallen for good (game.ts capitulate), beaten or by the player's own word (laydown.ts): its
 * seat is the capital it left again, and nothing marks it as led from overseas. It kept both, so that a Netherlands which had
 * laid down its arms at Batavia was a free country two months later, with the player at its head: Australia had taken Batavia
 * into its keeping, and whoever holds a fallen country's capital frees it (liberation.ts). Its freedom is won at home, as any
 * other's is. (Found by breaking the game on purpose, 26 December 2026.)
 */
export function exileOver(g: Game, nat: string): void {
  if (!inExile(g, nat)) return;
  const old = g.regions[g.flags[`exhome:${nat}`]];
  delete g.flags[`exile:${nat}`];
  delete g.flags[`exhome:${nat}`];
  if (old) moveSeat(g, nat, old);
}

/**
 * As his month opens: the way home, or the way out. A country of strong will does not give in when its home ground is
 * gone (Britain's army and Empire fight on past the loss of the islands), and was left with a capital in enemy hands,
 * no town to raise a corps in and a tenth of its colonies' pay. Its government sails as well once the capital and
 * `gone` of the home country are the enemy's, and moves on from a seat in the colonies that has fallen.
 */
export function exileMonth(g: Game, nat: string): void {
  if (nat !== g.human) return;
  handedBack(g, nat);
  if (homeComing(g, nat)) return;
  const n = g.nations[nat], seat = g.regions[n?.capital ?? -1];
  if (!n?.alive || !seat || !exileSet(g) || !atWar(g, nat, seat.ctrl)) return;
  if (inExile(g, nat) || homeLost(g, nat) >= EXILE.gone) sailAway(g, nat, seat.ctrl);
}

/**
 * A warning's words about the end of the campaign (danger.ts), put right where his government would sail instead: the
 * country is lost, and he plays on. (Led from the colonies already, nothing is said of a home country that is gone.)
 */
export function endWords(g: Game, nat: string, text: string): string {
  let t = text;
  if (inExile(g, nat)) t = t.replace(/\bhome ground\b/g, 'ground').replace(/\bhome provinces\b/g, 'provinces');
  const seat = seatAfter(g, nat);
  if (!seat) return t;
  const ends = fill(EXILE.lines.ends, { seat: seat.name });
  return t.replace(/\bgives in\b/g, 'is lost').replace(/\b([Yy])our campaign ends( with it)?\b/g, (_, y: string) => y + ends.slice(1));
}
