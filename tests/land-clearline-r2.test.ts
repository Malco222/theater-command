// Men and tanks fire at what they see (release 2, looks only; Drill.clearline, drill.ts OWN_LINE; the land testers'
// FILMS2-1 and RECHECK2-2 of 26 December 2026: shots drawn through hills, houses and hedge banks). These tests hold that
//   Houses.between     says how far a line gets before a house, over the roofs and out of his own window too;
//   Sightlines.stopped says how far it gets before a crest or a closed hedge bank;
//   the drill          fights the same battle with it to the last digit, and hardly a round it draws goes through a house.
import { describe, expect, it } from 'vitest';
import { PIECES, ticketOf } from '../src/battle/land/pieces';
import { livePiece, liveTicket, type LiveBattle, type LiveOpts } from '../src/battle/land/live';
import { BOX_CELL, Houses, boxKey, type Box } from '../src/battle/land/round';
import { Sightlines } from '../src/battle/land/sight';
import { LAND } from '../src/battle/land/rules';
import type { Solid } from '../src/battle/land/drill';

const box = (x: number, y: number, long: number, deep: number, yaw = 0, wall = false): Box => ({ x, y, c: Math.cos(yaw), s: Math.sin(yaw), hl: long / 2, hd: deep / 2, wall });
function housesOf(list: Box[]): Houses {
  const at = new Map<number, number[]>();
  list.forEach((b, i) => {
    const R = Math.hypot(b.hl, b.hd) + 3;
    for (let gx = Math.floor((b.x - R) / BOX_CELL); gx <= Math.floor((b.x + R) / BOX_CELL); gx++) for (let gy = Math.floor((b.y - R) / BOX_CELL); gy <= Math.floor((b.y + R) / BOX_CELL); gy++) {
      const k = boxKey(gx * BOX_CELL, gy * BOX_CELL);
      at.set(k, [...(at.get(k) ?? []), i]);
    }
  });
  return new Houses(list, at);
}
const low = (): boolean => true;

describe('a line between the houses', () => {
  it('ends at the first house that stands in it, whichever way he looks along it', () => {
    const H = housesOf([box(100, 0, 10, 8), box(160, 2, 12, 12, 0.4)]);
    expect(H.between(0, 0, 300, 0, 1.5, low)).toBeCloseTo(95, 5);
    expect(H.between(300, 0, 0, 0, 1.5, low)).toBeGreaterThan(130);
    expect(H.between(300, 0, 0, 0, 1.5, low)).toBeLessThan(136);
    // (past its corner, and far from any house at all)
    expect(H.between(0, 30, 300, 30, 1.5, low)).toBe(Infinity);
    expect(H.between(-900, -900, -300, -700, 1.5, low)).toBe(Infinity);
    expect(housesOf([]).between(0, 0, 300, 0, 1.5, low)).toBe(Infinity);
  });

  it('is open from his own window, over a roof below it and over a garden wall', () => {
    const list = [box(0, 0, 10, 8), box(100, 0, 10, 8), box(50, 0, 0.7, 40, 0, true)], H = housesOf(list);
    expect(H.between(4, 0, 90, 0, 1.5, low)).toBe(Infinity); // (his own house; the garden's wall; up to the next house's wall)
    expect(H.between(4, 0, 200, 0, 1.5, low)).toBeCloseTo(91, 5);
    const asked: number[] = [];
    expect(H.between(4, 0, 200, 0, 1.5, (x, y, s) => { asked.push(x, y, Math.round(s)); return false; })).toBe(Infinity);
    expect(asked.slice(0, 3)).toEqual([100, 0, 96]);
  });
});

const ROWS = { me: null, setup: false, cutters: true, hide: true, relief: true, rider: true, phones: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worn: true, wet: true, life: true, exits: true, fallen: true } as LiveOpts;
const end = (L: LiveBattle): string => JSON.stringify({ t: L.sim.t, over: L.sim.over, units: L.sim.allBlocks().map((u) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures]) });

describe('a line over the ground', () => {
  it('ends at a closed hedge bank between two men, not at the one he lies behind', () => {
    const L = livePiece('prokhorovka-1943', 14, ROWS), f = L.sim.field, x = f.w / 2, y = f.h / 2, near = LAND.hide.hedge.near;
    const open = new Sightlines(f, []), eye = LAND.los.eye.foot;
    // (a stretch of open ground by the field's middle where he sees 80 m)
    let at: [number, number] | undefined;
    for (let i = 0; i < 400 && !at; i++) { const p: [number, number] = [x - 300 + (i % 20) * 30, y - 300 + Math.floor(i / 20) * 30]; if (open.stopped(p[0], p[1], eye, p[0] + 80, p[1], eye) === Infinity) at = p; }
    expect(at).toBeDefined();
    const [ax, ay] = at!, bank = (d: number, kind = 'bank') => new Sightlines(f, [{ kind, points: [[ax + d, ay - 40], [ax + d, ay + 40]] }]);
    expect(bank(40).stopped(ax, ay, eye, ax + 80, ay, eye)).toBeCloseTo(40, 0);
    expect(bank(near - 2).stopped(ax, ay, eye, ax + 80, ay, eye)).toBe(Infinity);
    expect(bank(80 - near + 2).stopped(ax, ay, eye, ax + 80, ay, eye)).toBe(Infinity);
    expect(bank(40, 'garden').stopped(ax, ay, eye, ax + 80, ay, eye)).toBe(Infinity);
    // (and a man in a pit deep under a crest sees nothing past it)
    expect(open.stopped(ax, ay, -6, ax + 80, ay, eye)).toBeLessThan(80);
  }, 60_000);
});

describe('a battle among houses', () => {
  interface M { k: number; j?: number; x: number; y: number; role: string; aim?: [number, number] }
  const town = (L: LiveBattle): Solid[] => {
    // (loose rows of houses over the ground the two armies meet on)
    const f = L.sim.field, out: Solid[] = [];
    for (let y = f.h * 0.3; y < f.h * 0.7; y += 40) for (let x = 60; x < f.w - 60; x += 11) if (Math.floor(x / 11) % 6 > 1) out.push({ x, y, yaw: 0, long: 11, deep: 9 });
    return out;
  };

  /** The battle to its end, and of the rifles', machine guns' and tanks' rounds drawn how many fly on through a house, and how many show who fired them. */
  function fight(clearline: boolean): { end: string; rounds: number; through: number; kills: number; unseen: number; seen: number; struck: number; byNobody: number; windows: number } {
    const L = livePiece('prokhorovka-1943', 14, { ...ROWS, clearline }), D = L.drill as unknown as { squads: Map<number, { men: M[]; veh: M[] }> };
    const solids = town(L), boxes = solids.map((q) => box(q.x, q.y, q.long, q.deep, q.yaw)), H = housesOf(boxes);
    expect(L.solids(solids)).toBe(solids.length);
    let last = 0;
    const n = { rounds: 0, through: 0, kills: 0, unseen: 0, seen: 0, struck: 0, byNobody: 0, windows: 0 }, cars = new Set(['tank', 'gun', 'lorry']);
    for (let i = 0; i < 60000 && !L.sim.over; i++) {
      L.sim.step();
      for (const r of L.drill!.rounds()) {
        if (r.n <= last) continue;
        last = r.n;
        // (every vehicle struck by a tank, a gun or a launcher shows somebody who struck her, or a window he fired from)
        if (r.r === 'kill' && (r.w === 'at' || r.w === 'tank') && r.ok !== undefined) {
          const q = D.squads.get(r.on), v = q && [...q.men, ...q.veh].find((m) => m.k === r.ok && m.j === r.oj);
          if (v && cars.has(v.role)) { n.struck++; if (r.hid) { n.windows++; expect(r.k).toBeUndefined(); expect(r.w).toBe('at'); } else if (r.k === undefined) n.byNobody++; }
        }
        if (r.m || (r.w !== 'mg' && r.w !== 'rifle' && r.w !== 'tank')) continue;
        n.rounds++;
        if (r.r === 'kill') { n.kills++; if (r.k === undefined) n.unseen++; }
        const q = r.by !== undefined ? D.squads.get(r.by) : undefined, s = q && r.k !== undefined ? [...q.men, ...q.veh].find((m) => m.k === r.k && m.j === r.j) : undefined;
        if (!s) continue;
        n.seen++;
        // (to where it struck, a metre short of it: a round that strikes a wall goes through nothing)
        const d = Math.hypot(r.x - s.x, r.y - s.y), k = Math.max(0, (d - 1) / Math.max(d, 1e-9));
        if (H.between(s.x, s.y, s.x + (r.x - s.x) * k, s.y + (r.y - s.y) * k, 1.5, low) < Infinity) n.through++;
      }
    }
    return { end: end(L), ...n };
  }

  it('is the same fight to the last digit, and hardly a shot goes through a house', () => {
    const off = fight(false), on = fight(true);
    expect(on.end).toBe(off.end);
    // (it was drawn through the houses, and is not any more; the men still fire)
    expect(off.through / off.seen).toBeGreaterThan(0.2);
    expect(on.through / on.seen).toBeLessThan(0.06);
    expect(on.rounds).toBeGreaterThan(off.rounds * 0.3);
    expect(on.kills).toBeGreaterThan(0);
    // (off, every man who falls to small arms or a tank is shot by one who is drawn; on, by one who sees him where there is one)
    expect(on.unseen).toBeLessThan(on.kills * 0.6);
    // (and no vehicle bursts into flames with nobody firing: the playtester's TANK16-1)
    expect(on.struck).toBeGreaterThan(2);
    expect(on.byNobody).toBe(0);
    expect(off.windows).toBe(0);
  }, 240_000);
});

// The cars, AA vehicles and light ones that go with a block (FILMS2-5: "one gun knocks out three vehicles in the same
// tenth of a second"): three squads of one each came to their half together.
describe('the vehicles that go with a block', () => {
  interface Sq { esc?: string; of?: number; men: { fell?: number }[] }
  /** A campaign battle in Normandy; the block with the most of them is struck down to three tenths in one tick: when each fell, and how many it had. */
  function struck(clearline: boolean): { fell: number[]; had: number } {
    const L = liveTicket(ticketOf(PIECES.find((x) => x.key === 'normandy-1944')!, 11, 'att') as never, { me: null, cars: true, aa: true, light: true, clearline } as LiveOpts);
    L.to(5, 100000);
    const of = new Map<number, { fell?: number }[]>();
    for (const sq of (L.drill as unknown as { squads: Map<number, Sq> }).squads.values()) if (sq.esc !== undefined) of.set(sq.of!, [...(of.get(sq.of!) ?? []), ...sq.men]);
    const [id, all] = [...of].sort((p, q) => q[1].length - p[1].length)[0], u = L.sim.units.find((x) => x.id === id)!;
    u.str = u.str0 * 0.3;
    u.figures = Math.max(1, Math.ceil(u.tray * u.str));
    L.to(60, 100000);
    expect(L.sim.t).toBeGreaterThan(50);
    return { fell: all.flatMap((m) => (m.fell === undefined ? [] : [m.fell])).sort((p, q) => p - q), had: all.length };
  }

  it('fall one after another, no quicker than a gun loads, and as many of them as the block lost', () => {
    const off = struck(false), on = struck(true);
    expect(off.had).toBeGreaterThan(3);
    expect(off.fell[2] - off.fell[0]).toBeLessThan(0.15); // (three at once)
    expect(on.fell.length).toBe(Math.round(on.had * 0.7));
    on.fell.slice(1).forEach((t, i) => expect(t - on.fell[i]).toBeGreaterThanOrEqual(4.95));
    expect(on.fell[on.fell.length - 1]).toBeLessThan(5.2 + 10 * on.fell.length);
  }, 120_000);
});
