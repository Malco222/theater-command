// The coast watch reports real sailings (release 2, truewatch.ts; built 25 December 2026, ON since the owner's pick
// of that day): what the player's watch asks of the map as his month opens, and the card and the red row it gives him.
//
// A computer staff at war in the Pacific lands of its own accord (ai.ts hop) the month it has a force free in a
// harbour within reach of an open shore and the staff's own tests pass: a way the enemy's ships do not keep closed, a
// sky over the beach that is not his, a crossing no riskier than its figure, a sea behind the beach it could keep
// open, the odds it asks against what holds the shore, and its test of strength. This file asks the same of every
// shore the player holds, from the map as it stands, and changes nothing: it reads the rules those tests are made
// of (navy.ts, staff.ts, pacific.ts, line.ts) and never the staff's own month. What a corps has marched this month
// and what shipping is spent are left out on purpose: both are new again when that staff's month opens.
//
// So the watch can be wrong both ways, and says only what it knows: "can sail", never "will". A staff may have
// other uses for its ships that month; and one whose own fleet or fighters clear a way later in the month lands
// where the watch saw the way barred.
import type { Corps, Game, Region } from './types';
import { STACK } from './types';
import { TRUEWATCH, trueWatchOn, watchFill } from './truewatch';
import { NAVY, landingOpts, lookAcross, seaHold, seaPathTo, seaSearch, shipsFor } from './navy';
import { harbourShut } from './neutralports';
import { rivalShut, truceEnding, warAgain } from './parley';
import { hopShores, pacificGround } from './pacific';
import { frontArmys, lineShut } from './line';
import { descentAsks, heedsCard, holdsAshore, oddsAs } from './staff';
import { allied, assess, atWar, corpsBase, fights, friendlyUnits, hostileUnits, placeName, shoreRoom, warning } from './game';
import { KIND } from './types';
import { townHeld } from './siege';
import { fitCount } from './islands';
import { harbourName } from './towns';
import { bookedAhead } from './stations';
import { farOn } from './world';
import { STRENGTH, followUp } from './ashore';
import { leavesHome, mayLeave } from './middleeast';

/** A shore of the player's that a landing can sail for as things stand: whose troops, from which harbour, how many corps would go, and how many the harbour has free that its ships could carry. */
export interface WatchOpen { by: string; quay: Region; shore: Region; corps: number; free: number }

/** A corps' weight in an attack, as a staff ranks its own (ai.ts atkPower). */
const power = (g: Game, c: Corps): number => corpsBase(g, c) * KIND[c.kind].atk;

/**
 * The corps a staff has free for a landing, by the harbour each stands in (ai.ts hop, `fit` and its harbours): field
 * corps in supply and near full strength, under no standing order unless the ships brought them up for a shore, in a
 * harbour of its side on the Pacific's ground that no neutral shuts and that is no front of its army's. Weakest first.
 */
function freeForces(g: Game, att: string): Map<number, Corps[]> {
  const booked = farOn(g), front = new Map<number, boolean>(), out = new Map<number, Corps[]>();
  const armys = (q: Region): boolean => {
    let v = front.get(q.id);
    if (v === undefined) front.set(q.id, (v = frontArmys(g, att, q) || q.nb.some((j) => { const x = g.regions[j]; return atWar(g, att, x.ctrl) && !lineShut(g, att, x); })));
    return v;
  };
  for (const c of g.corps) {
    if (c.nat !== att || c.dead || c.kind === 'fort' || c.kind === 'eng' || c.airborne || c.town || c.joint !== undefined) continue;
    if ((c.hold && g.flags[`st:hopUp:${c.id}`] === undefined) || !c.supplied || c.str < 0.7 * (c.full ?? 1) || (booked && bookedAhead(g, c))) continue;
    const q = g.regions[c.reg];
    if (!q.port || !q.seas.length || !pacificGround(g, q) || !allied(g, att, q.ctrl) || harbourShut(g, att, q) || armys(q)) continue;
    const at = out.get(q.id);
    if (at) at.push(c); else out.set(q.id, [c]);
  }
  for (const cs of out.values()) cs.sort((a, b) => power(g, a) - power(g, b) || a.id - b.id);
  return out;
}

/**
 * The shore each corps the ships brought up is kept for (ai.ts hop, `cameFor`): it waits at its harbour for that
 * shore and no other takes it, while the shore is still the enemy's, still on the staff's list and not set aside.
 * By the corps' number. (The staff's own count of months is not read: a corps it would free this month for having
 * waited its three is still counted as kept here, so the watch can miss that one; it does not cry wolf for it.)
 */
function keptFor(g: Game, att: string, S: { open: Region[]; soon: Region[] }): Map<number, number> {
  const out = new Map<number, number>();
  for (const c of g.corps) {
    const f = g.flags[`st:hopFor:${c.id}`];
    if (c.nat !== att || c.dead || f === undefined || g.flags[`st:hopUp:${c.id}`] === undefined) continue;
    const r = g.regions[f - 1];
    if (r && (S.open.includes(r) || S.soon.includes(r)) && atWar(g, att, r.ctrl) && g.flags[`st:hopOff:${att}:${r.id}`] === undefined) out.set(c.id, r.id);
  }
  return out;
}

/**
 * The smallest body of a harbour's free corps that would do for a shore, as that staff picks it (ai.ts hop,
 * `waveFrom`): the weakest single corps that has the staff's odds on a defended beach and passes its test of
 * strength; failing one, the strongest two, three, up to a wave. Null where none will do.
 */
function waveFor(g: Game, att: string, q: Region, cs: Corps[], r: Region, odds: number): Corps[] | null {
  // (No more than may leave its homeland by sea this month, where a floor keeps its army at home: middleeast.ts.)
  const k = Math.min(cs.length, g.nations[att].sealift, STACK, STRENGTH?.wave ?? 3, shoreRoom(g, r, att, cs), leavesHome(g, att, q) ? mayLeave(g, att) : Infinity);
  if (k < 1) return null;
  const field = hostileUnits(g, r, att).length > 0, defended = field || townHeld(g, r);
  const does = (w: Corps[]): boolean => {
    if (fitCount(g, r, att, w) < w.length || !shipsFor(g, w, r) || !w.some(fights)) return false;
    if (defended && (field ? oddsAs(g, att, assess(g, w, r, landingOpts(g, w, r)).odds, r) : assess(g, w, r, { town: true }).odds) < odds) return false;
    return holdsAshore(g, att, r, w, followUp(g, att, q, w, r));
  };
  for (const c of cs) if (does([c])) return [c];
  const best = [...cs].reverse();
  for (let m = 2; m <= k; m++) { const w = best.slice(0, m); if (does(w)) return w; }
  return null;
}

/** Whether a force of that staff in that harbour could sail for that shore as things stand, and with how many corps: the staff's own tests, in the order that costs least. 0 where it could not. */
function sails(g: Game, att: string, q: Region, all: Corps[], r: Region, bound: Map<number, number>): number {
  const D = descentAsks();
  const cs = bound.size ? all.filter((c) => { const f = bound.get(c.id); return f === undefined || f === r.id; }) : all;
  if (!D || !cs.length || r.seas.length === 0 || !atWar(g, att, r.ctrl) || lineShut(g, att, r) || friendlyUnits(g, r, att).length > 0) return 0;
  // (A rival's demand, parley.ts rivalShut: a country that came for ground it named puts nobody ashore anywhere else of
  // his while it fights him alone, navy.ts whyNotLand. The long check of 25 December 2026: with both rules on, the watch
  // called six American shores open in the month Japan landed on Attu, the one shore it had come for.)
  if (rivalShut(g, att, r)) return 0;
  const look = lookAcross(g, att, q, r, null);
  if (!look || look.barred || look.account.risk > D.risk || (heedsCard(r) && !seaHold(g, att, look.path, r).open)) return 0;
  return waveFor(g, att, q, cs, r, D.odds)?.length ?? 0;
}

/**
 * Every shore `d` holds that a landing can sail for as things stand, the worthiest first: for each enemy staff that
 * lands of its own accord in the Pacific, each open shore of its list in `d`'s hands, asked of the harbours with a
 * force free for it, the nearest first (the table's `quays` at most). One row for a shore: the first staff found.
 * It reads and changes nothing. Empty with the switch off.
 */
export function openShores(g: Game, d: string): WatchOpen[] {
  const me = g.nations[d];
  if (!trueWatchOn(g) || !me?.alive || !descentAsks()) return [];
  const out: WatchOpen[] = [], seen = new Set<number>(), range = NAVY.landing.range;
  for (const att of [...me.atWar].sort()) {
    const n = g.nations[att];
    if (!n?.alive || att === g.human || n.sealift <= 0) continue;
    const S = hopShores(g, att);
    if (!S) continue;
    const shores = S.open.filter((r) => r.ctrl === d && !seen.has(r.id));
    if (!shores.length) continue;
    const forces = freeForces(g, att);
    if (!forces.size) continue;
    // (One search from each harbour for all the shores, by the ways open to troopships as the seas stand.)
    const near = new Map<number, { q: Region; far: number }[]>();
    for (const id of forces.keys()) {
      const q = g.regions[id], from = seaSearch(g, att, q, { max: range });
      for (const r of shores) {
        const path = seaPathTo(from, r);
        if (!path) continue;
        const at = near.get(r.id);
        if (at) at.push({ q, far: path.length }); else near.set(r.id, [{ q, far: path.length }]);
      }
    }
    if (!near.size) continue;
    const bound = keptFor(g, att, S);
    for (const r of shores) {
      const from = near.get(r.id);
      if (!from) continue;
      from.sort((a, b) => a.far - b.far || a.q.id - b.q.id);
      for (const { q } of from.slice(0, TRUEWATCH.quays)) {
        const k = sails(g, att, q, forces.get(q.id)!, r, bound);
        if (!k) continue;
        out.push({ by: att, quay: q, shore: r, corps: k, free: Math.min(forces.get(q.id)!.length, n.sealift) });
        seen.add(r.id);
        break;
      }
    }
  }
  const worth = (r: Region): number => 2 * r.vp + r.fac + (r.cap ? 8 : 0);
  return out.sort((a, b) => worth(b.shore) - worth(a.shore) || a.shore.id - b.shore.id);
}

/**
 * How long he has been told of each open shore (the playtest of 25 December 2026: "LANDINGS CAN SAIL FOR n OF YOUR
 * SHORES" stood red in 40 of 52 months of America's wars, of the guards on the islands next door, and "a player learns
 * to skip it, and then Manila falls"). As his month opens, `twc:n:<shore>` is the months running it has been told,
 * `twc:f:<shore>` the most corps seen that could sail for it since, `twc:l:<shore>` the month it last lay open. It is
 * news again when more could sail than were ever told (a second corps on the quay, or ships for one), and once its way
 * has been barred for half a year (`again`); a way that opens and shuts by the month is not news each time.
 */
function countTold(g: Game, open: WatchOpen[]): void {
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('twc:l:') || g.turn - g.flags[k] < TRUEWATCH.again) continue;
    const id = k.slice(6);
    for (const x of ['l', 'n', 'f']) delete g.flags[`twc:${x}:${id}`];
  }
  for (const o of open) {
    const id = o.shore.id, n = g.flags[`twc:n:${id}`] ?? 0, most = g.flags[`twc:f:${id}`] ?? 0;
    // (Asked twice in one month, as when the rule is switched off and on, a month is counted once.)
    if (g.flags[`twc:l:${id}`] !== g.turn) g.flags[`twc:n:${id}`] = !n || o.free > most ? 1 : n + 1;
    g.flags[`twc:f:${id}`] = Math.max(most, o.free);
    g.flags[`twc:l:${id}`] = g.turn;
  }
}

/** Whether a shore is news to him this month: it has been told for the table's `news` months at most. */
const isNews = (g: Game, r: Region): boolean => (g.flags[`twc:n:${r.id}`] ?? 1) <= TRUEWATCH.news;

/**
 * Whether an enemy's landings are worth a card of their own this month (the late wars' third round, 26 December 2026: one
 * Japanese corps on Mindoro stopped America's months seven times in twelve, for Zamboanga, then Leyte, then Palawan, and one
 * on Biak Britain's five times in ten, for Ponape and Sandakan). A card is, when none of that enemy's was written in the last
 * `again` months; when more corps could sail than those cards told of; and when a shore of weight lies open that none of
 * them named: ground of his own country, a capital, or one worth `cardVp` or more. Every other shore stands in the red row,
 * which is news to him all the same, and waits there for the next card. Kept in the save as marks `twc:c:<country>`, the
 * month of the last card, and `twc:m:<country>`, the most corps told of since the first of them.
 */
function cardWorth(g: Game, d: string, list: WatchOpen[]): boolean {
  const by = list[0].by, last = g.flags[`twc:c:${by}`], free = [...new Map(list.map((o) => [o.quay.id, o.free])).values()].reduce((n, x) => n + x, 0);
  const fresh = last === undefined || g.turn - last >= TRUEWATCH.again, most = fresh ? 0 : g.flags[`twc:m:${by}`] ?? 0;
  const weight = (r: Region): boolean => r.cap || r.vp >= TRUEWATCH.cardVp || (!r.overseas && r.owner === d);
  if (!fresh && free <= most && !list.some((o) => weight(o.shore))) return false;
  g.flags[`twc:c:${by}`] = g.turn;
  g.flags[`twc:m:${by}`] = Math.max(most, free);
  return true;
}

/** The open shores kept in the save from the month's opening, in order: flags `tw:s:<i>` the shore, `tw:q:<i>` the harbour, `tw:b:<i>` whose (its place in the order of play), each plus one. */
function kept(g: Game): { by: string; quay: Region; shore: Region }[] {
  const out: { by: string; quay: Region; shore: Region }[] = [];
  for (let i = 0; i < TRUEWATCH.keep; i++) {
    const shore = g.regions[(g.flags[`tw:s:${i}`] ?? 0) - 1], quay = g.regions[(g.flags[`tw:q:${i}`] ?? 0) - 1], by = g.order[(g.flags[`tw:b:${i}`] ?? 0) - 1];
    if (!shore || !quay || !by) break;
    out.push({ by, quay, shore });
  }
  return out;
}

/** "A", "A or B", "A, B or C". */
const anyOf = (names: string[]): string => (names.length < 2 ? names.join('') : `${names.slice(0, -1).join(', ')} or ${names[names.length - 1]}`);
const allOf = (names: string[]): string => (names.length < 2 ? names.join('') : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`);
/** A count of harbours in a word, as a card says it. */
const COUNT: Record<number, string> = { 2: 'two', 3: 'three', 4: 'four', 5: 'five', 6: 'six' };

/**
 * The watch's report as the player's month opens (turn.ts beginHuman, last of all; and at once when the rule is
 * switched on in his month). The shores a landing can sail for are kept for the row, the news first and then the
 * worthiest, `keep` of them.
 * Each enemy gets one 'Coast watch' card a month, which names the harbours its forces stand in and their shores, the
 * worthiest first, leaving out any shore a card named within the last `again` months: the row carries a shore whose
 * way opens and shuts month by month, a card names it twice a year. Not every month with such shores has a card: cardWorth. (One card for each harbour until the long check
 * of 25 December 2026: in the month Japan went to war three harbours wrote three cards, which took both bands of the
 * month's card and left "Japan offers peace" under them.) The save keeps the month each shore was last named (flags
 * `twc:<shore>`).
 * Nothing with the switch off, and in a war nobody plays. (The shores in reach when a truce ends are marked first: they are
 * Peace at a price's, and no matter of this switch.)
 */
export function watchOpens(g: Game): void {
  const d = g.human;
  if (d) markTruceShores(g);
  if (!d || !trueWatchOn(g)) return;
  for (const k of Object.keys(g.flags)) if (k.startsWith('tw:')) delete g.flags[k];
  const open = openShores(g, d);
  countTold(g, open);
  [...open.filter((o) => isNews(g, o.shore)), ...open.filter((o) => !isNews(g, o.shore))].slice(0, TRUEWATCH.keep).forEach((o, i) => {
    g.flags[`tw:s:${i}`] = o.shore.id + 1;
    g.flags[`tw:q:${i}`] = o.quay.id + 1;
    g.flags[`tw:b:${i}`] = g.order.indexOf(o.by) + 1;
  });
  const S = TRUEWATCH.says, foes = new Map<string, WatchOpen[]>();
  for (const o of open) {
    const last = g.flags[`twc:${o.shore.id}`];
    if (last !== undefined && g.turn - last < TRUEWATCH.again) continue;
    const at = foes.get(o.by);
    if (at) at.push(o); else foes.set(o.by, [o]);
  }
  for (const list of foes.values()) {
    if (!cardWorth(g, d, list)) continue;
    for (const o of list) g.flags[`twc:${o.shore.id}`] = g.turn;
    const first = list[0], shore = placeName(first.shore.name);
    const named = list.slice(0, TRUEWATCH.cardNames).map((o) => placeName(o.shore.name));
    if (list.length > named.length) named.push(watchFill(S.cardMore, { n: list.length - named.length }));
    const bare = !hostileUnits(g, first.shore, first.by).length && !townHeld(g, first.shore);
    // (The harbours in the order of their worthiest shore, each counted once with the force that stands in it.)
    const quays = [...new Map(list.map((o) => [o.quay.id, o])).values()];
    const corps = (n: number): string => (n === 1 ? 'one corps' : `${n} corps`);
    const stop = list.length > 1 ? S.stopMany : watchFill(bare ? S.stopBare : S.stop, { shore });
    const text = quays.length === 1
      ? watchFill(S.card, { adj: g.nations[first.by].adj, quay: harbourName(first.quay), force: corps(first.free), shores: anyOf(named), stop })
      : watchFill(S.cardMany, {
        adj: g.nations[first.by].adj, n: COUNT[quays.length] ?? String(quays.length), force: corps(quays.reduce((n, o) => n + o.free, 0)), shores: anyOf(named), stop,
        quays: allOf([...quays.slice(0, TRUEWATCH.cardNames).map((o) => harbourName(o.quay)), ...(quays.length > TRUEWATCH.cardNames ? [`${quays.length - TRUEWATCH.cardNames} more`] : [])]),
      });
    warning(g, 'Coast watch', text, d, first.shore.id, first.by);
  }
}

/** A shore of the player's that a landing can still sail for as the map now stands: whose troops, from which harbour, how many corps would go, and whether he has been told of it for so long that it is no news. */
export interface WatchStill { by: string; quay: Region; shore: Region; corps: number; old: boolean }

/** The shores kept as his month opened that a landing can sail for as the map now stands: a shore he has covered since (a fleet on the crossing, fighters over it, a garrison that would throw the force back) leaves it at once. Empty with the switch off, and for anybody but the player. */
export function stillOpen(g: Game, nat: string): WatchStill[] {
  if (!trueWatchOn(g) || nat !== g.human) return [];
  const asked = new Map<string, { forces: Map<number, Corps[]>; bound: Map<number, number> } | null>(), out: WatchStill[] = [];
  for (const x of kept(g)) {
    if (x.shore.ctrl !== nat || !g.nations[x.by]?.alive || !atWar(g, x.by, nat)) continue;
    let a = asked.get(x.by);
    if (a === undefined) { const S = hopShores(g, x.by); asked.set(x.by, (a = S ? { forces: freeForces(g, x.by), bound: keptFor(g, x.by, S) } : null)); }
    const cs = a?.forces.get(x.quay.id), corps = a && cs ? sails(g, x.by, x.quay, cs, x.shore, a.bound) : 0;
    if (corps > 0) out.push({ ...x, corps, old: !isNews(g, x.shore) });
  }
  return out;
}

/**
 * The chief's red row while a landing can sail for a shore the player holds (release 2, truewatch.ts), for as long as
 * that is news to him (countTold): the shores that have lain open for longer are the standing row's (standsRow), and
 * its tip counts them. Click to go to the first shore, the worthiest. Null with none, and with the switch off.
 */
export function watchRow(g: Game, nat: string, still = stillOpen(g, nat)): { k: string; t: string; tip: string; tone: number } | null {
  const news = still.filter((x) => !x.old), olds = still.length - news.length;
  if (!news.length) return null;
  const S = TRUEWATCH.says, shown = news.slice(0, TRUEWATCH.names);
  const more = `${moreShores(news.length - shown.length)}${olds ? watchFill(olds === 1 ? S.rowOldOne : S.rowOld, { n: olds }) : ''}`;
  return {
    k: `goto:${news[0].shore.id}`, tone: 2,
    t: news.length === 1 ? watchFill(S.rowOne, { SHORE: placeName(news[0].shore.name).toUpperCase() }) : watchFill(S.rowMany, { n: news.length }),
    tip: watchFill(S.rowTip, { list: linesOf(g, shown), more, first: placeName(news[0].shore.name) }),
  };
}
/** The shores there was no room to name. */
const moreShores = (n: number): string => (n <= 0 ? '' : watchFill(n === 1 ? TRUEWATCH.says.rowMoreOne : TRUEWATCH.says.rowMore, { n }));
/** "Japanese troops at Mindoro can land on Cebu and Yap. Japanese troops at Takao can land on Jesselton.": one sentence for each harbor they wait in, the worthiest shore first. */
const linesOf = (g: Game, list: WatchStill[]): string => {
  const from = new Map<string, WatchStill[]>();
  for (const x of list) { const k = `${x.by}:${harbourName(x.quay)}`; from.set(k, [...(from.get(k) ?? []), x]); }
  return [...from.values()].map((xs) => watchFill(TRUEWATCH.says.rowLine, { Adj: g.nations[xs[0].by].adj, quay: harbourName(xs[0].quay), shore: allOf(xs.map((x) => placeName(x.shore.name))) })).join(' ');
};

/**
 * The plain row for the shores that have lain open for longer than they are news: it waits among his standing jobs,
 * and a press opens SHORES THAT LIE OPEN (the bridge's coast-page.ts). Null with none.
 */
export function standsRow(g: Game, nat: string, still = stillOpen(g, nat)): { t: string; tip: string; n: number; said: string } | null {
  const olds = still.filter((x) => x.old), S = TRUEWATCH.says;
  if (!olds.length) return null;
  const one = watchFill(S.oldOne, { SHORE: placeName(olds[0].shore.name).toUpperCase() }), shown = olds.slice(0, TRUEWATCH.names);
  const names = olds.map((x) => placeName(x.shore.name)), list = allOf(names);
  return {
    n: olds.length, t: olds.length > 1 ? watchFill(S.oldMany, { n: olds.length }) : one.length <= 34 ? one : S.oldLong,
    tip: watchFill(S.oldTip, { list: linesOf(g, shown), more: moreShores(olds.length - shown.length) }),
    said: watchFill(olds.length > 1 ? S.oldSaid : S.oldSaidOne, { list }),
  };
}

/** The strength of the player's troops in the field at a shore, forts and town guards left out. */
const fieldAt = (g: Game, r: Region): number => friendlyUnits(g, r, g.human!).filter((c) => c.kind !== 'fort').reduce((n, c) => n + c.divs * c.str, 0);

/**
 * (The replay of the mended peace, 26 December 2026, find 2: "8 TRUCES END IN JUNE" said when and not where, and the
 * months after they ran out Soviet and Australian troops stood in Etorofu and Paramushiro, where nobody was.) As the
 * player's month opens, for each country whose truce with him ends within the months its row stands (parley.ts
 * truceEnding): the shores of his that hold less than `thin` divisions and that its troops could reach from a harbour
 * in its hands, were it war again today, by the ways his ships would leave open. Kept in the save as marks
 * `ts:<country>:<shore>`, so that the list and PEACE TALKS read them for nothing. It asks what lies in reach and not
 * what can sail today, as the watch does: that staff has the truce's last months to bring its corps up. Nothing with
 * Peace at a price off, and for a country with no troopships.
 */
function markTruceShores(g: Game): void {
  for (const k of Object.keys(g.flags)) if (k.startsWith('ts:')) delete g.flags[k];
  const due = truceEnding(g).flatMap((x) => x.nats).filter((n) => g.nations[n].sealift > 0);
  if (!due.length) return;
  const weak = g.regions.filter((r) => r.ctrl === g.human && r.seas.length > 0 && fieldAt(g, r) < TRUEWATCH.thin);
  if (!weak.length) return;
  const war = warAgain(g, due), range = NAVY.landing.range;
  for (const by of due) {
    // (Harbours on the same seas have the same ways: one search for them all.)
    const asked = new Set<string>(), left = new Set(weak);
    for (const q of war.regions) {
      if (q.ctrl !== by || !q.port || !q.seas.length || harbourShut(war, by, q)) continue;
      const seas = [...q.seas].sort().join();
      if (asked.has(seas)) continue;
      asked.add(seas);
      const from = seaSearch(war, by, q, { max: range });
      for (const r of left) if (seaPathTo(from, r)) { g.flags[`ts:${by}:${r.id}`] = 1; left.delete(r); }
      if (!left.size) break;
    }
  }
}

/**
 * The shores marked as the month opened (markTruceShores) that these countries' troops could reach and that are still
 * his and still all but empty: the worthiest first, those nobody holds before the others, and a sentence that names
 * them. Null with none.
 */
export function truceShores(g: Game, nats: string[]): { shores: Region[]; line: string } | null {
  if (!g.human) return null;
  const S = TRUEWATCH.says, worth = (r: Region): number => 2 * r.vp + r.fac + (r.cap ? 8 : 0) + (r.port ? 1 : 0);
  const all = g.regions.filter((r) => r.ctrl === g.human && nats.some((n) => g.flags[`ts:${n}:${r.id}`]) && fieldAt(g, r) < TRUEWATCH.thin).sort((a, b) => worth(b) - worth(a) || a.id - b.id);
  if (!all.length) return null;
  const bare = all.filter((r) => fieldAt(g, r) < 0.05), thin = all.filter((r) => !bare.includes(r));
  const named = (rs: Region[]): string => allOf([...rs.slice(0, TRUEWATCH.keep).map((r) => placeName(r.name)), ...(rs.length > TRUEWATCH.keep ? [`${rs.length - TRUEWATCH.keep} more`] : [])]);
  const who = nats.length > 1 ? S.truceTheir : watchFill(S.truceIts, { Adj: g.nations[nats[0]].adj });
  const says = watchFill(bare.length && thin.length ? S.truceBoth : bare.length ? S.truceBare : S.truceThin, { bare: named(bare), thin: named(thin) });
  return { shores: [...bare, ...thin], line: `${who} ${says}` };
}
