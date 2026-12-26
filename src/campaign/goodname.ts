// How other countries see the player (release 2, behind g.flags.goodname, off as shipped).
//
// Brian, 26 December 2026: "how your actions inpacts how others treat you if you keep your word, ect", "how you respond
// and your actions impact how other nations see you as a friend, enemy, or neutral country".
//
// One memory of what the player did (`Deed`), read by every country in the way a small town talks: the one it was done to
// remembers longest, its friends hear of it, his own allies hear of it, and strangers hear a little. Small things fade; a
// betrayal keeps a share of its weight for the whole war. `viewOf` adds the deeds to where a country stands anyway (at war
// with him, in his alliance, leaning one way or the other) and calls the sum a friend, a neutral or an enemy, with its
// reasons in words. Everything a player reads comes out of that one sum, so what is told is what counts.
//
// What it moves, and only toward the player:
//   - his allies' prices and how firmly they stand by a promise (meeting.ts faithIn, secondThoughts);
//   - who listens to his envoys, who trades with him, and a neutral's slow drift (diplomacy.ts);
//   - how readily a computer staff opens a war of its own on him (`nameDeters`; staff.ts and claims.ts by league.ts);
//   - who takes him into an alliance, or follows him out of one (ownroad.ts);
//   - what his word is worth to an enemy at the peace table (`trustIn`: 1 with the switch off).
// Computer countries keep no such book on one another, and none of this gives a staff troops, goods or knowledge.
//
// The deeds are noted where they happen: promises where meeting.ts closes them, a declaration of war in turn.ts
// orderDeclare (his own order; a war that comes to him by another road is no deed of his), a call for help in
// allycalls.ts, leaving an alliance in ownroad.ts, and the rest (a truce kept to its end, a country freed) as a month
// closes (`nameMonth`). With the switch off nothing is read or written.

import data from '../../data/campaign/goodname.json';
import type { Deed, DeedKind, Game, NameBook, Nation } from './types';
import { allied, atWar, bloc, headline, newsName, theName } from './game';
import { friendsOf } from './diplomacy';
import { truceBars } from './parley';

/** `foes`: what a country at war with the ones it was done to makes of it, where that is not what a stranger makes of it. */
interface Row { to: number; friends: number; mates: number; world: number; months: number; keep: number; word?: number; foes?: number }
export const NAME = data as unknown as {
  again: number; againBad: number; deeds: Record<DeedKind, Row>;
  base: { war: number; ally: number; sameFoe: number; foeOfAlly: number; lean: number; friend: number };
  line: { friend: number; enemy: number; stick: number };
  trust: { per: number; least: number; most: number };
  ally: { per: number; least: number; most: number; loyal: number };
  neutral: { court: number; per: number; most: number };
  deter: { friend: number; enemy: number };
  part: { look: number; attack: number; defence: number; raid: number; sea: number; pledge: number; light: number; full: number; after: number; young: number; least: number; floor: number; quiet: number; most: number; apart: number };
  calls: { idle: number; gap: number; base: number; need: number; danger: number; calm: number; wait: number; tide: number };
  help: { from: number; gap: number; months: number; share: number; sore: number };
  credit: { advance: number; iou: number; owe: number; most: number };
  leave: { notice: number; again: number; back: number };
  alone: { young: number; trust: number; ground: number; taken: number; over: number; rest: number };
  says: Record<DeedKind, [string, string]>;
};

/** True where countries remember what the player did: the grand campaign, with the switch on, until its last act. */
export const nameOn = (g: Game): boolean => g.flags.goodname === 1 && g.flags.open === 1 && !((g.flags.dom ?? 0) > 0);

export function setGoodName(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.goodname = 1;
  else {
    delete g.flags.goodname; delete g.flags.ownroad; delete g.goodname;
    // (A call that waits for his answer goes with the book. Switched off in the middle of a pretend Britain's war, China's
    // letter stayed on the table and lapsed two months on into "China called on you for help, and you never answered. Other
    // countries have heard of it." A word he gave to a call stays: it is a promise like any other.)
    const B = g.council;
    if (B?.letters) { B.letters = B.letters.filter((l) => !l.call); if (!B.letters.length) delete B.letters; }
  }
  return (g.flags.goodname === 1) === on;
}
export const goodNameHelp = (g: Game): string => (g.flags.goodname === 1
  ? 'Every country remembers what you do. Keep your word and allies ask for less and neutrals open up; break it and doors close. DIPLOMACY shows who sees you as a friend or an enemy, and why.'
  : 'Off: a country you let down is the only one that remembers it.');

export const nameBook = (g: Game): NameBook => (g.goodname ??= { deeds: [], seen: {} });
const clamp = (x: number, lo: number, hi: number): number => Math.max(lo, Math.min(hi, x));
/** A country as these words say it: Britain, the Soviet Union. */
export const called = (g: Game, nat: string, start = false): string => (nat === 'UK' ? 'Britain' : theName(g.nations[nat], start));

// ---- The deeds ----------------------------------------------------------------------------------------------------

/** Notes something the player did to one country, or to several at once. */
export function note(g: Game, kind: DeedKind, to: string[] = []): void {
  if (!nameOn(g) || !g.human) return;
  const d: Deed = { kind, turn: g.turn };
  const who = to.filter((x) => x !== g.human && g.nations[x]);
  if (who.length) d.to = who;
  nameBook(g).deeds.push(d);
}

/** The countries that count another as a friend by old ties, kept: the ties never change in a war. */
const ties = new Map<string, Set<string>>();
export function friendly(a: string, b: string): boolean {
  let s = ties.get(a);
  if (!s) ties.set(a, (s = new Set(friendsOf(a).map((f) => f.nat))));
  return s.has(b);
}

/** What is left of a deed this month, 0 to 1. */
export function left(g: Game, d: Deed): number {
  const R = NAME.deeds[d.kind];
  return Math.max(R.keep, 1 - (g.turn - d.turn) / R.months, 0);
}

/** Who a country is to a deed: the one it was done to, a friend of that one, an ally of the player's, or a stranger. */
function hears(g: Game, nat: string, d: Deed): 'to' | 'friends' | 'mates' | 'world' {
  if (d.to?.includes(nat)) return 'to';
  const N = g.nations[nat], b = bloc(N);
  if (d.to?.some((x) => friendly(nat, x) || (b !== null && g.nations[x] && bloc(g.nations[x]) === b))) return allied(g, g.human!, nat) ? near(d, 'mates', 'friends') : 'friends';
  return allied(g, g.human!, nat) ? 'mates' : 'world';
}
/** An ally of his that is a friend of the one it was done to counts it by the heavier of the two. */
const near = (d: Deed, a: 'mates' | 'friends', b: 'mates' | 'friends'): 'mates' | 'friends' => (Math.abs(NAME.deeds[d.kind][a]) >= Math.abs(NAME.deeds[d.kind][b]) ? a : b);

// ---- What a country makes of him ----------------------------------------------------------------------------------

export type Regard = 'friend' | 'neutral' | 'enemy';
/** One reason, in words a player reads, and what it weighs. `turn` is the month of the latest deed behind it. */
export interface Reason { say: string; v: number; kind?: DeedKind; turn?: number; own?: 1 }
export interface View { nat: string; v: number; regard: Regard; war: boolean; ally: boolean; why: Reason[]; deeds: number }

const times = (n: number): string => (n === 1 ? '' : n === 2 ? ', twice' : `, ${n} times`);

/** The deeds as one country hears them: the same thing done to the same ones is one reason; each one more of a kind counts less. */
function told(g: Game, nat: string, skip?: (d: Deed) => boolean, word = false): Reason[] {
  const out = new Map<string, Reason & { n: number }>(), seen: Partial<Record<DeedKind, number>> = {};
  const list = g.goodname?.deeds ?? [];
  for (let i = list.length - 1; i >= 0; i--) {
    const d = list[i];
    if (skip?.(d)) continue;
    const R = NAME.deeds[d.kind], who = hears(g, nat, d);
    // (A country at war with the ones he left thinks no less of him for leaving them: it only takes his word for a little less.)
    const foe = !word && R.foes !== undefined && who !== 'to' && !!d.to?.some((x) => g.nations[x]?.alive && atWar(g, nat, x));
    const w = (foe ? R.foes! : R[who]) * left(g, d);
    if (Math.abs(w) < 0.05) continue;
    // (A good turn done over and over is worth less each time; a bad one hardly less: trust is slow to earn and quick to lose.)
    const k = seen[d.kind] ?? 0, v = w * (w < 0 ? NAME.againBad : NAME.again) ** k;
    seen[d.kind] = k + 1;
    const own = who === 'to', name = d.to?.find((x) => x !== nat), key = `${d.kind}:${own ? '' : name ?? ''}`;
    const had = out.get(key);
    if (had) { had.v += v; had.n++; } else out.set(key, { say: NAME.says[d.kind][own ? 0 : 1].replace('{N}', name ? called(g, name, NAME.says[d.kind][1].startsWith('{N}')) : 'a friend'), v, kind: d.kind, turn: d.turn, n: 1, ...(own ? { own: 1 as const } : {}) });
  }
  // (A third form counts in its own words: "You carry your part of the war, twice" said little.)
  return [...out.values()].map(({ n, ...r }) => { const many = n > 1 ? (NAME.says[r.kind!] as string[])[2] : undefined; return { ...r, say: many ? many.replace('{M}', String(n * NAME.part.after)) : r.say + times(n) }; });
}

/** Where a country stands before any deed is counted, in words. */
function stands(g: Game, nat: string): Reason[] {
  const me = g.human!, M = g.nations[me], N = g.nations[nat], B = NAME.base, out: Reason[] = [];
  if (atWar(g, me, nat)) return [{ say: 'You are at war', v: B.war }];
  // (Allied to him alone, where he stands in no alliance: a pretend Japan of 1942 read "It stands in your alliance" of Manchukuo beside "You go your own way".)
  if (allied(g, me, nat)) out.push({ say: bloc(M) ? 'It stands in your alliance' : 'It is your ally', v: B.ally });
  else {
    const foes = N.atWar.filter((e) => g.nations[e]?.alive);
    if (foes.some((e) => M.atWar.includes(e))) out.push({ say: 'It fights an enemy of yours', v: B.sameFoe });
    if (foes.some((e) => allied(g, me, e))) out.push({ say: 'It is at war with an ally of yours', v: B.foeOfAlly });
    const mine = bloc(M), side = mine === 'axis' ? 1 : mine === 'allies' ? -1 : 0;
    if (side && bloc(N) === null && !N.league) {
      const v = N.opinion * side * B.lean;
      if (Math.abs(v) >= 1) out.push({ say: v > 0 ? 'It leans toward your alliance' : 'It leans toward the other side', v });
    }
  }
  if (friendly(me, nat)) out.push({ say: 'An old friendship', v: B.friend });
  return out;
}

/** True for a country that fights one of his allies without being at war with him: the other side in all but name. */
const otherSide = (g: Game, nat: string): boolean => g.nations[nat].atWar.some((e) => g.nations[e]?.alive && allied(g, g.human!, e));

export const regardAt = (v: number, war = false): Regard => (war || v <= NAME.line.enemy ? 'enemy' : v >= NAME.line.friend ? 'friend' : 'neutral');

/** What a country makes of the player this month: the sum, the word for it, and every reason, the heaviest first. */
export function viewOf(g: Game, nat: string): View {
  const me = g.human!, war = atWar(g, me, nat), deeds = told(g, nat), base = stands(g, nat);
  const sum = (xs: Reason[]): number => xs.reduce((s, x) => s + x.v, 0);
  const d = sum(deeds), v = clamp(Math.round(sum(base) + d), -100, 100);
  // (A country that has made up its mind does not change it over a point or two: it keeps its word for him until he is `stick` past the line.)
  const was = g.goodname?.seen[nat], L = NAME.line;
  const regard: Regard = war ? 'enemy' : was === 1 && v >= L.friend - L.stick ? 'friend' : was === -1 && v <= L.enemy + L.stick ? 'enemy' : regardAt(v);
  return { nat, v, regard, war, ally: allied(g, me, nat), why: [...base, ...deeds].sort((a, b) => Math.abs(b.v) - Math.abs(a.v)), deeds: d };
}

/** The word for it alone: 'neutral' while the switch is off. */
export const regardOf = (g: Game, nat: string): Regard => (nameOn(g) && g.human && g.nations[nat] ? viewOf(g, nat).regard : 'neutral');

/** The countries that can have a view of him: alive, on the map, not his own. */
export const viewers = (g: Game): Nation[] => Object.values(g.nations).filter((n) => n.id !== g.human && n.alive && !n.dormant);

// ---- What it moves ------------------------------------------------------------------------------------------------

/** How far a country takes the player's word, 0.5 to 1.25: 1 with nothing said against it, and with the switch off. */
export function trustIn(g: Game, nat: string): number {
  if (!nameOn(g) || !g.human || !g.nations[nat]) return 1;
  const w = told(g, nat, (d) => !NAME.deeds[d.kind].word, true).reduce((s, x) => s + x.v, 0);
  return clamp(1 + w / NAME.trust.per, NAME.trust.least, NAME.trust.most);
}

/** True where an ally sends its goods ahead of something the player has promised to do; false where it waits to see him do it. Always true with the switch off. */
export const paysAhead = (g: Game, nat: string): boolean => !nameOn(g) || trustIn(g, nat) >= NAME.credit.advance;

/** How many favors he can owe his allies at a time: one, and one more for each promise he kept that is still remembered. */
export function credit(g: Game): number {
  const kept = (g.goodname?.deeds ?? []).filter((d) => (d.kind === 'kept' || d.kind === 'answered' || d.kind === 'truceKept') && left(g, d) > 0).length;
  return Math.min(NAME.credit.most, NAME.credit.owe + kept);
}

/** Why an ally takes no promise of a favor from him now, in its own words, or null. `owed`: the allies he owes one already. Null with the switch off. */
export function iouStop(g: Game, nat: string, owed: string[]): string | null {
  if (!nameOn(g) || !g.human) return null;
  if (trustIn(g, nat) < NAME.credit.iou) return 'I have heard what your promises are worth. I take no favor owed from you now.';
  const most = credit(g);
  if (owed.length < most) return null;
  const who = owed.slice(0, 2).map((n) => newsName(g.nations[n])).join(' and ') + (owed.length > 2 ? ' and others' : '');
  return `You owe ${who} a favor already. Pay ${owed.length > 1 ? 'one of those' : 'that'} first: your name is good for ${most === 1 ? 'one' : most} at a time.`;
}

/** What his word is worth to a country he has had nothing to do with: 1 with nothing said for or against it, and with the switch off. */
export function wordAbroad(g: Game): number {
  if (!nameOn(g) || !g.human) return 1;
  const seen: Partial<Record<DeedKind, number>> = {}, list = g.goodname?.deeds ?? [];
  let w = 0;
  for (let i = list.length - 1; i >= 0; i--) {
    const d = list[i], R = NAME.deeds[d.kind];
    if (!R.word) continue;
    const v = R.world * left(g, d), k = seen[d.kind] ?? 0;
    seen[d.kind] = k + 1;
    w += v * (v < 0 ? NAME.againBad : NAME.again) ** k;
  }
  return clamp(1 + w / NAME.trust.per, NAME.trust.least, NAME.trust.most);
}

/** What his name does to the price an ally asks, beside the promises he made to that ally itself (meeting.ts counts those): 1 with the switch off. */
export function nameFaith(g: Game, nat: string): number {
  if (!nameOn(g) || !g.human) return 1;
  const own = (d: Deed): boolean => (d.kind === 'kept' || d.kind === 'broke') && !!d.to?.includes(nat);
  const w = told(g, nat, own).reduce((s, x) => s + x.v, 0);
  return clamp(1 + w / NAME.ally.per, NAME.ally.least, NAME.ally.most);
}
/** How much firmer (or looser) an ally stands by a promise to him: 0 with the switch off. */
export const nameLoyal = (g: Game, nat: string): number => (nameOn(g) && g.human ? (viewOf(g, nat).deeds / 100) * NAME.ally.loyal : 0);

/** Why a country will not hear his envoys, or null where it will. */
export function shutsDoor(g: Game, by: string, nat: string): string | null {
  if (by !== g.human || !nameOn(g)) return null;
  const V = viewOf(g, nat);
  if (V.regard !== 'enemy') return null;
  const why = V.why.find((x) => x.v < 0);
  return `${called(g, nat, true)} sees you as an enemy and hears no envoy of yours.${why ? ` ${why.say}.` : ''}`;
}
/** How far his envoys get with a neutral, against what they would: 1 with the switch off, and for anyone else's. */
export const courtMul = (g: Game, by: string, nat: string): number => (by === g.human && nameOn(g) ? clamp(1 + (viewOf(g, nat).deeds / 100) * NAME.neutral.court, 1 - NAME.neutral.court, 1 + NAME.neutral.court) : 1);
/** The points a neutral's opinion moves this month for what he did, toward his alliance or away from it: 0 with the switch off, and for a player outside both. */
export function nameDrift(g: Game, nat: string): number {
  if (!nameOn(g) || !g.human || nat === g.human) return 0;
  const b = bloc(g.nations[g.human]), side = b === 'axis' ? 1 : b === 'allies' ? -1 : 0;
  return side ? side * clamp(viewOf(g, nat).deeds / NAME.neutral.per, -NAME.neutral.most, NAME.neutral.most) : 0;
}
/** How likely a staff is to open a war of its own on these countries, against what it would be, where the player's is one of them. */
export function nameDeters(g: Game, nat: string, targets: string[]): number {
  if (!nameOn(g) || !g.human || nat === g.human || !targets.includes(g.human)) return 1;
  const r = viewOf(g, nat).regard;
  return r === 'friend' ? NAME.deter.friend : r === 'enemy' ? NAME.deter.enemy : 1;
}

// ---- A war of his own making --------------------------------------------------------------------------------------

/**
 * What a declaration of war by the player would be to the world, read before it is made: a truce broken, an old ally
 * turned on, a war for a country that was attacked, or a blow at a country he had no quarrel with. Null where it is none
 * of these. Nothing is changed.
 */
export function warDeed(g: Game, on: string): { kind: DeedKind; to: string[] } | null {
  const me = g.human;
  if (!me || !nameOn(g) || !g.nations[on]?.alive) return null;
  if (truceBars(g, me, on)) return { kind: 'truceBroke', to: [on] };
  const was = g.goodname?.was?.[on];
  if (was !== undefined && g.turn - was < NAME.leave.again) return { kind: 'turned', to: [on] };
  // (Whoever it has made war on and still fights, and his allies that are at war with it: he goes to war beside them.)
  const beside = Object.values(g.nations).filter((n) => n.alive && n.id !== me && n.id !== on && atWar(g, n.id, on) && (g.flags[`war:${on}:${n.id}`] !== undefined || allied(g, me, n.id))).map((n) => n.id);
  if (beside.length) return { kind: 'came', to: beside };
  // (One that has marched into other countries has given the world a quarrel with it.)
  const fell = Object.values(g.nations).some((n) => !n.alive && n.id !== me && g.flags[`war:${on}:${n.id}`] !== undefined);
  return fell ? null : { kind: 'struck', to: [on] };
}

/** What a declaration would do to his name, for the card that asks him whether he means it: one line, or null. */
export function warName(g: Game, on: string): string | null {
  const d = warDeed(g, on);
  if (!d) return null;
  const who = called(g, on);
  if (d.kind === 'came') { const xs = d.to.map((x) => called(g, x)); return `Your name: ${xs.length > 3 ? `${xs.slice(0, 2).join(', ')} and ${xs.length - 2} others` : list(xs)} will count you a friend for joining ${xs.length === 1 ? 'its' : 'their'} war.`; }
  // (A country at war with an ally of his stands on the other side already: that it would see an enemy in him is no warning.
  // Before, the card for a war on Spain named Slovakia, Hungary and Romania, which were fighting his allies. The largest first.)
  const lost = viewers(g).filter((n) => n.id !== on && !atWar(g, g.human!, n.id) && !otherSide(g, n.id) && viewOf(g, n.id).regard !== 'enemy').sort((a, b) => (b.armyPeak ?? 0) - (a.armyPeak ?? 0) || (a.id < b.id ? -1 : 1));
  // (A question only reads: the deed is laid in the book for the count and taken out again, and a book that was not
  // there before is not left behind, so that looking at the card leaves the save as it was.)
  const was = g.goodname, deeds = nameBook(g).deeds, had = deeds.length;
  deeds.push({ kind: d.kind, to: d.to, turn: g.turn });
  const turned = lost.filter((n) => viewOf(g, n.id).regard === 'enemy').map((n) => called(g, n.id));
  deeds.length = had;
  if (!was) delete g.goodname;
  const what = d.kind === 'truceBroke' ? `You signed a peace with ${who}, and the world will remember that you broke it.` : d.kind === 'turned' ? `${called(g, on, true)} was your ally. The world does not forget that.` : `You have no quarrel with ${who}, and its friends will remember it longest.`;
  return `Your name: ${what}${turned.length ? ` ${turned.length > 4 ? `${turned.slice(0, 3).join(', ')} and ${turned.length - 3} more` : list(turned)} would see you as an enemy.` : ''}`;
}
export const list = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

// ---- As a month closes ----------------------------------------------------------------------------------------------

/** The countries the player stands in a truce with, by the months they were signed (parley.ts's own marks, read only). */
function trucesNow(g: Game): Record<string, number> {
  const out: Record<string, number> = {}, me = g.human!;
  for (const k of Object.keys(g.flags)) if (k.startsWith('parley:truce:')) { const [, , a, b] = k.split(':'); if (a === me) out[b] = g.flags[k]; else if (b === me) out[a] = g.flags[k]; }
  return out;
}

/** The month's deeds that nobody else notes, and what changed in how he is seen, told in one line at the most. */
export function nameMonth(g: Game): void {
  const me = g.human;
  if (!nameOn(g) || !me || !g.nations[me]?.alive) return;
  const B = nameBook(g);
  // A truce that ran its course: he kept it. (One he broke was noted as he broke it, and those countries that came back to war with him broke it themselves.)
  const now = trucesNow(g), had = B.truces ?? {};
  for (const nat of Object.keys(had)) {
    if (now[nat] !== undefined || !g.nations[nat]?.alive || B.deeds.some((d) => d.kind === 'truceBroke' && d.to?.includes(nat) && d.turn >= had[nat])) continue;
    const ran = g.flags[`parley:ran:${[me, nat].sort().join(':')}`] !== undefined;
    if (ran || !atWar(g, me, nat)) note(g, 'truceKept', [nat]);
  }
  if (Object.keys(now).length) B.truces = now; else delete B.truces;
  // Countries his armies set free.
  for (const n of Object.values(g.nations)) if (n.id !== me && n.alive && n.freedOn?.by === me && n.freedOn.turn >= (B.at ?? g.turn) && !B.deeds.some((d) => d.kind === 'freed' && d.to?.includes(n.id) && d.turn >= n.freedOn!.turn)) note(g, 'freed', [n.id]);
  B.at = g.turn;
  B.deeds = B.deeds.filter((d) => left(g, d) > 0);
  tellChange(g, B);
}

/** The one line a month: the country whose view of him changed most, with its reason. Changes that a new war or alliance explains are not told. */
function tellChange(g: Game, B: NameBook): void {
  const first = Object.keys(B.seen).length === 0;
  let best: { V: View; was: Regard; why: Reason; w: number } | null = null;
  for (const n of viewers(g)) {
    const V = viewOf(g, n.id), code = V.regard === 'friend' ? 1 : V.regard === 'enemy' ? -1 : 0, was = B.seen[n.id];
    // (Where it would stand without anything he did. A country that changed sides there, by joining his alliance or a war beside
    // him, did not change its mind over his deeds: "Argentina now counts you as a friend. You carry your part of the war" was told
    // the month Argentina joined the Allies.)
    const bare = V.v - V.deeds, basis = bare >= NAME.line.friend ? 1 : bare <= NAME.line.enemy ? -1 : 0, basisWas = B.based?.[n.id];
    (B.based ??= {})[n.id] = basis;
    // (Nor is it news that a country fighting his allies thinks worse of him.)
    if (was !== undefined && was !== code && !first && !V.war && (basisWas === undefined || basisWas === basis) && !(code < was && otherSide(g, n.id))) {
      // (What he did in the last two months that points the way it went.)
      const up = code > was, why = V.why.filter((x) => x.kind && x.turn! >= g.turn - 2 && x.v > 0 === up).sort((a, b) => Math.abs(b.v) - Math.abs(a.v))[0];
      const w = Math.abs(V.v) + (n.armyPeak ?? 0) / 5 + (V.ally ? 40 : 0) + (why?.own ? 60 : 0);
      if (why && (!best || w > best.w)) best = { V, was: was === 1 ? 'friend' : was === -1 ? 'enemy' : 'neutral', why, w };
      (B.moved ??= {})[n.id] = g.turn;
    }
    B.seen[n.id] = code;
  }
  for (const k of Object.keys(B.seen)) if (!g.nations[k]?.alive) { delete B.seen[k]; if (B.based) delete B.based[k]; }
  if (B.moved) { for (const k of Object.keys(B.moved)) if (g.turn - B.moved[k] > 2) delete B.moved[k]; if (!Object.keys(B.moved).length) delete B.moved; }
  if (!best) return;
  const { V, was, why } = best, who = called(g, V.nat, true);
  const say = V.regard === 'friend' ? 'now counts you as a friend' : V.regard === 'enemy' ? (V.ally ? 'is your ally in name only now' : 'now sees you as an enemy') : was === 'friend' ? (V.ally ? 'has grown cool toward you' : 'no longer counts you as a friend') : 'no longer sees you as an enemy';
  headline(g, V.regard === 'enemy' ? 'event' : 'info', `${who} ${say}. ${why.say}.`, V.nat, undefined, { head: `${newsName(g.nations[V.nat])} ${say}` });
}
