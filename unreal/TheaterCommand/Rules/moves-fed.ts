// MOVE THE ARMY, "BACK TO WHERE SUPPLIES REACH" (release 2; the second night of whole campaigns, 26 December 2026, find 2:
// CORPS HAVE NO SUPPLIES stood in half of Japan's months in China and in nine of Italy's in Africa. The row said what was
// wrong and where the nearest supplied ground lay; the way back was one march order a corps, and hunger took two corps in
// two years.) Each place where corps of his run out of stores this month or next, the ground of his side near it that his
// supplies reach and that has room, and a press that marches them there. Every order here is the march a click on the map
// gives. A corps that only a ship or a won battle can reach is left to the rows that speak of those.

import { allied, handsUpIn, placeName, roomForAll, storesEnd } from '../../../src/campaign/game';
import { aboutMonths, farGround, marchOf, marchState, orderMarch, planMarch } from '../../../src/campaign/marches';
import type { Corps, Game } from '../../../src/campaign/types';
import { inWords } from '../../../src/campaign/rifles';
import { inOrAt } from '../../../src/campaign/towns';
import { NOT_UP, cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** The most places the section lists, and how many of the nearest supplied places are asked for each corps. */
const ROWS = 6, NEAREST = 6;
/** From so few months of stores left a corps is one of these: the list's own row counts the same (campaign-bridge.ts). */
const LEFT = 2;
const corpsN = (n: number): string => (n === 1 ? 'one corps' : `${inWords(n)} corps`);
const at = (g: Game, id: number): string => placeName(g.regions[id].name);

/** One corps on its way back: the ground it goes to, the months the march takes (0 this month) and the months its stores last. */
export interface FedWay { c: Corps; to: number; months: number; left: number }
/** Whether a corps that has run out of stores is saved by what is ordered: it stands on supplied ground now (the month's end feeds it), or its march comes to such ground before its stores are gone. */
export function savedAlready(s: Game, c: Corps, left: number): boolean {
  if (feeds(s, c.reg)) return true;
  const to = marchOf(s, c);
  return to >= 0 && feeds(s, to) && (marchState(s, c)?.months ?? 99) < left;
}
/**
 * Whether the ground feeds his corps as the month ends: his supplies reach it, and do not stop short of it by then. (The newcomer's
 * playtest of 26 December 2026: harbours and railheads count as well, marked 2 on the supply map, where the ground lorries reach has
 * 1; two American corps at Loikaw and Toungoo were to "lay down their arms" on ground that fed them; and Italian corps marched back
 * to Kassala, whose lorries ended that very month.)
 */
const feeds = (s: Game, id: number): boolean => !!s.human && !!s.supply?.[s.human]?.[id] && !storesEnd(s, s.human, s.regions[id], true);
/** The corps of one place that go back, and those the page can name no ground for. */
export interface FedPlace { from: number; go: FedWay[]; stuck: Corps[] }

/** His corps that lay down their arms this month or next, place by place, the hungriest first, and where each could march to be fed. */
export function fedPlan(s: Game): FedPlace[] {
  // (The list is drawn after every order: worked out again only where a corps has moved, fought or been given a march.)
  let sum = s.reports.length;
  for (const c of s.corps) if (!c.dead && c.nat === s.human) sum = (Math.imul(sum, 31) + c.id * 7919 + c.reg * 13 + Math.round(c.ap * 4) + Math.round(c.org * 100) + (c.supplied ? 1 : 0)) | 0;
  const mark = `${s.turn}|${s.human}|${sum}|${Object.keys(s.flags).length}`;
  if (kept?.s !== s || kept.mark !== mark) kept = { s, mark, plan: planOf(s) };
  return kept.plan;
}
let kept: { s: Game; mark: string; plan: FedPlace[] } | null = null;

function planOf(s: Game): FedPlace[] {
  const me = s.human, fed = me ? s.supply?.[me] : undefined;
  if (!me || !fed || !s.nations[me]?.alive) return [];
  // (One that stands on such ground already, or is on its way to it, has its order.)
  const hungry = s.corps.filter((c) => !c.dead && c.nat === me && c.town === undefined && (handsUpIn(s, c) ?? 9) <= LEFT && !feeds(s, c.reg) && !(marchOf(s, c) >= 0 && feeds(s, marchOf(s, c))));
  const by = new Map<number, Corps[]>();
  for (const c of hungry) by.set(c.reg, [...(by.get(c.reg) ?? []), c]);
  const bound = new Map<number, Corps[]>(), out: FedPlace[] = [];
  for (const [from, cs] of [...by].sort((a, b) => Math.min(...a[1].map((c) => handsUpIn(s, c)!)) - Math.min(...b[1].map((c) => handsUpIn(s, c)!)) || b[1].length - a[1].length || a[0] - b[0])) {
    // The nearest supplied ground of his own side by land, a ring at a time.
    const seen = new Set([from]), q = [from], near: number[] = [];
    for (let i = 0; i < q.length && near.length < NEAREST; i++) for (const k of s.regions[q[i]].nb) if (!seen.has(k) && allied(s, me, s.regions[k].ctrl)) { seen.add(k); q.push(k); if (feeds(s, k)) near.push(k); }
    const place: FedPlace = { from, go: [], stuck: [] };
    for (const c of cs.sort((a, b) => handsUpIn(s, a)! - handsUpIn(s, b)! || a.id - b.id)) {
      const ground = farGround(s, c);
      let best: FedWay | null = null;
      for (const to of near) {
        if (!roomForAll(s, s.regions[to], [...(bound.get(to) ?? []), c])) continue;
        const p = planMarch(s, c, to, { ground: () => ground });
        if (!p.ok) continue;
        const months = p.now ? 0 : Math.max(1, p.months);
        if (!best || months < best.months) best = { c, to, months, left: handsUpIn(s, c)! };
      }
      if (best) { place.go.push(best); bound.set(best.to, [...(bound.get(best.to) ?? []), c]); } else place.stuck.push(c);
    }
    if (place.go.length) out.push(place);
  }
  return out;
}

/** Whether a corps comes to supplied ground before its stores are gone. */
const inTime = (x: FedWay): boolean => x.months < x.left;
const goalsOf = (g: Game, go: FedWay[]): string => { const n = new Map<number, number>(); for (const x of go) n.set(x.to, (n.get(x.to) ?? 0) + 1); return listed([...n].map(([id, k]) => (n.size === 1 ? at(g, id) : `${at(g, id)} (${k})`))); };
const longest = (go: FedWay[]): number => Math.max(...go.map((x) => x.months));
const when = (months: number): string => (months === 0 ? 'this month' : `in ${aboutMonths(months)}`);

function row(g: Game, p: FedPlace, up: boolean): PageRow {
  const r = g.regions[p.from], n = p.go.length, late = p.go.filter((x) => !inTime(x)).length, first = Math.min(...p.go.map((x) => x.left));
  const held = r.units.some((u) => !u.dead && allied(g, u.nat, g.human!) && !p.go.some((x) => x.c === u)), beside = r.nb.some((k) => g.regions[k].units.some((u) => !u.dead && g.nations[g.human!].atWar.includes(u.nat)));
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  ${n} corps`,
    lines: [
      `${cap(n === 1 ? 'its' : 'their')} stores last ${first <= 1 ? 'until this month ends' : `${inWords(first)} more months`}. Supplies reach ${goalsOf(g, p.go)}: ${n === 1 ? 'it is' : 'they are'} there ${when(longest(p.go))}.`,
      ...(late ? [`${late === n ? (n === 1 ? 'It' : 'They') : cap(corpsN(late))} may not get there in time.`] : []),
      ...(held ? [] : [`That leaves nobody ${inOrAt(r)}${beside ? ', with the enemy next door' : ''}.`]),
      ...(p.stuck.length ? [`${cap(corpsN(p.stuck.length))} more ${p.stuck.length === 1 ? 'finds' : 'find'} no road or no room.`] : []),
    ],
    tones: [first <= 1 ? 'bad' : ''],
    buttons: [
      { label: n === 1 ? 'MARCH IT BACK' : `MARCH ALL ${n} BACK`, act: `moves:fed:${p.from}`, ok: up, tip: up ? `Marches ${n === 1 ? 'it' : 'them'} to ${goalsOf(g, p.go)}. The march is the one a click on the map gives, and it can be stopped.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${p.from}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

export interface FedHalf { top: PageButton[]; sections: RoomPage['sections']; head: string }

/** The section, and its button at the page's head. */
export function fedHalf(s: Game, up: boolean): FedHalf {
  const ps = up ? fedPlan(s) : [], n = ps.reduce((k, p) => k + p.go.length, 0);
  if (!n) return { top: [], sections: [], head: '' };
  return {
    top: ps.length > 1 ? [{ label: `MARCH ${n} HUNGRY CORPS BACK`, act: 'moves:fed', ok: up, tip: `Corps at ${listed([...ps.slice(0, 3).map((p) => at(s, p.from)), ...(ps.length > 3 ? [`${ps.length - 3} more place${ps.length === 4 ? '' : 's'}`] : [])])} march to the nearest ground your supplies reach.` }] : [],
    sections: [{
      heading: 'BACK TO WHERE SUPPLIES REACH',
      text: `A corps carries stores for about three months. Then it lays down its arms. ${ps.length > ROWS ? `The ${inWords(ROWS)} worst places are listed.` : ''}`.trim(),
      rows: ps.slice(0, ROWS).map((p) => row(s, p, up)),
    }],
    head: `${n} hungry corps`,
  };
}

/** A press on the section (`moves:fed`, or `moves:fed:<province>` for one place): what it did, in a sentence or two. */
export function fedAct(s: Game, part: string[]): { ok: boolean; note: string } {
  const ps = fedPlan(s).filter((p) => part[2] === undefined || p.from === Number(part[2]));
  const went: FedWay[] = [], stayed: string[] = [];
  for (const p of ps) for (const x of p.go) { const done = orderMarch(s, x.c, x.to, true); if (done.why) stayed.push(done.why); else went.push({ ...x, months: done.kept ? Math.max(1, done.months) : 0 }); }
  if (!went.length) return { ok: false, note: stayed[0] ?? 'No corps there can march to supplies now.' };
  return { ok: true, note: `${cap(corpsN(went.length))} ${went.length === 1 ? 'marches' : 'march'} back to ${goalsOf(s, went)} and ${went.length === 1 ? 'is' : 'are'} there ${when(longest(went))}.${stayed.length ? ` ${stayed[0]}` : ''}` };
}
