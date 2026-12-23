// Machine-gun teams in the line (release 2, the row `teams` with line of sight on; LAND.teamLine). Brian, 23 December
// 2026, 14:06Z: "are their mortar and machine gun teams?", "i havent seen them yet". Watched through his own battle of
// Voronezh, most of the defence's teams stood 250 m back with houses before them, saw nobody, and then all went to the
// one block first in a fight. These tests hold that each stands in the line beside its own division, where the ground lies
// open before it, or, where the line runs through a town, in a nest in the houses just before it; that no two go to one
// block, and none across the field; and that without the rule nothing moves.
import { describe, expect, it } from 'vitest';
import { LAND, PRACTICE_GROUNDS, practiceTicket, type LandPlace, type LandUnit } from '../src/battle/land';
import { liveTicket } from '../src/battle/land/live';
import { GROUNDS, coverAt } from '../src/battle/land/field';
import { ownTeams } from '../src/battle/land/own-teams';
import type { FieldTicket, Side } from '../src/battle/core/types';

const SIDES: Side[] = ['att', 'def'];
const ON = { stand: true, facing: true, teams: true, sight: true, ownkit: true, pierce: true } as const;
const ticket = (terrain: string, seed = 5): FieldTicket<LandPlace> =>
  ownTeams(practiceTicket(PRACTICE_GROUNDS.find((p) => p.terrain === terrain)!, { seed, nat: { att: 'GER', def: 'SOV' } })).ticket;
const open = (terrain: string, o: object = {}, seed = 5) => liveTicket(ticket(terrain, seed), { me: null, ...ON, ...o });
const mgs = (us: readonly LandUnit[], s?: Side) => us.filter((u) => u.team === 'mg' && (!s || u.side === s));

describe('machine-gun teams in the line', () => {
  it.each(['plains', 'hills', 'forest', 'urban'])('each starts beside its own division at the front, never on another block: %s', (terrain) => {
    const { sim } = open(terrain);
    let n = 0;
    for (const s of SIDES) for (const u of mgs(sim.units, s)) {
      const line = sim.ownLine(u), dir = s === 'att' ? 1 : -1;
      const front = dir > 0 ? Math.max(...line.map((p) => p.y + p.d / 2)) : Math.min(...line.map((p) => p.y - p.d / 2));
      const behind = dir * (front - u.y), [lo, hi] = LAND.teamLine.lay[s];
      const nest = s === 'def' && LAND.atguns.cover.includes(coverAt(sim.field, u.x, u.y)) ? LAND.teamLine.nest.ahead : hi;
      expect(behind, `${s} ${u.id}`).toBeGreaterThanOrEqual(-nest - 1);
      expect(behind, `${s} ${u.id}`).toBeLessThanOrEqual(-lo + 1);
      expect(u.x).toBeGreaterThanOrEqual(Math.min(...line.map((p) => p.x - p.w / 2)) - u.w - 1);
      expect(u.x).toBeLessThanOrEqual(Math.max(...line.map((p) => p.x + p.w / 2)) + u.w + 1);
      for (const o of sim.units) if (o !== u) expect(Math.abs(o.x - u.x) < (o.w + u.w) / 2 && Math.abs(o.y - u.y) < (o.d + u.d) / 2, `${u.id} on ${o.id}`).toBe(false);
      n++;
    }
    expect(n).toBeGreaterThanOrEqual(2);
  });

  it('takes a nest in the houses where the line runs through a town, and only there', () => {
    // (a field that is all houses, and the same all open ground, the armies drawn up alike)
    const ahead = (cover: 'buildings' | 'open'): number[] => {
      const { sim } = open('plains', { teams: false, me: 'def', setup: true }), f = sim.field;
      f.ground.fill(GROUNDS.indexOf(cover));
      sim.teamsRule = true;
      sim.siteTeams();
      // (his own ground reaches as far as his nests, so he can pick one up and set it down where it stood)
      for (const u of mgs(sim.units, 'def')) expect(sim.placeWhy(u, u.x, u.y), `team ${u.id}`).toBeNull();
      return mgs(sim.units, 'def').map((u) => Math.min(...sim.ownLine(u).map((p) => p.y - p.d / 2)) - u.y);
    };
    for (const d of ahead('open')) expect(d).toBeLessThanOrEqual(1);
    const town = ahead('buildings');
    expect(town.length).toBeGreaterThan(0);
    for (const d of town) { expect(d).toBeGreaterThan(0); expect(d).toBeLessThanOrEqual(LAND.teamLine.nest.ahead + 1); }
  });

  it('moves nobody without line of sight, or without the rule', () => {
    const at = (o: object) => JSON.stringify(open('plains', o).sim.units.map((u) => [u.id, u.x, u.y, u.face]));
    const none = at({ teams: false });
    expect(at({ sight: false })).toBe(none);
    expect(at({})).not.toBe(none);
    // (only the machine guns: the mortars throw over their own men from where they stood)
    const was = new Map(open('plains', { teams: false }).sim.units.map((u) => [u.id, u]));
    for (const u of open('plains').sim.units) if (u.team !== 'mg') expect([u.x, u.y]).toEqual([was.get(u.id)!.x, was.get(u.id)!.y]);
  });

  it('puts his own there too, and lets him move them before the battle', () => {
    const live = liveTicket(ticket('plains'), { me: 'def', setup: true, ...ON });
    const u = mgs(live.sim.units, 'def')[0], line = live.sim.ownLine(u);
    expect(u.y - Math.min(...line.map((p) => p.y - p.d / 2))).toBeLessThanOrEqual(-LAND.teamLine.lay.def[0] + 1);
    let moved = false;
    for (let dx = 40; dx < 400 && !moved; dx += 20) if (live.sim.placeWhy(u, u.x + dx, u.y + 60) === null) moved = live.order({ do: 'land:place', units: [u.id], x: u.x + dx, y: u.y + 60 } as never);
    expect(moved).toBe(true);
  });

  it('sends each only behind foot of its own part of the front, and no two to one block', () => {
    let sent = 0;
    for (const seed of [5, 6, 7]) {
      const { sim } = open('hills', {}, seed), was = new Map<number, string>();
      while (!sim.over && sim.t < 400) {
        sim.step();
        for (const u of mgs(sim.units)) {
          const o = u.order, key = o ? `${o.x},${o.y}` : '';
          if (o?.kind !== 'move' || was.get(u.id) === key) { was.set(u.id, key); continue; }
          was.set(u.id, key); sent++;
          expect(Math.abs(o.x! - u.x), `team ${u.id} at ${sim.t.toFixed(0)} s`).toBeLessThanOrEqual(LAND.teamLine.across + 10);
          for (const q of mgs(sim.units, u.side)) if (q !== u && q.order?.kind === 'move') expect(Math.hypot(q.order.x! - o.x!, q.order.y! - o.y!), `teams ${u.id} and ${q.id}`).toBeGreaterThan(40);
        }
      }
    }
    expect(sent).toBeGreaterThan(0);
  });
});
