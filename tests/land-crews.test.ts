// The crews of support weapons (release 2; the rows `teams` and `atguns`): asked by the computer opponent's tests of 23
// December 2026, in which machine-gun teams never kept up with their own foot in a forest, and a battery under mortar
// bombs fired on as if nothing fell on it. These tests hold that men who carry their weapon go through woods as men on
// foot do, that crews under bombs and shells keep their heads down (LAND.crews), and that nothing of it is there without
// the rows.
import { describe, expect, it } from 'vitest';
import { LAND, PRACTICE_GROUNDS, practiceTicket, type LandPlace, type LandUnit } from '../src/battle/land';
import { liveTicket } from '../src/battle/land/live';
import { GROUNDS } from '../src/battle/land/field';
import { ownTeams } from '../src/battle/land/own-teams';
import type { LandBattle } from '../src/battle/land/sim';
import type { FieldTicket, ForceTicket } from '../src/battle/core/types';

const ON = { stand: true, facing: true, teams: true, atguns: true, sight: true, ownkit: true, pierce: true } as const;
/** A practice battle in which every infantry division has anti-tank guns, and each side a division of artillery. */
const ticket = (): FieldTicket<LandPlace> => {
  const t = practiceTicket(PRACTICE_GROUNDS.find((p) => p.terrain === 'plains')!, { seed: 5, nat: { att: 'GER', def: 'SOV' } });
  const kit = (fs: ForceTicket[]): ForceTicket[] => fs.map((f, i) => ({ ...f, ...(i === fs.length - 1 ? { kind: 'art' } : {}), kit: { ...f.kit, atGuns: true } }));
  return ownTeams({ ...t, att: { ...t.att, forces: kit(t.att.forces) }, def: { ...t.def, forces: kit(t.def.forces) } }).ticket;
};
const open = (o: object = {}): LandBattle => liveTicket(ticket(), { me: null, ...ON, ...o }).sim;
const first = (b: LandBattle, f: (u: LandUnit) => boolean): LandUnit => { const u = b.units.find(f); expect(u).toBeDefined(); return u!; };
/** The rule's own two doors: a strike on a crew, and a blow of it. */
type Inside = { shelled(u: LandUnit, t: LandUnit): void; blow(u: LandUnit, t: LandUnit): { dmg: number }; march(u: LandUnit): void };
const inside = (b: LandBattle): Inside => b as unknown as Inside;

/** Metres a second a block makes in a wood that covers the whole field, over ten seconds of marching. */
function inWoods(b: LandBattle, u: LandUnit): number {
  b.field.ground.fill(GROUNDS.indexOf('woods'));
  for (const o of b.units) if (o !== u) o.state = 'gone';
  u.x = b.field.w / 2; u.y = b.field.h / 2; u.face = 0;
  u.order = { kind: 'move', x: u.x, y: u.y + 300 }; u.path = [[u.x, u.y + 300]]; u.state = 'steady';
  const y0 = u.y;
  for (let i = 0; i < 100; i++) (b as unknown as { move(u: LandUnit): void }).move(u);
  return (u.y - y0) / (100 * 0.1);
}

describe('men who carry their weapon', () => {
  it('go through woods at the pace of men on foot, and a gun on its wheels does not', () => {
    for (const team of ['mg', 'mor', 'atg'] as const) {
      const b = open(), v = inWoods(b, first(b, (u) => u.team === team));
      expect(v / LAND.teams[team].speed, team).toBeCloseTo(LAND.pace[team === 'atg' ? 'guns' : 'foot'].woods, 1);
    }
  });

  it('go as they always did without the rule', () => {
    const b = open({ teams: false }), v = inWoods(b, first(b, (u) => u.team === 'mg'));
    expect(v / LAND.teams.mg.speed).toBeCloseTo(LAND.pace.guns.woods, 1);
  });
});

describe('crews under bombs and shells', () => {
  /** What a crew's blow weighs just after it was struck by 'by', as a share of the same blow unstruck. */
  const share = (o: object, crew: (u: LandUnit) => boolean, by: (u: LandUnit) => boolean, heavy = 1): number => {
    const dmg = [false, true].map((struck) => {
      const b = open(o), t = first(b, crew), foe = (f: (u: LandUnit) => boolean) => first(b, (u) => u.side !== t.side && f(u));
      const u = foe(by);
      u.power0 = t.power0 * LAND.crews.bite * heavy; u.str = u.str0;
      if (struck) inside(b).shelled(u, t);
      return inside(b).blow(t, foe((x) => x.kind === 'inf')).dmg;
    });
    return dmg[1] / dmg[0];
  };
  const mortar = (u: LandUnit) => u.team === 'mor', guns = (u: LandUnit) => u.kind === 'art' && !u.team;

  it('keep their heads down: their own fire weakens, the more the heavier what falls on them', () => {
    for (const team of ['mg', 'mor', 'atg'] as const) for (const by of [mortar, guns]) {
      expect(share({}, (u) => u.team === team, by), team).toBeCloseTo(1 - LAND.crews.fire, 5);
      expect(share({}, (u) => u.team === team, by, 0.5), team).toBeCloseTo(1 - LAND.crews.fire / 2, 5);
      expect(share({}, (u) => u.team === team, by, 9), team).toBeCloseTo(1 - LAND.crews.fire, 5);
    }
  });

  it('only crews, only under bombs and shells, and only with the rows on', () => {
    expect(share({}, (u) => u.kind === 'inf', mortar)).toBe(1);
    expect(share({}, guns, guns)).toBe(1);
    expect(share({}, (u) => u.team === 'mg', (u) => u.kind === 'inf')).toBe(1);
    expect(share({ teams: false }, (u) => u.team === 'mg', mortar)).toBe(1);
  });

  it('are at their weapons again soon after the last of it', () => {
    const b = open(), t = first(b, (u) => u.team === 'atg'), u = first(b, (x) => x.side !== t.side && mortar(x));
    inside(b).shelled(u, t);
    expect(t.downTo).toBeCloseTo(b.t + LAND.crews.secs, 3);
  });
});
