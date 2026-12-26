// HOLD WHAT YOU TOOK (release 2; the night of 26 December 2026, Japan played for three years by the list and its presses).
// The rule "Taken ground must be held" gives ground back to its people once nobody of his has stood in it or next door for
// three months, and the list says so two months ahead: SHANGHAI HAS NO TROOPS NEAR, amber, then red, then gone, and the town
// was a year in coming back. Hangchow and Loyang went the same way. "One corps in it or next door is enough", the row said,
// and which corps could go was his to find out: every one of them stood at the front, four in one province.
//
//   heldPlan   for the ground about to go back, the fewest places that hold it, and the corps for each: one that waits in the
//              rear, else one of a province where others of his stay to fight, that is there before the ground is lost. It
//              leaves no other taken ground with nobody near;
//   heldHalf   their section on MOVE THE ARMY, a press a place and one for all;
//   heldAct    the press: the march a click on the map gives.
//
// It reads the rule's own months (takenheld.ts) and changes nothing in them; no computer country asks it.
import { allied, fights, headline, hostileUnits, placeName, roomForAll, theWords } from '../../../src/campaign/game';
import { farGround, marchOf, marchState, orderMarch, planMarch, type MarchLine } from '../../../src/campaign/marches';
import { boundBy } from '../../../src/campaign/promised';
import { monthsAway, reservesOf } from '../../../src/campaign/reserves';
import { inWords } from '../../../src/campaign/rifles';
import { postedByHim } from '../../../src/campaign/round';
import { gateOf, heldNow, mustHold, placesOf, takenView } from '../../../src/campaign/takenheld';
import { canOrder } from '../../../src/campaign/turn';
import type { Corps, Game, Region } from '../../../src/campaign/types';
import type { PageHalf } from './moves-page';
import { standsMark } from './moves-fed';
import { NOT_UP, cap, type PageRow } from './page-words';

/** So many corps, those nearest in months, are asked for each place: every one is a road worked out. */
const ASKED = 24;
/** The weight, in divisions at full strength, a guard should have (a tank regiment of 13 men in 100 was the first sent, and lost Hangchow two months later). */
const GUARD = 0.3;
/** Who goes first of those as near: infantry that is worth something, the smallest such corps; tanks and remnants last. */
const order = (c: Corps): number => (c.kind === 'arm' ? 200 : 0) + (c.divs * c.str < GUARD ? 100 : 0) + c.divs * c.str;

export interface HeldWay {
  c: Corps; to: number;
  /** The months its march takes: 0, it is there this month. */
  months: number;
  /** The ground it holds from there, and the months until the first of it goes back (1: as this month ends). */
  holds: Region[]; left: number;
}

let kept: { s: Game; mark: string; plan: HeldWay[] } | null = null;
/** Who would hold the ground about to go back, the most pressing place first. Kept until one of his corps stands otherwise. */
export function heldPlan(s: Game): HeldWay[] {
  const mark = standsMark(s);
  if (kept?.s !== s || kept.mark !== mark) kept = { s, mark, plan: planOf(s) };
  return kept.plan;
}

/** The corps that could be spared: those that wait in the rear, and of a province where troops of his stay to fight all but the last of them. */
function spare(s: Game, me: string): { c: Corps; rear: boolean }[] {
  const sworn = boundBy(s), rear = new Set(reservesOf(s)?.waiting ?? []), out: { c: Corps; rear: boolean }[] = [];
  for (const c of s.corps) {
    if (c.dead || c.nat !== me || c.kind === 'fort' || c.town !== undefined || c.job || c.stay === true || c.garr === 1 || !canOrder(s, c) || sworn.has(c.id) || marchOf(s, c) >= 0 || postedByHim(s, c)) continue;
    const r = s.regions[c.reg];
    if (!allied(s, me, r.ctrl)) continue;
    if (rear.has(c)) { out.push({ c, rear: true }); continue; }
    const others = r.units.filter((u) => u !== c && !u.dead && fights(u) && allied(s, u.nat, me)).length, foe = r.nb.some((j) => hostileUnits(s, s.regions[j], me).length > 0);
    if (others >= (foe ? 2 : 1)) out.push({ c, rear: false });
  }
  return out;
}

function planOf(s: Game): HeldWay[] {
  const me = s.human, v = me && s.flags.open === 1 ? takenView(s) : null;
  if (!me || !v) return [];
  // (Ground a march of his comes to in time is seen to.)
  const near = (r: Region, at: number): boolean => at === r.id || r.nb.includes(at);
  let bare = v.bare.filter((x) => !s.corps.some((c) => !c.dead && c.nat === me && near(x.r, marchOf(s, c)) && (marchState(s, c)?.months ?? 99) < x.left));
  const pool = spare(s, me), out: HeldWay[] = [], gone = new Set<Corps>(), ground = new Map<number, ReturnType<typeof farGround>>();
  const roads = (c: Corps): ReturnType<typeof farGround> => { let g = ground.get(c.id); if (!g) ground.set(c.id, g = farGround(s, c)); return g; };
  // Its leaving must not cost him other ground of the kind: what it holds today somebody else holds too, or it still does from there.
  const frees = (c: Corps, to: number): boolean => [c.reg, ...s.regions[c.reg].nb].map((j) => s.regions[j])
    .some((r) => r.ctrl === me && mustHold(s, r) && heldNow(s, r) && !heldNow(s, r, { id: c.id, to }));
  while (bare.length) {
    // The place that holds the first of them and the most of the others; a town beside enemy ground is held from inside (takenheld.ts gateOf).
    const first = bare[0], gate = gateOf(s, first.r), places = [first.r.id, ...first.r.nb].filter((j) => allied(s, me, s.regions[j].ctrl))
      .map((j) => ({ j, holds: bare.filter((x) => near(x.r, j)) })).sort((a, b) => (gate ? Number(b.j === first.r.id) - Number(a.j === first.r.id) : 0) || b.holds.length - a.holds.length || Number(b.j === first.r.id) - Number(a.j === first.r.id) || a.j - b.j);
    let best: (HeldWay & { rear: boolean }) | null = null;
    for (const p of places) {
      const near2 = pool.filter((x) => !gone.has(x.c) && fights(x.c) && x.c.reg !== p.j).map((x) => ({ ...x, cost: roads(x.c).get(p.j)?.cost ?? Infinity })).filter((x) => x.cost < Infinity).sort((a, b) => a.cost - b.cost || a.c.id - b.c.id).slice(0, ASKED);
      for (const { c, rear } of near2) {
        const plan = planMarch(s, c, p.j, { ground: () => roads(c) });
        if (!plan.ok) continue;
        const months = plan.now ? 0 : Math.max(1, monthsAway({ c, cost: 0, months: plan.months }));
        // (In time for the first: a march goes on as a month opens, and the ground goes back as one ends. One that waits in the rear before one of the front, then the nearest.)
        if (months >= first.left || (best && (Number(best.rear) - Number(rear) || months - best.months || order(c) - order(best.c)) >= 0)) continue;
        if (!roomForAll(s, s.regions[p.j], [c]) || frees(c, p.j)) continue;
        best = { c, to: p.j, months, rear, holds: p.holds.map((x) => x.r), left: first.left };
      }
      if (best) break;
    }
    if (best) { gone.add(best.c); out.push(best); }
    const seen = new Set(best ? best.holds : [first.r]);
    bare = bare.filter((x) => !seen.has(x.r));
  }
  return out;
}

const name = (s: Game, id: number): string => placeName(s.regions[id].name);
const when = (x: HeldWay): string => (x.months === 0 ? 'this month' : x.months === 1 ? 'as next month opens' : `in ${inWords(x.months)} months`);
const goes = (x: HeldWay): string => (x.left <= 1 ? 'this month ends' : 'next month ends');
const who = (x: HeldWay, s: Game): string => `${theWords(x.c.name)} from ${name(s, x.c.reg)}`;

function row(s: Game, x: HeldWay, up: boolean): PageRow {
  const at = name(s, x.to), own = x.holds.length === 1 && x.holds[0].id === x.to, stays = s.regions[x.c.reg].units.filter((u) => u !== x.c && !u.dead && fights(u)).length;
  return {
    nat: s.regions[x.to].owner, title: `${placesOf(x.holds)}  \u00B7  lost when ${goes(x)}`,
    lines: [`${cap(who(x, s))} can be at ${at} ${when(x)}${own ? '' : `, and hold ${x.holds.length === 1 ? 'it' : 'them'} from there`}.${stays ? ` ${cap(inWords(stays))} ${stays === 1 ? 'stays' : 'stay'} at ${name(s, x.c.reg)}.` : ''}`],
    tones: [x.left <= 1 ? 'bad' : 'amber'],
    buttons: [
      { label: 'SEND IT', act: `held:send:${x.to}`, ok: up, tip: up ? `Orders ${theWords(x.c.name)} to march to ${at}, as a click on the map would. Any other order ends the march.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${x.to}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** The section on MOVE THE ARMY: the ground about to go back to its people, and who can hold it. */
export function heldHalf(s: Game, up: boolean): PageHalf {
  const all = up ? heldPlan(s) : [];
  if (!all.length) return { top: [], sections: [] };
  return {
    top: all.length > 1 ? [{ label: `HOLD ALL ${all.length} PLACES`, act: 'held:send', ok: up, tip: `Orders ${inWords(all.length)} corps to march to them, as clicks on the map would.` }] : [],
    head: `${placesOf(all.flatMap((x) => x.holds))} ${all.flatMap((x) => x.holds).length === 1 ? 'has' : 'have'} no troops near`,
    sections: [{
      heading: 'HOLD WHAT YOU TOOK', text: 'Ground you took goes back to its people once none of your troops has stood in it or next door for three months. One corps holds its own province and every one beside it.',
      rows: all.map((x) => row(s, x, up)),
    }],
  };
}

function send(s: Game, all: HeldWay[]): { ok: boolean; note: string; went: HeldWay[] } {
  const went: HeldWay[] = [], stayed: string[] = [];
  for (const x of all) { const from = who(x, s), o = orderMarch(s, x.c, x.to, true); if (o.why) stayed.push(o.why); else went.push(Object.assign(x, { said: `${cap(from)} ${o.kept ? `marches to ${name(s, x.to)}, there ${when({ ...x, months: Math.max(1, x.months) })}` : `is at ${name(s, x.to)}`}.` })); }
  if (!went.length) return { ok: false, note: stayed[0] ?? 'Nobody can be there in time.', went };
  const said = went.map((x) => (x as HeldWay & { said: string }).said);
  return { ok: true, note: said.length > 2 ? `${cap(inWords(went.length))} corps march to ${placesOf(went.map((x) => s.regions[x.to]))} and hold the ground there.` : said.join(' '), went };
}

/** A press on the section (`held:send`, or `held:send:<province>` for one place): what it did. */
export function heldAct(s: Game, part: string[]): { ok: boolean; note: string } {
  const did = send(s, heldPlan(s).filter((x) => part[2] === undefined || x.to === Number(part[2])));
  return { ok: did.ok, note: did.note };
}

/** SEND THEM UP EVERY MONTH does it too, as his month opens: the line that says so, or null. */
export function heldMonth(s: Game): MarchLine | null {
  const did = send(s, heldPlan(s));
  if (!did.ok) return null;
  headline(s, 'info', did.note, s.human!, did.went[0].to);
  return { note: did.note, region: did.went[0].to, corps: did.went.map((x) => x.c.id) };
}

/** The end of the list row's tip where somebody can go (takenheld.ts takenRow); '' where nobody can. */
export function heldTip(s: Game): string {
  const all = heldPlan(s), x = all[0];
  return !x ? '' : all.length === 1 ? ` MOVE THE ARMY has a press that sends ${who(x, s)}, there ${when(x)}.` : ` MOVE THE ARMY has a press that sends ${inWords(all.length)} corps in time.`;
}
