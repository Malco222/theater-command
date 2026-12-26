// MOVE THE ARMY, the shores he could land on (release 2, the campaign's seventh round; src/campaign/goodshores.ts). One row
// for each, with its chance, who would sail, the price, and whether his staff expects them to be still ashore three months
// on. A landing is always his own call, so no button at the page's head orders them all: each row has its own, and the
// order is the one a landing on the map gives. The page is drawn by C++ that knows none of this.

import { dockWords, landReady, quayWords, shoresNow, type GoodShore, type Shores } from '../../../src/campaign/goodshores';
import { fleetName } from '../../../src/campaign/navy';
import { FAIR } from '../../../src/campaign/openground';
import { vowKey } from '../../../src/campaign/promised';
import { planReserves, reservesOf } from '../../../src/campaign/reserves';
import { NIGHT } from '../../../src/campaign/nightpresses';
import { onceHeld, type OnceHeld } from '../../../src/campaign/seafirst';
import { seaWhat, seaWhere } from '../../../src/campaign/sea-words';
import { planSea } from '../../../src/campaign/seareserves';
import { ghostsOf } from '../../../src/campaign/spyreport';
import { orderFleet, orderRebase } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { costWords, reasons, worth } from './moves-attacks';
import { lookRow } from './moves-look';
import { NOT_UP, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** The shores the page shows one by one; the rest are named in one line. */
const ROWS = 5;
/** Shares of the men caught at sea under this are "safe" in words. */
const SAFE = 0.01;
/** From this share on the sea takes so many that the line is a warning. */
const DEAR = 0.1;

const corpsN = (n: number): string => `${n} corps`;
const divs = (n: number): string => { const k = Math.max(1, Math.round(n)); return `${k} division${k === 1 ? '' : 's'}`; };
const men = (n: number): string => (Math.round(n / 100) * 100).toLocaleString('en-US');
const pct = (x: number): number => Math.min(99, Math.max(1, Math.round(x * 100)));
const name = (s: Game, id: number): string => s.regions[id].name;
const names = (s: Game, ids: number[], most = 4): string => listed([...ids.slice(0, most).map((id) => name(s, id)), ...(ids.length > most ? [`${ids.length - most} more`] : [])]);
const chance = (x: GoodShore): string => (x.joins ? 'your side is ashore there' : !x.foes && x.chance >= 1 ? 'nobody seen there' : pct(x.lo) === pct(x.hi) ? `about ${pct(x.chance)}%` : `${pct(x.lo)} to ${pct(x.hi)}%`);

/** "4 corps from Dover against 2 there. Nobody stays behind at Dover." And "to join 2 corps of your side there" where some are ashore already. */
const whoSails = (s: Game, x: GoodShore, open = ''): string => `${corpsN(x.corps.length)} from ${name(s, x.from)}${x.joins ? `, to join ${corpsN(x.joins)} of your side there` : x.foes ? ` against ${x.foes} there` : ''}.${x.guard ? ` ${corpsN(x.guard)} ${x.guard === 1 ? 'stays' : 'stay'} to guard ${name(s, x.from)} against the enemy beside it.` : x.bare && !open && x.thin < 0 ? ` Nobody stays behind at ${name(s, x.from)}.` : ''}`;
/** What the sea takes, and what the fight for the beach is likely to cost. */
function price(x: GoodShore): string {
  const sea = x.risk >= SAFE ? `About ${Math.round(x.risk * 100)}% of the men would be caught at sea.` : 'The crossing is safe today.';
  const cost = costWords(x);
  return `${sea}${x.foes && cost ? ` The beach is likely to cost you ${cost}.` : ''}`;
}
/** Three months on, and the sea behind them. */
export function after(x: GoodShore): { text: string; amber: boolean } {
  const say = x.theirs > 0 ? `Within three months the enemy could bring about ${divs(x.theirs)} there against your ${Math.max(1, Math.round(x.mine))}: ${x.after === 'even' ? 'it could go either way' : x.after === 'lost' ? 'alone they could not hold it. Send more corps after them' : 'your staff expects to hold it'}.`
    : x.after === 'even' ? 'You know of nobody who could throw them back within three months, but you see little of the ground behind the shore.' : 'Nobody could reach them by land within three months.';
  const sea = x.sea === 'contested' ? ' The sea behind them is yours today, but the enemy has ships enough to fight you for it.' : x.sea === 'island' ? ' The enemy can close the sea behind them, and then they live on what they carry.' : '';
  return { text: `${say}${sea}`, amber: x.after !== 'holds' || x.sea !== 'open' };
}

/** `open`: what the landing leaves open where it sails from, in the landing card's own words. */
export function shoreRow(s: Game, up: boolean, x: GoodShore, gain: string, open: string): PageRow {
  const n = x.corps.length, then = after(x), go = s.corps.filter((c) => x.corps.includes(c.id)), dry = x.dockless ? dockWords(s, s.human!, s.regions[x.to], go) : quayWords(s, s.human!, s.regions[x.to], go);
  if (!open && x.thin >= 0) open = `${x.bare ? `Nobody would be left at ${name(s, x.from)}` : `What stays at ${name(s, x.from)} would be weaker than the enemy beside it`}, and the enemy at ${name(s, x.thin)} could take the harbour.`;
  return {
    nat: s.regions[x.to].ctrl, title: `${name(s, x.to)}  \u00B7  ${chance(x)}`,
    lines: [...(gain ? [gain] : []), whoSails(s, x, open), price(x), ...(dry ? [dry] : []), then.text, ...(open ? [open] : [])],
    tones: [...(gain ? [''] : []), '', x.risk >= DEAR ? 'amber' : 'muted', ...(dry ? ['amber'] : []), then.amber ? 'amber' : '', ...(open ? ['amber'] : [])],
    buttons: [
      { label: `LAND ${n} CORPS`, act: `strike:l${x.from}.${x.to}`, ok: up, tip: up ? `Sends ${n === 1 ? 'this corps' : `these ${n} corps`} over the sea to ${name(s, x.to)} now. ${x.foes ? 'The fight for the beach is decided at once.' : x.joins ? 'Nobody bars the beach: your side holds it.' : 'You can see nobody there today.'}` : NOT_UP },
      { label: 'PICK UP THE ARMY', act: `goto:army:${x.from}`, ok: true, tip: `Takes the army at ${name(s, x.from)} in hand. Hold the pointer over ${name(s, x.to)} for the landing's own card, and choose who goes.` },
      { label: 'GO THERE', act: `goto:region:${x.to}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

const cap = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const figure = (x: number): string => Math.round(x).toLocaleString('en-US');
/** A shore he could land on once a fleet of his holds the sea there (seafirst.ts): what the landing would come to then, and the fleet to send first. */
export function fleetRow(s: Game, up: boolean, o: OnceHeld, gain: string): PageRow {
  const x = o.shore, sea = s.seas[o.sea].name, fs = o.fleets.map((id) => s.fleets.find((f) => f.id === id)!), one = fs.length === 1, who = listed(fs.map(fleetName)), then = after(x);
  return {
    nat: s.regions[x.to].ctrl, title: `${name(s, x.to)}  \u00B7  ${chance(x)}, once your ${one ? 'fleet holds' : 'fleets hold'} the sea`,
    lines: [
      ...(gain ? [gain] : []), whoSails(s, x),
      `Today the enemy could close ${seaWhat(sea)} behind them, and no supply ship would come. It has ships and aircraft worth about ${figure(o.foe)} in reach, as far as is known.`,
      `${cap(who)}, worth ${figure(o.worth)}${one ? '' : ' together'}, can be there this month. ${one ? 'It would keep' : 'They would keep'} that sea open, if ${one ? 'it stays' : 'they stay'} while your men are ashore.`,
      then.text,
    ],
    tones: [...(gain ? [''] : []), '', 'amber', '', then.amber ? 'amber' : ''],
    buttons: [
      { label: one ? 'SEND THE FLEET FIRST' : `SEND ${fs.length} FLEETS FIRST`, act: `moves:fleet:${o.sea}:${x.to}:${o.fleets.join('.')}`, ok: up, tip: up ? `${cap(who)} ${one ? 'sails' : 'sail'} to patrol ${seaWhat(sea)} now, and ${one ? 'stays' : 'stay'} there until you order otherwise. The landing itself is your next order.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${x.to}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}
/** SEND THE FLEET FIRST (`moves:fleet:<sea>:<shore>:<fleets>`): each sent as its own page sends it. */
export function fleetFirst(s: Game, part: string[]): { ok: boolean; note: string } {
  const sea = Number(part[2]), to = s.regions[Number(part[3])], ids = (part[4] ?? '').split('.').map(Number);
  const gone = to && s.seas[sea] ? s.fleets.filter((f) => ids.includes(f.id) && orderFleet(s, f.id, sea, 'patrol')) : [];
  if (!gone.length) return { ok: false, note: 'That fleet cannot be sent there now.' };
  return { ok: true, note: `${cap(listed(gone.map(fleetName)))} ${gone.length === 1 ? 'is' : 'are'} on patrol ${seaWhere(s.seas[sea].name)} now. ${to.name} stands on the list of shores. Keep ${gone.length === 1 ? 'the fleet' : 'the fleets'} there while your men are ashore.` };
}

/** BASE IT AT ... (`moves:base:<fleet>:<harbour>`): a fleet too far from a beach of the plan moved to the quay the troops sail from (moves-plan.ts). */
export function baseNearer(s: Game, part: string[]): { ok: boolean; note: string } {
  const f = s.fleets.find((x) => x.id === Number(part[2])), at = s.regions[Number(part[3])];
  if (!f || !at || !orderRebase(s, f.id, at.id)) return { ok: false, note: 'That fleet cannot take a new harbour now.' };
  return { ok: true, note: `${cap(fleetName(f))} ${f.stance === 'passage' ? `is on its way to ${at.name}` : `has its base at ${at.name} now`}. The row of the landing says what it can do from there.` };
}

/** The shores in reach that get no row, and why: those the enemy could take back, those the sea bars, those his men would be thrown back from or cut off at, and those nobody has looked at. */
function unlisted(s: Game, p: Shores): string[] {
  const n = p.strong.length, d = p.dark.length, w = p.wild.length, near = p.wild[0];
  const back = p.poor.filter((x) => x.sea !== 'shut' || x.chance < FAIR), cut = p.poor.filter((x) => !back.includes(x)), k = back.length + cut.length, best = back.reduce((a, b) => (b.chance > a.chance ? b : a), back[0]);
  // (The one where he comes nearest to holding on.)
  const hard = p.strong.reduce((a, b) => (b.theirs - b.mine < a.theirs - a.mine ? b : a), p.strong[0]);
  const not = (before: number): string => `Not listed${before ? ' either' : ''}: `, share = (x: number): number => Math.round(x * 100);
  return [
    // (With what one of them would come to: America of December 1941 read this line for a year and could not tell whether two corps were missing or twenty.)
    ...(n ? [`${not(0)}${names(s, p.strong.map((x) => x.to))}. You could get ashore there, but the enemy could bring more against ${n === 1 ? 'it' : 'them'} within three months than you could hold off${hard.theirs > 0 ? `: at ${name(s, hard.to)} about ${divs(hard.theirs)} against your ${Math.max(1, Math.round(hard.mine))}` : ''}.`] : []),
    ...(w ? [`${not(n)}${names(s, p.wild.map((x) => x.to))}. The crossing is too dangerous today: about ${share(near.risk)}% of the men would be caught at sea${w > 1 ? ` on the way to ${name(s, near.to)}` : ''}.${near.help ? ` What helps most: ${near.help[0].toLowerCase()}${near.help.slice(1)} (then about ${share(near.then)}%).` : ''}`] : []),
    ...(cut.length ? [`${not(n + w)}${names(s, cut.map((x) => x.to))}. Your men could take the beach, but the enemy's ships could close the sea behind them, and you have no fleet in reach that could keep it open.`] : []),
    ...(back.length ? [`${not(n + w + cut.length)}${names(s, back.map((x) => x.to))}. What you could land there today would most likely be thrown back${best.chance >= 0.01 ? `: at ${name(s, best.to)} ${corpsN(best.corps.length)} would have a chance of about ${pct(best.chance)}%` : ''}.`] : []),
    ...(p.dry.length ? [`${not(n + w + k)}${names(s, p.dry)}. A strait on the way there is shut to your supply ships.`] : []),
    ...(d ? [`You cannot see what stands at ${d === 1 ? 'one more shore' : `${d} more shores`} in reach: ${names(s, p.dark)}. Aircraft based near them or agents would show you.`] : []),
  ];
}

export interface ShoreHalf { top: PageButton[]; sections: RoomPage['sections']; head: string }
const NONE: ShoreHalf = { top: [], sections: [], head: '' };

/** The list as the page reads it, kept until something on the map changes (an order, a report, a war). */
type Behind = (ids: number[], to: number) => string;
interface Listed { list: Shores | null; first: OnceHeld[]; open: string[] }
const kept = new WeakMap<Game, { mark: string; now: Listed }>();
function listNow(s: Game, why: Map<number, string>, behind: Behind): Listed {
  let sum = 0;
  for (const c of s.corps) if (!c.dead) sum = (Math.imul(sum, 31) + c.id * 7919 + c.reg * 13 + Math.round(c.ap * 4) + Math.round(c.str * 1000)) | 0;
  for (const f of s.fleets) sum = (Math.imul(sum, 31) + f.id * 7919 + f.zone * 13 + f.stance.length) | 0;
  const mark = [s.turn, sum, s.reports.length, s.regions.reduce((n, r, i) => (r.ctrl === s.human ? (Math.imul(n, 31) + i) | 0 : n), 7), Object.values(s.nations).map((n) => n.atWar.length).join(''), Object.keys(s.flags).length, vowKey(s)].join('|'), had = kept.get(s);
  if (had?.mark === mark) return had.now;
  const told = ghostsOf(s, s.human), list = shoresNow(s, new Set(why.keys()), told), first = list && NIGHT.fleetfirst ? onceHeld(s, list, told) : [];
  const now = { list, first, open: (list?.shores ?? []).slice(0, ROWS).map((x) => behind(x.corps, x.to)) };
  kept.set(s, { mark, now });
  return now;
}

/** The landing on that shore that stands among the shores of this page, from whatever harbour (moves-way.ts, whose row for the same beach names another force); null where none does, or the page has not been read. */
export const shoreAt = (s: Game, to: number): GoodShore | null => kept.get(s)?.now.list?.shores.slice(0, ROWS).find((x) => x.to === to) ?? null;

/**
 * What the sea puts on MOVE THE ARMY: nothing for a country at peace or without ships, and for one that has a front on land only the
 * shores worth a landing. `ways`: the beaches of THE WAY TO an enemy, above it on the page. That plan brings the fleet up by itself, so
 * no fleet is asked for them here (America's July 1945 had Kushiro twice, at 88% there and at 73% here once its fleet held the sea).
 * `planned`: the beaches of his southern army's plan (moves-plan.ts), each with its own force and its own row above.
 */
export function shoreHalf(s: Game, up: boolean, behind: Behind = () => '', ways: readonly number[] = [], planned: readonly number[] = []): ShoreHalf {
  if (!up || !s.human) return NONE;
  const why = reasons(s), { list, first: all, open: opens } = listNow(s, why, behind), first = all.filter((o) => ![...ways, ...planned].includes(o.shore.to));
  if (!list || !list.quays.length) return NONE;
  const rest = (x: GoodShore): boolean => !planned.includes(x.to), dark = list.dark.slice().sort((a, b) => Number(why.has(b)) - Number(why.has(a))), p = { ...list, shores: list.shores.filter(rest), dark: NIGHT.planned ? dark : list.dark }, open = opens.filter((_, i) => rest(list.shores[i]));
  // (Those he plays for first: Japan of May 1942 lacked only Batavia, and it stood among "65 more" behind the Kuskokwim and Bristol Bay.)
  // (A front is where the war is: America of April 1941, with eight corps in Cornwall and no enemy beside its side's ground, was told
  // nothing here, since the page had an eye on Japan's border at Hong Kong, at peace.)
  const land = reservesOf(s), front = !!land && !land.eve && land.fronts.length > 0, n = p.shores.length, more = p.shores.slice(ROWS);
  // (Nor nothing where a large army stands with the enemy's shore across the water, whatever front there is elsewhere: it waits for this list.)
  const waits = !n && front && (planSea(s, planReserves(s))?.poised.length ?? 0) > 0;
  if (!n && !first.length && (front && !waits || !(p.strong.length + p.wild.length + p.dark.length))) return NONE;
  // (Where shores stand on the list already, the line that names the dark ones is enough.)
  const look = n || !NIGHT.agent ? null : lookRow(s, up, p.dark);
  const carry = p.ships >= p.lift ? `Your ships carry ${corpsN(p.lift)} a month.` : p.ships > 0 ? `Your ships can carry ${p.ships} more corps this month.` : 'Your ships are all at sea this month.';
  return {
    top: [], head: n ? `${n === 1 ? 'One shore' : `${n} shores`} you could land on` : first.length ? `${first.length === 1 ? 'One shore' : `${first.length} shores`} you could land on once your fleet holds the sea` : '',
    sections: [{
      heading: `SHORES YOU COULD LAND ON${n ? `  \u00B7  ${n}` : ''}`,
      text: [`${n ? 'Each landing is your own call, so no button orders them all. The chance is your staff\'s estimate, not a promise.' : `Your staff names no shore it would land on ${first.length ? 'before your fleet holds the sea behind it' : 'this month'}.`} ${carry}`, ...unlisted(s, p)].join('\n'),
      rows: [
        ...p.shores.slice(0, ROWS).map((x, i) => shoreRow(s, up, x, worth(s, x.to, why), open[i])),
        ...first.map((o) => fleetRow(s, up, o, worth(s, o.shore.to, why))),
        ...(look ? [look] : []),
        ...(more.length ? [{ nat: '', title: `${more.length} more`, lines: [`${listed(more.map((x) => `${name(s, x.to)} (${chance(x)})`))}.`], buttons: [] }] : []),
      ],
    }],
  };
}

/**
 * For an army that waits for a landing (moves-sea.ts YOUR ARMY WAITS FOR A LANDING): the best of the shores of this page in a sentence or two, or
 * what stands in the way of the one that comes nearest, and what would help most; '' with nobody on a quay.
 */
export function shoreSaid(s: Game): string {
  const list = s.human ? shoresNow(s, new Set(reasons(s).keys()), ghostsOf(s, s.human)) : null;
  if (!list?.quays.length) return '';
  const x = list.shores[0], w = list.wild.reduce((a, b) => (!a || b.risk < a.risk ? b : a), list.wild[0]), hard = list.strong.reduce((a, b) => (!a || b.theirs - b.mine < a.theirs - a.mine ? b : a), list.strong[0]), poor = list.poor.reduce((a, b) => (!a || b.chance > a.chance ? b : a), list.poor[0]);
  if (x) return `The best shore your staff sees is ${name(s, x.to)}${x.joins ? '' : x.foes ? `, with a chance of ${chance(x)}` : ', where nobody is seen'}: ${whoSails(s, x, 'open')} ${price(x)} Open MOVE THE ARMY: it has a button there.`;
  if (w) return `At ${name(s, w.to)} they could get ashore and hold on, but the crossing is too dangerous today: about ${Math.round(w.risk * 100)}% of the men would be caught at sea.${w.help ? ` What helps most: ${w.help[0].toLowerCase()}${w.help.slice(1)} (then about ${Math.round(w.then * 100)}%).` : ''} Open MOVE THE ARMY to see the other shores.`;
  if (hard) return `At ${name(s, hard.to)} they could get ashore, but the enemy could bring about ${divs(hard.theirs)} there within three months against your ${Math.max(1, Math.round(hard.mine))}. Stronger corps, and more of them on one quay, would change that. Open MOVE THE ARMY to see the other shores.`;
  if (poor) return `What you could land at ${name(s, poor.to)} today would most likely be thrown back or cut off. Stronger corps, and a fleet that holds the sea there, would change that. Open MOVE THE ARMY to see the other shores.`;
  return list.dark.length ? `You cannot see what stands at ${names(s, list.dark, 3)}: aircraft based near ${list.dark.length === 1 ? 'it' : 'them'} or agents would show you.` : '';
}

/** LAND N CORPS (`strike:l<from>.<to>`): the row read again, and the landing ordered as one on the map is. */
export function landNow(s: Game, which: string, land: (ids: number[], to: number) => { ok: boolean; note: string }): { ok: boolean; note: string } {
  const [from, to] = which.slice(1).split('.').map(Number), x = s.regions[from] && s.regions[to] ? landReady(s, from, to, ghostsOf(s, s.human)) : null;
  if (!x) return { ok: false, note: `Nobody at ${s.regions[from] ? name(s, from) : 'that harbour'} can sail there now: the troops, the ships or the sea have changed since.` };
  return land(x.corps, to);
}
