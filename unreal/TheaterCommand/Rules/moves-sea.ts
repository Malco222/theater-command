// MOVE THE ARMY, over the sea (release 2, the campaign's seventh round): the corps no road leads from to the front, each
// place at the front his ships could bring some of them to, and a press for each and one at the page's head for his own
// fights. The reckoning is src/campaign/seareserves.ts, and every order here is the one a click on the map gives.

import { placeName, theName } from '../../../src/campaign/game';
import { aboutMonths } from '../../../src/campaign/marches';
import { vowKey } from '../../../src/campaign/promised';
import { planReserves, reservesOf } from '../../../src/campaign/reserves';
import { SEA_SAFE, planSea, sendSea, type SeaGoal, type SeaReserves } from '../../../src/campaign/seareserves';
import { shipsWayWords } from '../../../src/campaign/shipping';
import type { Corps, Game } from '../../../src/campaign/types';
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

function seaRowOf(g: Game, x: SeaGoal, up: boolean): PageRow {
  const n = x.send.length, r = g.regions[x.front.region], ports = [...new Set(x.send.map((w) => w.way.port))], risk = Math.round(x.risk * 100);
  const by = ports.length === 1 && ports[0] === r.id ? '' : ` They land at ${listed(ports.map((p) => at(g, p)))} and go on by road.`.replace('They land', n === 1 ? 'It lands' : 'They land').replace('go on', n === 1 ? 'goes on' : 'go on');
  const when = x.first === x.last ? `there ${about(x.last)}` : `the first there ${about(x.first)}, the last ${about(x.last)}`;
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  ${corpsN(n)}`,
    lines: [
      ...(x.own ? [] : [`${theName(g.nations[r.ctrl], true)} fights here without any troops of yours.`]),
      `${corpsN(n)} from ${places(g, x.send.map((w) => w.c.reg))} by ship: ${when}.${by}`, stands(g, x),
      risk >= 1 ? `The crossing is not quite safe: about ${risk} in 100 of the men would be caught at sea.` : 'The crossing is safe today.',
    ],
    buttons: [
      { label: n === 1 ? 'SHIP THIS ONE' : `SHIP THESE ${n}`, act: `moves:sea:${r.id}`, ok: up, tip: up ? `Orders ${n === 1 ? 'this corps' : `these ${n} corps`} over the sea to ${at(g, r.id)}, as a click on the map would: by road to the harbour, by ship as soon as one is free, and on by road. Any other order ends it.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${r.id}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

const planOf = (s: Game, named: readonly number[]): SeaReserves | null => planSea(s, planReserves(s, undefined, named));

export interface SeaHalf { top: PageButton[]; sections: RoomPage['sections']; head: string; /** The corps of the section, which no longer need the line "need ships". */ going: Set<Corps>; /** Why none of those that need ships has a row, in a sentence; '' where some have. */ none: string }

/** The section, its button at the page's head, and its words for the head. */
export function seaHalf(s: Game, up: boolean, named: readonly number[] = []): SeaHalf {
  const p = planOf(s, named), going = new Set(p?.goals.flatMap((x) => x.send.map((w) => w.c)) ?? []);
  if (!p || !p.goals.length) return { top: [], sections: [], head: '', going, none: !p ? '' : p.lift <= 0 ? `You have no ships to carry them. ${shipsWayWords(s, s.human ?? '')}`.trim() : 'No front that is short of troops can be reached safely by sea today.' };
  const own = p.goals.filter((x) => x.own), n = sum(own), order = [...own, ...p.goals.filter((x) => !x.own)];
  return {
    going, none: '', head: `${corpsN(going.size)} at ${places(s, [...going].map((c) => c.reg))} could go by sea`,
    top: n ? [{ label: n === 1 ? 'SHIP ONE CORPS OUT' : `SHIP ${n} CORPS OUT`, act: 'moves:sea', ok: up, tip: up ? `Orders ${n === 1 ? 'the corps' : `the ${n} corps`} below over the sea to the places where your own troops fight: ${listed(own.slice(0, 4).map((x) => at(s, x.front.region)))}. They go to the harbour, sail as soon as a ship is free, and march on by themselves. Any other order ends it.` : NOT_UP }] : [],
    sections: [{
      heading: 'SEND THEM BY SEA', text: `No road leads from these corps to the front, but your ships do. ${shipping(p)} Only crossings are listed on which fewer than ${Math.round(SEA_SAFE * 100)} in 100 of the men would be caught at sea.`,
      rows: order.slice(0, ROWS).map((x) => seaRowOf(s, x, up)),
    }],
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

/** The row of the chief's list: corps that wait for ships with a place to go; read once as his month opens. Null under ROW_FROM of them. */
let opened: { s: Game; turn: number; wars: string; n: number; from: string; to: string; whose: string; one: boolean } | null = null;
export function seaWaitRow(s: Game, up: boolean, named: readonly number[] = []): { k: string; t: string; tip: string; cls: string; n: number; said: string; late: boolean } | null {
  if (!up || !s.human || s.flags.open !== 1 || !s.nations[s.human].atWar.length || s.nations[s.human].sealift <= 0) return null;
  const wars = `${s.nations[s.human].atWar.join()}|${vowKey(s)}`;
  if (!opened || opened.s !== s || opened.turn !== s.turn || opened.wars !== wars) {
    // (His own fights first: the press for all of them sends there. Where only an ally's front has room, the row says whose
    // it is: Britain of October 1941 read "your ships could take 9 corps to the front, first of all to Voronezh".)
    const p = planOf(s, named), all = p?.goals ?? [], own = all.filter((x) => x.own), goals = sum(own) >= ROW_FROM ? own : all, cs = goals.flatMap((x) => x.send.map((w) => w.c));
    const whose = own.length || !goals.length ? '' : listed([...new Set(goals.map((x) => theName(s.nations[s.regions[x.front.region].ctrl])))]);
    opened = { s, turn: s.turn, wars, n: cs.length, from: places(s, cs.map((c) => c.reg)), to: listed(goals.slice(0, 3).map((x) => at(s, x.front.region))), whose, one: goals === own };
  }
  const wait = opened.n < ROW_FROM ? 0 : reservesOf(s, undefined, named)?.stays.filter((x) => x.why === 'sea').reduce((n, x) => n + x.corps.length, 0) ?? 0;
  if (wait < ROW_FROM) return null;
  const n = Math.min(wait, opened.n);
  return { k: 'page:moves', t: `${n} CORPS WAIT FOR SHIPS`, cls: 'rear', n, late: true, said: `${n} corps wait for ships (MOVE THE ARMY)`, tip: `No road leads from ${opened.from} to the front${opened.whose ? `, and no fight of your own is short of them. Your ships could take ${n} corps to the front of ${opened.whose}` : `, but your ships could take ${n} corps to it`}, first of all to ${opened.to}. Open MOVE THE ARMY${opened.one ? ' to see who would go where and send them at one press.' : ': each place there has a button of its own.'}` };
}
