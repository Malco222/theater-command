// What the history dial does to who goes to war with whom (Version 70, the grand campaign). Three things, each a
// month's work at the opening of the month, none of them at the middle stop:
//   the book's marks (stops 1 and 2): what history's calendar expects in each theatre. When a mark fails, because
//     the player or the fortunes of war have taken that theatre another way, the book is closed there and in the
//     theatres that depend on it, and the staffs decide for themselves from then on. The news says so.
//   the deal (stop 5): every neutral's leaning between the alliances is dealt afresh from the war's seed.
//   ambitions (stops 4 and 5): a computer-run country with a claim on ground a neighbour holds presses it when that
//     neighbour is weakened, and may march for it. No surprise without a reason and a warning: a claim can be read
//     beforehand (claimsView, the Powers tab), pressing it is news, and so is the march, with its reason.
// A claim is stored as named ground (data/campaign/history.json, 'ambitions'), so that diplomacy can read the same
// list. The dial leashes the computer-run world and never the player: no claim is pressed for him.

import { DIPLOMACY, holds, majorsOf, signPeace } from './diplomacy';
import { allied, atWar, bloc, collapseScore, corpsBase, declareWar, headline, joinedSide, keptStoresHolder, theName, warning } from './game';
import { HISTORY, dialDraw, dialRules, stopDef, stopOf, FREE, type Ambition, type Mark } from './history';
import { deterred, noteKept } from './league';
import { guaranteeDeters } from './guarantees';
import { characterOf, fronts, launch, ops } from './staff';
import { SIGHT } from './intel';
import { genericDiv, reckonSeen, staffEye, unseenAt } from './staffknows';
import { KIND, TERRAIN_DEF, type Game, type Region } from './types';
import { feedClaims, lapseFeedClaims } from './bargains';
import { SANDBOX, claimsList, mapStrength, matches, noScript, scriptDraw, treatyMonths, type DealtClaim } from './noscript';
import { renewClaims } from './sandclaims';
import { WATCH, keepsWatch, watchOdds, whyNoWatch } from './watch';
import { islandOf } from './islands';
import { truceBars } from './parley';

const listOf = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const cap = (s: string): string => (s ? s[0].toUpperCase() + s.slice(1) : s);

// ---- The book's marks ---------------------------------------------------------------------------------------

/** One condition of a mark: as in diplomacy.json, with 'a|b' for either. */
const markHolds = (g: Game, c: string): boolean => c.split('|').some((x) => holds(g, x));

/** True while a theatre whose book 'stays' (b530) may still outlast the closing of one it comes after. */
const mayStay = (g: Game, id: string): boolean => {
  const s = HISTORY.theatres[id]?.stays;
  return !!s && s.stops.includes(stopOf(g)) && g.turn <= s.by;
};

/**
 * Closes the book in a theatre and in every theatre that depends on it. Returns the names of those closed. A theatre
 * whose book 'stays' is not closed with one it comes after while it may still stand: it waits (bookMonth reads it).
 */
function closeBook(g: Game, theatre: string): string[] {
  const out: string[] = [];
  const shut = (id: string, by?: string): void => {
    if (g.flags[`hist:off:${id}`]) return;
    if (by && mayStay(g, id)) { g.flags[`hist:wait:${id}`] ??= g.turn; return; }
    delete g.flags[`hist:wait:${id}`];
    g.flags[`hist:off:${id}`] = g.turn;
    out.push(HISTORY.theatres[id]?.name ?? id);
    for (const [other, t] of Object.entries(HISTORY.theatres)) if (t.after.includes(id)) shut(other, id);
  };
  shut(theatre);
  return out;
}

/**
 * A theatre left waiting when one it comes after closed (b530): its book stands once its own conditions hold, and
 * closes, with the theatres after it, if its month is past without them. Returns the names of those closed.
 */
function waitingBooks(g: Game): string[] {
  const out: string[] = [];
  for (const [id, t] of Object.entries(HISTORY.theatres)) {
    if (g.flags[`hist:wait:${id}`] === undefined || g.flags[`hist:off:${id}`] || !t.stays) continue;
    if (t.stays.if.every((c) => markHolds(g, c))) { delete g.flags[`hist:wait:${id}`]; g.flags[`hist:kept:${id}`] = g.turn; continue; }
    if (g.turn <= t.stays.by) continue;
    const closed = closeBook(g, id);
    if (!closed.length) continue;
    const [first, ...rest] = closed;
    const told = `History's book is closed in ${first}: ${t.stays.why}.${rest.length ? ` With it the book is closed in ${listOf(rest)}.` : ''} From here on the staffs there decide for themselves.`;
    if (g.human) warning(g, 'History\'s book', told, g.human); else headline(g, 'event', told);
    out.push(...closed);
  }
  return out;
}

/** The month's reading of history's calendar, at a stop that keeps the book. Returns the marks that failed. */
export function bookMonth(g: Game): Mark[] {
  const S = stopDef(g);
  if (!S.book) return [];
  const slack = S.slack ?? 0;
  const failed: Mark[] = [];
  HISTORY.marks.forEach((m, k) => {
    if (g.flags[`hist:off:${m.theatre}`]) return;
    let due = false;
    if (m.until !== undefined) due = g.turn < m.until - slack;
    // What should have happened by a month is asked once, the month after (the slack allowed).
    else if (m.by !== undefined && g.turn > m.by + slack && !g.flags[`hist:mk:${k}`]) { due = true; g.flags[`hist:mk:${k}`] = g.turn; }
    if (!due || m.if.every((c) => markHolds(g, c))) return;
    const closed = closeBook(g, m.theatre);
    failed.push(m);
    const [first, ...rest] = closed;
    // (A player is told on a card of its own: the war he is in has just changed its rules.)
    const told = `History's book is closed in ${first}: ${m.why}.${rest.length ? ` With it the book is closed in ${listOf(rest)}.` : ''} From here on the staffs there decide for themselves.`;
    if (g.human) warning(g, 'History\'s book', told, g.human); else headline(g, 'event', told);
  });
  waitingBooks(g);
  return failed;
}

// ---- The deal: every neutral's leaning dealt afresh ---------------------------------------------------------

const blocWord = (x: number): string => (x > 0 ? 'the Axis' : 'the Allies');

/** At a stop that deals the neutrals afresh, done once: each one's leaning is drawn from the war's seed. Returns those who changed their minds. */
export function dealMonth(g: Game): string[] {
  const S = stopDef(g);
  if (!S.deal || g.flags['hist:dealt']) return [];
  g.flags['hist:dealt'] = g.turn;
  const turned: string[] = [];
  for (const n of Object.values(g.nations)) {
    // The great powers, the countries already in the war or in an alliance, and the player's own are left as they are.
    if (!n.alive || n.dormant || n.league || n.atWar.length || bloc(n) || n.id === g.human || majorsOf(g).includes(n.id)) continue;
    const home = Math.round((2 * dialDraw(g, 'deal', n.id) - 1) * S.deal);
    const was = n.home;
    n.opinion = Math.max(-100, Math.min(100, n.opinion + (home - was)));
    n.home = home;
    if (Math.abs(home) >= 15 && Math.sign(home) !== Math.sign(was)) turned.push(`${n.name} toward ${blocWord(home)}`);
  }
  headline(g, 'event', turned.length
    ? `Nobody has read the history books this time. The chancelleries report new leanings: ${listOf(turned.slice(0, 6))}${turned.length > 6 ? ', and others besides' : ''}.`
    : 'Nobody has read the history books this time: any country may yet pick either side.');
  return turned;
}

// ---- Ambitions: claims on named ground -----------------------------------------------------------------------

export type ClaimState = 'claims' | 'pressing' | 'marched';

const C = HISTORY.claims;
const groundOf = (g: Game, a: Ambition): Region[] => a.ground.map((nm) => g.byName[nm]).filter((r): r is Region => !!r);
/** A great power's demand on a greater one in the player's hands (noscript.ts rivalOn; sandclaims.ts deals it): never with that switch off. */
const rival = (a: Ambition): boolean => !!(a as DealtClaim).rival;
/** Such a demand across the sea in a month it would not sail: its admirals would not risk the crossing, or its notice has run and its landing force is not at its harbour (sandclaims.ts rivalDares). */
const shy = (a: Ambition): boolean => !!(a as DealtClaim).shy;
/**
 * True where the claimant is a match for the holder (noscript.ts matches), or is his rival: a rival's demand is for far
 * ground, and what it weighs is the troops that stand there, not one country against the other.
 */
const fits = (g: Game, a: Ambition): boolean => rival(a) || matches(g, a.nat, a.on);
/** The claimed ground the holder still owns and holds. */
const stillHeld = (g: Game, a: Ambition): Region[] => groundOf(g, a).filter((r) => r.owner === a.on && r.ctrl === a.on);

/** True while a great power allied to the holder stands on the claimant's border with most of its will to fight left. */
function guarded(g: Game, a: Ambition): boolean {
  const hb = bloc(g.nations[a.on]);
  if (hb !== 'axis' && hb !== 'allies') return false;
  return majorsOf(g).some((id) => {
    const P = g.nations[id];
    if (!P?.alive || P.dormant || id === a.on || bloc(P) !== hb || collapseScore(g, id) / P.resilience >= C.guard) return false;
    return g.regions.some((r) => r.ctrl === id && r.nb.some((j) => g.regions[j].ctrl === a.nat));
  });
}

/** True for a claim that can be read at this stop: both countries stand, the claimant is the computer's, and the holder still has the ground. */
export function readable(g: Game, a: Ambition): boolean {
  const S = stopDef(g);
  if (!S.ambitions || S.stop < (a.stop ?? 4)) return false;
  const n = g.nations[a.nat], H = g.nations[a.on];
  if (!n?.alive || !H?.alive || n.dormant || H.dormant || a.nat === g.human) return false;
  if (!(a.if ?? []).every((c) => holds(g, c))) return false;
  // A claim that is the staff's own war (the Winter War, ruling 228): not pressed while that war may still come, and
  // put away once it has. Only a war that never came (its chance passed, or its target out of reach) leaves the claim.
  if (a.op) {
    const op = ops(a.nat).find((o) => o.id === a.op), done = g.flags[`st:done:${a.nat}:${a.op}`] ?? 0;
    if (done > 0 || (!done && op && g.turn <= (op.to ?? 999))) return false;
  }
  // Where anything goes, not every claim is alive in every war: who holds which is dealt from the war's seed.
  // (A claim for patience spent is the war's own, not dealt: release 2's bargains.)
  // (Nor for one dealt where nothing is scripted: each of those wakes in its own month. sandclaims.ts.)
  if (!a.feeds && (a as DealtClaim).wakes === undefined && S.share !== undefined && dialDraw(g, 'claim', a.id) >= S.share) return false;
  return stillHeld(g, a).length > 0;
}

/**
 * The balance of strength where the two would meet, as a staff weighs a war not yet declared: the front the claimed
 * ground lies on, and whether the odds a claim needs are there. Ground across the sea has no front to weigh: it is
 * weakly held when few stand on it.
 */
function weigh(g: Game, a: Ambition, held: Region[]): { f: ReturnType<typeof fronts>[number] | undefined; good: boolean; stand: number; most: number } {
  // (Anything goes has no script, noscript.ts: a demand for ground of the player's is weighed by the troops that stand
  // on that frontier, not by the claimant's fogged count of them, which moves a quarter up or down by the month's draw.
  // The playtest of 24 December 2026, Bolivia: with the divisions brought that held Argentina off for three months it
  // marched in the fourth, on the same troops read lower. What holds a neighbour off is a number his staff can tell him.)
  const plain = noScript(g) && a.on === g.human;
  // (The front the claimed ground lies on, weighed against what stands on the line and a province behind it.)
  const f = fronts(g, a.nat, { extra: new Set([a.on]), ...(plain ? { plain } : {}) }).find((x) => x.enemies.includes(a.on) && held.some((r) => x.depth[r.id] > 0));
  // (Release 2, the border watch: a manned frontier is never held by a handful of troops, and a claim on it needs more odds. watch.ts.)
  // (The enemy under your fog, release 2, staffknows.ts: with its switch on the claimant counts what its side can see
  // on that ground and what it reckons to stand there unseen, as the player would. The true count with it off.)
  const eye = plain ? null : staffEye(g, a.nat, characterOf(g, a.nat));
  const standing = (r: Region): number => (eye
    ? reckonSeen(g, eye, r, (u) => u.nat === a.on).reduce((s, x) => s + x.divs, 0) + (eye.sight[r.id] === SIGHT.none ? unseenAt(g, eye, a.on, r.id) : 0)
    : r.units.reduce((s, u) => s + (u.nat === a.on && !u.dead ? u.divs : 0), 0));
  // (The most that stand on any one province of it: what a claim with no front goes by.)
  const stand = Math.max(0, ...held.map(standing));
  // (A rival's demand, noscript.ts rivalOn, for an island of the Pacific's table: one division less than the island has
  // room for is the most that still leaves it thinly held. Attu has room for one division, and his list asked him for
  // three there; a garrison he can keep must count. Every other claim goes by 'thin', as before.)
  const most = rival(a) ? Math.min(C.thin, ...held.map((r) => { const isle = islandOf(g, r); return isle ? Math.max(0, Math.floor(isle.room) - 1) : C.thin; })) : C.thin;
  const thin = !keepsWatch(g, a.on) && stand <= most;
  return { f, good: f ? f.near >= C.odds * watchOdds(g, a.on) : thin, stand, most };
}

/**
 * (Anything goes has no script, noscript.ts.) True for a claim on the player's ground while another country presses one
 * of its own on him, fights him for one, or fought him for one within the last 'apart' months (flag ns:onme, the last
 * month of such a war): one neighbour at a time.
 * (The playtester's Bolivia of 24 December 2026: Argentina in month 6 and Chile in month 8, ten provinces to one.)
 */
function anotherOnPlayer(g: Game, a: Ambition): boolean {
  if (!g.human || a.on !== g.human) return false;
  if (g.turn - (g.flags['ns:onme'] ?? -999) < SANDBOX.claims.player.apart) return true;
  return (claimsList(g, HISTORY.ambitions) as Ambition[]).some((b) => b.id !== a.id && b.on === a.on && b.nat !== a.nat && !g.flags[`amb:go:${b.id}`] && g.flags[`amb:${b.id}`] !== undefined);
}

/**
 * (Anything goes has no script, noscript.ts.) True for a claim on the player's ground that is neither shown him, pressed
 * nor marched for. One by a country far beyond his strength (more than 1 / 'even' times it on the map, or a great power
 * where his is none): the neighbour that demands his land is about his size (the owner's pick of 24 December 2026), and
 * sandclaims.ts claimOnPlayer sends him no other. (The playtester's seats that day, Finland: the Soviet Union pressed a
 * claim to Kuopio in month 5 and the country was gone in month 14.) And any claim in the campaign's first 'year' months,
 * in the campaigns whose seed deals him no neighbour ('share'): there nobody comes for him that year. And one for his
 * capital, in any year.
 */
function notOnPlayer(g: Game, a: Ambition): boolean {
  if (!g.human || a.on !== g.human) return false;
  const P = SANDBOX.claims.player, great = majorsOf(g);
  if (mapStrength(g, a.nat) * P.even > mapStrength(g, a.on) || (great.includes(a.nat) && !great.includes(a.on))) return true;
  // (Nor one for his capital: what a neighbour demands of him is a border province. The playtester's first years of 24
  // December 2026: Lithuania and Luxembourg, of one province each, were asked for it, and with it for all they have.)
  if (groundOf(g, a).some((r) => r.cap && r.owner === a.on)) return true;
  return P.share > 0 && g.turn < P.year && scriptDraw(g, 'onplayer') >= P.share;
}

/** A claim on ground of the player's as his own staff reads it (claimGuard). */
export interface ClaimGuard {
  /** The odds the claimant counts on that frontier, and the odds it wants before it marches. */
  near: number; want: number;
  /** How many more divisions of his there would deny it those odds, as things stand, and with a border watch kept. */
  more: number; watched: number;
  /** True where he could keep a border watch and keeps none. */
  watch: boolean;
  /**
   * Where no front is weighed (a colony or an island the claimant's own army does not stand against): the divisions of
   * his that stand on the ground, and the most that may stand there for it to go all the same. 'near' and 'want' are
   * nought then.
   */
  apart?: { stand: number; most: number };
}

/**
 * (Anything goes has no script, noscript.ts.) What would hold a neighbour off that claims ground of the player's: the
 * odds its staff counts on the front the ground lies on against the odds a claim needs, and the divisions that would
 * make up the difference with a little to spare ('spare' of the odds it wants), as both armies stand today. A division
 * is counted as one of the weakest of his own field corps, on the claimed ground, so that any he brings will do.
 * (The playtester's Bolivia of 24 December 2026: guarding the border works if enough is brought, and the game never said
 * how much. War with 6 divisions at Tarija, none with 9, or with 6 and a watch.)
 * Where no front is weighed, a colony or an island, the claimant goes by the troops on the ground alone (weigh: no more
 * than 'thin' divisions on any province of it, and no border watch), so the count is of divisions there, and a watch
 * alone holds it off. (The playtester's Portugal of that day: "Belgium demands Luso ... It weighs the troops you keep
 * at Luso", no number, the watch not named, and war in month 6.)
 */
export function claimGuard(g: Game, a: Ambition): ClaimGuard | null {
  const held = stillHeld(g, a);
  if (!held.length) return null;
  const { f, stand, most } = weigh(g, a, held);
  if (!f) {
    const kept = keepsWatch(g, a.on);
    return { near: 0, want: 0, more: kept ? 0 : Math.max(0, Math.floor(most - stand) + 1), watched: 0, watch: !kept && whyNoWatch(g, a.on) === null, apart: { stand, most } };
  }
  const at = held[0], field = g.corps.filter((c) => c.nat === a.on && !c.dead && c.kind !== 'fort' && c.divs > 0);
  const own = field.length ? Math.min(...field.map((c) => (corpsBase(g, c) * KIND[c.kind].def) / c.divs)) : genericDiv(g, a.on) * KIND.inf.def;
  // (The claimant's staff takes off the defence what its lead in the air is worth, staff.ts fronts: so does this count.)
  const mine = g.nations[a.nat].air, his = g.nations[f.key]?.air ?? 0;
  const one = Math.max(0.01, own * TERRAIN_DEF[at.terrain] * (1 - 0.2 * ((mine - his) / (mine + his + 1))));
  const short = (want: number): number => (f.near < want ? 0 : Math.floor((f.defNear * (f.near / (want * SANDBOX.claims.player.spare) - 1)) / one) + 1);
  const want = C.odds * watchOdds(g, a.on);
  return { near: f.near, want, more: short(want), watched: short(C.odds * WATCH.odds), watch: !keepsWatch(g, a.on) && whyNoWatch(g, a.on) === null };
}

/**
 * (Anything goes has no script, noscript.ts.) True in a month a claim on the player's ground is awake and its holder
 * would press it but for the odds: the demand is made all the same, and he reads what holds it off. One such demand
 * stands at a time.
 */
function asks(g: Game, a: Ambition): boolean {
  if (!noScript(g) || a.on !== g.human || a.feeds) return false;
  const n = g.nations[a.nat], H = g.nations[a.on];
  if (n.atWar.length || n.league || allied(g, a.nat, a.on) || H.atWar.length || (majorsOf(g).includes(a.nat) && bloc(H))) return false;
  if (!fits(g, a) || g.turn < ((a as DealtClaim).wakes ?? 0) || anotherOnPlayer(g, a) || notOnPlayer(g, a)) return false;
  // (Nor while another neighbour's demand stands that he was shown: one demand at a time is on his list.)
  if ((claimsList(g, HISTORY.ambitions) as Ambition[]).some((b) => b.id !== a.id && b.on === a.on && !g.flags[`amb:go:${b.id}`] && g.flags[`amb:ask:${b.id}`] !== undefined)) return false;
  return stillHeld(g, a).length > 0;
}

/** Why a claimant thinks the moment has come, or null if it has not. */
export function moment(g: Game, a: Ambition): string | null {
  if (a.feeds) return feedMoment(g, a);
  const S = stopDef(g);
  const n = g.nations[a.nat], H = g.nations[a.on];
  // A claimant marches from peace: a country already at war has its hands full. Nor does it march on an ally or from inside the League.
  if (n.atWar.length || n.league || allied(g, a.nat, a.on)) return null;
  // A great power does not walk into the great war over a border claim: it marches only on a country outside both alliances.
  if (majorsOf(g).includes(a.nat) && bloc(H)) return null;
  // (Anything goes has no script, noscript.ts: a claim may be dealt on any neighbour there. Nobody marches on a country far
  // beyond its strength, unless that country's other enemies make up the difference.)
  // And each bides its own month, also when the other is at war already: else every neighbour of a country the campaign
  // opens at war marches in the same spring. Nor does anybody join a war the other already fights against several.
  if (noScript(g) && (!fits(g, a) || g.turn < ((a as DealtClaim).wakes ?? 0) || H.atWar.filter((e) => g.nations[e]?.alive).length > SANDBOX.claims.crowd)) return null;
  // (And one neighbour at a time comes for the player's ground, none of them far beyond his strength: notOnPlayer.)
  if (noScript(g) && (anotherOnPlayer(g, a) || notOnPlayer(g, a))) return null;
  // (A rival's demand, noscript.ts rivalOn: one that would come by ship holds back in a month its admirals would not risk
  // the crossing, as his fleets and aircraft stood at the month's opening, and, once its notice has run, in a month its
  // landing force does not stand at its harbour. sandclaims.ts rivalDares.)
  if (shy(a)) return null;
  const held = stillHeld(g, a);
  if (!held.length) return null;
  const lost = collapseScore(g, a.on) / H.resilience;
  const busy = H.atWar.filter((e) => g.nations[e]?.alive);
  const { f, good } = weigh(g, a, held);
  // Where anything goes each claimant bides its own time, some for years: the month is dealt from the war's seed.
  const waited = g.turn >= ((a as DealtClaim).wakes ?? 3 + Math.floor(dialDraw(g, 'wait', a.id) * (S.wait ?? 0)));
  if (busy.length) {
    // A great power of the holder's alliance on the claimant's own border deters it, until that power is hard pressed
    // itself (not asked where anything goes).
    if (!S.bold && guarded(g, a)) return null;
    if (lost >= C.weak) return `${H.name} is hard pressed by ${listOf(busy.slice(0, 2).map((e) => g.nations[e].name))}`;
    // (Ground across the sea is not gone for on a thin garrison alone, except where anything goes and its month has come.)
    if (good && (f || (S.bold && waited))) return f ? `${theName(H, true)}'s armies are away fighting ${listOf(busy.slice(0, 2).map((e) => g.nations[e].name))}` : `${theName(H, true)} holds it with a handful of troops while it fights ${listOf(busy.slice(0, 2).map((e) => g.nations[e].name))}`;
    return null;
  }
  // Where anything goes a claimant needs no war to hide behind, only the odds and its month.
  if (!S.bold || !good || !waited) return null;
  return f ? 'the frontier is thinly held' : 'it is held by a handful of troops';
}

/**
 * Why a great power at war thinks the moment has come to march on a neutral that feeds its enemy (release 2's
 * bargains, patience spent, stops 4 and 5), or null: it is not hard pressed itself, and its front against the
 * neutral's border ground would have the odds a claim needs.
 */
function feedMoment(g: Game, a: Ambition): string | null {
  const n = g.nations[a.nat], H = g.nations[a.on];
  if (n.league || allied(g, a.nat, a.on) || atWar(g, a.nat, a.on)) return null;
  const held = stillHeld(g, a);
  if (!held.length || collapseScore(g, a.nat) / n.resilience >= C.weak) return null;
  const f = fronts(g, a.nat, { extra: new Set([a.on]) }).find((x) => x.enemies.includes(a.on) && held.some((r) => x.depth[r.id] > 0));
  if (!f || f.near < C.odds * watchOdds(g, a.on)) return null;
  return `${theName(H, true)}'s frontier is thinly held`;
}

/** The countries a claim can be pressed on this month (the border watch's reason, watch.ts watchMonth). */
export function claimedNow(g: Game): Set<string> {
  const out = new Set<string>();
  for (const a of [...claimsList(g, HISTORY.ambitions), ...feedClaims(g)] as Ambition[]) if (readable(g, a)) out.add(a.on);
  return out;
}

/** How a claimant comes for the ground, in the words of its cards: a rival across the sea sails, everybody else marches. */
const goes = (a: Ambition): string => (rival(a) && a.lift ? 'sail' : 'march');

/** The claimant takes the field: war on the holder, a side if the holder has enemies, and an offensive pressed for a season. */
function march(g: Game, a: Ambition, why: string): void {
  const n = g.nations[a.nat], H = g.nations[a.on];
  // (Peace by asking, parley.ts: no staff marches for a claim on a country it stands in a truce with.)
  if (a.nat !== g.human && truceBars(g, a.nat, a.on)) return;
  if (a.lift) { n.sealift = Math.max(n.sealift ?? 0, a.lift); g.flags[`st:claim:${a.nat}`] = Object.keys(g.nations).indexOf(a.on) + 1; }
  const hb = bloc(H);
  declareWar(g, a.nat, a.on);
  if (!atWar(g, a.nat, a.on)) return;
  // A country that marches on a member of one alliance fights beside the other, if the other is at war with the holder.
  if ((hb === 'axis' || hb === 'allies') && bloc(n) === null) {
    const other = hb === 'axis' ? 'allies' : 'axis';
    if (H.atWar.some((x) => x !== a.nat && g.nations[x]?.alive && bloc(g.nations[x]) === other)) {
      n.align = other === 'axis' ? 'axis_cobelligerent' : 'allies_cobelligerent';
      n.opinion = n.home = other === 'axis' ? 100 : -100;
      g.supplyDirty = true;
      joinedSide(g, a.nat);
    }
  }
  launch(g, a.nat, [a.on], C.push);
  g.flags[`amb:go:${a.id}`] = g.turn;
  if (noScript(g) && a.on === g.human) g.flags['ns:onme'] = g.turn;
  g.flags['hist:live'] = 1;
  headline(g, 'war', `${n.name} ${rival(a) && a.lift ? 'sails' : 'marches'} for ${a.name}: ${why}. ${cap(a.why)}.`, a.nat, a.on === g.human ? groundOf(g, a)[0]?.id : undefined);
}

/** A great power of the holder's alliance that borders the claimant may stand by its ally. */
function aid(g: Game, a: Ambition): void {
  const n = g.nations[a.nat], H = g.nations[a.on];
  const hb = bloc(H);
  if (hb !== 'axis' && hb !== 'allies') return;
  for (const id of majorsOf(g)) {
    const G = g.nations[id];
    if (!G?.alive || G.dormant || id === g.human || id === a.on || bloc(G) !== hb || atWar(g, id, a.nat) || allied(g, id, a.nat)) continue;
    const borders = g.regions.some((r) => r.ctrl === id && r.nb.some((j) => g.regions[j].ctrl === a.nat));
    if (!borders || dialDraw(g, 'aid', a.id, id, g.turn) >= C.aid) continue;
    declareWar(g, id, a.nat);
    if (atWar(g, id, a.nat)) headline(g, 'war', `${G.name} stands by ${H.name}: ${n.name} went to war for ${a.name}, and now has ${theName(G)} to reckon with.`, id);
  }
}

/** A war between two countries outside both alliances ends when the claimant has held what it claims for a season: the ground is its own by treaty. */
function treaty(g: Game, a: Ambition): boolean {
  const n = g.nations[a.nat], H = g.nations[a.on];
  if (bloc(n) || bloc(H) || a.nat === g.human || a.on === g.human) return false;
  const ground = groundOf(g, a);
  const all = ground.length > 0 && ground.every((r) => r.ctrl === a.nat);
  if (!all) { delete g.flags[`amb:held:${a.id}`]; return false; }
  const since = g.flags[`amb:held:${a.id}`] ?? (g.flags[`amb:held:${a.id}`] = g.turn);
  // (Anything goes has no script, noscript.ts: a country signs its ground away after a season, and one much the stronger only
  // when it has failed for most of a year to win it back.)
  if (g.turn - since + 1 < (noScript(g) ? treatyMonths(g, a.nat, a.on) : C.treaty)) return false;
  // (Under true reach the claimant's kept stores in a port it already holds stay his: game.ts keptStoresHolder.)
  for (const r of ground) { keptStoresHolder(g, r, a.nat); r.owner = a.nat; r.since = g.turn; }
  if (!signPeace(g, a.nat, a.on)) return false;
  g.supplyDirty = true;
  g.flags[`amb:done:${a.id}`] = g.turn;
  headline(g, 'event', `${n.name} and ${H.name} sign a treaty: ${a.name} is ${n.adj}, and the two countries are at peace.`, a.nat);
  return true;
}

/** The month's ambitions: claims are pressed, dropped or marched for, allies stand by, and private wars end in treaties. */
export function claimsMonth(g: Game): void {
  // (A neutral's bargains, release 2: a warning for a feed claim no longer listed lapses first.)
  lapseFeedClaims(g);
  // (Anything goes has no script, noscript.ts: a country whose claim is settled, or has come to nothing, finds another.)
  if (noScript(g)) renewClaims(g);
  let live = false;
  for (const a of [...claimsList(g, HISTORY.ambitions), ...feedClaims(g)] as Ambition[]) {
    const went = g.flags[`amb:go:${a.id}`];
    if (went) {
      // A war begun for a claim runs its course whatever the dial says now.
      const n = g.nations[a.nat], H = g.nations[a.on];
      if (g.flags[`amb:done:${a.id}`] || !n?.alive || !H?.alive || !atWar(g, a.nat, a.on)) continue;
      // (Anything goes: while a neighbour fights the player for a claim, and for some months after, no other presses one. anotherOnPlayer.)
      if (noScript(g) && a.on === g.human) g.flags['ns:onme'] = g.turn;
      if (treaty(g, a)) continue;
      live = true;
      aid(g, a);
      continue;
    }
    const warned = g.flags[`amb:${a.id}`];
    if (!readable(g, a)) { if (warned) { delete g.flags[`amb:${a.id}`]; delete g.flags[`amb:last:${a.id}`]; } continue; }
    const n = g.nations[a.nat], H = g.nations[a.on];
    const why = moment(g, a);
    // (Anything goes: a neighbour marches on the player only where the frontier, as it stands this opening, is too thinly
    // held even for its army of the opening before, so that troops he brings up in answer to what his list said always
    // count. The playtest of 24 December 2026, Bolivia: the list called Tarija held, Argentina's new corps came in, and
    // it marched before he had a turn to answer. Its strength there is kept from one opening to the next, flag amb:x.)
    let stale = true;
    if (noScript(g) && a.on === g.human) {
      const { f } = weigh(g, a, stillHeld(g, a));
      if (f) {
        const was = g.flags[`amb:x:${a.id}`];
        stale = was === undefined || was / f.defNear >= C.odds * watchOdds(g, a.on);
        g.flags[`amb:x:${a.id}`] = Math.round(f.near * f.defNear * 100) / 100;
      }
    }
    if (why) {
      const last = g.flags[`amb:last:${a.id}`];
      g.flags[`amb:last:${a.id}`] = g.turn;
      if (warned && noScript(g) && a.on === g.human && last !== undefined && g.turn - last > 1) {
        // (Anything goes: a neighbour that had lost the odds on the player's frontier and has them again gives its notice
        // afresh. The playtest of 24 December 2026, Bolivia: held off for three months, it marched in the fourth without a word.)
        g.flags[`amb:${a.id}`] = g.turn;
        warning(g, 'A claim on your ground', `${n.name} presses its demand for ${a.name} again: ${why}. It will not ${goes(a)} for ${C.notice === 1 ? 'a month' : `${C.notice} months`} at least. Your list says how many more troops there would hold it off.`, a.on, groundOf(g, a)[0]?.id, a.nat);
      } else if (!warned) {
        g.flags[`amb:${a.id}`] = g.turn;
        const told = `${n.name} presses its claim to ${a.name}: ${why}. ${cap(a.why)}. ${theName(H, true)} is warned that it may ${goes(a)}.`;
        // (A claim on the player's own ground is a warning to him, on a card of its own, with the ground to look at.)
        // (Anything goes: how many divisions there would hold it off moves with both armies by the month, so the card
        // sends him to the list, where his staff says it as things stand. claimGuard, sandclaims.ts demandOnPlayer.)
        if (a.on === g.human) { warning(g, 'A claim on your ground', `${told} It will not ${goes(a)} for ${C.notice === 1 ? 'a month' : `${C.notice} months`} at least, and what it weighs is the troops you keep there.${noScript(g) ? ' Your list says how many more would hold it off.' : ''}`, a.on, groundOf(g, a)[0]?.id, a.nat); if (noScript(g)) g.flags[`amb:ask:${a.id}`] = g.turn; }
        else headline(g, 'event', told, a.nat);
      } else if (g.turn - warned >= C.notice && stale && dialDraw(g, 'march', a.id, g.turn) < C.chance * deterred(g, a.nat, [a.on])) {
        // (A staff thinks twice before a march that would bring the whole League down on it.)
        march(g, a, why);
        live = live || !!g.flags[`amb:go:${a.id}`];
      } else if (a.on === g.human && g.turn - warned >= C.notice && dialDraw(g, 'march', a.id, g.turn) < C.chance * guaranteeDeters(g, a.nat, [a.on])) {
        // (The campaign playtest of 24 December 2026, find 7: a march the League alone turned back is told to its player.)
        noteKept(g, a.nat, [a.on]);
      }
    } else if (warned && g.turn - (g.flags[`amb:last:${a.id}`] ?? warned) >= C.lapse) {
      delete g.flags[`amb:${a.id}`];
      delete g.flags[`amb:last:${a.id}`];
      if (g.human === a.on) headline(g, 'event', `${n.name} lets its claim to ${a.name} rest for now.`, a.nat);
    } else if (!warned && g.flags[`amb:ask:${a.id}`] === undefined && asks(g, a)) {
      // (Anything goes: a neighbour whose month has come makes its demand though the frontier is too well held to march
      // on, and he reads what holds it off. The playtester's 57 first years of 24 December 2026: a third of the claims
      // due on the player were never seen by him.)
      g.flags[`amb:ask:${a.id}`] = g.turn;
      // (Ground no front reaches, a colony or an island, is no frontier: it is named.)
      const where = weigh(g, a, stillHeld(g, a)).f ? 'that frontier' : a.name;
      // (A rival that would come by ship and does not dare the crossing: it is his ships and aircraft that hold it off, and the card says so.)
      if (shy(a)) warning(g, 'A rival demands your ground', `${n.name} demands ${a.name} of you. ${cap(a.why)}. It does not ${goes(a)} while your fleets and aircraft cover those waters as they do today: its admirals will not risk the crossing. Should they leave, what it weighs is the troops you keep at ${a.name}.`, a.on, groundOf(g, a)[0]?.id, a.nat);
      else warning(g, rival(a) ? 'A rival demands your ground' : 'A neighbour demands your ground', `${n.name} demands ${a.name} of you. ${cap(a.why)}. It does not ${goes(a)} while ${where} is held as it is today: what it weighs is the troops you keep there. Take them away and it will press the demand.`, a.on, groundOf(g, a)[0]?.id, a.nat);
    }
  }
  if (live) g.flags['hist:live'] = 1; else delete g.flags['hist:live'];
}

/** A claim as the player reads it on the Powers tab. */
export interface ClaimView {
  id: string; nat: string; on: string; name: string; why: string; ground: string[];
  state: ClaimState;
  /** The month it began to press, or marched. */
  since: number;
  /** True when the ground claimed is the player's. */
  onYou: boolean;
}

/** Every claim that can be read now: those merely held, those being pressed, and those a country has gone to war for. */
export function claimsView(g: Game): ClaimView[] {
  if (!dialRules(g)) return [];
  const out: ClaimView[] = [];
  for (const a of [...claimsList(g, HISTORY.ambitions), ...feedClaims(g)] as Ambition[]) {
    const went = g.flags[`amb:go:${a.id}`];
    const n = g.nations[a.nat], H = g.nations[a.on];
    if (!n || !H) continue;
    const base = { id: a.id, nat: a.nat, on: a.on, name: a.name, why: a.why, ground: a.ground, onYou: g.human === a.on };
    if (went) {
      if (!g.flags[`amb:done:${a.id}`] && n.alive && H.alive && atWar(g, a.nat, a.on)) out.push({ ...base, state: 'marched', since: went });
      continue;
    }
    if (!readable(g, a)) continue;
    const warned = g.flags[`amb:${a.id}`];
    out.push({ ...base, state: warned ? 'pressing' : 'claims', since: warned ?? 0 });
  }
  const rank = { marched: 0, pressing: 1, claims: 2 };
  return out.sort((x, y) => Number(y.onYou) - Number(x.onYou) || rank[x.state] - rank[y.state]);
}

// ---- The month ------------------------------------------------------------------------------------------------

/** The history dial's month, at the opening of every month of a grand campaign. At the middle stop it does nothing at all. */
export function historyMonth(g: Game): void {
  if (!dialRules(g) || (g.flags.dom ?? 0) > 0) return;
  if (stopOf(g) === FREE && !g.flags['hist:live']) return;
  bookMonth(g);
  dealMonth(g);
  claimsMonth(g);
}
