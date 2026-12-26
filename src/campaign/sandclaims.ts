// The claims of a war where nothing is scripted (release 2, 24 December 2026, part of noscript.ts).
//
// Each country has one claim at a time: a province along a border of its own, of a country it is a match for. It is dealt
// from the war's seed and the map as it stands that month, first on the opening day. When the war over it has ended, when
// somebody else has taken the ground, or when a year of peace has passed and its moment never came, the country looks round
// and finds another. So the world does not fall quiet once the first claims are settled, and whom a country turns on
// follows from who holds the ground beside it now. claims.ts presses them by its own rules. No more than 'each' countries
// hold a claim on the same country at one time, and which neighbours get along is the campaign's own: in 'calm' of all
// campaigns two countries press no claim on each other from the first day to the last.
//
// Every number is in data/campaign/sandbox.json, 'claims'. No dice of the war are drawn.

import { claimGuard, moment, readable, type ClaimGuard } from './claims';
import { OPEN, homeReach, quayFor } from './staff';
import { landingPath, landingRisk, seaReading } from './navy';
import { HISTORY } from './history';
import { majorsOf } from './diplomacy';
import { allied, atWar, headline, setWar } from './game';
import { loadGame, saveGame } from './save';
import { SANDBOX, claimKeys, dealtClaim, dealtClaims, mapStrength, matches, noScript, rivalOn, scriptDraw, type DealtClaim } from './noscript';
import { pinQuarrel } from './sandgoals';
import { claimAims } from './parley';
import type { Game, Region } from './types';

const up = (g: Game, nat: string): boolean => { const n = g.nations[nat]; return !!n?.alive && !n.dormant; };
/** The flag that keeps the month the neighbour the seed sends the player was to wake on the first day (claimOnPlayer), while one may still be looked for (sendAgain). */
const SENT = 'ns:onp';

/**
 * Two countries that get along in this campaign: neither presses a claim on the other, whatever comes. The draw is the
 * campaign's, not the month's, so the same pairs do not quarrel in every campaign (the playtester's six wars of 24
 * December 2026: 42 claims in 100 were pressed by a pair seen in three or more of the six, Yemen on Saudi Arabia in all).
 */
export const getAlong = (g: Game, a: string, b: string): boolean => scriptDraw(g, 'terms', ...[a, b].sort()) < SANDBOX.claims.calm;

/** The countries whose ground lies along a country's own, as the map stands: their provinces on the line, and how much of a home border it is. */
function besides(g: Game, nat: string): Map<string, { line: Region[]; home: boolean }> {
  const out = new Map<string, { line: Region[]; home: boolean }>();
  for (const r of g.regions) {
    if (r.owner !== nat || r.ctrl !== nat) continue;
    for (const j of r.nb) {
      const q = g.regions[j], on = q.owner;
      if (on === nat || q.ctrl !== on || !up(g, on)) continue;
      const row = out.get(on) ?? out.set(on, { line: [], home: false }).get(on)!;
      if (!row.line.includes(q)) row.line.push(q);
      if (!r.overseas) row.home = true;
    }
  }
  return out;
}

/**
 * Deals a country its next claim, or none where nobody it is a match for lies beside it. The nearer the other is to its
 * own strength the likelier it is chosen, and a border at home counts for more than one between colonies: a great power
 * looks to its rivals, and a small country to another small one.
 */
export function dealClaim(g: Game, nat: string, nth: number, wakes: number): boolean {
  const k = claimKeys(nat), own = mapStrength(g, nat), rows: [string, Region[], number][] = [];
  // (No more than 'each' countries want something of the same country at one time. The playtester's six wars of 24 December
  // 2026: 51 of 366 first claims were on Britain, whose colonies lie beside the most countries, and she was everybody's mark.)
  const ids = Object.keys(g.nations), wanted = new Map<string, number>();
  for (const x of ids) { const i = g.flags[claimKeys(x).on]; if (x !== nat && i && up(g, x)) wanted.set(ids[i - 1], (wanted.get(ids[i - 1]) ?? 0) + 1); }
  for (const [on, b] of [...besides(g, nat)].sort((x, y) => (x[0] < y[0] ? -1 : 1))) {
    if (allied(g, nat, on) || getAlong(g, nat, on) || !matches(g, nat, on) || (wanted.get(on) ?? 0) >= SANDBOX.claims.each) continue;
    const his = mapStrength(g, on);
    // (A capital is claimed only where it is all that lies along the border.)
    const open = b.line.filter((x) => !x.cap);
    rows.push([on, (open.length ? open : b.line).sort((x, y) => x.id - y.id), (Math.min(own, his) / Math.max(own, his, 1)) * (b.home ? SANDBOX.claims.home : 1)]);
  }
  g.flags[k.nth] = nth;
  g.flags[k.wakes] = wakes;
  // (Whatever it finds now is a claim like any other: a rival's demand was the one before. Nothing where none was.)
  delete g.flags[k.rival];
  delete g.flags[k.dare];
  delete g.flags[k.quay];
  // (Now and then a country wants nothing of anybody, and looks round again a year or so later.)
  if (scriptDraw(g, 'content', nat, nth) < SANDBOX.claims.content) rows.length = 0;
  let left = scriptDraw(g, 'claim', nat, nth) * rows.reduce((t, r) => t + r[2], 0);
  const row = rows.find((r) => (left -= r[2]) < 0);
  if (!row) { delete g.flags[k.at]; delete g.flags[k.on]; return false; }
  g.flags[k.at] = row[1][Math.floor(scriptDraw(g, 'ground', nat, nth) * row[1].length)].id;
  g.flags[k.on] = Object.keys(g.nations).indexOf(row[0]) + 1;
  return true;
}

/** The first claim of every living country, each waking in a month of its own. */
export function dealClaims(g: Game): void {
  const C = SANDBOX.claims;
  // (In an order of the seed's own: who is dealt first finds a country's 'each' places free, and that is not the alphabet's to say.)
  const turn = new Map(Object.keys(g.nations).map((nat) => [nat, scriptDraw(g, 'turn', nat)]));
  for (const nat of Object.keys(g.nations).sort((x, y) => turn.get(x)! - turn.get(y)! || (x < y ? -1 : 1))) if (up(g, nat)) dealClaim(g, nat, 0, g.turn + C.first + Math.floor(scriptDraw(g, 'wakes', nat, 0) * C.wait));
}

/**
 * (A rival's demand.) The corps of a rival's landing force that stand at a harbour: those its staff would put in the
 * ships there (ai.ts crossSea), which are no command that holds its place, and no fortress troops or engineers.
 */
const atQuay = (g: Game, x: string, quay: Region): number => quay.units.filter((u) => u.nat === x && !u.dead && !u.hold && !u.airborne && u.kind !== 'fort' && u.kind !== 'eng' && u.str >= 0.7).length;

/**
 * (A rival's demand, noscript.ts rivalOn.) Of some harbours of the player's, those a great power's admirals would sail
 * for as things stand today, each with the harbour at home its staff would gather the landing force at. Asked of a copy
 * of the game with the two at war (as turn.ts gateQuestion reads its price off a copy with the gate the other way;
 * nothing changes in g): from the harbour its staff would pick for that shore (staff.ts quayFor), a way of no more than
 * a landing's range that its ships may pass at war with no sea of it closed to them, and a crossing no riskier than its
 * staff's own limit for a landing (open.json descent.risk; navy.ts landingRisk: his fleets and aircraft where they are
 * today, and his ships in harbour beside the way, which would come out against it).
 * (The seats of 24 December 2026. Japan demanded Ketchikan of America, declared war and never sailed in a year: the
 * Pacific fleet's base lies on that sea, and its staff reckoned three crossings in four caught. Italy demanded the Black
 * Sea coast of the Soviet Union: the Turkish straits are shut to a country at war.)
 */
function crossings(g: Game, x: string, me: string, shores: Region[]): Map<number, Region> {
  const out = new Map<number, Region>();
  const near = homeReach(g, x, shores);
  if (!near.length) return out;
  const w = loadGame(saveGame(g));
  if (!w) return out;
  setWar(w, x, me);
  const most = OPEN.descent.risk;
  seaReading(w, () => {
    for (const r of near) {
      const to = w.regions[r.id], quay = quayFor(w, x, [to]);
      const way = quay ? landingPath(w, x, quay, to, false) : null;
      if (quay && way && landingRisk(w, x, way, to) <= most) out.set(r.id, g.regions[quay.id]);
    }
  });
  return out;
}

/**
 * (A rival's demand.) The month's reading of every demand on the player that would come by ship and has not sailed:
 * whether its admirals dare the crossing as things stand at this opening, and from which harbour (`crossings`), kept
 * under the claim (claimKeys dare, quay) for claims.ts moment, its own staff and his screens until the next. Its staff
 * brings a landing's force to that harbour in the months of its notice (noscript.ts rivalMuster); once the notice has run,
 * the demand waits in any month that force does not stand there. A rival at war with somebody else marches on nobody,
 * and is not asked. So ships and aircraft he sends to cover the ground hold it off as troops on it do.
 * (The seats of 24 December 2026: a Japan that had lost its northern corps in an earlier war declared for Cordova with
 * nobody at Kushiro to send, and stood at war for four months without a ship leaving harbour.)
 */
function rivalDares(g: Game, me: string): void {
  if (!rivalOn(g)) return;
  for (const c of dealtClaims(g)) {
    if (c.on !== me || !c.rival || !c.lift || g.flags[`amb:go:${c.id}`] !== undefined || !up(g, c.nat) || g.nations[c.nat].atWar.length) continue;
    const at = g.byName[c.name], k = claimKeys(c.nat);
    const quay = at ? crossings(g, c.nat, me, [at]).get(at.id) : undefined;
    if (!quay) { delete g.flags[k.dare]; delete g.flags[k.quay]; continue; }
    const warned = g.flags[`amb:${c.id}`], bare = atQuay(g, c.nat, quay) < OPEN.descent.force;
    g.flags[k.quay] = quay.id + 1;
    // (A demand that has rested for want of that force is not made again while none stands there: its staff gathers
    // one only in the months of a notice, and it would warn him every half year of a landing it cannot mount.)
    g.flags[k.dare] = bare && (warned !== undefined ? g.turn - warned >= HISTORY.claims.notice : g.flags[k.dare] === 2) ? 2 : 1;
  }
}

/**
 * (A rival's demand, noscript.ts rivalOn.) The far ground of the player's that each other great power could go for:
 * ground of his overseas, or, where he has none in any of their reach, a province 'far' marches or more from his capital
 * over his own ground; never his capital. A great power reaches it by land where it lies on its own border. One with no
 * border on him anywhere reaches it by sea, where its ships carry 'lift' corps a month and the ground has a harbour
 * its admirals would sail for from its home ports (`crossings`: what its own staff could land on, and no more). Only
 * those at peace and not allied to him: a claimant marches from peace. Sorted, so the seed's draw is the map's.
 */
export function rivalGround(g: Game, me: string): Map<string, { land: Region[]; sea: Region[] }> {
  const R = SANDBOX.rival, out = new Map<string, { land: Region[]; sea: Region[] }>();
  const cap = g.nations[me].capital, dist = new Map<number, number>([[cap, 0]]);
  for (let edge = [cap]; edge.length;) {
    const next: number[] = [];
    for (const i of edge) for (const j of g.regions[i]?.nb ?? []) { const q = g.regions[j]; if (q.owner === me && q.ctrl === me && !dist.has(j)) { dist.set(j, dist.get(i)! + 1); next.push(j); } }
    edge = next;
  }
  const mine = g.regions.filter((r) => r.owner === me && r.ctrl === me && !r.cap && (r.overseas || (dist.get(r.id) ?? 999) >= R.far));
  for (const x of majorsOf(g).slice().sort()) {
    if (x === me || !up(g, x) || g.nations[x].atWar.length || allied(g, x, me)) continue;
    const beside = besides(g, x).get(me);
    const land = beside ? mine.filter((r) => beside.line.includes(r)) : [];
    // (A staff in touch with him by land does not take ship against him: staff.ts seaFoe.)
    const harbours = !beside && (g.nations[x].sealift ?? 0) >= R.lift ? mine.filter((r) => r.port) : [];
    const dared = harbours.length ? crossings(g, x, me, harbours) : null;
    const sea = dared ? harbours.filter((r) => dared.has(r.id)) : [];
    if (land.length || sea.length) out.set(x, { land, sea });
  }
  // (Islands and colonies before the mainland: where any of it is in reach, nobody asks a great power for a province of its home.)
  if ([...out.values()].some((v) => [...v.land, ...v.sea].some((r) => r.overseas))) {
    for (const [x, v] of [...out]) { v.land = v.land.filter((r) => r.overseas); v.sea = v.sea.filter((r) => r.overseas); if (!v.land.length && !v.sea.length) out.delete(x); }
  }
  return out;
}

/**
 * A neighbour for the player's own country (sandbox.json claims.player). In 'share' of all campaigns, by the seed, one
 * country beside him that is a match for him, and no more than 1/'even' times his strength, holds its first claim on his
 * ground and wakes between the months 'from' and 'to'. No great power is sent to a country that is not one: by the
 * level deal America's army is no more than twice Canada's on the first day, and Canada was gone in eight months all
 * the same. Chosen first among those whose moment would have come as the armies stand on the first day, a frontier thinly
 * held, and among them one that was dealt a claim on him already before one whose claim has to be turned his way. No
 * capital is asked for (Poland's claim on Lithuania's one province was the whole country, gone in its first month). He is
 * warned before it marches, and what it weighs is the troops he keeps on that border (claims.ts). With 'share' 0 nothing
 * is done here and who looks his way is left to the claims as they fell. Nothing for a player the first day deals a war.
 * (The playtester's 57 first years in small countries' seats, 24 December 2026: 48 at peace all year.)
 * Nobody at war with somebody else is sent, though it holds a claim on him already: a claimant marches from peace only
 * (the playtester's Iran of that day: Turkey, dealt a war with France on the first day, was the one chosen, and no demand
 * came all year). 'again' is the month's second look (sendAgain): the month the first one was to wake is kept if it is
 * still ahead, and no country is turned his way that has begun to press what it holds.
 * (A rival's demand, its own switch, noscript.ts rivalOn: where he plays a great power and nobody fits, another great
 * power is sent in the same way, for far ground of his: rivalGround. By the level deal America and the Soviet Union are
 * worth 49 and 68 on the map where the other five are worth 19 to 30, and in ten first years in their seats no demand came.)
 */
export function claimOnPlayer(g: Game, me: string, again = false): void {
  const P = SANDBOX.claims.player, ids = Object.keys(g.nations);
  if (!(P.share > 0) || !up(g, me) || g.nations[me].atWar.length || scriptDraw(g, 'onplayer') >= P.share) return;
  const first = again ? g.flags[SENT] : g.turn + P.from - 1 + Math.floor(scriptDraw(g, 'onplayer', 'wakes') * (P.to - P.from + 1));
  if (first === undefined) return;
  const wakes = again ? Math.max(first, g.turn + 1) : first;
  // (The month his neighbour wakes: kept so that the month's second look knows one was to come, and when.)
  g.flags[SENT] = first;
  const own = mapStrength(g, me), rows: { claim: DealtClaim; held: boolean; weight: number }[] = [], great = majorsOf(g);
  for (const x of ids.slice().sort()) {
    if (x === me || !up(g, x) || mapStrength(g, x) * P.even > own || (great.includes(x) && !great.includes(me)) || g.nations[x].atWar.length) continue;
    const c = dealtClaim(g, x);
    if (c?.on === me) { if (!g.byName[c.name]?.cap) rows.push({ claim: c, held: true, weight: 1 }); continue; }
    // (At the month's second look: one that has made its claim on somebody else known keeps it.)
    if (again && c && ['', 'ask:', 'go:'].some((f) => g.flags[`amb:${f}${c.id}`] !== undefined)) continue;
    if (allied(g, x, me) || !matches(g, x, me)) continue;
    const b = besides(g, x).get(me);
    if (!b) continue;
    const his = mapStrength(g, x), line = b.line.filter((r) => !r.cap).sort((p, q) => p.id - q.id);
    if (!line.length) continue;
    const at = line[Math.floor(scriptDraw(g, 'onplayer', 'ground', x) * line.length)];
    rows.push({ claim: { id: `ns-${x}-${me}-${g.flags[claimKeys(x).nth] ?? 0}`, nat: x, on: me, ground: [at.name], name: at.name, why: '', wakes }, held: false, weight: (Math.min(own, his) / Math.max(own, his, 1)) * (b.home ? SANDBOX.claims.home : 1) });
  }
  // (A rival's demand: for a great power that nobody beside it is a match for.)
  const ways = new Map<string, number>();
  if (rivalOn(g) && !rows.length && great.includes(me)) {
    for (const [x, v] of rivalGround(g, me)) {
      const c = dealtClaim(g, x);
      if (c?.on === me || (again && c && ['', 'ask:', 'go:'].some((f) => g.flags[`amb:${f}${c.id}`] !== undefined))) continue;
      const all = [...v.land, ...v.sea].sort((p, q) => p.id - q.id), at = all[Math.floor(scriptDraw(g, 'onplayer', 'ground', x) * all.length)], his = mapStrength(g, x);
      const way = v.land.includes(at) ? 1 : 2;
      ways.set(x, way);
      rows.push({ claim: { id: `ns-${x}-${me}-${g.flags[claimKeys(x).nth] ?? 0}`, nat: x, on: me, ground: [at.name], name: at.name, why: '', wakes, rival: true, ...(way === 2 ? { lift: SANDBOX.rival.lift } : {}) }, held: false, weight: Math.min(own, his) / Math.max(own, his, 1) });
    }
  }
  const today = (c: DealtClaim): DealtClaim => ({ ...c, wakes: 0 });
  const ready = rows.filter((r) => moment(g, today(r.claim)) !== null), pool = ready.length ? ready : rows;
  const held = pool.filter((r) => r.held).sort((x, y) => x.claim.wakes - y.claim.wakes || (x.claim.nat < y.claim.nat ? -1 : 1))[0];
  if (held) { g.flags[claimKeys(held.claim.nat).wakes] = Math.min(held.claim.wakes, wakes); return; }
  let left = scriptDraw(g, 'onplayer', 'who') * pool.reduce((t, r) => t + r.weight, 0);
  const row = pool.find((r) => (left -= r.weight) < 0);
  if (!row) return;
  const k = claimKeys(row.claim.nat);
  g.flags[k.at] = g.byName[row.claim.name].id;
  g.flags[k.on] = ids.indexOf(me) + 1;
  g.flags[k.nth] = g.flags[k.nth] ?? 0;
  g.flags[k.wakes] = wakes;
  if (ways.has(row.claim.nat)) { g.flags[k.rival] = ways.get(row.claim.nat)!; if (ways.get(row.claim.nat) === 2) g.flags[k.dare] = 1; }
}

/**
 * The month's second look for the player's neighbour, in the months up to 'to': where the seed sends him one, and nobody
 * who could still make a demand this year holds a claim on his ground (the one chosen has gone to war with somebody
 * else, has fallen, or its claim came to nothing), another is looked for as on the first day. Over for good once a
 * demand has been shown him, pressed or fought for, once he is at war, or once the months have passed.
 * (The playtester's 57 first years of 24 December 2026: Portugal, chosen for the Netherlands, went to war with Italy in
 * month 4, and Australia's claim beside it slept until month 23.)
 */
function sendAgain(g: Game, me: string): void {
  const P = SANDBOX.claims.player;
  if (g.flags[SENT] === undefined) return;
  const mine = dealtClaims(g).filter((c) => c.on === me);
  if (!up(g, me) || g.nations[me].atWar.length || g.turn >= P.to || g.flags['ns:onme'] !== undefined
    || mine.some((c) => ['', 'ask:', 'go:'].some((f) => g.flags[`amb:${f}${c.id}`] !== undefined))) { delete g.flags[SENT]; return; }
  const own = mapStrength(g, me), great = majorsOf(g);
  const comes = (c: DealtClaim): boolean => up(g, c.nat) && !g.nations[c.nat].atWar.length && c.wakes <= P.to && !g.byName[c.name]?.cap
    && mapStrength(g, c.nat) * P.even <= own && !(great.includes(c.nat) && !great.includes(me)) && !allied(g, c.nat, me) && (!!c.rival || matches(g, c.nat, me));
  if (!mine.some(comes)) claimOnPlayer(g, me, true);
}

/** The month's reading of every claim: one that is settled or has come to nothing is put away, and its country finds another. */
export function renewClaims(g: Game): void {
  const C = SANDBOX.claims;
  if (g.human) { pinQuarrel(g, g.human); sendAgain(g, g.human); rivalDares(g, g.human); }
  for (const nat of Object.keys(g.nations).sort()) {
    const n = g.nations[nat], k = claimKeys(nat), nth = g.flags[k.nth];
    // (The player's country has the ground its goals name, and nobody presses a claim for it.)
    if (!up(g, nat) || n.atWar.length || (nat === g.human && nth !== undefined)) continue;
    const c = dealtClaim(g, nat);
    if (c) {
      const r = g.regions[g.flags[k.at]], went = g.flags[`amb:go:${c.id}`];
      const over = !!went || r.owner !== c.on || r.ctrl !== c.on || !up(g, c.on) || allied(g, nat, c.on) || atWar(g, nat, c.on);
      if (!over && (g.flags[`amb:${c.id}`] || g.turn - c.wakes < C.stale)) continue;
      // (A demand the player was shown and that came to nothing is told him as it is put away. claims.ts asks.)
      if (c.on === g.human && !over && g.flags[`amb:ask:${c.id}`] !== undefined) headline(g, 'event', `${n.name} lets its demand for ${c.name} drop.`, nat);
      for (const x of ['', 'last:', 'go:', 'done:', 'held:', 'ask:', 'x:']) delete g.flags[`amb:${x}${c.id}`];
      dealClaim(g, nat, (nth ?? 0) + 1, g.turn + (over ? C.rest + Math.floor(scriptDraw(g, 'wakes', nat, (nth ?? 0) + 1) * C.wait) : 0));
    } else if (nth === undefined || g.turn - g.flags[k.wakes] >= C.stale) dealClaim(g, nat, (nth ?? -1) + 1, g.turn + (nth === undefined ? C.first + Math.floor(scriptDraw(g, 'wakes', nat, 0) * C.wait) : 0));
  }
}

/**
 * A neighbour's demand for ground of the player's as his screens read it: 'held' while the frontier is too well held for
 * it to press (he has been told of it), 'pressing' while its moment has come and it may march ('why' is its reason),
 * 'eased' while it presses still but its moment has passed, and lets the demand rest if that lasts: it no longer has
 * the odds, or it has gone to war with somebody else ('busy' names them) and marches from peace only.
 */
export interface DemandView {
  id: string; nat: string; ground: string; region: number;
  state: 'held' | 'pressing' | 'eased';
  /** Why it thinks its moment has come (claims.ts moment), while it presses. */
  why: string | null;
  /** The claimant's own enemies, where it is at war. */
  busy: string[];
  /** The first month it may march (pressing), and the months until the demand rests (eased). */
  from: number; rests: number;
  /** What would hold it off (claims.ts claimGuard): by the odds on a front, or by the troops on ground no front reaches. */
  guard: ClaimGuard | null;
  /** A rival's demand (noscript.ts rivalOn): another great power's, 'sea' where it comes by ship. Absent for a neighbour's. */
  rival?: 'land' | 'sea';
  /** Such a demand by sea in a month it would not sail, whatever stands on the ground: 'sea' where its admirals would not risk the crossing, so his ships and aircraft hold it off; 'men' where its notice has run and its landing force does not stand at its harbour. */
  shy?: 'sea' | 'men';
}

const DEMAND = new WeakMap<Game, { key: string; view: DemandView | null }>();

/**
 * The demand that stands on the player's ground where nothing is scripted, or null: the one being pressed before one
 * that only stands. One at a time is pressed (claims.ts anotherOnPlayer). Read again only when the month, the watch or
 * either army has changed, for the list on his screen asks at every picture.
 */
export function demandOnPlayer(g: Game): DemandView | null {
  const me = g.human;
  if (!me || !noScript(g)) return null;
  const mine = dealtClaims(g).filter((c) => c.on === me && g.flags[`amb:go:${c.id}`] === undefined && (g.flags[`amb:${c.id}`] !== undefined || g.flags[`amb:ask:${c.id}`] !== undefined));
  if (!mine.length) return null;
  const c = mine.find((x) => g.flags[`amb:${x.id}`] !== undefined) ?? mine[0];
  let sum = 0;
  for (const u of g.corps) if (!u.dead && (u.nat === me || u.nat === c.nat)) sum = (sum * 31 + u.reg * 7 + Math.round(u.divs * u.str * u.org * 100)) | 0;
  const key = `${g.turn}|${c.id}|${g.flags[`amb:${c.id}`] ?? ''}|${g.flags[`watch:${me}`] ?? 0}|${g.nations[me].atWar.join()}|${g.nations[c.nat].atWar.join()}|${c.shy ?? ''}|${sum}`;
  const old = DEMAND.get(g);
  if (old?.key === key) return old.view;
  let view: DemandView | null = null;
  if (readable(g, c)) {
    const C = HISTORY.claims, warned = g.flags[`amb:${c.id}`], guard = claimGuard(g, c), at = g.byName[c.name];
    const why = warned === undefined ? null : moment(g, c), busy = g.nations[c.nat].atWar.filter((e) => g.nations[e]?.alive);
    const state: DemandView['state'] = warned === undefined ? 'held' : why === null ? 'eased' : 'pressing';
    // (A demand he was only shown stands on his screens while it is the frontier that holds it off, and nothing else.)
    if (state !== 'held' || (!busy.length && (!guard?.more || c.shy))) view = { id: c.id, nat: c.nat, ground: c.name, region: at ? at.id : -1, state, why, busy, from: (warned ?? g.turn) + C.notice, rests: Math.max(1, C.lapse - (g.turn - (g.flags[`amb:last:${c.id}`] ?? warned ?? g.turn))), guard, ...(c.rival ? { rival: c.lift ? 'sea' as const : 'land' as const } : {}), ...(c.shy ? { shy: c.shy } : {}) };
  }
  DEMAND.set(g, { key, view });
  return view;
}

const COMING = new WeakMap<Game, { key: string; view: DemandView | null }>();

/**
 * (A rival's demand, noscript.ts rivalOn.) The demand a rival has gone to war with the player for and not yet taken, as
 * his list reads it in those months: it sails or marches for that ground and nothing else of his (parley.ts claimAims),
 * and what his staff reckons would still hold it (claims.ts claimGuard, as before the war). Null once it holds the
 * ground, once it fights the war in full, and with that rule's switch off.
 * (Played by hand on 24 December 2026: Japan declared war on America for Attu in February 1940 and landed in March. In
 * the month between, the one in which a division sent there still stopped the landing, his list said nothing of Attu.)
 */
export function rivalComing(g: Game): DemandView | null {
  const me = g.human;
  if (!me || !rivalOn(g) || !g.nations[me]?.atWar.length) return null;
  const c = dealtClaims(g).find((x) => x.on === me && x.rival && g.flags[`amb:go:${x.id}`] !== undefined && g.flags[`amb:done:${x.id}`] === undefined && atWar(g, me, x.nat));
  if (!c) return null;
  let sum = 0;
  for (const u of g.corps) if (!u.dead && (u.nat === me || u.nat === c.nat)) sum = (sum * 31 + u.reg * 7 + Math.round(u.divs * u.str * u.org * 100)) | 0;
  const at = g.byName[c.name], key = `${g.turn}|${c.id}|${at?.ctrl ?? ''}|${g.nations[me].atWar.join()}|${g.nations[c.nat].atWar.join()}|${sum}`;
  const old = COMING.get(g);
  if (old?.key === key) return old.view;
  const aims = claimAims(g, c.nat);
  const view: DemandView | null = aims && aims.length
    ? { id: c.id, nat: c.nat, ground: c.name, region: at ? at.id : -1, state: 'pressing', why: null, busy: [], from: g.turn, rests: 0, guard: claimGuard(g, c), rival: c.lift ? 'sea' : 'land' }
    : null;
  COMING.set(g, { key, view });
  return view;
}
