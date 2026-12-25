// A live fleet action for the admiral's desk's cloud test (Tools/sea_admiral/run.sh), from the rules themselves: a
// practice action (src/battle/sea/practice.ts) opened as TC.customSeaStart opens one, its views as TC.battleTick answers
// them, and his orders taken as TC.battleOrder takes them. The view's `sea` block is SEA-LIVE.md's, written here from the
// sim's own questions, as sea-page.ts asks them, so the test needs nothing of the bridge.
//
//   node live.mjs serve <practice> <seed> <att|def> [admiral]  a line in ({"tick":s} {"order":{...}} {"end":1}), a line out
//   node live.mjs record <practice> <seed> <att|def> <step> <file>   the computer on both sides, every step seconds
import { writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { diceChance } from '../../../../src/battle/core/parity';
import { DT, type Side } from '../../../../src/battle/core/types';
import { SEA } from '../../../../src/battle/sea/numbers';
import { PRACTICE, practiceTicket, type Practice } from '../../../../src/battle/sea/practice';
import { SeaSim, type SeaLosses } from '../../../../src/battle/sea/sim';
import type { SeaClass, SeaShips, SeaTicket, SeaUnit } from '../../../../src/battle/sea/types';
import { andList, kindsOf, repairLines } from '../../../../src/battle/sea/words';
import { live, shownName } from '../../../../src/battle/ui/sea-draw';

const ADJ: Record<string, string> = { UK: 'British', GER: 'German', ITA: 'Italian', JAP: 'Japanese', USA: 'American' };
const r3 = (x: number): number => Math.round(x * 1000) / 1000;
const other = (s: Side): Side => (s === 'att' ? 'def' : 'att');

// Beside the rules' own five: a big one with everything in it (24 pieces a side), carriers on both sides, and the most
// pieces a campaign's battle has brought so far (18 a side).
const BIG: Practice[] = [
  { name: 'The largest fleets', about: 'Everything both navies have', sea: 'North Sea',
    att: [{ name: 'Home Fleet', nat: 'UK', ships: { bb: 6, cv: 2, ca: 8, dd: 32 } }], def: [{ name: 'Battle Fleet', nat: 'GER', ships: { bb: 7, cv: 1, ca: 9, dd: 28 } }] },
  { name: 'Carriers on both sides', about: 'Carriers, cruisers and destroyers', sea: 'Philippine Sea',
    att: [{ name: '3rd Fleet', nat: 'USA', ships: { bb: 2, cv: 3, ca: 5, dd: 16 } }], def: [{ name: 'Combined Fleet', nat: 'JAP', ships: { bb: 3, cv: 2, ca: 5, dd: 12 } }] },
  { name: 'Eighteen a side', about: 'As many as a campaign battle brings', sea: 'North Sea',
    att: [{ name: 'Home Fleet', nat: 'UK', ships: { bb: 4, cv: 1, ca: 5, dd: 32 } }], def: [{ name: 'Battle Fleet', nat: 'GER', ships: { bb: 4, ca: 6, dd: 32 } }] },
];
const ALL = [...PRACTICE, ...BIG];

export function open(which: number, seed: number, me: Side): { sim: SeaSim; t: SeaTicket } {
  const p = ALL[which];
  if (!p) throw new Error(`no practice ${which}`);
  const t = practiceTicket(p, seed, me);
  for (const s of ['att', 'def'] as Side[]) t[s].adj = ADJ[t[s].nat] ?? t[s].nat;
  return { sim: new SeaSim(t), t };
}

function minutes(sim: SeaSim, me: Side): number {
  if (!sim.quiet) return 0;
  let best = Infinity;
  const us = sim.units.filter(live);
  const way = (u: SeaUnit): number => (sim.orderOf(u.id)?.kind === 'hold' ? 0 : sim.fleetSpeed(u) ?? SEA.classes[u.extra.cls as SeaClass].speed * SEA.speeds[u.extra.speed]);
  for (const a of us) for (const b of us) {
    if (a.side !== me || b.side === me) continue;
    const reach = Math.max(a.extra.cls === 'cv' ? 0 : SEA.classes[a.extra.cls].reach, b.extra.cls === 'cv' ? 0 : SEA.classes[b.extra.cls].reach);
    const close = way(a) + way(b);
    if (close > 0) best = Math.min(best, (Math.hypot(a.x - b.x, a.y - b.y) - reach) / close);
  }
  return Number.isFinite(best) ? Math.max(0, Math.round(best / 60)) : 0;
}

export function viewOf(sim: SeaSim, t: SeaTicket, me: Side): Record<string, unknown> {
  const v = sim.view(me);
  const p = sim.handChance();
  const k = t.reckoning.odds;
  const orders: Record<string, unknown> = {}, called: Record<string, string> = {}, strike: Record<string, unknown> = {};
  for (const u of sim.units) {
    called[u.id] = shownName(u, t);
    if (u.side !== me || !live(u)) continue;
    const o = sim.orderOf(u.id);
    if (o && o.kind !== 'free') orders[u.id] = o.kind === 'move' ? { kind: 'move', x: Math.round(o.x), y: Math.round(o.y) } : o.kind === 'attack' ? { kind: 'attack', target: o.target, ...(o.fleet ? { fleet: true } : {}) } : { kind: o.kind };
    const ab = u.abilities?.find((a) => a.key === 'strike');
    if (ab) strike[u.id] = { ready: ab.ready <= 0 && !ab.winding, in: Math.round(ab.ready), ...(u.state === 'routing' ? { why: 'She is breaking off' } : {}) };
  }
  return {
    t: v.t, limit: v.limit, speed: 1, me, balance: v.balance, events: v.events, zones: v.zones, ai: v.ai, over: v.over, breaking: v.breaking, contact: v.contact,
    units: v.units.map((u) => ({
      id: u.id, side: u.side, kind: u.kind, nat: u.nat, name: u.name, x: Math.round(u.x * 10) / 10, y: Math.round(u.y * 10) / 10, face: r3(u.face), str: r3(u.str), mor: r3(u.mor), state: u.state,
      figures0: u.figures0, figures: u.figures, w: u.w, d: u.d, act: u.act, speed: Math.round(u.speed * 10) / 10, engaged: u.engaged ?? -1, extra: u.extra,
    })),
    sea: {
      quiet: sim.quiet, broken: sim.brokenSide, near: { att: r3(sim.nearBreak('att')), def: r3(sim.nearBreak('def')) },
      odds: r3((k * (1 - sim.lostShare('att'))) / Math.max(1e-6, 1 - sim.lostShare('def'))), chance: r3(me === 'att' ? p : 1 - p), minutes: minutes(sim, me), orders, called, strike,
    },
  };
}

export function opened(sim: SeaSim, t: SeaTicket, me: Side): Record<string, unknown> {
  const c = diceChance(t.reckoning.odds, t.reckoning.dice, t.reckoning.even);
  const side = (s: Side): Record<string, unknown> => ({ nat: t[s].nat, adj: t[s].adj, human: s === me, fleets: t.place.fleets.filter((f) => f.side === s).map((f) => f.name) });
  return {
    field: { size: SEA.field.size, edge: SEA.field.edge, zoneName: t.place.zoneName },
    head: { title: t.title, date: t.date, zoneName: t.place.zoneName, odds: r3(t.reckoning.odds), chance: r3(me === 'att' ? c : 1 - c), att: side('att'), def: side('def') },
    view: viewOf(sim, t, me),
  };
}

export function ended(sim: SeaSim, t: SeaTicket, me: Side): Record<string, unknown> {
  const r = sim.over!, x = r.extra as unknown as SeaLosses, won = r.winner === me, them = other(me);
  const sum = (s: Side, what: 'sunk' | 'burnt' | 'hurt'): SeaShips => {
    const n: SeaShips = { bb: 0, cv: 0, ca: 0, dd: 0 };
    for (const f of t.place.fleets) if (f.side === s) for (const c of ['bb', 'cv', 'ca', 'dd'] as SeaClass[]) n[c] += x[what][f.id]?.[c] ?? 0;
    return n;
  };
  const c0 = diceChance(t.reckoning.odds, t.reckoning.dice, t.reckoning.even), c = me === 'att' ? c0 : 1 - c0;
  const lost = (s: Side): string => andList(kindsOf(sum(s, 'sunk'))) || 'none';
  const expected = won ? (c < 0.5 ? `You did better than the staff expected: they gave you about ${Math.round(c * 100)}% to win it.` : `As the staff expected: they gave you about ${Math.round(c * 100)}% to win it.`)
    : c >= 0.5 ? `You did worse than the staff expected: they gave you about ${Math.round(c * 100)}% to win it.` : `As the staff feared: they gave you about ${Math.round(c * 100)}% to win it.`;
  return {
    R: r.R, level: r.level, lines: r.lines,
    after: {
      won, level: me === 'att' ? r.level : r.level.replace('victory', 'X').replace('defeat', 'victory').replace('X', 'defeat'), title: t.title, kicker: 'Practice action',
      lines: [r.lines[0], `You lost ${lost(me)} and the enemy ${lost(them)}.`, ...repairLines({ att: sum('att', x.toDice ? 'burnt' : 'hurt'), def: sum('def', x.toDice ? 'burnt' : 'hurt') }, me, t[them].adj)],
      mine: sum(me, 'sunk'), theirs: sum(them, 'sunk'), expected,
    },
  };
}

/**
 * A stand-in for the rules' answers to the admiral's orders (SEA-LIVE.md: the field's `admiral`, `sea:broadside`,
 * `sea:evade`, sea.fish, sea.bears), so that the desk's screen can be played and drawn before the rules have them. It
 * shows what the rules would say and changes nothing of the fight, but that a broadside is a hold: the ships do not
 * really turn, and a salvo said to have missed has hit all the same. Take it out once src/battle/sea answers for itself.
 */
export function standIn(sim: SeaSim, me: Side) {
  const sideOn = new Set<number>(), dodging = new Map<number, number>(), aimed = new Map<string, number>(), told = new Set<string>();
  const near = (a: number): number => Math.abs(Math.atan2(Math.sin(a), Math.cos(a)));
  return {
    order(c: Record<string, unknown>): boolean | null {
      const ids = (Array.isArray(c.units) ? (c.units as number[]) : []).filter((id) => sim.units.some((u) => u.id === id && u.side === me && live(u) && u.state !== 'routing'));
      if (c.do === 'sea:broadside') {
        if (!ids.length || !sim.command({ do: 'hold', units: ids } as never, me)) return false;
        for (const id of ids) sideOn.add(id);
        return true;
      }
      if (c.do === 'sea:evade') { for (const id of ids) if (aimed.size) dodging.set(id, sim.t); return ids.length > 0; }
      if (c.do !== 'sea:speed') for (const id of ids) sideOn.delete(id);
      return null;
    },
    view(v: Record<string, unknown>): Record<string, unknown> {
      const s = v.sea as Record<string, unknown>, orders = s.orders as Record<string, unknown>;
      for (const id of sideOn) if (orders[id]) orders[id] = { kind: 'broadside' };
      const events = v.events as { t: number; what: string; unit?: number; side?: string; extra?: Record<string, unknown> }[];
      for (const e of events) if (e.what === 'sea:torpedo' && e.side !== me) aimed.set(`${e.unit} ${Math.round(e.t)}`, Number(e.extra?.target));
      const fish: Record<string, unknown> = {}, bears: Record<string, number> = {};
      for (const z of v.zones as { kind: string; side: string; unit: number; at: number; until: number }[]) {
        if (z.kind !== 'torpedo' || z.side === me) continue;
        const id = aimed.get(`${z.unit} ${Math.round(z.at)}`), u = sim.units.find((q) => q.id === id);
        if (id === undefined || !u || u.side !== me || !live(u)) continue;
        const left = Math.max(0, Math.round(z.until - sim.t)), was = fish[id] as { in: number } | undefined;
        if (!was || left < was.in) fish[id] = { in: left, evading: dodging.has(id) };
      }
      for (const e of events) {
        if (e.what !== 'sea:torpedoHit' || e.unit === undefined || !dodging.has(e.unit) || told.has(`${e.unit} ${e.t}`)) continue;
        told.add(`${e.unit} ${e.t}`);
        e.extra = { ...e.extra, miss: true };
      }
      for (const id of [...dodging.keys()]) if (!fish[id]) dodging.delete(id);
      for (const u of sim.units) {
        const foe = sim.units.find((q) => q.id === u.engaged);
        if (u.side !== me || !live(u) || u.extra.cls === 'cv' || !foe) continue;
        // (end-on four guns in ten, side-on all of them)
        const off = near(Math.atan2(foe.x - u.x, foe.y - u.y) - u.face);
        bears[u.id] = sideOn.has(u.id) ? 1 : r3(0.4 + 0.6 * Math.min(1, Math.sin(off) * 1.3));
      }
      return { ...v, sea: { ...s, orders, fish, bears } };
    },
  };
}

const [, , mode, which, seed, side, step, file] = process.argv;
if (mode === 'serve') {
  const me: Side = side === 'def' ? 'def' : 'att';
  const { sim, t } = open(Number(which), Number(seed), me);
  // (the word "admiral" after the side: with the stand-in)
  const hand = step === 'admiral' ? standIn(sim, me) : null;
  const seen = (v: Record<string, unknown>): Record<string, unknown> => (hand ? hand.view(v) : v);
  const say = (x: unknown): void => { process.stdout.write(`${JSON.stringify(x)}\n`); };
  let owed = 0;
  const first = opened(sim, t, me);
  if (hand) { (first.field as Record<string, unknown>).admiral = true; first.view = seen(first.view as Record<string, unknown>); }
  say(first);
  createInterface({ input: process.stdin }).on('line', (l) => {
    const q = JSON.parse(l) as { tick?: number; order?: Record<string, unknown>; end?: number; why?: number };
    if (q.tick !== undefined) {
      owed += q.tick;
      while (owed >= DT - 1e-9 && !sim.over) { sim.step(); owed -= DT; }
      say(seen(viewOf(sim, t, me)));
    } else if (q.order) {
      say({ ok: hand?.order(q.order) ?? sim.command(q.order as never, me) });
    } else say(sim.over ? ended(sim, t, me) : null);
  });
} else if (mode === 'record') {
  const me: Side = side === 'def' ? 'def' : 'att';
  const { sim, t } = open(Number(which), Number(seed), me);
  const first = opened(sim, t, me), views: unknown[] = [];
  const n = Math.round(Number(step) / DT);
  while (!sim.over) { for (let i = 0; i < n && !sim.over; i++) sim.step(); views.push(viewOf(sim, t, me)); }
  writeFileSync(file, JSON.stringify({ opened: first, views, ended: ended(sim, t, me) }));
}
