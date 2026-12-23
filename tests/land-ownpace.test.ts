// Each man his own spacing and pace (release 2; Brian, 22 December 2026, 16:49Z: "i want each person to feel like their
// own person and not unified group running with the same look and feel"). Drill.ownpace, looks only (ruling 217): uneven
// gaps along a squad's line, no file ruled straight, and each man on the move at a pace of his own, falling back his own
// few metres and closing up again in his own time.
//
// What must hold: the battle is the same with the switch on, off and absent; off, view() is the same as without the
// switch, step for step; on, the men of a squad on the move go at paces further apart than before, and stand at less even
// gaps; none is left behind by it, no two are crowded together more than a little oftener, and the feed the 3D game reads
// does not grow by more than a few parts in a hundred.
import { describe, expect, it } from 'vitest';
import { livePiece, type LiveBattle, type LiveOpts } from '../src/battle/land/live';
import type { LandBattle } from '../src/battle/land/sim';
import type { MenBlock, MenOut } from '../src/battle/land/drill';

/** The looks the game ships with that touch how a squad moves. */
const SHIPPED = { platoons: true, book: true, life: true, bearers: false, smoke: false, scars: false, mud: false, blast: true, escort: true, exits: true, fallen: true, tankmind: true };
const ON_FOOT = new Set(['walk', 'run', 'advance', 'creep']);
const NOT_FOOT = new Set(['tank', 'gun', 'lorry', 'hmg', 'mortar']);
/** Battle seconds fought: Prokhorovka's foot cross the open and close with the enemy in them. */
const FOR = 60;

const sig = (b: LandBattle): string => JSON.stringify({ t: b.t, over: b.over ?? null, units: b.units.map((u) => [u.id, u.x, u.y, u.figures, u.str, u.state]) });
const mean = (a: number[]): number => a.reduce((s, v) => s + v, 0) / Math.max(1, a.length);
/** How uneven some numbers are: their spread as a share of their middle. */
const uneven = (a: number[]): number => { const m = mean(a); return Math.sqrt(mean(a.map((v) => (v - m) ** 2))) / m; };

interface Run { L: LiveBattle; views: string[]; feed: number; gaps: number[]; paces: number[]; crowded: number; men: number; behind: number }

/** Watches the squads on the move, once a second: how uneven their gaps and paces are, who is crowded, who is left behind. */
function make(ownpace: boolean | undefined, keep: boolean): Run {
  const L = livePiece('prokhorovka-1943', 5, { ...SHIPPED, ...(ownpace === undefined ? {} : { ownpace }) } as LiveOpts);
  const r: Run = { L, views: [], feed: 0, gaps: [], paces: [], crowded: 0, men: 0, behind: 0 };
  const drill = L.drill as unknown as { view(as?: string): MenBlock[] }, orig = drill.view.bind(drill);
  let n = 0;
  drill.view = (as?: string): MenBlock[] => {
    const out = orig(as);
    if (keep) r.views.push(JSON.stringify(out));
    if (++n % 10) return out;
    for (const b of out) {
      const u = L.sim.unit(b.id), squads = new Map<number, MenOut[]>();
      for (const m of b.men) {
        if (m.lv || NOT_FOOT.has(m.r) || !ON_FOOT.has(m.p) || !(m.v > 0.4)) continue;
        const l = squads.get(m.k);
        if (l) l.push(m); else squads.set(m.k, [m]);
        if (u && Math.hypot(m.x - u.x, m.y - u.y) > Math.hypot(u.w, u.d) / 2 + 60) r.behind++;
      }
      for (const l of squads.values()) {
        if (l.length < 6) continue;
        const near = l.map((m) => Math.min(...l.filter((q) => q !== m).map((q) => Math.hypot(q.x - m.x, q.y - m.y))));
        r.gaps.push(uneven(near)); r.paces.push(uneven(l.map((m) => m.v)));
        r.crowded += near.filter((d) => d < 1).length; r.men += near.length;
      }
    }
    return out;
  };
  return r;
}

describe('each man his own spacing and pace (Drill.ownpace, looks only)', () => {
  it('leaves the battle alone, is the old drill when off, and sets each man his own way when on', () => {
    const absent = make(undefined, true), off = make(false, true), on = make(true, false);
    for (let i = 0; i < FOR; i++) {
      for (const r of [absent, off, on]) r.feed += JSON.stringify(r.L.tick(1, 50)).length;
      expect(off.views, `off is the drill without the switch, second ${i}`).toEqual(absent.views);
      off.views.length = 0; absent.views.length = 0;
      expect(sig(off.L.sim)).toBe(sig(absent.L.sim));
      expect(sig(on.L.sim), `the battle is the same with it on, second ${i}`).toBe(sig(off.L.sim));
    }
    expect(mean(on.paces)).toBeGreaterThan(1.3 * mean(off.paces));
    expect(mean(on.gaps)).toBeGreaterThan(1.05 * mean(off.gaps));
    expect(on.crowded / on.men).toBeLessThan(0.02);
    expect(on.behind).toBeLessThanOrEqual(1.1 * off.behind + 20);
    expect(on.feed).toBeLessThan(1.08 * off.feed);
  }, 300_000);
});
