// Month's end made quicker without changing a thing, on the whole-world chart (25 December 2026): what is now looked up
// once for many askers answers as asking each on its own does. Held together here on whole-world wars stirred up at
// random: fleets at sea everywhere, air groups on any field, wars declared, provinces changing hands between two looks.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { groupOverSea, groupsOverSeas } from '../src/campaign/air';
import { besideOf } from '../src/campaign/beside';
import { colonyLarder, colonyLarders } from '../src/campaign/exile';
import { createGame, setWar } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { baseTargets, canSailTo, convoySteps, sailWay, sailsFrom, seaOdds, seaReading } from '../src/campaign/navy';
import { skiesOver } from '../src/campaign/pacific';
import { startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';
import { WHERES } from '../src/campaign/wheres';
import theatres from '../data/campaign/theatres.json';

/** A small steady stream of numbers, so the stirring is the same every run. */
const stream = (seed: number) => () => ((seed = (Math.imul(seed, 1103515245) + 12345) >>> 0) / 2 ** 32);

function stirred(seed: number): { g: Game; rnd: () => number; nats: string[] } {
  const g = startOpen(createGame(seed, null)), rnd = stream(seed);
  const nats = Object.keys(g.nations).filter((n) => g.nations[n].alive);
  const some = <T>(xs: T[]): T => xs[Math.floor(rnd() * xs.length)];
  for (let k = 0; k < 25; k++) { const a = some(nats), b = some(nats); if (a !== b) setWar(g, a, b); }
  for (const f of g.fleets) {
    f.zone = Math.floor(rnd() * g.seas.length);
    f.stance = rnd() < 0.8 ? 'patrol' : 'port';
    if (rnd() < 0.2) f.ships = { ...f.ships, bb: f.ships.bb + 30 };
  }
  const ports = g.regions.filter((r) => r.port);
  for (const f of g.airFleets) if (f.ship === undefined && rnd() < 0.5) f.base = some(ports).id;
  for (const z of g.seas) for (const id of z.coast) if (rnd() < 0.15) g.sky[id] = { nat: some(nats), turn: g.turn - Math.floor(rnd() * 4) };
  return { g, rnd, nats };
}

describe('month speed, the whole world', () => {
  const { g, rnd, nats } = stirred(7);

  it('the plain lists of who lies beside whom are the chart\'s own, in its order', () => {
    const { from, to } = besideOf(g.regions);
    expect(from.length).toBe(g.regions.length + 1);
    for (const r of g.regions) expect([...to.subarray(from[r.id], from[r.id + 1])]).toEqual(r.nb);
  });

  it('every sea\'s closing and risk inside a reading are the ones asked afresh', () => {
    let shut = 0, risky = 0;
    for (const nat of nats) {
      const inside = seaReading(g, () => g.seas.map((z) => seaOdds(g, z.id, nat)));
      for (const z of g.seas) {
        const alone = seaOdds(g, z.id, nat);
        expect(inside[z.id]).toEqual(alone);
        if (alone.shut) shut++;
        if (alone.risk > 0) risky++;
      }
    }
    expect(shut).toBeGreaterThan(0);
    expect(risky).toBeGreaterThan(0);
  });

  it('the air groups over sea after sea are those each group gives alone, in their order', () => {
    let seen = 0;
    for (const z of g.seas) {
      const S = skiesOver(g, z.id);
      if (!S) continue;
      const alone = g.airFleets.map((f) => ({ nat: f.nat, n: groupOverSea(g, f, z.id, S) })).filter((x) => x.n > 0);
      expect(groupsOverSeas(g, S)(z.id)).toEqual(alone);
      seen += alone.length;
    }
    expect(seen).toBeGreaterThan(0);
  });

  it('what a country sees is walked afresh whenever what it looks out from has moved', () => {
    const viewers = nats.filter((n) => g.corps.some((c) => c.nat === n && !c.dead)).slice(0, 12);
    let changed = 0;
    for (let k = 0; k < 6; k++) {
      // (The same game on a chart of its own: nothing kept from an earlier look.)
      const copy = structuredClone(g);
      for (const v of viewers) {
        const now = sightOf(g, v);
        expect(now).toEqual(sightOf(copy, v));
        expect(sightOf(g, v)).toEqual(now);
      }
      const was = viewers.map((v) => sightOf(g, v).join(''));
      for (let j = 0; j < 40; j++) g.regions[Math.floor(rnd() * g.regions.length)].ctrl = nats[Math.floor(rnd() * nats.length)];
      viewers.forEach((v, i) => { if (sightOf(g, v).join('') !== was[i]) changed++; });
    }
    expect(changed).toBeGreaterThan(0);
  });

  it('a convoy has a way from a harbour to another exactly where one is found for that pair alone', () => {
    // (The fourth round: sailsFrom counts the seas from a harbour once for every harbour asked about; sailWay finds one way.)
    const ports = g.regions.filter((r) => r.port && r.seas.length > 0);
    let ways = 0, none = 0;
    const tried = (inside: boolean, nat: string, from: (typeof ports)[number]): void => {
      const ask = (): void => {
        const sails = sailsFrom(g, nat, from);
        for (const to of ports) {
          if (to === from) continue;
          const way = sailWay(g, nat, from, to) !== null;
          expect(sails(to)).toBe(way);
          if (way) ways++; else none++;
        }
      };
      if (inside) seaReading(g, ask); else ask();
    };
    const sailors = nats.filter((n) => g.nations[n].atWar.length > 0 && ports.some((p) => p.ctrl === n));
    expect(sailors.length).toBeGreaterThan(3);
    for (const nat of sailors.slice(0, 12)) {
      const own = ports.filter((p) => p.ctrl === nat);
      for (let k = 0; k < 3; k++) tried(true, nat, own[Math.floor(rnd() * own.length)]);
    }
    for (const nat of sailors.slice(0, 3)) tried(false, nat, ports.find((p) => p.ctrl === nat)!);
    expect(ways).toBeGreaterThan(0);
    expect(none).toBeGreaterThan(0);
  });

  it('the fewest seas from a harbour are counted alike inside a sea reading and outside one', () => {
    const ports = g.regions.filter((r) => r.port && r.seas.length > 0);
    let shutOut = 0;
    for (const nat of nats.filter((n) => g.nations[n].atWar.length > 0).slice(0, 10)) {
      const from = ports.find((p) => p.ctrl === nat);
      if (!from) continue;
      const alone = convoySteps(g, nat, from);
      const inside = seaReading(g, () => convoySteps(g, nat, from));
      expect([...inside.steps]).toEqual([...alone.steps]);
      expect([...inside.prev]).toEqual([...alone.prev]);
      if (alone.steps.some((x) => x === 0)) shutOut++;
    }
    expect(shutOut).toBeGreaterThan(0);
  });

  it('the harbours a fleet could move to are those it could sail to one by one', () => {
    let some = 0;
    for (const f of g.fleets.slice(0, 40)) {
      const to = baseTargets(g, f);
      for (const r of to) expect(canSailTo(g, f, r)).toBe(true);
      const cut = g.regions.filter((r) => r.port && r.seas.length > 0 && !canSailTo(g, f, r)).map((r) => r.id);
      expect(to.some((r) => cut.includes(r.id))).toBe(false);
      some += to.length;
    }
    expect(some).toBeGreaterThan(0);
  });

  it('the colonies that feed their own garrisons are found for all countries as for each', () => {
    const all = colonyLarders(g);
    for (const nat of nats) expect(all(nat)).toEqual(colonyLarder(g, nat));
  });

  it('a staff\'s offensives can stand on the main fronts and in every theatre of the list', () => {
    const n = Object.values(theatres as Record<string, unknown>).filter((t) => typeof t !== 'string').length;
    expect(WHERES).toEqual(['', ...Array.from({ length: n }, (_, k) => `:t${k}`)]);
  });
});
