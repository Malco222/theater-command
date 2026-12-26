/**
 * The fall of nations and their return.
 *
 * Every nation that leaves the war goes on a roll (g.passings) that both interfaces read and announce: beaten in the
 * field, annexed by treaty, or divided by the terms of a peace. That part runs in every campaign and changes nothing
 * in the war itself.
 *
 * The return is a rule of the grand campaign only. A country beaten in the field comes back at a month's end, when its
 * capital is in the hands of an alliance member at war with its conqueror and no enemy corps of that holder's stands
 * in the capital or next to it (ruling 229, part 2: never in the month it fell, and never in the middle of a month's
 * fighting). It joins that alliance, takes back every province of its own that its new allies hold, puts a small army
 * in the field, and is run by the computer, or by the player if it was the player's country. The numbers and the
 * words are in data/campaign/liberation.json.
 */
import data from '../../data/campaign/liberation.json';
import { clamp } from '../core/math';
import { turnToDate } from '../core/ticket';
import { roomLeft, roomForDivision } from './islands';
import type { Game, Nation, Passing, Region } from './types';
import { addCorps, allied, armySize, atWar, bloc, goHome, headline, newsWeek, setWar, theName, roomless, type Bloc } from './game';
import { farOn } from './world';
import { corpsName } from './economy';
import { DIPLOMACY, homeOpinion, majorsOf } from './diplomacy';
import { enrol, small } from './league';
import { riflesFormed } from './rifles';
import { truceBars } from './parley';
import { leaderOf } from './noscript';
import { townName } from './towns';

export const LIB = data as unknown as {
  gap: number;
  never: string[];
  army: { perVp: number; most: number; divs: number; str: number; org: number; xp: number };
  lines: { freed: string; freedAfter: string; freedSelf: string; sides: Record<Bloc, string> };
  /**
   * Finishing the war together (ruling 115, finish.ts): months of notice before an ally's war is joined, how long the
   * staff presses it, and whether Vichy's end and a freed country's old wars may come before the chief enemy has fallen.
   */
  finish: { notice: number; push: number; before?: boolean };
};

const fill = (line: string, vars: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (_, k) => String(vars[k] ?? ''));

/** True where nations can come back: the grand campaign, until its last act dissolves the alliances. */
export const liberationRules = (g: Game): boolean => g.flags.open === 1 && !g.flags.dom;

/** The home provinces a country has on the map: its own ground, not its colonies. For France that includes what the armistice gave to Vichy. */
const homeOf = (X: Nation, r: Region): boolean => !r.overseas && (r.owner === X.id || (X.id === 'FRA' && r.owner === 'VIC' && r.vichy));

// ---- The roll -------------------------------------------------------------------------------

/**
 * Writes a nation's fall on the roll. Called at the moment it leaves the war, before its ground is shared out, so
 * that the count of provinces is the country as it stood.
 */
export function recordFall(g: Game, nat: string, by: string, how: Passing['how']): void {
  const X = g.nations[nat];
  if (!X) return;
  let provinces = 0;
  for (const r of g.regions) if (r.owner === nat && !r.overseas) provinces++;
  // The roll is dated as the news is (display only), so a fall's line and its headline keep the same week.
  const week = newsWeek(g);
  // (A country led from its colonies falls with the capital it left at home as its seat again, exile.ts `exileOver`: that is
  // where it can be freed. Its card named the colony: "holds Batavia at the end of a month". Found on 26 December 2026.)
  const capital = g.flags[`exhome:${nat}`] ?? X.capital;
  g.passings.push({
    id: g.passings.length + 1, turn: g.turn, week, kind: 'fell', nat, by, how, capital, provinces,
    weeks: (g.turn - 1) * 4 + week, ...(g.human === nat ? { player: true } : {}),
  });
}

/**
 * Keeps who a nation was at war with at the moment it leaves the war (the grand campaign; ruling 115): called before
 * its wars are struck off. A freed country takes those wars up again, and its conquerors' allies finish theirs.
 */
export function rememberWars(g: Game, nat: string): void {
  if (g.flags.open !== 1) return;
  for (const k of Object.keys(g.flags)) if (k.startsWith(`fw:${nat}:`)) delete g.flags[k];
  for (const e of g.nations[nat]?.atWar ?? []) if (g.nations[e]?.alive) g.flags[`fw:${nat}:${e}`] = g.turn;
}

/** The nations a fallen country was at war with when it fell (the grand campaign), in the order of their ids. */
export const warsAtFall = (g: Game, nat: string): string[] => Object.keys(g.flags).filter((k) => k.startsWith(`fw:${nat}:`)).map((k) => k.slice(4 + nat.length)).sort();

/**
 * True once the chief enemy of a nation's alliance has fallen (the leader of the other alliance, diplomacy.json
 * 'leaders': Germany for the Allies). From then on its alliance is finishing the war together (ruling 115).
 */
export function chiefFallen(g: Game, nat: string): boolean {
  const b = g.nations[nat] ? bloc(g.nations[nat]) : null;
  if (b !== 'allies' && b !== 'axis') return false;
  const chief = g.nations[leaderOf(g, b === 'allies' ? 'axis' : 'allies', DIPLOMACY.leaders)];
  return !!chief && !chief.alive;
}

/**
 * A freed country takes up its old wars beside those who freed it (ruling 115(c)): it is at war again with every
 * country that was at war with it when it fell and still fights one of its liberator's alliance, whether or not the
 * liberator itself does. Returns the enemies it took up.
 */
export function rejoinWars(g: Game, nat: string, by: string): string[] {
  const out: string[] = [];
  for (const e of warsAtFall(g, nat)) {
    if (e === nat || !g.nations[e]?.alive || allied(g, nat, e) || atWar(g, nat, e)) continue;
    if (!Object.values(g.nations).some((A) => A.alive && A.id !== nat && allied(g, A.id, by) && A.atWar.includes(e))) continue;
    // (Peace by asking, parley.ts: an old war a truce has since closed is not taken up while it lasts.)
    if (truceBars(g, nat, e)) continue;
    setWar(g, nat, e);
    g.flags[`war:${nat}:${e}`] = g.turn;
    out.push(e);
  }
  return out;
}

/** The roll for a campaign saved before it was kept: one entry for each nation that remembers its own fall. */
export function rollFromMemory(g: Game): Passing[] {
  const out: Passing[] = [];
  for (const X of Object.values(g.nations)) {
    if (X.alive || X.dormant || !X.fellOn) continue;
    let provinces = 0;
    for (const r of g.regions) if (homeOf(X, r)) provinces++;
    const how = X.fellOn.how ?? (X.capital >= 0 && g.regions[X.capital].owner !== X.id ? 'annexed' : 'beaten');
    out.push({ id: 0, turn: X.fellOn.turn, week: X.fellOn.week, kind: 'fell', nat: X.id, by: X.fellOn.to, how, capital: X.capital, provinces, weeks: (X.fellOn.turn - 1) * 4 + X.fellOn.week });
  }
  out.sort((a, b) => a.turn - b.turn || a.week - b.week || (a.nat < b.nat ? -1 : 1));
  out.forEach((p, i) => { p.id = i + 1; });
  return out;
}

/** The roll for one month, or the whole of it. */
export const passingsIn = (g: Game, turn?: number): Passing[] => (turn === undefined ? g.passings : g.passings.filter((p) => p.turn === turn));

// ---- Who can come back, and by whose hand ---------------------------------------------------

/** Why a fallen country can never return, or null if it can. A country that still stands has nothing to return from. */
export function whyNoReturn(g: Game, nat: string): string | null {
  const X = g.nations[nat];
  if (!X || X.alive) return 'It has not fallen.';
  if (g.flags.open !== 1) return 'Countries return only in the grand campaign.';
  if (g.flags.dom) return 'In the last act there are no alliances left to restore it.';
  if (X.dormant || !X.fellOn || X.capital < 0 || LIB.never.includes(nat)) return 'It has no country on the map to return to.';
  const cap = g.regions[X.capital];
  if (X.fellOn.how === 'annexed' || cap.owner !== nat) return 'It was annexed outright: there is no country left to restore.';
  if (X.fellOn.how === 'terms' || !cap.cap) return 'It left the war by treaty and was divided by the terms.';
  return null;
}

/**
 * Why this nation's hold on the capital would not free that country, or null if it would. 'soon' leaves out the wait
 * after a fall: it asks whether this nation could free it once the month is out.
 */
export function whyNotFreedBy(g: Game, nat: string, by: string, soon = false): string | null {
  const never = whyNoReturn(g, nat);
  if (never) return never;
  const X = g.nations[nat], H = g.nations[by];
  if (!H || !H.alive || by === nat) return 'Nobody is there to free it.';
  const V = g.nations[X.fellOn!.to];
  const side = bloc(H);
  if (V && (by === V.id || allied(g, by, V.id))) return `${theName(H, true)} stands with its conqueror.`;
  if (V?.alive && !atWar(g, by, V.id)) return `${theName(H, true)} is not at war with ${theName(V)}.`;
  if (!side) return `${theName(H, true)} belongs to no alliance: what it takes it keeps as a conquest.`;
  if (side === 'league' && !small(nat)) return 'The League restores only countries that could be members of it.';
  if (!soon && g.turn - X.fellOn!.turn < LIB.gap) return 'It fell only this month.';
  return null;
}

/**
 * The enemy round a fallen country's capital, as the one who holds it sees it (ruling 229, part 2): whether corps at
 * war with the holder stand in the capital, and whether they stand next to it. Forts are works, not an army that
 * could take the city back, and are left out, as they are of the danger at a capital's gates. A town's garrison counts
 * with the field: it can march out again.
 */
export function capitalThreat(g: Game, cap: Region, holder: string): { inIt: boolean; next: boolean } {
  const foe = (r: Region): boolean => [...r.units, ...(r.garr ?? [])].some((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, holder));
  return { inIt: foe(cap), next: cap.nb.some((j) => foe(g.regions[j])) };
}

/** The wait in words for one fallen country: what a line that could come true this month says, or next month's. */
export const monthsEnd = (g: Game, X: Nation): string => (g.turn - (X.fellOn?.turn ?? -Infinity) < LIB.gap ? 'the end of next month' : "the month's end");

// ---- The return -----------------------------------------------------------------------------

/** Hands a country back every province of its own that its allies hold. Returns how many changed hands. */
export function handBack(g: Game, X: Nation): number {
  let back = 0;
  for (const r of g.regions) {
    const mine = r.owner === X.id || (X.id === 'FRA' && r.owner === 'VIC' && r.vichy);
    if (!mine || r.ctrl === X.id || r.ctrl === 'VIC' || !allied(g, X.id, r.ctrl)) continue;
    // The ground does not change sides, so the roads and airfields on it stay in use: only the flag over it changes.
    r.ctrl = X.id;
    if (r.owner !== X.id) { r.owner = X.id; r.cap = false; }
    back++;
    // A corps left on it of a country at peace with the returned one and not its ally goes home, as on any ground
    // that changes hands (game.ts, `goHome`; rulings b341(b) and b343): Mongolia's cavalry, tied to the Soviet Union
    // alone, stood on for good on Chinese ground the Red Army handed back (the Pacific playtester's finding 6,
    // 19 November 2026). The far side only: on the old chart nothing is changed.
    if (farOn(g)) goHome(g, r);
  }
  if (back) g.supplyDirty = true;
  return back;
}

/** Where a new corps of a freed country forms up: its capital if there is room, or the nearest ground of its own. */
function musterAt(g: Game, X: Nation): Region | null {
  const room = (r: Region): boolean => roomForDivision(g, r, X.id, r.units.filter((u) => u.kind !== 'eng' && allied(g, u.nat, X.id) && !roomless(g, u)).length);
  const seen = new Uint8Array(g.regions.length);
  const q = [X.capital];
  seen[X.capital] = 1;
  for (let i = 0; i < q.length; i++) {
    const r = g.regions[q[i]];
    if (room(r)) return r;
    for (const j of r.nb) if (!seen[j] && g.regions[j].ctrl === X.id) { seen[j] = 1; q.push(j); }
  }
  return null;
}

/**
 * Brings a fallen country back into the war on its liberator's side. Returns false, and changes nothing, if this
 * liberator cannot free it.
 */
export function liberate(g: Game, nat: string, by: string, after?: string): boolean {
  if (whyNotFreedBy(g, nat, by)) return false;
  const X = g.nations[nat], H = g.nations[by];
  const side = bloc(H)!;
  const cap = g.regions[X.capital];
  // Its place in the war: beside whoever freed it.
  X.alive = true;
  X.league = false;
  if (side === 'league') enrol(g, X);
  else {
    if (bloc(X) !== side) X.align = side === 'allies' ? 'allies' : 'axis_cobelligerent';
    X.opinion = X.home = homeOpinion(nat, X.align);
  }
  X.atWar = [];
  for (const e of [...H.atWar]) if (e !== nat && g.nations[e]?.alive && !allied(g, nat, e) && !truceBars(g, nat, e)) setWar(g, nat, e); // (and none a truce bars: parley.ts)
  // It rejoins the war of those who freed it (ruling 115(c)). (Where the data makes that wait for their chief enemy's
  // fall, it fights its liberator's wars and no others until then, as it always did.)
  if (LIB.finish?.before || chiefFallen(g, by)) rejoinWars(g, nat, by);
  // Its ground: whatever its new allies hold of it is its own again.
  cap.cap = true;
  const provinces = handBack(g, X);
  // Its army: a few corps raised from the men who never stopped fighting.
  let vp = 0;
  for (const r of g.regions) if (homeOf(X, r)) vp += r.vp;
  const want = clamp(1 + Math.floor(vp / LIB.army.perVp), 1, LIB.army.most);
  let corps = 0;
  for (let k = 0; k < want; k++) {
    const at = musterAt(g, X);
    if (!at) break;
    const c = addCorps(g, nat, corpsName(nat, 'inf', X.corpsNo++), 'inf', LIB.army.divs, at.id, { xp: LIB.army.xp });
    c.str = LIB.army.str; c.org = LIB.army.org; c.ap = 0;
    riflesFormed(g, c);
    corps++;
  }
  X.armyPeak = armySize(g, nat);
  X.pp = Math.max(0, X.pp);
  X.queue = [];
  X.freedOn = { turn: g.turn, week: g.week, by };
  g.supplyDirty = true;
  // The player's own country is the player's to lead again.
  const player = g.human === null && g.flags[`was:${nat}`] !== undefined;
  if (player) { g.human = nat; delete g.flags[`was:${nat}`]; }
  const foe = after ? g.nations[after] : null;
  headline(g, 'event', fill(player ? LIB.lines.freedSelf : foe ? LIB.lines.freedAfter : LIB.lines.freed, { Name: theName(X, true), name: theName(X), adj: H.adj, capital: cap.name, side: LIB.lines.sides[side], foe: foe ? theName(foe) : '' }), nat, cap.id, { arm: 'land', won: by });
  g.passings.push({ id: g.passings.length + 1, turn: g.turn, week: newsWeek(g), kind: 'freed', nat, by, how: 'freed', capital: cap.id, provinces, corps, side, ...(after ? { after } : {}), ...(player ? { player: true } : {}) });
  return true;
}

/**
 * The month's end (ruling 229, part 2; called once a month, after the last nation's orders and before the month
 * turns): every fallen country whose capital is held by one who could free it, with no enemy corps of that holder's in
 * the capital or next to it, returns. One whose conqueror has been beaten since says so ('With Germany beaten, ...').
 * The news and the roll are dated the month's last week.
 */
export function liberationMonth(g: Game): void {
  if (!liberationRules(g)) return;
  const week = g.week;
  g.week = 4;
  for (const X of Object.values(g.nations)) {
    if (X.alive || !X.fellOn || X.capital < 0) continue;
    const cap = g.regions[X.capital], by = cap.ctrl;
    if (whyNotFreedBy(g, X.id, by)) continue;
    const t = capitalThreat(g, cap, by);
    if (t.inIt || t.next) continue;
    const V = g.nations[X.fellOn.to];
    liberate(g, X.id, by, V && !V.alive ? V.id : undefined);
  }
  g.week = week;
}

/**
 * Called when ground has just changed hands (the grand campaign). Ground that was France's before the armistice goes
 * back to a freed France when its allies take it from Vichy. (A fallen country no longer returns here, in the middle
 * of the fighting: only at the month's end, liberationMonth.)
 */
export function retaken(g: Game, r: Region): void {
  if (!liberationRules(g)) return;
  const F = g.nations.FRA;
  if (r.owner === 'VIC' && r.vichy && F?.alive && F.freedOn && r.ctrl !== 'VIC' && allied(g, r.ctrl, 'FRA')) {
    r.owner = 'FRA'; r.ctrl = 'FRA'; r.cap = false;
    g.supplyDirty = true;
  }
}

/**
 * Called when a nation has just left the war (the grand campaign): Vichy's ground goes back to a France that has been
 * freed. (The countries its fall puts into their friends' hands return at the month's end, liberationMonth.)
 */
export function afterFall(g: Game, nat: string): void {
  if (!liberationRules(g)) return;
  const F = g.nations.FRA;
  if (nat === 'VIC' && F?.alive && F.freedOn) handBack(g, F);
}

/** A freed country stands for as long as its capital is in its own side's hands. */
export const standsFreed = (g: Game, n: Nation): boolean => !!n.freedOn && g.flags.open === 1 && n.capital >= 0 && allied(g, n.id, g.regions[n.capital].ctrl);
/** True where a province `nat` held is its freed ally's own ground, home with its government: given up to a friend, not lost. */
export const wentHome = (g: Game, nat: string, r: Region): boolean => r.ctrl !== nat && r.owner === r.ctrl && !!g.nations[r.ctrl] && standsFreed(g, g.nations[r.ctrl]) && allied(g, r.ctrl, nat);

/**
 * The player's country has fallen and the player steps back to watch. The seat is remembered: if the country is
 * freed, the player is given it back.
 */
export function standDown(g: Game): string | null {
  const was = g.human;
  if (!was) return null;
  g.flags[`was:${was}`] = g.turn;
  g.human = null;
  // (Release 2, townqueue.ts) His towns are lost, and every building he queued in them with them: nothing had been paid.
  // Freed, his country starts with no queue. (With building queues switched off there is none.)
  if (g.townQueue?.[was]) {
    delete g.townQueue[was];
    if (!Object.keys(g.townQueue).length) delete g.townQueue;
  }
  return was;
}

// ---- For the interfaces ---------------------------------------------------------------------

/** A fallen country as an interface shows it: when it fell, to whom, and what it would take to bring it back. */
export interface FallenRow {
  nat: string;
  name: string;
  fell: { turn: number; week: number; to: string; how: Passing['how'] };
  /** Its capital, and who holds it today. */
  capital: number;
  capitalName: string;
  holder: string;
  /** Whether it can ever return, and whether the viewer taking (or holding) its capital would bring it back. */
  canReturn: boolean;
  yours: boolean;
  /** The alliance it would join if the viewer freed it. */
  side: Bloc | null;
  /** One sentence for the interface: how it comes back, or why it cannot. */
  note: string;
}

/** Every fallen country, the latest fall first, as the viewer sees its chances. */
export function fallenNations(g: Game, viewer: string | null = g.human): FallenRow[] {
  const out: FallenRow[] = [];
  for (const X of Object.values(g.nations)) {
    if (X.alive || X.dormant || !X.fellOn) continue;
    const never = whyNoReturn(g, X.id);
    const cap = X.capital >= 0 ? g.regions[X.capital] : null, town = cap ? townName(cap) : null;
    const V = g.nations[X.fellOn.to];
    const me = viewer ? g.nations[viewer] : null;
    const why = never ?? (me ? whyNotFreedBy(g, X.id, me.id, true) : null);
    const yours = !never && !!me && why === null;
    const side = yours ? bloc(me!) : null;
    const wait = g.turn - X.fellOn.turn < LIB.gap;
    // (Ruling 229, part 2, in the UI director's words: a country returns at a month's end, with no enemy corps in or
    // next to its capital, and never in the month it fell.)
    const anyEnd = `${wait ? 'at the end of next month or later' : 'at the end of a month'}, with no enemy corps in or next to it`;
    const generic = `It returns if a member of an alliance at war with ${V ? theName(V) : 'its conqueror'} holds ${town ?? 'its capital'} ${anyEnd}.`;
    let note: string;
    if (never) note = never;
    else if (yours && cap) {
      if (cap.ctrl === me!.id || allied(g, cap.ctrl, me!.id)) {
        const t = capitalThreat(g, cap, cap.ctrl);
        note = t.inIt || t.next
          ? `Your side holds ${townName(cap)}, but enemy corps stand ${t.inIt && t.next ? 'in it and next to it' : t.inIt ? 'in it' : 'next to it'}: ${theName(X)} returns at the end of a month with none in or next to ${townName(cap)}.`
          : `Your side holds ${townName(cap)}: ${theName(X)} returns at ${monthsEnd(g, X)} if no enemy corps stands in or next to it then.`;
      } else note = `Take ${townName(cap)} and hold it to ${monthsEnd(g, X)}, with no enemy corps in or next to it, and ${theName(X)} is liberated: it returns to the war ${LIB.lines.sides[side!]}.`;
    } else if (me && why) note = `${why} ${generic}`;
    else note = generic;
    out.push({
      nat: X.id, name: X.name, fell: { turn: X.fellOn.turn, week: X.fellOn.week, to: X.fellOn.to, how: X.fellOn.how ?? 'beaten' },
      capital: X.capital, capitalName: town ?? '', holder: cap?.ctrl ?? '', canReturn: !never, yours, side, note,
    });
  }
  return out.sort((a, b) => b.fell.turn - a.fell.turn || b.fell.week - a.fell.week || (a.nat < b.nat ? -1 : 1));
}

/** The words of an announcement: a headline, the line over it, the story, and what follows from it. */
export interface PassingCard {
  id: number;
  kind: Passing['kind'];
  nat: string;
  by: string;
  region: number;
  kicker: string;
  title: string;
  text: string;
  /** What it means from here on: how the country can come back, or what it brings with it. */
  more: string;
  /** Three figures for the foot of the card. */
  facts: { label: string; value: string }[];
  /** For a fall: the countries its fall set free the same day. Their own announcements say 'after' this nation. */
  freed: string[];
  /** For a return that followed a conqueror's fall: that conqueror. Such a return is told on the conqueror's own card. */
  after: string | null;
  /** True if it is the player's own country. */
  player: boolean;
}

const NTH = ['', 'first', 'second', 'third', 'fourth', 'fifth', 'sixth', 'seventh', 'eighth', 'ninth', 'tenth', 'eleventh', 'twelfth'];
const count = (n: number, one: string, many = `${one}s`): string => `${n} ${n === 1 ? one : many}`;
/** The same after "its": "its one home province", "its 17 home provinces". */
const own = (n: number, one: string): string => (n === 1 ? `one ${one}` : count(n, one));

const listed = (xs: string[]): string => (xs.length < 2 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const upper = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const NUMBER = ['', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];

/** Japan and China are no great powers by the rules' own list, and no small countries to anybody who fights them. */
const OWN_CARD = ['JAP', 'CHN'];

/** The month's other small countries set free beside this one, or beaten beside it: those that share its card. None where it stands alone. */
function alike(g: Game, ps: readonly Passing[], p: Passing): Passing[] {
  const plain = (q: Passing): boolean => q.turn === p.turn && q.how === p.how && !q.player && small(q.nat) && !OWN_CARD.includes(q.nat) && !majorsOf(g).includes(q.nat) && !!g.nations[q.nat];
  if ((p.how !== 'freed' && p.how !== 'beaten') || !plain(p)) return [];
  const foe = (q: Passing): boolean => !!g.human && q.nat !== g.human && atWar(g, g.human, q.nat);
  // (Those that came back stand on one side; those that fell were all the player's enemies, or none of them was, and
  // what he beat himself is not told among what others beat. A country that fell and has stood up since has another
  // story, and one that is gone for good has another last line.)
  const like = ps.filter((q) => plain(q) && (p.how === 'freed' ? q.side === p.side && g.nations[q.nat].alive : foe(q) === foe(p) && (q.by === g.human) === (p.by === g.human) && !g.nations[q.nat].alive && !whyNoReturn(g, q.nat) === !whyNoReturn(g, p.nat)));
  return like.includes(p) && like.length >= (p.how === 'freed' ? 2 : 3) ? like : [];
}

/** One card for the small countries of a month: their names, and who did it, power by power. It flies the flag of the largest. */
function sharedCard(g: Game, like: readonly Passing[]): PassingCard {
  const big = like.reduce((a, b) => (b.provinces > a.provinces ? b : a)), card = passingCard(g, big), when = turnToDate(big.turn).label;
  const name = (q: Passing, i: number): string => theName(g.nations[q.nat], i === 0), all = listed(like.map(name));
  const homes = like.reduce((n, q) => n + q.provinces, 0), corps = like.reduce((n, q) => n + (q.corps ?? 0), 0);
  const powers = [...new Set(like.map((q) => q.by))], of = (by: string): Passing[] => like.filter((q) => q.by === by);
  const by = powers.length > 2 ? `${NUMBER[powers.length] ?? powers.length} countries` : listed(powers.map((x) => g.nations[x].name));
  const head = like.length === 2 ? all : `${upper(NUMBER[like.length] ?? String(like.length))} countries`;
  if (big.kind === 'freed') {
    const towns = (qs: Passing[]): string => listed(qs.map((q) => (q.capital >= 0 ? townName(g.regions[q.capital]) : `the capital of ${theName(g.nations[q.nat])}`)));
    return {
      ...card, freed: [], after: null, title: `${head} are free`,
      text: `${upper(listed(powers.map((x) => `${g.nations[x].adj} troops hold ${towns(of(x))}`)))}. ${all} return to the war ${LIB.lines.sides[big.side ?? 'allies']}: ${homes ? `${count(homes, 'province')} ${homes === 1 ? 'is' : 'are'} back under their own flags` : 'their flags fly over their capitals again'}, and ${corps ? `${count(corps, 'new corps', 'new corps')} ${corps === 1 ? 'is' : 'are'} forming` : 'their armies have yet to be raised'}.`,
      more: 'Each is run by its own government. What its allies win back of its ground from now on is handed over to it at once, and it stands for as long as its capital does.',
      facts: [{ label: 'Freed by', value: by }, { label: 'Provinces returned', value: String(homes) }, { label: 'Armies raised', value: count(corps, 'corps', 'corps') }],
    };
  }
  const never = whyNoReturn(g, big.nat);
  return {
    ...card, freed: [], after: null, title: `${head} have fallen`,
    text: `${listed(powers.map((x, i) => `${listed(of(x).map((q, j) => theName(g.nations[q.nat], i + j === 0)))} ${i ? '' : 'fell '}to ${theName(g.nations[x])}`))} in ${when}. Their armies have laid down their arms, and their ${own(homes, 'home province')} ${homes === 1 ? 'is' : 'are'} under foreign flags.`,
    more: never ? '' : 'Each of them can come back: an enemy of its conqueror who holds its capital at the end of a month, with no enemy corps in or next to it, sets it free.',
    facts: [{ label: 'Fell to', value: by }, { label: 'Home provinces', value: String(homes) }],
  };
}

/**
 * The month's entries in words, one card each; but the countries one power annexes in one month share a card, since
 * three banners one after another told one thing (Estonia, Latvia and Lithuania; the newcomer's playtest, 26 December
 * 2026). So do the small countries set free in one month, and three or more of them beaten in one: the month Germany
 * gave in brought nine cards, five of them the same four sentences over another flag (the late wars, 26 December 2026).
 * A great power and the player's own country keep their own.
 */
export function passingCards(g: Game, ps: readonly Passing[]): PassingCard[] {
  const out: PassingCard[] = [], done = new Set<number>();
  for (const p of ps) {
    if (done.has(p.id)) continue;
    const kin = alike(g, ps, p);
    if (kin.length) { for (const q of kin) done.add(q.id); out.push(sharedCard(g, kin)); continue; }
    const like = p.kind === 'fell' && p.how === 'annexed' && p.nat !== 'VIC' && !p.player
      ? ps.filter((q) => q.kind === 'fell' && q.how === 'annexed' && q.nat !== 'VIC' && !q.player && q.by === p.by && q.turn === p.turn && !g.nations[q.nat].alive) : [];
    const card = passingCard(g, p);
    if (like.length < 2 || !like.includes(p)) { out.push(card); continue; }
    for (const q of like) done.add(q.id);
    const names = like.map((q, i) => theName(g.nations[q.nat], i === 0)), all = `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`;
    const homes = like.reduce((n, q) => n + q.provinces, 0), taker = theName(g.nations[p.by]);
    out.push({
      ...card, title: `${all} are annexed`,
      text: `${all} were annexed by ${taker} in ${turnToDate(p.turn).label}. Their ${count(homes, 'province')} are part of ${taker} now.`,
      more: g.flags.open === 1 ? 'They will not return: they were annexed outright, and there is no country left to restore.' : '',
      facts: card.facts.map((f) => (f.label === 'Home provinces' ? { ...f, value: String(homes) } : f)),
    });
  }
  return out;
}

/** An entry on the roll in words, the same for both interfaces. */
export function passingCard(g: Game, p: Passing): PassingCard {
  const X = g.nations[p.nat], B = g.nations[p.by];
  const when = turnToDate(p.turn).label;
  const cap = p.capital >= 0 ? g.regions[p.capital] : null, town = cap ? townName(cap) : null; // (the town the map shows: Copenhagen, not Zealand)
  const Name = theName(X, true), name = theName(X);
  const freedBy = p.kind === 'fell' ? g.passings.filter((q) => q.kind === 'freed' && q.after === p.nat && q.turn === p.turn && q.id > p.id).map((q) => q.nat) : [];
  const base = { id: p.id, kind: p.kind, nat: p.nat, by: p.by, region: p.capital, freed: freedBy, after: p.after ?? null, player: !!p.player };
  if (p.kind === 'freed') {
    const side = LIB.lines.sides[p.side ?? 'allies'];
    const army = p.corps ? `${count(p.corps, 'new corps', 'new corps')} ${p.corps === 1 ? 'is' : 'are'} forming${cap ? ` at ${townName(cap)}` : ''}` : 'its army has yet to be raised';
    return {
      ...base, kicker: `Liberated · ${when}`, title: `${Name} is free`,
      text: `${p.after && g.nations[p.after] ? `With ${theName(g.nations[p.after])} beaten, ${town ?? 'the capital'} is in ${B.adj} hands` : `${B.adj} troops hold ${town ?? 'the capital'}`}. ${Name} returns to the war ${side}: ${p.provinces ? `${count(p.provinces, 'province')} ${p.provinces === 1 ? 'is' : 'are'} back under its own flag` : 'its flag flies over its capital again'}, and ${army}.`,
      more: p.player ? 'The country is yours to lead again. What its allies win back of it from now on is handed over to you at once.' : `It is run by its own government as ${p.by === g.human ? 'your ally' : `an ally of ${theName(B)}`}. What its allies win back of its ground from now on is handed over to it at once, and it stands for as long as ${town ?? 'its capital'} does.`,
      facts: [{ label: 'Freed by', value: B.name }, { label: 'Provinces returned', value: String(p.provinces) }, { label: 'Army raised', value: count(p.corps ?? 0, 'corps', 'corps') }],
    };
  }
  // A government and not a country (ruling 115(b)): Vichy's end is France's ground come home, and is told so.
  if (p.nat === 'VIC' && p.by === 'FRA' && p.how === 'annexed') {
    return {
      ...base, kicker: `Dissolved · ${when}`, title: 'The government at Vichy is no more',
      text: `${Name} ended in ${when}. Its ${own(p.provinces, 'province')} at home, and its ground overseas, ${p.provinces === 1 ? 'is' : 'are'} France's again.`,
      more: 'France is whole again under its own government, and what was Vichy\'s fights beside it.',
      facts: [{ label: 'Passed to', value: B.name }, { label: 'Home provinces', value: String(p.provinces) }, { label: 'Week of the war', value: String(p.weeks ?? (p.turn - 1) * 4 + p.week) }],
    };
  }
  const week = p.weeks !== undefined ? ((p.weeks - 1) % 4) + 1 : p.week;
  const text = p.how === 'annexed' ? `${Name} was annexed by ${theName(B)} in ${when}. Its ${own(p.provinces, 'province')} ${p.provinces === 1 ? 'is' : 'are'} part of ${theName(B)} now.`
    : p.how === 'terms' ? `${Name} left the war in ${when}. Its ground is divided by the terms, and its armies have laid down their arms.`
      : `${Name} asked ${theName(B)} for terms in the ${NTH[week] ?? 'last'} week of ${when}. Its armies have laid down their arms, and its ${own(p.provinces, 'home province')} ${p.provinces === 1 ? 'is' : 'are'} under foreign flags.`;
  const never = X.alive ? null : whyNoReturn(g, p.nat);
  const more = X.alive ? `${Name} has since been liberated and is back in the war.`
    : never ? (g.flags.open === 1 ? `${Name} will not return. ${never}` : '')
      : `${Name} can come back. If a member of an alliance at war with ${theName(B)} holds ${town ?? 'its capital'} ${g.turn - p.turn < LIB.gap ? 'at the end of next month or later' : 'at the end of a month'}, with no enemy corps in or next to it, ${name} is liberated and returns to the war on that side${p.player ? ', and you are given it back to lead' : ''}.`;
  return {
    ...base, kicker: `${p.how === 'annexed' ? 'Annexed' : p.how === 'terms' ? 'Out of the war' : 'Eliminated'} · ${when}`,
    title: p.how === 'annexed' ? `${Name} is annexed` : p.how === 'terms' ? `${Name} is out of the war` : `${Name} has fallen`,
    text, more,
    facts: [{ label: p.how === 'annexed' ? 'Annexed by' : 'Fell to', value: B.name }, { label: 'Home provinces', value: String(p.provinces) }, { label: 'Week of the war', value: String(p.weeks ?? (p.turn - 1) * 4 + p.week) }],
  };
}
