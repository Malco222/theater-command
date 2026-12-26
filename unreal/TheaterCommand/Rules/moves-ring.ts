// CLOSE THE RING (release 2; the night of 26 December 2026, Japan played for three years by the list and its presses). One
// division stood at Chungking's gates from October 1940 on. The list said YOU BESIEGE CHUNGKING, "starve it out, or storm
// it", for 27 months; the ring was never closed, so the town's stores never ran down, and 7 corps waited just behind a front
// that was "full". Only the town's own card said what was wrong. China had three corps left, all of them inside.
//
//   openRings   the towns his army besieges and does not shut in (siege.ts ringClosed), that no ship feeds: what the ring
//               still lacks, and who can close it: corps that wait in the rear and the army next door, but for one corps a
//               province. Those next door go in, the others march up beside the town, where troops count for half;
//   ringHalf    their section on MOVE THE ARMY, a press a town;
//   shutRing    the press: the move next door is the one a right-click gives, the march the one a click on the map gives;
//   looseWords  what the chief's list says of such a siege in place of YOU BESIEGE.
//
// It reads the siege's own rule and changes nothing in it; no computer country asks it.
import { allied, atWar, fights, headline, placeName, roomForAll } from '../../../src/campaign/game';
import { aboutMonths, marchOf, marchState, orderMarch, planMarch } from '../../../src/campaign/marches';
import { boundBy } from '../../../src/campaign/promised';
import { monthsAway, reservesOf } from '../../../src/campaign/reserves';
import { inWords } from '../../../src/campaign/rifles';
import { postedByHim } from '../../../src/campaign/round';
import { SIEGE, besiegers, fieldCtrl, garrisonOf, guardOf, siegeView, type SiegeView } from '../../../src/campaign/siege';
import { canOrder, reach } from '../../../src/campaign/turn';
import type { Corps, Game } from '../../../src/campaign/types';
import type { PageHalf } from './moves-page';
import { standsMark } from './moves-fed';
import type { Walked } from './moves-open';
import { NOT_UP, cap, listed, type PageRow } from './page-words';

/** One corps on its way to a place beside the town, and the months the march takes (0 this month). */
interface Beside { c: Corps; to: number; months: number }
export interface OpenRing {
  at: number; town: string;
  /** The weight, in divisions at full strength, that shuts the town in, and what stands there today: troops next door count for half. */
  need: number; have: number;
  /** Months the town's stores last once it is shut in. */
  stores: number;
  /** Corps on the road to a place beside it; those next door that go in now; and those that march up beside it. */
  coming: Corps[]; enter: Corps[]; come: Beside[];
  /** Whether the ring is closed once all of them are there, and the months until then. */
  closes: boolean; months: number;
}

const weigh = (cs: Corps[]): number => cs.reduce((n, c) => n + c.divs * c.str, 0);
const corpsN = (n: number): string => (n === 1 ? 'one corps' : `${inWords(n)} corps`);
/** A little more than the ring needs: the men it loses on the way and in its first month. */
const OVER = 1.1;

let kept: { s: Game; mark: string; rings: OpenRing[] } | null = null;
/** The sieges of his that do not bite, the capital first. Kept until one of his corps stands otherwise. */
export function openRings(s: Game): OpenRing[] {
  const mark = standsMark(s);
  if (kept?.s !== s || kept.mark !== mark) kept = { s, mark, rings: read(s) };
  return kept.rings;
}

/** `rear`: only the corps that wait in the rear, for the order he gives once for every month. */
function read(s: Game, rear = false): OpenRing[] {
  const me = s.human;
  if (!me || s.flags.open !== 1 || !s.nations[me]?.alive) return [];
  const at = new Set<number>(), out: OpenRing[] = [], spoken = new Set<Corps>();
  for (const c of s.corps) if (!c.dead && c.nat === me && c.kind !== 'fort' && c.town === undefined && atWar(s, me, s.regions[c.reg].ctrl)) at.add(c.reg);
  for (const id of [...at].sort((a, b) => Number(!!s.regions[b].cap) - Number(!!s.regions[a].cap) || s.regions[b].vp - s.regions[a].vp || a - b)) {
    const v = siegeView(s, id), r = s.regions[id];
    if (!v?.by || v.closed || v.bySea || v.byBook) continue;
    const beside = r.nb.map((j) => s.regions[j]).filter((x) => !allied(s, r.ctrl, fieldCtrl(s, x)));
    const near = beside.flatMap((x) => x.units.filter((u) => !u.dead && allied(s, u.nat, v.by!)));
    const need = SIEGE.ring * (weigh(garrisonOf(r)) + guardOf(s, r)), have = weigh(besiegers(s, r)) + SIEGE.ringNear * weigh(near);
    const places = beside.filter((x) => allied(s, me, x.ctrl) && s.supply?.[me]?.[x.id] !== 0);
    const coming = s.corps.filter((c) => !c.dead && c.nat === me && marchOf(s, c) !== c.reg && places.some((x) => x.id === marchOf(s, c)));
    const ring: OpenRing = { at: id, town: v.town, need, have, stores: v.stores, coming, enter: [], come: [], closes: false, months: 0 };
    let sum = have + SIEGE.ringNear * weigh(coming.filter((c) => !near.includes(c)));
    if (sum < need) {
      const sworn = boundBy(s), free = new Set((reservesOf(s)?.waiting ?? []).filter((c) => !sworn.has(c.id) && !spoken.has(c)));
      // Next door: whoever waits there, and of an army at the front all but one corps that fights.
      const door: Corps[] = [];
      for (const x of places) {
        const own = x.units.filter((c) => !c.dead && c.nat === me && c.kind !== 'fort' && canOrder(s, c) && !c.job && c.town === undefined && c.stay !== true && c.garr !== 1 && !sworn.has(c.id) && !spoken.has(c) && marchOf(s, c) < 0 && !postedByHim(s, c));
        const least = own.filter((c) => fights(c) && !free.has(c)).sort((a, b) => a.divs * a.str - b.divs * b.str || a.id - b.id)[0];
        const others = x.units.some((u) => !u.dead && fights(u) && allied(s, u.nat, me) && !own.includes(u));
        door.push(...own.filter((c) => free.has(c) || (!rear && (others || c !== least))));
      }
      for (const c of door.sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id)) {
        if (sum >= need * OVER) break;
        const e = c.ap > 0 ? reach(s, c).get(id) : undefined;
        if (!e || e.attack || !roomForAll(s, r, [...ring.enter, c])) continue;
        ring.enter.push(c); sum += (1 - SIEGE.ringNear) * c.divs * c.str;
      }
      // From the rear: the nearest first, each to the place beside the town it reaches soonest.
      const all: Beside[] = [];
      if (sum < need * OVER) for (const c of free) {
        if (places.some((x) => x.id === c.reg)) continue;
        const best = places.map((x) => ({ x, p: planMarch(s, c, x.id) })).filter((y) => y.p.ok).map((y) => ({ c, to: y.x.id, months: y.p.now ? 0 : Math.max(1, monthsAway({ c, cost: 0, months: y.p.months })) })).sort((a, b) => a.months - b.months || a.to - b.to)[0];
        if (best) all.push(best);
      }
      for (const b of all.sort((a, x) => a.months - x.months || x.c.divs * x.c.str - a.c.divs * a.c.str || a.c.id - x.c.id)) {
        if (sum >= need * OVER) break;
        if (!roomForAll(s, s.regions[b.to], [...coming.filter((c) => marchOf(s, c) === b.to), ...ring.come.filter((y) => y.to === b.to).map((y) => y.c), b.c])) continue;
        ring.come.push(b); sum += SIEGE.ringNear * b.c.divs * b.c.str;
      }
      for (const c of [...ring.enter, ...ring.come.map((b) => b.c)]) spoken.add(c);
    }
    ring.closes = sum >= need;
    // (The first month in which what stands there and what has come by then is enough.)
    let there = have + (1 - SIEGE.ringNear) * weigh(ring.enter);
    const later = [...coming.map((c) => ({ c, months: Math.max(1, marchState(s, c)?.months ?? 1) })), ...ring.come].filter((b) => !near.includes(b.c)).sort((a, b) => a.months - b.months);
    ring.months = 0;
    for (const b of later) { if (there >= need) break; there += SIEGE.ringNear * b.c.divs * b.c.str; ring.months = b.months; }
    out.push(ring);
  }
  return out;
}

const sends = (x: OpenRing): number => x.enter.length + x.come.length;
const from = (s: Game, cs: Corps[]): string => { const n = [...new Set(cs.map((c) => c.reg))]; return listed([...n.slice(0, 3).map((id) => placeName(s.regions[id].name)), ...(n.length > 3 ? [`${n.length - 3} more place${n.length === 4 ? '' : 's'}`] : [])]); };
const when = (months: number): string => (months === 0 ? 'this month' : `in ${aboutMonths(months)}`);
/** Why the siege does not bite: the ring's own numbers. */
const lacks = (x: OpenRing): string => `It takes the weight of ${x.need.toFixed(1)} full divisions to shut ${x.town} in, and you have ${x.have.toFixed(1)}: troops next door count for half.`;

function row(s: Game, x: OpenRing, up: boolean): PageRow {
  const n = sends(x), e = x.enter.length, c = x.come.length, last = Math.max(0, ...x.come.map((b) => b.months));
  const lines = [lacks(x),
    ...(e ? [`${cap(corpsN(e))} from ${from(s, x.enter)} ${e === 1 ? 'goes' : 'go'} in ${when(0)}.`] : []),
    ...(c ? [`${cap(corpsN(c))} from ${from(s, x.come.map((b) => b.c))} ${c === 1 ? 'marches' : 'march'} up beside it, ${c === 1 || !last ? '' : 'the last '}there ${when(last)}.`] : []),
    x.closes ? `That closes the ring ${when(x.months)}. Its stores then last ${x.stores === 1 ? 'one month' : `${inWords(x.stores)} months`}.` : 'That is not enough yet. It brings the ring closer, and new corps can follow.'];
  return {
    nat: s.regions[x.at].ctrl, title: `${x.town}  \u00B7  ${n} corps can go`, lines,
    buttons: [
      { label: x.closes ? 'CLOSE THE RING' : `SEND ${n === 1 ? 'IT' : `THESE ${n}`}`, act: `ring:shut:${x.at}`, ok: up, tip: up ? `Orders ${corpsN(n)} to ${x.town}. Any other order ends a march.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${x.at}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** The section on MOVE THE ARMY: the sieges that more corps can close. */
export function ringHalf(s: Game, up: boolean): PageHalf {
  const all = up ? openRings(s).filter(sends) : [];
  if (!all.length) return { top: [], sections: [] };
  return {
    top: [], head: `${listed(all.map((x) => x.town))} ${all.length === 1 ? 'is' : 'are'} not shut in`,
    sections: [{ heading: 'CLOSE THE RING', text: 'A besieged town goes hungry only once it is shut in. Until then its stores do not run down, however long you stand there.', rows: all.map((x) => row(s, x, up)) }],
  };
}

/** The press (`ring:shut:<province>`): what it did, in a sentence or two. `take` is the order a right-click on the map gives. */
export function shutRing(s: Game, region: number, take: (ids: number[], to: number) => Walked, x: OpenRing | undefined = openRings(s).find((y) => y.at === region)): { ok: boolean; note: string; went: Corps[] } {
  if (!x || !sends(x)) return { ok: false, note: 'No more corps can go there now.', went: [] };
  const went: Beside[] = [], ids = x.enter.map((c) => c.id), into = ids.length ? take(ids, region).marched : 0;
  for (const b of x.come) { const o = orderMarch(s, b.c, b.to, true); if (!o.why) went.push({ ...b, months: o.kept ? Math.max(1, o.months) : 0 }); }
  if (!into && !went.length) return { ok: false, note: 'No more corps can go there now.', went: [] };
  const last = Math.max(0, ...went.map((b) => b.months));
  const said = [into ? `${cap(corpsN(into))} ${into === 1 ? 'joins' : 'join'} the army round ${x.town}.` : '', went.length ? `${cap(corpsN(went.length))} ${went.length === 1 ? 'marches' : 'march'} up beside ${into ? 'it' : x.town}, ${went.length === 1 || !last ? '' : 'the last '}there ${when(last)}.` : '', x.closes ? `The ring closes ${when(x.months)}.` : ''];
  return { ok: true, note: said.filter(Boolean).join(' '), went: [...x.enter, ...went.map((b) => b.c)] };
}

/** SEND THEM UP EVERY MONTH does it too, with the corps the front had no place for: the line that says so, or null. */
export function ringMonth(s: Game, take: (ids: number[], to: number) => Walked): { note: string; region: number; corps: number[] } | null {
  const x = read(s, true).find(sends), did = x ? shutRing(s, x.at, take, x) : null;
  if (!x || !did?.ok) return null;
  headline(s, 'info', did.note, s.human!, x.at);
  return { note: did.note, region: x.at, corps: did.went.map((c) => c.id) };
}

/** A town that is fed by ships or across a lake, however close the ring: no waiting takes it. */
export const stillFed = (v: Pick<SiegeView, 'bySea' | 'byBook'>): boolean => v.bySea || v.byBook;

/**
 * How a siege that does bite stands, for the row YOU BESIEGE; '' where the ring is open. A town fed by ships is told in the
 * words of its own card, with the sea to close (whole campaigns, the second night, 26 December 2026: "it cannot be starved while
 * they do. Starve it out, or storm it" stood sixteen months over Oslo, thirteen over Canton and eleven over Tobruk).
 */
export function storesWords(v: Pick<SiegeView, 'closed' | 'left' | 'inside' | 'bySea'> & { lines?: string[] }, noFleet = false): string {
  if (v.bySea) return `${v.lines?.find((l) => l.startsWith('Ships still reach the harbour')) ?? 'Ships still bring it food, and it cannot be starved while they do.'}${noFleet ? ' You have no fleet to do that, so only a storm takes it.' : ''} `;
  const lake = v.lines?.find((l) => l.startsWith('Food still comes in across the lake'));
  if (lake) return `${lake} `;
  if (!v.closed) return '';
  return v.left > 0 ? `It is shut in, and its stores last ${v.left === 1 ? 'one more month' : `${inWords(v.left)} more months`}. ` : v.inside ? 'Its stores are gone, and the garrison is starving. ' : 'Its stores are gone, and it is about to give in. ';
}

/** What the chief's list says of the first siege that does not bite; null where every one does. `storm`: what it says of a storm there. */
export function looseWords(s: Game, x: OpenRing, storm: string): { k: string; t: string; tip: string; said: string } {
  const n = sends(x), long = `${x.town.toUpperCase()} IS NOT SHUT IN`;
  const cure = n ? `MOVE THE ARMY has a press that sends ${corpsN(n)}${x.closes ? ` and closes the ring ${when(x.months)}` : ''}.`
    : x.closes && x.coming.length ? `${cap(corpsN(x.coming.length))} on the road there ${x.coming.length === 1 ? 'closes' : 'close'} it ${when(x.months)}.`
      : 'Bring more troops up beside it, or take the ground next door that the enemy still holds.';
  return { k: n ? 'page:moves' : `siege:${x.at}`, t: long.length <= 34 ? long : 'A SIEGE IS TOO WEAK TO BITE', said: `${x.town} is not shut in`, tip: `Your army stands round ${x.town}, but a road out is open and its stores are not running down. ${lacks(x)} ${cure}${storm}` };
}
