// (Release 2; the campaign playtest of 25 December 2026, finds 37 and 38: "CAIRO IS THREATENED ... Nearest help: 6th
// Australian Division at Bahariya, in reach this month", and a page that began "No corps waits in the rear". Calcutta was
// besieged for seven months by a third of a division, and nothing named who could come.) The towns a row of the chief's list
// calls threatened or besieged, with the help that row names and the order that sends it. The help is danger.ts helpTo, the
// same for the row and for the page; the march is the one a click on the map gives. (Its other halves: moves-page.ts.)

import { allied, atWar, placeName } from '../../../src/campaign/game';
import { helpTo, laysOpen } from '../../../src/campaign/danger';
import { aboutMonths, marchOf, orderMarch, planMarch } from '../../../src/campaign/marches';
import { inWords } from '../../../src/campaign/rifles';
import type { Corps, Game } from '../../../src/campaign/types';
import type { PageHalf } from './moves-page';
import { NOT_UP, cap, listed, type PageRow } from './page-words';

/** The most towns the section lists, the first of the chief's list first. */
const ROWS = 3;

/** A town his list warns of: `words`, that row's sentence; `via`, a province on the enemy's road to it whose troops must stay; `shut`, the enemy is round it already; `near`, a stronger enemy stands beside it (arrived.ts). */
export interface HelpTown { region: number; town: string; words: string; via?: number; shut: boolean; near?: true }
interface Help { x: HelpTown; go: Corps[]; to: number; from: number; name: string; months: number; bare: '' | 'open' | 'empty'; past: boolean; keep: Corps | null }

const foes = (g: Game, me: string, id: number): boolean => g.regions[id].units.some((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, me));

/**
 * The help for one town: null where no army can come, where it is on its way already, where it waits in the rear (`idle`:
 * SEND n CORPS UP sends it, to the places in front of such a town first), and where it stands beside a besieged town with a
 * move in hand (then the attack stands on the list of attacks). To a town that is shut in it marches to the province beside it.
 */
function helpFor(g: Game, me: string, x: HelpTown, seen: Uint8Array, idle: ReadonlySet<number>, towns: readonly HelpTown[]): Help | null {
  const h = helpTo(g, me, x.region, x.via === undefined ? [x.region] : [x.region, x.via], seen);
  if (!h || h.region === h.to || (x.shut && h.to === x.region)) return null;
  const all = h.corps.map((id) => g.corps.find((c) => c.id === id)).filter((c): c is Corps => !!c && !c.dead);
  const to = !x.shut && all.every((c) => planMarch(g, c, x.region).ok) ? x.region : h.to;
  let go = all.filter((c) => marchOf(g, c) !== to && planMarch(g, c, to).ok);
  if (!go.length || go.some((c) => idle.has(c.id))) return null;
  // (The playtest of 25 December 2026, find 41: the two corps of Alexandria sent to Cairo left it to the Italians next door.) Of
  // two or more whose place would lie open to the enemy, the lightest stays there.
  const r = g.regions[h.region], open = laysOpen(g, me, h.region, new Set(go), [x.region], seen);
  const keep = open && go.length > 1 ? go.reduce((a, c) => (c.divs * c.str < a.divs * a.str ? c : a)) : null;
  if (keep) go = go.filter((c) => c !== keep);
  const stays = r.units.some((u) => !u.dead && u.kind !== 'fort' && allied(g, u.nat, me) && !go.includes(u));
  // (No press of the page's leaves his own capital with nobody in it.)
  if (!stays && h.region === g.nations[me].capital) return null;
  // (Nor with nobody in another town of the same list: Lingayen's corps for Manila, and Manila's for Lingayen.)
  if (!stays && x.near && towns.some((t) => t.region === h.region)) return null;
  const name = !keep ? h.name : go.length === 1 ? `${go[0].name} at ${r.name}` : `${inWords(go.length)} corps of ${h.name}`;
  return { x, go, to, from: h.region, name, months: h.months, bare: stays ? '' : open ? 'open' : 'empty', past: !!h.past, keep };
}

/** Its row: what the chief's list says, what the march costs, and its button. */
function helpRow(g: Game, h: Help, up: boolean): PageRow {
  const n = h.go.length, one = n === 1, to = placeName(g.regions[h.to].name), from = placeName(g.regions[h.from].name);
  const beside = h.to === h.x.region ? '' : h.x.shut ? `${one ? 'It would march' : 'They would march'} to ${to}, beside the town, and attack from there.` : `${one ? 'It would march' : 'They would march'} to ${to}, beside the town.`;
  const bare = h.bare ? `That leaves nobody at ${from}${h.bare === 'open' ? ', with the enemy near it' : ''}.` : '', stay = h.keep ? `${h.keep.name} stays at ${from}, with the enemy near it.` : '';
  return {
    nat: g.regions[h.x.region].ctrl, title: `${h.x.town}  \u00B7  ${h.x.shut ? 'besieged' : 'threatened'}`,
    lines: [h.x.words, beside, stay, bare].filter(Boolean), tones: ['', ...(beside ? [''] : []), ...(stay ? [''] : []), ...(bare ? ['amber'] : [])],
    buttons: [
      { label: one ? 'SEND THIS ONE' : `SEND THESE ${n}`, act: `moves:help:${h.x.region}`, ok: up, tip: up ? `Orders ${h.name} to march to ${to}, as a click on the map would. ${one ? 'It goes on by itself' : 'They go on by themselves'} as each month opens. Any other order ends the march.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${h.x.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** This half as the bridge puts it on the page: its section, and its words for the page's head. */
export function helpHalf(s: Game, up: boolean, towns: HelpTown[], seen: Uint8Array, idle: ReadonlySet<number>): PageHalf {
  const me = s.human;
  if (!me || !up) return { top: [], sections: [] };
  const all: Help[] = [];
  for (const x of towns.slice(0, ROWS)) { const h = helpFor(s, me, x, seen, idle, towns); if (h && !all.some((y) => y.from === h.from)) all.push(h); }
  if (!all.length) return { top: [], sections: [] };
  return {
    top: [], head: `Help can reach ${listed(all.map((h) => h.x.town))}`,
    sections: [{ heading: 'HELP FOR A TOWN IN DANGER', text: `The nearest army that can come${all.length > 1 ? ' to each' : ''}${all.some((h) => h.past) ? ', but for those whose own place the enemy could then walk into' : ''}. It stands at the front or on guard, so your staff does not send it unasked.`, rows: all.map((h) => helpRow(s, h, up)) }],
  };
}

/** A press on its button (`moves:help:<province>`): what it did, in one sentence. */
export function sendHelp(s: Game, towns: HelpTown[], region: number, seen: Uint8Array, idle: ReadonlySet<number>): { ok: boolean; note: string } {
  const x = towns.find((t) => t.region === region), h = x && s.human ? helpFor(s, s.human, x, seen, idle, towns) : null;
  if (!h) return { ok: false, note: 'No army can come there now.' };
  const went = h.go.map((c) => ({ c, o: orderMarch(s, c, h.to) })).filter((w) => !w.o.why), n = went.length, to = placeName(s.regions[h.to].name);
  if (!n) return { ok: false, note: 'No army can come there now.' };
  const kept = went.some((w) => w.o.kept), last = Math.max(1, ...went.map((w) => w.o.months));
  return { ok: true, note: `${cap(h.name)} ${kept ? `is on the road to ${to}, there in ${aboutMonths(last)}` : `is at ${to}`}.` };
}
