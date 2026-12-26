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
import type { Game, Nation, Region } from './types';
import { atWar, newsName, newsWeek, sameSide, theName, theWords } from './game';
import { signPeace, transfer } from './diplomacy';
import { CLIENTS, tiedPair, tieWar } from './far';
import { besiegers, fieldCtrl, siegeSweep } from './siege';
import { fleetPower } from './navy';
import { stopOf } from './history';
import { farOn } from './world';
import { ROUSED, rousedOn } from './roused';
import { claimKeys, dealtClaim, noScript } from './noscript';
import { warDecided } from './domination';

interface Rules {
  power: string; stops: number[];
  sea: number; land: number; lead: number; months: number; truce: number; roused: number;
  sand: { months: number; fleet: number; share: number; held: number; stand: number; tired: number };
  names: Record<string, string>;
  far: { sea: [number, string][]; land: [number, string][] };
  says: Record<string, string>;
  after: { quiet: number; says: Record<string, string> };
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
const asked = (g: Game, x: string, y: string): boolean => askOn(g) && (x === PARLEY.power || y === PARLEY.power || noScript(g));
/** True for a war the talks read: the player's country x against a standing country y the computer runs, read by either rule, and no client's war that ends only with its patron's. */
function covered(g: Game, x: string, y: string): boolean {
  const Y = g.nations[y];
  return !!Y && Y.alive && !Y.dormant && y !== x && y !== g.human && (asked(g, x, y) || afterOn(g)) && atWar(g, x, y) && !tieWar(g, x, y);
}

/** The countries the rule reads against the player this month, the largest army first. None where it does not read. */
export function parleyFoes(g: Game): string[] {
  if (!parleyOn(g)) return [];
  const me = player(g);
  if (!me) return [];
  return me.atWar.filter((y) => covered(g, me.id, y)).sort((a, b) => g.nations[b].armyPeak - g.nations[a].armyPeak || (a < b ? -1 : 1));
}

/** A country and the client states tied to it (far.ts): they fight beside it and leave a war with it. */
function camp(g: Game, p: string): string[] {
  const out = [p];
  for (const [c, row] of Object.entries(CLIENTS)) if (row.patron === p && g.nations[c]?.alive && tiedPair(g, c, p)) out.push(c);
  return out;
}

/** The country that answers for one: a client state's patron while their tie holds, else itself. */
function principal(g: Game, n: string): string {
  const p = CLIENTS[n]?.patron;
  return p && tiedPair(g, n, p) ? p : n;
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
  const his = seaPower(g, y), yours = seaPower(g, x);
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
  const cx = camp(g, x).filter((c) => c === x || atWar(g, c, y)), cy = camp(g, y).filter((c) => c === y || atWar(g, c, x));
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
  const sx = side(g, x, y), sy = side(g, y, x);
  let lost = 0, taken = 0;
  for (const r of g.regions) {
    const w = worth(g, r);
    if (!w || r.ctrl === r.owner) continue;
    if (r.owner === y && sx.has(r.ctrl)) lost += w;
    else if (r.owner === x && sy.has(r.ctrl)) taken += w;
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
function settleOf(g: Game, x: string, y: string): ParleySettle | null {
  const c = claimWar(g, x, y);
  if (!c) return null;
  if (c.ground.length && c.ground.every((r) => r.ctrl === y) && (g.flags[hKey(x, y)] ?? 0) >= PARLEY.sand.held) return { kind: 'claim', id: c.id, ground: c.ground };
  if (g.turn - c.since >= PARLEY.sand.tired && !g.regions.some((r) => r.owner === x && r.ctrl === y)) return { kind: 'tired', id: c.id, ground: c.ground };
  return null;
}
/**
 * Where a neighbour that marched on the player for a claim may still attack him: the ground it claimed while he holds
 * it, and nowhere once it holds all of it, until it has held it at 'stand' openings of a month. Null where it fights the
 * war in full: no such war, the offer grown old, another war beside this one, or ground of its own in his hands (he has
 * made it a war for more).
 */
export function claimAims(g: Game, y: string): string[] | null {
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return null;
  const c = claimWar(g, me.id, y);
  if (!c || !c.ground.length || (g.flags[hKey(me.id, y)] ?? 0) >= PARLEY.sand.stand) return null;
  if (g.nations[y].atWar.some((e) => e !== me.id) || g.regions.some((r) => r.owner === y && r.ctrl === me.id)) return null;
  return c.ground.filter((r) => r.ctrl !== y).map((r) => r.name);
}
/** True for ground of the player's that such a neighbour's army leaves alone this month (ai.ts shutTo): all he holds but what it marched for. */
export function claimShut(g: Game, y: string, r: Region): boolean {
  if (!g.human || r.ctrl !== g.human || g.flags[claimKeys(y).at] === undefined) return false;
  const aims = claimAims(g, y);
  return !!aims && !aims.includes(r.name);
}
/** What the card says of its army beside an offer for the ground it claimed: how long it still stands, or that it no longer does. */
function standWords(g: Game, x: string, y: string): string {
  const S = PARLEY.says, aims = claimAims(g, y);
  if (!aims) return S.claimStandOver;
  if (aims.length) return '';
  const more = PARLEY.sand.stand - (g.flags[hKey(x, y)] ?? 0) - 1;
  return more <= 0 ? S.claimStand : more === 1 ? S.claimStandNext : fill(S.claimStandMore, { n: more });
}
/** What y, having marched on the player for a claim, would sign for today; null where it would not, or the war is no such war. */
export function parleySettle(g: Game, y: string): ParleySettle | null {
  const me = player(g);
  return me && parleyOn(g) && covered(g, me.id, y) ? settleOf(g, me.id, y) : null;
}
/** The terms a peace between the player's x and y would be made on today: each keeps what it holds, a claim's settling, or none. */
function termsNow(g: Game, x: string, y: string): 'hold' | ParleySettle | null {
  const due = (g.flags[nKey(x, y)] ?? 0) >= parleyNeed(g), plain = g.flags[oKey(x, y)] !== undefined && !g.flags[wKey(x, y)];
  if ((due || plain) && asked(g, x, y) && parleyRead(g, x, y).all) return 'hold';
  const settle = settleOf(g, x, y);
  if (settle) return settle;
  const after = afterRead(g, x, y);
  return after?.terms === 'stand' ? 'hold' : after?.terms === 'back' ? { kind: 'back', id: '', ground: after.mine } : null;
}

/** What y would sign for once the great war is over: the months running its side has taken nothing of his, the ground of its that he holds and of his that it holds, and the terms (null: a war begun since, still young). `seats`: capitals that go home where all else stays with its holder. */
interface AfterRead { quiet: number; mine: Region[]; his: Region[]; terms: 'back' | 'stand' | null; seats: Region[] }
function afterRead(g: Game, x: string, y: string): AfterRead | null {
  if (!afterOn(g) || !covered(g, x, y)) return null;
  const at = g.flags[AFTER], began = Math.max(g.flags[`war:${x}:${y}`] ?? 0, g.flags[`war:${y}:${x}`] ?? 0);
  const theirs = side(g, y, x), ours = camp(g, x);
  for (const c of camp(g, y)) theirs.add(c);
  let last = Math.max(at, began);
  for (const r of g.regions) if (r.since > last && r.prev && theirs.has(r.ctrl) && ours.includes(r.prev)) last = r.since;
  const held = (whole: boolean): { mine: Region[]; his: Region[] } => {
    const moved = changes(g, x, y, whole);
    return { mine: moved.filter((m) => ours.includes(m.to)).map((m) => m.r), his: moved.filter((m) => !ours.includes(m.to)).map((m) => m.r) };
  };
  const { mine, his } = held(true);
  const sum = (rs: Region[]): number => rs.reduce((n, r) => n + Math.max(1, r.vp || 0), 0);
  const quiet = Math.max(0, g.turn - last), stood = quiet >= PARLEY.after.quiet;
  const terms = stood || (began < at && his.length > 0 && sum(his) >= sum(mine)) ? (mine.length || his.length ? 'stand' : 'back') : began < at ? 'back' : null;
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
  if (!me || !parleyOn(g) || !covered(g, me.id, y)) return false;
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
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:truce:')) continue;
    const [, , a, b] = k.split(':');
    const A = g.nations[a], B = g.nations[b];
    if (!A?.alive || !B?.alive || atWar(g, a, b)) { delete g.flags[k]; continue; }
    if (g.turn < g.flags[k] + PARLEY.truce) continue;
    delete g.flags[k];
    if (me && (me.id === a || me.id === b)) {
      const other = me.id === a ? b : a;
      say(g, fill(S.truceOverHead, { Name: nameOf(g, other, true) }), fill(S.truceOver, { A: nameOf(g, me.id, true), b: nameOf(g, other), truce: PARLEY.truce }), other);
    }
  }
}

/**
 * The month's opening, once the month's diplomacy and history's events are in (diplomacy.ts monthlyDiplomacy): for
 * each war the rule reads, the months are counted or go back to nothing, an offer that no longer holds is
 * withdrawn, and a country that will sign makes its offer. Nothing where the rule does not read, and nothing is
 * ever written with nobody at the table.
 */
export function parleyMonth(g: Game): void {
  if (silent(g)) return;
  readAfter(g);
  if (!parleyOn(g)) { if (afterSet(g)) truceMonth(g); return; }
  const S = PARLEY.says, me = player(g);
  truceMonth(g);
  const foes = me ? parleyFoes(g) : [];
  // The count of a war that is over, or no longer the player's, is struck.
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('parley:n:') && !k.startsWith('parley:offer:') && !k.startsWith('parley:base:') && !k.startsWith('parley:held:') && !k.startsWith('parley:why:')) continue;
    const [, , x, y] = k.split(':');
    if (!me || x !== me.id || !foes.includes(y)) delete g.flags[k];
  }
  if (!me) return;
  layBases(g);
  const news: Record<'open' | 'stand' | 'back', string[]> = { open: [], stand: [], back: [] };
  for (const y of foes) {
    const read = asked(g, me.id, y) ? parleyRead(g, me.id, y) : { sea: false, land: false, ground: false, all: false }, after = afterRead(g, me.id, y);
    if (read.all) g.flags[nKey(me.id, y)] = (g.flags[nKey(me.id, y)] ?? 0) + 1;
    else delete g.flags[nKey(me.id, y)];
    // (A war over a claim, above: the months the claimant has held all it marched for, counted as the months turn.)
    const c = claimWar(g, me.id, y);
    if (c && c.ground.length && c.ground.every((r) => r.ctrl === y)) g.flags[hKey(me.id, y)] = (g.flags[hKey(me.id, y)] ?? 0) + 1;
    else delete g.flags[hKey(me.id, y)];
    const settle = settleOf(g, me.id, y), due = read.all && (g.flags[nKey(me.id, y)] ?? 0) >= parleyNeed(g);
    const offered = g.flags[oKey(me.id, y)] !== undefined, was = kinds[(g.flags[wKey(me.id, y)] ?? 0) - 1];
    if (after?.terms && !settle && !(read.all && (due || (offered && !was)))) {
      // (Once the great war is over: its offer stands from then on, and is told again only where its terms have changed.)
      const say3 = after.terms === 'stand' ? 'stand' : 'back';
      if (!offered) news[after.terms === 'stand' && after.quiet >= PARLEY.after.quiet ? 'stand' : 'open'].push(y);
      else if (was !== say3 && after.mine.length) news[say3].push(y);
      if (!offered) g.flags[oKey(me.id, y)] = g.turn;
      g.flags[wKey(me.id, y)] = kinds.indexOf(say3) + 1;
    } else if (offered && !read.all && !settle) {
      delete g.flags[oKey(me.id, y)];
      delete g.flags[wKey(me.id, y)];
      const why = was === 'claim' ? fill(S.lapseClaim, { places: places(c?.ground ?? []) }) : was === 'tired' ? S.lapseTired : was ? PARLEY.after.says.lapse : lapseWhy(read);
      say(g, fill(S.lapseHead, { Name: nameOf(g, y, true) }), fill(S.lapse, { Name: nameOf(g, y, true), why }), y);
    } else if (!offered && due) {
      g.flags[oKey(me.id, y)] = g.turn;
      say(g, fill(S.offerHead, { Name: nameOf(g, y, true) }), fill(S.offer, { Name: nameOf(g, y, true) }), y);
    } else if (!offered && settle) offerSettle(g, me.id, y, settle);
  }
  // One line for all of them, however many there are.
  const A = PARLEY.after.says;
  for (const k of ['open', 'stand', 'back'] as const) if (news[k].length) say(g, A[`${k}Head`], fill(A[news[k].length > 1 ? `${k}Many` : k], { Names: cap(names(g, news[k])), n: PARLEY.after.quiet }), news[k][0]);
}

/** Countries in a sentence: five at the most by name. */
function names(g: Game, ids: string[]): string {
  const all = ids.map((y) => nameOf(g, y)), few = all.length > 6 ? [...all.slice(0, 5), `${all.length - 5} more`] : all;
  return few.length > 1 ? `${few.slice(0, -1).join(', ')} and ${few[few.length - 1]}` : few[0] ?? '';
}

/** y's offer to settle its claim is made: marked, and told with what it asks. */
function offerSettle(g: Game, x: string, y: string, settle: ParleySettle): void {
  const S = PARLEY.says, waits = settle.kind === 'claim' && claimAims(g, y) !== null ? ` ${S.claimWaits}` : '';
  g.flags[oKey(x, y)] = g.turn;
  g.flags[wKey(x, y)] = kinds.indexOf(settle.kind) + 1;
  say(g, fill(S.offerHead, { Name: nameOf(g, y, true) }), `${fill(settle.kind === 'claim' ? S.claimOffer : S.tiredOffer, { Name: nameOf(g, y, true), places: places(settle.ground) })}${waits}`, y);
}

/**
 * As a computer country's own month ends (turn.ts): where it has just taken all it marched on the player for, its offer
 * is made there and then, and he reads it in his next turn, before its army moves again.
 */
export function parleyTaken(g: Game, y: string): void {
  if (!g.human || g.flags.parley !== 1 || g.flags[claimKeys(y).at] === undefined) return;
  const me = player(g);
  if (!me || !parleyOn(g) || !covered(g, me.id, y) || g.flags[oKey(me.id, y)] !== undefined) return;
  const settle = settleOf(g, me.id, y);
  if (settle?.kind === 'claim') offerSettle(g, me.id, y, settle);
}

// ---- The peace ------------------------------------------------------------------------------------------

/** The wars a peace between x and y ends: theirs, and those of the client states tied to either with the other and its clients. */
function wars(g: Game, x: string, y: string): [string, string][] {
  const out: [string, string][] = [];
  for (const a of camp(g, x)) for (const b of camp(g, y)) if (a !== b && atWar(g, a, b)) out.push([a, b]);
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

/** The largest places of a list, by worth and then by name: three named (or `most`), then "and N more". */
function places(rs: Region[], most = 3): string {
  const by = [...rs].sort((a, b) => b.vp - a.vp || (a.name < b.name ? -1 : 1));
  const names = by.slice(0, most).map((r) => r.name), rest = by.length - names.length;
  if (rest > 0) return `${names.join(', ')} and ${fill(PARLEY.says.more, { n: rest })}`;
  return names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0] ?? '';
}
/** The same, but four are named rather than three "and 1 more". */
const few = (rs: Region[]): string => places(rs, rs.length === 4 ? 4 : 3);

/**
 * The peace is signed between the player's country x and y. Each keeps what it holds: ground the one owned that the
 * other holds becomes the holder's before the signing (diplomacy.ts transfer), so that the signing hands nothing
 * back but a country's own capital; nobody stays on the other's ground (signPeace); the client states tied to
 * either leave the war with it; no third country's ground changes. A truce is written, the months counted and the
 * offer are struck, and the news is told under each flag. False if the two were not at war.
 * (A claim's settling, `settle`: only the ground y claimed and holds becomes its own, or none; the signing hands the rest back.)
 */
function makePeace(g: Game, x: string, y: string, settle: ParleySettle | null = null): boolean {
  const S = PARLEY.says;
  const pairs = wars(g, x, y);
  if (!pairs.some(([a, b]) => a === x && b === y)) return false;
  const moved = settle ? settleMoves(x, y, settle) : changes(g, x, y);
  const cx = camp(g, x);
  // (Once the great war is over: what the signing hands back is told, on either side.)
  const back = settle?.kind === 'back' ? changes(g, x, y, true) : [], gaveBack = back.filter((m) => cx.includes(m.to)).map((m) => m.r), gotBack = back.filter((m) => !cx.includes(m.to)).map((m) => m.r);
  for (const m of moved) transfer(g, m.r, m.to);
  const signed: [string, string][] = [];
  for (const [a, b] of pairs) {
    if (!signPeace(g, a, b)) continue;
    signed.push([a, b]);
    for (const k of ['st:on', 'st:pushed', 'st:rest']) { delete g.flags[`${k}:${a}:${b}`]; delete g.flags[`${k}:${b}:${a}`]; }
    // (A client's war its tie made, or one its patron answered for, is over with the peace: far.ts keeps no note of it.)
    for (const k of ['tie', 'duty']) { delete g.flags[`${k}:${a}:${b}`]; delete g.flags[`${k}:${b}:${a}`]; }
  }
  // A siege one of them laid to the other's town is over, with no news of its being raised (as siege.ts dropSieges).
  for (const r of g.regions) {
    if (g.flags[`siege:${r.id}`] === undefined || besiegers(g, r).length) continue;
    if (!signed.some(([a, b]) => r.ctrl === a || r.ctrl === b)) continue;
    for (const k of ['siege', 'sgby', 'sgm', 'sgs']) delete g.flags[`${k}:${r.id}`];
  }
  // (A garrison in a town handed back marches out: siege.ts.)
  siegeSweep(g);
  g.supplyDirty = true;
  g.flags[tKey(x, y)] = g.turn;
  delete g.flags[nKey(x, y)];
  delete g.flags[oKey(x, y)];
  delete g.flags[hKey(x, y)];
  delete g.flags[wKey(x, y)];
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
  const head = fill(S.peaceHead, { A: nameOf(g, x, true), B: nameOf(g, y) }), T = PARLEY.after.says;
  const backLine = (a: string, b: string, gv: Region[], got: Region[]): string =>
    fill(gv.length && got.length ? T.peaceSwap : gv.length ? T.peaceBack : T.peaceGot, { A: nameOf(g, a, true), b: nameOf(g, b), given: few(gv), got: few(got) });
  say(g, head, back.length ? backLine(x, y, gaveBack, gotBack) : line(x, y, kept, given), x);
  say(g, head, back.length ? backLine(y, x, gotBack, gaveBack) : line(y, x, given, kept), y);
  for (const [a, b] of signed) {
    if (a === x && b === y) continue;
    const c = a !== x ? a : b, e = c === a ? b : a, p = CLIENTS[c]?.patron ?? (c === a ? x : y);
    say(g, head, fill(S.client, { C: nameOf(g, c, true), e: nameOf(g, e), P: nameOf(g, p, true) }), c);
  }
  return true;
}

/** What the player is told when he asks, or accepts. */
export interface ParleyAnswer { ok: boolean; said: string }

/** Why y will not sign today, in the words of its refusal. */
function refusal(g: Game, x: string, y: string): string {
  if (!asked(g, x, y)) return fill(PARLEY.after.says.refuse, { Name: nameOf(g, y, true), n: PARLEY.after.quiet, q: afterRead(g, x, y)?.quiet ?? 0 });
  const S = PARLEY.says, read = parleyRead(g, x, y), n = parleyMonths(g, y);
  const count = fill(S.count, { n: Math.min(n, parleyNeed(g)), months: parleyNeed(g) });
  const why = [...(read.sea ? [] : [S.whySea]), ...(read.land ? [] : [S.whyLand]), ...(read.ground ? [] : [parleyOld(g, x, y) ? S.whyGroundOld : S.whyGround])];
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
    const terms = termsNow(g, me.id, y), moved = changes(g, me.id, y, terms !== 'hold'), mine = moved.filter((m) => ours.includes(m.to)).map((m) => m.r), his = moved.filter((m) => !ours.includes(m.to)).map((m) => m.r);
    if (!terms || !makePeace(g, me.id, y, terms === 'hold' ? null : terms)) continue;
    signed.push(y);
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
    const why = was === 'claim' ? fill(S.lapseClaim, { places: places(claimWar(g, me.id, y)?.ground ?? []) }) : was === 'tired' ? S.lapseTired : was ? PARLEY.after.says.lapse : lapseWhy(read);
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
  const at = g.flags[tKey(a, b)];
  if (at === undefined || !truceOn(g)) return 0;
  return Math.max(0, at + PARLEY.truce - g.turn);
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
  return pa !== pb && truceLeft(g, pa, pb) > 0 && !atWar(g, pa, pb);
}

/**
 * A declaration of war the truce stands against (game.ts declareWar): true where it may go on, which is only where
 * the declarer is the player's own country. The truce is over that day, and the news says who ended it.
 */
export function truceEnds(g: Game, a: string, b: string): boolean {
  if (a !== g.human) return false;
  const pa = principal(g, a), pb = principal(g, b);
  delete g.flags[tKey(pa, pb)];
  say(g, PARLEY.says.brokenHead, fill(PARLEY.says.broken, { A: nameOf(g, a, true), b: nameOf(g, pb) }), a);
  return true;
}

/** What the declare card says of war on a country the player stands in a truce with: null where there is none. */
export function parleyWarLine(g: Game, by: string, on: string): string | null {
  if (silent(g) || by !== g.human || !truceBars(g, by, on)) return null;
  const pb = principal(g, on);
  return fill(PARLEY.says.warLine, { Name: nameOf(g, pb, true), n: truceLeft(g, principal(g, by), pb), truce: PARLEY.truce });
}

// ---- What the player reads ------------------------------------------------------------------------------

/** One condition as a card says it: met or not, and no figure (the idiom of danger.ts TermsCard). */
/** One condition: what it asks, whether it holds, and where it does not, how far off it is (`now`, '' where it holds). */
export interface ParleyRow { text: string; met: boolean; now: string }
/** The peace talks with one enemy, as both interfaces say them. */
export interface ParleyCard {
  nat: string; name: string;
  label: string; rows: ParleyRow[];
  /** The months counted of the months wanted, and the same in words: "3 of 6 months". */
  n: number; of: number; months: string;
  /** Why the count stands at nothing though every row reads met today (the count is the month's opening's, the rows are now's); '' otherwise. */
  late: string;
  /** What follows: "America will sign if you ask." or "America will not talk yet." */
  then: string; signs: boolean;
  /** True while its offer of peace stands. */
  offer: boolean;
  /** The line that says its offer stands, and while what. */
  offered: string;
  /** Where it would sign for a claim's settling (a war it began for a province, where nothing is scripted): the words of the buttons and the chip, which say those terms. Absent for a peace in which each side keeps what it holds. */
  tips?: { ask: string; accept: string; chip: string };
  /** Once the great war is over: of those lines the ones that name ground, for the button that signs with several. */
  moves?: string[];
  /** Once the great war is over: the label is a sentence, with nothing after it that it opens. */
  after?: true;
  /** What a peace today would do, in plain lines: each side keeps what it holds, and the largest places each would keep. */
  terms: string[];
  /** The whole of it in plain lines, for an interface that draws lines. */
  lines: string[];
}
/** A truce the player stands in. */
export interface ParleyTruce { nat: string; name: string; left: number; of: number; line: string }
export interface ParleyView { cards: ParleyCard[]; truces: ParleyTruce[] }

/** How far off, in the words of parley.json 'far': the first line whose number the enemy's share of the player's reaches. */
function far(rows: [number, string][], his: number, yours: number): string {
  const share = yours > 0 ? his / yours : Infinity;
  return (rows.find(([from]) => share >= from) ?? rows[rows.length - 1])[1];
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
    const sx = side(g, x, y), sy = side(g, y, x);
    // (The Pacific playtest of December 2026: Japan, three short against America, was told "New York (6), Chicago (5),
    // Detroit (4)". What would close the gap for this player: first what he has lost himself, then the enemy's own
    // ground beside ground his side holds, or failing that its coasts nearest a port of his side on the map; and the
    // one place that counts most where none of those names it. Words only: the count is parleyGround's.)
    const said = (rs: Region[]): string => rs.map((r) => `${r.name} (${worth(g, r)})`).join(', ');
    const byWorth = (a: Region, b: Region): number => worth(g, b) - worth(g, a) || (a.name < b.name ? -1 : 1);
    const own = g.regions.filter((r) => worth(g, r) > 0 && r.owner === x && sy.has(r.ctrl)).sort(byWorth).slice(0, 4);
    const theirs = g.regions.filter((r) => worth(g, r) > 0 && r.owner === y && !sx.has(r.ctrl));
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
  const signs = (n >= need && read.all) || !!settle;
  const moved = changes(g, me.id, y), cx = camp(g, me.id);
  const mine = moved.filter((m) => cx.includes(m.to)).map((m) => m.r), his = moved.filter((m) => !cx.includes(m.to)).map((m) => m.r);
  const claimed = settle ? places(settle.ground) : '', words = { Name, name: nameOf(g, y), places: claimed, truce: PARLEY.truce };
  const terms = settle ? [fill(settle.kind === 'claim' ? S.claimTerms : S.tiredTerms, words)]
    : [S.terms, ...(mine.length ? [fill(S.termsKeep, { places: places(mine) })] : []), ...(his.length ? [fill(S.termsGive, { Name, places: places(his) })] : [])];
  const stands = settle?.kind === 'claim' ? standWords(g, me.id, y) : '';
  const offered = `${fill(settle ? (settle.kind === 'claim' ? S.claimOffered : S.tiredOffered) : S.offered, words)}${stands ? ` ${stands}` : ''}`;
  const tip = settle ? fill(settle.kind === 'claim' ? S.claimTip : S.tiredTip, words) : '';
  const tips = settle ? { ask: tip, accept: tip, chip: `${fill(settle.kind === 'claim' ? S.claimChipTip : S.tiredChipTip, words)}${stands ? ` ${stands}` : ''}` } : undefined;
  const off = howFar(g, me.id, y, read);
  const rows: ParleyRow[] = [{ text: S.sea, met: read.sea, now: off.sea }, { text: S.land, met: read.land, now: off.land }, { text: parleyOld(g, me.id, y) ? S.groundOld : S.ground, met: read.ground, now: off.ground }];
  const months = fill(S.count, { n, months: need });
  const label = fill(S.label, { Name, months: need });
  // (The Pacific playtest, January 1945: three times Yes and "0 of 6 months", three months running, with no word why.)
  const late = !n && read.all ? S.countLate : '';
  const then = fill(settle ? (settle.kind === 'claim' ? S.claimSign : S.tiredSign) : signs ? S.willSign : S.wontTalk, words);
  const lines = [
    `${label}:`,
    ...rows.map((r) => `${r.text}: ${r.met ? S.met : S.notMet}.${r.now ? ` ${r.now}` : ''}`),
    `${cap(months)}.${late ? ` ${late}` : ''}`,
    offer ? offered : then,
    ...(signs || offer ? terms : []),
  ];
  return { nat: y, name: nameOf(g, y, true), label, rows, n, of: need, months, late, then, signs, offer, offered, ...(tips ? { tips } : {}), terms, lines };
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
  const rows: ParleyRow[] = counts ? [{ text: fill(T.quiet, words), met: n >= of, now: '' }] : [];
  const months = fill(S.count, { n, months: of }), offer = g.flags[oKey(x, y)] !== undefined && !!a.terms, then = fill(a.terms ? S.willSign : S.wontTalk, words);
  const tip = !a.terms ? '' : fill(hold ? T.tipStand : a.mine.length ? T.tipBack : a.his.length ? T.tipGot : T.tipNone, words), label = fill(a.terms ? T.label : T.labelYoung, words);
  return { nat: y, name: words.Name, label, rows, n, of, months: counts ? months : '', late: '', then, signs: !!a.terms, offer, offered: fill(T.offered, words), ...(a.terms ? { tips: { ask: tip, accept: tip, chip: fill(T.chipTip, { Names: words.Name }) } } : {}), after: true, moves, terms,
    lines: [label, ...rows.map((r) => `${r.text}: ${r.met ? S.met : S.notMet}.`), ...(counts ? [`${cap(months)}.`] : []), offer ? fill(T.offered, words) : then, ...terms] };
}

/** True where the player has something to read of it: a war the rule reads, or a truce he stands in. Cheap, for the list of rooms. */
export function parleyHas(g: Game): boolean {
  const me = player(g);
  if (!me || silent(g) || !truceOn(g)) return false;
  if (me.atWar.some((y) => covered(g, me.id, y))) return true;
  return flagNames(g).some((k) => { if (!k.startsWith('parley:truce:')) return false; const [, , a, b] = k.split(':'); return (a === me.id || b === me.id) && truceLeft(g, a, b) > 0 && !atWar(g, a, b); });
}

/** Everything of the rule the player can read today: the talks with each enemy it reads, and the truces he stands in. Null where the rule does not read or he has neither. */
export function parleyView(g: Game): ParleyView | null {
  const me = player(g);
  if (!me || silent(g) || !truceOn(g)) return null;
  const cards = parleyFoes(g).map((y) => parleyCard(g, y)).filter((c): c is ParleyCard => !!c);
  const truces: ParleyTruce[] = [];
  for (const k of flagNames(g)) {
    if (!k.startsWith('parley:truce:')) continue;
    const [, , a, b] = k.split(':');
    if (a !== me.id && b !== me.id) continue;
    const other = a === me.id ? b : a, left = truceLeft(g, a, b);
    if (left <= 0 || !g.nations[other]?.alive || atWar(g, a, b)) continue;
    truces.push({ nat: other, name: nameOf(g, other, true), left, of: PARLEY.truce, line: fill(PARLEY.says.truceRow, { Name: nameOf(g, other, true), n: left, truce: PARLEY.truce }) });
  }
  truces.sort((p, q) => (p.nat < q.nat ? -1 : 1));
  return cards.length || truces.length ? { cards, truces } : null;
}
