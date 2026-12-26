// A strike on ships in a harbor flown by the player (release 2, the row flyShips; AIR-SCENE.md item 216). Brian, 24
// November 2026: "i want every air battle playable". Pearl Harbor and Midway have stages of their own; every other harbor
// of the world is laid on its province's own coast (src/battle/air/harbours.ts). And the raid card's chance under the fog
// on raids, which its worst end alone used to stand for (airwar.ts chanceRange): the air battle tester found "0%" on
// strikes that were won 20 times in 58.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { AIR } from '../src/campaign/air';
import { groundOf } from '../src/battle/air/ground';
import { harbourFor, KIND, moorAll, NEAR, withBay } from '../src/battle/air/harbours';
import { flyKinds } from '../src/battle/air/ticket';
import { setRaidFog } from '../src/campaign/airfog';
import { chanceRange } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { loadGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, previewRaid, raidTargetsFor, stepAI } from '../src/campaign/turn';
import type { Game, ShipClass } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Pt = [number, number];
/** The ships of the 3D game, longest and broadest of each class (metres). */
const LONG: Record<ShipClass, number> = { cv: 260, bb: 250, ca: 200, dd: 115, ss: 90 } as Record<ShipClass, number>;
const WIDE: Record<ShipClass, number> = { cv: 36, bb: 34, ca: 22, dd: 12, ss: 8 } as Record<ShipClass, number>;
const fleet = (cv: number, bb: number, ca: number, dd: number, ss: number): Record<ShipClass, number> => ({ cv, bb, ca, dd, ss }) as Record<ShipClass, number>;

const box = (x: number, y: number, long: number, wide: number, face: number): Pt[] => {
  const s = Math.sin(face), c = Math.cos(face);
  return ([[-1, -1], [1, -1], [1, 1], [-1, 1]] as Pt[]).map(([a, b]) => [x + (s * a * long + c * b * wide) / 2, y + (c * a * long - s * b * wide) / 2]);
};
/** Whether two boxes overlap (by the four directions of their sides). */
const touch = (P: Pt[], Q: Pt[]): boolean => {
  for (const R of [P, Q]) {
    for (let i = 0; i < 2; i++) {
      const n: Pt = [R[i + 1][1] - R[i][1], R[i][0] - R[i + 1][0]], p = P.map((a) => n[0] * a[0] + n[1] * a[1]), q = Q.map((a) => n[0] * a[0] + n[1] * a[1]);
      if (Math.max(...p) < Math.min(...q) || Math.max(...q) < Math.min(...p)) return false;
    }
  }
  return true;
};
const onLand = (land: Pt[][], [x, y]: Pt): boolean => {
  let dry = false;
  for (const ring of land) {
    for (let i = 0, j = ring.length - 1; i < ring.length; j = i++) {
      const a = ring[i], b = ring[j];
      if ((a[1] > y) !== (b[1] > y) && x < ((b[0] - a[0]) * (y - a[1])) / (b[1] - a[1]) + a[0]) dry = !dry;
    }
  }
  return dry;
};

/** The first day of the war on the whole world's chart, as the campaign starts it. */
const WORLD: Game = (() => {
  const TC = (globalThis as any).TC;
  TC.start({ human: 'JAP', view: 'grand', seed: 7, world: true });
  return loadGame(TC.save().text)!;
})();

/** What is wrong with a harbor laid for these ships: nothing, or a line for each fault. */
function faults(target: number, ships: Record<ShipClass, number>): string[] | null {
  const h = harbourFor(WORLD, target, ships, (target * 0.7) % 6.28);
  if (!h) return null;
  const name = WORLD.regions[target].name, out: string[] = [], land = withBay(groundOf(WORLD, target, h.at, NEAR), h).land as Pt[][];
  const list = (['cv', 'bb', 'ca', 'dd', 'ss'] as ShipClass[]).flatMap((c) => Array.from({ length: ships[c] }, () => c));
  const at = moorAll(h, list).map((m, k) => ({ x: m.x, y: m.y, half: LONG[list[k]] / 2, box: box(m.x, m.y, LONG[list[k]], WIDE[list[k]], m.face) }));
  if (at.length !== list.length) out.push(`${name}: ${at.length} of ${list.length} ships moored`);
  const works = h.place.yard.filter((r) => r[7] === KIND.pier || r[7] === KIND.mole).map((r) => ({ x: r[0], y: r[1], half: r[3] / 2, box: box(r[0], r[1], r[3], r[4], (r[6] * Math.PI) / 180) }));
  at.forEach((s, k) => {
    if ([...s.box, [s.x, s.y] as Pt].some((p) => onLand(land, p))) out.push(`${name}: ship ${k + 1} aground`);
    const near = (o: { x: number; y: number; half: number }) => Math.hypot(o.x - s.x, o.y - s.y) < o.half + s.half + 40;
    if (works.some((w) => near(w) && touch(s.box, w.box))) out.push(`${name}: ship ${k + 1} on a pier or a breakwater`);
    if (at.slice(0, k).some((o) => near(o) && touch(s.box, o.box))) out.push(`${name}: ship ${k + 1} in another`);
  });
  for (const t of h.place.tanks) if (!onLand(land, [t[0], t[1]])) out.push(`${name}: an oil tank in the water`);
  for (const r of h.place.yard) if (r[7] === KIND.apron && !onLand(land, [r[0], r[1]])) out.push(`${name}: the quayside in the water`);
  return out;
}

afterEach(() => { flyKinds([]); });

describe('a harbor on its own coast', () => {
  const ports = WORLD.regions.filter((r) => r.port).map((r) => r.id);

  it('every port of the world has a bay for a fleet of twenty: nobody aground, on a breakwater or in another', () => {
    const laid = ports.map((t) => faults(t, fleet(1, 2, 4, 10, 3)));
    expect(laid.flatMap((x) => x ?? [])).toEqual([]);
    // (a handful lie up a river too narrow for a raid)
    expect(laid.filter((x) => x === null).length).toBeLessThanOrEqual(10);
    expect(ports.length).toBeGreaterThan(550);
  }, 120_000);

  it('for two ships and for eighty-five as well', () => {
    const some = ports.filter((_, k) => k % 6 === 0);
    expect(some.flatMap((t) => faults(t, fleet(0, 0, 1, 1, 0)) ?? [])).toEqual([]);
    expect(some.flatMap((t) => faults(t, fleet(7, 6, 14, 44, 14)) ?? [])).toEqual([]);
  }, 120_000);

  it('the same province has the same harbor each time, by the name of its real naval port', () => {
    const at = (name: string) => harbourFor(WORLD, WORLD.regions.find((r) => r.name === name)!.id, fleet(1, 2, 4, 10, 3), 1)!;
    expect(JSON.stringify(at('Apulia').place)).toBe(JSON.stringify(at('Apulia').place));
    expect(at('Apulia').place.port).toBe('Taranto');
    expect(at('Naples').place.port).toBe('Naples');
    const kinds = new Set(at('Apulia').place.yard.map((r) => r[7]));
    for (const k of [KIND.shed, KIND.apron, KIND.pier, KIND.mole, KIND.crane, KIND.light]) expect(kinds.has(k)).toBe(true);
  });

  it('a raid in Asia is fought over its own coast, not over endless inland country', () => {
    // (until 26 December 2026 the board there was land from edge to edge: no Tokyo Bay, no sea off Manila)
    for (const name of ['Manila', 'Formosa', 'Kanto', 'Hiroshima', 'Singapore']) {
      const r = WORLD.regions.find((x) => x.name === name);
      if (!r) continue;
      const UNIT = AIR.kmPerUnit * 1000;
      const ground = groundOf(WORLD, r.id, (x, y) => [50_000 + (x - r.x) * UNIT, 70_000 - (y - r.y) * UNIT]);
      let dry = 0, wet = 0;
      for (let x = 2_500; x < 100_000; x += 5_000) for (let y = 2_500; y < 100_000; y += 5_000) onLand(ground.land as Pt[][], [x, y]) ? dry++ : wet++;
      expect(dry, name).toBeGreaterThan(20);
      expect(wet, name).toBeGreaterThan(20);
    }
  });
});

describe('the raid card where nobody has scouted the target', () => {
  /** Britain at war with Germany in September 1939, fog on raids on, at the opening of the player's month. */
  const g: Game = (() => {
    const w = startOpen(createGame(7, 'UK'));
    setWar(w, 'UK', 'GER');
    setRaidFog(w, true);
    for (let k = 0; !humanUp(w) && k < 200; k++) stepAI(w);
    beginHuman(w);
    return w;
  })();

  it('gives the chance from its worst to its best, and one figure where the place is in sight', () => {
    const S = sightOf(g, 'UK');
    let ranges = 0;
    for (const { id } of raidTargetsFor(g, 'bomb')) {
      const p = previewRaid(g, 'bomb', id);
      if (p.why) continue;
      const c = chanceRange(p);
      if (S[id] === SIGHT.full) { expect(c).toBeNull(); continue; }
      if (!c) continue;
      ranges++;
      // (the staff's own figure, which it decides by, is the lower end as before)
      expect(c.top).toBeGreaterThan(p.success);
      expect(c.says).toMatch(/^\d+ to \d+%$/);
      expect(c.verdict).toMatch(/[Nn]ot scouted/);
    }
    expect(ranges).toBeGreaterThan(0);
  });
});
