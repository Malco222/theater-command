// Floods of one-line news, folded on the way to the reader (release 2; the campaign playtest of 24 December 2026, find
// 6: in October 1940 Germany read twenty lines "Your patience with Argentina is half gone", one a country, and then
// twenty "Argentina mans its frontier"; and the first month of the war, and each autumn, opened with a line a seller).
//
// Where three countries or more send the same kind of news in one month, the reader gets one line that counts them and
// names the first three. One or two keep their own sentences. Display only: the war's own list of news (g.headlines),
// which a save keeps, is never touched, and no rule asks this file anything. So a war saved before it reads folded too.
//
// The kinds are known by the sentences that bargains.ts (openRound, patience), watch.ts (watchMonth) and staffretools.ts
// (old arms bought abroad) write: a change of words there is a change here (tests/news-floods-r2.test.ts holds them together).

import { theName, theWords } from './game';
import type { Game, Headline, Nation } from './types';

/** A line of news as it is read: `all` names every country of a folded one, for a hover. */
export type ReadLine = Headline & { all?: string };

/** From how many lines of one kind in a month they are one. */
export const FLOOD = 3;
/** How many countries a folded line names. */
const NAMED = 3;

interface Kind {
  /** The sentence: `who` the country it is about; `goods` what it sells; `power` whose patience it is. */
  re: RegExp;
  /** The one line for them all: how many, the names, and the power. */
  say: (n: string, names: string, power: string) => string;
}

const KINDS: Kind[] = [
  { re: /^(?<who>.+) is selling (?<goods>.+) for a year\. Click the brass letter .+ to make your offer this month\.$/,
    say: (n, names) => `${n} neutral countries are selling their goods for a year: ${names}. Click the brass letter over a capital on the map to make an offer there this month.` },
  // (Goods take their own verb since the same playtest's small words: "its Swedish iron ore goes", "its Costa Rican
  // exports go", "the Azores go". A war saved before that keeps "goes" for all, and ", whose" in the second: both read here.)
  { re: /^Your patience with (?<who>.+) is half gone: (?<goods>.+) go(?:es)? to your enemies\.$/,
    say: (n, names) => `Your patience with ${n.toLowerCase()} neutral countries is half gone, because they sell to your enemies: ${names}.` },
  { re: /^(?<power>.+) has lost patience with (?<who>.+?)(?:, whose |: )(?<goods>.+) go(?:es)? to its enemies\.$/,
    say: (n, names, power) => `${power} has lost patience with ${n.toLowerCase()} neutral countries, because they sell to its enemies: ${names}.` },
  { re: /^(?<who>.+) mans its frontier: a watch is kept on every road in\.$/,
    say: (n, names) => `${n} neutral countries man their frontiers and keep a watch on every road in: ${names}.` },
  // (staffretools.ts, a small country's staff buying old arms abroad: with Quick building's money at home three and more
  // buy in the war's first month, and their lines pushed the season's sales off the month's card.)
  { re: /^(?<who>.+) has bought (?<goods>.+) from the old stocks of .+, to arrive in .+\. Your army on its border did not go unnoticed\.$/,
    say: (n, names) => `${n} neutral countries have bought old arms abroad, because your armies stand on their borders: ${names}.` },
  { re: /^(?<who>.+) has bought (?<goods>.+) from the old stocks of .+, to arrive in .+\. It is arming against you with what it can get\.$/,
    say: (n, names) => `${n} countries at war with you have bought old arms abroad: ${names}.` },
];

const ONES = ['', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve', 'thirteen', 'fourteen', 'fifteen', 'sixteen', 'seventeen', 'eighteen', 'nineteen'];
const TENS = ['', '', 'twenty', 'thirty', 'forty', 'fifty', 'sixty', 'seventy', 'eighty', 'ninety'];
/** A count at the head of a sentence: "Twenty-one". */
const headCount = (n: number): string => {
  const w = n >= 100 ? String(n) : n < 20 ? ONES[n] : `${TENS[Math.floor(n / 10)]}${n % 10 ? `-${ONES[n % 10]}` : ''}`;
  return w.charAt(0).toUpperCase() + w.slice(1);
};

const listed = (xs: string[]): string => (xs.length < 2 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const bare = (name: string): string => name.replace(/^the /i, '');

/** A corps hit on its way over the sea (navy.ts shipCorps), or several of them in one line (`foldCrossings`). */
export const CROSSED = /^(?<who>.+) loses? (?<men>[\d,]+) men to enemy ships and aircraft on the crossings? to (?<to>.+)\.$/;
/**
 * (The newcomer's night of 26 December 2026: America, April 1942, five corps shipped to Britain at one press, and five rows
 * "XX Corps loses 817 men to enemy ships and aircraft on the crossing to Lancashire".) A country's corps hit at sea in one
 * month are one line, from two on: how many corps, the men together, and where they went, the worst hit first. (`card`: the lines are one
 * month's, those who sailed on his order and those who sailed as the month ended alike.)
 */
function foldCrossings(lines: Headline[], card: boolean): Headline[] {
  const heaps = new Map<string, { h: Headline; men: number; to: string }[]>();
  for (const h of lines) {
    const m = h.arm === 'sea' && !h.head ? CROSSED.exec(h.text)?.groups : undefined;
    if (!m) continue;
    const key = `${card ? '' : h.turn}:${h.nat}`, x = { h, men: Number(m.men.replace(/,/g, '')), to: m.to };
    if (heaps.has(key)) heaps.get(key)!.push(x); else heaps.set(key, [x]);
  }
  const folded = new Map<Headline, Headline | null>();
  for (const xs of heaps.values()) {
    if (xs.length < 2) continue;
    const order = [...xs].sort((a, b) => b.men - a.men), to = [...new Set(order.map((x) => x.to))], some = to.length > NAMED + 1 ? [...to.slice(0, NAMED), `${to.length - NAMED} more places`] : to;
    const text = `${headCount(xs.length)} corps lose ${xs.reduce((n, x) => n + x.men, 0).toLocaleString('en-US')} men to enemy ships and aircraft on the crossing${to.length > 1 ? 's' : ''} to ${listed(some)}.`;
    xs.forEach((x, i) => folded.set(x.h, i ? null : { ...order[0].h, text }));
  }
  return folded.size ? lines.flatMap((h) => { const f = folded.get(h); return f === undefined ? [h] : f ? [f] : []; }) : lines;
}

/** Aircraft that take a new base because the old one is lost, besieged or bombed shut (air.ts fallBack). */
const NEW_BASE = /^(?<why>With .+), (?<who>.+) falls back to airfields in (?<to>.+)\.$/;
/** The same as it is read, folded or not, and a fleet's. */
export const NEW_BASES = /^With .+, .+ (?:falls? back to airfields in|moves its base to) .+\.$/;
/**
 * (The late wars of 26 December 2026: "With the Rhineland lost, 2ª Divisione Aerea falls back to airfields in Lombardy",
 * four times over in a month, one a formation; Britain read 101 such lines in November 1944.) A country's formations that leave
 * one place for one other in a month are one line, from two on.
 */
function foldBases(lines: Headline[], card: boolean): Headline[] {
  const heaps = new Map<string, Headline[]>();
  for (const h of lines) {
    const m = h.kind === 'event' && !h.head && !h.warn ? NEW_BASE.exec(h.text)?.groups : undefined;
    if (!m) continue;
    const key = `${card ? '' : h.turn}:${h.nat}:${m.why}:${m.to}`;
    if (heaps.has(key)) heaps.get(key)!.push(h); else heaps.set(key, [h]);
  }
  const folded = new Map<Headline, Headline | null>();
  for (const xs of heaps.values()) {
    if (xs.length < 2) continue;
    const { why, to } = NEW_BASE.exec(xs[0].text)!.groups!;
    xs.forEach((h, i) => folded.set(h, i ? null : { ...h, text: `${why}, ${headCount(xs.length).toLowerCase()} air units fall back to airfields in ${to}.` }));
  }
  return folded.size ? lines.flatMap((h) => { const f = folded.get(h); return f === undefined ? [h] : f ? [f] : []; }) : lines;
}

/**
 * The month's news with its floods folded, in the same order: a folded line stands where the first of its kind stood.
 * Every other line is the very object that came in. The countries named first are those whose goods have a name of
 * their own (chrome or oil, before "exports"), then those whose own ground is worth most.
 */
export function foldFloods(g: Game, news: Headline[], card = false): ReadLine[] {
  const lines = foldBases(foldCrossings(news, card), card);
  const heaps = new Map<string, { kind: Kind; power: string; at: Headline[]; who: Map<Nation, boolean> }>();
  let byName: Map<string, Nation> | null = null;
  for (const h of lines) {
    if (h.warn || h.head || h.desk || (h.kind !== 'info' && h.kind !== 'event')) continue;
    for (let i = 0; i < KINDS.length; i++) {
      const m = KINDS[i].re.exec(h.text);
      if (!m) continue;
      byName ??= new Map(Object.values(g.nations).map((n) => [bare(n.name), n]));
      const { who, power = '', goods = '' } = m.groups as { who: string; power?: string; goods?: string };
      const n = byName.get(bare(who));
      if (!n) break; // (a country this table does not know by that name: its line stands as it is)
      const key = `${h.turn}:${i}:${power}`;
      let heap = heaps.get(key);
      if (!heap) heaps.set(key, (heap = { kind: KINDS[i], power, at: [], who: new Map() }));
      heap.at.push(h);
      heap.who.set(n, heap.who.get(n) || (goods !== '' && !/ exports$/.test(goods)));
      break;
    }
  }
  const folded = new Map<Headline, ReadLine | null>();
  for (const { kind, power, at, who } of heaps.values()) {
    if (who.size < FLOOD) continue;
    const worth = (n: Nation): number => g.regions.reduce((sum, r) => sum + (r.owner === n.id ? r.vp + r.fac : 0), 0);
    const order = [...who].map(([n, own]) => ({ n, own, worth: worth(n) }))
      .sort((a, b) => Number(b.own) - Number(a.own) || b.worth - a.worth || (a.n.name < b.n.name ? -1 : 1)).map((x) => x.n);
    const names = order.map((n) => theName(n));
    const some = names.length > NAMED + 1 ? `${names.slice(0, NAMED).join(', ')} and ${names.length - NAMED} more` : listed(names);
    const first = at.find((h) => h.region === order[0].capital) ?? at[0], count = headCount(names.length);
    // (its flag and its place on the map are the first country's it names; news told to the player stays the player's)
    const line: ReadLine = { ...first, text: theWords(kind.say(count, some, power)) };
    if (some !== listed(names)) line.all = theWords(kind.say(count, listed(names), power));
    at.forEach((h, i) => folded.set(h, i === 0 ? line : null));
  }
  if (!folded.size) return lines;
  return lines.flatMap((h): ReadLine[] => { const f = folded.get(h); return f === undefined ? [h] : f ? [f] : []; });
}
