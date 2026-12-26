// The way to an enemy overseas (release 2, behind g.flags.wayover; the find, the switch and the numbers: wayoverrule.ts).
//
//   waysOver    for each great enemy his army cannot march to: the crossing his staff would take to get at it. The beach is
//               a shore joined by land to that enemy's capital (or, where no harbour of his side has one in reach, a harbour
//               of the enemy's from which one is: the next step toward it); the quay is the harbour of his side from which
//               the crossing is safest and at which a landing force stands soonest. With it: who would go and by when, what
//               is seen on the beach, the chance his staff gives the landing, and what still bars the way.
//   takeWay     the one press: the crossing is named as his plan (navy.ts planCrossing: his admirals, his air staff and his
//               yards work for it where he has handed them those desks), and the corps are ordered to the quay, each by
//               the order a click on the map gives (marches.ts).
//   wayNow      the first of them in a few words, for the chief's list and the page's other halves.
//
// It reads the war and what his map shows: a beach he cannot see is named as that and never judged. It lands nobody: the
// landing is always his own order. The player's own; no computer country asks anything here, and with the switch off
// nothing is read.
import { skyKept, skyReadingKept, skyReach } from './air';
import { ashoreSays, type Told } from './ashore';
import { byHand } from './depth';
import { majorsOf } from './diplomacy';
import { allied, assess, atWar, fights, hostileUnits, placeName, roomForAll } from './game';
import { sightOf } from './intel';
import { islandOf } from './islands';
import { whatIf } from './look';
import { farGround, marchMonths, marchOf, marchState, orderMarch, orderSeaMarch } from './marches';
import { NAVY, armyReach, foeShores, landingOpts, lookAcross, planCrossing, plannedCrossing, seaKept, seaPath, seaReadingKept, wayWeights } from './navy';
import { harbourShut } from './neutralports';
import { boundBy } from './promised';
import { reservesOf } from './reserves';
import { inWords } from './rifles';
import { seaMarches } from './seamarch';
import { humanUp, onEve, outlookOf } from './turn';
import type { Corps, Game, Region } from './types';
import { WAYOVER, wayOverOn } from './wayoverrule';

/** One corps of the force: how it comes to the quay, and in how many months it stands there (0: it stands there now). */
export interface WayCorps { c: Corps; by: 'there' | 'road' | 'sea'; months: number }

export interface WayOver {
  /** The enemy it leads to, and whether the beach is joined by land to his capital ('home') or is a harbour from which such a shore is in reach ('step'). */
  foe: string; kind: 'home' | 'step';
  quay: number; beach: number; path: number[];
  /** Marches from the beach to his capital by land ('home'), or seas from it to the nearest such shore ('step'). */
  hops: number;
  /** What bars the crossing today, and the game's own sentence for it; null: it is open. */
  barred: 'lift' | 'sea' | 'sky' | null; bar: string | null;
  /** The share of the men caught at sea, as things stand. */
  risk: number;
  /** Whether he can see the beach; the enemy corps seen there and their weight in divisions. */
  seen: boolean; foes: number; weight: number;
  /** The chance his staff gives the landing with this force once the crossing has taken its share; null where he cannot see the beach. 1 where nobody is seen. */
  chance: number | null;
  /** Three months on, as the landing card has it; null where it was not reckoned. */
  after: 'holds' | 'even' | 'lost' | null;
  /** Who would go, the soonest first, and the months until all of them stand on the quay (as the month opened: `standing` reads the map). */
  force: WayCorps[]; months: number;
  /** Corps his ships carry in a month. */
  lift: number;
  /** This crossing is the one he has named as his plan. */
  planned: boolean;
  /** His surface fleets together outweigh what he reckons of the enemy on the way as his admirals ask before they clear it (WAYOVER.cover.odds). */
  clear: boolean;
  /** His staff would take it: the sea does not take too many (WAYOVER.risk) or his fleets could clear it, and where the beach is seen the landing has a fair chance and is not expected to be thrown back into the sea. */
  fair: boolean;
}

const strength = (c: Corps): number => c.divs * c.str;
const kept = new WeakMap<Game, { mark: string; ways: WayOver[] }>();

/**
 * What the answer turns on. It is his staff's advice for the month: worked out once as the month opens and again when a
 * war begins or ends, a battle is fought, a report comes in, a corps is raised or lost, or he names or drops a plan. A
 * march he orders by hand does not ask for it again (who stands on the quay is read from the map each time: `standing`).
 */
function markOf(g: Game, me: string, told: Told[]): string {
  let n = 0;
  for (const c of g.corps) if (!c.dead && c.nat === me) n++;
  let held = 7;
  for (const r of g.regions) held = (Math.imul(held, 31) + r.ctrl.charCodeAt(0) + (r.ctrl.charCodeAt(1) || 0) * 7) | 0;
  return [g.turn, n, held, g.reports.length, g.nations[me].atWar.join(), g.nations[me].sealift, Object.keys(g.flags).length, g.flags[`st:aim:${me}`] ?? 0, g.flags[`st:quay:${me}`] ?? 0, told.length].join('|');
}

/** The enemies with a capital that his army cannot march to, the great powers first, then those that hold most. */
function farFoes(g: Game, me: string): string[] {
  const byLand = armyReach(g, me), great = new Set(majorsOf(g));
  const held = (x: string): number => g.regions.reduce((n, r) => n + (r.ctrl === x ? 1 : 0), 0);
  return g.nations[me].atWar
    .filter((x) => g.nations[x]?.alive && g.nations[x].capital >= 0 && g.regions[g.nations[x].capital].ctrl === x && !byLand[g.nations[x].capital])
    .sort((a, b) => Number(great.has(b)) - Number(great.has(a)) || held(b) - held(a) || (a < b ? -1 : 1));
}

/** Marches by land from an enemy's capital over ground his enemies hold, for every province so joined to it. */
function joinedTo(g: Game, me: string, foe: string): Map<number, number> {
  const out = new Map<number, number>([[g.nations[foe].capital, 0]]), q = [g.nations[foe].capital];
  for (const id of q) for (const j of g.regions[id].nb) if (!out.has(j) && atWar(g, me, g.regions[j].ctrl)) { out.set(j, out.get(id)! + 1); q.push(j); }
  return out;
}

/**
 * The ways over, the one he has named first, then the greatest enemy's: at most one for each enemy, and two in all. Empty
 * with the switch off, outside the grand campaign, at peace, when it is not his month, and where his army can march to
 * every enemy that has a capital. `told`: the reports he has not checked, as his landing card counts them.
 */
export function waysOver(g: Game, told: Told[] = []): WayOver[] {
  const me = g.human;
  if (!me || !wayOverOn(g) || g.flags.open !== 1 || !g.nations[me]?.alive || !g.nations[me].atWar.length || !humanUp(g) || onEve(g)) return [];
  const mark = markOf(g, me, told), had = kept.get(g);
  if (had?.mark === mark) return had.ways;
  // (Nothing moves while it reads: the seas and the air over each shore are reckoned once.)
  const ways = seaReadingKept(g, seaKept(), () => skyReadingKept(g, skyKept(), () => read(g, me, told)));
  kept.set(g, { mark, ways });
  return ways;
}

function read(g: Game, me: string, told: Told[]): WayOver[] {
  const foes = farFoes(g, me);
  if (!foes.length) return [];
  const plan = plannedCrossing(g, me), sight = sightOf(g, me), reach = skyReach(g, me), shores = foeShores(g, me), lift = g.nations[me].sealift;
  // Who could go: the corps no road leads from to a front, those that stand on the quay of his plan, and, where no enemy
  // stands beside any ground his corps could march to, every corps that waits in the rear.
  const sworn = boundBy(g), spare = new Set<Corps>(), res = reservesOf(g, sight);
  for (const s of res?.stays ?? []) if (s.why === 'sea' || s.why === 'cut' || s.why === 'plan') for (const c of s.corps) spare.add(c);
  if (res?.eve) for (const c of res.waiting) spare.add(c);
  // (A guard post or the leftovers of a beaten corps are no landing force: WAYOVER.corps.)
  const fit = (c: Corps): boolean => !c.dead && c.nat === me && fights(c) && c.kind !== 'fort' && c.town === undefined && c.joint === undefined && !c.airborne && !sworn.has(c.id) && strength(c) >= WAYOVER.corps;
  const pool = [...spare].filter(fit);
  // (Those an order has already sent to a harbour count for that harbour: the force he has set going is the force.)
  const bound = new Map<number, WayCorps[]>();
  for (const c of g.corps) {
    if (!fit(c)) continue;
    const to = marchOf(g, c);
    if (to < 0 || !g.regions[to]?.port) continue;
    const list = bound.get(to) ?? [];
    list.push({ c, by: 'road', months: Math.max(1, marchState(g, c)?.months ?? 1) });
    bound.set(to, list);
  }
  if (!pool.length && !bound.size) return [];
  // (The strongest few are looked at: a landing force is WAYOVER.force corps.)
  pool.sort((a, b) => strength(b) - strength(a) || a.id - b.id);
  // (And from a few places: the ways over the water are read once for each.)
  const places = new Set<number>();
  for (let i = 0; i < pool.length; i++) {
    if (places.size >= WAYOVER.places && !places.has(pool[i].reg)) { pool.splice(i--, 1); continue; }
    places.add(pool[i].reg);
  }
  pool.length = Math.min(pool.length, WAYOVER.force * 3);
  // (One look at the map for corps of one kind in one place: where it can be, and in how many months. The ways over the
  // water are read once for each place, for the first corps found there: a corps of another kind may take a month more or
  // less to its harbour, and the order itself says the true count.)
  type Reach = Map<number, { by: 'road' | 'sea'; months: number }>;
  const looks = new Map<string, Reach>(), sails = new Map<string, Map<number, number>>();
  const reachOf = (c: Corps): Reach => {
    const key = `${c.reg}|${c.kind}|${c.ap}|${c.apMax}`;
    let l = looks.get(key);
    if (!l) {
      l = new Map();
      const ground = farGround(g, c);
      for (const [id, w] of ground) if (id !== c.reg) l.set(id, { by: 'road', months: w.cost <= Math.max(0, c.ap) ? 1 : marchMonths(c, w.cost) });
      if (lift > 0) {
        const at = `${c.reg}|${c.ap > 0}`;
        let over = sails.get(at);
        if (!over) sails.set(at, over = seaMarches(g, c, ground));
        for (const [id, n] of over) if (!l.has(id)) l.set(id, { by: 'sea', months: n });
      }
      looks.set(key, l);
    }
    return l;
  };
  /** The force for a quay: those there, then the soonest, the strongest first among equals, while the harbour has room. */
  const forceAt = (q: Region): WayCorps[] => {
    const all: WayCorps[] = [...(bound.get(q.id) ?? [])], sent = all.length;
    for (const c of pool) {
      if (c.reg === q.id) all.push({ c, by: 'there', months: 0 });
      else if (marchOf(g, c) >= 0) continue;
      else { const w = reachOf(c).get(q.id); if (w && w.months <= WAYOVER.gather) all.push({ c, ...w }); }
    }
    // (Those there, then those on their way, then the soonest of the others, the strongest first among equals.)
    const rank = (w: WayCorps, i: number): number => (w.by === 'there' ? 0 : i < sent ? 1 : 2);
    const order = all.map((w, i) => ({ w, k: rank(w, i) })).sort((a, b) => a.k - b.k || a.w.months - b.w.months || strength(b.w.c) - strength(a.w.c) || a.w.c.id - b.w.c.id);
    all.length = 0;
    for (const x of order) all.push(x.w);
    const out: WayCorps[] = [], others = q.units.filter((u) => !u.dead && !pool.includes(u));
    let bySea = 0;
    for (const w of all) {
      if (out.length >= WAYOVER.force) break;
      if (w.by !== 'there' && !roomForAll(g, q, [...others.filter((u) => allied(g, u.nat, me)), ...out.map((x) => x.c), w.c])) continue;
      // (His ships carry so many corps a month: those past that sail a month later.)
      out.push(w.by === 'sea' ? { ...w, months: Math.max(w.months, Math.ceil(++bySea / Math.max(1, lift))) } : w);
    }
    return out;
  };
  // The harbours of his side, one for each stretch of water: the one at which a force stands soonest, his own before an ally's.
  const quays = new Map<string, { q: Region; force: WayCorps[]; months: number }>();
  for (const r of g.regions) {
    if (!r.port || !r.seas.length || !allied(g, me, r.ctrl) || harbourShut(g, me, r) || hostileUnits(g, r, me).length) continue;
    const force = forceAt(r);
    if (!force.length) continue;
    const months = force.length >= WAYOVER.force ? Math.max(...force.map((w) => w.months)) : WAYOVER.gather + 1 + (WAYOVER.force - force.length);
    const k = r.seas.join(), had = quays.get(k);
    // (The harbour of his plan stands for its stretch of water, whoever could gather sooner elsewhere.)
    if (!had || r.id === plan?.from.id || (had.q.id !== plan?.from.id && (months < had.months || (months === had.months && Number(r.ctrl === me) > Number(had.q.ctrl === me))))) quays.set(k, { q: r, force, months });
  }
  if (!quays.size) return [];
  const out: WayOver[] = [];
  for (const foe of foes) {
    if (out.length >= 2) break;
    const land = joinedTo(g, me, foe);
    const home = shores.filter((r) => land.has(r.id));
    if (!home.length) continue;
    type Row = { kind: 'home' | 'step'; q: { q: Region; force: WayCorps[]; months: number }; b: Region; hops: number; look: NonNullable<ReturnType<typeof lookAcross>>; s: number };
    const rowsFor = (kind: 'home' | 'step', beaches: { b: Region; hops: number }[]): Row[] => {
      const rows: Row[] = [];
      for (const q of quays.values()) for (const { b, hops } of beaches) {
        const look = lookAcross(g, me, q.q, b, reach);
        if (!look) continue;
        const seen = sight[b.id] > 0, weight = seen ? hostileUnits(g, b, me).reduce((n, u) => n + (fights(u) || u.kind === 'fort' ? strength(u) : 0.2), 0) : 1.5;
        const open = look.barred === null ? 1 : look.barred === 'sky' ? 0.6 : look.barred === 'sea' ? 0.4 : 0.3;
        const s = open * (1 - look.account.risk) ** 2 / (1 + weight / 3) / (1 + 0.1 * hops) / (1 + 0.15 * q.months) * (b.port ? 1.15 : 1) * (islandOf(g, q.q) ? 0.7 : 1) * (q.q.ctrl === me ? 1 : 0.9);
        rows.push({ kind, q, b, hops, look, s });
      }
      return rows;
    };
    let rows = rowsFor('home', home.map((b) => ({ b, hops: land.get(b.id)! })));
    if (!rows.length) {
      // No harbour of his side has such a shore in reach: the enemy's harbours from which one is, the nearest to it first.
      const steps: { b: Region; hops: number }[] = [];
      for (const r of shores) {
        if (!r.port || land.has(r.id)) continue;
        let near = Infinity;
        for (const h of home) { const p = seaPath(g, me, r, h, { max: NAVY.landing.range, surprise: true }); if (p && p.length < near) near = p.length; }
        if (near < Infinity) steps.push({ b: r, hops: near });
      }
      rows = rowsFor('step', steps);
    }
    if (!rows.length) continue;
    rows.sort((a, b) => b.s - a.s || a.b.id - b.b.id || a.q.q.id - b.q.q.id);
    // The few best by the look at the map are weighed as a landing card would weigh them.
    let best: { w: WayOver; s: number } | null = null;
    const named = plan ? rows.find((r) => r.q.q.id === plan.from.id && r.b.id === plan.to.id) ?? null : null;
    for (const r of [...rows.slice(0, 4), ...(named && !rows.slice(0, 4).includes(named) ? [named] : [])]) {
      const w = weigh(g, me, foe, r.kind, r.q.q, r.b, r.hops, r.look, r.q.force, sight[r.b.id] > 0, lift, told);
      const s = r.s * (w.chance ?? 0.6) * (w.after === 'lost' ? 0.15 : w.after === 'even' ? 0.6 : 1) * (w.fair ? 1 : 0.2);
      if (r === named) { w.planned = true; best = { w, s: Infinity }; break; }
      if (!best || s > best.s) best = { w, s };
    }
    if (best) out.push(best.w);
  }
  // (One harbour gathers one force. Where the ways to two enemies start from the same quay they are the same corps on the
  // same ships, and the second is the first again under another name: America of September 1943 was shown THE WAY TO
  // ITALY under THE WAY TO GERMANY, by Friesland and nine marches on to Rome. The way he has named stays, then the
  // greater enemy's.)
  const ways = out.sort((a, b) => Number(b.planned) - Number(a.planned));
  return ways.filter((w, i) => w.planned || !ways.slice(0, i).some((v) => v.quay === w.quay));
}

/** One crossing as his landing card would have it, for a force that is not on the quay yet. */
function weigh(g: Game, me: string, foe: string, kind: 'home' | 'step', q: Region, b: Region, hops: number, look: NonNullable<ReturnType<typeof lookAcross>>, force: WayCorps[], seen: boolean, lift: number, told: Told[]): WayOver {
  // (The corps as they would stand on the quay with their month before them: nothing in the war is moved to ask.)
  const there = force.map((w) => ({ ...w.c, reg: q.id, ap: Math.max(w.c.ap, w.c.apMax ?? 4) }));
  const risk = look.account.risk, held = seen ? hostileUnits(g, b, me) : [];
  const navy = wayWeights(g, me, look.path), clear = navy.own > 0 && navy.own >= WAYOVER.cover.odds * navy.theirs;
  // (Asked of corps that stand elsewhere today, so asked afresh: nothing a look at the war has kept is read for them, look.ts.)
  const [chance, after] = whatIf((): [number | null, WayOver['after']] => {
    let chance: number | null = seen ? 1 : null;
    if (!there.length || !seen) return [chance, null];
    if (held.length) {
      const going = there.map((c) => ({ ...c, str: c.str * (1 - risk) }));
      const o = outlookOf(g, assess(g, going, b, landingOpts(g, there, b)), b, going);
      chance = o.exact ? o.chance : o.guess;
    }
    return [chance, (chance ?? 0) >= WAYOVER.win ? ashoreSays(g, there, b, me, told)?.tone ?? null : null];
  });
  return {
    foe, kind, quay: q.id, beach: b.id, path: look.path, hops, barred: look.barred, bar: look.bar, risk, seen, foes: held.length,
    weight: held.reduce((n, u) => n + strength(u), 0), chance, after, force,
    months: Math.max(0, ...force.map((w) => w.months)), lift, planned: false,
    clear, fair: (risk < WAYOVER.risk || clear) && (chance === null || chance >= WAYOVER.win) && after !== 'lost',
  };
}

/** The first of the ways his staff would take (or the one he has named) in a few words: the harbour, the beach, who goes, the months until they stand there, and what is still wanting. Null where there is none. */
export function wayNow(g: Game, told: Told[] = []): { foe: string; harbour: number; beach: number; corps: Corps[]; months: number; wanting: string[]; planned: boolean } | null {
  const w = waysOver(g, told).find((x) => x.fair || x.planned);
  return w ? { foe: w.foe, harbour: w.quay, beach: w.beach, corps: w.force.map((x) => x.c), months: w.months, wanting: wanting(g, w), planned: w.planned } : null;
}

/** Where the force stands now, read from the map: on the quay, on its way there, and those no order has yet sent. */
export function standing(g: Game, w: WayOver): { there: Corps[]; coming: Corps[]; rest: Corps[] } {
  const there: Corps[] = [], coming: Corps[] = [], rest: Corps[] = [];
  for (const x of w.force) {
    if (x.c.dead) continue;
    (x.c.reg === w.quay ? there : marchOf(g, x.c) === w.quay ? coming : rest).push(x.c);
  }
  return { there, coming, rest };
}

/** What is still wanting before the landing can sail, each as the end of "Still wanting: ...". */
export function wanting(g: Game, w: WayOver): string[] {
  const out: string[] = [], quay = placeName(g.regions[w.quay].name), short = Math.min(WAYOVER.force, w.force.length) - standing(g, w).there.length;
  if (w.barred === 'sky') out.push(`the sky over ${placeName(g.regions[w.beach].name)}, which enemy fighters hold`);
  else if (w.barred === 'sea') out.push('a sea on the way, which the enemy closes to your troopships');
  if (w.lift <= 0) out.push('troopships: you have none');
  if (short > 0) out.push(`${short} more corps on the quay at ${quay}`);
  return out;
}

/** The one press: the crossing named as his plan, and the corps of its force that are not on the quay ordered there. */
export function takeWay(g: Game, quay: number, beach: number, told: Told[] = []): { ok: boolean; note: string; went: number } {
  const me = g.human, w = waysOver(g, told).find((x) => x.quay === quay && x.beach === beach);
  if (!me || !w) return { ok: false, note: 'The war has changed since that way was worked out. Look at the page again.', went: 0 };
  const q = g.regions[quay], b = g.regions[beach];
  if (!planCrossing(g, me, q, b)) return { ok: false, note: `No landing can be planned from ${placeName(q.name)} to ${placeName(b.name)} now.`, went: 0 };
  let went = 0, last = 0, why = '';
  for (const x of w.force) {
    if (x.by === 'there' || marchOf(g, x.c) === quay) continue;
    const did = x.by === 'road' ? orderMarch(g, x.c, quay) : orderSeaMarch(g, x.c, quay);
    if (did.why || (!did.kept && !did.moved)) { why ||= did.why || 'the way is closed'; continue; }
    went++;
    if (did.kept) last = Math.max(last, did.months);
  }
  kept.delete(g);
  const helps = [...(byHand(g, me, 'navy') ? [] : ['your admirals clear the sea for it']), ...(byHand(g, me, 'air') ? [] : ['your air staff fights for the sky over the beach'])];
  const hands = [...(byHand(g, me, 'navy') ? ['put a fleet off the beach'] : []), ...(byHand(g, me, 'air') ? ['win the sky over it'] : [])];
  const who = went ? ` ${went === 1 ? 'One corps goes' : `${inWords(went).charAt(0).toUpperCase()}${inWords(went).slice(1)} corps go`} to ${placeName(q.name)}${last > 0 ? `, ${went === 1 ? 'there' : 'the last there'} in about ${last === 1 ? 'a month' : `${inWords(last)} months`}` : ''}.` : '';
  return {
    ok: true, went,
    note: `The crossing from ${placeName(q.name)} to ${placeName(b.name)} is your plan now.${who}${why && !went ? ` Nobody could be sent: ${why}.` : ''}${helps.length ? ` From next month ${helps.join(', and ')}.` : ''}${hands.length ? ` It is for you to ${hands.join(' and ')}.` : ''} The landing itself stays your own order.`,
  };
}

/** The plan dropped: nothing more is prepared for it. The corps keep the orders they have. */
export function dropWay(g: Game): { ok: boolean; note: string } {
  const me = g.human;
  if (!me || !plannedCrossing(g, me)) return { ok: false, note: 'No crossing is named as your plan.' };
  planCrossing(g, me, null, null);
  kept.delete(g);
  return { ok: true, note: 'The plan is dropped. Your admirals and your air staff go back to their own work; the corps on their way to the quay march on.' };
}
