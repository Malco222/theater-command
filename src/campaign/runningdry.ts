// The oil and the supplies run down, and the player is told in time (release 2; the campaign playtest of 24 December
// 2026, Japan's war, notes J53, J55 and J63).
//
// In that war the oil fell from 61 to nothing in five months and the supplies from 56 to nothing in twenty-nine, at a
// steady rate, and neither the chief's list nor the alerts ever said so: "The player is never told what an empty depot
// does", and 44,476 lay unspent. This file reads the month's own books (resources.ts `stores`, handed in, never asked
// for a second time) and says for each of the two how near it is to running out, why, what that costs, and what he can
// do about it from the map as it stands. Nothing is written, no dice are thrown and no computer country reads it: only
// the bridge imports this file, for the chief's list, the alerts, and the page a press on the row opens.
import { oilHeld } from './aircampaigns';
import { BARGAINS, bargainRules, goodsOf, heldOf, rowsOf, whyNoBargain } from './bargains';
import { breadBill, runsOf } from './bread';
import { CIVIC, whyNotCivic } from './buildings';
import { buildDoorOn, townsDoor } from './doorwords';
import { allied, atWar, placeName, theName } from './game';
import { burnOf, groundHelps, lately, restingOver } from './groundstaff';
import { laidSince, laidUp } from './laidup';
import { foesFound, fleetToHold, seaHold, wouldOpen } from './lanesea';
import { lookAt, whatIf } from './look';
import { oddsWord } from './seaplan';
import { NAVY, atSea, fleetName, inPassage, numberWord, seaRoutes, shipCount, whyNotEscort } from './navy';
import { prizeTaker } from './prizes';
import { workingFactories } from './rails';
import { RES, fieldOut, fieldOverseas, fieldYield, fleetBurn, laneKey, laneShutSea, lanesTo, navyAllowance, plantRate, shortageWords, type Book, type Good, type Lane, type ResLine, type StoresView } from './resources';
import { seaWhat, seaWhere } from './sea-words';
import { TECH, techOf, whyNotResearch } from './tech';
import { townName } from './towns';
import type { TradeCtx } from './trade';
import type { Fleet, Game, Region } from './types';
import { turnToDate } from '../core/ticket';

/**
 * How a stock stands: 0 there is nothing to say; 1 it lasts a year or less at this rate; 2 it is about to run out;
 * 3 it has run out, or it had and the depots are still next to empty.
 */
export type DryState = 0 | 1 | 2 | 3;

/**
 * The thresholds, in months at the month's own rate, from the rules' own where they have one:
 *   met     under this share of the need the books call the month short (resourcesTick, `standing`, shortageWords);
 *   soon    the rules' own warning goes out from here down (resourcesTick, "Oil for 3 more months");
 *   clear   and it is forgotten only above here, which is also where a staff stops raising tanks for want of fuel
 *           (resources.json `ai.armourAt`) and where the top bar's gauge turns red;
 *   year    twice that: there is still time to build farms or win a field;
 *   yearOff and the plain row is taken away only above here.
 * A state is entered at the first figure of its pair and left at the second, so ships that go out one month and lie in
 * harbour the next do not make a row come and go. `reserve` and `gain` are how an empty stock is left: a month's need
 * in the depots, or a tenth of the need more coming in than goes out.
 */
export const DRY = { met: 0.995, soon: 3, clear: RES.ai.armourAt, year: 2 * RES.ai.armourAt, yearOff: 3 * RES.ai.armourAt, reserve: 1, gain: 0.1 } as const;

/** Whole months the stock lasts at this rate, as the top bar's gauge says it: Infinity when it is steady or growing. */
export const monthsLeft = (b: Book): number => (Number.isFinite(b.months) ? Math.max(0, Math.floor(b.months)) : Infinity);

/**
 * The month whose reckoning leaves the depots empty at this month's rate, as a turn; null while the stock is steady or
 * growing. Each month the stock takes what came in less what went out (resourcesTick), so a stock of 2.3 months of the
 * shortfall covers two reckonings and is gone in the third.
 */
export const dryTurn = (b: Book, turn: number): number | null => (Number.isFinite(b.months) ? turn + Math.max(1, Math.ceil(b.months - 1e-9)) : null);

/**
 * The page's headline for a stock that runs down: how long it lasts, to a tenth of a month, and the month it is gone.
 * (The Pacific playtest of 25 December 2026: "Enough for 2 months at this rate" stood before and after the order that
 * stood five air groups down, "so it seems to do nothing. Name the month the depots run dry." A whole number of months
 * hides a saving of a fifth; the tenth shows it, and the month moves when the saving is a month's worth.) '' for a
 * stock that is steady or growing.
 */
export function dryLasts(b: Book, turn: number): string {
  const at = dryTurn(b, turn);
  if (at === null) return '';
  if (b.months > 24) return 'Enough for years at this rate';
  const d = turnToDate(at), month = d.year === turnToDate(turn).year ? d.label.split(' ')[0] : d.label, said = num(b.months);
  return b.months < 1 ? `The depots do not last past this month: empty in ${month}` : `Enough for ${said} month${said === '1' ? '' : 's'} at this rate: empty in ${month}`;
}

/** How a stock stands this month. `was` is how it stood as this month opened, or the month before where this one is only opening (0 where that is not known). */
export function dryState(b: Book, was: number): DryState {
  if (b.met < DRY.met) return 3;
  if (was >= 3 && b.stock < b.need * DRY.reserve && b.net < b.need * DRY.gain) return 3;
  const left = monthsLeft(b);
  if (left <= DRY.soon || (was >= 2 && left <= DRY.clear)) return 2;
  if (left <= DRY.year || (was >= 1 && left <= DRY.yearOff)) return 1;
  return 0;
}

/** True while the need itself is not met: a month that fell short, and not the empty depots it leaves behind. */
const shortNow = (b: Book): boolean => b.met < DRY.met;

const PAGE: Record<Good, string> = { oil: 'oil', sup: 'supplies' };
/** The page of a stock (Rules/stores-page.ts): a press on its row opens it, and DIPLOMACY has a door to it. */
export const dryPage = (good: Good): string => PAGE[good];
export const DRY_DOOR: Record<Good, string> = { oil: 'OIL', sup: 'SUPPLIES' };

const num = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
const pc = (x: number): string => `${Math.round(x * 100)}%`;
const up = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const list = (xs: string[]): string => (xs.length < 2 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const inMonths = (n: number): string => (n === 1 ? '1 month' : `${n} months`);
/** "only 43%", and a plain "97%" where little is missing. */
export const onlyPc = (x: number): string => `${x < 0.9 ? 'only ' : ''}${pc(x)}`;

/** The row's title: 34 letters at most, as every title of the chief's list. */
export function dryTitle(b: Book, state: DryState): string {
  const oil = b.good === 'oil', left = monthsLeft(b);
  if (state === 3) return shortNow(b) ? (oil ? 'THE OIL HAS RUN OUT' : 'THE SUPPLY DEPOTS ARE EMPTY') : oil ? 'OIL DEPOTS STILL NEARLY EMPTY' : 'SUPPLY DEPOTS STILL NEARLY EMPTY';
  if (state === 2) return `${oil ? 'OIL RUNS' : 'SUPPLIES RUN'} OUT ${left < 1 ? 'THIS MONTH' : `IN ${left} MONTH${left === 1 ? '' : 'S'}`}`;
  return `${oil ? 'OIL' : 'SUPPLIES'} FOR ${left} MORE MONTHS`;
}

/** A line of the books in the middle of a sentence: "the southern oil lane 10.4". */
function lineSaid(l: ResLine, lanes: Lane[]): string {
  const lane = l.lane ? lanes.find((x) => x.id === l.lane) : undefined;
  return `${lane ? lane.name : l.label.charAt(0).toLowerCase() + l.label.slice(1)} ${num(l.amount)}`;
}
/** The largest lines of one side of the books, three at most. */
const largest = (ls: ResLine[], lanes: Lane[]): string => ls.filter((l) => l.amount >= 0.05).sort((a, b) => b.amount - a.amount).slice(0, 3).map((l) => lineSaid(l, lanes)).join(', ');

/**
 * Depots that hold all they can while more comes in than goes out: the rest is not kept (resources.ts, the stock is cut to
 * its cap). (The screens' check, 26 December 2026: "346.4 lies in the supply depots, and the stock is growing", and one
 * line on "The depots hold 346.4".)
 */
export const dryFull = (b: Book): boolean => b.net > 0.05 && b.cap > 0 && b.stock + 0.05 >= b.cap;

/** How the stock stands, in a sentence. */
export function dryStands(b: Book, state: DryState): string {
  const oil = b.good === 'oil', who = oil ? 'the forces need' : 'the country needs', word = oil ? 'oil' : 'supply';
  const flow = `${num(b.made)} a month comes in and ${num(b.need)} goes out`;
  if (state === 3 && shortNow(b)) return `The ${word} depots are empty, and ${onlyPc(b.met)} of what ${who} came in as this month opened: ${flow}.${b.net >= 0 ? ' At that rate the need is met again next month.' : ''}`;
  if (state === 3) return `The need is met again, but only ${num(b.stock)} lies in the depots, less than a month's use: ${flow}. One lane lost, or one more fleet at sea, and it is short again.`;
  const left = monthsLeft(b);
  if (dryFull(b)) return `The ${word} depots are full, with ${num(b.stock)} in them. ${flow}, and what is over cannot be kept.`;
  if (!Number.isFinite(left)) return `${num(b.stock)} lies in the ${word} depots, and the stock is ${b.net > 0.05 ? 'growing' : 'steady'}: ${flow}.`;
  // (The playtest of 25 December 2026: the headline names the month the depots are empty, dryLasts, and "empty in 1
  // month" under "empty in February" in December read as two answers. The whole months they still last are said.)
  return `At this rate the ${word} depots ${left < 1 ? 'do not last past this month' : `last ${left} more month${left === 1 ? '' : 's'}`}: ${num(b.stock)} is left, ${flow}.`;
}

/** What the shortage costs now, or would cost once the depots are empty and only what comes in is there. In the rules' own figures (resources.ts). '' where it would cost nothing. */
export function dryCosts(b: Book): string {
  const now = shortNow(b), met = now ? b.met : b.need > 0 ? Math.max(0, Math.min(1, b.made / b.need)) : 1;
  if (met >= DRY.met) return '';
  const said = felt(now && b.effects.length ? b.effects : shortageWords(b.good, met)).map((x) => x.charAt(0).toLowerCase() + x.slice(1));
  return said.length ? `${now ? 'What it costs you now' : 'Once they are empty'}: ${said.join('; ')}.` : '';
}

/**
 * The effects of a shortage that a figure can show: a line whose every share rounds to "0%" is none. (Played on 25
 * December 2026: with 99% of the supplies met the page read "every corps fights 0% weaker ... income is down 0%", and
 * its row stood in red.)
 */
const felt = (lines: string[]): string[] => lines.filter((x) => { const shares = x.match(/\d+%/g); return !shares || shares.some((p) => p !== '0%'); });
/** True for a month that fell short by so little that no cost of it passes one in a hundred: the row is amber, not red. */
export const slightShort = (b: Book): boolean => shortNow(b) && felt(b.effects.length ? b.effects : shortageWords(b.good, b.met)).every((x) => { const shares = x.match(/\d+%/g); return !!shares && shares.every((p) => Number(p.slice(0, -1)) <= 1); });

// ---- What he can do about it ------------------------------------------------------------------------------------------

/** One thing that would help, from the map as it stands: what it is worth a month where that can be counted, and the place to look at (-1: none). */
export interface DryHelp {
  text: string;
  gain: number;
  /** What it is, in a word or three: the page puts it before the figure, so that its rows can be told apart at a glance ("Up to 43.2 a month" stood over five rows in a row). */
  head?: string;
  region: number;
  /** A loss that nothing he can do brings back: said on the page, where the books show it, and never as advice. */
  gone?: boolean;
  /** Only a peace would bring it: said on the page, after what he can do himself. */
  peace?: boolean;
  /** Where the most of it goes: said after what would bring more in. */
  drain?: boolean;
  /** The fleet that would save the most of what raiders sink on a lane: the page gives it the door to that fleet's page. */
  escort?: { id: number; name: string };
  /** Something to order on the RESEARCH screen: the page gives it a button that opens it. */
  research?: boolean;
  /** An order to the air groups (release 2, groundstaff.ts): the page gives it the button that stands the quiet ones down, or puts those that rest back on patrol. */
  ground?: 'down' | 'up';
  /** With `ground` 'up': the names of the resting groups that had fighting within their reach since last month, where they are some of them and not all: the page gives those a button of their own. */
  near?: string;
  /** The ships at sea: the page shows what bringing them in would save and lists each fleet under it, with its own order (fleetsAtSea). */
  fleets?: true;
  /** A lane that a closed sea stops, where air groups of his that stand down would put aircraft over that sea: the page gives the row the order that puts those back on patrol (groundstaff.ts backOverSea). `names`: those groups. */
  sea?: { z: number; names: string };
  /** The same lane, where a fleet of his in reach is strong enough to open that sea: the page gives the row a door to that fleet's own page. */
  holder?: { id: number; name: string; sea: string };
}

/** How far a field may lie from his ground to be called in reach: provinces by land, and a sea counted as one. */
const REACH = 4;

/**
 * Oilfields he does not hold that lie in reach of his ground and would feed him, the best first: what each would yield
 * in his hands for every step on the way to it. A field on colony ground feeds only the nation whose lane names it
 * (resources.ts fieldOverseas), so one that would fill no tank of his is never named; nor is an ally's.
 */
function fieldsInReach(g: Game, nat: string): { r: Region; gives: number }[] {
  const feeds = (r: Region): boolean => !fieldOverseas(r) || RES.lanes.some((l) => l.to === nat && !!l.fields?.includes(r.name));
  const wanted = g.regions.filter((r) => r.oil && r.ctrl && r.ctrl !== nat && !allied(g, nat, r.ctrl) && feeds(r) && prizeTaker(g, r, 'oil') !== nat);
  if (!wanted.length) return [];
  // From all his ground outward, over land and sea together: a sea's number stands after the provinces'.
  const n = g.regions.length, steps = new Map<number, number>();
  let ring: number[] = [];
  for (const r of g.regions) if (r.ctrl === nat) { steps.set(r.id, 0); ring.push(r.id); }
  for (let d = 1; d <= REACH && ring.length; d++) {
    const next: number[] = [];
    const go = (id: number): void => { if (!steps.has(id)) { steps.set(id, d); next.push(id); } };
    for (const id of ring) {
      if (id < n) { for (const j of g.regions[id].nb) go(j); for (const z of g.regions[id].seas) go(n + z); }
      else { for (const z of g.seas[id - n].adj) go(n + z); for (const j of g.seas[id - n].coast) go(j); }
    }
    ring = next;
  }
  return wanted.filter((r) => steps.has(r.id)).map((r) => ({ r, gives: fieldYield(g, r, nat), at: steps.get(r.id)! }))
    .filter((x) => x.gives >= 0.05).sort((a, b) => b.gives / b.at - a.gives / a.at || a.r.id - b.r.id);
}

/** The place a stopped lane or purchase turns on, where an enemy holds it: the map shows it. */
function laneTurnsOn(g: Game, nat: string, id: string): number {
  const row = RES.lanes.find((l) => l.id === id), deal = RES.deals.find((d) => d.id === id);
  const names = row ? [...(row.held ?? []), ...(row.past ?? []), ...(row.ports ?? []), ...(row.field ? [row.field] : [])] : deal?.field ? [deal.field] : [];
  for (const name of names) { const r = g.byName[name]; if (r && atWar(g, r.ctrl, nat)) return r.id; }
  return -1;
}

/** "the Pacific Carrier Fleet and the Asiatic Fleet of the United States": fleets his side has identified, by their nations. */
function fleetsSaid(g: Game, fs: { name: string; nat: string }[]): string {
  const nats = [...new Set(fs.map((f) => f.nat))];
  return list(nats.map((id) => `${list(fs.filter((f) => f.nat === id).map(fleetName))} of ${theName(g.nations[id])}`));
}

interface SeaShut { text: string; sea?: { z: number; names: string }; holder?: { id: number; name: string; sea: string } }

/**
 * For a lane that a closed sea stops: who closes it, as far as his side has found them, and what would open it. (The
 * Pacific playtest of 25 December 2026: "The Luzon Strait is closed to the ships of Japan." stood with no button, and
 * the cure stood on the same page under another heading.) His air groups that stand down within reach of that sea are
 * named with what putting them back would do and what they then burn, and the row gets that order; a fleet of his in
 * reach that would be offered battle there on its own attack card is named with those odds, and a door to its page,
 * only where every ship that closes the sea is one his side has identified: of ships it has not found, the staff
 * promises nothing. Where the aircraft alone would open it, the fleet with the best odds is still named: that is a
 * battle he may want. Null for a lane no closed sea stops. `oilShort`: his oil need is not met this month.
 * (Played on 25 December 2026: the same order on SUPPLIES put six groups up for the Yellow Sea, "aircraft burn about
 * 2.4 a month more, and the year's scarcest thing gets scarcer". The order names its price in oil.)
 */
function seaShut(g: Game, nat: string, id: string, oilShort: boolean): SeaShut | null {
  const z = laneShutSea(g, id);
  if (z < 0 || !g.seas[z]) return null;
  // (Speed, 26 December 2026: several lanes stop at one sea, and both stocks ask about each.)
  const L = lookAt(g);
  return L ? L.once(`sea shut ${z} ${nat} ${oilShort}`, () => seaShutNow(g, nat, z, oilShort)) : seaShutNow(g, nat, z, oilShort);
}
function seaShutNow(g: Game, nat: string, z: number, oilShort: boolean): SeaShut {
  const h = seaHold(g, z, nat), found = foesFound(g, z, nat), sea = seaWhat(g.seas[z].name);
  const many = found.exact.length !== 1;
  const who = found.exact.length ? `${up(fleetsSaid(g, found.exact))} ${many ? 'hold' : 'holds'} it${found.reported ? ', with more ships reported' : ''}.`
    : found.reported ? 'Enemy ships are reported there, and none is identified yet.'
    : 'Your side has found no enemy ships there: his aircraft from the coast close it, or ships nobody has seen.';
  const rest = restingOver(g, nat, z), names = rest.groups.map((f) => f.name), n = names.length;
  const said = n > 4 ? list([...names.slice(0, 3), `${n - 3} more`]) : list(names);
  const byAir = n > 0 && wouldOpen(h, rest.adds);
  const price = n ? burnOf(g, nat, rest.groups).saved : 0;
  const priceText = price >= 0.05 ? ` Flying again ${n === 1 ? 'it burns' : 'they burn'} about ${num(price)} more oil a month${oilShort ? ', and your oil is short' : ''}.` : '';
  const airText = !n ? '' : byAir
    ? `${said} ${n === 1 ? 'stands' : 'stand'} down within reach of it: back on patrol ${n === 1 ? 'it' : 'they'} should open it.${priceText}`
    : `${said} ${n === 1 ? 'stands' : 'stand'} down within reach of it: back on patrol ${n === 1 ? 'it' : 'they'} would help, and would not be enough alone.${priceText}`;
  // (A fleet is promised only against ships his side has identified.)
  const pick = found.whole ? fleetToHold(g, nat, z, h, rest.adds, !byAir) : null, fleet = pick?.fleet;
  const at = fleet && !atSea(fleet) ? ` at ${fleet.port}` : '';
  const reads = pick?.foe && pick.odds ? `its own page gives it ${oddsWord(pick.odds)} to 1 against ${fleetName(pick.foe)}` : '';
  const fleetText = fleet && byAir ? `${up(fleetName(fleet))}${at} could also fight them there: ${reads}.`
    : fleet ? `${up(fleetName(fleet))}${at} is strong enough to open it on patrol there${n ? ' with them' : ''}${reads ? `: ${reads}, and it will have to fight` : ''}.`
    : byAir ? '' : found.whole ? `None of your fleets that can reach it has the odds to fight the ships there: it opens when the enemy there is less than ${NAVY.closed.ratio === 2 ? 'twice' : `${NAVY.closed.ratio} times`} as strong as your ships and aircraft over it.`
    : `It opens when the enemy there is less than ${NAVY.closed.ratio === 2 ? 'twice' : `${NAVY.closed.ratio} times`} as strong as your ships and aircraft over it.`;
  return {
    text: [who, airText, fleetText].filter(Boolean).join(' '),
    ...(n ? { sea: { z, names: said } } : {}),
    ...(fleet ? { holder: { id: fleet.id, name: fleet.name, sea } } : {}),
  };
}

/** A lane or a purchase that brings less than it could, or null. `whole`: for the page, which also names the fleet that would guard it best; the chief's row, asked at every click, leaves that search out. */
function laneHelp(g: Game, nat: string, l: Lane, good: Good, oilShort: boolean, whole: boolean): DryHelp | null {
  const full = l.full[good], lost = full * (1 - l.flow);
  if (full < 0.05 || lost < 0.3) return null;
  if (l.state === 'cut' || l.state === 'idle') {
    // (A field he holds himself, counted with his own fields, is no purchase that stopped.)
    if (l.kind === 'land' && l.state === 'idle') return null;
    const why = laneKey(g, l.id, nat) || l.why, gone = / does not run again\.$/.test(why), region = laneTurnsOn(g, nat, l.id);
    // (A blockade, or a seller he is at war with: no place on the map opens it again, so what would is said.)
    const row = RES.lanes.find((x) => x.id === l.id), foes = [row?.source, ...(row?.shutBy ?? []), RES.deals.find((x) => x.id === l.id)?.seller].filter((x): x is string => !!x && !!g.nations[x] && atWar(g, x, nat));
    const peace = !gone && region < 0 && foes.length > 0, back = peace ? ` Only peace with ${list(foes.map((x) => theName(g.nations[x])))} opens it again.` : l.kind === 'land' && region >= 0 ? ` It comes again once ${placeName(g.regions[region].name)} is out of enemy hands.` : '';
    const shut = gone || peace ? null : seaShut(g, nat, l.id, oilShort);
    return { head: up(l.name), text: `Stopped: ${l.name}, ${num(full)} a month. ${why}${back}${shut ? ` ${shut.text}` : ''}`, gain: full, region, ...(gone ? { gone } : {}), ...(peace ? { peace } : {}), ...(shut?.sea ? { sea: shut.sea } : {}), ...(shut?.holder ? { holder: shut.holder } : {}) };
  }
  if (l.kind !== 'sea') return { head: up(l.name), text: `${up(l.name)} is losing ${num(lost)} a month on the way. ${l.why}`, gain: lost, region: -1 };
  // (26 December 2026, Britain of May 1942: "Up to 11.7 a month ... ESCORT THIS LANE", and the best of its fleets would
  // have saved 0.4. What the row promises is what that fleet brings through; where none does, it is said as a loss.)
  const sunk = `Raiders sink ${pc(1 - l.flow)} of what ${l.name} carries, ${num(lost)} a month.`, best = whole ? bestEscort(g, nat, l.id, good) : null;
  if (!best) return { head: `Lost to raiders  \u00B7  ${num(lost)} a month`, text: `${sunk} ${whole ? 'No fleet of yours can save much of it: more' : 'More'} destroyers would${whole ? '' : ' save part of it'}, and fewer enemy submarines.`, gain: 0, region: -1, drain: true };
  return { head: `Raiders on ${l.name}`, text: `${sunk} With ${fleetName(best.fleet)} as its escort ${num(best.saves)} more would get through: ESCORT THIS LANE, on that fleet's page.`, gain: best.saves, region: -1, escort: { id: best.fleet.id, name: best.fleet.name } };
}

/** Less than this a month is not worth a fleet's while. */
const WORTH = 0.3;

/**
 * The fleet of his that would bring the most of one good through as this lane's escort, with what it gives up elsewhere
 * and the oil it would burn at sea taken off; null where none is worth it. One that is some lane's escort already, or
 * sails for a standing job, is left where it is. Counted as the fleet's own page counts it (fleets.ts planEscort): the
 * order is changed for the asking and put back.
 */
function bestEscort(g: Game, nat: string, lane: string, good: Good): { fleet: Fleet; saves: number } | null {
  const comes = (): number => lanesTo(g, nat).reduce((sum, l) => sum + l[good], 0), now = comes();
  let best: { fleet: Fleet; saves: number } | null = null;
  for (const f of g.fleets) {
    if (f.nat !== nat || f.stance === 'escort' || f.task || whyNotEscort(g, f, lane) !== null) continue;
    const was = f.stance, had = f.lane, burnt = good === 'oil' ? fleetBurn(g, f).now : 0;
    let saves = 0;
    try { f.stance = 'escort'; f.lane = lane; saves = whatIf(() => comes() - now - (good === 'oil' ? fleetBurn(g, f).now - burnt : 0)); } finally { f.stance = was; if (had === undefined) delete f.lane; else f.lane = had; }
    if (saves >= WORTH && saves > (best?.saves ?? 0)) best = { fleet: f, saves };
  }
  return best;
}

/** What a neutral sells this month that he could still bid for. `ways`: the open sea lanes, looked up once for all of them. */
function saleHelp(g: Game, nat: string, good: Good, ways: TradeCtx): DryHelp[] {
  if (!bargainRules(g)) return [];
  const out: { said: string; gives: number; at: number }[] = [];
  for (const row of rowsOf(g)) {
    const h = heldOf(g, row.id), S = g.nations[row.seller];
    if (!S || !h?.round || h.round.opened !== g.turn || h.round.bids[nat] !== undefined) continue;
    const gives = goodsOf(g, row)[good];
    if (gives < 0.3 || whyNoBargain(g, row, nat, ways) !== null) continue;
    out.push({ said: `${row.name} (${num(gives)} a month; the card at ${S.capital >= 0 ? placeName(g.regions[S.capital].name) : theName(S)})`, gives, at: S.capital });
  }
  if (!out.length) return [];
  const best = out.sort((a, b) => b.gives - a.gives).slice(0, 3);
  return [{ head: 'For sale', text: `For sale this month, for ${inMonths(BARGAINS.term)}: ${list(best.map((x) => x.said))}. The best bid wins.`, gain: best[0].gives, region: best[0].at }];
}

function oilHelps(g: Game, nat: string, v: StoresView, ways: TradeCtx, whole: boolean): DryHelp[] {
  const out: DryHelp[] = [], b = v.oil;
  // His own fields: in other hands, set alight, or kept shut from the air.
  const mine = new Set<number>();
  for (const r of g.regions) {
    if (!r.oil) continue;
    const at = placeName(r.name);
    if (r.owner === nat && r.ctrl !== nat && !allied(g, nat, r.ctrl) && !fieldOverseas(r)) {
      mine.add(r.id);
      const gives = fieldYield(g, r, nat);
      if (gives >= 0.05) out.push({ head: `Your oilfield at ${at}`, text: `Your own oilfield at ${at} is in the hands of ${theName(g.nations[r.ctrl])}: taken back, it gives ${num(gives)} a month.`, gain: gives, region: r.id });
    } else if (r.ctrl === nat) {
      const burnt = fieldOut(g, r), held = oilHeld(g, r), whole = (RES.oil.fields[r.name] ?? RES.oil.fields._default) * (r.owner === nat ? 1 : RES.oil.occupied);
      const left = (g.flags[`oilout:${r.id}`] ?? 0) - g.turn;
      if (burnt > 0 && left > 0) out.push({ head: `Wells on fire at ${at}`, text: `The wells at ${at} were set on fire and give ${pc(burnt)} less for ${inMonths(left)} more. Guard them from sabotage.`, gain: whole * burnt, region: r.id });
      if (held >= 0.05) out.push({ head: `Bombers over ${at}`, text: `Enemy bombers keep ${pc(held)} of the oil works at ${at} shut: fighters based near them can stop the raids.`, gain: whole * held, region: r.id });
    }
  }
  for (const l of v.lanes) { const h = laneHelp(g, nat, l, 'oil', shortNow(v.oil), whole); if (h) out.push(h); }
  // (A field that a stopped lane has just been said to turn on is not named twice.)
  const said = new Set(out.filter((h) => h.region >= 0).map((h) => h.region));
  const near = fieldsInReach(g, nat).filter((x) => !mine.has(x.r.id) && !said.has(x.r.id)).slice(0, 3);
  if (near.length) {
    const one = near.length === 1;
    out.push({
      head: one ? 'An oilfield within reach' : 'Oilfields within reach',
      text: `${one ? 'An oilfield' : 'Oilfields'} within your reach and not in your hands: ${list(near.map((x) => `${placeName(x.r.name)} (${theName(g.nations[x.r.ctrl])}${atWar(g, nat, x.r.ctrl) ? '' : ', at peace with you'}; ${num(x.gives)} a month for you)`))}.`,
      gain: near.reduce((n, x) => n + x.gives, 0), region: near[0].r.id,
    });
  }
  out.push(...saleHelp(g, nat, 'oil', ways));
  // Fuel made at home: the next step of the research that makes it, for the factories he has working.
  const T = techOf(g, nat);
  const next = T ? TECH.techs.find((t) => !!t.oil && !T.done.includes(t.id) && t.needs.every((x) => T.done.includes(x)) && !/no such technology/.test(whyNotResearch(g, nat, t.id) ?? '')) : undefined;
  if (T && next) {
    let had = 0, works = g.nations[nat].offmap?.industry ?? 0;
    for (const id of T.done) had += TECH.techs.find((t) => t.id === id)?.oil ?? 0;
    for (const r of g.regions) if (r.owner === nat && r.ctrl === nat && !r.overseas) works += workingFactories(g, r) * (1 - oilHeld(g, r));
    const gives = (plantRate(g, nat, had + next.oil!) - (had ? plantRate(g, nat, had) : 0)) * works;
    if (gives >= 0.3) out.push({ head: next.name, text: T.work.some((w) => w.id === next.id) ? `Your research team is at work on ${next.name}: it will make about ${num(gives)} a month in your factories.` : `Research ${next.name}: it would make about ${num(gives)} a month in your factories.`, gain: gives, region: -1, research: true });
  }
  // Where the most of it goes, for what can be told to burn less. (The same playtest, J52: he flew no raid for a month to
  // save oil, and it saved none. An air group burns the same flying or idle, resources.ts oilUse, so that is said.)
  const need = Math.max(b.need, 1e-9), burns = (key: string): number => b.spend.find((l) => l.key === key)?.amount ?? 0;
  const air = burns('air'), sea = burns('sea'), fast = burns('fast'), least = need / 4;
  const drains: { a: number; text: string; gain: number }[] = [];
  const grounds: DryHelp[] = [];
  // (Release 2, grounded.ts: where a resting group burns less, the lever is said in the place of "saves nothing", with
  // the order that pulls it: groundstaff.ts. What standing the quiet groups down would save ranks with the other gains,
  // by its size; the groups that already stand down are said under "where it goes", however little the rest burn.)
  const ground = groundHelps(g, nat, air);
  if (ground.length) { for (const x of ground) if (x.order === 'up' || air >= least || x.gain >= 0.05) grounds.push({ text: x.text, gain: x.gain, region: -1, ...(x.gain >= 0.05 ? { head: 'Quiet air groups' } : { drain: true }), ...(x.order === 'up' || x.gain > 0 ? { ground: x.order } : {}), ...(x.near ? { near: x.near } : {}) }); }
  else if (air >= least) drains.push({ a: air, gain: 0, text: `Aircraft burn ${num(air)} a month whether they fly or not, so resting them saves nothing. Raise no more of them for now.` });
  // (The playtest of 25 December 2026: "the bigger saving on the page has no button". Where he has fleets at sea that he
  // can order in from the page, what that would save ranks with the other gains by its size, and is said also where
  // the ships are not the largest burner, while the stock runs down and it is half a point a month or more.)
  // (The same playtest, on the mended page: "the savings are said without their price". With the fleets in, raiders
  // took more of what the lanes carried, and a sea of the oil lane was closed. One sentence says what guarding is for.)
  // (26 December 2026, Britain of May 1942: "Up to 15 a month" stood over this row, while the fleet that burns the most
  // keeps 16 a month of oil from the raiders. What it promises is what is left once the lanes have lost theirs.)
  const inPort = sea * (1 - RES.oil.need.port), shipsText = `Ships at sea burn ${num(sea)} a month, and in harbour they would burn ${num(sea * RES.oil.need.port)}: bring home the fleets that guard nothing. A fleet on a lane's sea keeps raiders off its cargoes, and with your aircraft keeps that sea open.`;
  if ((sea >= least || (b.net < 0 && inPort >= 0.5)) && navyAllowance(g, nat) <= 0) {
    const all = inPort >= 0.05 ? fleetsAtSea(g, nat) : [], idle = all.filter((x) => x.can && x.saves >= 0.05), earn = all.filter((x) => x.can && x.saves < 0.05);
    const gain = idle.length ? savedInPort(g, nat, idle) : 0;
    if (!all.length) drains.push({ a: sea, gain: inPort, text: shipsText });
    else if (gain < (earn.length ? 0.3 : 0.05)) drains.push({ a: sea, gain: 0, text: `Ships at sea burn ${num(sea)} a month${earn.length ? ', and earn it back: without them raiders would sink more oil on your lanes than they burn' : ''}.` });
    else out.push({
      head: 'Fleets into harbour', gain, region: -1, fleets: true,
      text: !earn.length ? shipsText : `Ships at sea burn ${num(sea)} a month. ${earn.length === 1 ? `${up(fleetName(earn[0]))} earns its oil` : `${up(numberWord(earn.length))} of your fleets earn their oil`} by keeping raiders off your lanes. In harbour ${idle.length > 4 ? `the other ${numberWord(idle.length)}` : list(idle.map(fleetName))} would save ${num(gain)} a month${idle.length > 1 ? ' together' : ''}.`,
    });
  }
  if (fast >= least) drains.push({ a: fast, gain: 0, text: `Tanks and lorried troops burn ${num(fast)} a month: a division on foot burns ${pc(RES.oil.need.corps._default / RES.oil.need.corps.arm)} of what a tank division does.` });
  out.push(...grounds);
  for (const x of drains.sort((p, q) => q.gain - p.gain || q.a - p.a)) out.push({ text: x.text, gain: x.gain, region: -1, drain: true });
  return out;
}

/** One of his fleets at sea, for the OIL page: what it burns a month where it is and what it would burn in harbour, what that would save once his lanes have lost what it guards (`saves`, 0 where it earns its oil at sea), what it is doing there, and whether it can be ordered in from the page. */
export interface FleetAtSea { id: number; name: string; port: string; now: number; harbour: number; saves: number; text: string; can: boolean }

/**
 * His fleets at sea, the one that would save the most first (the Pacific playtest of 25 December 2026: "Ships at sea
 * burn 9.1 a month, and in harbour they would burn 2.3" was the bigger saving on the page, 6.8 a month against 3.3 for
 * the aircraft, "but its row is headed Where it goes with no amount and no press. Four fleet orders do it"). Each is
 * said with what it is doing, so that he sees what bringing it in gives up: the lane it escorts, or whether his side
 * has fought in its sea since last month (the same record a quiet air group is judged on, groundstaff.ts). Only what
 * he knows of his own fleets and his own side's fights is read. A fleet that would save next to nothing is left out.
 */
export function fleetsAtSea(g: Game, nat: string): FleetAtSea[] {
  const n = g.nations[nat];
  if (!n?.alive || navyAllowance(g, nat) > 0) return [];
  const k = n.atWar.length ? 1 : RES.oil.need.peace, L = lately(g, nat), out: FleetAtSea[] = [];
  // What his lanes bring of oil as things stand, and what they would bring with one fleet lying in harbour: asked with
  // that fleet's order changed for the asking and put back, so the raiders' share and a sea it holds open are counted
  // as the books count them (the Pacific playtest of 25 December 2026, on this page: "savings are shown without the
  // extra sinkings").
  const lanesOil = (): number => lanesTo(g, nat).reduce((sum, l) => sum + l.oil, 0), brings = lanesOil();
  const without = (f: Fleet): number => { const was = f.stance; try { f.stance = 'port'; return Math.max(0, brings - whatIf(lanesOil)); } finally { f.stance = was; } };
  // (A carrier fleet whose aircraft struck from where it lies has not been idle, though no ship fought in its own sea.)
  const struck = (f: Fleet): boolean => {
    const wings = new Set(g.airFleets.filter((a) => a.ship === f.id).map((a) => a.id));
    return wings.size > 0 && (g.airReports ?? []).some((r) => r.turn >= L.from && r.attNat === nat && r.att.some((a) => a.id !== undefined && wings.has(a.id)));
  };
  for (const f of g.fleets) {
    if (f.nat !== nat || !atSea(f) || !shipCount(f.ships)) continue;
    const b = fleetBurn(g, f), now = b.now * k, harbour = b.harbour * k;
    if (now - harbour < 0.05) continue;
    const sea = g.seas[f.zone], where = sea ? seaWhere(sea.name) : 'at sea';
    if (inPassage(f)) { out.push({ id: f.id, name: f.name, port: f.port, now, harbour, saves: 0, can: false, text: `On passage to ${f.port}: it comes into harbour there by itself, and burns ${num(harbour)} a month once it lies there.` }); continue; }
    const lane = f.stance === 'escort' ? seaRoutes(g).find((r) => r.id === f.lane)?.name ?? 'a shipping lane' : '';
    const doing = lane ? `Escorting ${lane} ${where}` : f.stance === 'raid' ? `Raiding ${where}` : f.stance === 'hunt' ? `Hunting submarines ${where}` : `On patrol ${where}`;
    const saved = now - harbour, less = without(f);
    const lanes = less < 0.05 ? '' : less > saved - 0.05 ? `Without it your lanes would bring ${num(less)} a month less oil as things stand: it earns its oil at sea.` : `Without it your lanes would bring ${num(less)} a month less oil as things stand, so it would save ${num(saved - less)} in all.`;
    const fought = lane ? (lanes ? '' : 'As things stand that lane would lose next to nothing without it.') : L.seas.includes(f.zone) ? 'Your side has fought there since last month.' : struck(f) ? 'Its aircraft have struck from there since last month.' : 'Your side has fought no sea fight there since last month.';
    const gives = [fought, lanes].filter(Boolean).join(' ');
    out.push({
      id: f.id, name: f.name, port: f.port, now, harbour, saves: Math.max(0, saved - less), can: true,
      text: `${doing}, from ${f.port}. In harbour it would burn ${num(harbour)} a month, ${num(now - harbour)} less. ${gives}${f.task ? ' It is a task force: sent into harbour it is released from its standing job.' : ''}`,
    });
  }
  return out.sort((a, b) => b.saves - a.saves || (b.now - b.harbour) - (a.now - a.harbour) || a.id - b.id);
}

/** What these fleets of his would save a month if all of them lay in harbour, once his lanes have lost what they guard together. */
function savedInPort(g: Game, nat: string, them: FleetAtSea[]): number {
  const lanesOil = (): number => lanesTo(g, nat).reduce((sum, l) => sum + l.oil, 0), brings = lanesOil();
  const fleets = them.map((x) => g.fleets.find((f) => f.id === x.id)!), was = fleets.map((f) => f.stance);
  let less = 0;
  try { for (const f of fleets) f.stance = 'port'; less = Math.max(0, brings - whatIf(lanesOil)); } finally { fleets.forEach((f, i) => { f.stance = was[i]; }); }
  return Math.max(0, them.reduce((n, x) => n + x.now - x.harbour, 0) - less);
}

/** A fleet of his that lies in harbour because he sent it in to save oil: what it would burn a month more at sea, and whether the depots can bear it there again. */
export interface FleetLaidUp { id: number; name: string; port: string; since: number; more: number; can: boolean }
/** Those fleets, the largest first, and how long the oil lasts with the ones at sea that it can bear: Infinity where the stock does not fall. */
export interface LaidUp { fleets: FleetLaidUp[]; months: number }

/**
 * His fleets laid up to save oil (laidup.ts), and which of them the depots can bear at sea again (whole campaigns, the
 * second night, 26 December 2026: Italy sent three fleets in from the OIL page in December 1939, the plain warning of the
 * oil was gone a month later, and from then on the list asked for an order to them in fourteen months of twenty-eight,
 * in amber. All three at sea would have emptied the same depots in eight months). Taken from the largest down: a fleet can
 * sail while the oil then still lasts longer than it must for the plain row to go (DRY.yearOff), so that the one row does
 * not call back the other. Nothing is written but the fleet's order for the asking, which is put back.
 */
export function fleetsLaidUp(g: Game, nat: string, v: StoresView | null): LaidUp {
  const n = g.nations[nat], out: FleetLaidUp[] = [];
  if (!v || !n?.alive || navyAllowance(g, nat) > 0) return { fleets: out, months: Infinity };
  const b = v.oil, k = n.atWar.length ? 1 : RES.oil.need.peace;
  let net = b.net;
  const lasts = (at: number): number => (at >= 0 ? Infinity : b.stock / -at);
  const atSeaBurn = (f: Fleet): number => { const was = f.stance; try { f.stance = f.duty === 'port' ? 'patrol' : f.duty; return whatIf(() => fleetBurn(g, f)).now * k; } finally { f.stance = was; } };
  for (const f of g.fleets.filter((x) => x.nat === nat && shipCount(x.ships) > 0 && laidUp(g, x)).sort((p, q) => shipCount(q.ships) - shipCount(p.ships) || p.id - q.id)) {
    const more = Math.max(0, atSeaBurn(f) - fleetBurn(g, f).harbour * k);
    const can = b.met >= DRY.met && lasts(net - more) >= DRY.yearOff + 1;
    if (can) net -= more;
    out.push({ id: f.id, name: f.name, port: f.port, since: laidSince(g, f.id), more, can });
  }
  return { fleets: out, months: lasts(net) };
}

/** The chief's row for them: only when the oil can bear one or more of them at sea again. A press opens OIL, where each has its own order. */
export function laidUpRow(g: Game, laid: LaidUp): { k: string; t: string; tip: string; cls: string; n: number; said: string } | null {
  const can = laid.fleets.filter((f) => f.can), rest = laid.fleets.filter((f) => !f.can);
  if (!can.length) return null;
  const one = can.length === 1, name = can[0].name.toUpperCase(), burn = can.reduce((sum, f) => sum + f.more, 0), long = one ? `THE ${name} CAN SAIL AGAIN` : '';
  return {
    k: `page:${PAGE.oil}`, cls: 'laidup', n: can.length, said: `${one ? 'a fleet' : `${can.length} fleets`} laid up to save oil can sail again (OIL)`,
    t: one ? (long.length <= 34 ? long : 'A FLEET CAN SAIL AGAIN') : `${can.length} FLEETS CAN SAIL AGAIN`,
    tip: `You sent ${one ? 'it' : 'them'} into harbour to save oil: ${list(can.slice(0, 4).map((f) => `the ${f.name} at ${f.port} (${turnToDate(f.since).label})`).concat(can.length > 4 ? [`${can.length - 4} more`] : []))}. `
      + `At sea ${one ? 'it burns' : 'they burn'} ${num(burn)} a month more, and the depots can bear that now: ${Number.isFinite(laid.months) ? `they would still last ${Math.floor(laid.months)} months` : 'the stock would not fall'}.`
      + `${rest.length ? ` ${rest.length === 1 ? `The ${rest[0].name} is` : `The other ${rest.length} are`} better left in for now.` : ''} Click to open OIL and press SAIL AGAIN.`,
  };
}

function supplyHelps(g: Game, nat: string, v: StoresView, ways: TradeCtx, whole: boolean): DryHelp[] {
  const out: DryHelp[] = [], b = v.sup;
  for (const l of v.lanes) { const h = laneHelp(g, nat, l, 'sup', shortNow(v.oil), whole); if (h) out.push(h); }
  // Farms in his own towns (buildings.ts), counted where the builders could start on them today, and factories in ruins.
  const farm = CIVIC.lines.find((l) => !!l.sup);
  let towns = 0, wrecked = 0, worst = -1, most = 0;
  for (const r of g.regions) {
    if (r.owner !== nat || r.ctrl !== nat || r.overseas) continue;
    if (farm && whyNotCivic(g, nat, r, farm.id) === null) towns++;
    const down = r.fac - workingFactories(g, r);
    if (down > 0) { wrecked += down; if (down > most) { most = down; worst = r.id; } }
  }
  if (farm?.sup && towns) {
    const each = farm.sup, all = towns * each, asked = Math.ceil(-b.net / each - 1e-9);
    out.push({
      head: 'Farms in your towns',
      text: `Build farms: each level sends ${num(each)} more a month, and ${towns === 1 ? 'one town of yours has' : `${towns} towns of yours have`} the builders free for it.${b.net < 0 && asked <= towns ? ` ${asked === 1 ? 'One' : up(String(asked))} would cover what is missing.` : ''} Open ${townsDoor()}${buildDoorOn() ? ' and look at the towns' : ''}.`,
      gain: all, region: -1,
    });
  }
  const back = wrecked * RES.sup.factory;
  if (back >= 0.5) out.push({ head: 'Wrecked factories', text: `Wrecked factories at home cost ${num(back)} a month, the most of it at ${townName(g.regions[worst])}: repair them (DAMAGED TOWNS).`, gain: back, region: worst });
  out.push(...saleHelp(g, nat, 'sup', ways));
  // (What his bread trains take leaves the depots beside the month's books, bread.ts: the figure above does not have it.)
  if (runsOf(g, nat).length) { const bill = breadBill(g, nat); if (bill >= 0.05) out.push({ head: 'Bread trains', text: `Your BREAD TRAINS take ${num(bill)} a month more out of these depots.`, gain: bill, region: -1 }); }
  const army = b.spend.find((l) => l.key === 'army')?.amount ?? 0;
  if (army >= b.need / 4) out.push({ text: `The army in the field uses ${num(army)} a month: ten more divisions would use ${num(RES.sup.perDiv * 10)} more.`, gain: 0, region: -1, drain: true });
  return out;
}

/** What he can do about it, what would bring the most first; then where the most of it goes; then what only a peace would bring, and what is lost for good (the page alone shows these two). */
export function dryHelps(g: Game, nat: string, v: StoresView, good: Good, ways: TradeCtx = new Map(), whole = true): DryHelp[] {
  const all = (good === 'oil' ? oilHelps : supplyHelps)(g, nat, v, ways, whole), rank = (h: DryHelp): number => (h.gone ? 3 : h.peace ? 2 : h.drain ? 1 : 0);
  return all.map((h, i) => ({ h, i })).sort((a, b) => rank(a.h) - rank(b.h) || (a.h.drain ? 0 : b.h.gain - a.h.gain) || a.i - b.i).map((x) => x.h);
}

/** How many of them the row's tip names: the two that bring the most and one drain, the one that can be cut the most. */
const TOLD = 3;

/** The row of the chief's list for one stock, or null while there is nothing to say. `tone` as every row's: 2 red, 1 amber, none plain. */
export function dryRow(g: Game, nat: string, v: StoresView, good: Good, state: DryState, ways?: TradeCtx): { k: string; t: string; tip: string; tone?: number } | null {
  if (!state) return null;
  const b = v[good], helps = dryHelps(g, nat, v, good, ways, false).filter((h) => !h.gone && !h.peace);
  const drain = helps.find((h) => h.drain), first = helps.filter((h) => !h.drain).slice(0, drain ? TOLD - 1 : TOLD);
  const told = [...first, ...(drain ? [drain] : [])].map((h) => h.text);
  const into = largest(b.income, v.lanes), outOf = largest(b.spend, v.lanes);
  const tone = state === 3 && shortNow(b) ? (slightShort(b) ? 1 : 2) : state === 2 ? 1 : undefined;
  return {
    k: `page:${PAGE[good]}`, t: dryTitle(b, state),
    tip: [
      dryStands(b, state), `The most comes from: ${into || 'nothing at all'}. The most goes to: ${outOf}.`, dryCosts(b),
      ...(told.length ? ['What you can do:', ...told.map((x) => `\u00B7 ${x}`)] : []), `Click to open ${DRY_DOOR[good]}, with every line of the books.`,
    ].filter(Boolean).join('\n'),
    ...(tone ? { tone } : {}),
  };
}

/**
 * The alert for one stock, a sentence and where to look, or '' while it is not close. (The 3D game's own line before the
 * alerts says "Oil runs out in 2 months." and no more, so this one says why: what goes out against what comes in.)
 */
export function dryAlert(b: Book, state: DryState): string {
  if (state < 2) return '';
  const oil = b.good === 'oil', door = ` Open DIPLOMACY, ${DRY_DOOR[b.good]}.`;
  if (state === 3) return shortNow(b) ? `${oil ? 'The oil has run out' : 'The supply depots are empty'}: ${onlyPc(b.met)} of what ${oil ? 'the forces need' : 'the country needs'} came in.${door}` : `The ${oil ? 'oil' : 'supply'} depots are still nearly empty.${door}`;
  const left = monthsLeft(b);
  return `Each month ${num(b.need)} ${oil ? 'oil goes' : 'supplies go'} out and ${num(b.made)} ${oil ? 'comes' : 'come'} in, ${left < 1 ? 'and the depots do not last past this month' : `enough for ${inMonths(left)} more`}.${door}`;
}
