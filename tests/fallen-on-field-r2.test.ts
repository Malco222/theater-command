// What a battle fought on the field cost a corps is what the campaign books (game.ts fellThere, fallenOnField). The land
// battles' playtest of 26 December 2026, ODD3-3: at Tungkun 7,291 of 7,500 men fell and the campaign booked 4,500; at
// Battambang a corps died to the last man and came back with four men in ten. Here: a corps wiped out is struck off and
// its men are counted; one that lost 87 in 100 in a won battle has the thirteen left; a side that holds its ground keeps
// its last corps; and a battle the staffs settle costs what it always did.
import { describe, expect, it } from 'vitest';
import { addCorps, createGame, men, removeCorps, resolveBattle } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import type { AttackOpts } from '../src/campaign/game';
import type { Corps, Game, Region } from '../src/campaign/types';

/** Two German corps of one division at Neumark, and two Polish ones at Poznan. */
function field(): { g: Game; target: Region; att: Corps[]; def: Corps[] } {
  const g = startOpen(createGame(3, null));
  const target = g.byName['Poznan'], from = g.byName['Neumark'];
  for (const r of [target, from]) for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
  const def = [1, 2].map((n) => addCorps(g, 'POL', `Line ${n}`, 'inf', 1, target.id, {})), att = [1, 2].map((n) => addCorps(g, 'GER', `Storm ${n}`, 'inf', 1, from.id, {}));
  for (const c of [...def, ...att]) { c.supplied = true; c.ap = c.apMax; }
  return { g, target, att, def };
}
const bill = (cs: [Corps, number][]): Record<number, number> => Object.fromEntries(cs.map(([c, n]) => [c.id, n]));
const fight = (f: ReturnType<typeof field>, fought: number, a: [number, number], d: [number, number]) =>
  resolveBattle(f.g, f.att, f.target, { fought, field: { corps: bill([[f.att[0], a[0]], [f.att[1], a[1]], [f.def[0], d[0]], [f.def[1], d[1]]]), att: (a[0] + a[1]) / 2, def: (d[0] + d[1]) / 2, whole: true } } as AttackOpts);

describe('the dead of a battle he fought', () => {
  it('a corps that died to the last man on the field is gone, and its men are in the count', () => {
    const f = field(), had = f.att.map(men), rep = fight(f, 0.7, [1, 0.3], [0.1, 0.1]);
    expect(rep.taken).toBe(false);
    expect(f.att.map((c) => !!c.dead)).toEqual([true, false]);
    expect(f.g.corps.includes(f.att[0])).toBe(false);
    expect([rep.attackers[0].fate, rep.attackers[0].lost]).toEqual(['destroyed', had[0]]);
    expect(rep.attLost).toBe(rep.attackers[0].lost + rep.attackers[1].lost);
    expect(f.g.stories.fallen.at(-1)).toMatchObject({ name: 'Storm 1', how: 'destroyed', by: 'POL' });
  });

  it('a corps that lost 87 men in 100 in a battle he won has the thirteen left', () => {
    const f = field(), had = men(f.att[0]), rep = fight(f, 1.6, [0.87, 0.1], [0.5, 0.5]);
    expect(rep.taken).toBe(true);
    expect(rep.attackers[0].lost / had).toBeCloseTo(0.87, 2);
    expect(f.att[0].dead).toBeFalsy();
  });

  it('who holds the ground keeps his last corps on it, however few they are', () => {
    const f = field(), rep = fight(f, 0.7, [0.3, 0.3], [1, 1]);
    expect(rep.taken).toBe(false);
    expect(f.def.filter((c) => !c.dead)).toHaveLength(1);
    expect(men(f.def.find((c) => !c.dead)!)).toBeGreaterThan(0);
  });

  it('a battle the staffs settle never costs an attacker more than six men in ten', () => {
    const f = field(), had = f.att.map(men), rep = resolveBattle(f.g, f.att, f.target, { fought: 0.05 });
    rep.attackers.forEach((u, i) => expect(u.lost / had[i]).toBeLessThanOrEqual(0.6 + 1e-3));
    expect(f.att.some((c) => c.dead)).toBe(false);
  });
});
