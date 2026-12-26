// Speed, 26 December 2026: what the sea says of a port it says of every port on the same seas, so a corps' ways over the
// water (seamarch.ts) and the danger of each voyage (navy.ts sailRisks) are worked out once for all of them. Here every
// port is asked about by itself beside it, in wars whose alliances have some four hundred ports.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { farGround } from '../src/campaign/marches';
import { crossingRisk, sailRisks, sailWay, seaReading } from '../src/campaign/navy';
import { loadGame } from '../src/campaign/save';
import { seaLook, seaMarchTo } from '../src/campaign/seamarch';
import type { Game } from '../src/campaign/types';

const war = (name: string): Game => loadGame(gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${name}.json.gz`, import.meta.url))).toString())!;

describe.each(['usa-1944-07-no-way-to-japan', 'jap-1943-08-oil-lane-shut'])('the ways by sea in %s', (name) => {
  const g = war(name), me = g.human!, ports = g.regions.filter((r) => r.port && r.seas.length);

  it('have the danger of the voyage itself, for every port', () => {
    let ways = 0;
    seaReading(g, () => {
      for (const from of ports.filter((r) => r.ctrl === me).filter((_, i) => i % 6 === 0)) {
        const risk = sailRisks(g, me, from);
        for (const to of ports) { const path = sailWay(g, me, from, to); if (path) ways++; expect(risk(to)).toBe(path ? crossingRisk(g, me, path) : -1); }
      }
    });
    expect(ways).toBeGreaterThan(500);
  }, 60_000);

  it('are the ones a port has when it is asked about alone, and none puts in where it is bound for', () => {
    const places = new Set<number>(), some = g.corps.filter((c) => !c.dead && c.nat === me && c.kind !== 'fort' && c.town === undefined && !places.has(c.reg) && !!places.add(c.reg)).filter((_, i) => i % 5 === 0);
    let orders = 0, long = 0;
    for (const c of some) {
      const ground = farGround(g, c), all = seaLook(g, c, ground);
      for (const p of ports) {
        if (ground.has(p.id)) continue;
        const m = all.to(p.id);
        expect(m, `${c.name} to ${p.name}`).toEqual(seaMarchTo(g, c, p.id, ground));
        if (!m) continue;
        orders++;
        if (m.via !== m.port) long++;
      }
    }
    expect(orders).toBeGreaterThan(200);
    // (Japan of August 1943 has few: most of its voyages beyond a month have no port to put in at.)
    expect(long).toBeGreaterThan(0);
  }, 120_000);
});
