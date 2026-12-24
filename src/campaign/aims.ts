// The next aim (release 2; the campaign playtest of 24 December 2026, findings 1 and 8). Greece's short goal was won in
// October 1939 and its bold one in June 1940, "then only 13 divisions by 1946"; Germany after France read "That war is
// yours to start" at the head of its list for years. Beside his campaigns (goals.ts) the player now always has one near
// thing to play for: an aim with a clock, twelve months unless the data says otherwise, laid to fit his position on the
// day. It is an offer and nothing more. One that is won is told as a campaign won is told; one that runs out "was not
// taken up", in one quiet line and no card; and another, a different one, follows as his next month opens.
//
// The aims are data (data/campaign/aims.json): a ladder of rows, each a check that only READS the war. Nothing here is
// read by a computer country, nothing is paid or taken, and a war with nobody at the controls has no aim at all: its
// save is the same to the byte with the switch on or off. A war with a player gains the aim's own flags (all 'aim:...')
// and its lines of news, and nothing else. Behind its own switch (the flag 'aim:on', the act 'nextaimrule'): off, no
// flag of it is left in the war.
//
// The sandbox binds it: nothing is decided by the calendar or by what really happened, an aim never tells a country at
// peace to go to war, and one for a country at war names only an enemy it is at war with already.
import data from '../../data/campaign/aims.json';
import { turnToDate } from '../core/ticket';
import { CIVIC, civicLevel, civicOffers } from './buildings';
import { staffRuns } from './depth';
import { majorsOf } from './diplomacy';
import { orderDoor, townsDoor } from './doorwords';
import { BUDGET, corpsCost, income, scheduledDivisions, specOf, upkeepTotal } from './economy';
import { EASTERN, allied, atWar, callUpHeld, theName, theWords } from './game';
import { fieldDivisions, landOf } from './goals';
import { directiveOdds, threatOdds } from './government';
import { raisable } from './manpower';
import { besieged, besiegerOf } from './siege';
import { idleTeams, techOf } from './tech';
import { prizesInReach, townName, townSize } from './towns';
import { dealsOf, whyNoTrade } from './trade';
import type { Game, Nation, Region } from './types';

/** Where the player stands on the day an aim is laid: see the data's own words for each. */
export type AimSpot = 'peace' | 'idle' | 'defence' | 'attack' | 'sea' | 'wait';
export type AimId = 'retake' | 'hold' | 'take' | 'capital' | 'foothold' | 'research' | 'build' | 'army' | 'trade';

interface AimRow { n: number; id: AimId; fits: AimSpot[]; title: string; text: string; months?: number }

export const AIMS = data as unknown as {
  months: number; take: { odds: number }; retake: { odds: number }; defence: { threat: number }; army: { share: number; most: number }; ladder: AimRow[];
};

/** True where the player is given aims: the grand campaign, with the switch on. */
export const nextAimOn = (g: Game): boolean => g.flags.open === 1 && g.flags['aim:on'] === 1;

/**
 * Turns the aims on or off in a campaign under way. Off, every flag of them leaves the war. False outside the grand
 * campaign, and in a war nobody plays: with no seat taken there is nobody to lay an aim for, so nothing is set and the
 * war's save is the same with the switch on or off.
 */
export function setNextAim(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['aim:on'] = 1;
  else for (const k of Object.keys(g.flags)) if (k.startsWith('aim:')) delete g.flags[k];
  return true;
}

/** The newest aim as the war keeps it: its row, the place it names (-1 for none), the count it asks for (0 for none), the month it was laid and its last month (twelve months run from September to the end of August). */
interface AimKept { row: AimRow; at: number; need: number; laid: number; by: number }

function kept(g: Game): AimKept | null {
  const row = AIMS.ladder.find((r) => r.n === g.flags['aim:row']);
  if (!row) return null;
  return { row, at: g.flags['aim:at'] ?? -1, need: g.flags['aim:need'] ?? 0, laid: g.flags['aim:laid'] ?? 0, by: g.flags['aim:by'] ?? 0 };
}

const date = (turn: number): string => turnToDate(turn).label;

/** Money as the player reads it everywhere: a price rounded, what he holds rounded down. */
const price = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const inHand = (pp: number): string => Math.max(0, Math.floor(pp * BUDGET.scale + 1e-6)).toLocaleString('en-US');

/** What is on order and due inside the clock, so that an aim never counts what is already paid for: divisions of corps, or levels of town buildings. */
function onOrder(g: Game, nat: string, what: 'corps' | 'civic', by: number): number {
  let s = 0;
  for (const b of g.nations[nat].queue) if (b.what === what && b.eta <= by && b.kind !== 'fort') s += what === 'corps' ? b.divs ?? 0 : 1;
  return s;
}

/** The buildings standing in the provinces a nation holds, level by level (those still going up are not counted). */
function buildingsOf(g: Game, nat: string): number {
  let s = 0;
  if (g.flags['cv:any']) for (const r of g.regions) if (r.ctrl === nat) for (const l of CIVIC.lines) s += civicLevel(g, l.id, r.id);
  return s;
}

/** The cheapest building the nation could order today, money apart, that a year's building would finish. */
function cheapestBuilding(g: Game, nat: string, months: number): { label: string; town: string; cost: number } | null {
  let best: { label: string; town: string; cost: number } | null = null;
  for (const r of g.regions) {
    if (r.ctrl !== nat || r.owner !== nat) continue;
    for (const o of civicOffers(g, nat, r.id)) if ((o.why === null || o.poor) && o.months < months && (!best || o.cost < best.cost)) best = { label: o.label, town: townName(r), cost: o.cost };
  }
  return best;
}

/** What the treasury can find inside an aim's clock: what it holds, and what each later month leaves after upkeep. */
const purse = (g: Game, nat: string, months: number): number => Math.max(0, g.nations[nat].pp) + Math.max(0, income(g, nat) - upkeepTotal(g, nat)) * Math.max(0, months - 1);

/** A country that would sign a trade agreement with him today, or undefined. */
function partnerToday(g: Game, nat: string): Nation | undefined {
  const ctx = new Map();
  return Object.values(g.nations).find((b) => b.id !== nat && b.alive && whyNoTrade(g, nat, b.id, ctx) === null);
}

const finished = (g: Game, nat: string): number => techOf(g, nat)?.done.length ?? 0;

/** Home ground: a province the nation began with, not overseas. */
const homeOf = (r: Region, nat: string): boolean => (r.first ?? r.owner) === nat && !r.overseas;

/** Enemy-held provinces in reach of his front against which his attack card, with his corps in reach brought up, reads `least` or better: the richest first. One his side already stands round is about to fall, and is left out. */
function fairTargets(g: Game, nat: string, least: number): { r: Region; capitalOf: string | null }[] {
  const out: { r: Region; capitalOf: string | null }[] = [];
  for (const p of prizesInReach(g, nat, 200)) {
    const r = g.regions[p.region];
    if (besieged(g, r)) { const by = besiegerOf(g, r); if (by && (by === nat || allied(g, nat, by))) continue; }
    if (directiveOdds(g, nat, r.id) < least) continue;
    out.push({ r, capitalOf: p.capitalOf && atWar(g, nat, p.capitalOf) ? p.capitalOf : null });
  }
  return out;
}

/** Home provinces of his own in the hands of a country he is at war with. */
const lostHome = (g: Game, nat: string): Region[] => g.regions.filter((r) => homeOf(r, nat) && r.ctrl !== nat && atWar(g, nat, r.ctrl));

/** True where an enemy's attack card would read the data's odds or better against his capital or a home city he holds. */
function threatened(g: Game, nat: string): boolean {
  for (const r of g.regions) {
    if (r.ctrl !== nat || !homeOf(r, nat)) continue;
    const size = townSize(g, r);
    if (size !== 'capital' && size !== 'city') continue;
    const t = threatOdds(g, nat, r.id);
    if (t && t.odds >= AIMS.defence.threat) return true;
  }
  return false;
}

/**
 * His capital and the home cities he holds that the war has come near: a province an enemy holds, or an enemy corps,
 * within two provinces. The capital first, then the city worth most.
 */
function toHold(g: Game, nat: string): Region[] {
  const hot = (x: Region): boolean => atWar(g, nat, x.ctrl) || x.units.some((c) => !c.dead && atWar(g, nat, c.nat));
  const out = g.regions.filter((r) => {
    if (r.ctrl !== nat || !homeOf(r, nat)) return false;
    const size = townSize(g, r);
    if (size !== 'capital' && size !== 'city') return false;
    return r.nb.some((j) => hot(g.regions[j]) || g.regions[j].nb.some((k) => hot(g.regions[k])));
  });
  const seat = g.nations[nat].capital;
  return out.sort((a, b) => Number(b.id === seat) - Number(a.id === seat) || b.vp - a.vp || a.id - b.id);
}

/** Where the player stands today, for the aim that would be laid (the data says each position in words). */
export function aimSpot(g: Game, nat: string): AimSpot {
  const me = g.nations[nat], great = majorsOf(g).includes(nat);
  if (!me.atWar.some((id) => g.nations[id]?.alive)) return great ? 'idle' : 'peace';
  // (No enemy ground beside his own, and none of his beside the enemy's: the sea, or other countries, lie between.)
  if (!prizesInReach(g, nat, 1).length && !lostHome(g, nat).length) return great ? 'sea' : 'wait';
  if (lostHome(g, nat).length || threatened(g, nat)) return 'defence';
  return fairTargets(g, nat, AIMS.take.odds).length ? 'attack' : 'defence';
}

/**
 * The aim a row would give him today, or null where it cannot be done, is already true, or has nothing to name. `not`
 * is the place his last aim named when it came from this row: the next place is offered, never the same one again.
 */
function fromRow(g: Game, nat: string, row: AimRow, not: number): { at: number; need: number } | null {
  const me = g.nations[nat], months = row.months ?? AIMS.months;
  switch (row.id) {
    case 'retake': {
      // Beside ground he holds, the capital first, then the province worth most.
      const back = lostHome(g, nat).filter((r) => r.id !== not && r.nb.some((j) => g.regions[j].ctrl === nat) && directiveOdds(g, nat, r.id) >= AIMS.retake.odds)
        .sort((a, b) => Number(b.cap) - Number(a.cap) || b.vp - a.vp || a.id - b.id);
      return back.length ? { at: back[0].id, need: 0 } : null;
    }
    case 'hold': { const r = toHold(g, nat).find((x) => x.id !== not); return r ? { at: r.id, need: 0 } : null; }
    case 'take': { const t = fairTargets(g, nat, AIMS.take.odds).find((x) => !x.capitalOf && x.r.id !== not); return t ? { at: t.r.id, need: 0 } : null; }
    case 'capital': { const t = fairTargets(g, nat, AIMS.take.odds).find((x) => !!x.capitalOf && x.r.id !== not); return t ? { at: t.r.id, need: 0 } : null; }
    case 'foothold': return me.sealift > 0 ? { at: -1, need: landOf(g, nat) + 1 } : null;
    case 'research': return techOf(g, nat) && !staffRuns(g, nat, 'research') && idleTeams(g, nat) > 0 ? { at: -1, need: finished(g, nat) + 1 } : null;
    case 'build': {
      if (staffRuns(g, nat, 'towns')) return null;
      const site = cheapestBuilding(g, nat, months);
      return site && site.cost <= purse(g, nat, months) ? { at: -1, need: buildingsOf(g, nat) + onOrder(g, nat, 'civic', g.turn + months - 1) + 1 } : null;
    }
    case 'army': {
      // A share of the army he has, and never more than his men and his money can raise inside the clock.
      const spec = specOf(g, 'inf'), cost = corpsCost(g, nat, 'inf');
      if (staffRuns(g, nat, 'build') || !spec) return null;
      // (The review of the night it was built: France's dated mobilisation won this aim in two months with no order
      // given.) An aim he wins by waiting is no aim. So the corps that history's mobilisation still brings inside the
      // clock are counted as had, like those on order; and while a standing call-up raises a wave every month (a
      // country with a plan for one, at war with a great power, the call-up not held), the aim is not offered at all.
      if (EASTERN.mobilisation[nat] && !callUpHeld(g, nat) && me.atWar.some((e) => majorsOf(g).includes(e))) return null;
      const corps = Math.min(raisable(g, nat, spec.divs), cost > 0 ? Math.floor(purse(g, nat, months) / cost) : Infinity);
      const room = Math.floor(Math.min(1000, corps) * spec.divs + 1e-9);
      if (room < 1) return null;
      const have = Math.floor(fieldDivisions(g, nat) + onOrder(g, nat, 'corps', g.turn + months - 1) + scheduledDivisions(g, nat, g.turn + months - 1) + 1e-9);
      return { at: -1, need: have + Math.min(room, AIMS.army.most, Math.max(1, Math.round(have * AIMS.army.share))) };
    }
    case 'trade': return !staffRuns(g, nat, 'towns') && partnerToday(g, nat) ? { at: -1, need: dealsOf(g, nat).length + 1 } : null;
    default: return null;
  }
}

/** How much of what a counting aim asks for he has today. */
function haveOf(g: Game, nat: string, id: AimId): number {
  return id === 'foothold' ? landOf(g, nat) : id === 'research' ? finished(g, nat) : id === 'build' ? buildingsOf(g, nat) : id === 'army' ? fieldDivisions(g, nat) : id === 'trade' ? dealsOf(g, nat).length : 0;
}

/**
 * How an aim stands: done, still open, or void, because the place it names is now held by a country he is not at war
 * with (a peace, an armistice, an ally who keeps a province of his): there is nothing left to do for it.
 */
function standing(g: Game, nat: string, a: AimKept): 'done' | 'open' | 'void' {
  // (A place to hold is won by the clock alone, and only while it is his: once lost, there is nothing left to hold.)
  if (a.row.id === 'hold') return g.regions[a.at]?.ctrl !== nat ? 'void' : g.turn > a.by ? 'done' : 'open';
  if (a.row.id === 'retake' || a.row.id === 'take' || a.row.id === 'capital') {
    const r = g.regions[a.at];
    if (!r) return 'void';
    if (a.row.id === 'retake' ? r.ctrl === nat : allied(g, nat, r.ctrl)) return 'done';
    return atWar(g, nat, r.ctrl) ? 'open' : 'void';
  }
  return haveOf(g, nat, a.row.id) >= a.need - 1e-9 ? 'done' : 'open';
}

/** The nation whose seat of government a province is, or null. */
const seatOf = (g: Game, r: Region): Nation | null => { const n = g.nations[r.owner]; return r.cap && n && n.capital === r.id ? n : null; };

/** An aim's title and sentence, with its place, its count and its day filled in. */
function wordsOf(g: Game, a: AimKept): { title: string; text: string } {
  const r = a.at >= 0 ? g.regions[a.at] : undefined;
  const place = !r ? '' : a.row.id === 'retake' ? r.name : townName(r);
  const owner = r ? seatOf(g, r) ?? g.nations[r.owner] : undefined;
  const fill = (t: string): string => t.replace(/\{Place\}/g, place).replace(/\{Owner\}/g, owner ? theName(owner) : '').replace(/\{Need\}/g, String(a.need)).replace(/\{When\}/g, date(a.by));
  return { title: fill(a.row.title), text: fill(a.row.text) };
}

/**
 * The week a line of news is dated, as game.ts newsWeek reads it but without its note: an aim's line must leave
 * nothing behind in the war except itself.
 */
function weekOf(g: Game): number {
  const me = g.human, at = me ? g.order.indexOf(me) : -1, reached = g.flags.newsweek ?? 0, month = (g.turn - 1) * 4;
  if (at < 0 || g.phase <= at) return g.week;
  let floor = reached > month ? reached - month : 0;
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn === g.turn; i--) if (g.reports[i].attNat === me) floor = Math.max(floor, g.reports[i].week);
  return Math.max(g.week, floor);
}

/** The words every line of news about an aim carries: the quiet-months run and the tests know the lines by them. */
export const AIM_NEWS = "'s next aim ";

function tell(g: Game, nat: string, said: string, title: string, place: number): void {
  g.headlines.push({ turn: g.turn, week: weekOf(g), text: theWords(`${g.nations[nat].name}${AIM_NEWS}${said}: ${title}.`), kind: 'goal', nat, ...(place >= 0 ? { region: place } : {}) });
}

/** An aim that has just been decided, for the card that tells of one won. */
export interface AimEnd { won: boolean; title: string; text: string; place: number }

/**
 * Looks at the open aim and returns it if it is decided just now: won the moment what it asks for holds (what stands
 * as the month after its last one opens still counts, as for a campaign), not taken up once that month has gone by.
 * A place to hold is won when its clock has run with the place still his. One that has become void (the place to
 * hold is lost, the place to take is now a friend's or a neutral's), or whose country has fallen, goes without a word. Safe to call as often as an interface likes.
 */
export function judgeAims(g: Game, nat: string): AimEnd | null {
  if (!nextAimOn(g) || g.flags['aim:open'] !== 1) return null;
  const me = g.nations[nat], a = kept(g);
  const close = (end: number): void => { delete g.flags['aim:open']; g.flags['aim:end'] = end; };
  if (!me || !me.alive || !a) { close(3); return null; }
  const st = standing(g, nat, a);
  if (st === 'void') { close(3); return null; }
  if (st !== 'done' && g.turn <= a.by) return null;
  const won = st === 'done';
  close(won ? 1 : 2);
  if (won) g.flags['aim:won'] = (g.flags['aim:won'] ?? 0) + 1;
  const w = wordsOf(g, a);
  tell(g, nat, won ? 'is won' : 'was not taken up', w.title, a.at);
  return { won, title: w.title, text: w.text, place: a.at };
}

/**
 * Lays an aim if the player has none open: the first row of the ladder, tried from the one after the last aim laid and
 * going round, that fits his position today, can be done, is not already true and is not the last aim over again (a
 * row that counts is never laid twice running; one that names a place names another). Returns its title, or null
 * where one stands already or none fits: then the next call tries again. A country beside the enemy that has no row
 * of its own left to offer takes one from the quiet rows, as a country waiting on the war does.
 */
export function layAim(g: Game, nat: string): string | null {
  const me = g.nations[nat];
  if (!nextAimOn(g) || g.flags['aim:open'] === 1 || !me || !me.alive) return null;
  const spot = aimSpot(g, nat), L = AIMS.ladder;
  const last = kept(g), from = last ? L.indexOf(last.row) + 1 : 0;
  const pick = (fit: AimSpot): AimKept | null => {
    for (let i = 0; i < L.length; i++) {
      const row = L[(from + i) % L.length];
      if (!row.fits.includes(fit)) continue;
      const made = fromRow(g, nat, row, last && row === last.row ? last.at : -1);
      if (!made || (last && row === last.row && made.at < 0)) continue;
      return { row, at: made.at, need: made.need, laid: g.turn, by: g.turn + Math.max(1, row.months ?? AIMS.months) - 1 };
    }
    return null;
  };
  const a = pick(spot) ?? (spot === 'attack' || spot === 'defence' ? pick('wait') : null);
  if (!a) return null;
  for (const k of ['aim:at', 'aim:need', 'aim:end']) delete g.flags[k];
  g.flags['aim:row'] = a.row.n;
  if (a.at >= 0) g.flags['aim:at'] = a.at;
  if (a.need > 0) g.flags['aim:need'] = a.need;
  g.flags['aim:laid'] = a.laid;
  g.flags['aim:by'] = a.by;
  g.flags['aim:open'] = 1;
  const w = wordsOf(g, a);
  tell(g, nat, 'is set', w.title, a.at);
  return w.title;
}

/** The player's aim as a screen shows it. */
export interface AimView {
  /** 'open': it stands. 'won' and 'left': the last one ended so and the next is not laid yet. 'none': there is none to show. */
  state: 'open' | 'won' | 'left' | 'none';
  id: AimId | '';
  title: string;
  text: string;
  /** The one thing it asks for, as a line with a tick; whether it holds today; and how it stands, in figures. */
  label: string;
  done: boolean;
  line: string;
  /** The province it names, or -1. */
  place: number;
  laid: number;
  by: number;
  /** Months left, this one counted: 1 in its last month. */
  left: number;
  /** Aims won so far in this war. */
  won: number;
  /** What tells one aim from another: the quiet-months run stops when it changes. */
  key: string;
}

const NONE: AimView = { state: 'none', id: '', title: '', text: '', label: '', done: false, line: '', place: -1, laid: 0, by: 0, left: 0, won: 0, key: '' };

/** The aim as it stands today, for the objectives page, the briefing and the chief's list. Reads only. */
export function aimView(g: Game, nat: string): AimView {
  const a = nextAimOn(g) ? kept(g) : null;
  if (!a || !g.nations[nat]) return NONE;
  const open = g.flags['aim:open'] === 1, end = g.flags['aim:end'];
  if (!open && end !== 1 && end !== 2) return { ...NONE, won: g.flags['aim:won'] ?? 0 };
  const w = wordsOf(g, a), id = a.row.id;
  const r = a.at >= 0 ? g.regions[a.at] : undefined;
  const done = open ? standing(g, nat, a) === 'done' : end === 1;
  const n = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
  const have = haveOf(g, nat, id), more = Math.max(0, a.need - have);
  let label = w.title, line = '';
  if (r && id === 'retake') { label = `${r.name} under your flag`; line = done ? 'Under your flag.' : `In the hands of ${theName(g.nations[r.ctrl])}: it must be under your own flag.`; }
  else if (r && id === 'hold') {
    const left = Math.max(1, a.by - g.turn + 1);
    label = `${townName(r)} still under your flag when ${date(a.by)} ends`;
    line = done ? 'Held.' : `Under your flag today: ${left === 1 ? 'this month' : `${left} months`} to hold it.`;
  } else if (r) { label = `${townName(r)} in your hands or an ally's`; line = done ? `Held by ${theName(g.nations[r.ctrl])}.` : `In the hands of ${theName(g.nations[r.ctrl])}.`; }
  else if (id === 'foothold') { label = `${a.need} provinces under your flag`; line = done ? `${n(have)} today.` : `${n(have)} today: ${n(more)} more to take. Your ships carry ${g.nations[nat].sealift} corps a month.`; }
  else if (id === 'research') {
    const idle = open && !done ? idleTeams(g, nat) : 0;
    label = `${a.need} research project${a.need === 1 ? '' : 's'} finished`;
    line = done ? `${n(have)} finished.` : `${n(have)} finished today: one more to come.${idle > 0 ? ` ${idle === 1 ? 'A research team of yours stands' : `${idle} of your research teams stand`} idle: open RESEARCH and give ${idle === 1 ? 'it' : 'them'} work.` : ''}`;
  } else if (id === 'build') {
    const site = open && !done ? cheapestBuilding(g, nat, AIMS.months) : null;
    label = `${a.need} building${a.need === 1 ? '' : 's'} standing in your towns`;
    line = done ? `${n(have)} standing today.` : `${n(have)} standing today: ${n(more)} more to finish.${site ? ` The cheapest to order is the ${site.label.toLowerCase()} at ${site.town}, for ${price(site.cost)}: open ${townsDoor()}.` : ''}`;
  } else if (id === 'army') {
    label = `${a.need} divisions under arms`;
    const cost = open && !done ? corpsCost(g, nat, 'inf') : 0;
    // (What is on its way already, by his own order or by history's mobilisation, is said apart: what is left is his to raise.)
    const coming = open && !done ? Math.min(more, Math.floor(onOrder(g, nat, 'corps', a.by) + scheduledDivisions(g, nat, a.by) + 1e-9)) : 0;
    const arsenal = `${cost > 0 ? ` An infantry corps costs ${price(cost)}, and your treasury holds ${inHand(g.nations[nat].pp)}:` : ''} ${cost > 0 ? 'open' : 'Open'} ${orderDoor()}.`;
    line = done ? `${n(have)} today, forts not counted.`
      : coming <= 0 ? `${n(have)} today, forts not counted: ${n(more)} more to raise.${arsenal}`
      : coming >= more ? `${n(have)} today, forts not counted: ${n(more)} more to come, all on ${more === 1 ? 'its' : 'their'} way already.`
      : `${n(have)} today, forts not counted: ${n(more)} more to come, ${n(coming)} of them on ${coming === 1 ? 'its' : 'their'} way already and ${n(more - coming)} still to raise.${arsenal}`;
  } else if (id === 'trade') {
    const partner = open && !done ? partnerToday(g, nat) : undefined;
    label = `${a.need} trade agreement${a.need === 1 ? '' : 's'} signed`;
    line = done ? `${n(have)} signed.` : `${n(have)} signed today: one more to sign.${partner ? ` ${theName(partner, true)} would sign one today: open TRADE AGREEMENTS.` : ''}`;
  }
  return {
    state: open ? 'open' : end === 1 ? 'won' : 'left', id, title: w.title, text: w.text, label, done, line, place: a.at, laid: a.laid, by: a.by,
    left: Math.max(0, a.by - g.turn + 1), won: g.flags['aim:won'] ?? 0, key: open ? `${a.row.n}:${a.at}:${a.need}:${a.laid}` : '',
  };
}
