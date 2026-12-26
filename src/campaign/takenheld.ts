// Taken ground must be held (release 2, built 22 December 2026, on since Brian chose it that day). Found by playing Japan on the
// whole-world map: once a province was taken it stayed taken with nobody in it, so a player's Japan sent all of its
// army forward, left Peking, Tientsin and Shanghai without a soldier within a hundred kilometres, and overran China
// in a year. The computer's staffs have named garrisons for what they take since November (staff.ts garrisonMonth);
// nothing asked it of a player.
//
// Where this rule reads, a province inside another people's own country, beyond Europe, that stands for some months
// running with no troops of its holder's or his friends' in it or in any province beside it goes back to its people:
// it is its owner's again and the railway through it is blown. One corps so holds its own province and all those
// round it. It reads only who stands where, never the date and never whose country it is, for a player and the
// computer alike. A country that has fallen takes nothing back (its partisans are traits.ts's), an overseas colony is
// not its people's own country, and nobody lives in a desert to take it.
//
// Behind the flag 'takenheld', in the grand campaign at the stops the table names, on the chart that reaches the far
// side. What it keeps are the months counted (`th:<province>`), in the campaign's flags, so a save has no new field.
// With the switch off nothing here is read or written. The numbers are in data/campaign/takenheld.json.

import data from '../../data/campaign/takenheld.json';
import type { Game, Region } from './types';
import { allied, atWar, capture, headline } from './game';
import { stationed } from './far';
import { numberWord } from './navy';
import { cutRail } from './rails';
import { stopOf } from './history';
import { FAR_FIRST, farOn } from './world';

export const TAKEN = data as unknown as { months: number; stops: number[]; bare: string[]; says: Record<string, string> };

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));

const keys: string[] = [];
const key = (id: number): string => (keys[id] ??= `th:${id}`);

/** The switch as set (the options row). */
export const takenSet = (g: Game): boolean => g.flags.takenheld === 1;
/** Switches the rule on or off in a campaign under way. Switched off, the months counted are struck. */
export function setTaken(g: Game, on: boolean): boolean {
  if (on) g.flags.takenheld = 1;
  else {
    delete g.flags.takenheld;
    for (const k of Object.keys(g.flags)) if (k.startsWith('th:')) delete g.flags[k];
  }
  return takenSet(g);
}
/** True where the rule reads. */
export const takenOn = (g: Game): boolean => g.flags.takenheld === 1 && g.flags.open === 1 && TAKEN.stops.includes(stopOf(g)) && farOn(g);

/** Ground its people would take back: inside their own country, held by an enemy of theirs, and lived in. */
export function mustHold(g: Game, r: Region): boolean {
  if (r.id < FAR_FIRST || r.overseas || r.ctrl === r.owner || (r.first ?? r.owner) !== r.owner || TAKEN.bare.includes(r.terrain)) return false;
  return !!g.nations[r.owner]?.alive && atWar(g, r.ctrl, r.owner) && !stationed(g, r);
}

/** True while troops of the holder's or his friends' stand in the province or in one beside it. `but`: a corps left out of the count, with the province it would stand in instead. */
export function heldNow(g: Game, r: Region, but?: { id: number; to: number }): boolean {
  const here = (q: Region): boolean => [...q.units, ...(q.garr ?? [])].some((c) => !c.dead && c.id !== but?.id && (c.nat === r.ctrl || allied(g, r.ctrl, c.nat)));
  return here(r) || r.nb.some((j) => here(g.regions[j])) || (!!but && (but.to === r.id || r.nb.includes(but.to)));
}

/** The months still to run before a province goes back to its people as things stand, 1 being this month's end; null where it does not. */
export function takenLeft(g: Game, r: Region): number | null {
  const n = g.flags[key(r.id)];
  if (n === undefined || !takenOn(g) || !mustHold(g, r) || heldNow(g, r)) return null;
  return TAKEN.months - n;
}

/** The month's opening (diplomacy.ts monthlyDiplomacy): the months are counted, and ground nobody held for long enough goes back. */
export function takenMonth(g: Game): void {
  if (g.flags.takenheld !== 1 || !takenOn(g)) return;
  const back: Region[] = [], cut = new Set<number>();
  for (let id = FAR_FIRST; id < g.regions.length; id++) {
    const r = g.regions[id];
    if (!mustHold(g, r) || heldNow(g, r)) { if (g.flags[key(id)] !== undefined) delete g.flags[key(id)]; continue; }
    const n = (g.flags[key(id)] ?? 0) + 1;
    if (n < TAKEN.months) g.flags[key(id)] = n;
    else { back.push(r); delete g.flags[key(id)]; }
  }
  const told = new Map<string, Region[]>();
  for (const r of back) {
    const from = r.ctrl;
    if (from === g.human || r.owner === g.human) { const k = `${from}>${r.owner}`; told.set(k, [...(told.get(k) ?? []), r]); }
    if (cutRail(g, r.id, 'saboteurs', r.owner)) cut.add(r.id);
    capture(g, r, r.owner, true);
  }
  for (const [k, rs] of told) {
    const [from, owner] = k.split('>'), top = [...rs].sort((a, b) => b.vp - a.vp || a.id - b.id);
    const blown = top.filter((r) => cut.has(r.id)), S = TAKEN.says;
    const rail = !blown.length ? '' : rs.length === 1 ? 'The railway there is blown.' : 'The railways there are blown.';
    const text = fill(from === g.human ? S.back : S.yours, { Adj: g.nations[owner].adj, adj: g.nations[from].adj, places: placesOf(top), months: numberWord(TAKEN.months), rail }).trim();
    headline(g, 'battle', text, owner, top[0].id, { arm: 'land', won: owner, lost: from });
  }
}

/** Names of places in a row: four at most, or three and how many more. */
export function placesOf(rs: Region[]): string {
  const show = rs.length > 4 ? rs.slice(0, 3) : rs, names = show.map((r) => r.name);
  if (rs.length > 4) return `${names.join(', ')} and ${rs.length - 3} other places`;
  return names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0];
}

/**
 * The player's ground that nobody holds, soonest first, and the province where one more corps would hold the most of
 * it (his own or a friend's ground, the first by number where several would do as well). Null where there is none.
 */
export function takenView(g: Game): { bare: { r: Region; left: number }[]; best: { r: Region; n: number } } | null {
  const me = g.human;
  if (!me || !takenOn(g)) return null;
  const bare: { r: Region; left: number }[] = [];
  for (let id = FAR_FIRST; id < g.regions.length; id++) {
    const r = g.regions[id], left = r.ctrl === me ? takenLeft(g, r) : null;
    if (left !== null) bare.push({ r, left });
  }
  if (!bare.length) return null;
  bare.sort((a, b) => a.left - b.left || b.r.vp - a.r.vp || a.r.id - b.r.id);
  const would = new Map<number, number>();
  for (const { r } of bare) for (const j of [r.id, ...r.nb]) if (allied(g, me, g.regions[j].ctrl)) would.set(j, (would.get(j) ?? 0) + 1);
  let at = bare[0].r.id;
  for (const [j, n] of would) if (n > would.get(at)! || (n === would.get(at)! && j < at && n > 1)) at = j;
  return { bare, best: { r: g.regions[at], n: would.get(at)! } };
}

/** The row on the player's list of things to see to, or null. */
export function takenRow(g: Game): { reg: number; t: string; tip: string; tone: number } | null {
  const v = takenView(g);
  if (!v) return null;
  const S = TAKEN.says, first = v.bare.filter((x) => x.left === v.bare[0].left), n = v.bare.length, rest = n - first.length, soon = v.bare[0].left <= 1;
  const gates = v.bare.map((x) => x.r).filter((r) => gateOf(g, r)).slice(0, 3);
  const one = fill(S.one, { PLACE: v.bare[0].r.name.toUpperCase() });
  return {
    reg: v.best.r.id, tone: soon ? 2 : 1,
    t: n > 1 ? fill(S.many, { n }) : one.length <= 34 ? one : S.oneLong,
    tip: fill(soon ? S.now : S.later, { places: placesOf(first.map((x) => x.r)), them: first.length > 1 ? 'them' : 'it' })
      + (rest > 0 ? fill(S.rest, { n: rest, go: rest > 1 ? 'go' : 'goes' }) : '')
      + (n > 1 ? fill(S.best, { place: v.best.r.name, n: v.best.n < n ? v.best.n : n === 2 ? 'both' : `all ${n}` }) : S.bestOne)
      + (gates.length ? fill(gates.length > 1 ? S.gates : S.gate, { places: placesOf(gates) }) : ''),
  };
}

/**
 * Whether a town he took lies beside ground of an enemy: next door is near enough for its people, but does not keep an army out.
 * (Japan played by hand, 26 December 2026: Nanking, beside Shanghai and Wuhu that had gone back to China, was answered as
 * the row said, with a corps next door at Yencheng. The row went, and a month later a Chinese corps walked into the empty city.)
 */
export const gateOf = (g: Game, r: Region): boolean => r.vp > 0 && r.nb.some((j) => { const e = g.regions[j].ctrl; return e !== r.ctrl && atWar(g, e, r.ctrl); });

/** The line on a province's own page while nobody holds it, or ''. */
export function takenCard(g: Game, r: Region): string {
  const left = g.human && r.ctrl === g.human ? takenLeft(g, r) : null;
  return left === null ? '' : fill(TAKEN.says.card, { when: left <= 1 ? 'this' : 'next' });
}
