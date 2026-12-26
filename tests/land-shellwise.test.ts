// Veterans hear it coming (release 2, off; Brian, 28 November 2026: "approve all of these"; the design director's ruling
// DD-0236 form 3). Looks only: under a far gun's shell men on foot near where it lands go flat, each at his own moment,
// trained men before it bursts and new men a beat too late (drill.ts hears and heeds, DR.shellwise). These tests hold
// that it changes nothing in the fight, that experience alone grades it, that a mortar's bomb and a close gun's shell give
// no notice, that a man down neither slides nor fires, and that he gets up again.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, sampleTicket, withTeams } from '../src/battle/land';
import type { LandUnit } from '../src/battle/land/units';

const sig = (b: LandBattle): string => JSON.stringify({ over: b.over, t: b.t, units: b.units.map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged]) });
const LOW = new Set(['fire_prone', 'hide', 'crawl', 'observe', 'cower', 'lmg_burst', 'down']);

type Lad = { n: number; x: number; y: number; hp?: string; pose: string; fell?: number };
type Inside = {
  squads: Map<number, { u: LandUnit; men: Lad[] }>;
  hears: (by: LandUnit | undefined, x: number, y: number, l: number) => boolean;
};
const start = (on: boolean, xp?: number, seed = 5): { b: LandBattle; d: ReturnType<LandBattle['drillOn']>; in_: Inside } => {
  const b = new LandBattle(withTeams(sampleTicket('plains', 1.3, { seed, nat: { att: 'USA', def: 'GER' } })));
  if (xp !== undefined) for (const u of b.units) u.xp = xp;
  const d = b.drillOn({ sections: true, platoons: true, ...(on ? { shellwise: true } : {}) });
  return { b, d, in_: d as unknown as Inside };
};
const guns = (b: LandBattle): LandUnit => b.units.find((u) => u.kind === 'art' && !u.team)!;

interface Seen { sig: string; shells: number; near: number; low: number; later: number; slid: number; fired: number; up: number }
/** Fights the battle; of the men on foot within 40 m of each far shell, counts those lying as it lands and two seconds on. */
function watch(on: boolean, xp: number, secs = 120): Seen {
  const { b, d, in_ } = start(on, xp);
  const s: Seen = { sig: '', shells: 0, near: 0, low: 0, later: 0, slid: 0, fired: 0, up: 0 };
  type Shell = { x: number; y: number; l: number; men?: string[] };
  const air: Shell[] = [], was = new Map<string, [number, number]>();
  let seen = 0;
  while (!b.over && b.t < secs) {
    b.step();
    for (const r of d.rounds()) {
      if (r.n <= seen) continue;
      seen = r.n;
      const by = r.by !== undefined ? b.unit(r.by) : undefined;
      if (r.w === 'gun' && by?.kind === 'art' && !by.team && Math.hypot(by.x - r.x, by.y - r.y) > LAND.guns.closeAt && r.l > r.t + 1) air.push({ x: r.x, y: r.y, l: r.l });
    }
    for (const sq of in_.squads.values()) for (const m of sq.men) {
      const key = `${sq.u.id}:${m.n}`;
      if (m.hp === 'flat') { const p = was.get(key); if (p && Math.hypot(p[0] - m.x, p[1] - m.y) > 0.75) s.slid++; was.set(key, [m.x, m.y]); }
      else if (was.delete(key) && m.fell === undefined) s.up++;
    }
    const due = air.filter((a) => b.t >= a.l + (a.men ? 2 : 0) - 1e-6);
    if (!due.length) continue;
    const men = d.view().flatMap((v) => (['inf', 'mtn', 'eng'].includes(b.unit(v.id)!.kind) && !b.unit(v.id)!.team ? v.men.map((m, i) => ({ m, key: `${v.id}:${i}` })) : [])).filter((q) => q.m.r !== 'lorry' && q.m.d === undefined);
    for (const a of due) {
      if (!a.men) {
        const near = men.filter((q) => Math.hypot(q.m.x - a.x, q.m.y - a.y) < 40);
        s.shells++; s.near += near.length; s.low += near.filter((q) => LOW.has(q.m.p)).length;
        a.men = near.map((q) => q.key);
      } else { s.later += men.filter((q) => a.men!.includes(q.key) && LOW.has(q.m.p)).length; air.splice(air.indexOf(a), 1); }
    }
  }
  s.sig = sig(b);
  return s;
}

describe('veterans hear it coming (looks only)', () => {
  it('changes nothing in the fight, and trained men are down before a far shell lands, new men too late', () => {
    const raw = watch(true, 0), old = watch(true, 0.7), off = watch(false, 0.7);
    expect(old.sig).toBe(off.sig);
    for (const s of [raw, old]) { expect(s.shells).toBeGreaterThan(10); expect(s.near).toBeGreaterThan(300); expect(s.slid).toBe(0); expect(s.up).toBeGreaterThan(50); }
    // As it lands: most of the trained, under half the new. Two seconds on, the new men are down too.
    expect(old.low / old.near).toBeGreaterThan(0.7);
    expect(raw.low / raw.near).toBeLessThan(0.5);
    expect(raw.later / raw.near).toBeGreaterThan(raw.low / raw.near + 0.2);
    // Off, training shows nowhere in it.
    expect(off.low / off.near).toBeLessThan(0.5); expect(off.up).toBe(0);
  }, 400000);

  it('hears a far gun, never a mortar, a tank or a gun close by', () => {
    const { b, in_ } = start(true, 0.7), g = guns(b), x = b.field.w / 2, y = b.field.h / 2;
    g.x = x; g.y = y + 900;
    expect(in_.hears(g, x, y, b.t + 2)).toBe(true);
    expect(in_.hears(g, g.x, g.y - LAND.guns.closeAt + 5, b.t + 2)).toBe(false);
    const mor = b.units.find((u) => u.team === 'mor')!;
    expect(Math.hypot(mor.x - x, mor.y - y)).toBeGreaterThan(LAND.guns.closeAt);
    expect(in_.hears(mor, x, y, b.t + 2)).toBe(false);
    expect(in_.hears(undefined, x, y, b.t + 2)).toBe(false);
  });

  it('sends a man down in his own moment and lets him up again, drawn flat and still meanwhile', () => {
    const { b, d, in_ } = start(true, 0.7), g = guns(b);
    for (let k = 0; k < 100; k++) b.step();
    const sq = [...in_.squads.values()].find((q) => q.u.kind === 'inf' && !q.u.team && q.u.side !== g.side && q.men.some((m) => !LOW.has(m.pose)))!;
    const lad = sq.men.find((m) => !LOW.has(m.pose) && m.fell === undefined)!;
    g.x = lad.x; g.y = lad.y + (lad.y > b.field.h / 2 ? -900 : 900);
    const l = b.t + 3;
    expect(in_.hears(g, lad.x, lad.y, l)).toBe(true);
    const down: number[] = [];
    let flat = 0;
    for (let k = 0; k < 150; k++) {
      b.step();
      const low = sq.men.filter((m) => m.hp === 'flat' && m.fell === undefined);
      if (low.length) {
        down.push(b.t);
        const v = d.view().find((q) => q.id === sq.u.id)!;
        flat = Math.max(flat, low.length);
        for (const m of low.slice(0, 3)) { const o = v.men[sq.men.indexOf(m)]; expect(o.p).toBe('hide'); expect(o.v).toBe(0); expect(o.a).toBeUndefined(); }
      }
    }
    expect(flat).toBeGreaterThan(3);
    expect(down[0]).toBeLessThan(l); expect(down[0]).toBeGreaterThanOrEqual(l - 3);
  });

  it('sends men down who stand beside a mortar bomb, a while and no longer (the playtester\'s MEN15)', () => {
    /** Of the men on their feet within 5 m of a mortar bomb, how many lie a battle second and two after it burst, and how many of those are up again 7 s after. */
    const beside = (on: boolean): { sig: string; n: number; low: number; up: number } => {
      const lies = (m: Lad): boolean => m.hp === 'flat' || LOW.has(m.pose), { b, d, in_ } = start(on, undefined, 7), out = { sig: '', n: 0, low: 0, up: 0 };
      const bombs: { x: number; y: number; l: number }[] = [], due: { at: number; what: 'low' | 'up'; men: Lad[] }[] = [];
      let seen = 0;
      while (!b.over && b.t < 260) {
        b.step();
        for (const r of d.rounds()) if (r.n > seen) { seen = r.n; if (r.w === 'mortar' && r.hang === undefined) bombs.push(r); }
        for (const a of bombs.splice(0)) {
          if (b.t < a.l - 0.11) { bombs.push(a); continue; }
          const men = [...in_.squads.values()].filter((q) => ['inf', 'mtn', 'eng'].includes(q.u.kind) && !q.u.team).flatMap((q) => q.men).filter((m) => m.fell === undefined && !lies(m) && Math.hypot(m.x - a.x, m.y - a.y) < 5);
          if (men.length) { out.n += men.length; due.push({ at: a.l + 1, what: 'low', men }); }
        }
        for (const q of due.splice(0)) {
          if (b.t < q.at) { due.push(q); continue; }
          const left = q.men.filter((m) => m.fell === undefined);
          if (q.what === 'low') { const lie = left.filter((m) => lies(m)); out.low += lie.length + q.men.length - left.length; due.push({ at: q.at + 6, what: 'up', men: lie }); }
          else out.up += left.filter((m) => !lies(m)).length;
        }
      }
      out.sig = sig(b);
      return out;
    };
    const off = beside(false), on = beside(true);
    expect(on.sig).toBe(off.sig);
    expect(on.n).toBeGreaterThan(20);
    expect(on.low / on.n).toBeGreaterThan(0.6);
    expect(off.low / off.n).toBeLessThan(0.5);
    expect(on.up).toBeGreaterThan(0);
  }, 120_000);

  it('reads one experience, the same the nerve reads: less while its leaders are shot', () => {
    const { b } = start(true), u = b.units[0];
    u.xp = 0.6;
    expect(b.xpNow(u)).toBe(0.6);
    u.leadTo = b.t + 10; u.leadK = 0.5;
    expect(b.xpNow(u)).toBeCloseTo(0.3);
    const src = (f: string): string => readFileSync(f, 'utf8');
    expect(src('src/battle/land/sim.ts')).toContain('LAND.nerve.xp * this.xpNow(t)');
    expect(src('src/battle/land/drill.ts')).toContain('this.b.xpNow(u) / W.full');
  });

  it('is off unless asked, in the bridge, on the Battle rules card and in the ship list', () => {
    expect(start(false).d.shellwise).toBe(false);
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/${f}`, 'utf8');
    expect(src('Source/TheaterCommand/Battle/LandLive.cpp')).toMatch(/\{ TEXT\("shellwise"\), TEXT\("[^"]+"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoShellwise"\), false, TEXT\("TheaterLandRuleShellwise"\) \}/);
    expect(src('Source/TheaterCommand/Release2Ship.cpp')).toMatch(/\{ TEXT\("shellwise"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("shellwise"\), true, /);
    const bridge = src('Rules/land-bridge.ts');
    expect(bridge).toContain('shellwise: opts?.shellwise === true'); expect(bridge).toContain('shellwise: o.shellwise === true');
  });
});
