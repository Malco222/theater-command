// Forces forgotten overseas (release 2; the Pacific playtest of 24 December 2026, finds J34 and J64).
//
// Japan's main battle fleet lay in harbour at Aomori for thirty months because of one order given by hand in 1941, and
// no row of the chief of staff's list said that it waited. A reading for that list:
//   fleetRow      his fleets that he keeps under his own orders, in harbour with no order for two months or more.
// It is the war as it stands and only what his own side can see (fleetKnown for the enemy's ships). Nothing is written,
// no dice are thrown, no order is given for him, and no computer country reads it: only the bridge imports this file.
import { turnToDate } from '../core/ticket';
import { fleetKnown } from './carriers';
import { atWar, placeName } from './game';
import { NAVY, atSea, fleetReach, numberWord, shipCount, surfaceShips } from './navy';
import { seaWhere } from './sea-words';
import type { Fleet, Game } from './types';
import { voyageOn } from './voyage';

/** A row of the chief's list as this file makes it, for the bridge's own (TodoRow): `sort` tells the quiet run which of two rows of one title it is. */
export interface ForgottenRow { k: string; t: string; tip: string; tone?: number; cls?: string; n?: number; said?: string; sort?: string }

/** The longest title the 3D game draws on one line of the list, as the list's other rows keep it. */
const FITS = 34;
const fit = (...titles: string[]): string => titles.find((t) => t.length <= FITS) ?? titles[titles.length - 1];
const listed = (xs: string[]): string => (xs.length < 2 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const monthsOf = (n: number): string => (n === 1 ? 'one month' : `${numberWord(n)} months`);

// ---- A fleet that waits for him ---------------------------------------------------------------------------------

/** A fleet of his is said to wait once it has lain this many months in harbour with no order of his. */
const FLEET_WAITS = 2;

/** One fleet that waits: the months it has lain in harbour with no order, and the month it began, where that is known. */
export interface FleetWaiting { fleet: Fleet; months: number; since: number | null; /** The enemy ships seen in a sea it can reach. */ sea: number }

/** One of his own fleets, kept under his own orders, that lies in harbour fit for sea with no standing job: it does nothing until he orders it. */
const idles = (g: Game, nat: string, f: Fleet): boolean => f.nat === nat && f.ordered === true && f.stance === 'port' && shipCount(f.ships) > 0
  && !f.task && f.shadow === undefined && f.ready >= NAVY.ready.sortieAt;

/**
 * The month from which its voyage log (voyage.ts) has it in the harbour it lies in, month after month up to the last;
 * later where it did something for him from there (shelled a coast, laid mines, was sent at an enemy). Null where the
 * log is not kept, or not up to last month.
 */
function inHarbourSince(g: Game, f: Fleet): number | null {
  const log = f.voyage ?? [];
  let i = log.length - 1, t = g.turn - 1, since: number | null = null;
  if (log[i]?.t === g.turn) i--;
  if (!voyageOn(g) || log[i]?.t !== t) return null;
  for (; i >= 0 && log[i].t === t && log[i].s === 'port' && log[i].p === f.port; i--, t--) since = t;
  return Math.max(since ?? g.turn, ...[f.shelled, f.attacked, f.mined].map((x) => (x ?? -1) + 1));
}

/** His idle fleets whose months the voyage log does not tell: the bridge counts those itself, month by month, as it counts the list's standing jobs. */
export const fleetsUncounted = (g: Game, nat: string): number[] => g.fleets.filter((f) => idles(g, nat, f) && inHarbourSince(g, f) === null).map((f) => f.id);

/** The fleets that wait for him, the largest first. `counted` is the bridge's own count for a fleet the log does not tell of. */
export function fleetsWaiting(g: Game, nat: string, counted: (id: number) => number): FleetWaiting[] {
  if (!g.nations[nat]?.atWar.some((id) => g.nations[id]?.alive)) return [];
  const out: FleetWaiting[] = [];
  for (const f of g.fleets) {
    if (!idles(g, nat, f)) continue;
    const since = inHarbourSince(g, f), months = since === null ? counted(f.id) : g.turn - since;
    if (months < FLEET_WAITS) continue;
    const reach = new Set(fleetReach(g, f));
    const foe = g.fleets.find((x) => reach.has(x.zone) && atSea(x) && surfaceShips(x) > 0 && atWar(g, x.nat, nat) && fleetKnown(g, x, nat) !== 'none');
    out.push({ fleet: f, months, since, sea: foe ? foe.zone : -1 });
  }
  return out.sort((a, b) => shipCount(b.fleet.ships) - shipCount(a.fleet.ships) || a.fleet.id - b.fleet.id);
}

/**
 * The row for them, or null. Amber while the enemy is about: ships of his seen in a sea such a fleet can reach, or an
 * island or a coast of the player's lost as this month opened. Otherwise a standing job like the rest. `staff` says that
 * his admirals run the navy, so that HAND BACK TO YOUR ADMIRALS stands on the fleet's page.
 */
export function fleetRow(g: Game, nat: string, staff: boolean, counted: (id: number) => number): ForgottenRow | null {
  const all = fleetsWaiting(g, nat, counted), x = all[0];
  if (!x) return null;
  const lost = g.regions.filter((r) => r.prev === nat && r.since >= g.turn - 1 && r.seas.length > 0 && atWar(g, nat, r.ctrl));
  const near = all.filter((y) => y.sea >= 0), hot = near.length > 0 || lost.length > 0, one = all.length === 1;
  // (The log keeps three years: a wait as long as all of it is told as at least that.)
  const long = (y: FleetWaiting): string => `at ${y.fleet.port} (${y.since === null ? monthsOf(y.months) : y.since > 1 && y.since === y.fleet.voyage?.[0]?.t ? `${y.months} months or more` : `since ${turnToDate(y.since).label}, ${monthsOf(y.months)}`})`;
  const told = all.slice(0, 4).map((y) => `the ${y.fleet.name} ${long(y)}`), rest = all.length - told.length;
  const why = [
    near.length ? `Enemy ships have been seen ${seaWhere(g.seas[near[0].sea].name)}, within ${one ? 'its' : `the ${near[0].fleet.name}'s`} reach.` : '',
    lost.length ? `The enemy has just taken ${listed(lost.slice(0, 3).map((r) => placeName(r.name)))} from you.` : '',
  ].filter(Boolean).join(' ');
  const name = x.fleet.name.toUpperCase();
  return {
    k: `page:fleet:${x.fleet.id}`, t: one ? fit(`THE ${name} AWAITS YOUR ORDER`, `${name} AWAITS YOUR ORDER`, 'A FLEET AWAITS YOUR ORDER') : `${all.length} FLEETS AWAIT YOUR ORDER`,
    ...(hot ? { tone: 1, sort: 'near' } : { cls: 'fleets', n: all.length, said: `${one ? 'a fleet awaits' : `${all.length} fleets await`} your order` }),
    tip: `Under your own orders and with none to carry out, ${one ? 'this fleet lies' : 'these fleets lie'} in harbour: ${listed(rest ? [...told, `${numberWord(rest)} more`] : told)}.${why ? ` ${why}` : ''}`
      + `${staff ? ` Your admirals leave ${one ? 'it' : 'them'} to you.` : ''} Give ${one ? 'it an order' : 'each an order'}${staff ? `, or press HAND BACK TO YOUR ADMIRALS on its page and they sail it again from next month` : ''}. A press opens ${one ? 'its page' : `the page of the ${x.fleet.name}`}.`,
  };
}
