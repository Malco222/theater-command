// Trenches (release 2, the switch "trenches"; Brian, 24 December 2026: "improving the graphics for all Lancy and air
// battles ... realistic like I'm watching a World War II movie"): the 3D field digs real trenches where a block stands dug
// in (Battle/LandTrench) and tells the drill the places in them where a man can stand and fire over the bank. The men of
// that block hold their line there, each at his own place, till it goes. Looks only: a battle ends the very same with the
// trenches told or not, and without them every man is drawn as ever.
// (The figures as his game draws them: the platoon-sized crowds are held off, and would have places for about half.)
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle } from '../src/battle/land/live';
import { DIG, DIG_GUN, Digs, type Digger, type DigSlot } from '../src/battle/land/digs';

const ROWS = {
  me: null, setup: false, platoons: false, staff: true, armour: true, cutters: true, blast: true, escort: true, trucks: true, mech: true,
  spg: true, td: true, cars: true, aa: true, light: true, tankmind: true, life: true, exits: true, sight: true, crossing: true, ownpace: true,
};

interface InMan { n: number; role: string; pose: string; cover: string; x: number; y: number; fell?: number; job?: unknown; dig?: number; pr?: unknown }
interface InSquad { u: { id: number; x: number; y: number; w: number; d: number; face: number; dug: boolean; kind: string; home: [number, number] }; men: InMan[]; phase: string; dig?: { n: number; hot: boolean } }
interface InDrill { digs: Digs<InMan> | null; squads: Map<number, InSquad>; view(): { id: number; men: { r: string; p: string; c: string; x: number; y: number; v: number; d?: number }[] }[]; leadOf(sq: InSquad, m: InMan): InMan | undefined; stands(sq: InSquad, m: InMan): boolean }
const drillOf = (L: LiveBattle): InDrill => L.drill as unknown as InDrill;
const dugIn = (L: LiveBattle): InSquad[] => [...drillOf(L).squads.values()].filter((s) => s.u.dug && s.u.kind === 'inf');

/** Places as LandTrench digs them for every block dug in: a zigzag fire trench 12 m before its middle, a second line behind, two machine gun pits out before the line, five rifle pits; openings for machine guns in the pits and every 19 m of the fire trench. */
function dug(L: LiveBattle): number[] {
  const out: number[] = [];
  let run = 0;
  for (const { u } of dugIn(L)) {
    const fy = Math.cos(u.face) < 0 ? -1 : 1, put = (l: number, a: number, what: number): void => { out.push(u.x + l, u.y + fy * a, what, run); };
    for (let l = -u.w / 2 + 2, i = 0; l < u.w / 2; l += 1.9, i++) put(l, 12 + 1.8 * Math.sin(l / 3), DIG.fire + (i % 10 === 4 ? DIG_GUN : 0));
    run++;
    for (let l = -20; l <= 20; l += 1.9) put(l, -10, DIG.support);
    run++;
    for (const l of [-u.w / 4, u.w / 4]) { for (const d of [-0.7, 0, 0.7]) put(l + d, 17.5, DIG.post + (d === 0 ? DIG_GUN : 0)); run++; }
    for (const l of [-60, -35, 5, 33, 58]) { for (const d of [-0.45, 0.45]) put(l + d, -2, DIG.pit); run++; }
  }
  return out;
}
const result = (L: LiveBattle): string => {
  const sim = L.sim;
  return JSON.stringify({ over: sim.over, t: sim.t, log: sim.log, units: sim.units.map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged]) });
};
const drawn = (L: LiveBattle): string => JSON.stringify(drillOf(L).view());

describe('the places in a trench are shared out', () => {
  const line = (n: number, y: number, what: number, run: number, x0 = 100): number[] => Array.from({ length: n }, (_, i) => [x0 + 2 * i, y, what, run]).flat();
  const man = (who: string, x: number, as: Digger<string>['as'], ...by: string[]): Digger<string> => ({ who, x, y: 100, as, by });
  const all = (): boolean => true, none = (): number => 0;

  it('takes the list as the 3D game sends it, without what lies off the field or is no place', () => {
    const D = new Digs<string>([10, 20, 0, 3, -4, 20, 0, 3, 10, 2000, 0, 3, 10, 20, 7, 3, 30, 40, 4 + DIG_GUN, 5, 7], 1000, 1000);
    expect(D.slots).toEqual([{ x: 10, y: 20, what: 0, run: 3, gun: false }, { x: 30, y: 40, what: 4, run: 5, gun: true }]);
  });

  it('puts a machine gunner in the pit made for him, his loaders beside him, and nobody twice', () => {
    const D = new Digs<string>([...line(20, 100, DIG.fire, 0), 118, 105, DIG.post, 1, 119, 105, DIG.post + DIG_GUN, 1, 120, 105, DIG.post, 1], 1000, 1000);
    const got = D.share(1, [man('r1', 104, 'rifle'), man('gun', 110, 'gun', 'l1', 'l2'), man('r2', 118, 'rifle'), man('boss', 120, 'staff')], all, none);
    expect(D.slots[got.get('gun')!]).toMatchObject({ x: 119, what: DIG.post });
    for (const l of ['l1', 'l2']) expect(D.slots[got.get(l)!].what).toBe(DIG.post);
    expect(new Set(got.values()).size).toBe(6);
    expect(D.slots[got.get('r1')!].x).toBe(104);
    expect(D.slots[got.get('r2')!]).toMatchObject({ x: 118, what: DIG.fire });
  });

  it('sends nobody far along the line, and gives the places back when the block goes', () => {
    const D = new Digs<string>(line(3, 100, DIG.fire, 0), 1000, 1000);
    expect(D.share(1, [man('far', 300, 'rifle')], all, none).size).toBe(0);
    const men = ['a', 'b', 'c', 'd'].map((w) => man(w, 102, 'rifle'));
    expect(D.share(1, men, all, none).size).toBe(3);
    expect(D.share(2, [man('z', 102, 'rifle')], all, none).size).toBe(0);
    D.leave(1);
    expect(D.share(2, [man('z', 102, 'rifle')], all, none).size).toBe(1);
  });

  it('keeps a crawl trench free for those who pass', () => {
    const D = new Digs<string>(line(5, 100, DIG.way, 0), 1000, 1000);
    expect(D.share(1, [man('a', 104, 'rifle'), man('b', 104, 'gun'), man('c', 104, 'staff')], all, none).size).toBe(0);
  });
});

describe('men dug in stand in their trenches', () => {
  for (const [key, seed] of [['prokhorovka-1943', 5], ['normandy-1944', 11]] as const) {
    it(`${key}: from the first, on their feet at the front wall, no two in one place, and as long as their block holds`, () => {
      const L = livePiece(key, seed, ROWS), D = drillOf(L), list = dug(L);
      expect(L.trenches(list)).toBe(list.length / 4);
      const slots = D.digs!.slots as DigSlot[];
      const men = (sq: InSquad): InMan[] => sq.men.filter((m) => m.fell === undefined && D.stands(sq, m));
      for (const sq of dugIn(L)) {
        const all = men(sq), at = all.filter((m) => m.dig !== undefined);
        expect(at.length / all.length, `${sq.u.id}: men with a place`).toBeGreaterThan(0.95);
        for (const m of at) expect(Math.hypot(m.x - slots[m.dig!].x, m.y - slots[m.dig!].y), `${sq.u.id}/${m.n}`).toBeLessThan(0.01);
        // (a gun's loaders are within reach of her)
        for (const m of at) if (m.pr) { const G = D.leadOf(sq, m); if (G?.dig !== undefined) expect(Math.hypot(m.x - G.x, m.y - G.y)).toBeLessThan(6); }
      }
      const seen: Record<string, number> = {};
      let held = 0, away = 0, moving = 0;
      while (!L.sim.over && L.sim.t < 90) {
        for (let k = 0; k < 10; k++) L.tick(0.1, 1);
        const has = [...D.squads.values()].flatMap((sq) => sq.men.filter((m) => m.dig !== undefined).map((m) => m.dig!));
        expect(new Set(has).size, `two in one place at ${L.sim.t}`).toBe(has.length);
        const V = new Map(D.view().map((b) => [b.id, b.men]));
        for (const sq of dugIn(L)) {
          if (Math.hypot(sq.u.x - sq.u.home[0], sq.u.y - sq.u.home[1]) > 1 || !['hold', 'fight', 'pinned'].includes(sq.phase)) continue;
          for (const o of V.get(sq.u.id) ?? []) {
            if (o.d !== undefined) continue;
            if (o.c !== 'trench') { away++; continue; }
            held++;
            seen[o.p] = (seen[o.p] ?? 0) + 1;
            if (o.v !== 0) moving++;
          }
        }
      }
      expect(moving, 'he stands').toBe(0);
      expect(held, 'some hold their trenches').toBeGreaterThan(8000);
      expect(away / (held + away), 'and hardly one is out of them').toBeLessThan(0.05);
      // (nobody aims kneeling into the wall before him, nor lies on the floor: standing to, ducked, easy, or at work)
      for (const p of ['fire_kneel', 'fire_prone', 'hide', 'wait', 'crawl', 'creep']) expect(seen[p] ?? 0, p).toBe(0);
      expect(seen.fire_stand).toBeGreaterThan(0.25 * held);
      expect(seen.idle).toBeGreaterThan(0);
      expect(seen.cower).toBeGreaterThan(0);
    }, 60_000);
  }

  it('one driven out of his place goes back to it', () => {
    const L = livePiece('normandy-1944', 11, ROWS), D = drillOf(L);
    L.trenches(dug(L));
    const sq = dugIn(L)[0], m = sq.men.find((o) => o.dig !== undefined && o.role === 'rifle' && !o.pr)!, s = D.digs!.slots[m.dig!];
    L.tick(1, 1);
    m.x = s.x + 9; m.y = s.y + 7;
    const t0 = L.sim.t;
    while (Math.hypot(m.x - s.x, m.y - s.y) > 0.3 && L.sim.t < t0 + 12) L.tick(0.1, 1);
    const t = L.sim.t - t0;
    expect(t).toBeGreaterThan(1);
    expect(t).toBeLessThan(8);
  });

  it('a block that goes leaves its trenches, and its men fight on open ground as ever', () => {
    const L = livePiece('prokhorovka-1943', 5, ROWS);
    L.trenches(dug(L));
    let gone = 0, left = 0;
    while (!L.sim.over && L.sim.t < 150) {
      L.tick(0.1, 1);
      for (const sq of dugIn(L)) if (Math.hypot(sq.u.x - sq.u.home[0], sq.u.y - sq.u.home[1]) > 31) { gone++; left += sq.men.filter((m) => m.dig !== undefined).length; }
    }
    expect(gone, 'one of them went').toBeGreaterThan(0);
    expect(left).toBe(0);
  }, 60_000);
});

// (25 December 2026: in the desert, in Italy and in China whole lines stood upright in the open to shoot, like pins in a
// bowling alley, wherever the field had dug nothing before them)
describe('men on field works with no trench before them', () => {
  it('shoot lying or on one knee, never upright, and each man always the same way', () => {
    const L = livePiece('prokhorovka-1943', 5, ROWS), D = drillOf(L), seen: Record<string, number> = {}, as = new Map<number, Set<string>>();
    while (!L.sim.over && L.sim.t < 150) {
      for (let k = 0; k < 10; k++) L.tick(0.1, 1);
      for (const sq of dugIn(L)) for (const m of sq.men) {
        if (m.fell !== undefined || m.cover !== 'works' || !['hold', 'fight'].includes(sq.phase)) continue;
        seen[m.pose] = (seen[m.pose] ?? 0) + 1;
        if (m.pose === 'fire_kneel' || m.pose === 'fire_prone') as.set(m.n, (as.get(m.n) ?? new Set()).add(m.pose));
      }
    }
    expect(seen.fire_stand ?? 0).toBe(0);
    expect(seen.fire_kneel).toBeGreaterThan(100);
    expect(seen.fire_prone).toBeGreaterThan(1.4 * seen.fire_kneel);
    expect([...as.values()].filter((s) => s.size > 1).length, 'nobody changes from one to the other').toBe(0);
  }, 60_000);
});

describe('looks only', () => {
  it('a battle ends the very same with the trenches told or not; none told, every man is drawn as ever', () => {
    const run = (tell: 'no' | 'none' | 'yes'): [string, string] => {
      const L = livePiece('normandy-1944', 11, ROWS);
      if (tell === 'none') expect(L.trenches([])).toBe(0);
      if (tell === 'yes') L.trenches(dug(L));
      while (!L.sim.over && L.sim.t < 100) L.tick(0.1, 1);
      return [result(L), drawn(L)];
    };
    const no = run('no'), none = run('none'), yes = run('yes');
    expect(yes[0]).toBe(no[0]);
    expect(none).toEqual(no);
    expect(yes[1]).not.toBe(no[1]);
  }, 90_000);
});
