// Room at home for a new corps (release 2; the campaign playtest of 24 December 2026, third look, find 1: "Corps that are
// paid for never appear once every province is full"). A province holds five corps, so a country of three provinces has
// places for fifteen. A corps that was ready with no place left anywhere was struck off without a word, and its price and
// its men were gone: seven of nineteen in Hungary, eleven of fifteen in Slovakia.
//
// For the player's country, whether he gives the order or his staff:
// 1. An order that could find no room is refused, and says why (whyNoPlace; every order in economy.ts, arsenal.ts and
//    surplus.ts asks it, and the BUILD board shows it). The corps on order hold their places from the day they are paid for.
// 2. Where no place is free, the divisions of an ordinary new corps join a corps of the same arm that stands at home and
//    has room for them, up to the size the BUILD board gives a corps (unitcards.json, 'sizes'). The order says so in its
//    own name, "Infantry division for XIV Corps" (the fourth look of that playtest: "XVIII Corps ordered", and nobody
//    heard of XVIII Corps again).
// 3. A corps that is ready and finds neither waits on the order list until there is room, and the news says so once. It
//    holds no factory's line meanwhile, and can be taken back for its price and its men.
// 4. In a country with half its places taken, his staff's smaller corps fill up the corps of less than full size that
//    stand at home before they take places of their own (staffspends.ts): fewer armies to move, and each worth moving.
//
// Computer countries are left as they were: in two whole wars of four years nobody played, none of them lost a corps so.

import { allied, headline, roomless, theName } from './game';
import { canRaise, specOf } from './economy';
import { inExile } from './exile';
import { captured } from './lines';
import { divisionsOf, growCorps } from './armies';
import { islandOf, roomLeft } from './islands';
import { lookAt } from './look';
import { binds } from './rifles';
import { isTeam } from './teams';
import { townName } from './towns';
import { RETRAIN, SIZES, ownCorpsOn, retrainOn } from './unitcards';
import type { Build, Corps, Game, Kind, Region } from './types';

/** Whether these rules are this country's: the player's own, in the grand campaign. */
export const billeted = (g: Game, nat: string): boolean => g.flags.open === 1 && nat === g.human;

/** How many corps the province still has places for, counted as a corps that is ready counts them (economy.ts deliver). */
const placesAt = (g: Game, nat: string, r: Region): number => Math.max(0, Math.floor(roomLeft(g, r, nat, r.units.filter((u) => allied(g, u.nat, nat) && !roomless(g, u)).length) + 1e-9));
/** The places of the whole country, taken or not, and how many of them are free, the corps on order not counted. */
export function homePlaces(g: Game, nat: string): { all: number; free: number } {
  let all = 0, free = 0;
  for (const r of g.regions) if (canRaise(g, nat, r)) { const at = placesAt(g, nat, r); free += at; all += at + r.units.filter((u) => allied(g, u.nat, nat) && !roomless(g, u)).length; }
  return { all, free };
}
/** The corps on order that will need a place of their own. */
const onOrder = (g: Game, nat: string): Build[] => g.nations[nat].queue.filter((b) => b.what === 'corps' && b.joins === undefined);
/** The divisions on order for a corps that stands. */
const coming = (g: Game, c: Corps): number => g.nations[c.nat].queue.reduce((n, b) => n + (b.joins === c.id ? b.divs ?? 0 : 0), 0);

/** The most divisions a corps of this arm is ever raised with. */
const mostOf = (g: Game, kind: Kind): number => Math.max(specOf(g, kind)?.divs ?? 0, ownCorpsOn(g) ? SIZES.most : 0);
/** A corps at home that new divisions of its arm can join: an ordinary one, whole, in the field and under his own orders. */
const takes = (g: Game, nat: string, c: Corps, kind: Kind): boolean => c.nat === nat && !c.dead && c.kind === kind && !c.elite && !c.airborne && !c.vol && !c.raised && c.full === undefined
  && c.town === undefined && c.joint === undefined && c.leave === undefined && !c.school && !c.retrain && !c.lent && c.lending === undefined && c.whole === undefined && c.part === undefined
  && c.supplied && canRaise(g, nat, g.regions[c.reg]) && !islandOf(g, g.regions[c.reg]);
/** The corps that could take so many more divisions of this arm and stay within `most`, those on order for it counted, the best first: where they form up, then the smallest. */
function hosts(g: Game, nat: string, kind: Kind, divs: number, region: number, most = mostOf(g, kind)): Corps[] {
  if (kind === 'eng' || kind === 'fort' || isTeam({ kind }) || binds(g, nat)) return [];
  const size = (c: Corps): number => c.divs + coming(g, c);
  return g.corps.filter((c) => c.divs + divs <= most && takes(g, nat, c, kind) && size(c) + divs <= most).sort((a, b) => Number(b.reg === region) - Number(a.reg === region) || size(a) - size(b) || a.id - b.id);
}

/** No order asks for more corps than this at a time (raiseboard.ts: nine at one press). */
const MOST_ASKED = 10;

/**
 * How many more corps can be ordered now and find a place of their own (no more than MOST_ASKED are counted): the free places, less the corps on order. (A
 * captured town's factories raise theirs in the town itself, lines.ts: `region` names the place the order is for.)
 */
export function placesLeft(g: Game, nat: string, region = -1): number {
  const L = lookAt(g);
  return L ? L.once(`places:${nat}:${region}`, () => leftNow(g, nat, region)) : leftNow(g, nat, region);
}
function leftNow(g: Game, nat: string, region: number): number {
  const orders = onOrder(g, nat), r = g.regions[region] as Region | undefined;
  const there = r && captured(g, nat, r) ? Math.max(0, placesAt(g, nat, r) - orders.filter((b) => b.line === region).length) : 0;
  // (Counted only as far as anybody asks: the BUILD board asks this for every unit, and a great country has a hundred provinces.)
  let free = 0;
  for (const x of g.regions) if (canRaise(g, nat, x) && (free += placesAt(g, nat, x)) >= orders.length + MOST_ASKED) break;
  return free - orders.length + there;
}

/** How many corps of this arm and size could join those that stand, once every place is taken: those on order that will have to are counted off. */
function joinsLeft(g: Game, nat: string, kind: Kind, divs: number, region: number): number {
  let room = 0;
  for (const c of hosts(g, nat, kind, divs, region)) room += Math.floor((mostOf(g, kind) - c.divs - coming(g, c)) / divs);
  return Math.max(0, room + Math.min(0, placesLeft(g, nat, region)));
}
/** Whether a new corps ordered now would join one that stands, for want of a place of its own. */
export const joinsOne = (g: Game, nat: string, kind: Kind, divs: number, region: number): boolean => placesLeft(g, nat, region) <= 0 && joinsLeft(g, nat, kind, divs, region) > 0;

/** How many corps of this arm and size the player can order at once before the country is full: places, and room in the corps that stand (none for one that joins no other, `alone`). Infinity for every other country. */
export const roomsFor = (g: Game, nat: string, kind: Kind, divs: number, region = -1, alone = false): number =>
  (!billeted(g, nat) ? Infinity : Math.max(0, placesLeft(g, nat, region)) + (alone || divs <= 0 ? 0 : joinsLeft(g, nat, kind, divs, region)));

const COUNT = ['no', 'one', 'two', 'three', 'four', 'five', 'six'];
const some = (k: number): string => `${COUNT[k] ?? k} division${k === 1 ? '' : 's'}`;

/** How such a refusal opens. */
export const NO_ROOM = 'No room for it';

/** Why no more corps of this arm and size can be ordered: no place of its own, and no corps at home its divisions could join. Null where there is one, and for every country but the player's. `alone`: a corps that joins no other (a special formation, a cadre, airborne troops). */
export function whyNoPlace(g: Game, nat: string, kind: Kind, divs: number, region = -1, alone = false): string | null {
  if (!billeted(g, nat) || placesLeft(g, nat, region) > 0 || (!alone && divs > 0 && joinsOne(g, nat, kind, divs, region))) return null;
  const smaller = !alone && ownCorpsOn(g) && divs > SIZES.least && joinsOne(g, nat, kind, SIZES.least, region);
  const way = smaller ? `${upOne(some(SIZES.least))} would still find a place in a corps that stands.` : '', again = !way && retrainOn(g) && RETRAIN.kinds.includes(kind) ? ', or retrain one that stands' : '';
  // (The second night of whole campaigns, 26 December 2026: Belgium fought on from the Congo, and for nine months its force
  // was held up because "every province of Belgium holds five corps", with Brussels German and 25 provinces of the Congo
  // empty.) Where new corps form in one place or two, or in the few harbours of a government in exile, they are named.
  const at = g.regions.filter((r) => canRaise(g, nat, r)).map((r) => townName(r)), one = at.length === 1;
  if (at.length && at.length <= (inExile(g, nat) ? 3 : 2))
    return `${NO_ROOM}: ${one ? `new corps form at ${at[0]} alone, and it holds five` : `new corps form at ${at.slice(0, -1).join(', ')} and ${at[at.length - 1]} alone, and each holds five`}, those on order counted. ${way || `March a corps away from ${one ? 'there' : 'one of them'} first${again}.`}`;
  return `${NO_ROOM}: every province of ${theName(g.nations[nat])} holds five corps, those on order counted. ${way || `March a corps out of the country first${again}.`}`;
}
const upOne = (s: string): string => s[0].toUpperCase() + s.slice(1);

/** Whether not even the smallest corps of this arm would find room at home: then neither men nor money would help him. */
export const noRoomAtAll = (g: Game, nat: string, kind: Kind, divs: number, region: number): string | null => whyNoPlace(g, nat, kind, ownCorpsOn(g) ? Math.min(divs, SIZES.least) : divs, region);

/** What the BUILD board says in place of where a corps forms up, when its divisions will join one that stands; '' otherwise. */
export function joinsWords(g: Game, nat: string, kind: Kind, divs: number, region: number): string {
  const c = billeted(g, nat) && divs > 0 && joinsOne(g, nat, kind, divs, region) ? hosts(g, nat, kind, divs, region)[0] : undefined;
  return c ? `Every province is full: ${divs === 1 ? 'the division joins' : 'the divisions join'} ${c.name} at ${townName(g.regions[c.reg])}.` : '';
}

/** Makes an order of divisions for a corps that stands: it bears that corps' name, and forms none of its own. `full`: every place at home is taken; otherwise it is his staff's, up to the arm's own size. */
export function meantFor(g: Game, nat: string, b: Build, full: boolean): void {
  const c = b.kind && b.divs ? hosts(g, nat, b.kind, b.divs, b.region, full ? mostOf(g, b.kind) : specOf(g, b.kind)?.divs ?? 0)[0] : undefined;
  if (!c) return;
  const arm = (specOf(g, b.kind!)?.label ?? 'New corps').replace(/ corps$/i, '');
  b.joins = c.id;
  b.name = `${b.divs === 1 ? `${arm} division` : `${upOne(COUNT[b.divs!] ?? String(b.divs))} ${arm[0].toLowerCase()}${arm.slice(1)} divisions`} for ${c.name}`;
}

/** Whether his staff's smaller corps should fill up one that stands: half the country's places are taken, and there is one under full size. */
export function fillsUp(g: Game, nat: string, kind: Kind, divs: number, region: number): boolean {
  if (!billeted(g, nat)) return false;
  const p = homePlaces(g, nat);
  return (p.free - onOrder(g, nat).length) * 2 < p.all && hosts(g, nat, kind, divs, region, specOf(g, kind)?.divs ?? 0).length > 0;
}

/**
 * An ordinary corps' divisions, ready this month, join one that stands at home, if any has room for them: the one they were
 * ordered for first; then, `full` where no place is left in the country, any up to the largest size a corps is raised with;
 * otherwise only up to its arm's own size (his staff's fillsUp). True where they did.
 */
export function joinHome(g: Game, nat: string, b: Build, xp: number, org: number, full: boolean): boolean {
  if (!billeted(g, nat) || !b.kind || !b.divs || b.elite || b.airborne || b.cadre !== undefined || b.surplus || b.revive !== undefined) return false;
  const c = (b.joins !== undefined ? hosts(g, nat, b.kind, b.divs, b.region).find((x) => x.id === b.joins) : undefined) ?? hosts(g, nat, b.kind, b.divs, b.region, full ? mostOf(g, b.kind) : specOf(g, b.kind)?.divs ?? 0)[0];
  if (!c) return false;
  const was = c.divs, mix = (old: number, fresh: number): number => (old * was + fresh * b.divs!) / (was + b.divs!);
  c.xp = mix(c.xp, Math.max(xp, b.vetXp ?? 0)); c.org = mix(c.org, org); c.str = mix(c.str, 1);
  growCorps(g, c, b.divs, b.kind);
  const fresh = divisionsOf(g, c).slice(was).map((d) => `the ${d.name}`), who = fresh.length > 1 ? `${fresh.slice(0, -1).join(', ')} and ${fresh[fresh.length - 1]}` : fresh[0];
  headline(g, 'info', `${upOne(who)} ${fresh.length > 1 ? 'have' : 'has'} joined ${c.name} at ${townName(g.regions[c.reg])}, now ${some(c.divs)} strong${full ? ': no province at home has room for one more corps' : ''}.`, nat, c.reg);
  return true;
}

/** A corps of the player's that is ready and has nowhere to form up stays on order, month by month, until it has. */
export function waitForRoom(g: Game, nat: string, b: Build): void {
  if (b.waits === undefined) {
    b.waits = g.turn;
    // (In a country overrun it is ground he wants, not room.)
    const why = homePlaces(g, nat).all > 0 ? 'every province at home holds five corps. It waits until one marches out' : 'no home ground is left for it to form up on. It waits until you have some back';
    headline(g, 'event', `${b.name} is ready, but ${why}; or take the order back for its price and its men.`, nat, b.region);
  }
  b.eta = g.turn + 1;
  g.nations[nat].queue.push(b);
}
