// MOVE THE ARMY, the way to an enemy overseas (release 2, behind the switch wayover; src/campaign/wayover.ts). For a great
// enemy his army cannot march to: the crossing his staff would take to get at it, who would go, what holds the beach and
// what still bars the way, with one press that names it as his plan and orders the corps to the quay. The landing is
// always his own order: this section prepares it. The page is drawn by C++ that knows none of this.

import { ARSENAL, liftView } from '../../../src/campaign/arsenal';
import { byHand } from '../../../src/campaign/depth';
import { BUDGET } from '../../../src/campaign/economy';
import { fieldRepairCost, fieldRepairing, whyNotFieldRepair } from '../../../src/campaign/fieldstate';
import { monthsUnfed, placeName, theName } from '../../../src/campaign/game';
import { landReady } from '../../../src/campaign/goodshores';
import { shoreAt } from './moves-shores';
import { marchOf } from '../../../src/campaign/marches';
import { liftLeft, plannedCrossing } from '../../../src/campaign/navy';
import { inWords } from '../../../src/campaign/rifles';
import { setShipsNext, shipsNext } from '../../../src/campaign/shipsnext';
import { ghostsOf } from '../../../src/campaign/spyreport';
import { arsenalOffers, orderArsenal, orderFieldRepair } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { forecastLine, weatherOn, zoneOfRegion } from '../../../src/campaign/weather';
import { turnToDate } from '../../../src/core/ticket';
import { ENOUGH, dropWay, sendSecond, shipsKept, standing, starves, takeWay, wayReady, waysOver, type SecondWave, type WayOver } from '../../../src/campaign/wayover';
import { WAYOVER, wayOverOn } from '../../../src/campaign/wayoverrule';
import { freedFrom, sendFreed, type Freed } from '../../../src/campaign/waywaits';
import { NOT_UP, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

export interface WayHalf { top: PageButton[]; sections: RoomPage['sections']; head: string; /** The beaches off which his admirals will keep a fleet for its crossings; none where he runs the navy himself. */ beaches: number[] }
const NONE: WayHalf = { top: [], sections: [], head: '', beaches: [] };

/** Shares of the men caught at sea under this are "safe" in words; from DEAR on the line is a warning. */
const SAFE = 0.01, DEAR = 0.1;

const at = (s: Game, id: number): string => placeName(s.regions[id].name);
const corpsN = (n: number): string => `${n === 1 ? 'one' : inWords(n)} corps`;
const count = (n: number, one: string, many = `${one}s`): string => `${n === 1 ? 'one' : inWords(n)} ${n === 1 ? one : many}`;
const pct = (x: number): number => Math.min(99, Math.max(1, Math.round(x * 100)));
const aboutMonths = (n: number): string => (n <= 1 ? 'about a month' : `about ${inWords(n)} months`);
const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);

/** Why this crossing: the shore and where it leads, the harbour and how far it is by sea. */
function where(s: Game, w: WayOver): string {
  const foe = s.nations[w.foe], cap = at(s, foe.capital), q = s.regions[w.quay], me = s.human!;
  const whose = q.ctrl === me ? 'your harbour' : `the harbour ${s.nations[q.ctrl]?.name ?? 'an ally'} lends you`;
  const seas = `${count(w.path.length, 'sea')} from ${at(s, w.quay)}, ${whose}`;
  // (America of July 1945: its plan of the spring still led by Aomori, "from there those shores are zero seas off", with Hokkaido its own and the road from Aomori cut.)
  if (w.past) return `${at(s, w.beach)} is no step on the way any longer: no road leads from there to ${cap} today, and other harbours of your side have ${theName(foe)}'s home shores in reach. It is ${seas}.`;
  if (w.kind === 'step') return `No harbour of your side has ${theName(foe)}'s home shores in reach. The nearest step is ${at(s, w.beach)}, ${seas}: from there those shores are ${count(w.hops, 'sea')} off.`;
  return w.hops === 0 ? `${at(s, w.beach)} is ${theName(foe)}'s capital, ${seas}.`
    : `From ${at(s, w.beach)} a road leads to ${cap}, ${count(w.hops, 'march', 'marches')} on. It is ${seas}${w.planned ? '' : ', and the crossing your ships can make most safely'}.`;
}

/** Where the beach has no harbour: how long the men last there, and the harbour next door that would feed them; '' where they are fed. */
function harbour(s: Game, w: WayOver): string {
  const d = w.dry;
  if (!d || !w.force.length) return '';
  const lives = `There is no harbour at ${at(s, w.beach)}, so ${w.force.length === 1 ? 'this corps' : 'these corps'} would live on what they carry for ${aboutMonths(monthsUnfed())}`, next = d.next < 0 ? '' : at(s, d.next);
  if (!next) return `${lives} and then lay down their arms: none lies beside it.`;
  if (d.chance === null) return `${lives}. By then they must take ${next} next door, and you cannot see who holds it.`;
  return `${lives}. By then they must take ${next} next door, and your staff ${d.chance < 0.05 ? 'gives them no chance of it' : d.chance >= 0.95 ? 'is all but sure they would' : `gives them a chance of about ${pct(d.chance)}%`}.`;
}

/** What his staff expects of a force that would not hold what it takes. */
const THROWN = 'to be thrown back into the sea within three months';
/** Who holds the beach, as far as he can see, and what his staff gives a landing by this force. */
function beach(s: Game, w: WayOver): { text: string; tone: string } {
  const b = at(s, w.beach);
  if (!w.seen) return { text: `You cannot see who holds ${b}. Aircraft based near it or agents would show you before you sail.`, tone: 'amber' };
  // (The whole campaigns' second night, 26 December 2026: Canada's three corps for Jutland stood in the West Country under
  // YOUR LANDING IS TOO WEAK and "You can see nobody at Jutland", and LAND 3 CORPS NOW beside it said no more. What the
  // staff expects of the months after an empty beach is said as it is of a held one.)
  if (!w.foes) return { text: `You can see nobody at ${b}.${w.after === 'even' ? ' This force would get ashore, and what comes after could go either way.' : w.after === 'lost' ? ` This force would get ashore, and your staff expects it ${THROWN}${w.second ? ' if it lands alone' : w.hold ? `. ${stay(w.hold)}` : ''}.` : ''}`, tone: w.after === 'lost' && !w.second ? 'amber' : '' };
  const holds = `${upFirst(corpsN(w.foes))} ${w.foes === 1 ? 'holds' : 'hold'} ${b}, about ${count(Math.max(1, Math.round(w.weight)), 'division')}.`;
  const odds = w.chance === null || !w.force.length ? '' : w.chance >= 0.95 ? ' This force would all but certainly get ashore' : w.chance < 0.05 ? ' This force would have no chance against them' : ` Your staff gives this force a chance of about ${pct(w.chance)}% of getting ashore`;
  // (The odds of a sure thing have the force for their subject, the others his staff: whose view the rest is, is said again.)
  const it = w.chance !== null && w.chance >= 0.95 ? 'and your staff expects it' : 'and expects it';
  const then = w.after === 'holds' ? `, ${it} to hold what it takes.` : w.after === 'even' ? ', and what comes after could go either way.' : w.after === 'lost' ? `, ${it} ${THROWN}${w.second ? ' if it lands alone' : w.hold ? `. ${stay(w.hold)}` : ''}.` : '.';
  return { text: `${holds}${odds}${odds ? then : ''}`, tone: (w.chance ?? 1) < WAYOVER.win || (w.after === 'lost' && !w.second) ? 'amber' : '' };
}

/** What it would take to stay, where the force would not. */
const stay = (h: NonNullable<WayOver['hold']>): string => `It would have ${count(h.has, 'division')} there by then, and about ${inWords(h.need)} would be needed to stay`;

/** (The second night of whole campaigns, 26 December 2026.) The landing is ready and every ship he has went with other corps this month: they stay in port for it as the next month opens (wayover.ts shipsKept). '' with a ship left, and for a landing that is not ready. */
const shipsGone = (s: Game, w: WayOver): string => (wayReady(s, w) && liftLeft(s, s.human!) <= 0 ? 'Your ships have all sailed this month. Next month they stay in port for this landing, and corps on their way overseas wait for the ship after it.' : '');

/** Who would go and where they stand. */
function force(s: Game, w: WayOver): string {
  const { there, coming, rest } = standing(s, w), all = [...there, ...coming, ...rest], q = at(s, w.quay);
  if (!all.length) return `No corps of yours that is free could be at ${q} within ${aboutMonths(WAYOVER.gather).replace('about ', '')}.`;
  const stands = there.length === all.length ? ` ${all.length === 1 ? 'It stands' : 'All stand'} at ${q}.`
    : ` ${there.length ? `${upFirst(corpsN(there.length))} ${there.length === 1 ? 'stands' : 'stand'} at ${q}` : `None is at ${q} yet`}${coming.length ? `, ${coming.length === 1 ? 'one is' : `${inWords(coming.length)} are`} on the way` : ''}${rest.length ? `; ${rest.length === all.length ? 'they' : 'the rest'} could be there in ${aboutMonths(w.months)}` : ''}.`;
  return `${upFirst(corpsN(all.length))} would go: ${listed(all.map((c) => c.name))}.${stands} ${w.lift > 0 ? `Your ships carry ${corpsN(w.lift)} a month.${w.planned && there.length && (there.length >= ENOUGH || !coming.length) && liftLeft(s, s.human!) <= 0 ? ' All of them have sailed this month.' : ''}` : 'You have no troopships: build them at a shipyard first.'}`;
}

/** The corps of the second wave no order has yet sent to its quay. */
const unsent = (s: Game, x: SecondWave): WayOver['force'] => x.force.filter((c) => !c.c.dead && c.c.reg !== x.quay && marchOf(s, c.c) !== x.quay);
/** The second wave that makes the landing one his staff would make: who, from where, onto which shore, and what it expects then. */
function wave(s: Game, w: WayOver): string {
  const x = w.second!, rest = unsent(s, x), there = x.force.filter((c) => c.c.reg === x.quay).length, n = x.force.length;
  const stands = !rest.length ? (there === n ? ` stand at ${at(s, x.quay)}` : ` are on their way to ${at(s, x.quay)}`) : ` could be at ${at(s, x.quay)} in ${aboutMonths(x.months)}`;
  return `A second wave would carry it: ${corpsN(n)} more${stands}, to land at ${at(s, x.beach)}, beside the first, the month after.${s.regions[x.beach].port && !s.regions[w.beach].port ? ` The harbour there feeds both: there is none at ${at(s, w.beach)}.` : ''} With both ashore your staff ${x.after === 'holds' ? 'expects to hold the ground' : 'calls it an even thing'}.`;
}

/** How many aircraft the fields near enough to a beach will serve: those open to him, those being mended and the levels being built there. */
function roomNear(s: Game, w: WayOver): number {
  const queue = s.nations[s.human!].queue;
  return (w.sky?.fields ?? []).reduce((n, f) => n + (f.state === 'open' || fieldRepairing(s, f.at) !== undefined ? f.holds : 0) + ARSENAL.works.field.holds * queue.filter((b) => b.what === 'work' && b.item === 'field' && b.region === f.at).length, 0);
}
/** The fighters he has that fly from the land. */
const fighters = (s: Game): number => s.airFleets.reduce((n, f) => n + (f.nat === s.human && f.kind === 'ftr' && f.ship === undefined ? f.ftr : 0), 0);

/** Where the enemy's fighters bar the crossing: what keeps his own from winning that sky, and the month in which none is needed. A line of its own; '' for none. */
function skyWords(s: Game, w: WayOver): string {
  const x = w.sky;
  if (!x || w.barred !== 'sky') return '';
  const shut = x.fields.find((f) => f.state === 'shut' && fieldRepairing(s, f.at) === undefined), bare = x.fields.find((f) => f.state === 'none'), room = roomNear(s, w), open = x.fields.some((f) => f.state === 'open');
  const how = !x.fields.length ? `No ground of yours is near enough for your fighters${x.decks ? `, so only a carrier fleet can win that sky${w.planned && !byHand(s, s.human!, 'navy') ? ': your admirals bring yours up' : ''}` : ''}.`
    : !open ? (room > 0 ? 'The first airfield near enough for your fighters is being made ready.' : `No airfield near enough for your fighters is open${shut ? `: the runway at ${at(s, shut.at)} is cratered` : bare ? `, and ${at(s, bare.at)} could take one` : ''}.`)
    : room < x.need ? 'The airfields near enough serve too few of your fighters to win that sky.' : fighters(s) < x.need ? 'You have too few fighters to win that sky.' : '';
  // (The forecast names a closed sky only where there is a chance of one.)
  const next = weatherOn(s) ? forecastLine(s, zoneOfRegion(s, w.beach)).replace(/\.$/, '') : '';
  return [how, /closed/.test(next) ? `In a month of closed sky theirs stay down and a landing can sail (${next}).` : ''].filter(Boolean).join(' ');
}

/** The sea and the sky today. */
function crossing(s: Game, w: WayOver): { text: string; tone: string } {
  const lost = w.risk >= SAFE ? ` As things stand about ${Math.round(w.risk * 100)}% of the men would be caught at sea.` : '';
  // (Where the sea itself is the trouble: whether his fleets together could clear it.)
  const navy = w.barred === 'sea' || w.risk >= WAYOVER.risk ? (w.clear ? ' Your fleets together outweigh what you know of the enemy on the way.' : ' You know of more enemy ships on the way than your fleets could drive off.') : '';
  if (w.waits) return { text: `${w.bar} Until it opens your fleets keep off the crossing, where enemy bombers would only sink ships${w.clear ? '. That month they clear it' : ''}.${w.clear ? '' : navy}`, tone: 'amber' };
  if (w.barred) return { text: `${w.bar ?? 'The crossing is barred today.'}${lost}${navy}`, tone: 'amber' };
  if (w.sky?.closed) return { text: `The crossing is open this month because the sky over ${at(s, w.beach)} is closed: ${s.nations[s.regions[w.beach].ctrl].adj} fighters stay down. Under an open sky they would bar it.${lost}${navy}`, tone: 'amber' };
  if (navy) return { text: `The crossing is open today, but dear.${lost}${navy}`, tone: 'amber' };
  return { text: w.risk >= SAFE ? `The crossing is open today.${lost}` : 'The crossing is open and safe today.', tone: w.risk >= DEAR ? 'amber' : 'muted' };
}

/** What his admirals and his air staff do for a named crossing, or what is left to him where he keeps those desks. */
function desks(s: Game, planned: boolean): string {
  const me = s.human!, navy = !byHand(s, me, 'navy'), air = !byHand(s, me, 'air');
  const theirs = [...(navy ? ['your admirals keep a fleet off the beach and clear the sea on the way'] : []), ...(air ? ['your air staff fights for the sky over it'] : [])];
  const his = [...(navy ? [] : ['to put a fleet off the beach']), ...(air ? [] : ['to win the sky over it'])];
  return `${theirs.length ? `${planned ? 'While it is your plan' : 'Once it is your plan'}, ${theirs.join(' and ')}.` : ''}${his.length ? `${theirs.length ? ' ' : ''}You run ${navy ? 'your air force' : air ? 'your navy' : 'your navy and your air force'} yourself: it is for you ${his.join(' and ')}.` : ''}`;
}

const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
/** The fighter wings one press orders for a crossing whose sky the enemy holds, and no more than twice that on order at a time. */
const WINGS = 4;
/** How many of one order (a troopship, a fighter wing) his treasury pays for and can be placed now, up to `want`: with the price of them together. */
function payable(s: Game, key: string, want: number): { n: number; cost: number; months: number } | null {
  const me = s.nations[s.human!], o = want > 0 ? arsenalOffers(s, -1).find((x) => x.key === key) : undefined;
  if (!o || o.why || o.cost <= 0) return null;
  const n = Math.min(want, Math.floor((me.pp + 1e-9) / o.cost));
  return n > 0 ? { n, cost: n * o.cost, months: o.months } : null;
}
/**
 * The airfield his fighters are short of near the beach (the same playtest: a Soviet Union of 1952 with 17,432 fighters
 * and 1,098,755 in the treasury had none in reach of Cornwall for four years): the nearest cratered runway to mend, or a
 * field strip on the nearest ground of his own that can take one, until the fields serve what wins that sky.
 */
function field(s: Game, w: WayOver): { at: number; act: string; label: string; tip: string } | null {
  if (!w.sky || !w.sky.fields.length || roomNear(s, w) >= w.sky.need) return null;
  const me = s.nations[s.human!], reach = `Fighters based there reach the sky over ${at(s, w.beach)}.`;
  for (const f of w.sky.fields) {
    const name = s.regions[f.at].name.toUpperCase();
    if (s.regions[f.at].ctrl !== me.id) continue;
    if (f.state === 'shut') {
      if (whyNotFieldRepair(s, me.id, f.at) !== null) continue;
      const cost = fieldRepairCost(s, f.at);
      return { at: f.at, act: `moves:way:field:${f.at}`, label: `REPAIR THE RUNWAY AT ${name}`, tip: `${money(cost)}, open next month. ${reach}` };
    }
    const o = strip(s, f.at);
    if (o) return { at: f.at, act: `moves:way:field:${f.at}`, label: `${f.holds > 0 ? 'ENLARGE THE' : 'BUILD AN'} AIRFIELD AT ${name}`, tip: `${money(o.cost)}, ready in ${aboutMonths(o.months)}, for ${ARSENAL.works.field.holds} aircraft${f.holds > 0 ? ' more' : ''}. ${reach}` };
  }
  return null;
}
/** The order that gives this ground a field for fighters, or the next level of one, where he can pay for it now. */
const strip = (s: Game, region: number): ReturnType<typeof arsenalOffers>[number] | undefined =>
  arsenalOffers(s, region).find((o) => (o.key === 'work:strip' || o.key === 'work:field') && !o.why && o.cost > 0 && o.cost <= s.nations[s.human!].pp + 1e-9);

/**
 * What money can still do for a crossing named as his plan (the late wars' playtest of 26 December 2026: a Soviet Union
 * with 525,885 in the treasury and "Your ships carry one corps a month" under its way to London for two years; four
 * troopships cost it 4,760): troopships until his ships carry a landing force in a month, an airfield near enough for his
 * fighters where the sky bars it, and fighters where all he has would not win it.
 */
function wants(s: Game, w: WayOver): { key: string; act: string; label: string; tip: string }[] {
  const me = s.human!, out: { key: string; act: string; label: string; tip: string }[] = [];
  if (!w.planned) return out;
  const v = liftView(s, me), want = WAYOVER.force * (w.second ? 2 : 1), short = Math.min(v.room, want - v.lift - v.building.length), t = payable(s, 'ship:tp', short);
  if (t) out.push({
    key: 'ship:tp', act: `moves:way:ships:${t.n}`, label: `ORDER TROOPSHIPS FOR ${t.n} MORE CORPS`,
    tip: `${money(t.cost)}, ready in ${aboutMonths(t.months)}. Your ships carry ${v.lift > 0 ? `${corpsN(v.lift)} a month` : 'nobody'} today${v.building.length ? `, and ${v.building.length === 1 ? 'one more is' : `${inWords(v.building.length)} more are`} on the slips` : ''}: a landing force is ${inWords(WAYOVER.force)}${w.second ? `, and with ships for ${inWords(want)} both waves sail in one month` : ''}.`,
  });
  const coming = s.nations[me].queue.filter((b) => b.what === 'air' && b.item === 'ftr').length, f = w.sky?.fields.length && fighters(s) < w.sky.need && coming < 2 * WINGS ? payable(s, 'air:ftr', WINGS) : null;
  const x = field(s, w);
  if (x) out.push({ key: 'work:field', act: x.act, label: x.label, tip: x.tip });
  if (f) out.push({
    key: 'air:ftr', act: `moves:way:wings:${f.n}`, label: `ORDER ${f.n} FIGHTER ${f.n === 1 ? 'WING' : 'WINGS'}`,
    tip: `${money(f.cost)}, ready in ${aboutMonths(f.months)}. The enemy's fighters hold the sky over ${at(s, w.beach)}, and no landing sails under them.${coming ? ` ${upFirst(count(coming, 'wing'))} ${coming === 1 ? 'is' : 'are'} on order already.` : ''}`,
  });
  return out;
}

/** How many troopships more would carry his landing force, both waves of it, in one month. */
const shortOf = (s: Game, w: WayOver): number => { const v = liftView(s, s.human!); return Math.min(v.room, WAYOVER.force * (w.second ? 2 : 1) - v.lift - v.building.length); };

/**
 * The troopships his plan is short of where his purse holds less than one costs: the press stands on the page and says
 * so. (The second night of whole campaigns, 26 December 2026: America, June 1943, 40 corps at home, ships for three a
 * month, all its money in new corps, and not a word on troopships on the page of its landing.)
 */
function tooDear(s: Game, w: WayOver): string {
  const v = liftView(s, s.human!), short = shortOf(s, w), pp = s.nations[s.human!].pp;
  const o = short > 0 ? arsenalOffers(s, -1).find((x) => x.key === 'ship:tp') : undefined;
  return o?.poor ? `Troopships for one more corps a month cost ${money(o.cost)}, and your treasury holds ${money(Math.max(0, pp))} today. Your ships carry ${v.lift > 0 ? `${corpsN(v.lift)} a month` : 'nobody'}.` : '';
}

/** What a named crossing could use of his money, in a sentence; '' for nothing he can pay for now. */
function couldUse(s: Game, w: WayOver): string {
  const all = wants(s, w);
  return all.length ? ` Your crossing to ${at(s, w.beach)} could use ${listed(all.map((x) => (x.key === 'ship:tp' ? 'troopships' : x.key === 'work:field' ? 'an airfield near it' : 'fighters')))} (MOVE THE ARMY).` : '';
}

/**
 * What to do about a landing his staff would not take: the shore it would take instead, or else what would change its mind.
 * (The second night of whole campaigns, 26 December 2026: America's five corps stood in Wales for ten months under YOUR
 * LANDING IS TOO WEAK, and nothing said what would make it strong enough.)
 */
function instead(s: Game, w: WayOver): string {
  const b = w.better, q = at(s, w.quay);
  if (b) return `Your staff would rather land at ${at(s, b.beach)}${b.quay === w.quay ? '' : `, from ${at(s, b.quay)}`}.`;
  const all = w.lift < w.force.length ? `ships enough to carry all ${inWords(w.force.length)} at once, ` : '';
  const next = !all ? '' : shipsNext(s) ? ' Your staff orders the ships as the money comes in.' : tooDear(s, w) ? ' Your treasury is empty as each month opens: MOVE THE ARMY has a button that puts the ships first.' : '';
  return `Your staff sees no better shore this month. What would change that: ${all}more corps at ${q} or stronger ones, or an enemy busy elsewhere.${next}`;
}

/** For the list's row on idle money: what his own plan for an enemy overseas could use of it; '' without one. */
export function wayMoney(s: Game): string {
  if (!wayOverOn(s) || !s.human) return '';
  const w = waysOver(s).find((x) => x.planned);
  return w ? couldUse(s, w) : '';
}

/** "Languedoc, Poitou and one place more": where the corps of a landing that cannot sail are wanted, the most of them first. */
function wantedAt(s: Game, f: Freed): string {
  const all = [...f.land, ...f.sea].sort((a, b) => b.send.length - a.send.length), more = all.length - 3;
  return listed([...all.slice(0, more === 1 ? 4 : 3).map((x) => at(s, x.front.region)), ...(more > 1 ? [`${inWords(more)} places more`] : [])]);
}

function wayRow(s: Game, up: boolean, w: WayOver): PageRow {
  const foe = s.nations[w.foe], b = beach(s, w), sea = crossing(s, w), sky = skyWords(s, w), { there, rest } = standing(s, w), q = at(s, w.quay), n = rest.length;
  const dry = harbour(s, w);
  const plan = w.planned ? `This crossing is your plan. ${desks(s, true)}${shipsNext(s) ? ` Troopships for ${corpsN(shipsNext(s))} more are ordered as the money comes in.` : ''}` : desks(s, false);
  // (America of July 1945: five corps were to come from Alaska in a month or two for the beach that four from Hokkaido could take this month, three rows below.)
  const now = shoreAt(s, w.beach), near = now && now.from !== w.quay && there.length < now.corps.length ? `Sooner than that: ${corpsN(now.corps.length)} could land there this month from ${at(s, now.from)}. Their row stands under SHORES YOU COULD LAND ON.` : '';
  const buttons: PageButton[] = [];
  if (!w.planned) buttons.push({ label: 'MAKE THIS THE PLAN', act: `moves:way:${w.quay}.${w.beach}`, ok: up, tip: up ? `Names this crossing as your plan${n ? ` and orders ${n === 1 ? 'the corps' : `the ${inWords(n)} corps`} to ${q}` : ''}. Nobody lands yet: the landing stays your own order, given from ${q} when you are ready.` : NOT_UP });
  else {
    // (The late wars' playtest of 26 December 2026: five corps stood at the quay under a won sky for three months, and
    // nothing on the page sailed them. The order is the one a landing on the map gives, moves-shores.ts, landNow.)
    const go = there.length && !w.barred ? landReady(s, w.quay, w.beach, ghostsOf(s, s.human)) : null;
    if (go) buttons.push({
      label: `LAND ${go.corps.length} CORPS NOW`, act: `strike:l${w.quay}.${w.beach}`, ok: up,
      tip: up ? `Sends ${go.corps.length === 1 ? 'this corps' : `these ${inWords(go.corps.length)} corps`} over the sea to ${at(s, w.beach)} now: ${listed(s.corps.filter((c) => !c.dead && go.corps.includes(c.id)).map((c) => c.name))}. ${!w.seen ? `You cannot see who holds ${at(s, w.beach)}, so nobody can give you the odds.` : go.foes ? `The fight for the beach is decided at once: a chance of about ${pct(go.chance)}%.` : 'You can see nobody there today.'}${w.after === 'lost' ? ` Your staff expects ${go.corps.length === 1 ? 'it' : 'them'} ${THROWN}${w.second ? ' unless a second wave follows' : ''}.` : ''}` : NOT_UP,
    });
    // (America, December 1942: "THE LANDING AT RENNES IS READY", and no button beside it, for no ship was left.)
    const gone = go ? '' : shipsGone(s, w);
    if (gone) buttons.push({ label: `LAND ${there.length} CORPS NOW`, act: `strike:l${w.quay}.${w.beach}`, ok: false, tip: up ? gone : NOT_UP });
    if (w.better) buttons.push({ label: `PLAN FOR ${s.regions[w.better.beach].name.toUpperCase()} INSTEAD`, act: `moves:way:${w.better.quay}.${w.better.beach}`, ok: up, tip: up ? `Your staff would rather land at ${at(s, w.better.beach)}, from ${at(s, w.better.quay)}${w.better.chance === null ? '' : `: a chance of about ${pct(w.better.chance)}% of getting ashore, against ${pct(w.chance ?? 0)}% here`}. The press names it as your plan and sends the corps there.` : NOT_UP });
    if (n) buttons.push({ label: `SEND ${n} MORE CORPS`, act: `moves:way:${w.quay}.${w.beach}`, ok: up, tip: up ? `Orders ${n === 1 ? 'the corps' : `the ${inWords(n)} corps`} of the force that ${n === 1 ? 'has' : 'have'} no order yet to ${q}.` : NOT_UP });
    const more = w.second && !n ? unsent(s, w.second).length : 0;
    if (w.second && more) buttons.push({ label: 'GATHER A SECOND WAVE', act: 'moves:way:second', ok: up, tip: up ? `Orders ${corpsN(more)} to ${at(s, w.second.quay)}, to land at ${at(s, w.second.beach)} the month after the first wave.` : NOT_UP });
    for (const x of wants(s, w)) buttons.push({ label: x.label, act: x.act, ok: up, tip: up ? x.tip : NOT_UP });
    const dear = tooDear(s, w);
    const next = shipsNext(s);
    // (The same night, the next war: the press stood dark for fourteen months, for the money went to new corps as each month opened.)
    if (dear && !next) buttons.push({ label: 'TROOPSHIPS AS THE MONEY COMES IN', act: `moves:way:ships:next:${shortOf(s, w)}`, ok: up, tip: up ? `${dear} The press has your staff order them as each month's money comes in, ${shortOf(s, w) === 1 ? 'the one' : `the ${inWords(shortOf(s, w))}`} your landing force is short of, before anything else you have asked it for.` : NOT_UP });
    if (next) buttons.push({ label: 'NO MORE TROOPSHIPS', act: 'moves:way:noships', ok: up, tip: up ? `Your staff orders troopships for ${corpsN(next)} more as the money comes in, before anything else. The press calls that off; ships on order already are still built.` : NOT_UP });
    // (Britain, December 1939 to June 1941: five corps in Kent for a landing at Bremen that never could sail, and its army in France asking for help.)
    const free = freedFrom(s, w);
    if (free) buttons.push({ label: `SEND ${free.n} CORPS TO FIGHT INSTEAD`, act: 'moves:way:free', ok: up, tip: up ? `Drops this plan and orders ${corpsN(free.n)} from ${q} to where the front wants them now: ${listed([...free.land, ...free.sea].map((x) => `${corpsN(x.send.length)} to ${at(s, x.front.region)}`))}${free.sea.length ? (free.land.length ? ', some of them by ship' : ', by ship') : ''}. You can plan the crossing again in any month.` : NOT_UP });
    buttons.push({ label: 'DROP THE PLAN', act: 'moves:way:drop', ok: up, tip: up ? 'Nothing more is prepared for this crossing. Corps on their way to the quay march on.' : NOT_UP });
  }
  if (there.length) buttons.push({ label: 'PICK UP THE ARMY', act: `goto:army:${w.quay}`, ok: true, tip: `Takes the army at ${q} in hand. Hold the pointer over ${at(s, w.beach)} for the landing's own card, and choose who goes.` });
  buttons.push({ label: 'GO THERE', act: `goto:region:${w.beach}`, ok: true, tip: 'Looks at the beach on the map.' });
  return {
    nat: foe.id, title: `${s.regions[w.quay].name} to ${s.regions[w.beach].name}${w.kind === 'home' && w.hops > 0 ? `  \u00B7  ${count(w.hops, 'march', 'marches')} from ${at(s, foe.capital)}` : w.kind === 'step' && !w.past ? '  \u00B7  a step on the way' : ''}`,
    lines: [where(s, w), ...(near ? [near] : []), b.text, ...(dry ? [dry] : []), ...(w.second ? [wave(s, w)] : []), force(s, w), sea.text, ...(sky ? [sky] : []), ...(plan ? [plan] : [])],
    tones: ['', ...(near ? ['good'] : []), b.tone, ...(dry ? [starves(w.dry) ? 'amber' : ''] : []), ...(w.second ? [''] : []), '', sea.tone, ...(sky ? [''] : []), ...(plan ? [w.planned ? 'good' : 'muted'] : [])],
    buttons,
  };
}

/** Whether the beach lies a march or two from troops of his own: the next wave of a landing already made. */
const beside = (s: Game, w: WayOver): boolean => {
  const mine = (id: number): boolean => s.regions[id].units.some((u) => !u.dead && u.nat === s.human && u.kind !== 'fort');
  return s.regions[w.beach].nb.some((j) => mine(j) || s.regions[j].nb.some(mine));
};

/** What a great enemy overseas puts on MOVE THE ARMY: nothing with the switch off, at peace, or where his army can march to every enemy. */
export function wayHalf(s: Game, up: boolean): WayHalf {
  if (!up || !s.human || !wayOverOn(s)) return NONE;
  const ways = waysOver(s, ghostsOf(s, s.human));
  if (!ways.length) return NONE;
  const sections: RoomPage['sections'] = [];
  let head = '';
  for (const w of ways) {
    const foe = s.nations[w.foe], heading = `THE WAY TO ${theName(foe).toUpperCase()}`;
    if (!w.fair && !w.planned) {
      // (His staff would not take it: said in a line, with no button to set it going.)
      const why = w.risk >= WAYOVER.risk && !w.clear ? `about ${Math.round(w.risk * 100)}% of the men would be caught at sea, and you know of more enemy ships on the way than your fleets could drive off` : w.after === 'lost' ? `the force would be thrown back into the sea within three months${w.hold ? `. ${stay(w.hold)}: free or raise more corps for it first` : ''}` : starves(w.dry) && (w.chance ?? 0) >= WAYOVER.win ? `${harbour(s, w).replace(/\.$/, '')}`.replace(/^There/, 'there') : `${corpsN(w.foes)} hold${w.foes === 1 ? 's' : ''} the beach, and the force would not get ashore`;
      sections.push({ heading, text: `${w.ashore ? `${upFirst(corpsN(w.ashore))} of yours ${w.ashore === 1 ? 'is' : 'are'} ashore already` : `Your army cannot march to ${theName(foe)}`}, and your staff sees no landing it would make today. The nearest is ${at(s, w.beach)} from ${at(s, w.quay)}: ${why}.`, rows: [] });
      continue;
    }
    head ||= w.planned ? `Your landing at ${at(s, w.beach)} is being prepared` : `A way to ${theName(foe)} by sea`;
    sections.push({
      heading,
      text: w.ashore ? `${upFirst(corpsN(w.ashore))} of yours ${w.ashore === 1 ? 'is' : 'are'} ashore already, with the sea at ${w.ashore === 1 ? 'its' : 'their'} back${w.ashore === 1 ? '' : 's'}.${beside(s, w) ? ' A province holds only so many: the next wave lands beside them.' : ''} ${w.planned ? 'This is how your plan stands.' : 'This is the crossing your staff would take.'} The landing itself is always your own order.` : `Your army cannot march to ${theName(foe)}: it must cross the sea. ${w.planned ? 'This is how your plan stands.' : 'This is the crossing your staff would take.'} The landing itself is always your own order.`,
      rows: [wayRow(s, up, w)],
    });
  }
  return { top: [], sections, head, beaches: byHand(s, s.human, 'navy') ? [] : ways.filter((w) => w.fair || w.planned).map((w) => w.beach) };
}

export interface LandingRow { k: string; t: string; tip: string; cls: string; first?: true; said: string }

/** The list draws a row of this many letters. */
const TITLE = 34;

/**
 * The row of the chief's list for the crossing he has made his plan (the playtest of 26 December 2026: America's plan
 * stood nine months, five corps on the quay and nobody seen on the beach, and the list never spoke of it). Ready to
 * sail: it leads the rows with nothing due, and a press takes the army on the quay in hand. Held up by the sky or the
 * sea, short of a second wave or too weak for what stands there: which of them, and who works on it. While fewer than ENOUGH corps stand on the
 * quay and others are still on their way, or the second wave is, there is nothing for him to do and no row, and without a plan nothing is worked
 * out for it. `stood`: the months the list has had a row for it, this one among them. A landing that has waited for WAYOVER.stood of them while
 * a front wants its corps is said to keep them idle: news of its own (`landidle`), that folds like any other after three months.
 */
export function landingRow(s: Game, up: boolean, stood = 0): LandingRow | null {
  if (!up || !s.human || !wayOverOn(s) || !plannedCrossing(s, s.human)) return null;
  const w = waysOver(s, ghostsOf(s, s.human)).find((x) => x.planned);
  if (!w || w.lift <= 0) return null;
  const { there, coming, rest } = standing(s, w), q = at(s, w.quay), to = at(s, w.beach), look = beach(s, w).text, sea = crossing(s, w).text;
  if (!there.length || (coming.length && there.length < ENOUGH)) return null;
  const stand = `${upFirst(corpsN(there.length))} ${there.length === 1 ? 'stands' : 'stand'} at ${q} for your landing at ${to}${coming.length ? `, and ${corpsN(coming.length)} more ${coming.length === 1 ? 'is' : 'are'} on the way` : ''}.`;
  const more = rest.length ? ` ${upFirst(corpsN(rest.length))} of the force ${rest.length === 1 ? 'has' : 'have'} no order yet: MOVE THE ARMY sends ${rest.length === 1 ? 'it' : 'them'} at one press.` : '';
  const page = { k: 'page:moves', cls: 'landing' }, open = 'Open MOVE THE ARMY to see the plan or drop it.';
  const waits = w.barred === 'sky' ? 'SKY' : w.barred || (w.risk >= WAYOVER.risk && !w.clear) ? 'SEA' : '';
  const free = stood >= WAYOVER.stood ? freedFrom(s, w) : null;
  if (free) return {
    ...page, cls: 'landidle', t: `YOUR LANDING KEEPS ${there.length} CORPS IDLE`, said: `your landing at ${to} keeps ${corpsN(there.length)} idle (MOVE THE ARMY)`,
    tip: `Your landing at ${to} has waited for ${inWords(stood)} months with ${corpsN(there.length)} at ${q}, and it still cannot sail. ${waits ? sea : look} Meanwhile ${wantedAt(s, free)} could use ${free.n === there.length ? 'them' : `${inWords(free.n)} of them`}: MOVE THE ARMY drops the plan and sends them there at one press.`,
  };
  const sky = skyWords(s, w), alone = w.second ? unsent(s, w.second).length : 0;
  if (waits) return { ...page, t: `YOUR LANDING WAITS FOR THE ${waits}`, said: `your landing at ${to} waits for the ${waits.toLowerCase()} (MOVE THE ARMY)`, tip: `${stand} ${sea}${sky ? ` ${sky}` : ''}${couldUse(s, w)} ${desks(s, true)}${more} ${open}` };
  // (Thrown back if it lands alone, and there is a second wave to be had: the press that gathers it is on the page.)
  if (w.second && alone) return { ...page, t: 'YOUR LANDING NEEDS A SECOND WAVE', said: `your landing at ${to} needs a second wave (MOVE THE ARMY)`, tip: `${stand} ${look} ${wave(s, w)}${more} Open MOVE THE ARMY to gather it.` };
  if ((w.chance !== null && w.chance < WAYOVER.win) || (w.after === 'lost' && !w.second)) return { ...page, t: 'YOUR LANDING IS TOO WEAK', said: `your landing at ${to} is too weak (MOVE THE ARMY)`, tip: `${stand} ${look} ${instead(s, w)}${couldUse(s, w)}${more} ${open}` };
  if (starves(w.dry)) return { ...page, t: 'YOUR LANDING HAS NO HARBOUR', said: `your landing at ${to} has no harbour (MOVE THE ARMY)`, tip: `${stand} ${harbour(s, w)}${more} ${open}` };
  // (Its second wave is on its way to the quay it lands from: nothing for him to do until it stands there, and the page says how far it is.)
  if (!wayReady(s, w)) return null;
  const gone = shipsGone(s, w);
  if (gone) return { ...page, t: 'YOUR LANDING WAITS FOR SHIPS', said: `your landing at ${to} waits for ships (MOVE THE ARMY)`, tip: `${stand} ${gone}${more} ${open}` };
  const t = `THE LANDING AT ${to.toUpperCase()} IS READY`;
  const dry = harbour(s, w);
  return {
    k: `siege:${w.quay}`, cls: 'landing', first: true, t: t.length <= TITLE ? t : 'YOUR LANDING IS READY', said: `your landing at ${to} is ready`,
    tip: `${stand} ${sea} ${look}${dry ? ` ${dry}` : ''}${w.second ? ` ${wave(s, w)}` : ''}${more} Click to take the army in hand, and hold the pointer over ${to} for the landing's card. The order to sail is yours.`,
  };
}

/** For the section that ships corps elsewhere: that the landing he has named is ready and wants those ships first; '' without one. */
export function landingFirst(s: Game): string {
  const n = shipsKept(s, ghostsOf(s, s.human)), w = n ? waysOver(s, ghostsOf(s, s.human)).find((x) => x.planned) : undefined;
  return w ? ` Your landing at ${at(s, w.beach)} is ready and needs the ships for ${corpsN(n)}: sail it first, or it waits another month.` : '';
}

/** The great enemy whose way stands on the page with a crossing to take; '' for none. */
export function wayStands(s: Game): string {
  const w = s.human && wayOverOn(s) ? waysOver(s, ghostsOf(s, s.human)).find((x) => x.fair || x.planned) : undefined;
  return w ? theName(s.nations[w.foe]) : '';
}

/**
 * The crossing his staff would take and he has not made his plan yet, for the end of the row YOUR ARMY IS FAR FROM THE WAR; '' where
 * there is none. `land`: only one whose shore belongs to one of these countries (an objective that asks for an army there:
 * America of August 1943, whose objective is an army ashore in France or beyond, was shown the way to Japan under it).
 */
export function wayOffer(s: Game, land?: readonly string[]): string {
  if (!s.human || !wayOverOn(s)) return '';
  const ways = waysOver(s, ghostsOf(s, s.human)), w = ways.some((x) => x.planned) ? undefined : ways.find((x) => x.fair && (!land || land.includes(s.regions[x.beach].owner)));
  if (!w) return '';
  // (America, a month after Japan had struck: the staff read of France first, a fifth of the men lost on the way, and the safe crossing to Tokyo stood only on the page.)
  const more = land ? undefined : ways.find((x) => x.fair && x.foe !== w.foe && w.risk - x.risk >= DEAR / 2), also = more ? ` A safer one leads to ${theName(s.nations[more.foe])}: from ${at(s, more.quay)} to ${at(s, more.beach)}.` : '';
  const foe = s.nations[w.foe], on = w.past ? '' : w.kind === 'step' ? ', a step on the way' : w.hops > 0 ? `, ${count(w.hops, 'march', 'marches')} from ${at(s, foe.capital)}` : '', n = w.force.length;
  return `Your staff sees a way to ${theName(foe)} itself: from ${at(s, w.quay)} to ${at(s, w.beach)}${on}.${w.seen ? '' : ` You cannot see yet who holds ${at(s, w.beach)}.`} Open MOVE THE ARMY: MAKE THIS THE PLAN gathers ${corpsN(n)} there at one press.${also}`;
}

/** `moves:way:<quay>.<beach>` (the plan named, the corps sent), `moves:way:second` (the second wave to its quay), `moves:way:ships:<n>` (`next:<n>`: as the money comes in, `moves:way:noships` calls it off), `moves:way:wings:<n>` and `moves:way:field:<region>` (what money can do for it), `moves:way:free` (the plan dropped and its corps sent to a front) and `moves:way:drop`. `placed`: told of each order as it is placed. */
export function wayAct(s: Game, part: string[], placed?: (b: NonNullable<ReturnType<typeof orderArsenal>>, key: string, label: string) => void): { ok: boolean; note: string } {
  if (!wayOverOn(s)) return { ok: false, note: WAYOVER.says.off };
  if (part[2] === 'drop') return dropWay(s);
  if (part[2] === 'free') {
    const w = waysOver(s, ghostsOf(s, s.human)).find((x) => x.planned), q = w ? at(s, w.quay) : '', did = w ? sendFreed(s, w) : null;
    if (!did?.ok) return { ok: false, note: 'No front wants them now.' };
    if (!did.n) return { ok: true, note: `The plan is dropped. Nobody could be sent: ${did.why}` };
    return { ok: true, note: `The plan is dropped. ${upFirst(corpsN(did.n))} ${did.n === 1 ? 'goes' : 'go'} from ${q} to ${listed(did.to.slice(0, 4).map((id) => at(s, id)))}${did.months > 0 ? `, ${did.n === 1 ? 'there' : 'the last there'} in ${aboutMonths(did.months)}` : ''}.` };
  }
  if (part[2] === 'second') return sendSecond(s, ghostsOf(s, s.human));
  if (part[2] === 'field') {
    const r = s.regions[Number(part[3])];
    if (!r) return { ok: false, note: 'That ground is not on the map.' };
    if (orderFieldRepair(s, r.id)) return { ok: true, note: `The runway at ${placeName(r.name)} is being repaired. It opens next month.` };
    const o = strip(s, r.id), b = o ? orderArsenal(s, o.key, r.id) : null;
    if (!o || !b) return { ok: false, note: 'No airfield can be ordered there now.' };
    placed?.(b, o.key, o.label);
    return { ok: true, note: `An airfield at ${placeName(r.name)} ordered. Due ${turnToDate(b.eta).label}.` };
  }
  if (part[2] === 'noships') { setShipsNext(s, 0); return { ok: true, note: 'No more troopships are ordered by themselves.' }; }
  if (part[2] === 'ships' && part[3] === 'next') {
    if (!plannedCrossing(s, s.human!)) return { ok: false, note: 'No crossing is named as your plan.' };
    const n = Math.min(2 * WAYOVER.force, liftView(s, s.human!).room, Math.round(Number(part[4])) || 0);
    if (n < 1) return { ok: false, note: 'Your ships carry the whole force already.' };
    setShipsNext(s, n);
    return { ok: true, note: `Your staff orders troopships for ${corpsN(n)} more as the money comes in, before anything else you have asked it for.` };
  }
  if (part[2] === 'ships' || part[2] === 'wings') {
    const key = part[2] === 'ships' ? 'ship:tp' : 'air:ftr', label = part[2] === 'ships' ? 'Troopships' : 'Fighter wing';
    let n = 0, last = 0;
    for (let i = 0; i < Math.min(WAYOVER.force, Number(part[3]) || 0); i++) {
      const b = orderArsenal(s, key, -1);
      if (!b) break;
      n++; last = Math.max(last, b.eta); placed?.(b, key, label);
    }
    if (!n) return { ok: false, note: arsenalOffers(s, -1).find((o) => o.key === key)?.why ?? 'That cannot be ordered now.' };
    if (part[2] === 'ships') setShipsNext(s, shipsNext(s) - n);
    const when = `Due ${turnToDate(last).label}`;
    return { ok: true, note: part[2] === 'ships' ? `Troopships for ${n === 1 ? 'one more corps' : `${inWords(n)} more corps`} ordered. ${when}.` : `${upFirst(count(n, 'fighter wing'))} ordered. ${when}.` };
  }
  const [quay, to] = (part[2] ?? '').split('.').map(Number);
  if (!s.regions[quay] || !s.regions[to]) return { ok: false, note: 'That crossing is not on the map.' };
  const did = takeWay(s, quay, to, ghostsOf(s, s.human));
  return { ok: did.ok, note: did.note };
}
