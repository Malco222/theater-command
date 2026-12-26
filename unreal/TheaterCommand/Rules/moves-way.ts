// MOVE THE ARMY, the way to an enemy overseas (release 2, behind the switch wayover; src/campaign/wayover.ts). For a great
// enemy his army cannot march to: the crossing his staff would take to get at it, who would go, what holds the beach and
// what still bars the way, with one press that names it as his plan and orders the corps to the quay. The landing is
// always his own order: this section prepares it. The page is drawn by C++ that knows none of this.

import { byHand } from '../../../src/campaign/depth';
import { placeName } from '../../../src/campaign/game';
import { plannedCrossing } from '../../../src/campaign/navy';
import { inWords } from '../../../src/campaign/rifles';
import { ghostsOf } from '../../../src/campaign/spyreport';
import type { Game } from '../../../src/campaign/types';
import { dropWay, standing, takeWay, waysOver, type WayOver } from '../../../src/campaign/wayover';
import { WAYOVER, wayOverOn } from '../../../src/campaign/wayoverrule';
import { NOT_UP, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

export interface WayHalf { top: PageButton[]; sections: RoomPage['sections']; head: string }
const NONE: WayHalf = { top: [], sections: [], head: '' };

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
  if (w.kind === 'step') return `No harbour of your side has ${foe.name}'s home shores in reach. ${at(s, w.beach)} is the nearest step, ${seas}: from there those shores are ${count(w.hops, 'sea')} off.`;
  return w.hops === 0 ? `${at(s, w.beach)} is ${foe.name}'s capital, ${seas}.`
    : `From ${at(s, w.beach)} a road leads to ${cap}, ${count(w.hops, 'march', 'marches')} on. It is ${seas}, and the crossing your ships can make most safely.`;
}

/** Who holds the beach, as far as he can see, and what his staff gives a landing by this force. */
function beach(s: Game, w: WayOver): { text: string; tone: string } {
  const b = at(s, w.beach);
  if (!w.seen) return { text: `You cannot see who holds ${b}. Aircraft based near it or agents would show you before you sail.`, tone: 'amber' };
  if (!w.foes) return { text: `You can see nobody at ${b}.`, tone: '' };
  const holds = `${upFirst(corpsN(w.foes))} ${w.foes === 1 ? 'holds' : 'hold'} ${b}, about ${count(Math.max(1, Math.round(w.weight)), 'division')}.`;
  const odds = w.chance === null ? '' : w.chance >= 0.95 ? ' This force would all but certainly get ashore' : w.chance < 0.05 ? ' This force would have no chance against them' : ` Your staff gives this force about ${pct(w.chance)} chances in a hundred of getting ashore`;
  const then = w.after === 'holds' ? ', and expects it to hold what it takes.' : w.after === 'even' ? ', and what comes after could go either way.' : w.after === 'lost' ? ', and expects it to be thrown back into the sea within three months.' : '.';
  return { text: `${holds}${odds}${odds ? then : ''}`, tone: (w.chance ?? 1) < WAYOVER.win || w.after === 'lost' ? 'amber' : '' };
}

/** Who would go and where they stand. */
function force(s: Game, w: WayOver): string {
  const { there, coming, rest } = standing(s, w), all = [...there, ...coming, ...rest], q = at(s, w.quay);
  const stands = !all.length ? '' : there.length === all.length ? ` ${all.length === 1 ? 'It stands' : 'All stand'} at ${q}.`
    : ` ${there.length ? `${upFirst(corpsN(there.length))} ${there.length === 1 ? 'stands' : 'stand'} at ${q}` : `None is at ${q} yet`}${coming.length ? `, ${coming.length === 1 ? 'one is' : `${inWords(coming.length)} are`} on the way` : ''}${rest.length ? `; ${rest.length === all.length ? 'they' : 'the rest'} could be there in ${aboutMonths(w.months)}` : ''}.`;
  return `${upFirst(corpsN(all.length))} would go: ${listed(all.map((c) => c.name))}.${stands} ${w.lift > 0 ? `Your ships carry ${corpsN(w.lift)} a month.` : 'You have no troopships: build them at a shipyard first.'}`;
}

/** The sea and the sky today. */
function crossing(w: WayOver): { text: string; tone: string } {
  const lost = w.risk >= SAFE ? ` As things stand about ${Math.round(w.risk * 100)} in 100 of the men would be caught at sea.` : '';
  // (Where the sea itself is the trouble: whether his fleets together could clear it.)
  const navy = w.barred === 'sea' || w.risk >= WAYOVER.risk ? (w.clear ? ' Your fleets together outweigh what you know of the enemy on the way.' : ' You know of more enemy ships on the way than your fleets could drive off.') : '';
  if (w.barred) return { text: `${w.bar ?? 'The crossing is barred today.'}${lost}${navy}`, tone: 'amber' };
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

function wayRow(s: Game, up: boolean, w: WayOver): PageRow {
  const foe = s.nations[w.foe], b = beach(s, w), sea = crossing(w), { there, rest } = standing(s, w), q = at(s, w.quay), n = rest.length;
  const plan = w.planned ? `This crossing is your plan. ${desks(s, true)}` : desks(s, false);
  const buttons: PageButton[] = [];
  if (!w.planned) buttons.push({ label: 'MAKE THIS THE PLAN', act: `moves:way:${w.quay}.${w.beach}`, ok: up, tip: up ? `Names this crossing as your plan${n ? ` and orders ${n === 1 ? 'the corps' : `the ${inWords(n)} corps`} to ${q}` : ''}. Nobody lands yet: the landing stays your own order, given from ${q} when you are ready.` : NOT_UP });
  else {
    if (n) buttons.push({ label: `SEND ${n} MORE CORPS`, act: `moves:way:${w.quay}.${w.beach}`, ok: up, tip: up ? `Orders ${n === 1 ? 'the corps' : `the ${inWords(n)} corps`} of the force that ${n === 1 ? 'has' : 'have'} no order yet to ${q}.` : NOT_UP });
    buttons.push({ label: 'DROP THE PLAN', act: 'moves:way:drop', ok: up, tip: up ? 'Nothing more is prepared for this crossing. Corps on their way to the quay march on.' : NOT_UP });
  }
  if (there.length) buttons.push({ label: 'PICK UP THE ARMY', act: `goto:army:${w.quay}`, ok: true, tip: `Takes the army at ${q} in hand. Hold the pointer over ${at(s, w.beach)} for the landing's own card, and choose who goes.` });
  buttons.push({ label: 'GO THERE', act: `goto:region:${w.beach}`, ok: true, tip: 'Looks at the beach on the map.' });
  return {
    nat: foe.id, title: `${q} to ${at(s, w.beach)}${w.kind === 'home' && w.hops > 0 ? `  \u00B7  ${count(w.hops, 'march', 'marches')} from ${at(s, foe.capital)}` : w.kind === 'step' ? '  \u00B7  a step on the way' : ''}`,
    lines: [where(s, w), b.text, force(s, w), sea.text, ...(plan ? [plan] : [])],
    tones: ['', b.tone, '', sea.tone, ...(plan ? [w.planned ? 'good' : 'muted'] : [])],
    buttons,
  };
}

/** What a great enemy overseas puts on MOVE THE ARMY: nothing with the switch off, at peace, or where his army can march to every enemy. */
export function wayHalf(s: Game, up: boolean): WayHalf {
  if (!up || !s.human || !wayOverOn(s)) return NONE;
  const ways = waysOver(s, ghostsOf(s, s.human));
  if (!ways.length) return NONE;
  const sections: RoomPage['sections'] = [];
  let head = '';
  for (const w of ways) {
    const foe = s.nations[w.foe], heading = `THE WAY TO ${foe.name.toUpperCase()}`;
    if (!w.fair && !w.planned) {
      // (His staff would not take it: said in a line, with no button to set it going.)
      const why = w.risk >= WAYOVER.risk && !w.clear ? `about ${Math.round(w.risk * 100)} in 100 of the men would be caught at sea, and you know of more enemy ships on the way than your fleets could drive off` : w.after === 'lost' ? 'the force would be thrown back into the sea within three months' : `${corpsN(w.foes)} hold${w.foes === 1 ? 's' : ''} the beach, and the force would not get ashore`;
      sections.push({ heading, text: `Your army cannot march to ${foe.name}, and your staff sees no landing it would make today. The nearest is ${at(s, w.beach)} from ${at(s, w.quay)}: ${why}.`, rows: [] });
      continue;
    }
    head ||= w.planned ? `Your landing at ${at(s, w.beach)} is being prepared` : `A way to ${foe.name} by sea`;
    sections.push({
      heading,
      text: `Your army cannot march to ${foe.name}: it must cross the sea. ${w.planned ? 'This is how your plan stands.' : 'This is the crossing your staff would take.'} The landing itself is always your own order.`,
      rows: [wayRow(s, up, w)],
    });
  }
  return { top: [], sections, head };
}

export interface LandingRow { k: string; t: string; tip: string; cls: string; first?: true; said: string }

/** The list draws a row of this many letters. From this many corps on the quay a landing can go without waiting for the last. */
const TITLE = 34, ENOUGH = 3;

/**
 * The row of the chief's list for the crossing he has made his plan (the playtest of 26 December 2026: America's plan
 * stood nine months, five corps on the quay and nobody seen on the beach, and the list never spoke of it). Ready to
 * sail: it leads the rows with nothing due, and a press takes the army on the quay in hand. Held up by the sky or the
 * sea, or too weak for what stands there: which of them, and who works on it. While fewer than ENOUGH corps stand on the
 * quay and others are still on their way there is nothing for him to do and no row, and without a plan nothing is worked
 * out for it.
 */
export function landingRow(s: Game, up: boolean): LandingRow | null {
  if (!up || !s.human || !wayOverOn(s) || !plannedCrossing(s, s.human)) return null;
  const w = waysOver(s, ghostsOf(s, s.human)).find((x) => x.planned);
  if (!w || w.lift <= 0) return null;
  const { there, coming, rest } = standing(s, w), q = at(s, w.quay), to = at(s, w.beach), look = beach(s, w).text, sea = crossing(w).text;
  if (!there.length || (coming.length && there.length < ENOUGH)) return null;
  const stand = `${upFirst(corpsN(there.length))} ${there.length === 1 ? 'stands' : 'stand'} at ${q} for your landing at ${to}${coming.length ? `, and ${corpsN(coming.length)} more ${coming.length === 1 ? 'is' : 'are'} on the way` : ''}.`;
  const more = rest.length ? ` ${upFirst(corpsN(rest.length))} of the force ${rest.length === 1 ? 'has' : 'have'} no order yet: MOVE THE ARMY sends ${rest.length === 1 ? 'it' : 'them'} at one press.` : '';
  const page = { k: 'page:moves', cls: 'landing' }, open = 'Open MOVE THE ARMY to see the plan or drop it.';
  const waits = w.barred === 'sky' ? 'SKY' : w.barred || (w.risk >= WAYOVER.risk && !w.clear) ? 'SEA' : '';
  if (waits) return { ...page, t: `YOUR LANDING WAITS FOR THE ${waits}`, said: `your landing at ${to} waits for the ${waits.toLowerCase()} (MOVE THE ARMY)`, tip: `${stand} ${sea} ${desks(s, true)}${more} ${open}` };
  if ((w.chance !== null && w.chance < WAYOVER.win) || w.after === 'lost') return { ...page, t: 'YOUR LANDING IS TOO WEAK', said: `your landing at ${to} is too weak (MOVE THE ARMY)`, tip: `${stand} ${look}${more} ${open}` };
  const t = `THE LANDING AT ${to.toUpperCase()} IS READY`;
  return {
    k: `siege:${w.quay}`, cls: 'landing', first: true, t: t.length <= TITLE ? t : 'YOUR LANDING IS READY', said: `your landing at ${to} is ready`,
    tip: `${stand} ${sea} ${look}${more} Click to take the army in hand, and hold the pointer over ${to} for the landing's card. The order to sail is yours.`,
  };
}

/** The crossing his staff would take and he has not made his plan yet, for the end of the row YOUR ARMY IS FAR FROM THE WAR; '' where there is none. */
export function wayOffer(s: Game): string {
  if (!s.human || !wayOverOn(s)) return '';
  const ways = waysOver(s, ghostsOf(s, s.human)), w = ways.some((x) => x.planned) ? undefined : ways.find((x) => x.fair);
  if (!w) return '';
  const foe = s.nations[w.foe], on = w.kind === 'step' ? ', a step on the way' : w.hops > 0 ? `, ${count(w.hops, 'march', 'marches')} from ${at(s, foe.capital)}` : '', n = w.force.length;
  return `Your staff sees a way to ${foe.name} itself: from ${at(s, w.quay)} to ${at(s, w.beach)}${on}.${w.seen ? '' : ` You cannot see yet who holds ${at(s, w.beach)}.`} Open MOVE THE ARMY: MAKE THIS THE PLAN gathers ${corpsN(n)} there at one press.`;
}

/** `moves:way:<quay>.<beach>` (the plan named, the corps sent) and `moves:way:drop`. */
export function wayAct(s: Game, part: string[]): { ok: boolean; note: string } {
  if (!wayOverOn(s)) return { ok: false, note: WAYOVER.says.off };
  if (part[2] === 'drop') return dropWay(s);
  const [quay, to] = (part[2] ?? '').split('.').map(Number);
  if (!s.regions[quay] || !s.regions[to]) return { ok: false, note: 'That crossing is not on the map.' };
  const did = takeWay(s, quay, to, ghostsOf(s, s.human));
  return { ok: did.ok, note: did.note };
}
