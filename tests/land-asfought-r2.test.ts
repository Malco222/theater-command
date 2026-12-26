// The tank you see is the tank that fights (release 2, looks only; LiveOpts.asfought, live.ts drawnAs; the land testers'
// REALISM2-3 and FILMS2-6 of 26 December 2026: 100 of 252 tank units of the campaign were drawn as another tank than the
// rules weigh, and three German divisions drove captured Shermans at Kharkov in April 1942).
import { describe, expect, it } from 'vitest';
import { drawnAs, liveTicket, type LiveBattle, type LiveOpts } from '../src/battle/land/live';
import { ARMOUR, kitVehicleOf } from '../src/battle/land/armour';
import { PIECES, ticketOf } from '../src/battle/land/pieces';
import type { FieldTicket } from '../src/battle/core/types';

type T = FieldTicket<never>;
/** A set piece's ticket as a campaign battle's, each side another nation's. */
function ticket(att: string, def: string, more: Partial<T> = {}): T {
  const t = ticketOf(PIECES.find((x) => x.key === 'prokhorovka-1943')!, 11, null) as unknown as T;
  const of = (s: 'att' | 'def', nat: string): T['att'] => ({ ...t[s], nat, adj: nat, forces: t[s].forces.map((f) => ({ ...f, nat })) });
  return { ...t, att: of('att', att), def: of('def', def), ...more } as T;
}
interface Block { id: number; side: string; nat: string; kind: string; team?: string; model?: string | null; captured?: string }
const HIS: LiveOpts = { me: null, ownkit: true, japan: true, armour: true };
const open = (t: T, year: number, o: LiveOpts = {}): LiveBattle => { const y = { SOV: year, GER: year, UK: year, ITA: year, USA: year, JAP: year }; return liveTicket(t as never, { ...HIS, designYears: y, kitYears: y, ...o }); };
const tanks = (L: LiveBattle): Block[] => (L.header() as unknown as { blocks: Block[] }).blocks.filter((b) => b.kind === 'arm' && !b.team);

describe('the tank you see', () => {
  it('is the one the rules weigh, by a name the 3D game has', () => {
    for (const [nat, foe] of [['GER', 'SOV'], ['UK', 'GER'], ['ITA', 'USA'], ['JAP', 'USA']]) for (const year of [1940, 1942, 1943, 1944]) {
      const L = open(ticket(nat, foe), year, { asfought: true }), all = tanks(L);
      expect(all.length).toBeGreaterThan(0);
      for (const b of all) {
        const weighed = L.sim.vehicle(L.sim.unit(b.id)!)!;
        expect(b.model, `${b.nat} ${year}: ${weighed}`).toBe(drawnAs(weighed, b.nat));
        expect(b.model).not.toMatch(/:|MediumTank|T34-85/);
      }
    }
    expect(drawnAs('PanzerIV:short', 'GER')).toBe('PanzerIV');
    expect(drawnAs('Panther', 'GER')).toBe('Panther');
    expect(drawnAs('T34-85', 'SOV')).toBe('T34');
    expect(drawnAs(null, 'GER')).toBeNull();
    // (the plain medium of 1942 has a thin plate and a small gun: never a Sherman's)
    for (const nat of ['UK', 'ITA', 'FRA', 'HUN', 'CHN']) expect(drawnAs('MediumTank', nat), nat).not.toBe('Sherman');
    expect(ARMOUR.models[kitVehicleOf('arm', 'ITA', 1943)!]).toBeDefined();
  });

  it('is a Tiger only in a heavy tank corps', () => {
    const t = ticket('GER', 'SOV'), first = t.att.forces.find((f) => f.kind === 'arm')!;
    expect(tanks(open(t, 1943, { asfought: true })).some((b) => b.model === 'Tiger')).toBe(false);
    first.heavy = true;
    const L = open(t, 1943, { asfought: true }), of = (id: number): number => L.sim.unit(id)!.corps;
    for (const b of tanks(L).filter((x) => x.nat === 'GER')) expect(b.model).toBe(of(b.id) === first.corps ? 'Tiger' : 'PanzerIV');
    expect(tanks(L).some((b) => b.model === 'Tiger')).toBe(true);
    // (the Soviet Union's heavy tank has no model in the land battles yet: her line tank)
    expect(drawnAs('T34', 'SOV', true)).toBe('T34');
  });

  it('is a captured one now and then, of the kind its last owner had', () => {
    const took = { captured: { def: { from: 'UK', n: 3 } } } as Partial<T>;
    const was = tanks(open(ticket('SOV', 'GER', took), 1942)).filter((b) => b.captured), L = tanks(open(ticket('SOV', 'GER', took), 1942, { asfought: true }));
    expect(was.length).toBe(3);
    expect(was[0].model).toBe('Sherman');
    const now = L.filter((b) => b.captured), theirs = L.filter((b) => b.side === 'def');
    expect(now.length).toBeLessThanOrEqual(theirs.length / 4);
    for (const b of now) { expect(b.captured).toBe('UK'); expect(b.model).not.toBe('Sherman'); }
  });

  it('is off unless asked, and changes nothing in the fight', () => {
    const t = ticket('GER', 'SOV'), a = open(t, 1942), b = open(t, 1942, { asfought: true });
    expect(JSON.stringify(open(t, 1942, { asfought: false }).header())).toBe(JSON.stringify(a.header()));
    expect(tanks(a).some((x) => x.model === 'LightTank')).toBe(true);
    for (let i = 0; i < 1500; i++) { a.sim.step(); b.sim.step(); }
    const at = (L: LiveBattle): string => JSON.stringify(L.sim.allBlocks().map((u) => [u.id, u.str, u.mor, u.x, u.y, u.state]));
    expect(at(b)).toBe(at(a));
  }, 120_000);
});
