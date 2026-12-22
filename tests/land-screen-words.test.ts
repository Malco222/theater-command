// The land battle screen's words from the rules (the screen fixes of 15 December 2026): what a tank block stands for
// (SCREEN-3, Brian's rule 4: "a 10,000-man corps is not shown as 40 men without saying so"), why an order to a block
// was refused (AI-13), why a block told to move barely moves when an enemy is on top of it (AI-8), and the day's
// length the tug of war runs on (SCREEN-7). Words and the header only: none of them decides anything in the fight.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/land-bridge';
import { livePiece, liveTicket } from '../src/battle/land/live';
import { PIECES, ticketOf } from '../src/battle/land/pieces';
import { LAND } from '../src/battle/land/rules';
import { AFV_PER_DIV } from '../src/battle/land/wrecks';
import type { LandUnit } from '../src/battle/land/units';

type Calls = Record<string, (...a: unknown[]) => any>;
// (the land rules' doorway, as the 3D game's land-rules.js has it; the campaign's is taken where it is needed, as each
// bridge sets the one TC of its own bundle)
const LAND_TC = (globalThis as unknown as { TC: Calls }).TC;
type HeaderBlock = { id: number; side: string; kind: string; name: string; figures0: number; team?: string; afv?: number };

describe('the battle screen\'s words from the rules', () => {
  it('a tank block says the tanks it stands for, as the game counts them (SCREEN-3)', async () => {
    const L = livePiece('normandy-1944', 11, { me: 'att' });
    const blocks = L.header().blocks as HeaderBlock[];
    const tanks = blocks.filter((b) => b.kind === 'arm' && !b.team);
    expect(tanks.length).toBeGreaterThan(0);
    for (const b of blocks) {
      if (b.kind !== 'arm' || b.team) { expect(b.afv).toBeUndefined(); continue; }
      const u = L.sim.allBlocks().find((v) => v.id === b.id) as LandUnit;
      expect(b.afv).toBe(Math.max(1, Math.round(AFV_PER_DIV.arm * (u.worth ?? u.figures0 / Math.max(1, u.tray)))));
      expect(b.afv!).toBeGreaterThan(b.figures0);
    }
    // FIGHT IT YOURSELF, Germany 1939 (seed 1): XIX Corps' panzer regiments into Pomorze, each a third of its division:
    // about 50 tanks a regiment (the playtest's SCREEN-3 case, drawn as 4 or 5).
    await import('../unreal/TheaterCommand/Rules/campaign-bridge');
    const TC = (globalThis as unknown as { TC: Calls }).TC;
    TC.start({ human: 'GER', from: 1, view: 'grand', seed: 1 });
    const look = TC.battleLook([1], 39);
    const C = liveTicket(structuredClone(look.ticket), { ...(look.live ?? {}), me: 'att' } as never);
    const regiments = (C.header().blocks as HeaderBlock[]).filter((b) => b.kind === 'arm' && /Panzer-Regiment/.test(b.name));
    expect(regiments.length).toBeGreaterThan(0);
    for (const b of regiments) expect(b.afv).toBe(50);
  });

  it('an order refused for its blocks says why (AI-13)', () => {
    const L = livePiece('normandy-1944', 11, { me: 'att' });
    L.tick(2, 1000);
    const mine = L.sim.units.filter((u) => u.side === 'att' && u.kind === 'inf');
    const enemy = L.sim.units.find((u) => u.side === 'def')!;
    // (a running block: the order is refused, as ever, and now says why)
    const runner = mine[0];
    runner.state = 'routing';
    expect(L.order({ do: 'move', units: [runner.id], x: runner.x, y: runner.y - 200 })).toBe(false);
    expect(L.orderWhy({ do: 'move', units: [runner.id], x: runner.x, y: runner.y - 200 })).toBe('That unit is running: it takes no orders until it rallies.');
    expect(L.orderWhy({ do: 'hold', units: [runner.id, mine[1].id] })).toBeNull(); // (one of the two still takes it)
    mine[1].state = 'routing';
    expect(L.orderWhy({ do: 'hold', units: [runner.id, mine[1].id] })).toBe('They are running: they take no orders until they rally.');
    // (gone from the field, and not his)
    mine[2].state = 'gone';
    expect(L.orderWhy({ do: 'hold', units: [mine[2].id] })).toBe('That unit has left the field: it takes no more orders.');
    expect(L.orderWhy({ do: 'hold', units: [enemy.id] })).toBe('Only your own troops take your orders.');
    // (the doorway the 3D game calls: the same words, under why)
    const h = LAND_TC.landStart('normandy-1944', 11, { me: 'att' });
    const theirs = (h.blocks as HeaderBlock[]).find((b) => b.side === 'def')!;
    expect(LAND_TC.landOrder({ do: 'hold', units: [theirs.id] })).toEqual({ ok: false, why: 'Only your own troops take your orders.' });
    LAND_TC.landEnd();
  });

  it('a block told to move while an enemy is on top of it is said to be pinned (AI-8)', () => {
    const L = livePiece('normandy-1944', 11, { me: 'att' });
    L.tick(2, 1000);
    const u = L.sim.units.find((v) => v.side === 'att' && v.kind === 'inf')!;
    const e = L.sim.units.find((v) => v.side === 'def' && v.kind === 'inf')!;
    // Out of contact: nothing to say.
    expect(L.orderNote({ do: 'move', units: [u.id], x: u.x, y: u.y - 300 })).toBeNull();
    // An enemy 30 m off its front, the two engaged: pulled back, it is pinned and pulls out slowly; sent on, it fights there.
    u.x = e.x; u.y = e.y - (e.d / 2 + u.d / 2 + 30); u.engaged = e.id;
    expect(L.orderNote({ do: 'move', units: [u.id], x: u.x, y: u.y - 300 })).toBe('Pinned in close combat: it pulls out only slowly while the enemy is on top of it. Fall back (R) breaks off at once, under fire.');
    expect(L.orderNote({ do: 'move', units: [u.id], x: e.x, y: e.y + 100 })).toBe('Pinned in close combat: it fights where it stands until the enemy gives it room.');
    // (a withdraw order, Fall back, is never held: no word on it; nor on another side's block)
    expect(L.orderNote({ do: 'withdraw', units: [u.id] })).toBeNull();
    expect(L.orderNote({ do: 'move', units: [e.id], x: e.x, y: e.y + 300 })).toBeNull();
    // (the guns are never held on the march by an enemy on top of them, move(): nor said to be)
    const g = L.sim.units.find((v) => v.side === 'att' && v.kind === 'art');
    if (g) { g.engaged = e.id; g.x = u.x; g.y = u.y; expect(L.orderNote({ do: 'move', units: [g.id], x: g.x, y: g.y - 300 })).toBeNull(); }
  });

  it('the header gives the rules\' own day, a city\'s longer one too (SCREEN-7)', () => {
    const P = PIECES.find((x) => x.key === 'normandy-1944')!;
    const days: Record<string, [number, number]> = {};
    for (const size of ['village', 'town', 'city', 'capital'] as const) {
      const t = ticketOf(P, 11, 'att');
      const L = liveTicket({ ...t, place: { ...t.place, townSize: size } }, { me: 'att' });
      days[size] = [L.header().limit as number, L.sim.ticket.limit];
      expect(L.header().limit).toBe(L.sim.ticket.limit);
    }
    // (open ground keeps the plain day; built ground lengthens it, a capital's most)
    expect(days.village[0]).toBe(LAND.limit);
    expect(days.town[0]).toBe(LAND.limit);
    expect(days.city[0]).toBeGreaterThan(LAND.limit);
    expect(days.capital[0]).toBeGreaterThan(days.city[0]);
  });
});
