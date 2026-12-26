/**
 * One order over the sea (release 2; the campaign playtest of 24 December 2026, find 11: "Lyon has no port: troops are
 * shipped from one port to another." So an army marched to Marseille, waited there a month, and was ordered aboard by hand:
 * two orders and a month's wait for every army that Italy, Britain or America sent overseas).
 *
 * A march to friendly ground that no road of his side's leads to is now one order: by road to the nearest harbour of his
 * or an ally's from which his ships could take the corps there, by ship as soon as it stands in that harbour with its
 * whole month before it and a ship is free, and on by road where the place lies inland behind the harbour it lands in.
 *
 * This file only reads the war: it says which harbour, which port, how long, and in what words. The order itself, the
 * months that follow and the way it ends are the kept march's own (marches.ts): friendly ground only, never a landing.
 * It is a player's order: no computer country asks anything here, so no war that nobody plays can move.
 */
import { allied, hasRoom, hostileUnits, placeName, theName } from './game';
import { convoySteps, liftLeft, sailReach, sailRisks, sailsFrom, seaReading, seasBetween, whyNotQuay } from './navy';
import { prizeOut } from './prizes';
import { roadsFor } from './roadsteps';
import type { Corps, Game, Region } from './types';

/** From this share of a force caught at sea the game calls a crossing dangerous (the landing's card, campaign-bridge.ts landingCard, says so from the same figure). */
export const SEA_DANGER = 0.2;
/** The months running a corps on such an order waits in harbour for a ship, before the order ends and it waits for orders. */
export const SEA_WAIT = 2;

type Ground = Map<number, { cost: number; prev: number }>;

/** One order over the sea, as it would go. */
export interface SeaMarch {
  /** The harbour it goes aboard in, the port its ships are bound for, and the port they put in at first (the same, but where that port lies beyond one month's sailing). */
  quay: number; port: number; via: number;
  /** The road to the harbour, the harbour last (empty: it stands there), and the road on from the port to the place (empty: the port is the place). */
  road: number[]; on: number[];
  /** Months from now until it stands in the harbour, until the ships sail, and until it is there: 0 is this month. */
  there: number; sails: number; arrives: number;
  /** The share of the men caught at sea, as things stand (0 to 1). */
  risk: number;
}

const wrecked = (g: Game, r: Region): boolean => prizeOut(g, r, 'harbour') > 0;
/** The corps as it would stand in a harbour with its whole month before it: what every question about a voyage to come is asked of. */
const rested = (c: Corps, reg: number): Corps => ({ ...c, reg, ap: Math.max(c.ap, c.apMax) });
const ofMonth = (c: Corps): number => Math.max(1, c.apMax ?? 4);
const whole = (c: Corps): boolean => c.ap >= Math.min(4, c.apMax);

/** Months from now until a corps has marched so many weeks: 0 where it is there this month. */
const until = (c: Corps, cost: number): number => (cost <= Math.max(0, c.ap) ? 0 : Math.max(1, Math.ceil((cost - Math.max(0, c.ap)) / ofMonth(c))));

/**
 * (The far chart.) A voyage beyond a month's sailing: the ships put in at a port of his side's on the way, the one that
 * lies nearest the port they are bound for (as navy.ts sailLeg sends a corps shipped by hand), and sail on from there,
 * month by month. Null where any of those months has no port to put in at. (Broken on purpose, 26 December 2026: only the
 * first month was looked at. Japan of April 1943 was told to land in Scotland from Oslo, "by ship from Tokyo to Oosthaven
 * and on to Oslo: about 2 months"; five corps sailed for Sumatra, no port lay within a month of it, and there they stood.)
 * `steps`: the seas counted from the port it is bound for, so that one search by sea answers for every port on the way.
 * `via`: the port they put in at first, -1 where that is the one they are bound for. The answer is the same for every port
 * on the same seas that takes the corps: from wherever one of them can be reached in a month, all of them can.
 */
function longVoyage(g: Game, c: Corps, from: Region, to: Region, steps: Int16Array, directFrom: (q: Region) => readonly Region[]): { months: number; via: number; risk: number } | null {
  let least = off(steps, from), at = from, via = -1, months = 0, safe = 1;
  if (!least) return null;
  while (at !== to) {
    let on: Region | null = null;
    for (const p of directFrom(at)) { const d = p === to ? 0 : off(steps, p); if ((d > 0 || p === to) && d < least) { least = d; on = p; } }
    const risk = on ? sailRisks(g, c.nat, at)(on) : -1;
    if (!on || risk < 0) return null;
    if (!months && on !== to) via = on.id;
    safe *= 1 - risk; months++; at = on;
  }
  return { months: Math.max(2, months), via, risk: 1 - safe };
}
/** The fewest seas to a coast in a search by sea (navy.ts convoySteps); 0 where no way leads there. */
function off(steps: Int16Array, r: Region): number {
  let d = 0;
  for (const z of r.seas) if (steps[z] && (!d || steps[z] < d)) d = steps[z];
  return d;
}

/** How many months farther the corps marches to a harbour with room, where the nearest on the same seas is full. */
const ROUND = 2;
/**
 * The harbours the corps' roads lead to from which ships can sail, the nearest first; of those on the same seas only
 * the nearest, for what sails from one sails from the other. A harbour that is full as things stand gives way to the
 * next on its seas that has room, no more than ROUND months farther (the playtest of 26 December 2026: five idle gun
 * corps filled Norfolk, and the corps bound for Honolulu by way of it stood in North Carolina for six months, "there
 * in about a month" each time, with Philadelphia open). Where none has room the nearest stands, and it waits.
 */
function quaysOf(g: Game, c: Corps, ground: Ground, keep = -1): { r: Region; cost: number }[] {
  const out: { r: Region; cost: number }[] = [], seas = new Map<string, number>();
  const all = [...ground].filter(([id]) => (keep < 0 || id === keep) && g.regions[id].port && g.regions[id].seas.length).sort((a, b) => a[1].cost - b[1].cost || a[0] - b[0]);
  const full = (r: Region): boolean => r.id !== c.reg && !hasRoom(g, r, c);
  for (const [id, w] of all) {
    const r = g.regions[id], key = r.seas.join(','), had = seas.get(key);
    if (had !== undefined && (!full(out[had].r) || w.cost > out[had].cost + ROUND * ofMonth(c))) continue;
    if (wrecked(g, r) || (id !== c.reg && hostileUnits(g, r, c.nat).length)) continue;
    if (had === undefined) { seas.set(key, out.length); out.push({ r, cost: w.cost }); }
    else if (!full(r)) out[had] = { r, cost: w.cost };
  }
  return out.sort((a, b) => a.cost - b.cost || a.r.id - b.r.id);
}

const cannot = (g: Game, c: Corps): boolean => (g.nations[c.nat]?.sealift ?? 0) <= 0 || c.kind === 'fort' || c.town !== undefined;

/** The month the ships sail from a harbour it reaches in `there` months: at once where it stands there with its whole month before it and a ship is free. */
const sailsIn = (g: Game, c: Corps, quay: number, there: number): number => (quay === c.reg ? (whole(c) && liftLeft(g, c.nat) > 0 ? 0 : 1) : there + 1);

type Land = Map<number, { cost: number; prev: number; port: number }>;
/**
 * The land behind a set of ports as a corps would march it from them, however many months it took: `farGround`, begun at
 * several places. `done`: filled with the places whose way is settled (all of them, but for the largest alliances: the
 * search ends at 900). `end`: the one place wanted, and nothing is looked for once its way is settled.
 */
function beyond(g: Game, c: Corps, starts: Map<number, number>, ground: Ground, done = new Set<number>(), end = -1): Land {
  const out: Land = new Map();
  // (The nearest next, from a heap: behind the ports of a whole alliance lies most of the far chart, and an army is picked up often.)
  const heap: [number, number][] = [], steps = roadsFor(g, c);
  const less = (a: number, b: number): boolean => heap[a][0] < heap[b][0] || (heap[a][0] === heap[b][0] && heap[a][1] < heap[b][1]);
  const swap = (a: number, b: number): void => { const x = heap[a]; heap[a] = heap[b]; heap[b] = x; };
  const push = (cost: number, id: number): void => {
    let k = heap.push([cost, id]) - 1;
    while (k > 0) { const up = (k - 1) >> 1; if (!less(k, up)) break; swap(k, up); k = up; }
  };
  const pop = (): number => {
    const id = heap[0][1], end = heap.pop()!;
    if (heap.length) {
      heap[0] = end;
      for (let k = 0; ;) {
        const l = 2 * k + 1;
        let m = k;
        if (l < heap.length && less(l, m)) m = l;
        if (l + 1 < heap.length && less(l + 1, m)) m = l + 1;
        if (m === k) break;
        swap(k, m); k = m;
      }
    }
    return id;
  };
  for (const [id, cost] of starts) { out.set(id, { cost, prev: -1, port: id }); push(cost, id); }
  while (heap.length && done.size < 900) {
    const a = pop();
    if (done.has(a)) continue;
    done.add(a);
    if (a === end) break;
    const at = out.get(a)!, row = steps(a);
    for (let k = 0; k < row.length; k += 2) {
      const j = row[k];
      if (done.has(j) || ground.has(j)) continue;
      const cost = at.cost + row[k + 1], old = out.get(j);
      if (old && old.cost <= cost) continue;
      out.set(j, { cost, prev: a, port: at.port });
      push(cost, j);
    }
  }
  return out;
}

/** Every port over the water his ships could take the corps to, each by the harbour that serves it best: a safe crossing before a dangerous one, then the sooner there, then the shorter road to the ship. */
function portsOver(g: Game, c: Corps, ground: Ground, only?: Set<number>, keep = -1): Map<number, SeaMarch> {
  const out = new Map<number, SeaMarch>();
  if (cannot(g, c)) return out;
  const quays = quaysOf(g, c, ground, keep);
  if (!quays.length) return out;
  const near = quays[0].r, asked = new Map<number, boolean>(), there = rested(c, near.id);
  const takes = (p: Region): boolean => {
    let v = asked.get(p.id);
    if (v === undefined) asked.set(p.id, (v = (p === near || whyNotQuay(g, there, p, true) === null) && !hostileUnits(g, p, c.nat).length));
    return v;
  };
  const harbours = g.regions.filter((p) => p.port && p.seas.length && allied(g, c.nat, p.ctrl));
  // (When the corps stands in each harbour, when its ships sail, and what each voyage from it inside one month's sailing risks.)
  const from = quays.map((q) => { const t = q.r.id === c.reg ? 0 : until(c, q.cost); return { ...q, there: t, sails: sailsIn(g, c, q.r.id, t), risk: sailRisks(g, c.nat, q.r) }; });
  type From = typeof from[number];
  const put = (p: Region, q: From, v: { months: number; via: number; risk: number }): void => {
    const arrives = q.sails + v.months - 1, had = out.get(p.id), bad = v.risk >= SEA_DANGER;
    if (had && (Number(bad) > Number(had.risk >= SEA_DANGER) || (bad === had.risk >= SEA_DANGER && arrives >= had.arrives))) return;
    out.set(p.id, { quay: q.r.id, port: p.id, via: v.via, road: [], on: [], there: q.there, sails: q.sails, arrives, risk: v.risk });
  };
  const reach = sailReach(g, c.nat);
  // (The ports one month's sailing reaches from a harbour, for the voyages that go beyond it: worked out once a harbour.)
  const directs = new Map<number, Region[]>();
  const directFrom = (q: Region): Region[] => {
    let d = directs.get(q.id);
    if (!d) { const sails = sailsFrom(g, c.nat, q); directs.set(q.id, (d = harbours.filter((p) => p !== q && sails(p) && takes(p)))); }
    return d;
  };
  // (Speed, 26 December 2026: what the sea says of a port it says of every port on the same seas, so it is asked once for all of them.)
  type Way = { by: From | null; risk: number; far: { best: From; steps: Int16Array } | null; over?: ReturnType<typeof longVoyage> };
  const ways = new Map<string, Way>();
  const wayTo = (p: Region): Way => {
    let by: From | null = null, risk = 0;
    for (const q of from) {
      const r = q.risk(p);
      if (r < 0) continue;
      const bad = r >= SEA_DANGER, had = risk >= SEA_DANGER;
      if (!by || (bad === had ? q.sails < by.sails : had)) { by = q; risk = r; }
    }
    // (The newcomer's playtest of 26 December 2026: with Germany beaten a corps in Paris was to go to Honolulu by twelve months of road
    // to Nikolayevsk on the Pacific, for from there it is one month's sailing, and from Rouen two.)
    if ((by && by.sails <= 1) || !reach) return { by, risk, far: null };
    // (Too far for a month's sailing from every harbour of his, or from all but one far down the road: from the one that is there soonest, by a port on the way.)
    let best: From | null = null, soon = Infinity;
    const steps = convoySteps(g, c.nat, p).steps;
    for (const q of from) {
      const seas = off(steps, q.r), at = seas ? (q.r.id === c.reg ? 0 : q.there + 1) + Math.ceil(seas / reach) : Infinity;
      if (at < soon) { soon = at; best = q; }
    }
    return { by, risk, far: best && { best, steps } };
  };
  for (const p of harbours) {
    if (ground.has(p.id) || (only && !only.has(p.id))) continue;
    const sea = p.seas.join();
    let w = ways.get(sea);
    if (!w) ways.set(sea, (w = wayTo(p)));
    if ((!w.by && !w.far) || !takes(p)) continue;
    if (w.by) put(p, w.by, { months: 1, via: p.id, risk: w.risk });
    if (!w.far) continue;
    if (w.over === undefined) w.over = longVoyage(g, c, w.far.best.r, p, w.far.steps, directFrom);
    if (w.over) put(p, w.far.best, w.over.via < 0 ? { ...w.over, via: p.id } : w.over);
  }
  return out;
}

/** The road to a harbour over the corps' own ground (marches.ts farGround), the harbour last. */
function roadIn(c: Corps, ground: Ground, to: number): number[] {
  const road: number[] = [];
  for (let at = to; at !== c.reg && at >= 0; at = ground.get(at)!.prev) road.unshift(at);
  return road;
}

/** The friendly ports from which a road of his side's leads to a place, over ground the corps cannot reach by road: the place itself among them where it is one. */
function portsTo(g: Game, c: Corps, to: number, ground: Ground): Set<number> {
  const seen = new Set<number>([to]), out = new Set<number>();
  for (const id of seen) {
    if (g.regions[id].port) out.add(id);
    for (const j of g.regions[id].nb) if (!ground.has(j) && allied(g, c.nat, g.regions[j].ctrl)) seen.add(j);
  }
  return out;
}

/** Where the ways to the land behind the ports begin: the weeks until the corps is ashore in each, one behind a dangerous crossing after every other. */
const ashore = (c: Corps, ports: Map<number, SeaMarch>): Map<number, number> => new Map([...ports].map(([id, m]) => [id, m.arrives * ofMonth(c) + (m.risk >= SEA_DANGER ? LAST : 0)] as const));
const LAST = 1e6;
/** Months from now, of a cost in weeks from such a beginning. */
const monthOf = (c: Corps, cost: number): number => Math.ceil((cost % LAST) / ofMonth(c));

/**
 * The order over the sea to one place, or null where there is none: no harbour, no ships, no way by sea, or a road that
 * leads there. `keep`: only by the harbour and the port an order already given goes by. `shut`: harbours that will have no room for it.
 */
export function seaMarchTo(g: Game, c: Corps, to: number, ground: Ground, keep?: { quay: number; port: number }, shut?: ReadonlySet<number>): SeaMarch | null {
  const r = g.regions[to];
  if (!r || ground.has(to) || !allied(g, c.nat, r.ctrl) || cannot(g, c)) return null;
  return seaReading(g, () => {
    const shore = portsTo(g, c, to, ground);
    for (const p of shut ?? []) shore.delete(p);
    if (keep && !shore.has(keep.port)) return null;
    const ports = portsOver(g, c, ground, keep ? new Set([keep.port]) : shore, keep?.quay);
    if (!ports.size) return null;
    return wayOver(c, to, ground, ports, beyond(g, c, ashore(c, ports), ground, undefined, to));
  });
}

/** The way to a place, read from the ports and the land behind them. */
function wayOver(c: Corps, to: number, ground: Ground, ports: Map<number, SeaMarch>, land: Land): SeaMarch | null {
  const end = land.get(to), m = end ? ports.get(end.port) : undefined;
  if (!end || !m) return null;
  const on: number[] = [];
  for (let at = to; at !== end.port && at >= 0; at = land.get(at)!.prev) on.unshift(at);
  return { ...m, road: roadIn(c, ground, m.quay), on, arrives: monthOf(c, end.cost) };
}

/** Every place over the water one order could send a corps to, with about how many months it takes: this month counted, but for a corps with no moves left, as the kept march counts them. */
export function seaMarches(g: Game, c: Corps, ground: Ground): Map<number, number> {
  const sea = seaLook(g, c, ground), out = new Map<number, number>();
  for (const id of sea.places()) out.set(id, sea.months(id)!);
  return out;
}

/**
 * All that ships can do for one corps, looked for once (speed, 26 December 2026: the plan for the reserves asks for the
 * order to one place after another). `months` and `places`: seaMarches, of one place, and every place it has. `to`:
 * seaMarchTo, read from the same search: the ways to a place start at the ports with a road to it and at no other,
 * whatever else was looked for beside them. Asked and answered while nothing in the war changes.
 */
export interface SeaLook { months: (id: number) => number | undefined; places: () => Iterable<number>; to: (id: number) => SeaMarch | null }
export function seaLook(g: Game, c: Corps, ground: Ground): SeaLook {
  if (cannot(g, c)) return { months: () => undefined, places: () => [], to: () => null };
  return seaReading(g, () => {
    const ports = portsOver(g, c, ground), done = new Set<number>();
    const land: Land = ports.size ? beyond(g, c, ashore(c, ports), ground, done) : new Map();
    return {
      months: (id) => { const w = land.get(id); return w && countMonths(c, monthOf(c, w.cost)); },
      places: () => land.keys(),
      to: (id) => (done.has(id) ? wayOver(c, id, ground, ports, land) : seaMarchTo(g, c, id, ground)),
    };
  });
}

/** A month from now, as the player is told it before the order: this month counted for a corps that sets off at once. */
export const countMonths = (c: Corps, arrives: number): number => Math.max(1, arrives + (c.ap <= 0 ? 0 : 1));

const about = (n: number): string => (n === 1 ? 'about a month' : `about ${n} months`);

/** The whole way in words: "By road to Marseille, there in a month, then by ship to Durazzo: about 3 months." */
export function seaMarchWords(g: Game, c: Corps, to: number, m: SeaMarch): string {
  const quay = placeName(g.regions[m.quay].name), port = placeName(g.regions[m.port].name), via = placeName(g.regions[m.via].name);
  const ship = m.via === m.port ? `by ship to ${port}` : `by ship to ${via} and on to ${port}`;
  const way = m.quay !== c.reg ? `By road to ${quay}${m.there <= 0 ? ' this month' : m.there === 1 ? ', there in a month' : `, there in ${about(m.there)}`}, then ${ship}`
    : m.sails <= 0 ? `${ship.replace(/^by ship/, `By ship from ${quay}`)} this month` : `${ship.replace(/^by ship/, `By ship from ${quay}`)} next month`;
  const on = m.on.length ? `, and on by road to ${placeName(g.regions[to].name)}` : '';
  const all = m.arrives <= 0 ? '.' : `: ${about(countMonths(c, m.arrives))}.`;
  return `${way}${on}${all}${seaDangerWords(m)}`;
}

/** The game's own warning of a dangerous crossing, as a sentence to follow another; '' where the crossing is none. */
export const seaDangerWords = (m: SeaMarch): string => (m.risk >= SEA_DANGER ? ` The crossing is dangerous: about ${Math.round(m.risk * 100)}% of the men would be caught at sea by enemy ships and aircraft.` : '');

/** Why an order over the sea cannot go on, where the harbour or the port it was given for has failed it: a clause for the line of news that ends it. */
export function seaShut(g: Game, c: Corps, quay: number, port: number): { why: string; room: boolean } {
  const q = g.regions[quay], p = g.regions[port], me = c.nat;
  if ((g.nations[me]?.sealift ?? 0) <= 0) return { why: 'you have no ships left to carry an army', room: false };
  for (const r of [p, q]) {
    if (!r) continue;
    const name = placeName(r.name, true);
    if (!allied(g, me, r.ctrl)) return { why: `${name.replace(/^The /, 'the ')} is in the hands of ${theName(g.nations[r.ctrl])}`, room: false };
    if (wrecked(g, r)) return { why: `the harbour of ${placeName(r.name)} is wrecked`, room: false };
    if (hostileUnits(g, r, me).length) return { why: `the enemy stands before ${placeName(r.name)}`, room: false };
  }
  if (q && p && !seaReading(g, () => seasBetween(g, c.nat, q, p))) return { why: `the enemy holds the sea between ${placeName(q.name)} and ${placeName(p.name)}`, room: false };
  if (p && whyNotQuay(g, rested(c, quay), p, true) !== null) return { why: `${placeName(p.name)} has no room for another corps`, room: true };
  return { why: 'the way is closed', room: false };
}
