// The part of MOVE THE ARMY about what holds corps up on their way to a place with room (release 2; the playtest of 26
// December 2026, played as a newcomer). Bridges that are down: which river holds back whom, and one press that sends
// engineers to it (src/campaign/bridgework.ts). A full province: which it is, and one press that moves some of its corps on
// to the place beyond, so that there is room behind them (reserves.ts stepOn). And one row of the chief's list for it.
import { placeName } from '../../../src/campaign/game';
import { sappersFor, sendSappers } from '../../../src/campaign/bridgework';
import { aboutMonths, orderMarch } from '../../../src/campaign/marches';
import { NIGHT } from '../../../src/campaign/nightpresses';
import { planReserves, stepOn, type BridgeCut, type ReservePlan, type Reserves } from '../../../src/campaign/reserves';
import { crossingOf, riverName } from '../../../src/campaign/rivers';
import type { Game } from '../../../src/campaign/types';
import { places } from './moves-sea';
import { NOT_UP, cap, listed, type PageRow } from './page-words';

/** The row of the chief's list stands once so many corps are held up by one thing. */
const ROW_FROM = 3;
const at = (g: Game, id: number): string => placeName(g.regions[id].name);

/** One river: who waits for its bridges, and who could rebuild them, or does. */
export function bridgeRow(g: Game, x: BridgeCut, up: boolean): PageRow {
  const n = x.corps.length, who = sappersFor(g, x.over), river = riverName(x.over), there = (months: number): string => (months ? `there in ${aboutMonths(months)}` : 'there this month');
  const says = !who ? 'Engineers can rebuild them in a month from either bank, but none of yours is free to go there. BUILD raises more.'
    : who.how === 'work' ? `${who.c.name} is rebuilding them: done when next month begins.`
    : who.how === 'road' ? `${who.c.name} is on the way to rebuild them: ${there(who.months)}, and done a month later.`
    : `${who.c.name} at ${at(g, who.c.reg)} can rebuild them: ${there(who.months)}, and done a month later.`;
  return {
    nat: g.human!, title: `Bridges over the ${river}  \u00B7  ${n} corps held back`,
    lines: [`${n} corps with tanks, trucks or guns cannot get to ${at(g, x.to)}, because the bridges between ${at(g, x.over.a)} and ${at(g, x.over.b)} are down. ${n === 1 ? 'It waits' : 'They wait'} at ${places(g, x.corps.map((c) => c.reg))}.`, says],
    buttons: [
      ...(who?.how === 'free' && NIGHT.engineers ? [{ label: 'SEND THE ENGINEERS', act: `moves:bridge:${x.over.a}:${x.over.b}`, ok: up, tip: up ? `Orders ${who.c.name} to ${at(g, who.bank)}, where the work begins as it arrives. Any other order ends it.` : NOT_UP }] : []),
      { label: 'GO THERE', act: `goto:region:${who?.bank ?? x.over.a}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** The press of that row: `moves:bridge:<one bank>:<the other>`. */
export function bridgeAct(g: Game, part: string[]): { ok: boolean; note: string } {
  const x = crossingOf(Number(part[2]), Number(part[3]));
  return x ? sendSappers(g, x) : { ok: false, note: 'No great river runs there.' };
}

/** Those that wait behind a full province: which it is, what lies beyond it, and who could go on from there to make room. */
export function jamRow(g: Game, plan: ReservePlan, up: boolean): PageRow | null {
  const n = plan.jam.length, b = plan.block;
  if (!n) return null;
  const wait = `${n === 1 ? 'It waits' : 'They wait'} at ${places(g, plan.jam.map((c) => c.reg))}.`;
  if (!b) return { nat: g.human!, title: `Full roads  \u00B7  ${n} corps held back`, lines: [`${n} corps cannot get through to a place with room, because every road there runs through a full province. ${wait}`], buttons: [] };
  const full = b.full.slice(0, 3).map((id) => at(g, id)), step = stepOn(g, plan), k = step?.go.length ?? 0, them = full.length > 1 ? 'them' : 'it';
  return {
    nat: g.human!, title: `${cap(listed(full))} ${full.length > 1 ? 'are' : 'is'} full  \u00B7  ${n} corps held back`,
    lines: [`${n} corps cannot get through to ${at(g, b.to)}, which has room: every road there runs through ${listed(full)}, with no room for more. ${wait}`,
      step ? `${k} corps at ${at(g, step.from)} can go on to ${at(g, step.to)} this month, and then ${k} of those behind can take ${k === 1 ? 'its' : 'their'} place.` : `Nobody there can go on to ${at(g, b.to)} this month. Once somebody does, or the front moves on, there is room behind ${them}.`],
    buttons: [...(step && NIGHT.moveon ? [{ label: k === 1 ? 'MOVE ONE CORPS ON' : `MOVE ${k} CORPS ON`, act: 'moves:step', ok: up, tip: up ? `Marches ${step.go.map((c) => c.name).join(', ')} from ${at(g, step.from)} to ${at(g, step.to)}. The corps behind can then be sent up to ${at(g, step.from)}.` : NOT_UP }] : []),
      { label: 'GO THERE', act: `goto:region:${b.full[0]}`, ok: true, tip: 'Looks at the place on the map.' }],
  };
}

/** The press of that row, `moves:step`. */
export function stepAct(g: Game, plan: ReservePlan | null): { ok: boolean; note: string } {
  const step = plan && stepOn(g, plan);
  if (!step) return { ok: false, note: 'Nobody can go on from there this month.' };
  let n = 0, no = '';
  for (const c of step.go) { const done = orderMarch(g, c, step.to); if (done.why) no ||= done.why; else n++; }
  return n ? { ok: true, note: `${n} corps ${n === 1 ? 'has' : 'have'} gone on from ${at(g, step.from)} to ${at(g, step.to)}. There is room behind ${n === 1 ? 'it' : 'them'} now: send the others up.` } : { ok: false, note: no };
}

/**
 * The row of the chief's list: corps that a river holds back while engineers of his have nothing to do, or a full
 * province from which others could go on. One row, the one that holds the most of them.
 */
export function heldTodo(g: Game, now: Reserves | null, named: readonly number[] = []): { k: string; t: string; tip: string; cls: string; n: number; said: string } | null {
  const me = g.human;
  if (!now || !me || !g.nations[me].atWar.length || now.waiting.length < ROW_FROM || !now.room.length) return null;
  const plan = planReserves(g, undefined, named)!, x = NIGHT.engineers ? plan.cut.find((c) => c.corps.length >= ROW_FROM && sappersFor(g, c.over)?.how === 'free') : undefined, step = NIGHT.moveon && plan.jam.length >= ROW_FROM ? stepOn(g, plan) : null;
  if (x && (!step || x.corps.length >= plan.jam.length)) {
    const n = x.corps.length, who = sappersFor(g, x.over)!;
    return {
      k: 'page:moves', t: `${n} CORPS NEED A BRIDGE`, cls: 'held', n, said: `${n} corps need a bridge (MOVE THE ARMY)`,
      tip: `The bridges over the ${riverName(x.over)} between ${at(g, x.over.a)} and ${at(g, x.over.b)} are down, and ${n} corps with tanks, trucks or guns cannot get to ${at(g, x.to)} without them. ${who.c.name} at ${at(g, who.c.reg)} has nothing to do and can rebuild them. Open MOVE THE ARMY to send it at one press.`,
    };
  }
  if (!step) return null;
  const n = plan.jam.length, k = step.go.length;
  return {
    k: 'page:moves', t: `${n} CORPS CANNOT GET THROUGH`, cls: 'held', n, said: `${n} corps cannot get through (MOVE THE ARMY)`,
    tip: `${n} corps cannot get through to ${at(g, step.to)}, which has room, because ${at(g, step.from)} on the way there is full. ${k} corps can go on from ${at(g, step.from)} and make room behind ${k === 1 ? 'it' : 'them'}. Open MOVE THE ARMY to move ${k === 1 ? 'it' : 'them'} on at one press.`,
  };
}
