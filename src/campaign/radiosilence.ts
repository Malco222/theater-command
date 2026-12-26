// Radio silence (release 2; pitched to Brian on 23 December 2026 as "order an army to go quiet before a big attack, and
// the enemy loses track of it. The price is that it fights less smoothly on the first day", and his "keep going" of
// 03:45Z the same day). The numbers and their rules' words are in data/campaign/radiosilence.json.
//
// Since 'The enemy under your fog' (staffknows.ts) a computer staff knows of the player's army what its own side can see
// and has identified. A quiet army drops out of that picture, like a neighbour whose lights are off: the staff sees
// the outposts in the front line, and what it can no longer place it reckons to stand somewhere out of its sight. So it
// sends fewer reserves to face it, and reads its own chances there as better than they are. What sees through it is
// what sees through the dark: an agent, a camera over the province, a battle. The month a corps is identified in one of
// those ways it is known for what it is, quiet or not.
//
// Nor is one army a surprise twice. One that is off the air and also hides for a storm (stormwait.ts) gets the larger of
// the two for its blow, not both; what the storm takes from a prepared line it takes all the same. And it is looked for
// once a month, at the larger of the two chances (stormwait.ts waitsMonth): whoever finds it ends both.
//
// The attack that ends it: orders by dispatch rider are slower than orders by radio, so each quiet corps attacks weaker
// (the price); and an enemy who did not see the army coming is caught by surprise, if it has been quiet since an earlier
// month and nobody has given it away. That first battle ends the silence of the whole army. And silence lasts only some
// months, for only so many armies, with a chance each month that the enemy's listeners notice that an army has stopped
// talking.
//
// Nor does silence help against paper: a staff that holds the player's captured orders (captured.ts) knows the armies in
// the provinces those orders name, quiet or not, until the orders are out of date. The army is hidden again where it
// marches out of them.
//
// A quiet army is the list of corps that stood in the province when the order was given: they stay quiet wherever they
// march. The grand campaign only, and only ever the player's: it is his answer to a computer that reads his front.
// The hooks: staffknows.ts (reckonSeen, staffKnows), staff.ts (oddsAs), game.ts (assess: the price and the surprise; resolveBattle
// and probeLine: a battle ends it), breakup.ts (a part of a quiet corps), intel.ts (the month), the 3D bridge.

import data from '../../data/campaign/radiosilence.json';
import airData from '../../data/campaign/air.json';
import { Rng, hashString } from '../core/rng';
import { lookAt } from './look';
import type { Corps, Game, QuietArmy, Region } from './types';
import type { TicketLine } from '../core/ticket';
import { allied, atWar, headline, placeName, theWords } from './game';
import { capturedOn, ordersHeld } from './captured';
import { inOrAt } from './towns';
import { armyOf } from './joint';
import { fogOn, intelRules, note } from './intel';
import { staffFogOn, staffKnows, underFog } from './staffknows';
import { waitsForStorm } from './stormwait';
import { turnToDate } from '../core/ticket';
import { chartDist } from './wrap';

export const SILENCE = data as unknown as { months: number; most: number; rest: number; found: number; watched: number; mul: number; surprise: number; share: number; swell: number };

// ---- The switch -------------------------------------------------------------------------------------------

/** 'Radio silence', as set (any month of a grand campaign). */
export const silenceOn = (g: Game): boolean => g.flags.quiet === 1 && intelRules(g);

/** The Options switch. Off, every army is back on the air at once and owes nothing for it. */
export function setSilenceRule(g: Game, on: boolean): boolean {
  if (!intelRules(g)) return false;
  if (on) g.flags.quiet = 1; else { delete g.flags.quiet; delete g.intel.quiet; }
  return silenceOn(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`radiosilence:${g.seed}:${key.join(':')}`)).next();
const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const COUNT = ['no', 'one', 'two', 'three', 'four', 'five', 'six'];
const inWords = (n: number): string => COUNT[n] ?? String(n);
const months = (n: number): string => `${inWords(n)} month${n === 1 ? '' : 's'}`;
const listAnd = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

// ---- Who is quiet -----------------------------------------------------------------------------------------

/** The player's quiet armies. */
export const quietArmies = (g: Game): QuietArmy[] => (silenceOn(g) ? g.intel.quiet?.armies ?? [] : []);

/** The quiet army a corps belongs to, or null. */
export function quietArmyOf(g: Game, c: Corps): QuietArmy | null {
  if (!g.intel?.quiet || c.nat !== g.human) return null;
  for (const q of quietArmies(g)) if (q.corps.includes(c.id)) return q;
  return null;
}

/** True where the captured orders a country holds name the province a corps stands in (captured.ts): silence hides nothing there. */
const inOrders = (g: Game, c: Corps, viewer: string, ahead = 0): boolean => g.intel.taken?.[viewer] !== undefined && ordersHeld(g, viewer).some((o) => o.until >= g.turn + ahead && o.seen.includes(c.reg));

/** True where a country has lost track of a corps: the player's, quiet, no friend of the one who looks, and not where that country's captured orders name it. What it has identified this very month it knows all the same (staffknows.ts asks that first). */
export const hushed = (g: Game, c: Corps, viewer: string): boolean => quietArmyOf(g, c) !== null && viewer !== c.nat && !allied(g, c.nat, viewer) && !inOrders(g, c, viewer);

/** What the player is told of an army (`corps` of his) that stands where an enemy's captured orders name it: one sentence with a space before it, or ''. */
function ordersNameIt(g: Game, corps: Corps[]): string {
  const me = g.human;
  if (!me) return '';
  let best: { by: string; until: number } | null = null;
  for (const by of Object.keys(g.intel.taken ?? {})) {
    if (by === me || allied(g, by, me) || !underFog(g, by)) continue;
    for (const o of ordersHeld(g, by)) if ((!best || o.until > best.until) && corps.some((c) => o.seen.includes(c.reg))) best = { by, until: o.until };
  }
  return best ? theWords(` ${g.nations[best.by].name} holds captured orders that name this army. Until the end of ${turnToDate(best.until).label} silence hides it only if it marches well away from here.`) : '';
}

/**
 * Of the corps a staff would reckon with in one province, the quiet ones it has lost track of. Where nobody else of the
 * player's is to be seen there it still counts one of them, the smallest: somebody holds the outposts.
 */
export function lostTrack(g: Game, viewer: string, here: Corps[], exact: (c: Corps) => boolean): Set<Corps> | null {
  if (!g.intel?.quiet || !silenceOn(g)) return null;
  const quiet: Corps[] = [];
  let shown = 0;
  for (const c of here) {
    if (c.dead || c.nat !== g.human || c.kind === 'fort') continue;
    if (hushed(g, c, viewer) && !exact(c)) quiet.push(c); else shown++;
  }
  if (!quiet.length) return null;
  if (!shown) quiet.splice(quiet.indexOf(quiet.reduce((a, b) => (b.divs * b.str < a.divs * a.str || (b.divs * b.str === a.divs * a.str && b.id < a.id) ? b : a))), 1);
  return quiet.length ? new Set(quiet) : null;
}

/** What a staff's odds against a province are raised by, for the quiet corps it has lost track of there: 1 with none. */
export function quietSwell(g: Game, viewer: string, defenders: Corps[], exact: (c: Corps) => boolean): number {
  const lost = lostTrack(g, viewer, defenders, exact);
  if (!lost) return 1;
  let all = 0, gone = 0;
  for (const c of defenders) { const w = c.divs * c.str; all += w; if (lost.has(c)) gone += w; }
  return all > gone ? Math.min(SILENCE.swell, all / (all - gone)) : SILENCE.swell;
}

// ---- The price --------------------------------------------------------------------------------------------

/** What a corps' attack is worth for its radio silence: exactly 1 for one on the air. */
export function silenceMul(g: Game, c: Corps, ahead = 0): number {
  const Q = g.intel?.quiet;
  if (!Q || c.nat !== g.human || !silenceOn(g)) return 1;
  const q = quietArmyOf(g, c);
  // (Months ahead: until the month after its last, which still pays.)
  return Q.late?.[c.id] === g.turn + ahead || (q && (!ahead || g.turn + ahead <= q.until + 1)) ? SILENCE.mul : 1;
}

/** Whether an attack of the player's falls on an enemy who has lost track of it: 'yes'; 'known' where the enemy has identified too much of it this month; 'orders' where the captured orders he holds name too much of it; 'fresh' where too much of it went quiet only this month; 'few' where too little of it is quiet. Null with no quiet corps in it. */
export type Surprise = 'yes' | 'known' | 'orders' | 'fresh' | 'few' | null;
export function surpriseOf(g: Game, attackers: Corps[], defenders: Corps[], ahead = 0): Surprise {
  if (!g.intel?.quiet || !silenceOn(g) || !defenders.length) return null;
  const nats = [...new Set(defenders.map((d) => d.nat))];
  let all = 0, quiet = 0, ripe = 0, unseen = 0, named = 0;
  for (const c of attackers) {
    const w = c.divs * c.str, q = quietArmyOf(g, c);
    all += w;
    if (!q || (ahead && g.turn + ahead > q.until)) continue;
    quiet += w;
    if (q.from >= g.turn + ahead) continue;
    ripe += w;
    if (nats.some((n) => inOrders(g, c, n, ahead))) named += w;
    // (What he has identified this month is a stale report in a later one.)
    else if (nats.every((n) => underFog(g, n) && (ahead > 0 || staffKnows(g, n, c).level !== 'exact'))) unseen += w;
  }
  const least = all * SILENCE.share;
  if (!quiet) return null;
  if (quiet < least) return 'few';
  return unseen >= least ? 'yes' : ripe < least ? 'fresh' : unseen + named >= least ? 'orders' : 'known';
}

/** True where a corps of these is off the air now and no longer will be so many months ahead. */
export const silenceEnds = (g: Game, corps: Corps[], ahead: number): boolean => corps.some((c) => { const q = quietArmyOf(g, c); return q !== null && g.turn + ahead > q.until; });

/** The attack card's lines: what the silence costs, and what it brings. */
export function silenceLines(g: Game, attackers: Corps[], surprise: Surprise, ahead = 0): TicketLine[] {
  const out = attackers.filter((c) => silenceMul(g, c, ahead) < 1);
  const lines: TicketLine[] = [{
    label: 'Radio silence', value: `Orders come by dispatch rider: ${listAnd(out.map((c) => c.name))}`,
    effect: `Attack down ${Math.round((1 - SILENCE.mul) * 100)}% for ${out.length === 1 ? 'that corps' : 'those corps'}, in this first battle only`,
  }];
  if (surprise === 'yes') lines.push({ label: 'Surprise', value: 'The enemy did not see this army coming', effect: `Attack up ${Math.round((SILENCE.surprise - 1) * 100)}%, in this first battle only` });
  if (surprise === 'known') lines.push({ label: 'No surprise', value: 'The enemy has this army on its map: an agent, a photograph or a battle gave it away', effect: 'Nothing gained' });
  if (surprise === 'orders') lines.push({ label: 'No surprise', value: 'The enemy holds captured orders of yours that name this army', effect: 'Nothing gained' });
  if (surprise === 'fresh') lines.push({ label: 'No surprise yet', value: 'This army went quiet only this month, and the enemy still knows where it was', effect: `From next month: attack up ${Math.round((SILENCE.surprise - 1) * 100)}%` });
  if (surprise === 'few') lines.push({ label: 'No surprise', value: 'Most of this attack is on the air, and the enemy hears it coming', effect: `With at least ${Math.round(SILENCE.share * 100) === 50 ? 'half' : `${Math.round(SILENCE.share * 100)}%`} of it quiet: attack up ${Math.round((SILENCE.surprise - 1) * 100)}%` });
  return lines;
}

/** Takes corps out of their quiet armies: from the month `from` they are on the air, and only some months later can they go quiet again. */
function speak(g: Game, ids: number[], late: boolean, from = g.turn): void {
  const Q = g.intel.quiet;
  if (!Q) return;
  for (const id of ids) {
    (Q.rest ??= {})[id] = from + SILENCE.rest;
    if (late) (Q.late ??= {})[id] = g.turn;
  }
  for (const q of Q.armies) q.corps = q.corps.filter((id) => !ids.includes(id));
  Q.armies = Q.armies.filter((q) => q.corps.length);
}

/**
 * After a battle: whoever fought in it is on the air again and has its first battle behind it. An attack by one corps
 * of a quiet army ends the silence of the whole army, wherever the rest of it stands: the battle has begun.
 */
export function silenceBroken(g: Game, attackers: Corps[], defenders: Corps[]): void {
  const Q = g.intel?.quiet;
  if (!Q || !silenceOn(g)) return;
  const fought = [...attackers, ...defenders];
  const begun = new Set(attackers.map((c) => quietArmyOf(g, c)).filter((q) => q !== null));
  speak(g, [...begun].flatMap((q) => q!.corps), true);
  speak(g, fought.filter((c) => quietArmyOf(g, c)).map((c) => c.id), false);
  if (Q.late) for (const c of fought) delete Q.late[c.id];
}

/** After a probe: the enemy has met the corps, so its silence is over; the first battle is still to come. */
export function silenceProbed(g: Game, met: Corps[]): void {
  if (g.intel?.quiet && silenceOn(g)) speak(g, met.filter((c) => quietArmyOf(g, c)).map((c) => c.id), true);
}

/** The enemy has found an army of the player's by other means as the month ends (stormwait.ts): the quiet armies with corps there are on the air again from the next one. True where there were any. */
export function silenceFound(g: Game, reg: number): boolean {
  if (!g.intel?.quiet || !silenceOn(g)) return false;
  const found = new Set(g.regions[reg].units.filter((c) => !c.dead).map((c) => quietArmyOf(g, c)).filter((q) => q !== null));
  speak(g, [...found].flatMap((q) => q!.corps), false, g.turn + 1);
  return found.size > 0;
}

/** A corps has been broken up (breakup.ts): the part is as quiet as the corps it was taken from, and owes what it owed. */
export function silenceSplit(g: Game, from: Corps, part: Corps): void {
  const Q = g.intel?.quiet;
  if (!Q) return;
  for (const q of Q.armies) if (q.corps.includes(from.id)) q.corps.push(part.id);
  for (const T of [Q.rest, Q.late]) if (T?.[from.id] !== undefined) T[part.id] = T[from.id];
}

// ---- The order --------------------------------------------------------------------------------------------

/** The player's own corps in the field in a province: his army there. */
const armyAt = (g: Game, r: Region): Corps[] =>
  r.units.filter((c) => !c.dead && c.nat === g.human && armyOf(c) === g.human && c.kind !== 'fort' && c.town === undefined);

/** Why this corps cannot go quiet now, or null. */
function whyNotCorps(g: Game, c: Corps): string | null {
  if (c.leave !== undefined || c.school || c.retrain) return 'is out of the line';
  if (c.fought || c.pressed) return 'has been in battle this month, and the enemy knows where it is';
  const rest = g.intel.quiet?.rest?.[c.id] ?? 0;
  if (rest > g.turn) return `has been quiet lately, and its signallers need until ${turnToDate(rest).label} to catch up`;
  return null;
}

/** The corps that would go quiet in a province now. */
export const canHush = (g: Game, reg: number): Corps[] => (g.regions[reg] ? armyAt(g, g.regions[reg]).filter((c) => !quietArmyOf(g, c) && whyNotCorps(g, c) === null) : []);

/** Why the army in this province cannot go quiet now, or null. */
export function whyNotHush(g: Game, reg: number): string | null {
  if (!silenceOn(g)) return 'Radio silence is switched off in Options.';
  if (!staffFogOn(g) || !fogOn(g)) return 'The other countries see your whole army on their maps now: turn on The enemy under your fog in Options, and the fog of war, or there is nothing to hide.';
  const r = g.regions[reg];
  if (!r) return 'Click one of your armies first.';
  const army = armyAt(g, r);
  if (!army.length) return `No army of yours stands in the field ${inOrAt(r)}.`;
  if (army.every((c) => quietArmyOf(g, c))) return `Your army ${inOrAt(r)} is quiet already.`;
  if (!canHush(g, reg).length) {
    const c = army.find((x) => !quietArmyOf(g, x))!;
    return `${c.name} ${whyNotCorps(g, c)}.`;
  }
  if (quietArmies(g).length >= SILENCE.most) return `${upFirst(inWords(SILENCE.most))} of your armies are quiet already, and there are no more dispatch riders to spare.`;
  return null;
}

/** Orders the army in a province to go quiet: its corps drop off the enemy's map from now on, wherever they march. */
export function hush(g: Game, reg: number): QuietArmy | null {
  if (whyNotHush(g, reg) !== null) return null;
  const Q = (g.intel.quiet ??= { armies: [], next: 1 }), r = g.regions[reg];
  const q: QuietArmy = { id: Q.next++, reg, corps: canHush(g, reg).map((c) => c.id), from: g.turn, until: g.turn + SILENCE.months - 1 };
  Q.armies.push(q);
  note(g, { name: '', nat: g.human! }, reg, 'silence', `Your army ${inOrAt(r)} has gone quiet: ${q.corps.length === 1 ? 'one corps' : `${inWords(q.corps.length)} corps`}, off the air until ${turnToDate(q.until).label}.`, true);
  return q;
}

/** Puts a quiet army back on the air by the player's own order. In a month it was only just silenced, the order is simply taken back. */
export function endSilence(g: Game, id: number): boolean {
  const q = quietArmies(g).find((x) => x.id === id);
  if (!q) return false;
  if (q.from === g.turn) { g.intel.quiet!.armies = g.intel.quiet!.armies.filter((x) => x !== q); return true; }
  speak(g, [...q.corps], true);
  return true;
}

/** Where a quiet army stands now, the most of it first. */
export function quietPlaces(g: Game, q: QuietArmy): { reg: number; corps: Corps[] }[] {
  const by = new Map<number, Corps[]>();
  for (const c of g.corps) if (!c.dead && q.corps.includes(c.id)) by.set(c.reg, [...(by.get(c.reg) ?? []), c]);
  return [...by].map(([reg, corps]) => ({ reg, corps })).sort((a, b) => b.corps.length - a.corps.length || a.reg - b.reg);
}

// ---- The month -------------------------------------------------------------------------------------------

/** True where an enemy agent watches the ground of one of these places, or the province beside it. */
function watchedAt(g: Game, regs: number[]): boolean {
  const foes = (g.intel.foes ?? []).filter((f) => !allied(g, f.nat, g.human!)).map((f) => f.reg);
  return regs.some((reg) => foes.includes(reg) || g.regions[reg].nb.some((j) => foes.includes(j)));
}

/** The chance that the enemy finds a quiet army with corps in a province as this month ends: 0 where none stands there, or its time is up by then. */
export function silenceSought(g: Game, reg: number): number {
  if (!g.intel?.quiet || !silenceOn(g)) return 0;
  const here = quietArmies(g).filter((q) => q.until > g.turn && g.regions[reg].units.some((c) => !c.dead && q.corps.includes(c.id)));
  return Math.max(0, ...here.map((q) => (watchedAt(g, quietPlaces(g, q).map((p) => p.reg)) ? SILENCE.watched : SILENCE.found)));
}

/** The month opens for the player: a quiet army whose time is up is back on the air, and the enemy may notice another. */
export function silenceMonth(g: Game, nat: string): void {
  const Q = g.intel.quiet;
  if (!Q || !silenceOn(g)) return;
  for (const T of [Q.rest, Q.late]) if (T) for (const k of Object.keys(T)) if (T === Q.rest ? T[+k] <= g.turn : T[+k] < g.turn) delete T[+k];
  const alive = new Set(g.corps.filter((c) => !c.dead && c.nat === nat).map((c) => c.id));
  for (const q of Q.armies) q.corps = q.corps.filter((id) => alive.has(id));
  Q.armies = Q.armies.filter((q) => q.corps.length);
  for (const q of [...Q.armies].sort((a, b) => a.id - b.id)) {
    if (q.from >= g.turn) continue;
    const at = quietPlaces(g, q), r = g.regions[at[0]?.reg ?? q.reg];
    const say = (text: string, good: boolean): void => { note(g, { name: '', nat }, r.id, 'silence', text, good); headline(g, 'info', text, nat, r.id); };
    if (q.until < g.turn) {
      say(`Your quiet army ${inOrAt(r)} is back on the air: ${months(SILENCE.months)} is as long as an army can go without its radios. An attack this month still pays for it.`, true);
      speak(g, [...q.corps], true);
      continue;
    }
    // (One that also hides for a storm was looked for as the last month ended: stormwait.ts waitsMonth.)
    if (at.some((p) => p.corps.some((c) => waitsForStorm(g, c)))) continue;
    const eyes = watchedAt(g, at.map((p) => p.reg));
    if (draw(g, g.turn, 'found', q.id) < (eyes ? SILENCE.watched : SILENCE.found)) {
      say(`${g.nations[nat].atWar.length ? 'The enemy has' : 'Foreign listeners have'} found your quiet army ${inOrAt(r)}${eyes ? ': an agent is watching that ground' : ', by the silence where its radios used to be'}. It is back on the air.`, false);
      speak(g, [...q.corps], false);
    }
  }
  if (!Q.armies.length && !Object.keys(Q.rest ?? {}).length && !Object.keys(Q.late ?? {}).length) delete g.intel.quiet;
}

// ---- What the interface shows -----------------------------------------------------------------------------

export interface QuietView {
  /** The rule is in this campaign. */
  on: boolean;
  /** The army of the player's in this province: how many corps it has, how many of them are quiet, and those that would go quiet now. */
  corps: number;
  quiet: number;
  could: number;
  /** The quiet army here, and the months it has left with this one. */
  id: number | null;
  left: number;
  why: string | null;
  tip: string;
}

/** What going quiet does, for its button, and with `whose` named for a page that has no army in hand. */
export const silenceText = (g: Game, whose = 'Its'): string =>
  `${whose} radios go off the air for ${months(SILENCE.months)}, and the enemy loses track of it wherever it marches: only its outposts still show. From next month its first attack takes him by surprise: up ${Math.round((SILENCE.surprise - 1) * 100)}%, less ${Math.round((1 - SILENCE.mul) * 100)}% because orders come by dispatch rider. An enemy agent, a photograph${capturedOn(g) ? ', captured orders' : ''} or a battle still gives it away.`;

/** The state of the army in one province, for its button and its label. */
export function quietView(g: Game, reg: number): QuietView | null {
  if (!silenceOn(g) || !g.regions[reg]) return null;
  const army = armyAt(g, g.regions[reg]), quiet = army.filter((c) => quietArmyOf(g, c));
  const q = quiet.length ? quietArmyOf(g, quiet[0]) : null, why = whyNotHush(g, reg);
  return {
    on: true, corps: army.length, quiet: quiet.length, could: canHush(g, reg).length, id: q?.id ?? null, left: q ? q.until - g.turn + 1 : 0, why,
    tip: q && quiet.length === army.length
      ? `This army is off the air until ${turnToDate(q.until).label}. ${q.from === g.turn ? 'Take the order back at no cost.' : `Back on the air, it is on the enemy's map again, and an attack this month still pays the ${Math.round((1 - SILENCE.mul) * 100)}%.`}${ordersNameIt(g, quiet)}`
      : why ?? `${silenceText(g)}${ordersNameIt(g, army)}`,
  };
}

/** The quiet armies for the secret service's page. */
export const quietList = (g: Game): { id: number; reg: number; name: string; corps: number; left: number; text: string }[] =>
  quietArmies(g).map((q) => {
    const at = quietPlaces(g, q), left = q.until - g.turn + 1;
    return {
      id: q.id, reg: at[0]?.reg ?? q.reg, name: g.regions[at[0]?.reg ?? q.reg].name, corps: q.corps.length, left,
      text: `${upFirst(inWords(q.corps.length))} corps off the air ${left <= 1 ? 'until the end of this month' : `for ${months(left)}, this one counted`}${at.length > 1 ? `, spread over ${listAnd(at.map((p) => placeName(g.regions[p.reg].name)))}` : ''}.${ordersNameIt(g, at.flatMap((p) => p.corps))}`,
    };
  });

/** How far the enemy's ground may be for an army's card to offer the order: provinces to march, or kilometres (over a strait). */
const NEAR = { steps: 2, km: 300 };
const enemyNear = (g: Game, reg: number): boolean => {
  const foe = (j: number): boolean => { const c = g.regions[j].ctrl; return !!c && c !== g.human && atWar(g, g.human!, c); };
  let edge = [reg];
  const met = new Set(edge);
  for (let k = 0; k < NEAR.steps; k++) edge = edge.flatMap((i) => g.regions[i].nb).filter((j) => !met.has(j) && met.add(j));
  if ([...met].some(foe)) return true;
  // (The ground in the enemy's hands is the same for every army the list asks about.)
  const L = lookAt(g), theirs = L ? L.once('foe ground', () => g.regions.filter((r) => foe(r.id))) : g.regions.filter((r) => foe(r.id));
  // (Speed, 26 December 2026: two places are never nearer than they lie north and south of each other, on the map or on
  // the globe, so the distance is worked out only for ground no further off than that. A unit over, for the rounding.)
  const here = g.regions[reg], most = NEAR.km / airData.kmPerUnit + 1;
  return theirs.some((r) => Math.abs(r.y - here.y) <= most && chartDist(g, here, r) * airData.kmPerUnit <= NEAR.km);
};

export interface QuietPlace { region: number; quiet: boolean; ok: boolean; label: string; act: string; tip: string }

/**
 * The button on each of the player's own army cards: the order for an army near the enemy's ground, or its end for one
 * that is quiet. Nothing where the order could do nothing (no enemy near, or the other countries see everything).
 */
export function quietPlacesAt(g: Game, up = true): QuietPlace[] {
  if (!silenceOn(g) || !g.human) return [];
  const out: QuietPlace[] = [], hides = staffFogOn(g) && fogOn(g);
  for (const r of g.regions) {
    const v = r.units.some((c) => c.nat === g.human) ? quietView(g, r.id) : null;
    if (!v || !v.corps) continue;
    const all = v.quiet === v.corps;
    if (all) out.push({ region: r.id, quiet: true, ok: up, label: 'BACK ON THE AIR', act: `silence:speak:${v.id}`, tip: up ? v.tip : 'It is not your month.' });
    else if (hides && enemyNear(g, r.id)) out.push({ region: r.id, quiet: v.quiet > 0, ok: up && v.why === null, label: 'RADIO SILENCE', act: `silence:hush:${r.id}`, tip: up ? v.tip : 'It is not your month.' });
  }
  return out;
}
