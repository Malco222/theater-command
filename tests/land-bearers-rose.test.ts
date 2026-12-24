// The stretcher bearers fit to be on (the land playtest's TESTS-5; release 2, LandBattle.bearers). A man lightly hurt is
// dressed and gets up again in the rules (drill.ts, rise); the 3D game was told of his fall and never of its taking back,
// so he lay there for good while he fought on in the rules. What must hold:
//   - a delta says so (TrackDelta.rose, [fell, rose]), and the battle put together from the deltas says the same, for a man
//     who falls, gets up and falls again too, whatever the deltas fall between;
//   - in a battle with the bearers on every man up again in the rules is up in the tracks, and none is thrown to his block;
//   - with the bearers off no delta has a word of it.
import { describe, expect, it } from 'vitest';
import { LiveKeeper, livePiece, type LiveDelta, type LiveOpts, type TrackDelta } from '../src/battle/land/live';
import type { MenOut } from '../src/battle/land/drill';

const HIS: LiveOpts = { me: null, setup: false, life: true, exits: true, fallen: true };

/** One man seen by the keeper at each time told, a delta drawn after each time in cuts. */
function told(cuts: number[]): { deltas: TrackDelta[]; whole: ReturnType<typeof LiveKeeper.assemble>[number] } {
  const at = (t: number, m: Partial<MenOut>): [number, MenOut] => [t, { k: 5, j: 3, r: 'rifle', x: 100, y: 200, f: 0, p: 'wait', c: 'none', ...m } as unknown as MenOut];
  const seen = [at(0, {}), at(10, { p: 'wounded', d: 10, wd: 10 } as Partial<MenOut>), at(50, { p: 'wait', wd: 10, back: 50 } as Partial<MenOut>), at(70, { p: 'down', d: 70, wd: 10, back: 50 } as Partial<MenOut>), at(80, { p: 'down', d: 70, wd: 10, back: 50 } as Partial<MenOut>)];
  const K = new LiveKeeper(), drawn: { men: TrackDelta[]; tails: number[] }[] = [];
  for (const [t, m] of seen) {
    K.begin();
    K.see(t, 1, m, false);
    if (cuts.includes(t)) drawn.push(K.drain());
  }
  return { deltas: drawn.map((d) => d.men[0]), whole: LiveKeeper.assemble(drawn as unknown as LiveDelta[])[0] };
}

function fight(o: LiveOpts, upTo: number): { deltas: LiveDelta[]; up: Map<string, { back: number; d?: number }>; most: number } {
  const L = livePiece('normandy-1944', 11, o), deltas: LiveDelta[] = [], up = new Map<string, { back: number; d?: number }>();
  const last = new Map<string, [number, number]>();
  let most = 0;
  while (!L.sim.over && L.sim.t < upTo - 1e-6) {
    deltas.push(JSON.parse(JSON.stringify(L.to(L.sim.t + 0.1, 100000))));
    for (const b of L.sim.drill!.view()) for (const m of b.men) {
      const key = `${b.id}.${m.k}.${m.j ?? 0}`;
      if (m.back === undefined) continue;
      up.set(key, { back: m.back, d: m.d });
      const was = last.get(key);
      if (was) most = Math.max(most, Math.hypot(m.x - was[0], m.y - was[1]));
      last.set(key, [m.x, m.y]);
    }
  }
  return { deltas, up, most };
}

describe('the stretcher bearers, as the 3D game hears of them (TESTS-5)', () => {
  it('tells a fall taken back, and the fall after it', () => {
    const each = told([0, 10, 50, 70, 80]);
    expect(each.deltas.map((d) => d?.d)).toEqual([undefined, 10, undefined, 70, undefined]);
    expect(each.deltas.map((d) => d?.rose)).toEqual([undefined, undefined, [[10, 50]], undefined, undefined]);
    // However the deltas fall: his rise told with the fall it takes back, or with the fall after it, or all in one.
    for (const cuts of [[0, 10, 50, 70, 80], [0, 50, 80], [0, 10, 70, 80], [0, 80], [80]]) {
      const { whole } = told(cuts);
      expect(whole.rose, String(cuts)).toEqual([[10, 50]]);
      expect(whole.d, String(cuts)).toBe(70);
    }
    // Up and not hit again: no fall left standing against him.
    expect(told([0, 10, 50]).whole.d).toBeUndefined();
  });

  it('has every man who gets up in the rules up in the tracks, on his own feet', () => {
    const { deltas, up, most } = fight({ ...HIS, bearers: true }, 400);
    const tracks = LiveKeeper.assemble(deltas);
    expect(up.size).toBeGreaterThan(2);
    for (const [key, { back, d }] of up) {
      const tr = tracks.find((x) => `${x.b}.${x.k}.${x.j ?? 0}` === key && !x.fo)!;
      expect(tr.rose!.at(-1)![1], key).toBeCloseTo(back, 6);
      expect(tr.rose!.at(-1)![0], key).toBeLessThan(back);
      expect(tr.d, key).toBe(d);
    }
    expect(tracks.filter((x) => x.rose).length).toBe(up.size);
    // (his block gone on without him, he runs after it: a tenth of a second's run, never the whole way at once)
    expect(most).toBeLessThan(1.5);
    // The stretchers: who carries whom, by their tracks, each a man of his own block.
    const carried = tracks.filter((x) => x.cy);
    expect(carried.length).toBeGreaterThan(0);
    for (const x of carried) for (const [from, to, front, rear] of x.cy!) {
      expect(to).toBeGreaterThan(from);
      expect(tracks[front].b).toBe(x.b);
      expect(tracks[rear].b).toBe(x.b);
      expect(front).not.toBe(rear);
    }
  });

  // The Mac's pictures of 24 December 2026: "stretcher bearers are carrying the wounded back" over an army two seconds
  // into its battle, at its first man hit.
  it('speaks of a division\'s bearers once it has had losses to speak of, and once', () => {
    const L = livePiece('normandy-1944', 11, { ...HIS, me: 'att', bearers: true });
    const told: { t: number; unit: number; lost: number }[] = [];
    let first = -1;
    while (!L.sim.over && L.sim.t < 300 - 1e-6) {
      const d = L.to(L.sim.t + 0.5, 100000);
      if (first < 0 && L.sim.units.some((u) => (L.sim.litter(u)?.trips.length ?? 0) > 0)) first = L.sim.t;
      for (const e of d.events) if (e.what === 'land:bearers') {
        const u = L.sim.units.find((x) => x.id === e.unit)!;
        told.push({ t: e.t, unit: u.id, lost: 1 - u.str / u.str0 });
      }
    }
    expect(first).toBeGreaterThan(0);
    expect(told.length).toBeGreaterThan(0);
    expect(new Set(told.map((x) => x.unit)).size).toBe(told.length);
    // (the light cases back in the line within the half second may have made good a little of it)
    for (const x of told) expect(x.lost, JSON.stringify(x)).toBeGreaterThan(0.025);
    expect(told[0].t).toBeGreaterThan(first);
  });

  it('says nothing new with the bearers off', () => {
    const { deltas, up } = fight({ ...HIS, bearers: false }, 150);
    expect(up.size).toBe(0);
    for (const d of deltas) for (const m of d.men) expect('rose' in m || 'cy' in m).toBe(false);
  });
});
