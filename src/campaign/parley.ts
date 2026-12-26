// Peace by asking (release 2; built 15 December 2026, on since Brian chose it on 22 December). Until now a war the
// player fought on the far side of the world ended only when a country fell: there was no way to ask a beaten enemy
// for peace, and no enemy ever offered one. Where this rule reads, a country the computer runs will sign a peace with
// the player once three things read from the map, never from a date, have all held for some months running: it
// cannot come at him by sea, it cannot come at him by land, and it has lost more ground to him than it has taken.
// The player may ask at any time; a country that will sign offers peace itself. Each side keeps what it holds, the
// client states tied to either leave the war with it, and a truce follows in which the other country's staff makes
// no war on the player by any road. Everything is in data/campaign/parley.json; what the rule keeps (the months
// counted, an offer that stands, a truce) is kept in the campaign's flags, so a save has no new field.
// Behind its own switch (the flag 'parley'), and only in the grand campaign before its last act, at the stops that
// keep no book, on the chart that reaches the far side, for a war the player's own country fights against a country
// the computer runs, where Japan is one of the two (at Anything goes with nothing scripted: any war of his, below). With the switch off, or with nobody at the table, nothing here
// is read or written and every war is what it was.

import data from '../../data/campaign/parley.json';
import { flagNames, lookAt } from './look';
import type { Corps, Game, Nation, Region } from './types';
import { allied, atWar, capitalLost, collapseScore, collapseTo, computeSupply, ensureSupply, fieldArmy, goHome, hasRoom, headline, homeLost, natIndex, newsName, newsWeek, relocate, sameSide, theName, theWords } from './game';
import { majorsOf, signPeace, transfer } from './diplomacy';
import { CLIENTS, tiedPair, tieWar } from './far';
import { SIEGE, besiegers, fieldCtrl, siegeRules, siegeSweep } from './siege';
import { fieldRoom, rebaseAir, whyNotBase } from './air';
import { NAVY, fleetPower, sailWay } from './navy';
import { peaceGuardShort } from './heldisles';
import { stopOf } from './history';
import { WORLD, farOn, patronOf } from './world';
import { turnToDate } from '../core/ticket';
import { chartDist2 } from './wrap';
import { CEDE, cedeSet } from './cedepeace';
import { BUDGET, income, worksTakenBack } from './economy';
import { ROUSED, rousedOn } from './roused';
import { SANDBOX, claimKeys, dealtClaim, noScript, rivalOn } from './noscript';
import { peacePurse } from './warpurse';
import { warDecided } from './domination';

interface Rules {
  power: string; stops: number[];
  sea: number; land: number; lead: number; months: number; truce: number; /** (Peace at a price) How many months ahead his list tells him a truce of his runs out (truceEnding). */ warn: number; roused: number;
  sand: { months: number; fleet: number; share: number; held: number; stand: number; tired: number };
  fall: { alarm: number };
  ledger: { shown: number; nil: number };
  names: Record<string, string>;
  far: { sea: [number, string][]; land: [number, string][] };
  says: Record<string, string>;
  after: { quiet: number; says: Record<string, string> };
  every: { near: number; says: Record<string, string> };
}
export const PARLEY = data as unknown as Rules;

const fill = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));
const cap = (s: string): string => (s ? s[0].toUpperCase() + s.slice(1) : s);

// ---- The switch -----------------------------------------------------------------------------------------

/** The switch as set (the options row). */
export const parleySet = (g: Game): boolean => g.flags.parley === 1;
/**
 * Switches Peace by asking on or off in a campaign under way. Switched off, the months counted and any offer that
 * stands are struck (months counted "running" cannot run through months nobody read); a truce already signed stays
 * in the campaign, unread while the switch is off. Switched on, what stood in a war older than the campaign is read at
 * once: a new war has the rule from its first day (the ship list), and what the player wins in that first month counts.
 */
export function setParley(g: Game, on: boolean): boolean {
  if (on) { g.flags.parley = 1; if (parleyOn(g)) layBases(g); }
  else {
    delete g.flags.parley;
    for (const k of Object.keys(g.flags)) if (k.startsWith('parley:n:') || k.startsWith('parley:offer:') || k.startsWith('parley:base:') || k.startsWith('parley:held:') || k.startsWith('parley:why:')) delete g.flags[k];
  }
  return parleySet(g);
}
/** True where Peace by asking itself reads: the switch on, the grand campaign before its last act, a stop that keeps no book, the far side on the chart. */
const askOn = (g: Game): boolean =>
  g.flags.parley === 1 && g.flags.open === 1 && !((g.flags.dom ?? 0) > 0) && PARLEY.stops.includes(stopOf(g)) && farOn(g);
/** True where the talks read at all: by the rule above, or once the great war is over (below). */
export const parleyOn = (g: Game): boolean => askOn(g) || afterOn(g);
/** True where Peace at a price reads (cedepeace.ts, by its own switch): where Peace by asking itself does, and nowhere else. Once the great war is over there too: the dominions sign with Britain in every war, and a truce he breaks keeps every enemy from the table. */
const cedeOn = (g: Game): boolean => cedeSet(g) && askOn(g);

// ---- Once the great war is over ---------------------------------------------------------------------------

// (The small countries' playtest of 25 December 2026, find 13: Turkey, August 1945. The war between the alliances was
// decided, the page said that the victory could be taken and the peace kept, and Turkey was at war with Britain, France
// and five more with no way to end it: the rule above reads Japan's wars, and Britain can always come by sea.)
// Behind a switch of its own (the flag 'afterwar'), on every chart and at every stop: from the month the war between the
// alliances is decided (domination.ts warDecided) the reason for the wars beside it is gone, and every country the
// player still fights will sign. What it asks is read from the map, never from a date:
//   - it wants back the ground he took from it, and hands back what it took from him;
//   - where it holds more of his than he of its, it signs with each side keeping what it holds;
//   - and so it does once its side has taken nothing from him for 'after.quiet' months running: ground he can hold is his.
// A war begun in that month or after it has no such reason to end: there only the last of the three counts. The talks, the
// signing and the truce are the rule's above. Kept in a save: 'parley:after', the month the war was found decided.
const AFTER = 'parley:after';
/** The switch as set (the options row). */
export const afterSet = (g: Game): boolean => g.flags.afterwar === 1;
/** True where it reads: the switch on, the war between the alliances decided, the last act not begun. */
export const afterOn = (g: Game): boolean => g.flags.afterwar === 1 && g.flags[AFTER] !== undefined && g.flags.open === 1 && !((g.flags.dom ?? 0) > 0);
/** Notes the month the war between the alliances is found decided, and strikes the note where great powers are at war again. */
function readAfter(g: Game): void {
  if (!afterSet(g)) return;
  const over = !((g.flags.dom ?? 0) > 0) && !!warDecided(g);
  if (over && g.flags[AFTER] === undefined) g.flags[AFTER] = g.turn;
  else if (!over && g.flags[AFTER] !== undefined) {
    // (Great powers at war again: what was offered because their war was over is offered no more, and said once.)
    delete g.flags[AFTER];
    const gone = strikeOffers(g).filter((y) => g.human && atWar(g, g.human, y));
    if (gone.length && !((g.flags.dom ?? 0) > 0)) say(g, PARLEY.after.says.againHead, fill(PARLEY.after.says.again, { names: names(g, gone) }), gone[0]);
  }
}
/** Strikes every offer that stood only on the great war's end; the countries that had made one. */
function strikeOffers(g: Game): string[] {
  const out: string[] = [];
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:why:') || !(g.flags[k] > 2)) continue;
    delete g.flags[k];
    delete g.flags[k.replace('parley:why:', 'parley:offer:')];
    out.push(k.split(':')[3]);
  }
  return out;
}
/** Switches Peace after the great war on or off in a campaign under way. Switched off, its note and its offers are struck; a truce already signed stays. */
export function setAfterWar(g: Game, on: boolean): boolean {
  if (on) { g.flags.afterwar = 1; readAfter(g); }
  else {
    delete g.flags.afterwar;
    delete g.flags[AFTER];
    strikeOffers(g);
  }
  return afterSet(g);
}
/** True while Peace talks in every war is switched on in this campaign (data/campaign/parley.json, `every`). */
export const anyWarSet = (g: Game): boolean => g.flags.anywar === 1;
/**
 * Switches Peace talks in every war on or off in a campaign under way. Switched on, the ground is counted from that
 * day in the wars it newly reads; switched off, their counts and offers are struck. A truce already signed stays,
 * and so does who signed it for whom.
 */
export function setAnyWar(g: Game, on: boolean): boolean {
  if (on) { g.flags.anywar = 1; if (parleyOn(g)) layBases(g); }
  else {
    delete g.flags.anywar;
    const me = player(g), foes = me && parleyOn(g) ? parleyFoes(g) : [];
    for (const k of Object.keys(g.flags)) {
      if (!k.startsWith('parley:n:') && !k.startsWith('parley:offer:') && !k.startsWith('parley:base:') && !k.startsWith('parley:held:') && !k.startsWith('parley:why:') && !k.startsWith('parley:full:')) continue;
      const [, , x, y] = k.split(':');
      if (!me || x !== me.id || !foes.includes(y)) delete g.flags[k];
    }
  }
  return anyWarSet(g);
}
/** True where a truce is read: one stands on after either switch signed it, also while great powers are at war again. */
const truceOn = (g: Game): boolean => parleyOn(g) || (afterSet(g) && g.flags.open === 1 && !((g.flags.dom ?? 0) > 0));
/** Neither switch on: nothing of this file is read. */
const silent = (g: Game): boolean => g.flags.parley !== 1 && g.flags.afterwar !== 1;

// ---- Where nothing is scripted ----------------------------------------------------------------------------

// (Late December 2026.) At Anything goes with its switch on (noscript.ts) the wars are dealt by the seed and any two
// countries may be in one, so the rule reads every war of the player's own country there, by three numbers of its own
// (parley.json 'sand'). The playtester's Bolivia had the ground its goal named in the second month and then no way to
// end the war for fourteen: Paraguay was not Japan, its one place of any worth was its capital, and no peace was to be had.

/** The months running that all three must hold before a country signs. */
export const parleyNeed = (g: Game): number => (noScript(g) ? PARLEY.sand.months : PARLEY.months);
/** What a province counts for as ground lost or taken: its worth, and where nothing is scripted 1 for a province that has none. */
const worth = (g: Game, r: Region): number => (noScript(g) ? Math.max(1, r.vp || 0) : r.vp || 0);
/** How much more y must have lost than taken: 'lead', and where nothing is scripted a share of all it owns, never less than 1 nor more than 'lead'. */
export function parleyLead(g: Game, y: string): number {
  if (!noScript(g)) return PARLEY.lead;
  let all = 0;
  for (const r of g.regions) if (r.owner === y) all += worth(g, r);
  return Math.max(1, Math.min(PARLEY.lead, Math.round(PARLEY.sand.share * all)));
}

// ---- Who is read ----------------------------------------------------------------------------------------

/** The short name a country goes by in these words: America, Britain, China, the Soviet Union. */
function nameOf(g: Game, id: string, start = false): string {
  const n = g.nations[id];
  if (!n) return id;
  return PARLEY.names[id] ?? (newsName(n) !== n.name ? newsName(n) : theName(n, start));
}

/** The player's own country, where one is at the table and standing. */
function player(g: Game): Nation | null {
  const me = g.human ? g.nations[g.human] : null;
  return me && me.alive && !me.dormant ? me : null;
}

/** True for a war Peace by asking reads: Japan one of the two, or any two where nothing is scripted. */
const plain = (g: Game, x: string, y: string): boolean => askOn(g) && (x === PARLEY.power || y === PARLEY.power || noScript(g));
/** (Peace talks in every war, its own switch, the flag 'anywar'.) True for a war that only that switch brings to the table: any two countries, where the rule above would not read them. */
const wide = (g: Game, x: string, y: string): boolean => anyWarSet(g) && askOn(g) && !plain(g, x, y);
const asked = (g: Game, x: string, y: string): boolean => plain(g, x, y) || wide(g, x, y);
/** True for a war the talks read: the player's country x against a standing country y the computer runs, read by either rule, and no client's war that ends only with its patron's, nor (Peace at a price) a dominion's that ends with its mother country's. */
function covered(g: Game, x: string, y: string): boolean {
  const Y = g.nations[y];
  return !!Y && Y.alive && !Y.dormant && y !== x && y !== g.human && (asked(g, x, y) || afterOn(g)) && atWar(g, x, y) && !tieWar(g, x, y) && !signsWith(g, y, x);
}

/** The countries the rule reads against the player this month, the largest army first. None where it does not read. */
export function parleyFoes(g: Game): string[] {
  if (!parleyOn(g)) return [];
  const me = player(g);
  if (!me) return [];
  return me.atWar.filter((y) => covered(g, me.id, y)).sort((a, b) => g.nations[b].armyPeak - g.nations[a].armyPeak || (a < b ? -1 : 1));
}

// (Peace at a price, cedepeace.ts, with its own switch on; the Pacific playtest of late December 2026, note J38: "Canada,
// Australia and South Africa each want 8 points of their own home ground". A dominion the computer runs signs when its
// mother country does: while the two stand in one alliance it has no talks of its own, its fleets, armies and ground are
// counted with hers, and it leaves the war with her. Never the player's own country. Nobody with the switch off.)
/** The mother country that signs for a dominion, or null. */
function motherOf(g: Game, n: string): string | null {
  if (!cedeOn(g) || n === g.human) return null;
  const m = patronOf(n);
  return m && g.nations[m]?.alive && !g.nations[m].dormant && g.nations[n]?.alive && !g.nations[n].dormant && sameSide(g, n, m) ? m : null;
}
/** True for a dominion at war with x beside its mother country: its war ends with hers. */
const signsWith = (g: Game, n: string, x: string): boolean => { const m = headOf(g, n, x); return !!m && m !== x && atWar(g, n, x) && atWar(g, m, x); };
/** Which landmass each province lies on (provinces joined by land), counted once for a map. */
const LANDS = new WeakMap<Region[], Int32Array>();
function landsOf(g: Game): Int32Array {
  let of = LANDS.get(g.regions);
  if (of && of.length === g.regions.length) return of;
  of = new Int32Array(g.regions.length).fill(-1);
  let n = 0;
  for (const r of g.regions) {
    if (of[r.id] >= 0) continue;
    const q = [r.id];
    of[r.id] = n;
    for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (of[j] < 0) { of[j] = n; q.push(j); }
    n++;
  }
  LANDS.set(g.regions, of);
  return of;
}
/**
 * (Peace talks in every war.) The great power a lesser country answers to in its war with `foe`, in a war only that
 * switch brings to the table. Of the great powers of its own alliance at war with `foe`: the one it followed into the
 * war (world.json, `follow`: Nepal and Britain); else, of those whose capital lies on its own landmass and not much
 * farther from its own than the nearest of them all (parley.json, every.near), the one whose army was the largest
 * (Romania and Germany, though Rome is nearer; Brazil and America, not the Soviet Union); else the one whose capital
 * is nearest its own (Siam and Japan, Cuba and America). It has no talks of its own while such a one stands: it signs
 * when that one does, as a dominion signs with its mother country. Null for a great power, for the player's own
 * country, for a country in no alliance, and where no great power of its alliance fights `foe`.
 */
function leaderOf(g: Game, n: string, foe: string): string | null {
  if (n === g.human || !wide(g, n, foe)) return null;
  const majors = majorsOf(g), N = g.nations[n];
  if (majors.includes(n) || !N?.alive || N.dormant || !atWar(g, n, foe)) return null;
  const can = majors.filter((id) => { const m = g.nations[id]; return !!m?.alive && !m.dormant && id !== foe && sameSide(g, n, id) && atWar(g, id, foe); });
  if (can.length < 2) return can[0] ?? null;
  const led = WORLD.follow?.[n];
  if (led && can.includes(led)) return led;
  const home = g.regions[N.capital], seat = (id: string): Region | undefined => g.regions[g.nations[id].capital];
  if (!home) return can.sort((a, b) => g.nations[b].armyPeak - g.nations[a].armyPeak || (a < b ? -1 : 1))[0];
  const far = (id: string): number => { const c = seat(id); return c ? Math.sqrt(chartDist2(g, home, c)) : Infinity; };
  const nearest = Math.min(...can.map(far)), lands = landsOf(g);
  const near = can.filter((id) => { const c = seat(id); return !!c && lands[c.id] === lands[home.id] && far(id) <= nearest * PARLEY.every.near; });
  if (near.length) return near.sort((a, b) => g.nations[b].armyPeak - g.nations[a].armyPeak || (a < b ? -1 : 1))[0];
  return can.sort((a, b) => far(a) - far(b) || (a < b ? -1 : 1))[0];
}
/** Who signs for a country in its war with `foe`: a dominion's mother country, a lesser ally's great power (leaderOf), or null. */
const headOf = (g: Game, n: string, foe: string): string | null => motherOf(g, n) ?? leaderOf(g, n, foe);
/**
 * True where n signs with p in p's war with `foe`: p's dominion, or (Peace talks in every war) a lesser ally that
 * answers to p in a war only that switch brings to the table. In a war the talks read without it (one with Japan in
 * it, any war at Anything goes) nobody is added to a great power's side: who signs with whom there is as it was.
 */
const follows = (g: Game, n: string, p: string, foe: string): boolean => { const m = motherOf(g, n); return m ? m === p : wide(g, p, foe) && leaderOf(g, n, foe) === p; };
/** The dominions, and the lesser allies (follows), that sign with p in its war with `foe`, by the largest army. */
const led = (g: Game, p: string, foe: string): string[] =>
  (cedeOn(g) || wide(g, p, foe) ? Object.values(g.nations).filter((n) => follows(g, n.id, p, foe) && signsWith(g, n.id, foe)).sort((a, b) => b.armyPeak - a.armyPeak || (a.id < b.id ? -1 : 1)).map((n) => n.id) : []);
/** p and the dominions that sign with it against `foe`: whose fleets and whose own ground are counted as p's. */
const folk = (g: Game, p: string, foe: string): Set<string> => new Set([p, ...led(g, p, foe)]);

/** A country and the client states tied to it (far.ts), and the dominions that sign with it: they fight beside it and leave a war with it. */
function camp(g: Game, p: string, foe?: string): string[] {
  const out = [p];
  for (const [c, row] of Object.entries(CLIENTS)) if (row.patron === p && g.nations[c]?.alive && tiedPair(g, c, p)) out.push(c);
  if (cedeOn(g)) for (const n of Object.keys(g.nations)) if (motherOf(g, n) === p) out.push(n);
  // (Peace talks in every war: the lesser allies that sign with it in its war with `foe`.)
  if (foe !== undefined && wide(g, p, foe)) for (const n of Object.keys(g.nations)) if (!out.includes(n) && follows(g, n, p, foe)) out.push(n);
  return out;
}

/** The country that answers for one: a client state's patron while their tie holds, a dominion's mother country (motherOf), else itself. */
function principal(g: Game, n: string): string {
  const p = CLIENTS[n]?.patron;
  return p && tiedPair(g, n, p) ? p : motherOf(g, n) ?? n;
}

/** One's side in its war with `foe`, for whose hands ground is in: itself, and every country of its alliance or tied to it that is at war with `foe` too. */
function side(g: Game, p: string, foe: string): Set<string> {
  const out = new Set<string>([p]);
  for (const n of Object.values(g.nations)) if (n.id !== p && n.id !== foe && (sameSide(g, n.id, p) || tiedPair(g, n.id, p)) && atWar(g, n.id, foe)) out.add(n.id);
  return out;
}

// ---- The three conditions -------------------------------------------------------------------------------

/** The fighting power of a country's own fleets, summed (navy.ts fleetPower). */
function seaPower(g: Game, nat: string): number {
  let p = 0;
  for (const f of g.fleets) if (f.nat === nat) p += fleetPower(g, f);
  return p;
}

/**
 * By sea: what y's fleets and x's are worth. Met where y has none, or at most 'sea' of x's. Where nothing is scripted
 * it is met too where y's navy is worth less than 'sand.fleet' (a few small ships carry no army over), and where x
 * holds no province on any sea (nobody comes at Bolivia by sea, whatever Chile has afloat).
 */
export function parleySea(g: Game, x: string, y: string): { his: number; yours: number; met: boolean } {
  const L = lookAt(g);
  return L ? L.once(`parley:sea:${x}:${y}`, () => seaNow(g, x, y)) : seaNow(g, x, y);
}
function seaNow(g: Game, x: string, y: string): { his: number; yours: number; met: boolean } {
  const fleets = (p: string, foe: string): number => led(g, p, foe).reduce((t, n) => t + seaPower(g, n), seaPower(g, p));
  const his = fleets(y, x), yours = fleets(x, y);
  const safe = noScript(g) && (his < PARLEY.sand.fleet || !g.regions.some((r) => r.ctrl === x && r.seas.length > 0));
  return { his, yours, met: his <= 0 || his <= PARLEY.sea * yours || safe };
}

/**
 * By land: where the two armies are in touch, and what each has there. An army's reach is the ground it holds in
 * the field (siege.ts fieldCtrl) and wherever its corps stand, its own and those of a client state tied to it that
 * is in this war; two provinces are in touch where they are the same province (a siege) or neighbours. `his` is
 * y's divisions times their strength in its provinces in touch, `yours` the same for x. Met where nothing is in
 * touch, or his is at most 'land' of yours.
 */
export function parleyLand(g: Game, x: string, y: string): { touch: boolean; his: number; yours: number; met: boolean } {
  const L = lookAt(g);
  return L ? L.once(`parley:land:${x}:${y}`, () => landNow(g, x, y)) : landNow(g, x, y);
}
function landNow(g: Game, x: string, y: string): { touch: boolean; his: number; yours: number; met: boolean } {
  const cx = camp(g, x, y).filter((c) => c === x || atWar(g, c, y)), cy = camp(g, y, x).filter((c) => c === y || atWar(g, c, x));
  const N = g.regions.length;
  const reach = (who: string[]): Uint8Array => {
    const a = new Uint8Array(N);
    for (const r of g.regions) if (who.includes(fieldCtrl(g, r))) a[r.id] = 1;
    for (const c of g.corps) if (!c.dead && c.kind !== 'fort' && who.includes(c.nat) && g.regions[c.reg]) a[c.reg] = 1;
    return a;
  };
  const X = reach(cx), Y = reach(cy);
  const tx = new Uint8Array(N), ty = new Uint8Array(N);
  let touch = false;
  for (let i = 0; i < N; i++) {
    if (!X[i]) continue;
    if (Y[i]) { tx[i] = 1; ty[i] = 1; touch = true; }
    for (const j of g.regions[i].nb) if (Y[j]) { tx[i] = 1; ty[j] = 1; touch = true; }
  }
  let his = 0, yours = 0;
  if (touch) {
    for (const c of g.corps) {
      if (c.dead || c.kind === 'fort' || !g.regions[c.reg]) continue;
      if (ty[c.reg] && cy.includes(c.nat)) his += c.divs * c.str;
      else if (tx[c.reg] && cx.includes(c.nat)) yours += c.divs * c.str;
    }
  }
  return { touch, his, yours, met: !touch || his <= PARLEY.land * yours };
}

const bKey = (x: string, y: string): string => `parley:base:${x}:${y}`;

/**
 * What stood between the two before their war was this campaign's to count. A war declared in the campaign (game.ts
 * declareWar notes its month) starts from nothing. A war older than the campaign, as Japan's in China is on the first
 * day, starts from the lead as the rule first read it (layBases keeps it): the ground Japan held in China before the
 * first month is no ground China has lost in the war the player fights, and without this China's condition would be
 * met before a shot is fired (the helper's finding, 15 December 2026). Until the rule has read such a war once,
 * nothing counts.
 */
function groundBefore(g: Game, x: string, y: string, lead: number): number {
  if (!parleyOld(g, x, y)) return 0;
  return g.flags[bKey(x, y)] ?? lead;
}
/** True where the war between the two is older than the campaign: nobody declared it in a month of this one. */
export const parleyOld = (g: Game, x: string, y: string): boolean =>
  g.flags[`war:${x}:${y}`] === undefined && g.flags[`war:${y}:${x}`] === undefined;

/**
 * Ground: the worth of the ground y owned that x's side holds ('lost'), and of the ground x owned that y's side
 * holds ('taken'), and what of that lead stood before the war was this campaign's ('before', groundBefore). Met where
 * lost less taken, less what stood before, is at least 'lead' (parleyLead: less for a small country where nothing is scripted).
 */
export function parleyGround(g: Game, x: string, y: string): { lost: number; taken: number; before: number; met: boolean } {
  const L = lookAt(g);
  return L ? L.once(`parley:ground:${x}:${y}`, () => groundNow(g, x, y)) : groundNow(g, x, y);
}
function groundNow(g: Game, x: string, y: string): { lost: number; taken: number; before: number; met: boolean } {
  const sx = side(g, x, y), sy = side(g, y, x), ox = folk(g, x, y), oy = folk(g, y, x);
  let lost = 0, taken = 0;
  for (const r of g.regions) {
    const w = worth(g, r);
    if (!w || r.ctrl === r.owner) continue;
    if (oy.has(r.owner) && sx.has(r.ctrl)) lost += w;
    else if (ox.has(r.owner) && sy.has(r.ctrl)) taken += w;
  }
  const before = groundBefore(g, x, y, lost - taken);
  return { lost, taken, before, met: lost - taken - before >= parleyLead(g, y) };
}

/** Notes, for each war of the player's that is older than the campaign and was not read before, the lead as it stands: that is what stood before. */
function layBases(g: Game): void {
  const me = player(g);
  if (!me) return;
  for (const y of parleyFoes(g)) {
    if (g.flags[bKey(me.id, y)] !== undefined || !asked(g, me.id, y) || !parleyOld(g, me.id, y)) continue;
    const was = parleyGround(g, me.id, y);
    g.flags[bKey(me.id, y)] = was.lost - was.taken;
  }
}

/** The three conditions as they stand now, of country y against country x. */
export interface ParleyRead { sea: boolean; land: boolean; ground: boolean; all: boolean }
export function parleyRead(g: Game, x: string, y: string): ParleyRead {
  const sea = parleySea(g, x, y).met, land = parleyLand(g, x, y).met, ground = parleyGround(g, x, y).met;
  return { sea, land, ground, all: sea && land && ground };
}

// ---- The months counted, and who will sign --------------------------------------------------------------

const nKey = (x: string, y: string): string => `parley:n:${x}:${y}`;
const oKey = (x: string, y: string): string => `parley:offer:${x}:${y}`;
const tKey = (a: string, b: string): string => (a < b ? `parley:truce:${a}:${b}` : `parley:truce:${b}:${a}`);
const hKey = (x: string, y: string): string => `parley:held:${x}:${y}`;
const wKey = (x: string, y: string): string => `parley:why:${x}:${y}`;
const fKey = (x: string, y: string): string => `parley:full:${x}:${y}`;
const brokeKey = (x: string): string => `parley:broke:${x}`;
/** (Peace at a price.) A peace the player gave ground for is kept as `cede:paid:<a>:<b>`, the two codes sorted, while its truce runs (wordHolds). */
const paidKey = (a: string, b: string): string => (a < b ? `cede:paid:${a}:${b}` : `cede:paid:${b}:${a}`);
const ranKey = (a: string, b: string): string => (a < b ? `parley:ran:${a}:${b}` : `parley:ran:${b}:${a}`);
/** (Peace at a price.) The month from which an enemy signs with x again after x broke a truce, or null where nothing keeps one from it. */
function brokeTill(g: Game, x: string): number | null {
  const at = cedeOn(g) ? g.flags[brokeKey(x)] : undefined;
  return at !== undefined && g.turn < at + CEDE.broke ? at + CEDE.broke : null;
}
const monthOf = (turn: number): string => turnToDate(turn).label;

// ---- A war over a claim (where nothing is scripted) ---------------------------------------------------------
// (Late December 2026.) At Anything goes a neighbour may march on the player for a province it claims (claims.ts,
// sandclaims.ts). Between two countries the computer runs such a war ends by treaty once the claimant has held the
// ground for a season. The player's did not end at all unless he won it: tried in 40 seats, a player who lost the
// province lost the country after it, some within two months. So the claimant offers him what it would sign with
// anybody, and sooner (as its own month ends, the month it takes the ground: 'held'): the province it claimed and nothing
// more, everything else either side has taken going back; and where its war is 'tired' months old with nothing of his
// in its hands, a peace for no ground. He may take it or fight on. And while it fights him alone, its army attacks
// nothing of his but that province and stands on it for 'stand' months (claimAims): Iraq took Buraida, which it claimed,
// and Riyadh the month after, before Saudi Arabia's player had a turn to answer; Manchukuo did the same to Mongolia.

/** What a neighbour that marched for a claim would sign for today: the ground it claimed ('claim') or nothing ('tired'). */
/** (Once the great war is over: for the ground he took from it, handed back, 'back'; 'stand', each side keeping what it holds, only marks an offer.) */
export interface ParleySettle { kind: 'claim' | 'tired' | 'back' | 'stand'; id: string; ground: Region[] }
const kinds: ParleySettle['kind'][] = ['claim', 'tired', 'back', 'stand'];
/** The claim y marched on x for, in a war still under way: null anywhere but where nothing is scripted. */
function claimWar(g: Game, x: string, y: string): { id: string; ground: Region[]; since: number } | null {
  if (!noScript(g) || !askOn(g)) return null;
  const c = dealtClaim(g, y), since = c ? g.flags[`amb:go:${c.id}`] : undefined;
  if (!c || c.on !== x || since === undefined || g.flags[`amb:done:${c.id}`] !== undefined) return null;
  return { id: c.id, ground: c.ground.map((n) => g.byName[n]).filter((r): r is Region => !!r), since };
}
/** (A rival's demand, noscript.ts rivalOn.) True where y came for the player's ground as a rival: another great power's demand, with that rule's switch on. */
const rivalWar = (g: Game, y: string): boolean => rivalOn(g) && !!g.flags[claimKeys(y).rival];
/** Ground of x's own that y holds beside the ground it claimed. */
const beyond = (g: Game, x: string, y: string, claimed: Region[]): Region[] => g.regions.filter((r) => r.owner === x && r.ctrl === y && !claimed.includes(r));
/**
 * (A rival's demand, the mended rule played by hand to the war's end that December: America took Attu back in the middle
 * of the great war, with twenty-five of its places in Japan's hands, and Japan's army stood still again and went for
 * Attu alone: one division on one rock stopped an empire.) A rival that has once held more of his ground than it
 * named has made it a war for more, and fights it in full for good: marked here as the months turn and as its own month
 * ends, read by claimAims, struck with the war. Never written for a neighbour's claim, nor with that rule's switch off.
 */
function markFull(g: Game, x: string, y: string): void {
  const c = claimWar(g, x, y);
  if (c && rivalWar(g, y) && g.flags[fKey(x, y)] === undefined && beyond(g, x, y, c.ground).length) g.flags[fKey(x, y)] = g.turn;
}
function settleOf(g: Game, x: string, y: string): ParleySettle | null {
  const c = claimWar(g, x, y);
  if (!c) return null;
  // (A rival's demand, played by hand that December: America left Japan's offer for Attu standing, lost Hawaii, Wake and
  // thirty provinces in the months after its army stood still no longer, and in December signed for Attu alone and had
  // them all back. Waiting cost nothing. A rival signs for the ground it named alone only while that is all it holds
  // of his; with more in its hands the war ends as any war of his does, each side keeping what it holds.)
  if (c.ground.length && c.ground.every((r) => r.ctrl === y) && (g.flags[hKey(x, y)] ?? 0) >= PARLEY.sand.held
    && !(rivalWar(g, y) && beyond(g, x, y, c.ground).length)) return { kind: 'claim', id: c.id, ground: c.ground };
  // (A rival's demand, noscript.ts rivalOn: one that came by sea gives it up sooner. A landing that has not come off in a
  // season will not: Japan declared for Ketchikan in the seats played that December, never sailed, and stood at war a year.)
  const tired = rivalOn(g) && g.flags[claimKeys(y).rival] === 2 ? SANDBOX.rival.tired : PARLEY.sand.tired;
  if (g.turn - c.since >= tired && !g.regions.some((r) => r.owner === x && r.ctrl === y)) return { kind: 'tired', id: c.id, ground: c.ground };
  return null;
}
/**
 * Where a neighbour that marched on the player for a claim may still attack him: the ground it claimed while he holds
 * it, and nowhere once it holds all of it, until it has held it at 'stand' openings of a month. Null where it fights the
 * war in full: no such war, the offer grown old, another war beside this one, ground of its own in his hands (he has
 * made it a war for more), or, a rival's, more of his ground once in its hands than it named (it has).
 */
export function claimAims(g: Game, y: string): string[] | null {
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return null;
  const c = claimWar(g, me.id, y);
  if (!c || !c.ground.length || (g.flags[hKey(me.id, y)] ?? 0) >= PARLEY.sand.stand) return null;
  // (a rival that has held more of his than it named: markFull)
  if (g.flags[fKey(me.id, y)] !== undefined) return null;
  if (g.nations[y].atWar.some((e) => e !== me.id) || g.regions.some((r) => r.owner === y && r.ctrl === me.id)) return null;
  return c.ground.filter((r) => r.ctrl !== y).map((r) => r.name);
}
/** True for ground of the player's that such a neighbour's army leaves alone this month (ai.ts shutTo): all he holds but what it marched for. */
export function claimShut(g: Game, y: string, r: Region): boolean {
  if (!g.human || r.ctrl !== g.human || g.flags[claimKeys(y).at] === undefined) return false;
  const aims = claimAims(g, y);
  return !!aims && !aims.includes(r.name);
}
/**
 * (A rival's demand, noscript.ts rivalOn.) True for a shore of the player's that such a country's ships leave alone:
 * claimShut, read for the sea only with that rule's switch on. A neighbour comes over a frontier; a rival may come by
 * ship, and its staff looks at no other harbour of his (staff.ts opensOn), names no other beach (ai.ts takeAim) and puts
 * nobody ashore anywhere else (navy.ts whyNotLand) while it fights him alone for the ground it named.
 */
export const rivalShut = (g: Game, y: string, r: Region): boolean => rivalOn(g) && claimShut(g, y, r);
/**
 * The months after this one that its army still stands on the ground it claimed: 0 in the last of them, -1 where it
 * stands no longer and fights the war in full, null while it still goes for that ground.
 */
function standLeft(g: Game, x: string, y: string): number | null {
  const aims = claimAims(g, y);
  if (!aims) return -1;
  return aims.length ? null : Math.max(0, PARLEY.sand.stand - (g.flags[hKey(x, y)] ?? 0) - 1);
}
/**
 * Ground the player holds that y's army could go for once it stands still no longer, by the map alone: what borders
 * ground y holds, and, where its navy could come at him by sea at all (parleySea), his shores within a landing's range
 * of a harbour it holds.
 */
function standReach(g: Game, x: string, y: string): Region[] {
  const out = new Set<Region>();
  for (const r of g.regions) if (r.ctrl === x && r.nb.some((j) => g.regions[j]?.ctrl === y)) out.add(r);
  if (!parleySea(g, x, y).met) {
    const d = new Int16Array(g.seas.length).fill(-1), q: number[] = [];
    for (const r of g.regions) if (r.port && r.ctrl === y) for (const z of r.seas) if (d[z] < 0) { d[z] = 1; q.push(z); }
    for (let i = 0; i < q.length; i++) if (d[q[i]] < NAVY.landing.range) for (const j of g.seas[q[i]].adj) if (d[j] < 0) { d[j] = d[q[i]] + 1; q.push(j); }
    for (const r of g.regions) if (r.ctrl === x && r.seas.some((z) => d[z] > 0)) out.add(r);
  }
  return [...out];
}
/**
 * (A rival's demand, the same game: the warning named Manila, Honolulu and Pearl Harbor, the three places worth most, and
 * what fell first was Alaska, beside the island Japan had taken.) What a rival can reach, named for its warning: first the
 * place nearest the ground it named and holds (beside it by land, or the fewest seas from it; the one worth most, then by
 * name), said to be so, then the largest of the rest. As `places` where it holds none of that ground or nothing is nearer.
 */
function reachNamed(g: Game, y: string, reach: Region[], ground: Region[]): string {
  const S = PARLEY.says, held = ground.filter((r) => r.ctrl === y);
  if (!held.length || reach.length < 2) return places(reach);
  const d = new Int16Array(g.seas.length).fill(-1), q: number[] = [];
  for (const r of held) for (const z of r.seas) if (d[z] < 0) { d[z] = 1; q.push(z); }
  for (let i = 0; i < q.length; i++) for (const j of g.seas[q[i]].adj) if (d[j] < 0) { d[j] = d[q[i]] + 1; q.push(j); }
  const far = (r: Region): number => (held.some((h) => h.nb.includes(r.id)) ? 0 : r.seas.reduce((m, z) => (d[z] > 0 && d[z] < m ? d[z] : m), 9999));
  const near = [...reach].sort((a, b) => far(a) - far(b) || b.vp - a.vp || (a.name < b.name ? -1 : 1))[0];
  if (far(near) >= 9999) return places(reach);
  return fill(S.reachNear, { near: near.name, ground: places(held), places: places(reach.filter((r) => r !== near)) });
}
/**
 * What the card says of its army beside an offer for the ground it claimed: how long it still stands, or that it no
 * longer does. In the last month it stands, and from then on, also what comes: the war in full, and what of his it can
 * reach. (The rival's demand played by hand that December: "Its army no longer waits for your answer" in May, and in
 * June Hawaii, Maui, Kauai and Wake were Japanese with no word before it.)
 */
function standWords(g: Game, x: string, y: string): string {
  const S = PARLEY.says, left = standLeft(g, x, y);
  if (left === null) return '';
  if (left > 0) return left === 1 ? S.claimStandNext : fill(S.claimStandMore, { n: left });
  const reach = standReach(g, x, y), c = claimWar(g, x, y), rival = !!c && rivalWar(g, y);
  const where = rival ? reachNamed(g, y, reach, c!.ground) : places(reach);
  const then = left === 0 ? (reach.length ? fill(S.claimThen, { places: where }) : S.claimThenBare) : reach.length ? fill(S.claimNow, { places: where }) : S.claimNowBare;
  const goes = rival ? ` ${fill(S.rivalGoes, { places: places(c!.ground) })}` : '';
  return `${left === 0 ? S.claimStand : S.claimStandOver} ${then}${goes}`;
}
/** Why an offer for the ground y claimed is withdrawn: it no longer holds that ground, or (a rival's) it has taken more. */
function lapseClaimWhy(g: Game, x: string, y: string): string {
  const S = PARLEY.says, ground = claimWar(g, x, y)?.ground ?? [];
  const more = rivalWar(g, y) && ground.length && ground.every((r) => r.ctrl === y) ? beyond(g, x, y, ground) : [];
  return more.length ? fill(S.lapseMore, { more: places(more), places: places(ground) }) : fill(S.lapseClaim, { places: places(ground) });
}
/** What y, having marched on the player for a claim, would sign for today; null where it would not, or the war is no such war. */
export function parleySettle(g: Game, y: string): ParleySettle | null {
  const me = player(g);
  return me && parleyOn(g) && covered(g, me.id, y) ? settleOf(g, me.id, y) : null;
}
/** The terms a peace between the player's x and y would be made on today: each keeps what it holds, a claim's settling, or none. */
function termsNow(g: Game, x: string, y: string): 'hold' | ParleySettle | null {
  if (brokeTill(g, x) !== null) return null;
  const due = (g.flags[nKey(x, y)] ?? 0) >= parleyNeed(g), plain = g.flags[oKey(x, y)] !== undefined && !g.flags[wKey(x, y)];
  if ((due || plain) && asked(g, x, y) && parleyRead(g, x, y).all) return 'hold';
  const settle = settleOf(g, x, y);
  if (settle) return settle;
  const after = afterRead(g, x, y);
  return after?.terms === 'stand' ? 'hold' : after?.terms === 'back' ? { kind: 'back', id: '', ground: after.mine } : null;
}

/** What y would sign for once the great war is over: the months running its side has taken nothing of his, the ground of its that he holds and of his that it holds, and the terms (null: a war begun since, still young; or, Peace at a price, he broke a truce less than a year ago). `seats`: capitals that go home where all else stays with its holder. */
interface AfterRead { quiet: number; mine: Region[]; his: Region[]; terms: 'back' | 'stand' | null; seats: Region[] }
function afterRead(g: Game, x: string, y: string): AfterRead | null {
  if (!afterOn(g) || !covered(g, x, y)) return null;
  const at = g.flags[AFTER], began = Math.max(g.flags[`war:${x}:${y}`] ?? 0, g.flags[`war:${y}:${x}`] ?? 0);
  const theirs = side(g, y, x), ours = camp(g, x, y);
  for (const c of camp(g, y, x)) theirs.add(c);
  let last = Math.max(at, began);
  for (const r of g.regions) if (r.since > last && r.prev && theirs.has(r.ctrl) && ours.includes(r.prev)) last = r.since;
  const held = (whole: boolean): { mine: Region[]; his: Region[] } => {
    const moved = changes(g, x, y, whole);
    return { mine: moved.filter((m) => ours.includes(m.to)).map((m) => m.r), his: moved.filter((m) => !ours.includes(m.to)).map((m) => m.r) };
  };
  const { mine, his } = held(true);
  const sum = (rs: Region[]): number => rs.reduce((n, r) => n + Math.max(1, r.vp || 0), 0);
  const quiet = Math.max(0, g.turn - last), stood = quiet >= PARLEY.after.quiet;
  const terms = brokeTill(g, x) !== null ? null : stood || (began < at && his.length > 0 && sum(his) >= sum(mine)) ? (mine.length || his.length ? 'stand' : 'back') : began < at ? 'back' : null;
  return { quiet, ...(terms === 'stand' ? held(false) : { mine, his }), terms, seats: terms === 'stand' ? [...mine, ...his].filter((r) => g.nations[r.owner]?.capital === r.id) : [] };
}

/** The months running that all three have held of y against the player, as the months' openings counted them. */
export function parleyMonths(g: Game, y: string): number {
  const me = player(g);
  return me ? g.flags[nKey(me.id, y)] ?? 0 : 0;
}

/** True where y will sign a peace with the player today: a war the rule reads, the months counted, and all three still true. */
export function parleySigns(g: Game, y: string): boolean {
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y) || brokeTill(g, me.id) !== null) return false;
  return (asked(g, me.id, y) && parleyMonths(g, y) >= parleyNeed(g) && parleyRead(g, me.id, y).all) || !!settleOf(g, me.id, y) || !!afterRead(g, me.id, y)?.terms;
}

/** True while an offer of peace from y to the player stands. */
export function parleyOffer(g: Game, y: string): boolean {
  const me = player(g);
  return !!me && parleyOn(g) && g.flags[oKey(me.id, y)] !== undefined && covered(g, me.id, y);
}

/** News with a title of its own. */
function say(g: Game, head: string, text: string, nat: string): void {
  g.headlines.push({ turn: g.turn, week: newsWeek(g), kind: 'event', nat, head: theWords(head), text: theWords(text) });
}

/** Why an offer is withdrawn, from what no longer holds. */
function lapseWhy(read: ParleyRead): string {
  const S = PARLEY.says;
  const parts = [...(read.sea ? [] : [S.lapseSea]), ...(read.land ? [] : [S.lapseLand]), ...(read.ground ? [] : [S.lapseGround])];
  return parts.length > 1 ? `${parts.slice(0, -1).join(', ')} and ${parts[parts.length - 1]}` : parts[0] ?? S.lapseGround;
}

/**
 * The month's opening, before anything else of the month's diplomacy is read (diplomacy.ts monthlyDiplomacy): a
 * truce that has run its months is over, and the news says so before any staff is free to act on it. One that a
 * war has ended by a road the rule does not bar, or whose country has fallen, is struck quietly.
 */
export function truceMonth(g: Game): void {
  if (silent(g) || !truceOn(g)) return;
  const S = PARLEY.says, me = player(g);
  // (Peace at a price: the month a truce ran out is kept for this month alone, for whoever tells of a war that follows
  // it, truceRanOut; and the month ground was given for a peace until the card of that month has been read, cededNotLost.)
  for (const k of Object.keys(g.flags)) if ((k.startsWith('parley:ran:') && g.flags[k] < g.turn) || (k.startsWith('cede:at:') && g.flags[k] < g.turn - 1)) delete g.flags[k];
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:truce:')) continue;
    const [, , a, b] = k.split(':');
    const A = g.nations[a], B = g.nations[b];
    if (!A?.alive || !B?.alive || atWar(g, a, b)) { delete g.flags[k]; continue; }
    if (g.turn < g.flags[k] + PARLEY.truce) continue;
    delete g.flags[k];
    if (cedeSet(g)) g.flags[ranKey(a, b)] = g.turn;
    if (me && (me.id === a || me.id === b)) {
      const other = me.id === a ? b : a;
      say(g, fill(S.truceOverHead, { Name: nameOf(g, other) }), fill(S.truceOver, { A: nameOf(g, me.id, true), b: nameOf(g, other), truce: PARLEY.truce }), other);
    }
  }
  for (const k of Object.keys(g.flags)) if (k.startsWith('cede:paid:') && g.flags[k.replace('cede:paid:', 'parley:truce:')] === undefined) delete g.flags[k];
  // (Peace talks in every war: who signed for a lesser ally is forgotten with the truce it stood in.)
  for (const k of Object.keys(g.flags)) if (k.startsWith('parley:led:')) { const [, , n, e] = k.split(':'); if (g.flags[tKey(ledBy(g, n, e), ledBy(g, e, n))] === undefined || atWar(g, n, e)) delete g.flags[k]; }
  if (cedeSet(g)) freeGuards(g);
}

/**
 * The month's opening, once the month's diplomacy and history's events are in (diplomacy.ts monthlyDiplomacy): for
 * each war the rule reads, the months are counted or go back to nothing, an offer that no longer holds is
 * withdrawn, and a country that will sign makes its offer. Nothing where the rule does not read, and nothing is
 * ever written with nobody at the table.
 *
 * `late` is the campaign's own call, as the months turn: the count, the offer and its withdrawal then wait for the
 * opening of the player's own month (parleyOpening, below), and are taken from what he is shown.
 */
export function parleyMonth(g: Game, late = false): void {
  if (silent(g)) return;
  readAfter(g);
  if (!parleyOn(g)) { delete g.flags[dueKey]; if (afterSet(g)) truceMonth(g); return; }
  const me = player(g);
  truceMonth(g);
  const foes = me ? parleyFoes(g) : [];
  // The count of a war that is over, or no longer the player's, is struck.
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:n:') && !k.startsWith('parley:offer:') && !k.startsWith('parley:base:') && !k.startsWith('parley:held:') && !k.startsWith('parley:why:') && !k.startsWith('parley:full:')) continue;
    const [, , x, y] = k.split(':');
    if (!me || x !== me.id || !foes.includes(y)) delete g.flags[k];
  }
  delete g.flags[dueKey];
  if (!me) return;
  if (g.flags[brokeKey(me.id)] !== undefined && brokeTill(g, me.id) === null) delete g.flags[brokeKey(me.id)];
  layBases(g);
  const news: Record<'open' | 'stand' | 'back', string[]> = { open: [], stand: [], back: [] };
  for (const y of foes) {
    // (A war over a claim, above: the months the claimant has held all it marched for, counted as the months turn.)
    const c = claimWar(g, me.id, y);
    if (c && c.ground.length && c.ground.every((r) => r.ctrl === y)) g.flags[hKey(me.id, y)] = (g.flags[hKey(me.id, y)] ?? 0) + 1;
    else delete g.flags[hKey(me.id, y)];
    markFull(g, me.id, y);
  }
  if (late) g.flags[dueKey] = g.turn;
  else tallyAll(g, me.id, foes);
}

// (The Pacific playtest of December 2026, America, November 1944 to January 1945: "Yes, Yes, Yes, 0 of 6 months" three
// months running. The count was taken as the months turned, before the countries that move ahead of the player had
// moved: Japan's own month had taken an island back, the count was struck in silence, an ally retook the island, and by
// the player's turn all three read Yes again. Replayed from his save of November 1944 with nothing ordered: counted,
// struck, counted. The month is now counted as his own month opens, last of all that opens it, from the three readings
// his page shows him: three Yes there count the month, a No there strikes it, and he can see which.)
const dueKey = 'parley:due';

/** What the great war's end gives him to read this month, by what is told: who will sign now, on what ground, and whose terms have grown harder. */
type AfterNews = Record<'open' | 'stand' | 'back', string[]>;

/** The month's count for every war the rule reads. (Once the great war is over: one line for all of them, however many there are.) */
function tallyAll(g: Game, x: string, foes: string[]): void {
  const news: AfterNews = { open: [], stand: [], back: [] }, A = PARLEY.after.says;
  for (const y of foes) tally(g, x, y, news);
  for (const k of ['open', 'stand', 'back'] as const) if (news[k].length) say(g, A[`${k}Head`], fill(A[news[k].length > 1 ? `${k}Many` : k], { Names: names(g, news[k], true), n: PARLEY.after.quiet }), news[k][0]);
}

/** One war's month: counted or struck on the readings as they stand, an offer withdrawn that no longer holds, one made that is due. */
function tally(g: Game, x: string, y: string, news: AfterNews): void {
  const S = PARLEY.says, read = asked(g, x, y) ? parleyRead(g, x, y) : { sea: false, land: false, ground: false, all: false }, after = afterRead(g, x, y);
  if (read.all) g.flags[nKey(x, y)] = (g.flags[nKey(x, y)] ?? 0) + 1;
  else delete g.flags[nKey(x, y)];
  const free = brokeTill(g, x) === null, settle = free ? settleOf(g, x, y) : null, due = free && read.all && (g.flags[nKey(x, y)] ?? 0) >= parleyNeed(g);
  const offered = g.flags[oKey(x, y)] !== undefined, was = kinds[(g.flags[wKey(x, y)] ?? 0) - 1];
  if (after?.terms && !settle && !(read.all && (due || (offered && !was)))) {
    // (Once the great war is over: its offer stands from then on, and is told again only where its terms have changed.)
    const say3 = after.terms === 'stand' ? 'stand' : 'back';
    if (!offered) news[after.terms === 'stand' && after.quiet >= PARLEY.after.quiet ? 'stand' : 'open'].push(y);
    else if (was !== say3 && after.mine.length) news[say3].push(y);
    if (!offered) g.flags[oKey(x, y)] = g.turn;
    g.flags[wKey(x, y)] = kinds.indexOf(say3) + 1;
  } else if (offered && !read.all && !settle) {
    delete g.flags[oKey(x, y)];
    delete g.flags[wKey(x, y)];
    const why = was === 'claim' ? lapseClaimWhy(g, x, y) : was === 'tired' ? S.lapseTired : was ? PARLEY.after.says.lapse : lapseWhy(read);
    say(g, fill(S.lapseHead, { Name: nameOf(g, y, true) }), fill(S.lapse, { Name: nameOf(g, y, true), why }), y);
  } else if (!offered && due) {
    g.flags[oKey(x, y)] = g.turn;
    say(g, fill(S.offerHead, { Name: nameOf(g, y, true) }), fill(S.offer, { Name: nameOf(g, y, true) }), y);
  } else if (!offered && settle) offerSettle(g, x, y, settle);
}

/**
 * As the player's own month opens (turn.ts beginHuman, last of all): the month that parleyMonth left to be counted is
 * counted here, once, for every war the rule still reads. Nothing where no month waits.
 */
export function parleyOpening(g: Game): void {
  if (g.flags[dueKey] === undefined) return;
  delete g.flags[dueKey];
  const me = player(g);
  if (silent(g) || !parleyOn(g) || !me) return;
  tallyAll(g, me.id, parleyFoes(g));
}

/** y's offer to settle its claim is made: marked, and told with what it asks. */
function offerSettle(g: Game, x: string, y: string, settle: ParleySettle): void {
  const S = PARLEY.says, waits = settle.kind === 'claim' && claimAims(g, y) !== null ? ` ${S.claimWaits}` : '', mine = settleBack(g, x, y, settle).mine;
  g.flags[oKey(x, y)] = g.turn;
  g.flags[wKey(x, y)] = kinds.indexOf(settle.kind) + 1;
  say(g, fill(S.offerHead, { Name: nameOf(g, y, true) }), `${fill(settle.kind === 'claim' ? (rivalWar(g, y) ? S.rivalOffer : S.claimOffer) : mine.length ? S.tiredOfferGive : S.tiredOffer, { Name: nameOf(g, y, true), places: places(settle.ground), mine: few(mine) })}${waits}`, y);
}

/**
 * As a computer country's own month ends (turn.ts): where it has just taken all it marched on the player for, its offer
 * is made there and then, and he reads it in his next turn, before its army moves again.
 */
export function parleyTaken(g: Game, y: string): void {
  if (!g.human || g.flags.parley !== 1 || g.flags[claimKeys(y).at] === undefined) return;
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return;
  markFull(g, me.id, y);
  if (g.flags[oKey(me.id, y)] !== undefined) {
    // (A rival's demand, settleOf: its offer for the ground it named alone is withdrawn the month it takes more, as its
    // own month ends, so that he reads it in his next turn and no offer stands on his list that it would not sign.)
    const c = claimWar(g, me.id, y);
    if (!c || !rivalWar(g, y) || kinds[(g.flags[wKey(me.id, y)] ?? 0) - 1] !== 'claim' || !c.ground.every((r) => r.ctrl === y) || !beyond(g, me.id, y, c.ground).length) return;
    const S = PARLEY.says, why = lapseClaimWhy(g, me.id, y);
    delete g.flags[oKey(me.id, y)];
    delete g.flags[wKey(me.id, y)];
    say(g, fill(S.lapseHead, { Name: nameOf(g, y, true) }), fill(S.lapse, { Name: nameOf(g, y, true), why }), y);
    return;
  }
  const settle = brokeTill(g, me.id) === null ? settleOf(g, me.id, y) : null;
  if (settle?.kind === 'claim') offerSettle(g, me.id, y, settle);
}

// ---- The peace ------------------------------------------------------------------------------------------

/** The wars a peace between x and y ends: theirs, and those of the client states tied to either with the other and its clients. */
function wars(g: Game, x: string, y: string): [string, string][] {
  const out: [string, string][] = [];
  for (const a of camp(g, x, y)) for (const b of camp(g, y, x)) if (a !== b && atWar(g, a, b)) out.push([a, b]);
  return out;
}

/** Ground that changes owner by a peace between x and y: what one owned and the other holds, a country's own capital apart (`whole`: that too, for what a peace hands back). */
function changes(g: Game, x: string, y: string, whole = false): { r: Region; from: string; to: string }[] {
  const out: { r: Region; from: string; to: string }[] = [];
  const pairs = wars(g, x, y);
  for (const r of g.regions) {
    if (r.ctrl === r.owner) continue;
    if (!pairs.some(([a, b]) => (r.owner === a && r.ctrl === b) || (r.owner === b && r.ctrl === a))) continue;
    // (No rule moves a seat of government: a country's own capital is handed back, as any peace hands ground back.)
    if (!whole && g.nations[r.owner]?.capital === r.id) continue;
    out.push({ r, from: r.owner, to: r.ctrl });
  }
  return out;
}

/** Ground that changes owner by a claim's settling: what y claimed of x's and holds, where it signs for its claim; none where it signs for nothing. */
const settleMoves = (x: string, y: string, t: ParleySettle): { r: Region; from: string; to: string }[] =>
  (t.kind === 'claim' ? t.ground.filter((r) => r.owner === x && r.ctrl === y).map((r) => ({ r, from: x, to: y })) : []);

/**
 * What a claim's settling hands back beside that, a country's own capital with it: what x's side took from y's (`mine`)
 * and what y's took from x's (`his`). (Anything goes, Turkey, November 1941: "Iran offers you peace and asks for no
 * ground", and signing it handed back the eight provinces of Iran it had just taken, which no line had said.)
 */
function settleBack(g: Game, x: string, y: string, t: ParleySettle): { mine: Region[]; his: Region[] } {
  const cx = camp(g, x, y), all = changes(g, x, y, true).filter((m) => !(t.kind === 'claim' && t.ground.includes(m.r)));
  return { mine: all.filter((m) => cx.includes(m.to)).map((m) => m.r), his: all.filter((m) => !cx.includes(m.to)).map((m) => m.r) };
}

/** The largest places of a list, by worth and then by name: three named (or `most`), then "and N more". */
function places(rs: Region[], most = 3): string {
  const by = [...rs].sort((a, b) => b.vp - a.vp || (a.name < b.name ? -1 : 1));
  const names = by.slice(0, most).map((r) => r.name), rest = by.length - names.length;
  if (rest > 0) return `${names.join(', ')} and ${fill(PARLEY.says.more, { n: rest })}`;
  return names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0] ?? '';
}
/** The same, but four are named rather than three "and 1 more". */
const few = (rs: Region[]): string => places(rs, rs.length === 4 ? 4 : 3);

// ---- Peace at a price (cedepeace.ts, with its own switch on) ------------------------------------------------
// (The Pacific playtest of late December 2026, note J60: "When the war turns against you PEACE TALKS has no door".)

/** Ground that would change owner. */
type Move = { r: Region; from: string; to: string };
/** What an enemy that will not sign as things stand would sign for today: what it holds and keeps, what the player hands back, and what he gives up beside it. */
export interface ParleyDeal { keeps: Move[]; back: Region[]; gives: Move[] }
/** Its price, or why it names none. */
type Priced = { deal: ParleyDeal; why: '' } | { deal: null; why: string };

/** Several countries by name: "Canada, Australia and South Africa"; of more than six, five and how many more (`start`: the list opens a sentence). */
function names(g: Game, ids: string[], start = false): string {
  const all = ids.map((n, i) => nameOf(g, n, start && i === 0)), by = all.length > 6 ? [...all.slice(0, 5), fill(PARLEY.says.more, { n: all.length - 5 })] : all;
  return by.length > 1 ? `${by.slice(0, -1).join(', ')} and ${by[by.length - 1]}` : by[0] ?? '';
}

/** Several countries by name, three named and then "and N more": "the Soviet Union, Britain, Australia and 2 more" (`start`: the list opens a sentence). */
function someNames(g: Game, ids: string[], start = false): string {
  const by = ids.slice(0, 3).map((n, i) => nameOf(g, n, start && i === 0)), rest = ids.length - by.length;
  if (rest > 0) return `${by.join(', ')} and ${fill(PARLEY.says.more, { n: rest })}`;
  return by.length > 1 ? `${by.slice(0, -1).join(', ')} and ${by[by.length - 1]}` : by[0] ?? '';
}

const oneFor = (his: number, yours: number): number => (his <= 0 ? 0 : yours > 0 ? his / yours : Infinity);
/**
 * How strong y is for one of x, as its price reads it: the largest of three shares. Its fleets for one of x's (at most 1
 * where they cannot come at x at all); where the armies touch, its front for one of x's, a front of x's never counted
 * for less than a tenth of the army behind it (a division and a half of France's in Tonkin is no match for Japan); and a
 * part of its income for one of x's, since who builds more has time on its side (`worksFor`).
 */
function armsFor(g: Game, x: string, y: string): number {
  const s = parleySea(g, x, y), l = parleyLand(g, x, y);
  const front = l.touch ? oneFor(l.his, Math.max(l.yours, CEDE.front * fieldArmy(g, x))) : 0;
  return Math.max(s.met ? Math.min(1, oneFor(s.his, s.yours)) : oneFor(s.his, s.yours), front);
}
const worksFor = (g: Game, x: string, y: string): number => CEDE.works * oneFor(income(g, y), income(g, x));

/** The worth of the ground y asks x to be the poorer by: more the stronger it is, and more where x declared the war, unless y is too weak to ask. */
function asksOf(g: Game, x: string, y: string): number {
  const L = lookAt(g), add = (): number => g.regions.reduce((t, r) => (r.owner === x ? t + worth(g, r) : t), 0), all = L ? L.once(`price:all:${x}`, add) : add();
  const began = g.flags[`war:${x}:${y}`] !== undefined && (g.flags[`war:${x}:${y}`] >= (g.flags[`war:${y}:${x}`] ?? -1)) ? CEDE.began : 0;
  const asks = (strong: number): number => (strong < CEDE.weak ? 0 : Math.min(Math.min(CEDE.most, Math.round(CEDE.rise * Math.max(0, strong - 1))) + began, Math.max(1, Math.floor(CEDE.share * all))));
  // (Two countries' books are a good deal of work: where its fleets and its front alone have it ask the most it could, what it earns changes nothing.)
  const arms = armsFor(g, x, y), most = asks(Infinity);
  return asks(arms) >= most ? most : asks(Math.max(arms, worksFor(g, x, y)));
}

/**
 * The price y would sign for today, or why it names none. What it holds of x's side stays with it, what x's side holds of
 * its goes back, and x gives up as much of its own ground beside that as is still wanting: overseas first, then home
 * ground that touches ground of y's (its own, what it keeps, what it is given), then home islands; the nearest first.
 * Never the capital, nor home ground across the sea on the capital's own shore. Where that comes to less than it asks, it
 * takes 'enough' of it, or names no price. Null where the war is no such war, or y signs today without a price.
 */
function priceOf(g: Game, x: string, y: string): Priced | null {
  // (Once a look at the war, look.ts: the page of peace talks asks it for the card, for the comparison of the prices and for what paying it would leave him with.)
  const L = lookAt(g);
  return L ? L.once(`price:${x}:${y}`, () => priceNow(g, x, y)) : priceNow(g, x, y);
}
function priceNow(g: Game, x: string, y: string): Priced | null {
  if (!cedeOn(g) || !asked(g, x, y) || !covered(g, x, y) || claimWar(g, x, y) || termsNow(g, x, y)) return null;
  const T = CEDE.says, till = brokeTill(g, x);
  if (till !== null) return { deal: null, why: fill(T.noBroke, { date: monthOf(till) }) };
  // (Peace talks in every war: a war nobody declared in a month of this campaign began with it, in its first month, and is as
  // young as any other. Where the rule read before, such a war is Japan's in China, years old, and reads as it did.)
  const since = Math.max(g.flags[`war:${x}:${y}`] ?? -999, g.flags[`war:${y}:${x}`] ?? -999, wide(g, x, y) ? 0 : -999);
  if (g.turn < since + CEDE.young) return { deal: null, why: fill(T.noYoung, { date: monthOf(since + CEDE.young) }) };
  if (capitalLost(g, x) > 0) return { deal: null, why: T.noSeat };
  if (1 - collapseScore(g, x) / g.nations[x].resilience < CEDE.finish) return { deal: null, why: T.noWill };
  const cx = camp(g, x, y), cy = camp(g, y, x), pairs = wars(g, x, y), moved = changes(g, x, y), asks = asksOf(g, x, y);
  const keeps = moved.filter((m) => cx.includes(m.from)), back = moved.filter((m) => cx.includes(m.to)).map((m) => m.r);
  const kept = keeps.reduce((t, m) => t + worth(g, m.r), 0);
  const hold = new Set(cx.filter((c) => pairs.some(([a]) => a === c)));
  const home = inland(g, x);
  // (The playtest of 25 December 2026: the Soviet Union asked Japan for Taihoku, Formosa and Saipan, "places it has no
  // ships to guard", and a year on they stood empty.) Across the sea from its own ground it asks for no more places than
  // its side has troopship loads to hold them with (`lift`), and for none with no troopships: where that leaves it
  // short of what it would ask, what it can reach is its price. Whether he has enough left to give at all is asked of
  // everything he owns, as before (`within` false).
  const lift = cy.reduce((t, c) => t + Math.max(0, g.nations[c]?.alive ? g.nations[c].sealift ?? 0 : 0), 0);
  const from = g.regions.filter((r) => cy.includes(r.owner) || keeps.some((m) => m.r === r)), mine = g.regions.filter((r) => r.owner === x && hold.has(r.ctrl) && r.id !== g.nations[x].capital && worth(g, r) > 0);
  const near = new Map(mine.map((r) => [r, from.reduce((d, t) => Math.min(d, chartDist2(g, r, t)), Infinity)]));
  const pick = (within: boolean): { gives: Move[]; sum: number } => {
    const gives: Move[] = [];
    let sum = kept, over = 0;
    const theirs = new Set(from), left = new Set(mine);
    const rank = (r: Region): number => (r.overseas ? 0 : 2) + (r.nb.some((j) => theirs.has(g.regions[j])) ? 0 : 1);
    while (sum < asks) {
      let best: Region | null = null, bk = 9;
      for (const r of left) {
        const k = rank(r);
        if (k === 3 && home.has(r.id)) continue;
        if (within && k % 2 === 1 && over >= lift) continue;
        if (!best || k < bk || (k === bk && (near.get(r)! < near.get(best)! || (near.get(r)! === near.get(best)! && r.id < best.id)))) { best = r; bk = k; }
      }
      if (!best) break;
      if (bk % 2 === 1) over++;
      left.delete(best); theirs.add(best); gives.push({ r: best, from: x, to: y }); sum += worth(g, best);
    }
    return { gives, sum };
  };
  if (pick(false).sum < CEDE.enough * asks) return { deal: null, why: T.noGround };
  const got = pick(true), gives = got.gives;
  let sum = got.sum;
  // (The last place may be worth more than was wanting: what then need not have been asked is left out, the farthest first.)
  for (const m of [...gives].reverse()) if (sum - worth(g, m.r) >= asks) { gives.splice(gives.indexOf(m), 1); sum -= worth(g, m.r); }
  // A place of no worth that this leaves shut in on land goes with it: by ground of y's, and by ground he may not enter
  // once this peace is made, a country's he is at peace with or stands in a truce with. (The playtest of 25 December
  // 2026: Japan paid the Soviet Union and then Britain; Kangnung, of no worth, lay between a Soviet Seoul and Hamhung
  // and a British Pusan, and the four corps the first treaty had sent there laid down their arms two months later.) Only
  // where y's own ground is on the ring: a place that other countries alone shut in is none of this treaty's.
  const after = (j: number): string => { const n = g.regions[j]; return gives.some((m) => m.r === n) || keeps.some((m) => m.r === n) ? y : back.includes(n) ? n.owner : n.ctrl; };
  const shut = (j: number): boolean => { const h = after(j); return cy.includes(h) || (!cx.includes(h) && !allied(g, x, h) && !atWar(g, x, h)); };
  for (const r of g.regions) if (gives.length && r.owner === x && hold.has(r.ctrl) && !worth(g, r) && r.nb.length && !gives.some((m) => m.r === r) && r.nb.every(shut) && r.nb.some((j) => cy.includes(after(j)))) gives.push({ r, from: x, to: y });
  return { deal: { keeps, back, gives }, why: '' };
}

/** The home ground joined to x's capital by land: the shore its seat of government stands on. */
function inland(g: Game, x: string): Set<number> {
  const seat = g.nations[x].capital, out = new Set<number>(seat >= 0 ? [seat] : []);
  for (const i of out) for (const j of g.regions[i].nb) if (g.regions[j].owner === x && !g.regions[j].overseas) out.add(j);
  return out;
}

/** The places of a list for a button's own words: all of them, or of a list much longer than 'named' that many and how many more. */
function placesLong(rs: Region[]): string {
  const by = [...rs].sort((a, b) => b.vp - a.vp || (a.name < b.name ? -1 : 1)).map((r) => r.name), rest = by.length - CEDE.named;
  if (rest > 3) return `${by.slice(0, CEDE.named).join(', ')} and ${fill(PARLEY.says.more, { n: rest })}`;
  return by.length > 1 ? `${by.slice(0, -1).join(', ')} and ${by[by.length - 1]}` : by[0] ?? '';
}

/** What a card says of a price: the line, and where one is named the words of its button, the ground it would cost him, and what the peace does to his money. */
export interface ParleyPrice { line: string; deal: { label: string; tip: string; gone: number[]; purse: string; /** The ground he would give up beside what he hands back: where another enemy's price names some of it, both tips say so (parleyView). */ asked: number[]; /** Who else asks for some of it (parleyView; empty on a card read alone). */ order: string } | null }
function priceCard(g: Game, x: string, y: string): ParleyPrice | null {
  const p = priceOf(g, x, y);
  if (!p) return null;
  if (!p.deal) return { line: p.why, deal: null };
  const T = CEDE.says, keeps = p.deal.keeps.map((m) => m.r), gives = p.deal.gives.map((m) => m.r), back = p.deal.back;
  const parts = [...(back.length ? [fill(T.back, { places: places(back) })] : []), ...(gives.length ? [fill(T.gives, { places: places(gives) })] : []), ...(keeps.length ? [fill(T.keeps, { places: places(keeps) })] : [])];
  const said = parts.join('; ');
  const nothing = !gives.length && !keeps.length, line = nothing && !back.length ? T.lineNone : fill(T.line, { parts: said });
  const withIt = led(g, y, x), purse = peacePurse(g, x, wars(g, x, y).filter(([a]) => a === x).map(([, b]) => b));
  const tip = [
    fill(T.tip, { name: nameOf(g, y) }),
    ...(nothing && !back.length ? [T.tipNone] : []),
    ...(gives.length ? [fill(T.tipGives, { places: placesLong(gives) })] : []),
    ...(back.length ? [fill(T.tipBack, { places: placesLong(back) })] : []),
    ...(gives.length || back.length ? [T.tipHome] : []),
    ...(keeps.length ? [fill(T.tipKeeps, { places: placesLong(keeps) })] : []),
    ...(g.nations[x].atWar.some((e) => !camp(g, y, x).includes(e)) ? [T.tipThird] : []),
    ...(withIt.length ? [fill(T.tipWith, { names: names(g, withIt, true), sign: withIt.length > 1 ? T.signMany : T.sign })] : []),
    fill(T.tipTruce, { truce: PARLEY.truce }),
    ...(CEDE.word && (!nothing || back.length) ? [T.tipWord] : []),
  ].join(' ');
  return { line, deal: { label: nothing && !back.length ? T.buttonNone : T.button, tip, gone: [...gives, ...back].map((r) => r.id), purse, asked: gives.map((r) => r.id), order: '' } };
}

/** What an enemy asks today, for whoever compares them (parleyPrices). */
export interface ParleyNames { nat: string; named: boolean; moves: boolean; gives: string; why: string }
/** Each enemy that will not sign as things stand and whether it names a price today, for whoever compares them (drypeace.ts): `moves`, its peace moves ground; `gives`, the ground of his own it asks for, as one word; `why`, where it names none. (`of`: these alone.) */
export function parleyPrices(g: Game, of?: string[]): ParleyNames[] {
  const me = player(g);
  if (!me || !parleyOn(g)) return [];
  return parleyFoes(g).filter((nat) => !of || of.includes(nat)).flatMap((nat) => {
    const p = g.flags[oKey(me.id, nat)] === undefined && !parleySigns(g, nat) ? priceOf(g, me.id, nat) : null, d = p?.deal;
    return p ? [{ nat, named: !!d, moves: !!d && d.gives.length + d.back.length + d.keeps.length > 0, gives: (d?.gives ?? []).map((m) => m.r.id).sort((a, b) => a - b).join(), why: p.why }] : [];
  });
}

/** The prices a losing player could still pay, for the chief's list: whose, how much will to fight his country has left (0 to 1), and how near the end of it is (0 plain, 1 the prices are closing, 2 nearly gone). */
export interface WayOut { cards: ParleyCard[]; will: number; tone: 0 | 1 | 2; /** The one whose army can take his capital next month, and the country with it: its peace would save both. */ gate?: true }
/**
 * (Peace at a price.) The late wars' playtest of 26 December 2026: Japan lost Tokyo in January 1944 with America and
 * Britain both naming a price on PEACE TALKS. The list never said so, a player who read only the list fell in March
 * 1945, and one who paid stood to the end of 1945. Null while his country bears the war well, and where the only
 * enemies with a price are too small to matter (a great war is not ended by a peace with Nepal). `cards`: parleyView's;
 * given as a question, they are asked for only once his country is known to be losing (speed, 26 December 2026).
 * `gate`: whose army can take his capital next month, and his country with it (danger.ts). What such a country has left of
 * its will says nothing then: Germany, January 1944, at 64%, BERLIN CAN FALL NEXT MONTH in red for four months, and "an
 * enemy that would sign for a price" the last of eight chores in one row, while the Soviet Union would have gone home for
 * Saxony, Vienna, Dresden and Lower Silesia (the late wars' third round, 26 December 2026). Where that country, or the
 * power that signs for it, names a price, that is the way out, in red, and it alone.
 */
export function wayOut(g: Game, cards: ParleyCard[] | (() => ParleyCard[]), gate: string | null = null): WayOut | null {
  const me = player(g);
  if (!me || !cedeOn(g)) return null;
  const will = 1 - collapseScore(g, me.id) / me.resilience;
  if (gate) {
    const who = leaderOf(g, gate, me.id) ?? gate, all = typeof cards === 'function' ? cards() : cards, at = all.find((c) => c.nat === who && c.cede?.deal);
    if (at) return { cards: [at], will, tone: 2, gate: true };
    cards = all;
  }
  if (will > CEDE.losing) return null;
  const least = CEDE.counts * fieldArmy(g, me.id), open = (typeof cards === 'function' ? cards() : cards).filter((c) => c.cede?.deal && fieldArmy(g, c.nat) >= least);
  return open.length ? { cards: open, will, tone: will <= CEDE.closed ? 2 : will <= CEDE.closing ? 1 : 0 } : null;
}

/** The player pays y's price of today (`up`: it is his own month): peace is made at once, and the answer is its news. */
export function parleyPay(g: Game, y: string, up = true): ParleyAnswer {
  const S = PARLEY.says, me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return { ok: false, said: S.notCovered };
  if (!up) return { ok: false, said: S.notMonth };
  const p = priceOf(g, me.id, y);
  if (!p?.deal) return { ok: false, said: p?.why || fill(CEDE.says.payNone, { Name: nameOf(g, y, true) }) };
  const at = g.headlines.length;
  if (!makePeace(g, me.id, y, null, p.deal)) return { ok: false, said: S.notCovered };
  return { ok: true, said: g.headlines[at]?.text ?? '' };
}

/**
 * The same peace made in a copy of the game that is only read for its books and its prices (drypeace.ts), at the price y
 * names in the game itself: true where it names one. Nobody is sent to guard the ground given up, and no aircraft or
 * cut-off corps flies or marches home. `copied`: makes the copy, once it is known that there is a price to pay in it.
 */
export function parleyPaid(g: Game, y: string, copied: () => Game): Game | null {
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return null;
  const d = priceOf(g, me.id, y)?.deal;
  if (!d) return null;
  const h = copied(), there = (r: Region): Region => h.regions[r.id], all = (ms: Move[]): Move[] => ms.map((m) => ({ ...m, r: there(m.r) }));
  return makePeace(h, me.id, y, null, { keeps: all(d.keeps), back: d.back.map(there), gives: all(d.gives) }, false) ? h : null;
}

/**
 * Peace at a price: the air groups on ground just given up fly out in good order the day the peace is signed, to the
 * nearest field of their own side with room for them (the nearest of all where none has room), and none is left behind.
 * A base taken by force empties at the month's end, with a tenth of its aircraft lost (air.ts fallBack): that is no way
 * to leave a field handed over by treaty. A group with no field to go to is left to that rule.
 */
function flyHome(g: Game): void {
  for (const f of g.airFleets) {
    const old = g.regions[f.base];
    if (!old || f.ship !== undefined || allied(g, f.nat, old.ctrl) || atWar(g, f.nat, old.ctrl)) continue;
    const keep = { moved: f.moved, way: f.way };
    f.moved = -1;
    delete f.way;
    const near = g.regions.filter((r) => whyNotBase(g, f, r, true) === null).sort((a, b) => chartDist2(g, a, old) - chartDist2(g, b, old) || a.id - b.id);
    const to = near.find((r) => fieldRoom(g, r.id, f)) ?? near[0];
    if (to && rebaseAir(g, f, to, true)) continue;
    f.moved = keep.moved;
    if (keep.way) f.way = keep.way;
  }
}

/** (Peace at a price.) Who gave up a place for peace is kept as `cede:by:<province>`: the country's number, read while its truce with the holder runs or the two are at war again. */
const byKey = (id: number): string => `cede:by:${id}`;

/** The month a province changed hands by a peace, paid for or handed back by its signing: `cede:at:<province>`, kept until the month after (truceMonth). */
const atKey = (id: number): string => `cede:at:${id}`;

/**
 * True where a province last changed hands by a peace, paid for or handed back by its signing, and not by arms: the month's card tells it with the
 * treaty and counts it in no front that gave way (monthcard.ts). (Japan gave the Soviet Union Korea for its peace, five
 * provinces, and the month's card led "The front gives way from Pyongyang to Pusan: five provinces lost".) False with
 * both switches off (Peace at a price, Peace after the great war), and once the province has changed hands again.
 */
export function cededNotLost(g: Game, r: Region): boolean {
  return (cedeSet(g) || afterSet(g)) && g.flags[atKey(r.id)] !== undefined && g.flags[atKey(r.id)] === r.since;
}

/**
 * The country that gave this ground up for peace, or that it was kept from or handed back by under a peace at a price,
 * where its holder still has that country to reckon with: the truce between the two is running, or they are at war
 * again. Null otherwise, and with the rule's switch off. (The playtest of 25 December 2026: Okinawa, Formosa, Saipan and
 * Taihoku, given up for peace, stood without a soldier a year later; the giver broke the truce and landed on three of
 * them the same day. heldisles.ts reads this: ground got by such a peace keeps a guard as ground taken in war does.)
 */
export function cededBy(g: Game, r: Region): string | null {
  const at = cedeSet(g) ? g.flags[byKey(r.id)] : undefined;
  const e = at === undefined ? undefined : Object.keys(g.nations)[at];
  if (!e || !g.nations[e]?.alive || allied(g, e, r.ctrl)) return null;
  return atWar(g, e, r.ctrl) || truceLeft(g, e, r.ctrl) > 0 || truceLeft(g, principal(g, e), principal(g, r.ctrl)) > 0 ? e : null;
}

/**
 * The countries a country stands in a truce with that may end it by a declaration of their own (truceEnds: the player's
 * country alone), with the rule of a peace at a price on: whoever holds ground got by such a peace reckons with them as
 * with an enemy at rest (heldisles.ts). None with the switch off.
 */
export function truceFoes(g: Game, nat: string): string[] {
  const me = g.human;
  if (!cedeSet(g) || silent(g) || !me || me === nat || !g.nations[me]?.alive || atWar(g, me, nat) || allied(g, me, nat)) return [];
  return truceLeft(g, me, nat) > 0 || truceLeft(g, principal(g, me), principal(g, nat)) > 0 ? [me] : [];
}

/**
 * Peace at a price: an island or a harbour across the sea that a country the computer runs has by the peace is taken
 * over the day it is signed. Where it stands short of the guard its giver would have to stop for (heldisles.ts
 * peaceGuardShort), one corps of its holder's comes by sea and stays, held: of those that fight, stand free in a harbour
 * with no front of the army's next door, off hold, and guarding no such ground themselves, and could sail there within the month,
 * the weakest that makes up what is short, or failing one the strongest. The worthiest place first; nobody where its
 * holder has no troopships. (The playtest of 25 December 2026: ground given up for peace stood empty a year later, and
 * its giver broke the truce and took it back.) A player's own country posts whom he likes.
 */
function postGuards(g: Game, places: Region[]): void {
  const size = (c: Corps): number => c.divs * c.str;
  const front = (r: Region, h: string): boolean => r.nb.some((j) => atWar(g, h, g.regions[j].ctrl));
  const posted = new Set<Corps>();
  for (const r of [...places].sort((a, b) => worth(g, b) - worth(g, a) || a.id - b.id)) {
    const h = r.ctrl, n = g.nations[h];
    if (h === g.human || !n?.alive || !(n.sealift > 0) || !r.port) continue;
    const short = peaceGuardShort(g, h, r);
    if (!(short > 1e-9)) continue;
    const does = (c: Corps): boolean => size(c) >= short - 1e-9;
    const free = g.corps.filter((c) => {
      if (c.nat !== h || c.dead || posted.has(c) || c.reg === r.id || c.kind === 'fort' || c.kind === 'eng' || c.kind === 'art') return false;
      if (c.hold || c.garr !== undefined || c.town !== undefined || c.stay || c.joint !== undefined || c.airborne || !c.supplied) return false;
      const from = g.regions[c.reg];
      return from.port && from.ctrl === h && !front(from, h) && !cededBy(g, from) && hasRoom(g, r, c) && !!sailWay(g, h, from, r);
    }).sort((a, b) => Number(does(b)) - Number(does(a)) || (does(a) ? size(a) - size(b) : size(b) - size(a)) || a.id - b.id);
    const c = free[0];
    if (!c) continue;
    relocate(g, c, r);
    c.ap = 0;
    c.hold = true;
    g.flags[postKey(c.id)] = r.id + 1;
    posted.add(c);
  }
  if (posted.size) g.supplyDirty = true;
}

/** (Peace at a price.) A corps posted by postGuards is kept as `cede:post:<corps>`: the province it guards, plus one. */
const postKey = (id: number): string => `cede:post:${id}`;

/**
 * A guard posted on ground got by a peace at a price comes off its hold once its holder has nobody left to guard it
 * against (cededBy: the truce has run out in peace, or the giver has fallen). One that has moved, fallen or changed
 * ground is forgotten. Read as each month opens (truceMonth).
 */
function freeGuards(g: Game): void {
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('cede:post:')) continue;
    const c = g.corps.find((u) => u.id === Number(k.slice(10))), r = g.regions[g.flags[k] - 1];
    if (!c || c.dead || !r || c.reg !== r.id || c.nat !== r.ctrl) { delete g.flags[k]; continue; }
    if (cededBy(g, r)) continue;
    c.hold = false;
    delete g.flags[k];
  }
}

/** (Peace at a price.) The corps that are fed where they stand, as the supply is drawn today: whatever their country's wars. */
function fedNow(g: Game): Set<Corps> {
  ensureSupply(g);
  return new Set(g.corps.filter((c) => !c.dead && c.kind !== 'fort' && !!g.supply[c.nat]?.[c.reg]));
}

/**
 * Peace at a price: nobody is left cut off by the treaty. A corps that was fed where it stood before the signing and
 * is not after it (the ground that fed it has changed owner, and what is left is ringed by ground it may not enter)
 * comes home the same day by the treaty's terms: to its country's nearest ground that is fed and has room for it, its
 * month spent, with one line of news for each place left. A corps with no such ground stays where it is.
 * (The playtest of 25 December 2026: four corps, 54,463 men, at Kangnung between two treaties' ground.)
 */
function bringHome(g: Game, fed: Set<Corps>): void {
  computeSupply(g);
  const by = new Map<string, { nat: string; from: Region; n: number }>();
  for (const c of [...g.corps]) {
    if (c.dead || !fed.has(c) || g.supply[c.nat]?.[c.reg]) continue;
    const ok = g.supply[c.nat], from = g.regions[c.reg];
    let best: Region | null = null, bd = Infinity;
    for (const r of g.regions) {
      if (r.id === from.id || r.owner !== c.nat || r.ctrl !== c.nat || !ok?.[r.id] || !hasRoom(g, r, c)) continue;
      const d = chartDist2(g, r, from);
      if (d < bd) { bd = d; best = r; }
    }
    if (!best) continue;
    relocate(g, c, best);
    c.ap = 0;
    const k = `${c.nat}:${from.id}`, row = by.get(k) ?? { nat: c.nat, from, n: 0 };
    row.n++;
    by.set(k, row);
  }
  const T = CEDE.says;
  for (const row of by.values()) headline(g, 'info', fill(row.n === 1 ? T.cutHome : T.cutHomeMany, { n: row.n, adj: g.nations[row.nat].adj, place: row.from.name }), g.human ?? row.nat, row.from.id);
  if (by.size) g.supplyDirty = true;
}

/**
 * The peace is signed between the player's country x and y. Each keeps what it holds: ground the one owned that the
 * other holds becomes the holder's before the signing (diplomacy.ts transfer), so that the signing hands nothing
 * back but a country's own capital; nobody stays on the other's ground (signPeace); the client states tied to
 * either leave the war with it; no third country's ground changes. A truce is written, the months counted and the
 * offer are struck, and the news is told under each flag. False if the two were not at war.
 * (A claim's settling, `settle`: only the ground y claimed and holds becomes its own, or none; the signing hands the rest back.)
 * (Peace at a price, `paid`: what y holds of x's and what x gives up beside it become y's; the signing hands back what x holds.)
 */
function makePeace(g: Game, x: string, y: string, settle: ParleySettle | null = null, paid: ParleyDeal | null = null, moves = true): boolean {
  const S = PARLEY.says;
  const pairs = wars(g, x, y);
  if (!pairs.some(([a, b]) => a === x && b === y)) return false;
  const moved = paid ? [...paid.keeps, ...paid.gives] : settle ? settleMoves(x, y, settle) : changes(g, x, y);
  const with_ = [...led(g, x, y), ...led(g, y, x)];
  const cx = camp(g, x, y), byHead = new Map(with_.map((n) => [n, headOf(g, n, led(g, x, y).includes(n) ? y : x)] as const)), wideWar = wide(g, x, y);
  // (Peace at a price: who is fed where he stands before anything changes hands, for bringHome at the end; and once the
  // great war is over the same for a peace that hands ground back, for its garrisons have as far to go.)
  const home = moves && (!!paid || (settle?.kind === 'back' && cedeOn(g))), fed = home ? fedNow(g) : null;
  // (Once the great war is over, and where a claim is settled: what the signing hands back is told, on either side.)
  const { mine: gaveBack, his: gotBack } = settle ? settleBack(g, x, y, settle) : { mine: [], his: [] }, swap = settle?.kind !== 'claim' && gaveBack.length + gotBack.length > 0;
  for (const m of moved) transfer(g, m.r, m.to);
  // (And whose the ground was that this peace settles on y's side: what it keeps, what it is given, what is handed back to it. cededBy.)
  if (paid) for (const r of [...moved.map((m) => m.r), ...paid.back]) { g.flags[byKey(r.id)] = natIndex(g, x); g.flags[atKey(r.id)] = g.turn; }
  // (Ground the signing itself hands back, either way, was not lost at a front: cededNotLost. The second playtest of late
  // wars, 26 December 2026: Turkey signed with its last three enemies, and its month was led by "The front gives way from
  // Sinai to Kuwait: four provinces lost".)
  const held = cedeSet(g) || afterSet(g) ? g.regions.map((r) => r.ctrl) : null;
  const signed: [string, string][] = [];
  for (const [a, b] of pairs) {
    if (!signPeace(g, a, b)) continue;
    signed.push([a, b]);
    for (const k of ['st:on', 'st:pushed', 'st:rest']) { delete g.flags[`${k}:${a}:${b}`]; delete g.flags[`${k}:${b}:${a}`]; }
    // (A client's war its tie made, or one its patron answered for, is over with the peace: far.ts keeps no note of it.)
    for (const k of ['tie', 'duty']) { delete g.flags[`${k}:${a}:${b}`]; delete g.flags[`${k}:${b}:${a}`]; }
  }
  if (held) for (const r of g.regions) if (r.ctrl !== held[r.id]) g.flags[atKey(r.id)] = g.turn;
  // A siege one of them laid to the other's town is over, with no news of its being raised (as siege.ts dropSieges).
  for (const r of g.regions) {
    if (g.flags[`siege:${r.id}`] === undefined || besiegers(g, r).length) continue;
    if (!signed.some(([a, b]) => r.ctrl === a || r.ctrl === b)) continue;
    for (const k of ['siege', 'sgby', 'sgm', 'sgs']) delete g.flags[`${k}:${r.id}`];
  }
  // (A garrison in a town handed back marches out: siege.ts.)
  siegeSweep(g);
  // (Peace at a price: a third country's troops on ground just given up, at peace with its new owner, go home as they do from ground that is taken.)
  if (paid) for (const m of moved) goHome(g, m.r);
  // (And the air groups on the fields of ground given up or handed back leave them the same day.)
  if (home) flyHome(g);
  g.supplyDirty = true;
  g.flags[tKey(x, y)] = g.turn;
  // (Peace talks in every war: a lesser ally that signed with its great power stands in that one's truce, and who signed
  // for it against whom is kept for as long as that truce is, truceLeft. Nothing answers for it by itself once the
  // war is over, as a mother country does for a dominion.)
  if (wideWar) for (const [a, b] of signed) for (const [n, e] of [[a, b], [b, a]]) { const h = byHead.get(n); if (h && principal(g, n) === n) g.flags[ledKey(n, e)] = natIndex(g, h); }
  // (And that he gave ground for it: who breaks one such word has broken it to all of them, wordHolds.)
  if (paid && (moved.length || paid.back.length)) g.flags[paidKey(x, y)] = g.turn;
  else delete g.flags[paidKey(x, y)];
  delete g.flags[nKey(x, y)];
  delete g.flags[oKey(x, y)];
  delete g.flags[hKey(x, y)];
  delete g.flags[wKey(x, y)];
  delete g.flags[fKey(x, y)];
  // (the claim it marched for is settled, or has come to nothing: its country looks round for another in time, sandclaims.ts)
  if (settle?.id) g.flags[`amb:done:${settle.id}`] = g.turn;
  // America's patience (roused.ts), on a peace between Japan and America: what is used up is set down to what one
  // blow costs, and never left at 'roused' or above. Nothing else of that rule is touched.
  const R = ROUSED;
  if (rousedOn(g) && [x, y].includes(R.nation) && [x, y].includes(PARLEY.power)) {
    const k = `roused:${R.nation}`;
    if (g.flags[k] !== undefined) g.flags[k] = Math.min(g.flags[k], R.struck, PARLEY.roused);
  }
  // The news, under each flag: one sentence, with the largest places that changed owner.
  const kept = moved.filter((m) => cx.includes(m.to)).map((m) => m.r), given = moved.filter((m) => !cx.includes(m.to)).map((m) => m.r);
  const line = (a: string, b: string, k: Region[], gv: Region[]): string =>
    fill(k.length && gv.length ? S.peaceBoth : k.length ? S.peaceKeeps : gv.length ? S.peaceGives : S.peaceNone, { A: nameOf(g, a, true), b: nameOf(g, b), kept: places(k), given: places(gv) });
  // ("Peace between the Soviet Union and Germany": the first name stands in the middle of the title, so it takes no capital of its own.)
  const head = fill(S.peaceHead, { A: nameOf(g, x), B: nameOf(g, y) }), T = CEDE.says, W = PARLEY.after.says;
  const back = paid ? paid.back : [];
  const paidLine = (a: string, b: string, both: string, gv: string, bk: string): string =>
    (given.length || back.length ? fill(given.length && back.length ? both : given.length ? gv : bk, { A: nameOf(g, a, true), b: nameOf(g, b), given: places(given), back: places(back) }) : line(a, b, [], []));
  const backLine = (a: string, b: string, gv: Region[], got: Region[]): string =>
    fill(gv.length && got.length ? W.peaceSwap : gv.length ? W.peaceBack : W.peaceGot, { A: nameOf(g, a, true), b: nameOf(g, b), given: few(gv), got: few(got) });
  // (A claim's settling, after the line on the ground it leaves with its claimant.)
  const besides = (gv: Region[], got: Region[]): string =>
    `${gv.length ? ` ${fill(S.besidesGive, { given: few(gv) })}` : ''}${got.length ? ` ${fill(S.besidesGet, { got: few(got) })}` : ''}`;
  // (Peace at a price: the works either side had on order in ground this peace takes out of its hands are taken back
  // with their cost, and its own news says so. The thread that tries to break the game, 26 December 2026: Japan's forts
  // ordered at Formosa and Taihoku stayed on its list in what was American ground, and were dropped the month they were
  // due, with the money and without a word. That is the fortune of war; it is no clause of a treaty he signs.)
  const orders = (a: string): string => {
    if (!paid && !(settle?.kind === 'back' && cedeOn(g))) return '';
    const gone = worksTakenBack(g, a, new Set([...moved.map((m) => m.r.id), ...back.map((r) => r.id)]));
    if (!gone.length) return '';
    const at = [...new Set(gone.map((b) => b.region))].map((id) => g.regions[id]);
    return ` ${fill(gone.length > 1 ? T.ordersBack : T.orderBack, { n: gone.length, at: places(at), sum: Math.round(gone.reduce((s, b) => s + b.cost, 0) * BUDGET.scale).toLocaleString('en-US') })}`;
  };
  say(g, head, (paid ? paidLine(x, y, T.paidBoth, T.paidGives, T.paidBack) : swap ? backLine(x, y, gaveBack, gotBack) : line(x, y, kept, given) + besides(gaveBack, gotBack)) + orders(x), x);
  say(g, head, (paid ? paidLine(y, x, T.gainBoth, T.gainGives, T.gainBack) : swap ? backLine(y, x, gotBack, gaveBack) : line(y, x, given, kept) + besides(gotBack, gaveBack)) + orders(y), y);
  // (Peace at a price: the dominions that signed with their mother country, told together.)
  for (const [m, e] of [[x, y], [y, x]]) {
    const them = with_.filter((n) => byHead.get(n) === m);
    if (them.length) say(g, head, fill(T.follow, { Names: names(g, them, true), are: them.length > 1 ? T.areMany : T.are, e: nameOf(g, e), P: nameOf(g, m, true) }), them[0]);
  }
  for (const [a, b] of signed) {
    if ((a === x && b === y) || with_.includes(a) || with_.includes(b)) continue;
    const c = a !== x ? a : b, e = c === a ? b : a, p = CLIENTS[c]?.patron ?? (c === a ? x : y);
    say(g, head, fill(S.client, { C: nameOf(g, c, true), e: nameOf(g, e), P: nameOf(g, p, true) }), c);
  }
  // (Peace at a price: what y's side has by it is taken over the same day, and nobody is left cut off by it. Last, so that the peace's own news is told first.)
  if (paid && moves) postGuards(g, [...moved.map((m) => m.r), ...paid.back]);
  if (fed) bringHome(g, fed);
  return true;
}

/** What the player is told when he asks, or accepts. */
export interface ParleyAnswer { ok: boolean; said: string }

/** Why y will not sign today, in the words of its refusal. */
function refusal(g: Game, x: string, y: string): string {
  const S = PARLEY.says, till = brokeTill(g, x);
  if (till !== null) return fill(CEDE.says.refuseBroke, { Name: nameOf(g, y, true), date: monthOf(till) });
  if (!asked(g, x, y)) return fill(PARLEY.after.says.refuse, { Name: nameOf(g, y, true), n: PARLEY.after.quiet, q: afterRead(g, x, y)?.quiet ?? 0 });
  const read = parleyRead(g, x, y), n = parleyMonths(g, y);
  const count = fill(S.count, { n: Math.min(n, parleyNeed(g)), months: parleyNeed(g) });
  // (The Pacific playtest: "it has not lost more ground to you than it has taken from you", said to a Japan that held
  // Guam and had lost nothing. It had; not by the lead it takes. The refusal names the lead and how far short he is.)
  const q = parleyGround(g, x, y), lead = parleyLead(g, y), short = lead - (q.lost - q.taken - q.before);
  const why = [...(read.sea ? [] : [S.whySea]), ...(read.land ? [] : [S.whyLand]), ...(read.ground ? [] : [fill(parleyOld(g, x, y) ? S.whyGroundOld : S.whyGround, { lead, n: short })])];
  if (!why.length) return fill(S.refuseMonths, { Name: nameOf(g, y, true), count });
  return fill(S.refuse, { Name: nameOf(g, y, true), why: why.length > 1 ? `${why.slice(0, -1).join(', ')} and ${why[why.length - 1]}` : why[0], months: parleyNeed(g), count });
}

/**
 * The player asks y for peace (`up`: it is his own month). Where y will sign, the peace is made at once and the
 * answer is its news; where it will not, the answer is a plain refusal that names what is not yet true, and the
 * months counted, at no cost and with no dice.
 */
export function parleyAsk(g: Game, y: string, up = true): ParleyAnswer {
  const S = PARLEY.says, me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return { ok: false, said: S.notCovered };
  if (!up) return { ok: false, said: S.notMonth };
  if (!parleySigns(g, y)) return { ok: false, said: refusal(g, me.id, y) };
  const at = g.headlines.length, terms = termsNow(g, me.id, y);
  if (!makePeace(g, me.id, y, terms === 'hold' ? null : terms)) return { ok: false, said: S.notCovered };
  return { ok: true, said: g.headlines[at]?.text ?? '' };
}

/** The countries that will sign today of those the great war's end reads, for one press that signs with all of them. */
export function parleyAll(g: Game): string[] {
  const me = player(g);
  return me && afterOn(g) ? parleyFoes(g).filter((y) => !!afterRead(g, me.id, y)?.terms) : [];
}
/** Every enemy he would be at peace with after that press: those, and the clients and dominions that leave the war with them. */
export function parleyEnds(g: Game): string[] {
  const me = player(g);
  return me ? [...new Set(parleyAll(g).flatMap((y) => wars(g, me.id, y).filter(([a]) => a === me.id).map(([, b]) => b)))] : [];
}
/** (Peace at a price.) The month from which an enemy signs with the player again after he broke a truce; '' where nothing keeps one from it. */
export function parleyBroke(g: Game): string {
  const me = player(g), till = me ? brokeTill(g, me.id) : null;
  return till === null ? '' : monthOf(till);
}
/** Signs with every one of them at once, each on the terms its own card names, and tells it as one peace. */
export function parleyAskAll(g: Game, up = true): ParleyAnswer {
  const S = PARLEY.says, T = PARLEY.after.says, me = player(g), all = parleyAll(g);
  if (!me || !all.length) return { ok: false, said: S.notCovered };
  if (!up) return { ok: false, said: S.notMonth };
  if (all.length === 1) return parleyAsk(g, all[0], up);
  const at = g.headlines.length, ours = camp(g, me.id), given: Region[] = [], kept: Region[] = [], got: Region[] = [], lost: Region[] = [], signed: string[] = [];
  for (const y of all) {
    // (A client's war may have ended with its patron's a moment ago.)
    if (!atWar(g, me.id, y)) { signed.push(y); continue; }
    const terms = termsNow(g, me.id, y), moved = changes(g, me.id, y, terms !== 'hold'), us = wide(g, me.id, y) ? camp(g, me.id, y) : ours, mine = moved.filter((m) => us.includes(m.to)).map((m) => m.r), his = moved.filter((m) => !us.includes(m.to)).map((m) => m.r);
    // (Peace at a price: the dominions that sign with their mother country are told with it.)
    const beside = led(g, y, me.id);
    if (!terms || !makePeace(g, me.id, y, terms === 'hold' ? null : terms)) continue;
    signed.push(y, ...beside);
    (terms === 'hold' ? kept : given).push(...mine);
    (terms === 'hold' ? lost : got).push(...his);
  }
  g.headlines.splice(at);
  const parts = [fill(T.all, { A: nameOf(g, me.id, true), names: names(g, signed) }), ...(given.length ? [fill(T.allGive, { places: few(given) })] : []), ...(got.length ? [fill(T.allGot, { places: few(got) })] : []),
    ...(kept.length ? [fill(T.allKeep, { places: few(kept) })] : []), ...(lost.length ? [fill(T.allLost, { places: few(lost) })] : [])];
  say(g, fill(T.allHead, { A: nameOf(g, me.id, true) }), parts.join(' '), me.id);
  return { ok: true, said: g.headlines[at]?.text ?? '' };
}

/**
 * The player accepts y's offer. An offer that no longer holds when he reaches for it is withdrawn there and then,
 * with its news.
 */
export function parleyAccept(g: Game, y: string, up = true): ParleyAnswer {
  const S = PARLEY.says, me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return { ok: false, said: S.notCovered };
  if (!up) return { ok: false, said: S.notMonth };
  if (g.flags[oKey(me.id, y)] === undefined) return { ok: false, said: fill(S.noOffer, { Name: nameOf(g, y, true) }) };
  const read = parleyRead(g, me.id, y), terms = termsNow(g, me.id, y);
  if (!terms) {
    const was = kinds[(g.flags[wKey(me.id, y)] ?? 0) - 1];
    delete g.flags[oKey(me.id, y)];
    delete g.flags[wKey(me.id, y)];
    const why = was === 'claim' ? lapseClaimWhy(g, me.id, y) : was === 'tired' ? S.lapseTired : was ? PARLEY.after.says.lapse : lapseWhy(read);
    const text = fill(S.lapse, { Name: nameOf(g, y, true), why });
    say(g, fill(S.lapseHead, { Name: nameOf(g, y, true) }), text, y);
    return { ok: false, said: theWords(text) };
  }
  const at = g.headlines.length;
  if (!makePeace(g, me.id, y, terms === 'hold' ? null : terms)) return { ok: false, said: S.notCovered };
  return { ok: true, said: g.headlines[at]?.text ?? '' };
}

// ---- The truce ------------------------------------------------------------------------------------------

/** The months a truce between two countries has left to run: 0 where none stands, or where the rule does not read. */
export function truceLeft(g: Game, a: string, b: string): number {
  if (silent(g)) return 0;
  const at = g.flags[tKey(a, b)] ?? g.flags[tKey(ledBy(g, a, b), ledBy(g, b, a))];
  if (at === undefined || !truceOn(g)) return 0;
  return Math.max(0, at + PARLEY.truce - g.turn);
}
/** (Peace talks in every war.) Who signed for a lesser ally against `e`, kept while that truce stands: `parley:led:<it>:<e>`, the great power's place in the list of countries. */
const ledKey = (n: string, e: string): string => `parley:led:${n}:${e}`;
/** The great power whose truce with `e`'s side a country stands in, or itself. */
function ledBy(g: Game, n: string, e: string): string {
  const i = g.flags[ledKey(n, e)];
  return i === undefined ? n : Object.keys(g.nations)[i] ?? n;
}

/**
 * (Peace at a price; the playtest of 25 December 2026: "Three months after Germany's defeat", said of a war that came
 * twenty-one months after it, the month a truce ran out.) True in the month the truce between two countries, or between
 * the countries that answer for them, has run its months: whoever tells of a war that follows says so.
 */
export function truceRanOut(g: Game, a: string, b: string): boolean {
  if (!cedeSet(g)) return false;
  return g.flags[ranKey(a, b)] === g.turn || g.flags[ranKey(principal(g, a), principal(g, b))] === g.turn;
}

/** The player's truces that run out within PARLEY.warn months, those ending in the same month told together: the month war may come again, how many months off, and with whom (the largest army first). */
export interface TruceEnding { turn: number; date: string; left: number; nats: string[]; /** The first of them as a title names it: no article. */ title: string; names: string; back: string[]; line: string }

/**
 * The game as it would stand were the truces between the player and these countries over and the war come again today:
 * for reading only (the coast watch asks it what shores of his they could land on, watchnow.ts). Its own list of the
 * countries, of whom each is at war with, and of the marks; everything else is the game's own and must not be written to.
 */
export function warAgain(g: Game, nats: string[]): Game {
  const me = g.human!, nations = { ...g.nations }, flags = { ...g.flags }, foes = nats.filter((n) => !atWar(g, me, n));
  nations[me] = { ...g.nations[me], atWar: [...g.nations[me].atWar, ...foes] };
  for (const n of foes) {
    nations[n] = { ...g.nations[n], atWar: [...g.nations[n].atWar, me] };
    delete flags[tKey(me, n)];
    delete flags[tKey(principal(g, me), principal(g, n))];
  }
  return { ...g, nations, flags };
}

/**
 * (The playtest of 25 December 2026: "The truce's end comes without a word. Britain with its dominions, the Netherlands
 * and the Soviet Union all came back the month it ran out; no row in his list the months before.") The truces of the
 * player's that run out soon, for his list: when, with whom, and which of them have allies still at war with him, for
 * those are the ones a tie of their own may bring back (`back`). Words only. Empty where the rule does not read, and
 * without Peace at a price (its switch off: the list reads as it did).
 */
export function truceEnding(g: Game): TruceEnding[] {
  const me = player(g);
  if (!me || silent(g) || !truceOn(g) || !cedeSet(g)) return [];
  const S = PARLEY.says, by = new Map<number, string[]>();
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:truce:')) continue;
    const [, , a, b] = k.split(':');
    if (a !== me.id && b !== me.id) continue;
    const other = a === me.id ? b : a, left = truceLeft(g, a, b);
    if (left <= 0 || left > PARLEY.warn || !g.nations[other]?.alive || atWar(g, a, b)) continue;
    const at = g.turn + left;
    by.set(at, [...(by.get(at) ?? []), other]);
  }
  const size = (n: string): number => g.nations[n].armyPeak;
  return [...by.entries()].sort((p, q) => p[0] - q[0]).map(([turn, list]) => {
    const nats = list.sort((p, q) => size(q) - size(p) || (p < q ? -1 : 1)), left = turn - g.turn, date = monthOf(turn);
    const back = nats.filter((n) => me.atWar.some((e) => g.nations[e]?.alive && allied(g, e, n)));
    const who = someNames(g, nats), when = left === 1 ? S.endNext : fill(S.endIn, { n: left });
    // (Which tie brings whom back is each rule's own to say, the Pacific's, the dominions', a client's: the list says who may, not who will.)
    const tail = !back.length ? (nats.length > 1 ? S.endQuiet : S.endQuietOne)
      : back.length === nats.length ? (nats.length > 1 ? S.endBackAll : S.endBackAllOne)
      : fill(S.endBackSome, { Names: someNames(g, back, true), have: back.length > 1 ? 'have' : 'has', them: back.length > 1 ? 'them' : 'it' });
    return { turn, date, left, nats, title: nameOf(g, nats[0]).replace(/^the /i, ''), names: who, back, line: `${fill(nats.length > 1 ? S.endMany : S.endOne, { names: who, when, date })} ${tail}` };
  });
}

/**
 * True while a truce bars war between the two: read wherever a war is made by any road but the player's own
 * declaration (game.ts declareWar and its ties, history's events, the Pacific's ties, the dominions, the clients,
 * guarantees, a freed country's old wars, a war owed, a spy caught). A client state is read as its patron, so
 * neither makes war on the other's client nor through its own. False with the switch off, so nothing is barred
 * that was not.
 */
export function truceBars(g: Game, a: string, b: string): boolean {
  if (silent(g)) return false;
  const pa = principal(g, a), pb = principal(g, b);
  if (pa !== pb && truceLeft(g, pa, pb) > 0 && !atWar(g, pa, pb)) return true;
  // (Peace at a price: a dominion that signed for itself, before that switch was on, keeps its own truce.)
  return cedeSet(g) && (pa !== a || pb !== b) && truceLeft(g, a, b) > 0 && !atWar(g, a, b);
}

/** The months the truce that bars war between the two (truceBars) still has to run: their own, or their patrons'. 0 where none does. */
export const truceStands = (g: Game, a: string, b: string): number => (truceBars(g, a, b) ? Math.max(truceLeft(g, principal(g, a), principal(g, b)), truceLeft(g, a, b)) : 0);

/**
 * (Peace at a price; the playtest of 25 December 2026: Japan gave the Dutch their oil ports back for peace, broke its
 * word a year later and took the three of them with a corps each, for a war with the Netherlands alone. Brian's pick of
 * 26 December 2026: "End all your peace deals".) Whom else the player gave ground to for a peace whose truce still
 * runs, were he to declare war on `b`, to whom he gave ground for peace as well: his word is one word, and each of them
 * is at war with him again the same day (wordBroken). The largest army first. None where `b`'s peace cost him no
 * ground: that truce is broken at the old price, a year in which nobody signs with him.
 */
export function wordHolds(g: Game, a: string, b: string): string[] {
  if (!CEDE.word || a !== g.human || !cedeOn(g) || !truceBars(g, a, b)) return [];
  const pa = principal(g, a), pb = principal(g, b);
  // (Peace talks in every war: a lesser ally stands in the truce of the great power that signed for it. War on it
  // breaks the word given to that one, who is at war with him again the same day, the first of the list.)
  const lead = signedFor(g, a, b), first = lead && g.nations[lead].alive && !g.nations[lead].dormant && !atWar(g, a, lead) && !allied(g, a, lead) ? [lead] : [];
  const to = lead ?? pb;
  if (g.flags[paidKey(pa, to)] === undefined && g.flags[paidKey(a, b)] === undefined) return first;
  return [...first, ...Object.keys(g.nations).filter((y) => y !== to && y !== pb && y !== b && g.nations[y].alive && !g.nations[y].dormant && g.flags[paidKey(pa, y)] !== undefined
    && truceLeft(g, pa, y) > 0 && !atWar(g, a, y) && !allied(g, a, y)).sort((p, q) => g.nations[q].armyPeak - g.nations[p].armyPeak || (p < q ? -1 : 1))];
}

/** (Peace talks in every war.) The great power that signed `b`'s truce with `a` for it, where one did and that truce still runs: else null. */
export function signedFor(g: Game, a: string, b: string): string | null {
  const lead = ledBy(g, b, a);
  return lead !== b && truceLeft(g, a, lead) > 0 ? lead : null;
}

/**
 * The day the player broke one such peace, once that war is declared (game.ts declareWar): the truces with the others
 * he gave ground to are over too, and the news says why, before each declares its war (`declare`, the game's own road,
 * with all that hangs on it: the dominions' war with Britain's, the Dutch and the Pacific's ties). The war is of his own
 * making: he is counted as the one who began it when the next price is reckoned (asksOf), and nobody is caught unready.
 */
export function wordBroken(g: Game, a: string, b: string, to: string[], declare: (y: string) => void): void {
  const all = to.filter((y) => g.nations[y]?.alive && !allied(g, a, y)), T = CEDE.says;
  if (!all.length) return;
  // (Peace talks in every war: the great power that signed for the country he made war on. Its truce is broken with
  // that one's, and the news says so in a line of its own; whom else he gave ground to follow in the old words.)
  const lead = all.find((y) => y !== b && y === ledBy(g, b, a)), rest = all.filter((y) => y !== lead), to_ = lead ?? principal(g, b);
  for (const y of all) for (const k of [tKey(a, y), paidKey(a, y)]) delete g.flags[k];
  if (lead) say(g, fill(T.wordHead, { Name: nameOf(g, lead, true) }), fill(PARLEY.every.says.ledWord, { A: nameOf(g, a, true), b: nameOf(g, b), Name: nameOf(g, lead, true) }), lead);
  if (rest.length) say(g, rest.length > 1 ? T.wordHeadMany : fill(T.wordHead, { Name: nameOf(g, rest[0], true) }),
    fill(rest.length > 1 ? T.wordMany : T.word, { A: nameOf(g, a, true), b: nameOf(g, to_), names: names(g, rest) }), rest[0]);
  for (const y of all) {
    if (!atWar(g, a, y)) declare(y);
    delete g.flags[`sneak:${y}:${a}`];
    g.flags[`war:${a}:${y}`] = g.turn;
  }
}

/**
 * A declaration of war the truce stands against (game.ts declareWar): true where it may go on, which is only where
 * the declarer is the player's own country. The truce is over that day, and the news says who ended it.
 */
export function truceEnds(g: Game, a: string, b: string): boolean {
  if (a !== g.human) return false;
  const pa = principal(g, a), pb = principal(g, b);
  delete g.flags[tKey(pa, pb)];
  delete g.flags[paidKey(pa, pb)];
  say(g, PARLEY.says.brokenHead, fill(PARLEY.says.broken, { A: nameOf(g, a, true), b: nameOf(g, pb) }), a);
  // (Peace at a price, note A62: "Breaking the truce is one press with no price named". For a year nobody signs with him,
  // and what was offered him is withdrawn that day.)
  if (cedeOn(g)) {
    for (const k of [tKey(a, b), paidKey(a, b)]) delete g.flags[k];
    g.flags[brokeKey(a)] = g.turn;
    for (const y of g.nations[a].atWar) {
      if (g.flags[oKey(a, y)] === undefined) continue;
      delete g.flags[oKey(a, y)];
      delete g.flags[wKey(a, y)];
      say(g, fill(PARLEY.says.lapseHead, { Name: nameOf(g, y, true) }), fill(PARLEY.says.lapse, { Name: nameOf(g, y, true), why: CEDE.says.lapseBroke }), y);
    }
  }
  return true;
}

/** What the declare card says of war on a country the player stands in a truce with: null where there is none. */
export function parleyWarLine(g: Game, by: string, on: string): string | null {
  if (silent(g) || by !== g.human || !truceBars(g, by, on)) return null;
  const pb = principal(g, on);
  const line = fill(PARLEY.says.warLine, { Name: nameOf(g, pb), n: truceLeft(g, principal(g, by), pb) || truceLeft(g, by, on), truce: PARLEY.truce });
  if (!cedeOn(g)) return line;
  const T = CEDE.says, all = wordHolds(g, by, on), lead = signedFor(g, by, on), too = all.filter((y) => y !== lead);
  const divs = (list: string[]): string => { const n = Math.round(list.reduce((t, y) => t + fieldArmy(g, y), 0)); return n === 1 ? T.wordDiv : fill(T.wordDivs, { n }); };
  // (Peace talks in every war: the great power that signed for it comes first, in a sentence of its own.)
  const led = lead && all.includes(lead) ? ` ${fill(PARLEY.every.says.ledWar, { b: nameOf(g, on, true), Name: nameOf(g, lead), divs: divs([lead]) })}` : '';
  return `${line} ${fill(T.warLine, { broke: CEDE.broke })}${led}${too.length ? ` ${fill(too.length > 1 ? T.wordWarMany : T.wordWar, { names: names(g, too), divs: divs(too) })}` : ''}`;
}

// ---- What the player reads ------------------------------------------------------------------------------

/** One condition as a card says it: met or not, and no figure (the idiom of danger.ts TermsCard). */
/** One condition: what it asks, whether it holds, and where it does not, how far off it is (`now`, '' where it holds). */
export interface ParleyRow { text: string; met: boolean; now: string }
/** The peace talks with one enemy, as both interfaces say them. */
export interface ParleyCard {
  nat: string; name: string;
  label: string; rows: ParleyRow[];
  /** The ground count laid open under its row, where that row is not met (groundLedger): what counts for him, what against him, and the sum against the lead it takes. Empty where the row is met, and where the peace can be made today. */
  ledger: string[];
  /** The months counted of the months wanted, and the same in words: "3 of 6 months". */
  n: number; of: number; months: string;
  /** Why the count stands at nothing though every row reads met today (the count is the month's opening's, the rows are now's); '' otherwise. */
  late: string;
  /** What follows: "America will sign if you ask." or "America will not talk yet." */
  then: string; signs: boolean;
  /** The line that says its end is near with no treaty at all (fallLine); '' while that is far off. */
  fall: string;
  /** True where that line says it is about to give up. */
  fallDue?: boolean;
  /** True while its offer of peace stands. */
  offer: boolean;
  /** The line that says its offer stands, and while what. */
  offered: string;
  /** Where it would sign for a claim's settling (a war it began for a province, where nothing is scripted): the words of the buttons and the chip, which say those terms. Absent for a peace in which each side keeps what it holds. */
  tips?: { ask: string; accept: string; chip: string };
  /** While its offer stands: his own provinces it holds that the peace would bring back, the dearest first (the campaign playtest of 26 December 2026, find 7). Absent where none comes back. */
  back?: number[];
  /** True for such an offer in the last month its army stands still for his answer, and from then on: his list shows it in red. */
  urgent?: boolean;
  /** Once the great war is over: of those lines the ones that name ground, for the button that signs with several. */
  moves?: string[];
  /** Once the great war is over: the label is a sentence, with nothing after it that it opens. */
  after?: true;
  /** What a peace today would do, in plain lines: each side keeps what it holds, and the largest places each would keep. */
  terms: string[];
  /** What the peace would cost him in money, where it can be made today and would end his last war (warpurse.ts peacePurse): his industry goes back to its peacetime share. '' otherwise. */
  price: string;
  /** (Peace at a price, cedepeace.ts, with its switch on.) What it would sign for today though it will not sign as things stand, or why it names no price. Absent with the switch off, and where it signs today. */
  cede?: ParleyPrice;
  /** (Once the great war is over, a war begun since that it will not sign as things stand.) What holding on would win him for nothing, beside its price. */
  hold?: string;
  /** (The same switch as the price.) The dominions that sign with it: "Canada and Australia sign when Britain does." Absent where there are none. */
  with?: string;
  /** Those dominions by name, the largest army first: a count of the countries a peace ends the war with reads them too. Absent where there are none. */
  beside?: string[];
  /** The whole of it in plain lines, for an interface that draws lines. */
  lines: string[];
}
/** A truce the player stands in. */
export interface ParleyTruce { nat: string; name: string; left: number; of: number; line: string }
export interface ParleyView { cards: ParleyCard[]; truces: ParleyTruce[]; /** Enemies near their end with whom there are no talks (parleyFalls). */ falls: ParleyFall[] }

/** How far off, in the words of parley.json 'far': the first line whose number the enemy's share of the player's reaches. */
function far(rows: [number, string][], his: number, yours: number): string {
  const share = yours > 0 ? his / yours : Infinity;
  return (rows.find(([from]) => share >= from) ?? rows[rows.length - 1])[1];
}

/**
 * The end that needs no treaty, said on PEACE TALKS (words only; a playtest of December 2026: Tokyo and nine more home
 * provinces American, "You are 20 short", 0 of 4 months, and a month later Japan gave up with no line anywhere that
 * said so). A country the computer runs gives up when what it has lost outweighs its will (game.ts collapseScore
 * against its resilience): the 3D game draws that will as a bar beside each power, red below PARLEY.fall.alarm. For an
 * enemy whose capital is taken or under siege, or whose bar is red: what of it he can see on the map (its capital, the
 * share of its homeland in enemy hands), how much will is left, and where the fall's own check would end it this
 * month (collapseTo) that it is about to. '' otherwise, and where the siege's rules are not read.
 */
export function fallLine(g: Game, x: string, y: string): string { return fallRead(g, x, y)?.line ?? ''; }

/** That line, and whether it says the enemy is about to give up (`due`: the fall's own check would end it this month). Null where fallLine is ''. */
export function fallRead(g: Game, x: string, y: string): { line: string; due: boolean } | null {
  const n = g.nations[y];
  if (!n?.alive || n.capital < 0 || y === g.human || g.flags.open !== 1 || !siegeRules(g)) return null;
  const S = PARLEY.says, lost = capitalLost(g, y), will = 1 - collapseScore(g, y) / n.resilience;
  if (!(lost > 0) && !(will < PARLEY.fall.alarm)) return null;
  const holder = g.regions[n.capital].ctrl, home = homeLost(g, y), pct = (v: number): number => Math.max(1, Math.round(v * 100));
  const parts = [
    ...(lost >= 1 ? [holder === x ? S.fallCapYours : fill(S.fallCapTaken, { holder: nameOf(g, holder) })] : lost > 0 ? [S.fallCapSiege] : []),
    ...(home > 0 ? [fill(S.fallHome, { pct: pct(home) })] : []),
  ];
  const words = { Name: nameOf(g, y, true), why: parts.length ? ` ${parts.join(' ')}` : '' };
  if (will > 0) return { line: fill(S.fallNear, { ...words, pct: pct(will), weighs: S.fallWeighs }), due: false };
  const due = !!collapseTo(g, y, x);
  return { line: due ? fill(S.fallDue, words) : fill(S.fallStands, { ...words, stand: Math.round(SIEGE.stand * 100) }), due };
}

/**
 * What would make an enemy the computer runs give up, for a goal that asks it (GOALS, "Beat the Soviet Union": a war of
 * December 2026 with Moscow taken and nine months left said only that it was still in the war). Near its end, the line
 * of fallRead; before that, how much of its will is left and what wears it down. '' where neither is read.
 */
export function fallGoal(g: Game, x: string, y: string): string {
  const n = g.nations[y], near = fallLine(g, x, y);
  if (near || !n?.alive || n.capital < 0 || y === g.human || g.flags.open !== 1 || !siegeRules(g)) return near;
  const S = PARLEY.says, will = 1 - collapseScore(g, y) / n.resilience;
  return fill(S.fallGoal, { pct: Math.min(100, Math.max(1, Math.round(will * 100))), weighs: S.fallWeighs });
}

/** An enemy near its end with whom there are no talks: its line alone. */
export interface ParleyFall { nat: string; name: string; line: string; due: boolean }

/**
 * The enemies of the player near their end that the talks do not read (the playtest by hand of 25 December 2026: from
 * the Soviet chair in July 1944, Berlin besieged and about 30% of Germany's will left, the room listed Japan alone,
 * and in November 1943, at war with no country the talks read, there was no room at all). Each standing country the
 * computer runs that he is at war with and that has a line (fallRead), no client's war among them: the line alone,
 * with nothing to ask. The largest army first. Words only: the talks read the wars they read.
 */
export function parleyFalls(g: Game): ParleyFall[] {
  const me = player(g);
  if (!me || !parleyOn(g)) return [];
  const out: ParleyFall[] = [];
  for (const y of me.atWar) {
    const Y = g.nations[y];
    if (!Y || !Y.alive || Y.dormant || y === me.id || covered(g, me.id, y) || tieWar(g, me.id, y)) continue;
    const f = fallRead(g, me.id, y);
    if (f) out.push({ nat: y, name: nameOf(g, y, true), line: f.line, due: f.due });
  }
  return out.sort((a, b) => g.nations[b.nat].armyPeak - g.nations[a.nat].armyPeak || (a.nat < b.nat ? -1 : 1));
}

/**
 * The ground count laid open, for the row that is not met. (The Pacific playtest of December 2026, America against
 * Japan: "You are 2 short", two islands taken, "1 short", another group taken, "3 short", and nothing on the page said
 * what had been counted: that an ally's gain or loss moves it, that an atoll may count for nothing, or how large a lead
 * it takes.) Three lines: what counts for him place by place, what counts against him, and the sum against the lead.
 * Words only: every number is parleyGround's and parleyLead's.
 */
function groundLedger(g: Game, x: string, y: string): string[] {
  const S = PARLEY.says, L = PARLEY.ledger, q = parleyGround(g, x, y), lead = parleyLead(g, y);
  const sx = side(g, x, y), sy = side(g, y, x), ox = folk(g, x, y), oy = folk(g, y, x);
  const byWorth = (a: Region, b: Region): number => worth(g, b) - worth(g, a) || (a.name < b.name ? -1 : 1);
  const said = (rs: Region[]): string => {
    const by = rs.filter((r) => worth(g, r) > 0).sort(byWorth), shown = by.slice(0, L.shown), rest = by.slice(L.shown);
    return `${shown.map((r) => `${r.name} (${worth(g, r)})`).join(', ')}${rest.length ? fill(S.ledgerMore, { n: rest.length, worth: rest.reduce((t, r) => t + worth(g, r), 0) }) : ''}`;
  };
  // (An atoll of no worth: named, so that taking one more is not mistaken for a step toward the lead.)
  const nil = (rs: Region[]): string => {
    const by = rs.filter((r) => !worth(g, r)).sort((a, b) => (a.name < b.name ? -1 : 1)), names = by.slice(0, L.nil).map((r) => r.name);
    return by.length ? ` ${fill(S.ledgerNil, { places: `${names.join(', ')}${by.length > names.length ? fill(S.ledgerNilMore, { n: by.length - names.length }) : ''}` })}` : '';
  };
  const held = g.regions.filter((r) => r.ctrl !== r.owner && oy.has(r.owner) && sx.has(r.ctrl));
  const gone = g.regions.filter((r) => r.ctrl !== r.owner && ox.has(r.owner) && sy.has(r.ctrl));
  const base = q.before > 0 ? fill(S.ledgerBaseFor, { n: q.before }) : q.before < 0 ? fill(S.ledgerBaseAgainst, { n: -q.before }) : '';
  const have = q.lost - q.taken - q.before;
  return [
    `${q.lost ? fill(S.ledgerFor, { n: q.lost, places: said(held) }) : S.ledgerForNone}${nil(held)}`,
    `${q.taken ? fill(S.ledgerAgainst, { n: q.taken, places: said(gone) }) : S.ledgerAgainstNone}${nil(gone)}`,
    // (Nothing on either side and nothing from the first day: said in a plain line, not as a sum of noughts. Found by the
    // screen check of 26 December 2026.)
    !q.lost && !q.taken && !q.before ? fill(S.ledgerSumNone, { lead })
      : fill(S.ledgerSum, { lost: q.lost, taken: q.taken, base, have: have > 0 ? fill(S.ledgerHaveFor, { n: have }) : have < 0 ? fill(S.ledgerHaveAgainst, { n: -have }) : S.ledgerHaveNone, lead }),
  ];
}

/**
 * How far off each condition is, for the player to work by: his enemy's fleet and its army at the front against his
 * own in words, and how much ground he is short of with the places that would count most (what the enemy owns that his
 * side does not hold, and what of his own the enemy's side holds), those that touch ground his side holds first.
 */
function howFar(g: Game, x: string, y: string, read: ParleyRead): { sea: string; land: string; ground: string } {
  const S = PARLEY.says, out = { sea: '', land: '', ground: '' };
  if (!read.sea) { const s = parleySea(g, x, y); out.sea = fill(S.seaNow, { far: far(PARLEY.far.sea, s.his, s.yours) }); }
  if (!read.land) { const l = parleyLand(g, x, y); out.land = fill(S.landNow, { far: far(PARLEY.far.land, l.his, l.yours) }); }
  if (!read.ground) {
    const q = parleyGround(g, x, y), n = parleyLead(g, y) - (q.lost - q.taken - q.before);
    const sx = side(g, x, y), sy = side(g, y, x), ox = folk(g, x, y), oy = folk(g, y, x);
    // (The Pacific playtest of December 2026: Japan, three short against America, was told "New York (6), Chicago (5),
    // Detroit (4)". What would close the gap for this player: first what he has lost himself, then the enemy's own
    // ground beside ground his side holds, or failing that its coasts nearest a port of his side on the map; and the
    // one place that counts most where none of those names it. Words only: the count is parleyGround's.)
    const said = (rs: Region[]): string => rs.map((r) => `${r.name} (${worth(g, r)})`).join(', ');
    const byWorth = (a: Region, b: Region): number => worth(g, b) - worth(g, a) || (a.name < b.name ? -1 : 1);
    const own = g.regions.filter((r) => worth(g, r) > 0 && ox.has(r.owner) && sy.has(r.ctrl)).sort(byWorth).slice(0, 4);
    const theirs = g.regions.filter((r) => worth(g, r) > 0 && oy.has(r.owner) && !sx.has(r.ctrl));
    const near = theirs.filter((r) => r.nb.some((j) => sx.has(g.regions[j].ctrl))).sort(byWorth).slice(0, 4);
    const ports = g.regions.filter((r) => r.port && sx.has(r.ctrl));
    // (Worked out once a province: a sort asks it at every comparison, and a side has a hundred ports.)
    const off = new Map<Region, number>();
    const away = (r: Region): number => { let d = off.get(r); if (d === undefined) off.set(r, (d = ports.reduce((m, q) => Math.min(m, Math.hypot(q.x - r.x, q.y - r.y)), Infinity))); return d; };
    const sea = near.length >= 2 || !ports.length ? [] : theirs.filter((r) => r.seas.length > 0 && !near.includes(r)).sort((a, b) => away(a) - away(b) || byWorth(a, b)).slice(0, 3);
    const top = theirs.slice().sort(byWorth)[0];
    const parts = [
      ...(own.length ? [fill(S.groundOwn, { places: said(own) })] : []),
      ...(near.length ? [fill(S.groundNear, { places: said(near) })] : []),
      ...(sea.length ? [fill(S.groundSea, { places: said(sea) })] : []),
      ...(top && ![...near, ...sea].includes(top) ? [fill(S.groundTop, { places: said([top]) })] : []),
    ];
    out.ground = parts.length ? fill(S.groundNow, { n, places: parts.join(' ') }) : fill(S.groundNone, { n });
  }
  return out;
}

/** The talks with y as the player reads them: null where the rule does not read that war. */
export function parleyCard(g: Game, y: string): ParleyCard | null {
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return null;
  const after = afterRead(g, me.id, y);
  if (after && (after.terms || !asked(g, me.id, y)) && !settleOf(g, me.id, y) && !(asked(g, me.id, y) && parleyMonths(g, y) >= parleyNeed(g) && parleyRead(g, me.id, y).all)) return afterCard(g, me.id, y, after);
  const S = PARLEY.says, Name = nameOf(g, y, true);
  const need = parleyNeed(g), read = parleyRead(g, me.id, y), n = Math.min(parleyMonths(g, y), need);
  const offer = g.flags[oKey(me.id, y)] !== undefined, now = termsNow(g, me.id, y), settle = now && now !== 'hold' ? now : null;
  const till = brokeTill(g, me.id), signs = (n >= need && read.all && till === null) || !!settle;
  // (Once the great war is over and this war begun since: beside its price stands what holding on would win him for nothing.)
  const hold = after && !after.terms && !signs && !offer && till === null ? fill(PARLEY.after.says.waitFree, { n: Math.min(after.quiet, PARLEY.after.quiet), of: PARLEY.after.quiet }) : '';
  const moved = changes(g, me.id, y), cx = camp(g, me.id, y);
  const mine = moved.filter((m) => cx.includes(m.to)).map((m) => m.r), his = moved.filter((m) => !cx.includes(m.to)).map((m) => m.r);
  // (A claim's settling: what his own side would hand back is named wherever its terms are said.)
  const claimed = settle ? places(settle.ground) : '', hands = settle ? settleBack(g, me.id, y, settle).mine : [];
  const give = hands.length ? fill(S.settleGive, { mine: places(hands, 8) }) : '', also = hands.length ? ` ${fill(S.settleGive, { mine: few(hands) })}` : '';
  const words = { Name, name: nameOf(g, y), places: claimed, truce: PARLEY.truce, mine: few(hands), also };
  const terms = settle ? [...(settle.kind === 'claim' ? [fill(S.claimTerms, words)] : give ? [] : [fill(S.tiredTerms, words)]), ...(give ? [give] : [])]
    : [S.terms, ...(mine.length ? [fill(S.termsKeep, { places: places(mine) })] : []), ...(his.length ? [fill(S.termsGive, { Name, places: places(his) })] : [])];
  const stands = settle?.kind === 'claim' ? standWords(g, me.id, y) : '', rival = rivalWar(g, y);
  const left = settle?.kind === 'claim' ? standLeft(g, me.id, y) : null, urgent = offer && left !== null && left <= 0;
  const offered = `${fill(settle ? (settle.kind === 'claim' ? (rival ? S.rivalOffered : S.claimOffered) : S.tiredOffered) : S.offered, words)}${stands ? ` ${stands}` : ''}`;
  const tip = settle ? (settle.kind === 'claim' ? `${fill(S.claimTip, words)}${also}` : fill(give ? S.tiredTipGive : S.tiredTip, words)) : '';
  const tips = settle ? { ask: tip, accept: tip, chip: `${fill(settle.kind === 'claim' ? (rival ? S.rivalChipTip : S.claimChipTip) : give ? S.tiredChipTipGive : S.tiredChipTip, words)}${stands ? ` ${stands}` : ''}` } : undefined;
  const off = howFar(g, me.id, y, read);
  const rows: ParleyRow[] = [{ text: S.sea, met: read.sea, now: off.sea }, { text: S.land, met: read.land, now: off.land }, { text: fill(parleyOld(g, me.id, y) ? S.groundOld : S.ground, { lead: parleyLead(g, y) }), met: read.ground, now: off.ground }];
  // (Not where the peace can be made today: an offer for a claim's settling stands whatever the count says.)
  const ledger = read.ground || signs || offer ? [] : groundLedger(g, me.id, y);
  const months = fill(S.count, { n, months: need });
  const label = fill(S.label, { Name, months: need });
  // (The Pacific playtest, January 1945: three times Yes and "0 of 6 months", three months running, with no word why.)
  const late = !n && read.all ? S.countLate : '';
  const cede = signs || offer || till !== null ? null : priceCard(g, me.id, y), beside = led(g, y, me.id);
  const then = till !== null ? fill(CEDE.says.wontBroke, { Name, date: monthOf(till) }) : fill(settle ? (settle.kind === 'claim' ? S.claimSign : give ? S.tiredSignGive : S.tiredSign) : signs ? S.willSign : cede?.deal ? CEDE.says.then : S.wontTalk, words);
  const with_ = beside.length ? fill(CEDE.says.with, { names: names(g, beside, true), sign: beside.length > 1 ? CEDE.says.signMany : CEDE.says.sign, name: nameOf(g, y) }) : '';
  const fell = fallRead(g, me.id, y), fall = fell?.line ?? '';
  // (The Pacific playtest, August 1945: America's income fell by two thirds the instant it accepted, and nothing had said so.)
  const price = signs || offer ? peacePurse(g, me.id, wars(g, me.id, y).filter(([a]) => a === me.id).map(([, b]) => b)) : '';
  const lines = [
    `${label}:`,
    ...rows.map((r) => `${r.text}: ${r.met ? S.met : S.notMet}.${r.now ? ` ${r.now}` : ''}`),
    ...ledger,
    `${cap(months)}.${late ? ` ${late}` : ''}`,
    offer ? offered : then,
    ...(cede ? [cede.line] : []),
    ...(hold ? [hold] : []),
    ...(with_ ? [with_] : []),
    ...(fall ? [fall] : []),
    ...(signs || offer ? terms : []),
    ...(price ? [price] : []),
  ];
  // (Anything goes, Romania, March 1941: Poland stood in seven of nine provinces, and its offer to give back six was a white
  // row under NEXT AIM.) A seat of government goes home by any peace; the rest only where the claim's settling says so.
  const back = offer ? changes(g, me.id, y, true).filter((m) => m.from === me.id && (settle ? !settle.ground.includes(m.r) : m.r.id === me.capital)).map((m) => m.r)
    .sort((a, b) => Number(b.id === me.capital) - Number(a.id === me.capital) || b.vp - a.vp || (a.name < b.name ? -1 : 1)).map((r) => r.id) : [];
  return { nat: y, name: nameOf(g, y, true), label, rows, ledger, n, of: need, months, late, then, signs, fall, ...(fell?.due ? { fallDue: true } : {}), offer, offered, ...(tips ? { tips } : {}), ...(urgent ? { urgent } : {}), ...(back.length ? { back } : {}), terms, price, ...(cede ? { cede } : {}), ...(hold ? { hold } : {}), ...(with_ ? { with: with_, beside: beside.map((n) => nameOf(g, n, true)) } : {}), lines };
}

/** The talks with y once the great war is over, as the player reads them: the terms today, and what holding on would win him. */
function afterCard(g: Game, x: string, y: string, a: AfterRead): ParleyCard {
  const S = PARLEY.says, T = PARLEY.after.says, of = PARLEY.after.quiet, n = Math.min(a.quiet, of), left = of - n;
  const words = { Name: nameOf(g, y, true), name: nameOf(g, y), n, of, left, truce: PARLEY.truce, mine: places(a.mine, 8), his: places(a.his, 8) };
  const hold = a.terms === 'stand', back = a.terms === 'back';
  // The months count only where they would change the terms: he holds ground of its, or the war is too young to end by itself.
  const counts = back ? a.mine.length > 0 : !a.terms;
  const terms = !a.terms ? [] : hold ? [S.terms, ...(a.mine.length ? [fill(S.termsKeep, { places: words.mine })] : []), ...(a.his.length ? [fill(S.termsGive, { Name: words.Name, places: words.his })] : []), ...(a.seats.length ? [fill(T.seats, { places: places(a.seats) })] : [])]
    : [...(a.mine.length ? [fill(T.give, words)] : []), ...(a.his.length ? [fill(T.get, words)] : []), ...(!a.mine.length && !a.his.length ? [T.none] : []), ...(a.mine.length ? [fill(left === 1 ? T.wait1 : T.wait, words)] : [])];
  const moves = terms.filter((t) => t !== S.terms && t !== T.none).slice(0, back && a.mine.length ? -1 : undefined);
  // (Peace at a price: he broke a truce, and nothing is to be had by counting before the year is out.)
  const till = brokeTill(g, x);
  const rows: ParleyRow[] = counts && till === null ? [{ text: fill(T.quiet, words), met: n >= of, now: '' }] : [];
  const months = fill(S.count, { n, months: of }), offer = g.flags[oKey(x, y)] !== undefined && !!a.terms, then = till !== null ? fill(CEDE.says.wontBroke, { Name: words.Name, date: monthOf(till) }) : fill(a.terms ? S.willSign : S.wontTalk, words);
  const tip = !a.terms ? '' : fill(hold ? T.tipStand : a.mine.length ? T.tipBack : a.his.length ? T.tipGot : T.tipNone, words), label = fill(a.terms ? T.label : till !== null ? T.labelBroke : T.labelYoung, words);
  // (And, as on any card: who signs with it, whether its end is near with no treaty at all, and what the peace does to his money.)
  const beside = led(g, y, x), with_ = beside.length ? fill(CEDE.says.with, { names: names(g, beside, true), sign: beside.length > 1 ? CEDE.says.signMany : CEDE.says.sign, name: words.name }) : '';
  const fell = fallRead(g, x, y), fall = fell?.line ?? '', price = a.terms ? peacePurse(g, x, wars(g, x, y).filter(([c]) => c === x).map(([, b]) => b)) : '', counted = counts && till === null ? months : '';
  return { nat: y, name: words.Name, label, rows, ledger: [], n, of, months: counted, late: '', then, signs: !!a.terms, offer, offered: fill(T.offered, words), ...(a.terms ? { tips: { ask: tip, accept: tip, chip: fill(T.chipTip, { Names: words.Name }) } } : {}), after: true, moves, terms, price, fall, ...(fell?.due ? { fallDue: true } : {}), ...(with_ ? { with: with_, beside: beside.map((n) => nameOf(g, n, true)) } : {}),
    lines: [label, ...rows.map((r) => `${r.text}: ${r.met ? S.met : S.notMet}.`), ...(counted ? [`${cap(counted)}.`] : []), offer ? fill(T.offered, words) : then, ...(with_ ? [with_] : []), ...(fall ? [fall] : []), ...terms, ...(price ? [price] : [])] };
}

/** True where the player has something to read of it: a war the rule reads, a truce he stands in, or an enemy near its end. Cheap, for the list of rooms. */
export function parleyHas(g: Game): boolean {
  const me = player(g);
  if (!me || silent(g) || !truceOn(g)) return false;
  if (me.atWar.some((y) => covered(g, me.id, y))) return true;
  if (flagNames(g).some((k) => { if (!k.startsWith('parley:truce:')) return false; const [, , a, b] = k.split(':'); return (a === me.id || b === me.id) && truceLeft(g, a, b) > 0 && !atWar(g, a, b); })) return true;
  // (Or an enemy near its end with whom there are no talks: its line is the room's then.)
  return parleyFalls(g).length > 0;
}

/**
 * (Speed, 26 December 2026.) What the chief's list asks of the talks at every click, short of drawing every enemy's card
 * with its price, its ground and its fleets: whether an offer stands among parleyView's cards, and the enemies about to
 * give up, the talks' own first and then those there are no talks with, as parleyView's cards and falls say it.
 */
export function parleyOffered(g: Game): boolean {
  const me = player(g);
  return !!me && !silent(g) && truceOn(g) && parleyFoes(g).some((y) => g.flags[oKey(me.id, y)] !== undefined);
}
export function parleyDue(g: Game): { name: string; line: string }[] {
  const me = player(g);
  if (!me || silent(g) || !truceOn(g)) return [];
  const talks = parleyFoes(g).map((y) => ({ y, f: fallRead(g, me.id, y) })).filter((x) => x.f?.due).map((x) => ({ name: nameOf(g, x.y, true), line: x.f!.line }));
  return [...talks, ...parleyFalls(g).filter((f) => f.due).map((f) => ({ name: f.name, line: f.line }))];
}

/** Everything of the rule the player can read today: the talks with each enemy it reads, the truces he stands in, and the enemies near their end with whom there are no talks. Null where the rule does not read or he has none of them. */
export function parleyView(g: Game): ParleyView | null {
  // (Speed, 26 December 2026: the chief's list asks for it three times, and each time every enemy's card was read anew.)
  const L = lookAt(g);
  return L ? L.once('parley view', () => viewNow(g)) : viewNow(g);
}
function viewNow(g: Game): ParleyView | null {
  const me = player(g);
  if (!me || silent(g) || !truceOn(g)) return null;
  const cards = parleyFoes(g).map((y) => parleyCard(g, y)).filter((c): c is ParleyCard => !!c);
  // (The playtest of 25 December 2026: "whoever is paid first decides who can still be paid, and no card says so".)
  // Where two enemies' prices name some of the same ground, each one's button says who else asks for it.
  const priced = cards.filter((c) => c.cede?.deal?.asked.length);
  for (const c of priced) {
    const d = c.cede!.deal!, same = priced.filter((o) => o !== c && o.cede!.deal!.asked.some((id) => d.asked.includes(id))).map((o) => o.nat);
    if (same.length) d.order = fill(CEDE.says.tipOrder, { Names: someNames(g, same, true), ask: same.length > 1 ? CEDE.says.askMany : CEDE.says.ask });
  }
  const truces: ParleyTruce[] = [];
  for (const k of flagNames(g)) {
    if (!k.startsWith('parley:truce:')) continue;
    const [, , a, b] = k.split(':');
    if (a !== me.id && b !== me.id) continue;
    const other = a === me.id ? b : a, left = truceLeft(g, a, b);
    if (left <= 0 || !g.nations[other]?.alive || atWar(g, a, b)) continue;
    // (Peace at a price: and whom else he would have on his hands again, were he to break it.)
    const too = wordHolds(g, me.id, other), T = CEDE.says;
    truces.push({ nat: other, name: nameOf(g, other, true), left, of: PARLEY.truce, line: `${fill(PARLEY.says.truceRow, { Name: nameOf(g, other), n: left, truce: PARLEY.truce })}${too.length ? ` ${fill(too.length > 1 ? T.rowWordMany : T.rowWord, { names: names(g, too) })}` : ''}` });
  }
  truces.sort((p, q) => (p.nat < q.nat ? -1 : 1));
  const falls = parleyFalls(g);
  return cards.length || truces.length || falls.length ? { cards, truces, falls } : null;
}
