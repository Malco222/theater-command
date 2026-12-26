// A block that can't get past waits its turn (release 2, a real rule; LandBattle.patient, LAND.stall; found behind the land
// testers' FILMS2-7 of 26 December 2026: tanks that drove the same small square belonged to blocks that marched into a
// friend, were eased back and marched again, up to 45 seconds to and fro on one spot).
import { describe, expect, it } from 'vitest';
import { liveTicket, type LiveBattle, type LiveOpts } from '../src/battle/land/live';
import { PIECES, ticketOf } from '../src/battle/land/pieces';
import { DT } from '../src/battle/core/types';
import { LAND } from '../src/battle/land/rules';

const open = (key: string, o: LiveOpts = {}, seed = 11): LiveBattle => {
  const L = liveTicket(ticketOf(PIECES.find((p) => p.key === key)!, seed, null) as never, { me: null, armour: true, ...o } as LiveOpts);
  L.sim.drill = null;
  return L;
};
const digest = (L: LiveBattle): string => L.sim.units.map((u) => `${u.id} ${u.x.toFixed(3)} ${u.y.toFixed(3)} ${u.str.toFixed(4)} ${u.state}`).join('|');

/** A block sent straight ahead over open ground that is put back where it stood after every step, as by a friend in its way: the seconds it marches, by five seconds. */
function heldBack(o: LiveOpts, secs: number): { L: LiveBattle; id: number; march: boolean[] } {
  const L = open('prokhorovka-1943', o), s = L.sim, u = s.units.find((v) => v.side === 'att' && v.kind === 'inf')!;
  // (nobody to fight: only the way counts here)
  for (const e of s.units) if (e.side === 'def') { e.x = e.x < s.field.w / 2 ? 40 : s.field.w - 40; e.y = s.field.h - 30; e.path = []; e.order = null; }
  expect(s.command({ do: 'move', units: [u.id], x: u.x, y: u.y + Math.sign(s.field.h / 2 - u.y) * 400 } as never, 'att')).toBe(true);
  u.taken = true;
  const at = [u.x, u.y], march: boolean[] = [];
  for (let i = 0; i < Math.round(secs / DT); i++) { s.step(); march.push(u.speed > 0.1); u.x = at[0]; u.y = at[1]; }
  return { L, id: u.id, march };
}

describe('a block that cannot get past', () => {
  it('stands and waits, longer each time, and goes on once the way is clear', () => {
    const share = (m: boolean[]): number => m.filter(Boolean).length / m.length;
    const before = heldBack({}, 50), now = heldBack({ patient: true }, 50);
    expect(share(before.march)).toBeGreaterThan(0.9);
    expect(share(now.march)).toBeLessThan(0.6);
    // the waits: each a run of ticks without a step, the second longer than the first
    const waits: number[] = [];
    let run = 0;
    for (const m of now.march) { if (!m) run++; else { if (run * DT > 2) waits.push(run * DT); run = 0; } }
    if (run * DT > 2) waits.push(run * DT);
    expect(waits.length).toBeGreaterThanOrEqual(2);
    expect(waits[0]).toBeCloseTo(LAND.stall.wait[0], 0);
    expect(waits[1]).toBeGreaterThan(waits[0] + 2);
    // nobody holds it any more: it gets on, and starts over
    const u = now.L.sim.unit(now.id)!, y = u.y;
    for (let i = 0; i < Math.round(45 / DT); i++) now.L.sim.step();
    expect(Math.abs(u.y - y)).toBeGreaterThan(30);
    expect(u.stall?.n ?? 0).toBe(0);
  });

  it('halts and steps off less often in a whole battle, and with the rule off the battle is the one it was', () => {
    const go = (o: LiveOpts): { L: LiveBattle; steps: number } => {
      const L = open('prokhorovka-1943', o), s = L.sim, was = new Map<number, boolean>();
      let steps = 0;
      while (!s.over && s.t < 200) {
        s.step();
        for (const u of s.units) { const m = u.speed > 0.1 && u.state !== 'routing'; if (m && was.get(u.id) === false && u.engaged !== undefined) steps++; was.set(u.id, m); }
      }
      return { L, steps };
    };
    const off = go({ sight: true }), same = go({ sight: true, patient: false }), on = go({ sight: true, patient: true });
    expect(digest(same.L)).toBe(digest(off.L));
    expect(off.L.sim.units.every((u) => u.stall === undefined)).toBe(true);
    expect(on.steps).toBeLessThan(off.steps * 0.75);
  });
});
