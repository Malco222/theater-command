// (Release 2; the campaign playtest of 25 December 2026, finds 37 and 38: "CAIRO IS THREATENED ... Nearest help: 6th
// Australian Division at Bahariya, in reach this month", and a page that began "No corps waits in the rear". Calcutta was
// besieged for seven months by a third of a division, and nothing named who could come.) The towns a row of the chief's list
// calls threatened or besieged, with the help that row names and the order that sends it. The help is danger.ts helpTo, the
// same for the row and for the page; the march is the one a click on the map gives. (Its other halves: moves-page.ts.)
//
// (The playtest of the same day, find 45.) A besieged town whose own garrison can break the ring stands first, with the chance
// of it and the press: Calcutta's division had 84 to 90 chances in a hundred against a ring a third as strong, and freed the town
// for good in four games of four; with the help the page offered instead it stayed besieged in four of four. And help goes to a
// besieged town only where its attack on the ring looks fair, and where its own place is not left to the enemy.

import { allied, ensureSupply, placeName } from '../../../src/campaign/game';
import { helpTo, laysOpen } from '../../../src/campaign/danger';
import { SURE } from '../../../src/campaign/goodattacks';
import { aboutMonths, marchOf, orderMarch, planMarch } from '../../../src/campaign/marches';
import { FAIR } from '../../../src/campaign/openground';
import { inWords } from '../../../src/campaign/rifles';
import { attackOutlook, orderSally, sallyOutlook, whyNotSallyOut, type Outlook } from '../../../src/campaign/turn';
import type { BattleReport, Corps, Game } from '../../../src/campaign/types';
import type { PageHalf } from './moves-page';
import { shipHelpRows } from './moves-ship-help';
import { NOT_UP, cap, listed, type PageRow } from './page-words';

/** The most towns the section lists, the first of the chief's list first. */
const ROWS = 3;

/** A town his list warns of: `words`, that row's sentence; `via`, a province on the enemy's road to it whose troops must stay; `shut`, the enemy is round it already; `near`, a stronger enemy stands beside it (arrived.ts), and `then`, his chance once the help is there; `corps`, whom to send, where the row names them itself (his capital: danger.ts seatGuard); `leave`, places whose last troops do not go to it; `sea`, only ships are asked for it (moves-ship-help.ts). */
export interface HelpTown { region: number; town: string; words: string; via?: number; shut: boolean; near?: true; then?: number; leave?: readonly number[]; sea?: true; corps?: readonly Corps[] }
interface Help { x: HelpTown; go: Corps[]; to: number; from: number; name: string; months: number; bare: '' | 'open' | 'empty'; past: boolean; keep: Corps | null; /** Whether it gets there only once the enemy has moved. */ late: boolean; /** Its attack on the army round a besieged town, as far as the staff can say today. */ ring: Outlook | null }

/** The chance the staff would name: the forecast's own, or its best guess where the enemy is partly a guess. */
const chanceOf = (o: Outlook): number => (o.exact ? o.chance : o.guess);
const pct = (x: number): number => Math.min(99, Math.max(1, Math.round(x * 100)));
/** "about 87%", or "84 to 90%" where the enemy is partly a guess, as the attacks on this page have it. */
const chanceSaid = (o: Outlook): string => (o.exact || pct(o.chanceLo) === pct(o.chanceHi) ? `about ${pct(chanceOf(o))}%` : `${pct(o.chanceLo)} to ${pct(o.chanceHi)}%`);

/** The sortie by which a besieged town's garrison would free it, where its chance is fair; null for any other town, and in a month when it can make none. */
export function breakOut(g: Game, region: number): Outlook | null {
  if (whyNotSallyOut(g, region)) return null;
  const o = sallyOutlook(g, region);
  return o && chanceOf(o) >= FAIR ? o : null;
}
/** Whether that chance is so good that no other help is called for this month. */
const sure = (o: Outlook | null): boolean => !!o && chanceOf(o) >= SURE;
/** "can" of a chance the staff would call safe, "may" of one that is only fair. */
const can = (o: Outlook): string => (sure(o) ? 'can' : 'may');
/** What the chief's list says of it, of `whose` garrison ("Its", "Calcutta's"); null where it cannot. */
export function breakWords(g: Game, region: number, whose: string): { said: string; sure: boolean } | null {
  const o = breakOut(g, region);
  return o && { said: `${whose} garrison ${can(o)} break out by itself, with a chance of ${chanceSaid(o)}: SALLY OUT stands on MOVE THE ARMY and on the town's own card.`, sure: sure(o) };
}

/** His corps in the field at a place that are none of `go`: they fight beside those that come. */
const others = (g: Game, me: string, at: number, go: readonly Corps[]): Corps[] => g.regions[at].units.filter((u) => !u.dead && u.kind !== 'fort' && u.nat === me && !go.includes(u));
/** What the chief's list adds of the help it names for a besieged town: the chance its attack on the ring would have. '' where the staff can't say. */
export function ringWords(g: Game, region: number, help: ReturnType<typeof helpTo>): string {
  if (!help || !g.human) return '';
  const go = help.corps.map((id) => g.corps.find((c) => c.id === id)).filter((c): c is Corps => !!c && !c.dead);
  const o = attackOutlook(g, help.to === region ? go : [...go, ...others(g, g.human, help.to, go)], g.regions[region]);
  return o ? ` Its attack on the ring would have a chance of ${chanceSaid(o)}.` : '';
}

/** "Army of the Alps at Savoy". */
export const corpsAt = (g: Game, c: Corps): string => `${c.name} at ${placeName(g.regions[c.reg].name)}`;

/**
 * The help for one town: null where no army can come, where it is on its way already, where it waits in the rear (`idle`:
 * SEND n CORPS UP sends it, to the places in front of such a town first), and where it stands beside a besieged town with a
 * move in hand (then the attack stands on the list of attacks). To a town that is shut in it marches to the province beside it.
 */
function helpFor(g: Game, me: string, x: HelpTown, seen: Uint8Array, idle: ReadonlySet<number>, towns: readonly HelpTown[]): Help | null {
  if (x.corps) {
    const go = x.corps.filter((c) => !c.dead && marchOf(g, c) !== x.region && planMarch(g, c, x.region).ok), from = [...new Set(go.map((c) => c.reg))];
    if (!go.length) return null;
    const stays = g.regions[from[0]].units.some((u) => !u.dead && u.kind !== 'fort' && allied(g, u.nat, me) && !go.includes(u));
    return { x, go, to: x.region, from: from[0], name: go.length === 1 ? corpsAt(g, go[0]) : `${inWords(go.length)} corps from ${listed(from.map((j) => placeName(g.regions[j].name)))}`, months: 0, bare: from.length > 1 || stays ? '' : laysOpen(g, me, from[0], new Set(go), x.region, seen) ? 'open' : 'empty', past: false, keep: null, late: false, ring: null };
  }
  const h = helpTo(g, me, x.region, x.via === undefined ? [x.region] : [x.region, x.via], seen);
  if (!h || h.region === h.to || (x.shut && h.to === x.region)) return null;
  const all = h.corps.map((id) => g.corps.find((c) => c.id === id)).filter((c): c is Corps => !!c && !c.dead);
  const to = !x.shut && all.every((c) => planMarch(g, c, x.region).ok) ? x.region : h.to;
  let go = all.filter((c) => marchOf(g, c) !== to && planMarch(g, c, to).ok);
  if (!go.length || go.some((c) => idle.has(c.id))) return null;
  // (The playtest of 25 December 2026, find 41: the two corps of Alexandria sent to Cairo left it to the Italians next door.) Of
  // two or more whose place would lie open to the enemy, the lightest stays there.
  const r = g.regions[h.region], open = laysOpen(g, me, h.region, new Set(go), x.region, seen);
  const keep = open && go.length > 1 ? go.reduce((a, c) => (c.divs * c.str < a.divs * a.str ? c : a)) : null;
  if (keep) go = go.filter((c) => c !== keep);
  const stays = r.units.some((u) => !u.dead && u.kind !== 'fort' && allied(g, u.nat, me) && !go.includes(u));
  // (No press of the page's leaves his own capital with nobody in it.)
  if (!stays && h.region === g.nations[me].capital) return null;
  // (Nor with nobody in another town of the same list: Lingayen's corps for Manila, and Manila's for Lingayen. Nor in a goal town
  // with the enemy next door, though the corps that came to it made it safe enough to be off that list.)
  // (The newcomer's night of 26 December 2026: nor some of the troops of a place on that list. The Somme was sent a corps, and
  // the next button took one of its own to Limousin.)
  if (x.near && (towns.some((t) => t.region === h.region) || (!stays && x.leave?.includes(h.region)))) return null;
  // (Find 45: help that could not break the ring, or that left its own place to the enemy, did a besieged town no good.)
  const ring = x.shut ? attackOutlook(g, [...go, ...others(g, me, to, go)], g.regions[x.region]) : null;
  if (x.shut && ((open && !stays) || (ring && chanceOf(ring) < FAIR))) return null;
  const name = !keep ? h.name : go.length === 1 ? `${go[0].name} at ${r.name}` : `${inWords(go.length)} corps of ${h.name.replace(/^.+ corps of /, '')}`;
  return { x, go, to, from: h.region, name, months: h.months, bare: stays ? '' : open ? 'open' : 'empty', past: !!h.past, keep, late: go.some((c) => !planMarch(g, c, to).now), ring };
}

/** Its row: what the chief's list says, what the march costs, and its button. */
function helpRow(g: Game, h: Help, up: boolean): PageRow {
  const n = h.go.length, one = n === 1, to = placeName(g.regions[h.to].name), from = placeName(g.regions[h.from].name);
  const beside = h.to === h.x.region ? '' : h.x.shut ? `${one ? 'It would march' : 'They would march'} to ${to}, beside the town, and attack from there${h.ring ? `, with a chance of ${chanceSaid(h.ring)} as things stand` : ''}.` : `${one ? 'It would march' : 'They would march'} to ${to}, beside the town.`;
  // (Calcutta, April 1942: "1 month by road", and the regiment next door had shut the town in before the help was there, four dice of four.)
  const late = h.late ? `${one ? 'It gets' : 'They get'} there only after the enemy's next move.` : '';
  // (The troops round his capital stay there by the staff's own press, SEND n CORPS UP: this one says what it takes away.)
  const seat = g.human ? g.nations[g.human].capital : -1, gate = seat >= 0 && g.regions[seat].nb.includes(h.from) ? `, on the way to ${placeName(g.regions[seat].name)}, your capital` : '';
  // (Romania, July 1942: "Bessarabia, threatened: It gets there only after the enemy's next move", and the press took an army from the siege of Belgrade.) Who goes, where the words of the list have not named it.
  const who = h.x.words.includes(h.name) || h.x.corps ? '' : `${cap(h.name)} can come.${h.x.then === undefined || h.keep ? '' : ` With ${one ? 'it' : 'them'} there the enemy would have ${h.x.then < 0.01 ? 'no chance' : `a chance of about ${pct(h.x.then)}%`}.`}`;
  const bare = h.bare ? `That leaves nobody at ${from}${gate}${h.bare === 'open' ? ', with the enemy near it' : ''}.` : '', stay = h.keep ? `${h.keep.name} stays at ${from}, with the enemy near it.` : '';
  // (The second night of whole campaigns, 26 December 2026: Nairobi's corps starved, and help was offered it out of Mogadishu.)
  ensureSupply(g);
  const hungry = g.human && !g.supply[g.human]?.[h.to] ? `No supplies would reach ${one ? 'it' : 'them'} at ${to}.` : '';
  return {
    nat: g.regions[h.x.region].ctrl, title: `${h.x.town}  \u00B7  ${h.x.shut ? 'besieged' : 'threatened'}`,
    lines: [h.x.words, who, beside, late, stay, hungry, bare].filter(Boolean), tones: ['', ...(who ? [''] : []), ...(beside ? [''] : []), ...(late ? [''] : []), ...(stay ? [''] : []), ...(hungry ? ['amber'] : []), ...(bare ? ['amber'] : [])],
    buttons: [
      { label: one ? 'SEND THIS ONE' : `SEND THESE ${n}`, act: `moves:help:${h.x.region}`, ok: up, tip: up ? `Orders ${h.name} to march to ${to}, as a click on the map would. ${one ? 'It goes on by itself' : 'They go on by themselves'} as each month opens. Any other order ends the march.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${h.x.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** The row of a garrison that can break the ring itself. The press fights the battle, so the row shows its chance first. */
function breakRow(g: Game, x: HelpTown, o: Outlook): PageRow {
  return {
    nat: g.regions[x.region].ctrl, title: `${x.town}  \u00B7  besieged  \u00B7  its garrison ${can(o)} break out`,
    lines: [`A sortie has a chance of ${chanceSaid(o)} to drive off the army round the town and end the siege. Thrown back, the garrison goes in again with its losses, and can try once a month.`], tones: [''],
    buttons: [
      { label: 'SALLY OUT', act: `moves:sally:${x.region}`, ok: true, tip: `The garrison of ${x.town} attacks the army round the town. The battle is decided at once. The town's own card shows the forces on both sides first.` },
      { label: 'GO THERE', act: `goto:region:${x.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** SALLY OUT pressed on its row; null where the garrison can make no sortie now. */
export const breakOutNow = (g: Game, region: number): BattleReport | null => (breakOut(g, region) ? orderSally(g, region) : null);

/** This half as the bridge puts it on the page: its section, and its words for the page's head. */
export function helpHalf(s: Game, up: boolean, towns: HelpTown[], seen: Uint8Array, idle: ReadonlySet<number>): PageHalf {
  const me = s.human;
  if (!me || !up) return { top: [], sections: [] };
  const all: Help[] = [], out: { x: HelpTown; o: Outlook }[] = [];
  for (const x of towns) { const o = x.shut ? breakOut(s, x.region) : null; if (o) out.push({ x, o }); }
  for (const x of towns.filter((y) => !y.sea).slice(0, ROWS)) {
    if (sure(out.find((y) => y.x === x)?.o ?? null)) continue;
    const h = helpFor(s, me, x, seen, idle, towns);
    if (h && !all.some((y) => y.from === h.from)) all.push(h);
  }
  // (Where no road brings anybody in time, the ships: moves-ship-help.ts.)
  const ships = shipHelpRows(s, up, towns.filter((x) => !x.shut && s.regions[x.region].port && !all.some((h) => h.x === x)).slice(0, ROWS), seen, towns);
  if (!all.length && !out.length && !ships.length) return { top: [], sections: [] };
  const past = all.some((h) => h.past), text = [
    out.length ? `${out.length === 1 ? 'One garrison has' : `${cap(inWords(out.length))} garrisons have`} a fair chance or better to break the ring by ${out.length === 1 ? 'itself' : 'themselves'}.` : '',
    all.length ? `${out.length ? 'For the rest, the' : 'The'} nearest army that can come${all.length > 1 ? ' to each' : ''}${past ? ', but for those whose own place the enemy could then walk into sooner' : ''}. It stands at the front or on guard, so your staff does not send it unasked.` : '',
    ships.length ? `${all.length || out.length ? 'And your' : 'Your'} ships can bring help this month to a town no road brings it to: corps from quiet harbours, that your staff leaves where they stand unless you ask.` : '',
  ].filter(Boolean).join(' ');
  return {
    top: [], head: [out.length ? `${listed(out.map((y) => y.x.town))} ${out.every((y) => sure(y.o)) ? 'can' : 'may'} break the siege alone` : '', all.length || ships.length ? `Help can reach ${listed([...all.map((h) => h.x.town), ...ships.map((x) => x.town)])}` : ''].filter(Boolean).join('. '),
    sections: [{ heading: 'HELP FOR A TOWN IN DANGER', text, rows: [...out.map((y) => breakRow(s, y.x, y.o)), ...all.map((h) => helpRow(s, h, up)), ...ships.map((x) => x.row)] }],
  };
}

/** A press on its button (`moves:help:<province>`): what it did, in one sentence. */
export function sendHelp(s: Game, towns: HelpTown[], region: number, seen: Uint8Array, idle: ReadonlySet<number>): { ok: boolean; note: string } {
  const x = towns.find((t) => t.region === region && !t.sea), h = x && s.human ? helpFor(s, s.human, x, seen, idle, towns) : null;
  if (!h) return { ok: false, note: 'No army can come there now.' };
  const went = h.go.map((c) => ({ c, o: orderMarch(s, c, h.to) })).filter((w) => !w.o.why), n = went.length, to = placeName(s.regions[h.to].name);
  if (!n) return { ok: false, note: 'No army can come there now.' };
  const kept = went.some((w) => w.o.kept), last = Math.max(1, ...went.map((w) => w.o.months));
  // ("Four corps of the army at Mechili is at Tobruk": helpFor names a part of an army so where the rest stays.)
  const be = / corps (of the army|from) /.test(h.name) && !/^one /i.test(h.name) ? 'are' : 'is';
  return { ok: true, note: `${cap(h.name)} ${kept ? `${be} on the road to ${to}, there in ${aboutMonths(last)}` : `${be} at ${to}`}.` };
}
