// The admiral's orders count (release 2; src/battle/sea/sim.ts admiral, data/battle/sea.json orders): with the ticket's
// switch on, ships told to hold, or arrived where they were sent, keep way on side-on to the enemy; ships ordered
// side-on turn there together; the battleships and cruisers fire on the ship the player names; a ship knocked out of
// the line takes some of her guns with her; and torpedoes can miss a ship that turns from them. With it off, every order
// is as it was, and the two new ones are refused. Positions are set by hand between steps, as the field's own tests do.
import { describe, expect, it } from 'vitest';
import { DT, type Side } from '../src/battle/core/types';
import { minutesToRange, seaDesk } from '../src/battle/sea/desk';
import { SEA } from '../src/battle/sea/numbers';
import { SeaSim } from '../src/battle/sea/sim';
import { plainTicket, seaOrdersOn, type PlainFleet } from '../src/battle/sea/ticket';
import type { SeaCommand, SeaUnit } from '../src/battle/sea/types';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { customCalls } from '../unreal/TheaterCommand/Rules/custom-bridge';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const LINE: PlainFleet = { name: 'Home Fleet', nat: 'UK', ships: { bb: 2, ca: 2, dd: 8 } };
const FOES: PlainFleet = { name: 'Battle Fleet', nat: 'GER', ships: { bb: 2, ca: 2, dd: 8 } };

function field(admiral: boolean, seed = 7): { sim: SeaSim; s: any; of: (side: Side, cls: string) => SeaUnit[] } {
  const sim = new SeaSim(plainTicket({ att: [LINE], def: [FOES], seed, human: 'att', admiral }));
  return { sim, s: sim as any, of: (side, cls) => sim.units.filter((u) => u.side === side && u.extra.cls === cls) };
}
const put = (u: SeaUnit, x: number, y: number, face: number, way: number): void => { u.x = x; u.y = y; u.face = face; u.extra.way = way; };
const steps = (sim: SeaSim, seconds: number): void => { for (let i = 0; i < Math.round(seconds / DT) && !sim.over; i++) sim.step(); };
/** How far off side-on a piece lies to another, in radians: 0 with every gun bearing. */
const offSide = (u: SeaUnit, e: SeaUnit): number => Math.PI / 2 - Math.asin(Math.min(1, Math.abs(Math.sin(Math.atan2(e.x - u.x, e.y - u.y) - u.face))));
const order = (sim: SeaSim, c: SeaCommand): boolean => sim.command(c, 'att');

describe("the admiral's orders", () => {
  it('a ship told to hold keeps way on and turns side-on; with the rule off she stops where she is, as she lay', () => {
    for (const on of [true, false]) {
      const { sim, of } = field(on), [bb] = of('att', 'bb'), [foe] = of('def', 'bb');
      put(bb, 10000, 7000, 0, 11); put(foe, 10000, 12500, Math.PI, 11);
      expect(order(sim, { do: 'hold', units: [bb.id] })).toBe(true);
      steps(sim, 60);
      if (on) { expect(bb.extra.way).toBeGreaterThan(4); expect(offSide(bb, foe)).toBeLessThan(0.35); }
      else { expect(bb.extra.way).toBeLessThan(0.1); expect(Math.abs(bb.face)).toBeLessThan(1e-6); }
      expect(sim.orderOf(bb.id)!.kind).toBe('hold');
    }
  });

  it('a ship sent to a point lies on it side-on once she is there, and never leaves it by more than a leg and her turn', () => {
    const sim = new SeaSim(plainTicket({ att: [{ ...LINE, ships: { ca: 1 } }], def: [{ ...FOES, ships: { bb: 1 } }], seed: 7, human: 'att', admiral: true }));
    const [ca, foe] = sim.units;
    put(ca, 10000, 6000, 0, 13);
    order(sim, { do: 'move', units: [ca.id], x: 10000, y: 6600 });
    let far = 0, side = 0, n = 0;
    for (let i = 0; i < Math.round(900 / DT) && !sim.over; i++) {
      // (the enemy kept where he is, in sight and out of reach)
      put(foe, 10000, 13000, Math.PI, 0);
      sim.step();
      if (i > 150 / DT) { far = Math.max(far, Math.hypot(ca.x - 10000, ca.y - 6600)); n++; if (offSide(ca, foe) < 0.2) side++; }
    }
    expect(far).toBeLessThan(SEA.orders.stand.leg + 700);
    expect(side / n).toBeGreaterThan(0.6);
  });

  it('ordered side-on while he is still far off, ships come on as with no order, then turn together onto one course square to the enemy and keep their places', () => {
    const { sim, of } = field(true), twin = field(true).sim, big = [...of('att', 'bb'), ...of('att', 'ca')], foes = [...of('def', 'bb'), ...of('def', 'ca')];
    const N = SEA.orders.broadside, mine = sim.units.filter((u) => u.side === 'att'), his = sim.units.filter((u) => u.side === 'def');
    const gap = (): number => Math.min(...mine.flatMap((u) => his.map((e) => Math.hypot(e.x - u.x, e.y - u.y))));
    // (the fleets some 8 km apart, coming on)
    steps(sim, 120); steps(twin, 120);
    expect(gap()).toBeGreaterThan(7500);
    expect(order(sim, { do: 'sea:broadside', units: mine.map((u) => u.id) })).toBe(true);
    while (gap() > N.range + N.lead) {
      expect(sim.units.map((u) => [u.x, u.y, u.face])).toEqual(twin.units.map((u) => [u.x, u.y, u.face]));
      sim.step(); twin.step();
    }
    // The screens show the order from the moment it is given.
    for (const u of big) expect(seaDesk(sim, 'att').orders[u.id]).toEqual({ kind: 'broadside' });
    const at = big.map((u) => [u.x, u.y]);
    steps(sim, 60);
    const faces = big.map((u) => u.face), mid = foes.reduce((n, f) => n + f.x, 0) / foes.length;
    expect(Math.max(...faces) - Math.min(...faces)).toBeLessThan(0.05);
    expect(Math.abs(mid - 10000)).toBeLessThan(3000);
    // Their places to one another, as they were when they began to turn (they turned at their own helms: within 400 m).
    for (let i = 1; i < big.length; i++) expect(Math.hypot(big[i].x - big[0].x - (at[i][0] - at[0][0]), big[i].y - big[0].y - (at[i][1] - at[0][1]))).toBeLessThan(400);
    // And within reach every gun bears.
    while (!big.some((u) => u.engaged !== undefined) && !sim.over) sim.step();
    steps(sim, 20);
    const bears = Object.entries(sim.bearsOf('att')).filter(([id]) => big.some((u) => u.id === Number(id))).map(([, b]) => b);
    expect(bears.length).toBeGreaterThan(0);
    expect(bears.reduce((n, b) => n + b, 0) / bears.length).toBeGreaterThan(0.9);
  });

  it('his admiral answers: a while after the player\'s line lies side-on the enemy\'s turns side-on too, once and in words', () => {
    // (asked for as soon as the line can be seen; and the same battle left alone, where nothing of it is said)
    const answer = (orders: boolean, admiral = true): { said: number[]; laid: number; text: string } => {
      const { sim, of } = field(admiral), big = [...of('att', 'bb'), ...of('att', 'ca')], said: number[] = [];
      let laid = -1, text = '';
      steps(sim, 170);
      if (orders) order(sim, { do: 'sea:broadside', units: big.map((u) => u.id) });
      for (let i = 0; i < Math.round(400 / DT) && !sim.over; i++) {
        sim.step();
        const foe = of('def', 'bb')[0], mine = big.filter((u) => u.state === 'steady' && !offLine(u, foe));
        if (laid < 0 && orders && mine.length * 2 >= big.length) laid = sim.t;
        for (const e of sim.view().events) if (e.what === 'sea:line' && e.extra?.why === 'answer') { said.push(sim.t); text = e.text ?? ''; }
      }
      return { said, laid, text };
    };
    const offLine = (u: SeaUnit, e: SeaUnit): boolean => Math.abs(Math.sin(Math.atan2(e.x - u.x, e.y - u.y) - u.face)) <= 0.85;
    const his = answer(true);
    expect(his.said).toHaveLength(1);
    expect(his.said[0] - his.laid).toBeGreaterThan(SEA.orders.answer - 45);
    expect(his.said[0] - his.laid).toBeLessThan(SEA.orders.answer + 60);
    expect(his.text).toMatch(/line turns side-on too\.$/);
    expect(answer(false).said).toHaveLength(0);
    expect(answer(true, false).said).toHaveLength(0);
  });

  it('ships without an order of their own keep company with the heavier ones that turned side-on, and lose it with them', () => {
    const { sim, of } = field(true), big = of('att', 'bb');
    // (their torpedo runs are another matter: none here)
    const near = (u: SeaUnit): number => Math.min(...big.map((b) => Math.hypot(b.x - u.x, b.y - u.y)));
    const small = [...of('att', 'ca'), ...of('att', 'dd')];
    expect(order(sim, { do: 'sea:broadside', units: big.map((u) => u.id) })).toBe(true);
    steps(sim, 90);
    for (const u of small) expect(Math.abs(Math.sin((u.face - big[0].face) / 2)), u.name).toBeLessThan(0.1);
    // They go no nearer the enemy than the ships they keep with, and are still by them when the guns meet.
    const start = small.map(near);
    while ((sim as any).contactAt === null) sim.step();
    small.forEach((u, i) => expect(near(u), u.name).toBeLessThan(start[i] + 300));
    // The desk shows them as they are: with no order of their own.
    for (const u of small) expect(seaDesk(sim, 'att').orders[u.id], u.name).toBeUndefined();
    // Told to go in, they go; the heavier ships sent elsewhere, the rest fight on by themselves.
    const [dd] = of('att', 'dd'), [foe] = of('def', 'bb');
    order(sim, { do: 'attack', units: [dd.id], target: foe.id });
    steps(sim, 20);
    expect(Math.abs(Math.sin((dd.face - big[0].face) / 2)), 'an order of her own').toBeGreaterThan(0.3);
  });

  it('between equal fleets the side that turns its battleships side-on wins at least as often as one that gives no order', () => {
    const won = (orders: boolean): number => {
      let n = 0;
      for (let seed = 0; seed < 10; seed++) for (const me of ['att', 'def'] as const) {
        const sim = new SeaSim(plainTicket({ att: [LINE], def: [FOES], seed: seed * 7919 + 11, human: me, admiral: true }));
        while (!sim.over && minutesToRange(sim, me) > 2) sim.step();
        if (orders) sim.command({ do: 'sea:broadside', units: sim.units.filter((u) => u.side === me && u.extra.cls === 'bb').map((u) => u.id) }, me);
        while (!sim.over) sim.step();
        if (sim.over.winner === me) n++;
      }
      return n;
    };
    // (left to their captains the cruisers and destroyers steamed on alone, and the side that turned won 4 or 5 of 20)
    expect(won(true)).toBeGreaterThanOrEqual(won(false));
  }, 60_000);

  it('told side-on two minutes before the guns, a small fleet wins about as often as one that gives no order', () => {
    // (Turned at once, far off, the first won 1 battle in 24, the second 6 and the destroyers alone 3.)
    for (const ships of [{ ca: 1, dd: 3 }, { ca: 2, dd: 2 }, { dd: 4 }] as PlainFleet['ships'][]) {
      let n = 0;
      for (let seed = 0; seed < 12; seed++) for (const me of ['att', 'def'] as const) {
        const sim = new SeaSim(plainTicket({ att: [{ ...LINE, ships }], def: [{ ...FOES, ships }], seed: seed * 7919 + 13, human: me, admiral: true }));
        while (!sim.over && minutesToRange(sim, me) > 2) sim.step();
        sim.command({ do: 'sea:broadside', units: sim.units.filter((u) => u.side === me).map((u) => u.id) }, me);
        while (!sim.over) sim.step();
        if (sim.over.winner === me) n++;
      }
      expect(n, JSON.stringify(ships)).toBeGreaterThanOrEqual(8);
    }
  }, 60_000);

  it('carriers have no broadside, and with the rule off neither new order is taken', () => {
    const off = field(false), ids = off.of('att', 'bb').map((u) => u.id);
    expect(order(off.sim, { do: 'sea:broadside', units: ids })).toBe(false);
    expect(order(off.sim, { do: 'sea:evade', units: ids })).toBe(false);
    expect(seaDesk(off.sim, 'att')).not.toHaveProperty('fish');
    expect(seaDesk(off.sim, 'att')).not.toHaveProperty('bears');
    const cv = new SeaSim(plainTicket({ att: [{ ...LINE, ships: { cv: 1, ca: 2 } }], def: [FOES], seed: 3, human: 'att', admiral: true }));
    expect(order(cv, { do: 'sea:broadside', units: cv.units.filter((u) => u.side === 'att' && u.extra.cls === 'cv').map((u) => u.id) })).toBe(false);
  });

  it('the battleships and cruisers fire on the ship he names whenever she is in reach', () => {
    for (const on of [true, false]) {
      const { sim, of } = field(on), mine = sim.units.filter((u) => u.side === 'att'), named = of('def', 'dd')[0];
      while (sim.contactTime === null) sim.step();
      order(sim, { do: 'attack', units: mine.map((u) => u.id), target: named.id });
      const on1 = new Set<number>();
      for (let i = 0; i < 600 && !sim.over && sim.orderOf(mine[0].id) !== undefined; i++) {
        sim.step();
        for (const u of mine) if ((u.extra.cls === 'bb' || u.extra.cls === 'ca') && u.engaged === named.id) on1.add(u.id);
      }
      // (Left to their jobs, no battleship fires on a destroyer while a bigger ship is in reach.)
      if (on) expect(on1.size).toBeGreaterThan(1); else expect(on1.size).toBeLessThan(2);
    }
  });

  it('a ship knocked out takes more of her guns with her: only part of what she had left is owed', () => {
    const owed = [true, false].map((on) => {
      const { s, of } = field(on), foe = of('def', 'bb')[0];
      s.wear(foe, s.hullOf(foe) * 0.55);
      expect(foe.extra.ships).toBe(0);
      return s.debt.att as number;
    });
    expect(owed[1]).toBeGreaterThan(0);
    expect(owed[0]).toBeCloseTo(owed[1] * SEA.orders.focus, 9);
  });
});

describe('torpedoes can miss', () => {
  /** One salvo of a set weight at a battleship from her beam, landed 'n' times over fresh fields: the misses, and the mean of what they took. */
  function salvoes(admiral: boolean, n: number, told: (sim: SeaSim, bb: SeaUnit) => void): { missed: number; took: number; turned: number } {
    let missed = 0, took = 0, turned = 0;
    for (let k = 0; k < n; k++) {
      const { sim, s, of } = field(admiral, 100 + k), [bb] = of('att', 'bb'), [dd] = of('def', 'dd');
      put(bb, 10000, 9000, 0, 11); put(dd, 14000, 9000, -Math.PI / 2, 0);
      for (const u of sim.units) if (u !== bb && u !== dd) put(u, u.side === 'att' ? 3000 : 17000, u.side === 'att' ? 2000 : 18000, 0, 0);
      s.bank[dd.id] = 0.4; s.loaded[dd.id] = 0;
      s.launch(dd, bb, null);
      told(sim, bb);
      const s0 = bb.str;
      let events: { what: string; extra?: Record<string, unknown> }[] = [];
      for (let i = 0; i < Math.round((SEA.torp.travel + 1) / DT); i++) {
        // (her guns' target and the rest of both fleets kept out of it)
        for (const u of sim.units) { u.extra.target = -1; s.look.set(u.id, 1e9); if (u !== bb) u.extra.way = 0; }
        sim.step();
      }
      events = sim.view('att').events as never;
      if (events.some((e) => e.what === 'sea:torpedoMiss')) { missed++; if (events.some((e) => e.what === 'sea:torpedoMiss' && e.extra?.turned)) turned++; expect(events.some((e) => e.what === 'sea:torpedoHit')).toBe(false); }
      else expect(events.some((e) => e.what === 'sea:torpedoHit')).toBe(true);
      took += s0 - bb.str;
    }
    return { missed: missed / n, took: took / n, turned: turned / n };
  }
  const N = 240, F = SEA.orders.fish, near = (x: number, p: number): void => { expect(Math.abs(x - p)).toBeLessThan(3.5 * Math.sqrt((p * (1 - p)) / N) + 0.01); };

  it('left to her captain she is missed as often as the numbers say, and loses on average what she did when they always hit', () => {
    const off = salvoes(false, 24, () => {}), on = salvoes(true, N, () => {});
    expect(off.missed).toBe(0);
    near(on.missed, F.comb);
    expect(on.took / off.took).toBeGreaterThan(0.8);
    expect(on.took / off.took).toBeLessThan(1.2);
  }, 60_000);

  it('held on a steady course she is never missed; told to turn away she is missed oftenest, and her order stands', () => {
    const steady = salvoes(true, 40, (sim, bb) => { order(sim, { do: 'sea:broadside', units: [bb.id] }); });
    expect(steady.missed).toBe(0);
    const told = salvoes(true, N, (sim, bb) => {
      order(sim, { do: 'sea:broadside', units: [bb.id] });
      expect(sim.fishOf('att')[bb.id]).toEqual({ in: SEA.torp.travel, evading: false });
      expect(order(sim, { do: 'sea:evade', units: [bb.id] })).toBe(true);
      expect(sim.fishOf('att')[bb.id].evading).toBe(true);
      expect(sim.orderOf(bb.id)!.kind).toBe('broadside');
    });
    near(told.missed, F.evade);
    expect(told.turned).toBe(told.missed);
    expect(told.took).toBeLessThan(steady.took * 0.5);
  }, 60_000);

  it('a ship with no torpedoes at her has nothing to turn from', () => {
    const { sim, of } = field(true);
    expect(order(sim, { do: 'sea:evade', units: of('att', 'bb').map((u) => u.id) })).toBe(false);
  });
});

describe('the switch', () => {
  type Calls = { start: (o: unknown) => unknown; save: () => unknown; r2Ship: (ids: string[]) => unknown; act: (id: string) => { note: string }; view: () => { seaOrders: boolean } };
  const TC = (): Calls => (globalThis as unknown as { TC: Calls }).TC;
  const read = (): Game => loadGame((TC().save() as { text: string }).text)!;
  it('is taken once from the ship list, and stays off once he turns it off, with no mark left in the save', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 11 });
    TC().r2Ship(['nicknames']);
    expect(seaOrdersOn(read())).toBe(false);
    expect(TC().r2Ship(['seaordersrule'])).not.toBeNull();
    expect(seaOrdersOn(read())).toBe(true);
    expect(TC().view().seaOrders).toBe(true);
    expect(TC().act('seaordersrule:off').note).toContain('as they were');
    expect(read().flags.seaOrders).toBeUndefined();
    expect(TC().r2Ship(['seaordersrule'])).toBeNull();
    expect(seaOrdersOn(read())).toBe(false);
  });
  it('a sea battle of his own carries it to the scene and the desk', () => {
    void customCalls;
    const T = globalThis as unknown as { TC: { customOffer: (o: unknown) => { seaPlaces: { id: string }[]; kit: number }; customSeaStart: (s: unknown) => { field: Record<string, unknown>; look: Record<string, unknown>; view: { sea: Record<string, unknown> } } | null; battleOrder: (c: unknown) => { ok: boolean } } };
    const offer = T.TC.customOffer({ sea: true });
    const spec = { domain: 'sea', place: offer.seaPlaces[0].id, size: 'battle', role: 'att', kind: 'bomb', seed: 5, me: { nat: 'UK', kit: offer.kit, train: 1 }, them: { nat: 'GER', kit: offer.kit, train: 1 } };
    const on = T.TC.customSeaStart({ ...spec, rules: ['seaordersrule'] })!;
    expect([on.field.admiral, on.look.admiral]).toEqual([true, true]);
    expect(on.view.sea.fish).toEqual({});
    const off = T.TC.customSeaStart({ ...spec, rules: [] })!;
    expect('admiral' in off.field || 'admiral' in off.look || 'fish' in off.view.sea).toBe(false);
  });
});
