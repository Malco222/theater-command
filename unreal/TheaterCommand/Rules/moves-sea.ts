// MOVE THE ARMY, over the sea (release 2, the campaign's seventh round): the corps no road leads from to the front, each
// place at the front his ships could bring some of them to, and a press for each and one at the page's head for his own
// fights. Where no front has a use for them, the harbour from which they could land on the enemy's shores. The reckoning is
// src/campaign/seareserves.ts, and every order here is the one a click on the map gives.

import { fights, placeName, theName } from '../../../src/campaign/game';
import { aboutMonths } from '../../../src/campaign/marches';
import { plannedCrossing } from '../../../src/campaign/navy';
import { vowKey } from '../../../src/campaign/promised';
import { RESERVE_FAR, planReserves, reservesOf } from '../../../src/campaign/reserves';
import { AIM_NEAR, SEA_IDLE, SEA_SAFE, aimAtWar, aimFar, planSea, sendSea, type SeaGoal, type SeaReserves } from '../../../src/campaign/seareserves';
import { shipsWayWords } from '../../../src/campaign/shipping';
import type { Corps, Game } from '../../../src/campaign/types';
import { wayOverOn } from '../../../src/campaign/wayoverrule';
import { shoreSaid } from './moves-shores';
import { landingFirst, wayOffer, wayStands } from './moves-way';
import { NOT_UP, cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** The most places the section lists. */
const ROWS = 6;
/** The to-do row stands once so many corps wait for ships and have a place to go. */
const ROW_FROM = 3;
const corpsN = (n: number): string => `${n} corps`;
const at = (g: Game, id: number): string => placeName(g.regions[id].name);
const about = (n: number): string => (n <= 0 ? 'this month' : `in ${aboutMonths(n)}`);
/** "London, Kent and 2 more places", the most of them first. */
export function places(g: Game, regs: number[]): string {
  const n = new Map<number, number>();
  for (const r of regs) n.set(r, (n.get(r) ?? 0) + 1);
  const ids = [...n.keys()].sort((a, b) => n.get(b)! - n.get(a)! || a - b), over = ids.length - 3;
  return listed([...ids.slice(0, over === 1 ? 4 : 3).map((id) => at(g, id)), ...(over > 1 ? [`${over} more places`] : [])]);
}
const sum = (goals: SeaGoal[]): number => goals.reduce((n, x) => n + x.send.length, 0);
/** The places they go to, four of them by name. */
const placesTo = (g: Game, goals: SeaGoal[]): string => { const over = goals.length - 4; return listed([...goals.slice(0, over === 1 ? 5 : 4).map((x) => at(g, x.front.region)), ...(over > 1 ? [`${over} more places`] : [])]); };
/** What his ships can still carry, in a sentence. */
const shipping = (p: SeaReserves): string => (p.ships >= p.lift ? `Your ships carry ${corpsN(p.lift)} a month.` : p.ships > 0 ? `Your ships can carry ${p.ships} more corps this month.` : 'Your ships are all at sea this month: these would sail next month.');

/** "Beside Tobruk", in the words of the page's other rows: what holds the place and what stands against it. */
function stands(g: Game, x: SeaGoal): string {
  const n = x.front.held.filter((c) => c.kind !== 'fort').length, who = !n ? 'Nobody holds it yet' : `${corpsN(n)} ${n === 1 ? 'holds' : 'hold'} it`;
  return `${who}${x.front.coming.length ? `, with ${corpsN(x.front.coming.length)} on the way` : ''}. You can see ${corpsN(x.front.foes)} of the enemy beside it${x.front.dark ? ', and there may be more' : ''}.`;
}

/** "14 shores of Japan, Kyoto, Sapporo and Niigata among them": what a landing from there could reach. */
function reach(g: Game, ids: readonly number[]): string {
  const whose = listed([...new Set(ids.map((id) => g.regions[id].ctrl))].slice(0, 3).map((n) => theName(g.nations[n]))), n = ids.length;
  if (n <= 3) return `${listed(ids.map((id) => at(g, id)))}, held by ${whose}`;
  // (The night playtest of 26 December 2026: America's aim was Paris, eight of twelve shores in reach were French, and the page named
  // Holland, Hamburg and Bremen.) The shore nearest to his next aim is named first, and said to be.
  const aim = aimAtWar(g), best = aim < 0 ? -1 : ids.reduce((a, b) => (aimFar(g, aim, b) < aimFar(g, aim, a) ? b : a)), near = best >= 0 && aimFar(g, aim, best) <= AIM_NEAR ? best : -1;
  const named = near < 0 ? ids.slice(0, 3) : [near, ...ids.filter((id) => id !== near).slice(0, 2)];
  return `${n} shores held by ${whose}, ${listed(named.map((id) => at(g, id)))} among them${near >= 0 && near !== aim ? `, and ${at(g, near)} is the nearest to ${at(g, aim)}` : ''}`;
}

function seaRowOf(g: Game, x: SeaGoal, up: boolean): PageRow {
  const n = x.send.length, r = g.regions[x.front.region], ports = [...new Set(x.send.map((w) => w.way.port))], risk = Math.round(x.risk * 100);
  const by = ports.length === 1 && ports[0] === r.id ? '' : ` They land at ${listed(ports.map((p) => at(g, p)))} and go on by road.`.replace('They land', n === 1 ? 'It lands' : 'They land').replace('go on', n === 1 ? 'goes on' : 'go on');
  const when = x.first === x.last ? `there ${about(x.last)}` : `the first there ${about(x.first)}, the last ${about(x.last)}`;
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  ${corpsN(n)}`,
    lines: [
      ...(x.own ? [] : [`${theName(g.nations[r.ctrl], true)} fights here without any troops of yours.`]),
      `${corpsN(n)} from ${places(g, x.send.map((w) => w.c.reg))} by ship: ${when}.${by}`, x.gather ? `From there a landing can reach ${reach(g, x.gather)}.` : `${stands(g, x)}${x.foothold ? ' It is your foothold there: the more of your corps are ashore, the sooner they can attack from it.' : ''}`,
      risk >= 1 ? `The crossing is not quite safe: about ${risk}% of the men would be caught at sea.` : 'The crossing is safe today.',
    ],
    buttons: [
      { label: n === 1 ? 'SHIP THIS ONE' : `SHIP THESE ${n}`, act: `moves:sea:${r.id}`, ok: up, tip: up ? `Orders ${n === 1 ? 'this corps' : `these ${n} corps`} over the sea to ${at(g, r.id)}, as a click on the map would: by road to the harbour, by ship as soon as one is free, and on by road. Any other order ends it.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${r.id}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

const planOf = (s: Game, named: readonly number[]): SeaReserves | null => planSea(s, planReserves(s, undefined, named));
/** The corps with a road to the front that is too long to send them on; and of them those that find the front itself full (reserves.ts `late`). */
const longRoad = (s: Game, named: readonly number[]): Set<Corps> => { const p = planReserves(s, undefined, named); return new Set([...(p?.far ?? []), ...(p?.late ?? [])]); };
const fullFront = (s: Game, named: readonly number[]): Set<Corps> => new Set(planReserves(s, undefined, named)?.late);

export interface SeaHalf { top: PageButton[]; sections: RoomPage['sections']; head: string; /** The corps of the section, which no longer need the line "need ships". */ going: Set<Corps>; /** Why none of those that need ships has a row, in a sentence; '' where some have. */ none: string; /** Those with the enemy's shore across the water: they wait for his landing. */ poised: Set<Corps> }

/** The section, its button at the page's head, and its words for the head. */
export function seaHalf(s: Game, up: boolean, named: readonly number[] = []): SeaHalf {
  const p = planOf(s, named), going = new Set(p?.goals.flatMap((x) => x.send.map((w) => w.c)) ?? []), poised = new Set(p?.poised.filter((c) => !going.has(c)));
  opened = null; // (the chief's row takes up what the page shows, whose plan is kept: a fleet's order can free a corps from its coast)
  if (!p || !p.goals.length) return { top: [], sections: [], head: '', going, poised, none: !p ? '' : p.lift <= 0 ? `You have no ships to carry them. ${shipsWayWords(s, s.human ?? '')}`.trim() : 'No front that is short of troops can be reached safely by sea today.' };
  const own = p.goals.filter((x) => x.own), n = sum(own), order = [...own, ...p.goals.filter((x) => !x.own)].filter((x) => !x.gather), gather = p.goals.filter((x) => x.gather);
  const long = longRoad(s, named), late = fullFront(s, named), by = order.flatMap((x) => x.send), walk = by.filter((w) => long.has(w.c)).length, tight = by.some((w) => late.has(w.c));
  const way = gather.length ? wayStands(s) : '';
  const fight = own.filter((x) => !x.gather), whither = [fight.length ? `to the places where your own troops fight: ${listed(fight.slice(0, 4).map((x) => at(s, x.front.region)))}` : '', gather.length ? `to ${listed(gather.map((x) => at(s, x.front.region)))}, the ${gather.length === 1 ? 'harbour' : 'harbours'} to land from` : ''].filter(Boolean).join(', and ');
  return {
    going, poised, none: '', head: `${corpsN(going.size)} at ${places(s, [...going].map((c) => c.reg))} could go by sea`,
    top: n ? [{ label: n === 1 ? 'SHIP ONE CORPS OUT' : `SHIP ${n} CORPS OUT`, act: 'moves:sea', ok: up, tip: up ? `Orders ${n === 1 ? 'the corps' : `the ${n} corps`} below over the sea ${whither}. They go to the harbour, sail as soon as a ship is free, and march on by themselves. Any other order ends it.` : NOT_UP }] : [],
    sections: [...(order.length ? [{
      heading: 'SEND THEM BY SEA', text: `${tight ? 'No front that has room for these corps is near them by road. Your ships can take them.' : walk ? `These corps have no road to the front, or one of more than ${RESERVE_FAR} months. Your ships can take them.` : 'No road leads from these corps to the front, but your ships do.'} ${shipping(p)}${landingFirst(s)} Only crossings are listed on which fewer than ${Math.round(SEA_SAFE * 100)}% of the men would be caught at sea.`,
      rows: order.slice(0, ROWS).map((x) => seaRowOf(s, x, up)),
    }] : []), ...(gather.length ? [{
      heading: way ? 'GATHER FOR ANOTHER LANDING' : 'GATHER FOR A LANDING', text: `${order.length ? 'The front wants no more than the corps above' : 'No front your ships can reach is short of troops'}, and ${corpsN(p.idle.length)} stand idle. ${shipping(p)}${landingFirst(s)} ${way ? `The way to ${way}, above, needs only some of them. These harbours have other enemy shores in reach, for the rest.` : 'Bring them to a harbour within reach of an enemy shore.'} The landing itself is your own call: once they are there, this page lists each shore with its chance.`,
      rows: gather.map((x) => seaRowOf(s, x, up)),
    }] : [])],
  };
}

/** A press on the section (`moves:sea`, or `moves:sea:<province>` for one place): what it did, in a sentence or two. */
export function seaAct(s: Game, part: string[], named: readonly number[] = []): { ok: boolean; note: string } {
  const p = planOf(s, named);
  if (!p) return { ok: false, note: 'Nobody waits for ships now.' };
  const did = sendSea(s, p, part[2] === undefined ? -1 : Number(part[2])), n = did.went.length;
  const no = did.stayed.length ? ` ${corpsN(did.stayed.length)} could not go: ${did.stayed[0].why}` : '';
  if (!n) return { ok: false, note: `Nobody could be sent.${no}` };
  const last = Math.max(...did.went.map((x) => x.months)), afloat = did.went.filter((x) => x.way.sails <= 0).length;
  return { ok: true, note: `${corpsN(n)} ${n === 1 ? 'goes' : 'go'} by sea to ${placesTo(s, did.goals)}${last > 0 ? `, ${n === 1 ? 'there' : 'the last there'} in about ${last === 1 ? 'a month' : `${last} months`}` : ''}.${afloat ? ` ${afloat === n ? (n === 1 ? 'It sails' : 'They sail') : `${corpsN(afloat)} ${afloat === 1 ? 'sails' : 'sail'}`} this month.` : ''} Any other order ends it.${no}` };
}

/** From this share of his divisions on an idle army is a row of its own: the war is somewhere else. */
const FAR_SHARE = 1 / 3;
/** The row of the chief's list: corps that wait for ships with a place to go; read once as his month opens. Null under ROW_FROM of them. */
let opened: { s: Game; turn: number; wars: string; n: number; from: string; to: string; whose: string; way: string; one: boolean; idle: Set<Corps>; /** Those with too long a road, and whether all or some of the row's corps are of them. */ long: Set<Corps>; walk: 'all' | 'some' | 'full' | ''; gather: { at: string; n: number; reach: string; months: string; way: string } | null; /** Those with the enemy's shore across the water, or no road and nowhere to go, where nothing above has a word for them; and what a landing of theirs would come to, read when its row first asks. */ poised: Set<Corps>; shore?: string } | null = null;
export interface SeaWaitRow { k: string; t: string; tip: string; cls?: string; n?: number; said: string; late?: boolean | 'last'; offer?: boolean }
export function seaWaitRow(s: Game, up: boolean, named: readonly number[] = []): SeaWaitRow | null {
  if (!up || !s.human || s.flags.open !== 1 || !s.nations[s.human].atWar.length) return null;
  const wars = `${s.nations[s.human].atWar.join()}|${vowKey(s)}|${Number(wayOverOn(s))}`;
  if (!opened || opened.s !== s || opened.turn !== s.turn || opened.wars !== wars) {
    // (His own fights first: the press for all of them sends there. Where only an ally's front has room, the row says whose
    // it is: Britain of October 1941 read "your ships could take 9 corps to the front, first of all to Voronezh".)
    const p = planOf(s, named), all = (p?.goals ?? []).filter((x) => !x.gather), own = all.filter((x) => x.own), goals = sum(own) >= ROW_FROM ? own : all, cs = goals.flatMap((x) => x.send.map((w) => w.c)), camp = (p?.goals ?? []).filter((x) => x.gather);
    const whose = own.length || !goals.length ? '' : listed([...new Set(goals.map((x) => theName(s.nations[s.regions[x.front.region].ctrl])))]);
    const long = longRoad(s, named), late = fullFront(s, named), walk = cs.filter((c) => long.has(c)).length;
    opened = {
      s, turn: s.turn, wars, long, walk: cs.some((c) => late.has(c)) ? 'full' : !walk ? '' : walk === cs.length ? 'all' : 'some', n: cs.length, from: places(s, cs.map((c) => c.reg)), to: listed(goals.slice(0, 3).map((x) => at(s, x.front.region))), whose, way: whose ? wayOffer(s) : '', one: goals === own, idle: new Set(p?.idle),
      gather: camp.length ? { at: listed(camp.map((x) => at(s, x.front.region))), n: sum(camp), reach: reach(s, [...new Set(camp.flatMap((x) => x.gather!))]), months: about(Math.max(...camp.map((x) => x.last))), way: wayOffer(s) } : null,
      poised: new Set(camp.length ? [] : [...(p?.poised ?? []), ...(p?.idle ?? [])]),
    };
  }
  const wait = opened.n < ROW_FROM ? 0 : needShips(s, named, opened.long).filter((x) => x.why === 'sea').length;
  if (wait >= ROW_FROM) {
    const n = Math.min(wait, opened.n);
    // (The second night of whole campaigns, find 10: America, a month after Japan had struck, was sent to Ryazan. Where no
    // fight of his own wants them and his staff sees a way to the enemy itself, that comes first and the ally's front after.)
    const way = plannedCrossing(s, s.human) ? '' : opened.way;
    return { k: 'page:moves', t: `${n} CORPS WAIT FOR SHIPS`, cls: 'rear', n, late: true, said: `${n} corps wait for ships (MOVE THE ARMY)`, tip: way ? `No fight of your own is short of the corps at ${opened.from}. ${way} Or your ships could take ${n} corps to the front of ${opened.whose}, first of all to ${opened.to}: each place there has a button of its own.` : `${opened.walk === 'full' ? `No front that has room for the corps at ${opened.from} is near them by road` : opened.walk === 'all' ? `By road it is more than ${RESERVE_FAR} months from ${opened.from} to the front` : opened.walk ? `From ${opened.from} no road leads to the front, or one of more than ${RESERVE_FAR} months` : `No road leads from ${opened.from} to the front`}${opened.whose ? `, and no fight of your own is short of them. Your ships could take ${n} corps to the front of ${opened.whose}` : `, but your ships could take ${n} corps to it`}, first of all to ${opened.to}. Open MOVE THE ARMY${opened.one ? ' to see who would go where and send them at one press.' : ': each place there has a button of its own.'}` };
  }
  if (s.nations[s.human].sealift <= 0) return noShipsRow(s, named, opened.idle);
  return opened.gather ? farRow(s, opened.gather, named, opened.idle) : poisedRow(s, named, opened);
}

/** Who still waits for ships, now: those with no road to the front, and of those with too long a road (`long`: as his month opened) the ones without an order. */
function needShips(s: Game, named: readonly number[], long: ReadonlySet<Corps>): { c: Corps; why: 'sea' | 'cut' }[] {
  const now = reservesOf(s, undefined, named);
  if (!now) return [];
  return [...now.stays.flatMap((x) => (x.why === 'sea' || x.why === 'cut' ? x.corps.map((c) => ({ c, why: x.why as 'sea' | 'cut' })) : [])), ...now.waiting.filter((c) => long.has(c)).map((c) => ({ c, why: 'sea' as const }))];
}
/** Those of the idle army that still wait for a word (`were`: as his month opened), where their divisions are a good part of his army's; null for fewer. */
function idleArmy(s: Game, named: readonly number[], were: ReadonlySet<Corps>): { cs: Corps[]; divs: number; of: number } | null {
  const weigh = (cs: Corps[]): number => cs.reduce((n, c) => n + c.divs * c.str, 0);
  const cs = were.size < SEA_IDLE ? [] : needShips(s, named, opened?.long ?? new Set()).map((x) => x.c).filter((c) => were.has(c));
  if (cs.length < SEA_IDLE) return null;
  const divs = weigh(cs), of = weigh(s.corps.filter((c) => !c.dead && c.nat === s.human && fights(c)));
  return divs >= of * FAR_SHARE ? { cs, divs: Math.round(divs), of: Math.round(of) } : null;
}
/** (The playtest of late wars, 26 December 2026, find H.) A good part of his army where no enemy is, no front that wants it, and a harbour his ships could bring it to for a landing. */
function farRow(s: Game, x: NonNullable<NonNullable<typeof opened>['gather']>, named: readonly number[], were: ReadonlySet<Corps>): SeaWaitRow | null {
  const idle = idleArmy(s, named, were);
  if (!idle) return null;
  // (The way to the enemy itself before a camp on another of its shores; not once a crossing is his plan.)
  const way = plannedCrossing(s, s.human!) ? '' : x.way;
  return {
    k: 'page:moves', t: 'YOUR ARMY IS FAR FROM THE WAR', offer: true, said: 'your army is far from the war (MOVE THE ARMY)',
    tip: `${idle.divs} of your ${idle.of} divisions stand where no enemy is, most of them at ${places(s, idle.cs.map((c) => c.reg))}, and no front is short of them. ${way || `Your ships could bring ${corpsN(x.n)} to ${x.at} ${x.months}. From there a landing can reach ${x.reach}. Open MOVE THE ARMY and send them at one press.`}`,
  };
}
export const POISED_ROW = 'YOUR ARMY WAITS FOR A LANDING';
/**
 * A good part of his army with only the sea between it and the enemy, no front that wants it, and no landing planned. (The second night of whole
 * campaigns, 26 December 2026: Japan in Anything goes, at war with China from September 1939. In December 1941 27 of its 45 corps had stood
 * in Kyoto, Osaka and Niigata for two years; the list had no row for them, and only the foot of a page said that they "wait for a landing of yours".)
 * It says which shore is the best and what stands in the way, and comes last, where the list has room for it: no aim and no job gives up
 * its place. Not once a crossing is his plan: that has a row of its own.
 */
function poisedRow(s: Game, named: readonly number[], x: NonNullable<typeof opened>): SeaWaitRow | null {
  const idle = plannedCrossing(s, s.human!) ? null : idleArmy(s, named, x.poised);
  if (!idle) return null;
  const said = (x.shore ??= wayOffer(s) || shoreSaid(s));
  return said ? {
    k: 'page:moves', t: POISED_ROW, cls: 'rear', n: idle.cs.length, late: 'last', offer: true, said: 'your army waits for a landing (MOVE THE ARMY)',
    tip: `${idle.divs} of your ${idle.of} divisions stand with the sea between them and the enemy, most of them at ${places(s, idle.cs.map((c) => c.reg))}, and no front your ships can reach has a use for them all. ${said}`,
  } : null;
}
/** The same army with nothing to sail in (Italy of 1943, the same playtest: 22 corps at home and no row for them). */
function noShipsRow(s: Game, named: readonly number[], were: ReadonlySet<Corps>): SeaWaitRow | null {
  const idle = idleArmy(s, named, were), way = idle && shipsWayWords(s, s.human!);
  if (!idle || !way) return null; // (no yard and no harbour for one: nothing he could do about it)
  return {
    k: 'page:moves', t: 'YOUR ARMY HAS NO SHIPS', cls: 'rear', n: idle.cs.length, offer: true, said: 'your army has no ships to cross the sea (MOVE THE ARMY)',
    tip: `${idle.divs} of your ${idle.of} divisions stand where no road leads to the front, most of them at ${places(s, idle.cs.map((c) => c.reg))}, and you have no troopships. ${way}`,
  };
}
