// (Release 2; the campaign playtest of 24 December 2026, find 1: two in three of a big country's presses were march
// orders, half of them rear corps sent to the front one army at a time.) The page MOVE THE ARMY: who waits in the rear
// and where each would go, shown before anything is ordered, with one press for all of them and one for each place; what
// is on its way; who stays, and why; and where new corps are to go. The reckoning is src/campaign/reserves.ts, and every
// order here is the march a click on the map gives. (Its other half, the walk into open ground, is moves-open.ts.)

import { townSiege } from '../../../src/campaign/turn';
import { allied, atWar, hasRoom, headline, placeName, theName } from '../../../src/campaign/game';
import { aboutMonths, farGround, forgetMarch, marchOf, marchState, type MarchLine } from '../../../src/campaign/marches';
import { LONE_FAR, RESERVE_FAR, aimedAt, monthsAway, newCorpsTo, planReserves, sendReserves, setNewCorpsTo, type FrontPlace, type NewTo, type ReserveGoal, type ReservePlan, type Reserves, type StayPut, type StayWhy } from '../../../src/campaign/reserves';
import { planJoins } from '../../../src/campaign/smallcorps';
import { townName } from '../../../src/campaign/towns';
import type { Corps, Game } from '../../../src/campaign/types';
import { fedAct } from './moves-fed';
import { bridgeAct, bridgeRow, jamRow, stepAct } from './moves-jams';
import { joinAct, joinHalf, opens } from './moves-join';
import { everyMonthHold, holdKept, keepHolding } from './moves-open';
import { reliefAct, reliefHalf } from './moves-relief';
import { seaAct, seaHalf } from './moves-sea';
import { NOT_UP, cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** The most rows a part of the page lists; the rest are counted in a line. */
const ROWS = 8;
/** The to-do row stands once so many corps wait and the front has room for as many. */
const ROW_FROM = 3;
/** From so many on the row keeps its own place on a full list while there is room, as idle generals do; fewer take none from his next aim or from a job (todoFold, todoRoom). */
const ROW_MANY = 8;
/** Whether an army can be told HOLD THIS LINE here (OPTIONS): what is not on the screen is not named. */
const holdOn = (): boolean => !!(globalThis as { TC_HOLD_ORDER?: unknown }).TC_HOLD_ORDER;

type Sections = RoomPage['sections'];
const corpsN = (n: number): string => `${n} corps`;
const at = (g: Game, id: number): string => placeName(g.regions[id].name);
const there = (id: number): PageButton => ({ label: 'GO THERE', act: `goto:region:${id}`, ok: true, tip: 'Looks at the place on the map.' });
const when = (months: number): string => (months === 0 ? 'there this month' : `there in ${aboutMonths(months)}`);
/** "Berlin, Posen and 3 more places": where corps stand, the most of them first, three named at most. */
function places(g: Game, regs: number[]): string {
  const n = new Map<number, number>();
  for (const r of regs) n.set(r, (n.get(r) ?? 0) + 1);
  const ids = [...n.keys()].sort((a, b) => n.get(b)! - n.get(a)! || a - b), over = ids.length - 3;
  return listed([...ids.slice(0, over === 1 ? 4 : 3).map((id) => at(g, id)), ...(over > 1 ? [`${over} more places`] : [])]);
}

/** What holds a place at the front and what stands against it, as far as he can see; of a province behind the front, which places it stands behind. */
function stands(g: Game, f: FrontPlace): string {
  if (f.seat) return `Your government sits there, and the enemy can land. ${f.held.some((c) => c.kind !== 'fort') ? 'Too few troops hold it' : 'Nobody holds it'} to throw a landing back.`;
  if (f.coast) return 'Nobody holds it. The coast watch has seen enemy ships and troops gather within reach of it: one corps ashore is enough to meet a landing.';
  if (f.behind) {
    const n = f.held.filter((c) => c.kind !== 'fort').length, by = listed(f.behind.slice(0, 3).map((id) => at(g, id)));
    return `It lies just behind ${by}, where the front has no room for more. From here ${n || f.coming.length ? 'they are' : 'they would be'} there as soon as a place opens or the front moves on.${n ? ` ${corpsN(n)} ${n === 1 ? 'stands' : 'stand'} there already.` : ''}`;
  }
  const n = f.held.length, more = f.coming.length ? `, with ${corpsN(f.coming.length)} on the way` : '';
  const who = n === 0 ? `Nobody holds it yet${more}` : `${corpsN(n)} ${n === 1 ? 'holds' : 'hold'} it${more}`;
  const foe = f.foes ? `You can see ${corpsN(f.foes)} ${f.war ? 'of the enemy beside it' : 'across the border'}${f.dark ? ', and there may be more' : ''}.`
    : f.dark ? `You cannot see what stands ${f.war ? 'beside it' : 'across the border'}.`
    : f.town ? `Nobody stands in the country round ${townSiege(g, f.town.at)?.town ?? at(g, f.town.at)} beside it: with ${Math.ceil(f.town.need)} divisions here you can lay siege to the town.` : `Nobody is seen ${f.war ? 'beside it' : 'across the border'}.`;
  // (The staff serves it before a thinner place that covers nothing: reserves.ts COVER_WORTH.)
  const covers = f.covers === undefined ? '' : f.covers === f.region ? ' You cannot afford to lose it.' : ` It covers ${at(g, f.covers)}.`;
  return `${who}. ${foe}${covers}`;
}

const goalRow = (g: Game, x: ReserveGoal, up: boolean): PageRow => {
  const n = x.send.length, r = g.regions[x.front.region], away = x.send.map(monthsAway), first = Math.min(...away), last = Math.max(...away);
  // (Those whose road is long go by ship: reserves.ts byShip.)
  const sail = x.send.filter((w) => w.sea).length, ship = !sail ? '' : sail === n ? ' by ship' : `, ${sail} of them by ship`;
  const risk = Math.round(Math.max(0, ...x.send.map((w) => w.sea?.risk ?? 0)) * 100);
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  ${corpsN(n)}`,
    lines: [`${corpsN(n)} from ${places(g, x.send.map((w) => w.c.reg))}${ship}: ${first !== last ? `the first ${when(first)}, the last in ${aboutMonths(last)}` : when(last)}.`, stands(g, x.front), ...(risk >= 1 ? [`The crossing is not quite safe: about ${risk}% of the men would be caught at sea.`] : [])],
    buttons: [{ label: n === 1 ? 'SEND THIS ONE' : `SEND THESE ${n}`, act: `moves:send:${r.id}`, ok: up, tip: up ? `Orders ${n === 1 ? 'this corps' : `these ${n} corps`} to ${sail === n ? 'go' : 'march'} to ${at(g, r.id)}${ship}, as a click on the map would. ${n === 1 ? 'It goes on by itself' : 'They go on by themselves'} as each month opens. Any other order ends the march.` : NOT_UP }, there(r.id)],
  };
};

/** Why corps stay, one sentence a reason, the weightiest first. */
const WHY: { why: StayWhy; says: (g: Game, n: number, where: string) => string }[] = [
  { why: 'capital', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'guards' : 'guard'} your capital: ${where}.` },
  { why: 'promise', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'stays' : 'stay'} where you promised an ally troops: ${where}.` },
  { why: 'alarm', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'stays' : 'stay'} at ${where}, which the enemy threatens.` },
  { why: 'coast', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'guards' : 'guard'} coasts where the enemy could land: ${where}.` },
  { why: 'taken', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'holds' : 'hold'} ground you have taken, at ${where}. With nobody there it goes back to its people.` },
  { why: 'border', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'watches' : 'watch'} the border of a country that is not your friend: ${where}.` },
  { why: 'plan', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'waits' : 'wait'} at ${where} for the crossing you have planned.` },
  { why: 'camp', says: (_g, n, where) => `${corpsN(n)} you gathered at ${where} ${n === 1 ? 'waits' : 'wait'} for a landing of yours.` },
  { why: 'held', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'holds its line' : 'hold their line'} by your order: ${where}.` },
  { why: 'post', says: (_g, n, where) => `${n === 1 ? '1 small garrison guards' : `${n} small garrisons guard`} the place where ${n === 1 ? 'it stands' : 'they stand'}: ${where}.` },
  { why: 'worn', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'is' : 'are'} under half strength and ${n === 1 ? 'rests' : 'rest'}: ${where}.` },
  { why: 'air', says: (_g, n, where) => `${corpsN(n)} of airborne troops ${n === 1 ? 'waits' : 'wait'} for a drop, at ${where}.` },
  { why: 'harbour', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'keeps a far harbour' : 'keep far harbours'} that would else stand empty: ${where}.` },
  { why: 'sea', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'needs' : 'need'} ships, since no road leads from there to the front: ${where}.` },
  { why: 'cut', says: (_g, n, where) => `${corpsN(n)} ${n === 1 ? 'has' : 'have'} no friendly road to the front: ${where}.` },
];
function staysRow(g: Game, me: string, all: StayPut[], plan: ReservePlan, sea: { going: ReadonlySet<Corps>; none: string; poised: ReadonlySet<Corps> }): PageRow | null {
  // (Those with a row of their own under SEND THEM BY SEA do not stay.)
  const stays = all.map((x) => ({ ...x, corps: x.corps.filter((c) => !sea.going.has(c)) }));
  const lines: string[] = [];
  const regs = (cs: Corps[]): string => places(g, cs.map((c) => c.reg));
  // (The night playtest of 26 December 2026: eight American corps shipped to Cornwall for a landing "need ships, since no road leads from
  // there to the front".) Those with the enemy's shore across the water wait for that.
  const late = plan.late.filter((c) => !sea.going.has(c)), poised = [...stays.filter((x) => x.why === 'sea' || x.why === 'cut').flatMap((x) => x.corps), ...late].filter((c) => sea.poised.has(c));
  if (poised.length) lines.push(`${corpsN(poised.length)} ${poised.length === 1 ? 'has' : 'have'} the enemy's shore across the water, and ${poised.length === 1 ? 'waits' : 'wait'} for a landing of yours: ${regs(poised)}.${sea.none ? ` ${sea.none}` : ''}`);
  for (const w of WHY) { const cs = stays.filter((x) => x.why === w.why).flatMap((x) => x.corps).filter((c) => !sea.poised.has(c)); if (cs.length) lines.push(`${w.says(g, cs.length, regs(cs))}${w.why === 'sea' && sea.none && !poised.length ? ` ${sea.none}` : ''}${w.why === 'plan' && plan.now.home ? ` The enemy is near ${townName(g.regions[g.nations[me].capital])}: DROP THE PLAN, under THE WAY, and they can go home.` : ''}`); }
  const far = plan.far.filter((c) => !sea.going.has(c));
  if (far.length) lines.push(`${corpsN(far.length)} ${far.length === 1 ? 'is' : 'are'} more than ${RESERVE_FAR} months' march from a place that wants ${far.length === 1 ? 'it' : 'them'}: ${regs(far)}.`);
  const wait = late.filter((c) => !sea.poised.has(c));
  if (wait.length) lines.push(`${corpsN(wait.length)} ${wait.length === 1 ? 'finds' : 'find'} the front full, and would be more than ${LONE_FAR} months on the road only to wait behind an ally's troops: ${regs(wait)}.`);
  if (plan.lone.length) lines.push(`${plan.lone.length === 1 ? '1 corps would be' : `${corpsN(plan.lone.length)} would each be`} more than ${LONE_FAR} months on the road to an ally's front, and stand there without another of yours: ${regs(plan.lone)}.`);
  const n = stays.reduce((k, x) => k + x.corps.length, 0) + far.length + late.length + plan.lone.length;
  return lines.length ? { nat: me, title: `${corpsN(n)} ${n === 1 ? 'stays' : 'stay'} where ${n === 1 ? 'it is' : 'they are'}`, lines, buttons: [] } : null;
}

/** An enemy army stands in the field there, as round a town of his: a march stops before it, and only an attack goes in. */
const shutBy = (g: Game, me: string, id: number): boolean => g.regions[id].units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, me));

/** Whether a march under way gets nowhere as things stand: it stood still last month, the enemy stands in the next province on its road, or that is full and no road leads round it. */
function standsStill(g: Game, c: Corps, to: number): boolean {
  if ((g.flags[`marchWait:${c.id}`] ?? 0) > 0) return true;
  const next = marchState(g, c)?.road[0], full = (id: number): boolean => id !== to && !hasRoom(g, g.regions[id], c);
  return next !== undefined && (shutBy(g, c.nat, next) || (full(next) && !farGround(g, c, full).has(to)));
}

/** His marches under way, by the place they are bound for. */
function onTheRoad(g: Game, me: string, up: boolean): { rows: PageRow[]; n: number } {
  const by = new Map<number, Corps[]>();
  for (const c of g.corps) { if (c.nat !== me || c.dead) continue; const to = marchOf(g, c); if (to >= 0) by.set(to, [...(by.get(to) ?? []), c]); }
  const all = [...by.entries()].sort((a, b) => b[1].length - a[1].length || a[0] - b[0]);
  const rows = all.slice(0, ROWS).map(([to, cs]): PageRow => {
    // (Those that stand before a full province: no month is promised them.)
    const stand = cs.filter((c) => standsStill(g, c, to)), go = cs.filter((c) => !stand.includes(c));
    const months = Math.max(1, ...go.map((c) => marchState(g, c)?.months ?? 1)), n = cs.length, next = stand.length ? marchState(g, stand[0])?.road[0] : undefined;
    // (Before a town of his the enemy stands round: an attack opens the way, not a wait. Find 38 of the playtest of 25 December 2026.)
    const shut = next !== undefined && shutBy(g, me, next);
    const waits = !stand.length ? '' : `${go.length ? cap(corpsN(stand.length)) : n === 1 ? 'It' : 'They'} ${stand.length === 1 ? 'stands' : 'stand'} still at ${places(g, stand.map((c) => c.reg))}: ${next === undefined ? 'the way is closed' : shut ? `the enemy stands at ${g.regions[next].name}, next on the road, and an attack must open the way` : `${g.regions[next].name}, next on the road, has no room`}.`;
    return {
      nat: g.regions[to].ctrl, title: `${g.regions[to].name}  \u00B7  ${corpsN(n)} on the road`, lines: [go.length ? `Now at ${places(g, go.map((c) => c.reg))}. ${n === 1 ? 'It is' : 'The last is'} there in ${aboutMonths(months)}.` : '', waits].filter(Boolean),
      buttons: [there(to), { label: n === 1 ? 'STOP IT' : 'STOP THEM', act: `moves:stop:${to}`, ok: up, tip: up ? `Ends ${n === 1 ? 'this march' : 'these marches'}: ${n === 1 ? 'the corps stays' : 'the corps stay'} where ${n === 1 ? 'it has' : 'they have'} got to and ${n === 1 ? 'waits' : 'wait'} for your orders.` : NOT_UP }],
    };
  });
  if (all.length > ROWS) rows.push({ nat: me, title: `And ${all.length - ROWS} more places`, lines: [`${corpsN(all.slice(ROWS).reduce((n, x) => n + x[1].length, 0))} on the road to them.`], buttons: [] });
  return { rows, n: all.reduce((n, x) => n + x[1].length, 0) };
}

/** Where new corps go, as it stands. */
const newWords = (g: Game, to: NewTo): string => (to.to === 'home' ? 'They stay where they form, most often your capital, and wait for your orders.'
  : to.to === 'front' ? 'Each marches to the thinnest front by itself in the month it is ready.'
  : allied(g, g.human!, g.regions[to.region].ctrl) ? `Each marches to ${at(g, to.region)} by itself in the month it is ready. When there is no room for it, it goes to the thinnest front.`
  : `They were to march to ${at(g, to.region)}, which is no longer your side's: until it is, they go to the thinnest front.`);

function newCorpsRow(g: Game, me: string, up: boolean, region: number): PageRow {
  const now = newCorpsTo(g), r = g.regions[region];
  const buttons: PageButton[] = [];
  if (now.to !== 'home') buttons.push({ label: 'STAY WHERE THEY FORM', act: 'moves:new:home', ok: up, tip: up ? 'Takes the order back: a new corps waits in the town where it formed until you give it one.' : NOT_UP });
  if (now.to !== 'front') buttons.push({ label: 'TO THE THINNEST FRONT', act: 'moves:new:front', ok: up, tip: up ? 'Every new corps marches by itself, in the month it is ready, to the place at the front that needs it most.' : NOT_UP });
  if (r && allied(g, me, r.ctrl) && !(now.to === 'place' && now.region === region)) buttons.push({ label: `NEW CORPS GO TO ${placeName(r.name).toUpperCase()}`, act: `moves:new:${region}`, ok: up, tip: up ? `Every new corps marches to ${at(g, region)}, the province you have picked on the map, by itself in the month it is ready.` : NOT_UP });
  return {
    nat: me, title: now.to === 'home' ? 'New corps stay where they form' : now.to === 'front' ? 'New corps go to the thinnest front' : `New corps go to ${at(g, now.region)}`,
    lines: [newWords(g, now), ...(buttons.some((b) => /^moves:new:\d+$/.test(b.act)) || now.to === 'place' ? [] : ['To name a place of your own choice, pick a province of yours on the map and open this page again.'])], buttons,
  };
}

/**
 * SEND n CORPS UP as a standing order (25 December 2026: in two German wars played on the whole world corps waited in the
 * rear in nearly every month, and the same button was pressed as every one of them opened). He may say it once: the corps
 * that wait then go up by themselves as each month opens, to the places the page would show, by his own roads and never
 * by sea. A corps told HOLD THIS LINE stays, and so do the guards, as with the press.
 */
export const sendKept = (g: Game): boolean => g.flags[`sendk:${g.human}`] === 1;
/**
 * That order's own plan. Where his only border is with a country at peace that his campaign asks him to fight, it sends
 * nobody to a place with none of its troops beside it: such a march can wait, and the press for it stays his. (The playtest
 * of 25 December 2026: Brazil at peace, September 1939, and three of its four corps on the road to the empty Amazon.)
 */
export function monthPlan(g: Game, named: readonly number[] = []): ReservePlan | null {
  const plan = planReserves(g, undefined, named), met = (x: ReserveGoal): boolean => x.front.war || x.front.foes > 0;
  return plan?.now.eve ? { ...plan, goals: plan.goals.filter(met), close: plan.close.filter(met) } : plan?.border.length ? { ...plan, border: plan.border.filter(met) } : plan;
}
/** His corps on a march he ordered himself, not one his staff chose the place of: asked before the month's marches go on. */
export const ownMarches = (g: Game): number[] => g.corps.filter((c) => !c.dead && c.nat === g.human && marchOf(g, c) >= 0 && !g.flags[`marchStaff:${c.id}`]).map((c) => c.id);
/**
 * What that order does as his month opens: the line that says so, or null where nobody waited or nobody could go.
 * `came`: the corps that reached this very month the place he sent them to himself. They stand there for the month, and
 * he can tell them HOLD THIS LINE. (Britain, May 1942: a corps sent to Mongo by hand, "VIII Motorized Corps has arrived
 * at Mongo", and it stood three provinces away at Zouar before he had seen it: this order had taken it in the same breath.)
 */
export function sendMonth(g: Game, named: readonly number[] = [], came: readonly number[] = []): MarchLine | null {
  const whole = g.human && sendKept(g) ? monthPlan(g, named) : null, stay = new Set(came);
  const left = (xs: ReserveGoal[]): ReserveGoal[] => xs.map((x) => ({ ...x, send: x.send.filter((w) => !stay.has(w.c.id)) })).filter((x) => x.send.length);
  const plan = whole && stay.size ? { ...whole, goals: left(whole.goals), close: left(whole.close), border: left(whole.border) } : whole;
  if (!plan || !allSent(plan)) return null;
  const did = sendReserves(g, plan, -1, false), n = did.went.length, last = Math.max(0, ...did.went.map((x) => x.months));
  if (!n) return null;
  const to = did.goals.map((x) => x.front.region), who = `${cap(corpsN(n))} that waited in the rear`, goes = places(g, to);
  const note = last ? `${who} ${n === 1 ? 'is' : 'are'} on the road to ${goes}: ${aboutMonths(last)}.` : `${who} ${n === 1 ? 'has' : 'have'} marched to ${goes}.`;
  headline(g, 'info', note, g.human!, to[0]);
  return { note, region: to[0], corps: did.went.map((x) => x.c.id) };
}
/** Why nobody goes up at that order's word though the page has places for them (monthPlan), or '' where that is not so. */
const eveWaits = (g: Game, plan: ReservePlan | null = planReserves(g)): string => {
  const now = plan && ((plan.now.eve && sum(plan.goals)) || (sum(plan.border) && !sum(plan.goals) && !sum(plan.close))) ? monthPlan(g) : null;
  return now && !(plan!.now.eve ? sum(now.goals) : sum(now.border)) ? `No army is seen on the other side of ${plan!.now.eve ? 'your border' : `the border with ${borderOf(g, plan!.now.border)}`} yet, so for now they stay.` : '';
};
/** Its row under EVERY MONTH, here and on YOUR STAFF. */
export function everyMonthRow(g: Game, me: string, up: boolean): PageRow {
  const on = sendKept(g), waits = on ? eveWaits(g) : '';
  return {
    nat: me, title: on ? 'Corps that wait in the rear go up by themselves' : 'Corps that wait in the rear stay until you send them',
    lines: [on ? 'As each month opens they march to the places this page would show, by road and never by ship. Where the front is full, they change places with corps under half their strength.' : 'You can say it once: then they go up as each month opens, as SEND THEM UP does, and fresh corps change places with tired ones.', ...(waits ? [waits] : []), ...(holdOn() ? ['To keep an army back, tell it HOLD THIS LINE.'] : [])],
    buttons: [on ? { label: 'STOP SENDING THEM UP', act: 'moves:keep:0', ok: up, tip: up ? 'Takes the order back: corps in the rear wait until you send them. Those on the road go on.' : NOT_UP }
      : { label: 'SEND THEM UP EVERY MONTH', act: 'moves:keep:1', ok: up, tip: up ? 'Sends up those that wait now, and from now on the ones that wait as each month opens, without another press.' : NOT_UP }],
  };
}

const sum = (goals: ReserveGoal[]): number => goals.reduce((n, x) => n + x.send.length, 0);
/** All that one press sends up. */
const allSent = (p: ReservePlan): number => sum(p.goals) + sum(p.close) + sum(p.border);
/** The countries at peace with him that his campaign asks him to fight and that lie beside these places, by name. */
function beyond(s: Game, fronts: readonly FrontPlace[]): string[] {
  const at = aimedAt(s, s.human!), who = new Set<string>();
  for (const f of fronts) for (const n of s.regions[f.region].nb) if (at.has(s.regions[n].ctrl)) who.add(s.regions[n].ctrl);
  return [...who].sort().map((n) => theName(s.nations[n]));
}
const borderOf = (s: Game, fronts: readonly FrontPlace[]): string => listed(beyond(s, fronts));
/** Of a full front, the most provinces behind it the page lists; the rest are counted in a line. */
const CLOSE_ROWS = 5;
/** The towns he can least afford to lose that these places stand in front of, three at most by name; '' for none. */
const coversOf = (g: Game, goals: ReserveGoal[]): string => listed([...new Set(goals.flatMap((x) => (x.front.covers === undefined ? [] : [x.front.covers])))].slice(0, 3).map((id) => at(g, id)));
/** The page's head in a line. */
function headOf(s: Game, p: ReservePlan | null, sea = '', poised: ReadonlySet<Corps> = new Set()): string {
  if (!p) return 'No army can be ordered now';
  if (sea) return p.now.waiting.length ? `${headOf(s, p)}. ${sea}` : sea;
  // (Those that stand on the border his campaign asks for have their place.)
  const n = p.now.waiting.length - p.there.length, send = sum(p.goals), close = sum(p.close), behind = p.ready.length;
  // (Corps that need ships and have no place over the sea: they do wait, and the page says for what.)
  const over = p.now.stays.filter((x) => x.why === 'sea').flatMap((x) => x.corps), ready = over.filter((c) => poised.has(c)).length, ships = over.length - ready;
  if (!n && ready) return `${corpsN(ready)} ${ready === 1 ? 'waits' : 'wait'} for a landing of yours`;
  if (!n && ships) return `${corpsN(ships)} cannot reach the front without ships`;
  if (!n) return 'No corps waits in the rear';
  // (The campaign playtest of 25 December 2026, find 29: Belgium at peace, March 1940, read "no place at the front has room".)
  if (!p.now.fronts.length) return `${corpsN(n)} ${n === 1 ? 'waits' : 'wait'} for a front: no enemy stands beside your side's ground`;
  // (No place in the war he has for all of them, and a border his campaign asks for that has.)
  const next = sum(p.border);
  if (next) {
    const back = n - (send ? 0 : behind);
    return `${corpsN(back)} ${back === 1 ? 'waits' : 'wait'} in the rear. The front ${send + close ? `has a place for ${send + close}` : 'is full'}, and the border with ${borderOf(s, p.now.border)} has room for ${send + close ? `${next} more` : next}`;
  }
  if (close || behind) {
    // (The front is full, or will be: who still waits farther back, and what room there is behind it.)
    const back = send ? n : n - behind, stand = `${corpsN(behind)} ${behind === 1 ? 'stands' : 'stand'} ready just behind it`;
    if (!back) return `The front is full, and ${stand}`;
    return `${corpsN(back)} ${back === 1 ? 'waits' : 'wait'} in the rear. The front ${send ? `has a place for ${send}` : 'is full'}, and ${close ? `there is room for ${close} just behind it` : stand}`;
  }
  // (America with Germany beaten: 28 corps in Europe, and the only front a road led to was on the Amur, with room to spare.)
  const far = p.far.length;
  if (!send && far === n) return `${corpsN(n)} ${n === 1 ? 'stands' : 'stand'} more than ${RESERVE_FAR} months' march from the front`;
  if (!send && far) return `${corpsN(n)} wait in the rear. The front is more than ${RESERVE_FAR} months' march from ${far} of them, and has no room for the ${n - far === 1 ? 'other' : 'others'}`;
  return !send ? `${corpsN(n)} ${n === 1 ? 'waits' : 'wait'} in the rear, and no place at the front has room` : `${corpsN(n)} ${n === 1 ? 'waits' : 'wait'} in the rear${send < n ? `, and there is a place for ${send}` : ''}`;
}

/** The button at the page's head: all of them at one press. */
export function reserveTop(s: Game, up: boolean, named: readonly number[] = []): PageButton[] {
  const p = planReserves(s, undefined, named), n = p ? allSent(p) : 0;
  if (!p || !n) return [];
  return [{ label: n === 1 ? 'SEND ONE CORPS UP' : `SEND ${n} CORPS UP`, act: 'moves:send', ok: up, tip: up ? `Orders ${n === 1 ? 'the corps' : `all ${n}`} below to march, each to the place shown, as a click on the map would. ${n === 1 ? 'It goes on by itself' : 'They go on by themselves'} as each month opens. Any other order ends a march, and STOP THEM ends all to one place.` : NOT_UP }];
}

/** Where the places are the border of a country at peace: which country, by name (a war as Hungary, July 1941: "a country your campaign asks you to fight" left the player to guess). */
function eveWords(s: Game, fronts: readonly FrontPlace[], front = false): string {
  const names = beyond(s, fronts), many = names.length > 1, it = many ? 'them' : 'it';
  return `${front ? '' : 'You have no front by land. '}These places lie on the ${many ? 'borders' : 'border'} with ${names.length ? listed(names) : 'a country'}. Your campaign asks you to fight ${it}, and you are at peace with ${it}.`;
}

/** The sections on the reserves and on new corps. `region`: the province picked on the map; `named`: the towns his alarms name (reserves.ts). */
export function reserveSections(s: Game, up: boolean, region = -1, named: readonly number[] = [], sea = seaHalf(s, up, named)): Sections {
  const me = s.human;
  if (!me) return [];
  const p = planReserves(s, undefined, named), out: Sections = [];
  if (p) {
    const goals = p.goals, rest = goals.slice(ROWS), left = p.full.length, close = p.close, more = close.slice(CLOSE_ROWS), ready = p.ready.length;
    const text = !p.now.waiting.length ? (p.now.fronts.length ? 'Every corps that can march has a place or an order.' : 'No enemy stands beside your ground, and there is no front to send anybody to.')
      : [p.now.eve ? eveWords(s, p.now.fronts) : goals.length ? `${coversOf(s, goals) ? `Places in front of ${coversOf(s, goals)} come first, then the thinnest` : 'The thinnest places come first'}, by what you can see of the enemy.` : '',
        rest.length ? `${sum(rest) === 1 ? '1 more corps goes' : `${sum(rest)} more corps go`} to ${places(s, rest.map((x) => x.front.region))}.` : '',
        ready ? `${corpsN(ready)} ${ready === 1 ? 'stands' : 'stand'} ready just behind the front, at ${places(s, p.ready.map((c) => c.reg))}.` : '',
        p.there.length && !p.border.length ? `${corpsN(p.there.length)} ${p.there.length === 1 ? 'stands' : 'stand'} on the border of a country your campaign asks you to fight, at ${places(s, p.there.map((c) => c.reg))}.` : '',
        left && !p.now.fronts.length ? `No enemy stands beside your side's ground, and there is no front to send anybody to. ${corpsN(left)} ${left === 1 ? 'waits' : 'wait'} at ${places(s, p.full.map((c) => c.reg))}.`
        : left ? `${corpsN(left)} ${left === 1 ? 'finds' : 'find'} no place: ${p.now.room.length ? 'where the enemy stands the front is full' : 'the front is full'}${p.now.border.length ? (close.length || ready ? ', and so are the ground behind it and the border below' : ', and so is the border below') : close.length || ready ? ', and so is the ground behind it' : ''}. ${left === 1 ? 'It waits' : 'They wait'} at ${places(s, p.full.map((c) => c.reg))}.` : ''].filter(Boolean).join(' ');
    const stay = staysRow(s, me, p.now.stays, p, sea);
    out.push({ heading: 'BRING THE RESERVES UP', text, rows: [...goals.slice(0, ROWS).map((x) => goalRow(s, x, up)), ...(stay && !close.length && !p.border.length ? [stay] : [])] });
    // (The front full: the rest close up behind it, so that a break in the line finds them a month away and not five.)
    if (close.length) out.push({ heading: 'CLOSE UP BEHIND THE FRONT', text: `The front has no room for ${goals.length ? 'the others' : 'them'} yet. ${more.length ? `${corpsN(sum(more))} more ${sum(more) === 1 ? 'goes' : 'go'} to ${places(s, more.map((x) => x.front.region))}.` : ''}`.trim(), rows: [...close.slice(0, CLOSE_ROWS).map((x) => goalRow(s, x, up)), ...(stay && !p.border.length ? [stay] : [])] });
    // (And no room behind it either: the war that his campaign asks for next.)
    const next = p.border, over = next.slice(ROWS), here = p.there.length;
    if (next.length) out.push({
      heading: `TO THE BORDER WITH ${borderOf(s, p.now.border).toUpperCase()}`,
      text: [`${eveWords(s, p.now.border, true)} The war you have needs no more corps by land.`, over.length ? `${sum(over) === 1 ? '1 more corps goes' : `${sum(over)} more corps go`} to ${places(s, over.map((x) => x.front.region))}.` : '', here ? `${corpsN(here)} ${here === 1 ? 'stands' : 'stand'} there already.` : ''].filter(Boolean).join(' '),
      rows: [...next.slice(0, ROWS).map((x) => goalRow(s, x, up)), ...(stay ? [stay] : [])],
    });
  }
  // (moves-relief.ts) The front full of worn-out corps, with fresh ones behind it: they change places.
  out.push(...reliefHalf(s, up, named).sections);
  // (moves-jams.ts) Those that a full province or a river keeps from a place with room, and what opens the way.
  const jam = p && jamRow(s, p, up);
  if (p && (jam || p.cut.length)) out.push({ heading: 'HELD UP ON THE WAY', text: '', rows: [...(jam ? [jam] : []), ...p.cut.slice(0, ROWS).map((x) => bridgeRow(s, x, up))] });
  // (moves-join.ts) The front full of small corps: joined, they make room for those that found no place.
  out.push(...joinHalf(s, up, named).sections, ...sea.sections);
  const road = onTheRoad(s, me, up);
  if (road.n) out.push({ heading: `ON THEIR WAY  \u00B7  ${corpsN(road.n)}`, text: '', rows: road.rows });
  out.push({ heading: 'NEW CORPS', text: '', rows: [newCorpsRow(s, me, up, region)] });
  out.push({ heading: 'EVERY MONTH', text: '', rows: [everyMonthRow(s, me, up), ...(holdOn() ? [everyMonthHold(s, me, up)] : [])] });
  return out;
}

/** What the other files put on the page: its words, buttons and sections. */
export interface PageHalf { top: PageButton[]; sections: Sections; head?: string }
const EMPTY: PageHalf = { top: [], sections: [] };
/** The page. `first` is laid before the reserves (what his armies can take this month: moves-attacks.ts, moves-open.ts), `last` after them (the armies with nothing to do). */
export function movesPage(s: Game, up: boolean, region = -1, named: readonly number[] = [], first: PageHalf = EMPTY, last: PageHalf = EMPTY): RoomPage | null {
  if (!s.human || s.flags.open !== 1 || !s.nations[s.human]?.alive) return null;
  const sea = seaHalf(s, up, named);
  return {
    id: 'moves', title: 'MOVE THE ARMY', headline: [first.head, headOf(s, planReserves(s, undefined, named), sea.head, sea.poised), last.head].filter(Boolean).join('. '),
    note: `${sendKept(s) ? 'Corps in the rear go up by themselves each month. The rest moves when you press.' : 'Nothing moves until you press.'}${holdOn() && holdKept(s) ? ' Armies at the front with nothing to do hold by themselves.' : ''} Guards stay at your capital, on coasts and on borders.${holdOn() ? ' To keep any other army back, tell it HOLD THIS LINE.' : ''}`,
    top: [...first.top, ...joinHalf(s, up, named).top, ...reserveTop(s, up, named), ...reliefHalf(s, up, named).top, ...sea.top, ...last.top], sections: [...first.sections, ...reserveSections(s, up, region, named, sea), ...last.sections],
  };
}

/** The corps of a plan sent on their way, to every place or to `only` one: what came of it, in one sentence. */
function sent(s: Game, plan: ReservePlan | null, only: number): { ok: boolean; note: string } {
  if (!plan) return { ok: false, note: NOT_UP };
  const did = sendReserves(s, plan, only);
  const n = did.went.length, kept = did.went.filter((x) => x.months > 0).length, last = Math.max(0, ...did.went.map((x) => x.months)), sail = did.went.filter((x) => x.sea).length;
  const no = did.stayed.length ? ` ${corpsN(did.stayed.length)} could not go: ${did.stayed[0].why}` : '';
  if (!n) return { ok: false, note: `Nobody could be sent.${no}` };
  const back = did.goals.filter((x) => x.front.behind).length, coast = did.goals.filter((x) => x.front.coast).length, seat = did.goals.find((x) => x.front.seat), edge = did.goals.filter((x) => plan.now.border.some((f) => f.region === x.front.region)), front = did.goals.length - back - coast - edge.length - (seat ? 1 : 0);
  const fronts = front ? `${front === 1 ? 'one place' : `${front} places`} at the front` : '', behind = back ? `${back === 1 ? 'one province' : `${back} provinces`} just behind ${front ? 'it' : 'the front'}` : '';
  const to = did.goals.length === 1 ? at(s, did.goals[0].front.region) : listed([seat ? `${at(s, seat.front.region)}, where your government sits` : '', fronts, coast ? `${coast === 1 ? 'a coast' : `${coast} coasts`} the watch has named` : '', behind, edge.length ? `${edge.length === 1 ? 'one place' : `${edge.length} places`} on the border with ${borderOf(s, plan.now.border)}` : ''].filter(Boolean));
  return { ok: true, note: `${cap(corpsN(n))} ${n === 1 ? 'is' : 'are'} ${kept ? (sail ? 'on the way' : 'on the road') : 'sent'} to ${to}${sail === n ? ' by ship' : sail ? `, ${sail} of them by ship` : ''}: ${kept ? `${kept < n ? `${n - kept} ${n - kept === 1 ? 'is' : 'are'} there already, ` : ''}the last in ${aboutMonths(last)} more. Any other order ends ${sail === n ? 'the voyage' : 'a march'}.` : `${n === 1 ? 'it is' : 'they are'} there this month.`}${no}` };
}

/** A press on the page (`moves:...`): what it did, in one sentence. */
export function movesAct(s: Game, part: string[], named: readonly number[] = []): { ok: boolean; note: string } {
  const me = s.human;
  if (!me) return { ok: false, note: 'There is no player.' };
  if (part[1] === 'sea') return seaAct(s, part, named);
  if (part[1] === 'join') return joinAct(s, part, named);
  if (part[1] === 'relief') return reliefAct(s, part, named);
  if (part[1] === 'bridge') return bridgeAct(s, part);
  if (part[1] === 'step') return stepAct(s, planReserves(s, undefined, named));
  if (part[1] === 'fed') return fedAct(s, part);
  if (part[1] === 'send') return sent(s, planReserves(s, undefined, named), part[2] === undefined ? -1 : Number(part[2]));
  if (part[1] === 'keep') {
    const on = part[2] === '1';
    if (!on) { delete s.flags[`sendk:${me}`]; return { ok: true, note: 'Corps in the rear wait until you send them.' }; }
    s.flags[`sendk:${me}`] = 1;
    const waits = eveWaits(s), now = waits ? { ok: true, note: waits } : sent(s, monthPlan(s, named), -1);
    return { ok: true, note: `From now on the corps that wait in the rear go up as each month opens.${now.ok ? ` ${now.note}` : ''}` };
  }
  if (part[1] === 'hold') return holdOn() ? keepHolding(s, part[2] === '1') : { ok: false, note: 'That order cannot be given now.' };
  if (part[1] === 'stop') {
    const to = Number(part[2]), cs = s.corps.filter((c) => !c.dead && c.nat === me && marchOf(s, c) === to), n = cs.length;
    if (!n || !s.regions[to]) return { ok: false, note: 'Nobody is on the road there.' };
    forgetMarch(s, cs.map((c) => c.id));
    return { ok: true, note: `${corpsN(n)} on the road to ${at(s, to)} ${n === 1 ? 'stops' : 'stop'} at ${places(s, cs.map((c) => c.reg))} and ${n === 1 ? 'waits' : 'wait'} for your orders.` };
  }
  if (part[1] === 'new') {
    const to: NewTo = part[2] === 'home' ? { to: 'home' } : part[2] === 'front' ? { to: 'front' } : { to: 'place', region: Number(part[2]) };
    const ok = setNewCorpsTo(s, to);
    return { ok, note: !ok ? 'New corps can only be sent to ground of your own side.' : to.to === 'home' ? 'New corps stay where they form and wait for your orders.' : to.to === 'front' ? 'New corps go to the thinnest front from now on.' : `New corps go to ${at(s, to.region)} from now on.` };
  }
  return { ok: false, note: '' };
}

/**
 * The row of the chief's list: corps that wait in the rear with room at the front, or, where that is full, just behind it
 * (those that stand there already are not counted). Null under ROW_FROM of them, or of those a press would find a place
 * for (25 December 2026: "the border has room, first of all at Dobruja" of three corps at Rouen, too far off to be sent,
 * and a page without a button), and for a country at peace. Where they go up by themselves (sendKept) it stands only for
 * the small corps he could join.
 */
export function movesRow(s: Game, now: Reserves | null, named: readonly number[] = []): { k: string; t: string; tip: string; cls: string; n: number; said: string; late?: boolean; chore?: 2 } | null {
  if (!now || !s.human || !s.nations[s.human].atWar.length) return null;
  // (moves-join.ts: small corps that fill the front, and the places it would have with them joined.)
  const joined = opens(planJoins(s, now)), kept = sendKept(s), all = now.waiting.length;
  if (all < ROW_FROM || (!now.border.length && (kept ? 0 : now.places + now.close) + joined < ROW_FROM)) return null;
  const plan = planReserves(s, undefined, named)!, front = kept ? 0 : sum(plan.goals), close = kept ? 0 : sum(plan.close), next = kept ? 0 : sum(plan.border), n = all - (front ? 0 : now.ready) - plan.there.length;
  if (Math.min(n, front + close + next + joined) < ROW_FROM) return null;
  const bare = now.room.filter((f) => f.coast).map((f) => at(s, f.region)), seat = now.room.find((f) => f.seat), full = front + next + joined < ROW_FROM;
  const first = kept ? [] : plan.goals.filter((x) => !x.front.coast && !x.front.seat).slice(0, 3).map((x) => at(s, x.front.region));
  const small = joined ? ` Its small corps, joined into bigger ones, would open ${joined === 1 ? 'one place' : `${joined} places`} there.` : '';
  const room = kept ? `Those that find a place go up by themselves.${small}` : !first.length ? `The front is full${close || (!joined && !seat && !next) ? ', but there is room just behind it, a month from the next battle' : ''}.${small}` : now.eve ? `You have no front by land, but the border has room${front < n ? ` for ${front} of them` : ''}, first of all at ${listed(first)}.`
    : `The front has room${front < n ? ` for ${front} of them` : ''}, first of all at ${listed(first)}${close ? ', and there is room just behind it' : ''}.`;
  const edge = next ? ` The border with ${borderOf(s, now.border)}, which your campaign asks you to fight, has room${next < n ? ` for ${next === 1 ? 'one' : next} of them` : ''}, first of all at ${listed(plan.border.slice(0, 3).map((x) => at(s, x.front.region)))}.` : '';
  const held = seat ? ` ${at(s, seat.region)}, where your government sits, has too few troops to throw a landing back.` : '';
  const shore = bare.length ? ` The coast watch has named ${listed(bare)}, where nobody stands.` : '';
  return {
    k: 'page:moves', t: `${n} CORPS WAIT IN THE REAR`, cls: 'rear', n, said: `${n} corps wait in the rear (MOVE THE ARMY)`, ...(n < ROW_MANY || full ? { late: true } : { chore: 2 as const }),
    tip: `${n} corps stand behind the front with no order: ${places(s, now.waiting.map((c) => c.reg))}. ${room}${edge}${held}${shore} Open MOVE THE ARMY to ${kept ? 'join them at one press' : 'see who would go where and send them at one press'}.${holdOn() ? ' A corps you keep back on purpose stops counting once it is told HOLD THIS LINE.' : ''}`,
  };
}
