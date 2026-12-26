// A periscope that can be seen, and a crew that mans the deck gun (release 2; Brian, 26 December 2026: "should the
// sub have a periscope that can be seen?" and "If they surface for some reason have the crew man the deck gun").
// Both are a smart night's own rules (src/battle/convoy/sim.ts, "A raised periscope" and guns; convoy.json scope and
// surface.manIn): with place.smart left out the night is the one it was, to the byte (the files convoy-*-r2 hold it).
import { describe, expect, it } from 'vitest';
import { CONVOY } from '../src/battle/convoy/numbers';
import { CONVOY_PRACTICE, convoyPracticeTicket } from '../src/battle/convoy/practice';
import { ConvoySim } from '../src/battle/convoy/sim';
import type { ConvoyTicket, ConvoyUnit } from '../src/battle/convoy/types';
import type { FieldEvent, Side } from '../src/battle/core/types';

const FIRST = 0, WINTER = 2, TRAINED = 3;
const B = CONVOY.boat, P = CONVOY.scope, S = CONVOY.surface;
const SEEDS = [11, 7930, 15849, 23768, 31687, 39606];

function ticket(night: number, seed: number, human: Side | null, smart?: boolean | Side): ConvoyTicket {
  const t = convoyPracticeTicket(CONVOY_PRACTICE[night], seed, human);
  return smart === undefined ? t : { ...t, place: { ...t.place, smart } };
}
/** The night fought out: every event the picture asked for was told, and each tick's pieces handed to 'each' before it. */
function fight(t: ConvoyTicket, as: Side | undefined, each?: (units: ConvoyUnit[], events: FieldEvent[], sim: ConvoySim) => void): { sim: ConvoySim; events: FieldEvent[] } {
  const sim = new ConvoySim(t), events: FieldEvent[] = [];
  let k = 0;
  while (!sim.over && k < 100_000) { sim.advance(); const v = sim.view(as); events.push(...v.events); each?.(v.units, v.events, sim); k++; }
  return { sim, events };
}
const atDepth = (u: ConvoyUnit): boolean => u.extra.dive === 'periscope' && Math.abs((u.extra.keel ?? 0) - B.scope) <= 0.5;

describe('a periscope', () => {
  it('on an old night shows whenever she is at periscope depth, and no escort ever sees it', () => {
    let at = 0, shown = 0;
    const { events } = fight(ticket(WINTER, SEEDS[0], null), undefined, (units) => {
      for (const u of units) if (u.kind === 'ss' && atDepth(u)) { at++; if (u.extra.scope) shown++; }
    });
    expect(at).toBeGreaterThan(100);
    expect(shown).toBe(at);
    expect(events.some((e) => e.what === 'sea:scopeSeen')).toBe(false);
  });

  it('on a smart night is up only while she looks or aims: down most of the time, and never away from periscope depth', () => {
    let at = 0, shown = 0, wrong = 0;
    for (const seed of SEEDS.slice(0, 3)) {
      fight(ticket(WINTER, seed, null, true), undefined, (units) => {
        for (const u of units) {
          if (u.kind !== 'ss') continue;
          if (atDepth(u)) { at++; if (u.extra.scope) shown++; } else if (u.extra.scope) wrong++;
        }
      });
    }
    expect(wrong).toBe(0);
    expect(at).toBeGreaterThan(300);
    // (a look of P.look seconds in every P.every, her look round and her aim besides)
    expect(shown / at).toBeGreaterThan(P.look / P.every);
    expect(shown / at).toBeLessThan(0.7);
  });

  it('is seen by an escort near her, by eye or by radar, and she keeps it down for a while after', () => {
    let seen = 0, radar = 0;
    for (const seed of SEEDS) {
      const t = ticket(WINTER, seed, null, true);
      const down = new Map<number, number>();
      let showed = 0;
      const reach = Math.max(t.place.light.vis * P.sight * 1.4 * 2, P.radar * 1.4);
      fight(t, undefined, (units, events, sim) => {
        for (const e of events) {
          if (e.what !== 'sea:scopeSeen') continue;
          seen++;
          const x = e.extra as { on: number; by: string; range: number; x: number; y: number };
          expect(['sight', 'radar']).toContain(x.by);
          if (x.by === 'radar') radar++;
          const boat = sim.units.find((u) => u.id === x.on)!, escort = sim.units.find((u) => u.id === e.unit)!;
          expect(boat.kind).toBe('ss');
          expect(escort.kind).toBe('dd');
          expect(x.range).toBeLessThanOrEqual(reach);
          expect(e.x).toBe(x.x);
          down.set(x.on, e.t + P.down);
        }
        for (const u of units) if (u.kind === 'ss' && u.extra.scope && sim.t < (down.get(u.id) ?? -1)) showed++;
      });
      expect(showed).toBe(0);
    }
    expect(seen).toBeGreaterThan(5);
    // (the winter night's escorts have radar)
    expect(radar).toBeGreaterThan(0);
  });

  it('is never found by radar where the escorts have none', () => {
    let seen = 0;
    for (const seed of SEEDS) {
      const { events } = fight(ticket(FIRST, seed, null, true), undefined);
      for (const e of events) if (e.what === 'sea:scopeSeen') { seen++; expect((e.extra as { by: string }).by).toBe('sight'); }
    }
    expect(seen).toBeGreaterThan(0);
  });

  it('seen, its spot is marked for the escorts\' side, an escort goes for it, and a captain left to himself goes deep', () => {
    let marks = 0, chases = 0, deep = 0, told = 0;
    for (const seed of SEEDS) {
      const sim = new ConvoySim(ticket(WINTER, seed, null, true));
      let k = 0;
      while (!sim.over && k++ < 100_000) {
        sim.advance();
        const def = sim.view('def');
        const sights = def.events.filter((e) => e.what === 'sea:scopeSeen');
        // (the pack's own picture is read after the escorts': a view takes the events with it, so both are read from one)
        for (const e of sights) {
          const on = (e.extra as { on: number }).on;
          if (def.lastSeen.some((p) => p.id === on && p.kind === 'scope' && p.dive === 'periscope')) marks++;
          const escort = sim.units.find((u) => u.id === e.unit)!;
          if (escort.extra.chase === on || escort.extra.prey === on) chases++;
          const boat = sim.units.find((u) => u.id === on)!;
          if (boat.extra.dive === 'deep') deep++;
          if (e.text) { told++; expect(e.text).toMatch(/^Escort \d+ (sights a periscope|has a periscope on radar)\.$/); }
        }
      }
    }
    expect(marks).toBeGreaterThan(3);
    expect(chases).toBeGreaterThan(3);
    expect(deep).toBeGreaterThan(3);
    expect(told).toBeGreaterThan(3);
  });

  it('seen, the pack is told in its own words, and why its boat went deep', () => {
    const lines: string[] = [];
    for (const seed of SEEDS) {
      const { events } = fight(ticket(WINTER, seed, null, true), 'att');
      expect(events.some((e) => e.what === 'sea:scopeSeen')).toBe(false);
      for (const e of events) if (e.what === 'sea:found' && (e.extra as { by?: string }).by === 'scope') lines.push(e.text);
      for (const e of events) if (e.what === 'sea:dive' && (e.extra as { reason?: string }).reason === 'her periscope has been seen') lines.push(e.text);
    }
    expect(lines.some((l) => /^Boat \d+ goes deep: her periscope has been seen\.$/.test(l))).toBe(true);
  });
});

describe('the deck gun', () => {
  /** Boats forced up, and those of them whose crews fought with the gun, over the trained hunters' nights. */
  function fights(smart: boolean): { forced: number; fought: number; early: number } {
    let forced = 0, fought = 0, early = 0;
    for (const seed of SEEDS) {
      const up = new Map<number, number>(), who = new Set<number>();
      const { sim } = fight(ticket(TRAINED, seed, null, smart ? true : undefined), undefined, (units, events, s) => {
        for (const u of units) {
          if (u.kind !== 'ss') continue;
          if (u.extra.dive === 'surfaced' && (u.extra.keel ?? 0) <= 0) { if (!up.has(u.id)) up.set(u.id, s.t); } else up.delete(u.id);
        }
        for (const e of events) {
          if (e.what !== 'sea:gun' || e.unit === undefined) continue;
          const u = s.units.find((q) => q.id === e.unit)!;
          if (u.kind !== 'ss') continue;
          if ((e.extra as { why: string }).why === 'fight') who.add(u.id);
          // (her crew's way up the hatch: no shot sooner than S.manIn after her keel came out)
          if (e.t - (up.get(u.id) ?? e.t) < S.manIn) early++;
        }
      });
      forced += (sim.over!.extra as { tally: { forcedUp: number } }).tally.forcedUp;
      fought += who.size;
    }
    return { forced, fought, early };
  }

  it('on an old night is fought by few of the boats forced up; on a smart night by most, once the crew have got to it', () => {
    const old = fights(false), smart = fights(true);
    expect(old.forced).toBeGreaterThan(5);
    expect(smart.forced).toBeGreaterThan(5);
    expect(old.fought / old.forced).toBeLessThan(0.5);
    expect(smart.fought / smart.forced).toBeGreaterThan(0.6);
    expect(smart.early).toBe(0);
  });
});
