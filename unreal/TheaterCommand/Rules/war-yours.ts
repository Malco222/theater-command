// A WAR THAT IS HIS TO JOIN: a card for the month a country his own would follow goes to war, and his does not (release 2;
// the Pacific thread's Australia played by hand, 26 December 2026).
//
// A dominion led by the computer follows its mother country into each new war while the two stand in one alliance; so do
// the countries the Pacific's ties name with one, and Britain and America follow each other against Japan. One in a
// player's hands goes to a new war only when its player says so (world.ts worldMonth, pacific.ts followers). The seat's
// own page says that once, on the first day. In the month itself nothing did: Japan struck Britain in December 1941, the
// month's report led with "Canada, South Africa, Nepal and 1 more are at war with Japan, beside Britain", Australia was
// not among them, and no card and no row of the list told its player that this war waited for his word. Fifteen months
// on his Australia still sat out the Pacific with 23 corps at home. So:
//
//   the card    whose war it is and with whom; who went with it the same day; that his country goes only when he says
//               so, and where he says it; the enemy's divisions and his.
//
//   the row     the campaign thread's (its eighth batch, the same day): a card is read once, so the list keeps the
//               question for the months after it, and lets it go when the news is old or he has joined.
//
// A great power's war is told, and a small country's only beside one in the same month: a dominion is not shown a card for
// each small war of its mother country's. Words only, read from the war as it stands when the month is over: nothing is
// written, and no dice are thrown.
import { allied, atWar, fieldArmy, newsName, sameSide, theName } from '../../../src/campaign/game';
import { majorsOf } from '../../../src/campaign/diplomacy';
import { PACIFIC, japanWarLeads } from '../../../src/campaign/pacific';
import { truceBars } from '../../../src/campaign/parley';
import { motherOf } from '../../../src/campaign/world';
import { turnToDate } from '../../../src/core/ticket';
import type { Game, Headline } from '../../../src/campaign/types';
import { cap, listed } from './page-words';

export interface YoursCard { nat: string; title: string; text: string; more: string; good: boolean; kicker: string; facts: { label: string; value: string }[]; region: number }

/** The countries whose wars would be his own were the computer leading him, each with the enemies it had as he handed the month over. */
export type LedBefore = ReadonlyMap<string, ReadonlySet<string>>;

/** Whose wars he would follow, and against whom: his mother country against anybody, the Pacific's ties against Japan alone. */
function leads(s: Game, me: string): Map<string, 'any' | string> {
  const out = new Map<string, 'any' | string>();
  const J = PACIFIC?.power;
  if (J) for (const lead of japanWarLeads(s, me)) out.set(lead, J);
  const mother = motherOf(s, me);
  if (mother) out.set(mother, 'any');
  return out;
}

export function ledBefore(s: Game, me: string | null): LedBefore {
  const out = new Map<string, ReadonlySet<string>>();
  if (me && s.nations[me]) for (const lead of leads(s, me).keys()) out.set(lead, new Set(s.nations[lead]?.atWar ?? []));
  return out;
}

const divs = (n: number): string => (Math.round(n) === 1 ? 'one division' : Math.round(n) < 1 ? 'less than one division' : `${Math.round(n).toLocaleString('en-US')} divisions`);
const own = (name: string): string => `${name}${/s$/.test(name) ? "'" : "'s"}`;

/** Whether his country, at peace with this enemy of the one it would follow, could go to war with it today. */
const mayJoin = (s: Game, me: string, foe: string): boolean => !(atWar(s, me, foe) || allied(s, me, foe) || sameSide(s, me, foe) || truceBars(s, me, foe));
/** The other countries of his side that are in that war now, the largest army first. */
const besideIn = (s: Game, me: string, lead: string, foe: string): string[] =>
  Object.values(s.nations).filter((n) => n.id !== me && n.id !== lead && n.alive && !n.dormant && atWar(s, n.id, foe) && sameSide(s, me, n.id)).sort((a, b) => fieldArmy(s, b.id) - fieldArmy(s, a.id)).map((n) => n.id);
/** "Canada, Nepal and South Africa", or the first three "and 2 more". */
const few = (s: Game, ids: string[]): string => {
  const named = ids.map((id) => theName(s.nations[id]));
  return ids.length > 4 ? `${named.slice(0, 3).join(', ')} and ${ids.length - 3} more` : listed(named);
};

/**
 * The card of a war that waits for his word, or null: a country he would have followed went to war this month with one
 * he is at peace with and may make war on. The greatest of the new enemies leads the card and the others are named.
 */
export function warYoursCard(s: Game, me: string, was: LedBefore, news: readonly Headline[], month: number): YoursCard | null {
  const I = s.nations[me];
  if (!I?.alive) return null;
  const great = majorsOf(s), named = (id: string): string => theName(s.nations[id]);
  const open: { lead: string; foe: string; army: number }[] = [];
  for (const [lead, whom] of leads(s, me)) {
    const before = was.get(lead);
    // (A lead he took up this month, an alliance joined, had its wars before he came: those were his to weigh then.)
    if (!before) continue;
    for (const foe of s.nations[lead].atWar) {
      const F = s.nations[foe];
      if (before.has(foe) || !F?.alive || F.dormant || (whom !== 'any' && whom !== foe)) continue;
      if (!mayJoin(s, me, foe)) continue;
      if (!open.some((x) => x.foe === foe)) open.push({ lead, foe, army: fieldArmy(s, foe) });
    }
  }
  open.sort((a, b) => Number(great.includes(b.foe)) - Number(great.includes(a.foe)) || b.army - a.army);
  const first = open[0];
  if (!first || !great.includes(first.foe)) return null;
  // (The mother country by the name the month's report gives it: "beside Britain".)
  const { lead, foe } = first, L = newsName(s.nations[lead]), mine = fieldArmy(s, me);
  const declared = (a: string, b: string): boolean => news.some((h) => h.kind === 'war' && h.text.startsWith(`${theName(s.nations[a], true)} declares war on ${named(b)}.`));
  const lines = [declared(foe, lead) ? `${theName(s.nations[foe], true)} has declared war on ${L}.` : declared(lead, foe) ? `${cap(L)} has declared war on ${named(foe)}.` : `${cap(L)} is at war with ${named(foe)}.`];
  // Who went with it: his own side's other countries that are in that war now.
  const beside = besideIn(s, me, lead, foe);
  if (beside.length) lines.push(`${cap(few(s, beside))} ${beside.length === 1 ? 'fights' : 'fight'} ${named(foe)} beside ${L}.`);
  lines.push(`${theName(I, true)} is in your hands, and goes to a new war only when you say so: you are still at peace with ${named(foe)}.`);
  const rest = open.slice(1).filter((x) => x.lead === lead);
  if (rest.length) lines.push(`The same holds for ${own(L)} war with ${listed(rest.map((x) => named(x.foe)))}, which began this month too.`);
  return {
    nat: foe, title: `You are still at peace with ${named(foe)}`.toUpperCase(), kicker: `A war that is yours to join \u00B7 ${turnToDate(month).label}`, good: false,
    text: lines.join(' '),
    more: `To stand with ${L}, declare war on ${named(foe)} in DIPLOMACY. Until you do, or ${named(foe)} does, neither of you attacks the other.`,
    facts: [{ label: cap(own(named(foe))) + ' army', value: divs(first.army) }, { label: 'Your army', value: divs(mine) }],
    region: I.capital,
  };
}

/** How many months the list keeps the question, the month of the card counted. */
const SHOWN = 6;
/**
 * The list's row for such a war, or null: a great power's, declared in the last SHOWN months, which his country could
 * still join. When it began is read from the declaration the war itself keeps, so nothing is written for the row.
 */
export function warYoursRow(s: Game, me: string): { t: string; tip: string; said: string } | null {
  if (!s.nations[me]?.alive) return null;
  const great = majorsOf(s), open: { lead: string; foe: string; since: number; army: number }[] = [];
  for (const [lead, whom] of leads(s, me)) for (const foe of s.nations[lead].atWar) {
    const F = s.nations[foe], since = Math.max(s.flags[`war:${lead}:${foe}`] ?? -Infinity, s.flags[`war:${foe}:${lead}`] ?? -Infinity);
    if (!F?.alive || F.dormant || !great.includes(foe) || (whom !== 'any' && whom !== foe) || s.turn - since > SHOWN || !mayJoin(s, me, foe)) continue;
    open.push({ lead, foe, since, army: fieldArmy(s, foe) });
  }
  const x = open.sort((a, b) => b.since - a.since || b.army - a.army)[0];
  if (!x) return null;
  const L = newsName(s.nations[x.lead]), F = theName(s.nations[x.foe]), beside = besideIn(s, me, x.lead, x.foe), whole = `JOIN ${own(L).toUpperCase()} WAR WITH ${newsName(s.nations[x.foe]).toUpperCase()}?`;
  return {
    t: whole.length <= 34 ? whole : 'A WAR IS YOURS TO JOIN', said: `${own(L)} war with ${F} is yours to join`,
    tip: `${cap(L)} has been at war with ${F} since ${turnToDate(x.since).label}${beside.length ? `, with ${few(s, beside)} beside it` : ''}. ${theName(s.nations[me], true)} goes only when you say so: click to open DIPLOMACY, and declare war on ${F} there. You can also stay out of it.`,
  };
}
