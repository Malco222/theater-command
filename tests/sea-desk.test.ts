// What a live sea battle tells the 3D game's desk (Battle/SEA-LIVE.md; src/battle/sea/desk.ts): the 'sea' block on every
// view of a fleet action, the 'head' and the 'look' its start hands over, and the 'after' at its end. All of it is told,
// never reckoned with: a battle whose block is read is the battle whose block is not, to the byte.
import { describe, expect, it } from 'vitest';
import { afterLines, people, seaAfter, seaDesk, seaHead, type SeaAfter, type SeaDesk, type SeaHead } from '../src/battle/sea/desk';
import { PRACTICE, practiceTicket } from '../src/battle/sea/practice';
import { SeaSim, type SeaLosses } from '../src/battle/sea/sim';
import { plainTicket } from '../src/battle/sea/ticket';
import type { SeaTicket } from '../src/battle/sea/types';
import type { Side } from '../src/battle/core/types';
import NATIONS from '../data/campaign/nations.json';
import { battleCalls } from '../unreal/TheaterCommand/Rules/battle-bridge';

/** A battle played to its end by both staffs, a view each second; 'read': the desk is asked for with every view. */
function played(t: SeaTicket, read: boolean): string {
  const s = new SeaSim(t), out: unknown[] = [];
  s.ai.att = true; s.ai.def = true;
  let desk: SeaDesk | null = null;
  while (!s.over) {
    for (let k = 0; k < 10 && !s.over; k++) s.step();
    if (read) for (const me of ['att', 'def'] as Side[]) { desk = seaDesk(s, me, desk); seaHead(t, me); }
    const v = s.view('att');
    out.push([v.t, v.units, v.events, v.zones, v.balance, v.breaking]);
  }
  return JSON.stringify([out, s.over]);
}

describe('the desk is told, never reckoned with', () => {
  it.each([[0, 11], [1, 12], [4, 13]])('practice action %i: the same battle to the byte with the block read and not', (n, seed) => {
    expect(played(practiceTicket(PRACTICE[n], seed), true) === played(practiceTicket(PRACTICE[n], seed), false)).toBe(true);
  }, 120_000);
});

type View = { t: number; me: Side; over: unknown; sea: SeaDesk; units: { id: number; side: Side; nat: string; name: string; state: string; x: number; y: number; abilities?: { key: string; winding: boolean; ready?: number }[]; extra: { cls: string } }[]; ai: Record<Side, boolean> };
type Opened = { field: Record<string, unknown>; head: SeaHead; look: Record<string, unknown>; view: View };

/** A practice action opened on the bridge as a battle of his own is, his the side asked for. */
function opened(t: SeaTicket) {
  const TC = battleCalls({ game: () => { throw new Error('no war is needed'); }, attack: () => null });
  const st = TC.seaStartOn(t, { when: { year: 1941, month: 4 }, latLon: [57.5, 3.5] }, () => ({ booked: true })) as unknown as Opened;
  return { TC, st };
}

describe('the sea block of a live view', () => {
  it('opens quiet, with the staff\'s own odds and chance, and names every piece', () => {
    const t = practiceTicket(PRACTICE[1], 5), { st } = opened(t);
    expect(Object.keys(st)).toEqual(['field', 'head', 'look', 'view']);
    const sea = st.view.sea;
    expect(Object.keys(sea)).toEqual(['quiet', 'broken', 'near', 'odds', 'chance', 'minutes', 'orders', 'called', 'strike']);
    expect(sea.quiet).toBe(true);
    expect(sea.broken).toBeNull();
    expect(sea.near).toEqual({ att: 0, def: 0 });
    expect(sea.odds).toBeCloseTo(t.reckoning.odds, 3);
    expect(sea.odds).toBe(st.head.odds);
    expect(sea.chance).toBeCloseTo(st.head.chance, 2);
    expect(sea.minutes).toBeGreaterThan(0);
    expect(sea.orders).toEqual({});
    expect(Object.keys(sea.called).length).toBe(st.view.units.length);
    // His carriers, and only his, say when they can strike.
    const mine = st.view.units.filter((u) => u.side === 'att' && u.extra.cls === 'cv').map((u) => String(u.id));
    expect(mine.length).toBe(3);
    expect(Object.keys(sea.strike)).toEqual(mine);
    for (const u of st.view.units) { expect(u.nat).toBe(u.side === 'att' ? 'UK' : 'ITA'); expect(!!u.abilities).toBe(u.extra.cls === 'cv'); }
  });

  it('shows his orders as the sim holds them, and never one of the enemy\'s', () => {
    const { TC, st } = opened(practiceTicket(PRACTICE[0], 6));
    const mine = st.view.units.filter((u) => u.side === 'att'), foe = st.view.units.find((u) => u.side === 'def')!;
    const see = (): SeaDesk => (TC.battleView() as unknown as View).sea;
    expect(TC.battleOrder({ do: 'move', units: [mine[0].id], x: 1000.4, y: 2000 } as never).ok).toBe(true);
    expect(see().orders[mine[0].id]).toEqual({ kind: 'move', x: 1000, y: 2000 });
    TC.battleOrder({ do: 'attack', units: [mine[1].id, mine[2].id], target: foe.id } as never);
    expect(see().orders[mine[1].id]).toEqual({ kind: 'attack', target: foe.id, fleet: true });
    TC.battleOrder({ do: 'hold', units: [mine[3].id] } as never);
    TC.battleOrder({ do: 'withdraw', units: [mine[4].id] } as never);
    const o = see().orders;
    expect(o[mine[3].id]).toEqual({ kind: 'hold' });
    expect(o[mine[4].id]).toEqual({ kind: 'leave' });
    const his = new Set(mine.map((u) => String(u.id)));
    expect(Object.keys(o).every((id) => his.has(id))).toBe(true);
    TC.battleSpeed(1);
    for (let k = 0; k < 40; k++) for (const id of Object.keys((TC.battleTick(4) as unknown as View).sea.orders)) expect(his.has(id)).toBe(true);
  });

  it('counts his worn aircraft on the name and says why a strike must wait; of the enemy\'s carriers it says neither', () => {
    // Carriers on both sides: his strike is flown, comes home and is armed again.
    const t = plainTicket({ att: [{ name: 'Home Fleet', nat: 'UK', ships: { cv: 2, ca: 4, dd: 8 } }], def: [{ name: 'Mobile Fleet', nat: 'JAP', ships: { cv: 2, bb: 1, ca: 3, dd: 8 } }], seed: 4, human: 'att' });
    const { TC, st } = opened(t);
    const cv = st.view.units.find((u) => u.side === 'att' && u.extra.cls === 'cv')!.id, foes = st.view.units.filter((u) => u.side === 'def' && u.extra.cls === 'cv').map((u) => u.id);
    TC.battleSpeed(1);
    const said = new Set<string>();
    let flown = false, v = st.view;
    for (let k = 0; k < 400 && !v.over; k++) {
      const s = v.sea.strike[cv];
      expect(v.sea.strike[foes[0]]).toBeUndefined();
      for (const id of foes) expect(v.sea.called[id]).not.toMatch(/aircraft/);
      if (s.ready) { expect(s).toEqual({ ready: true, in: 0 }); flown = TC.battleOrder({ do: 'ability', key: 'strike', units: [cv], target: v.units.find((u) => u.side === 'def' && u.state === 'steady')?.id ?? foes[0] } as never).ok || flown; } else said.add(s.why!);
      v = TC.battleTick(4) as unknown as View;
    }
    expect(flown).toBe(true);
    expect([...said].every((w) => /^(Her aircraft|None of her|She |The action)/.test(w))).toBe(true);
    expect(said.has('Her aircraft are being armed.')).toBe(true);
  }, 60_000);

  it('keeps the odds and the chance it last showed once the action is over', () => {
    const { TC } = opened(practiceTicket(PRACTICE[0], 6));
    let last = TC.battleTick(4) as unknown as View;
    TC.battleOrder({ do: 'dice' } as never);
    for (let k = 0; k < 20 && !last.over; k++) { const was = last; last = TC.battleTick(4) as unknown as View; if (last.over) { expect(last.sea.odds).toBe(was.sea.odds); expect(last.sea.near).toEqual(was.sea.near); expect(last.sea.chance).toBe(was.sea.chance); } }
    expect(last.over).toBeTruthy();
  });
});

describe('what a live sea battle opens and closes with', () => {
  it('the head has the title, the sides and the staff\'s chance for his side', () => {
    const t = practiceTicket(PRACTICE[3], 5, 'def'), { st } = opened(t);
    expect(st.head).toMatchObject({ title: 'Outgunned', date: 'Practice', zoneName: 'North Sea', att: { nat: 'UK', human: false, fleets: ['Home Fleet'], ships: { bb: 2, cv: 0, ca: 4, dd: 10 } }, def: { nat: 'GER', human: true, fleets: ['Battle Fleet'] } });
    expect(st.head.chance).toBeCloseTo(1 - seaHead(t, 'att').chance, 3);
    expect(st.view.me).toBe('def');
  });

  it('the look is the field a recording opens with', () => {
    const { st } = opened(practiceTicket(PRACTICE[0], 5));
    expect(Object.keys(st.look)).toEqual(['size', 'edge', 'zoneName', 'title', 'date', 'when', 'lat', 'lon', 'att', 'def', 'classes', 'torp', 'strike', 'wind']);
    expect(st.look).toMatchObject({ when: { year: 1941, month: 4 }, lat: 57.5, lon: 3.5 });
  });

  it.each(['att', 'def'] as Side[])('the after card is told from his side (%s)', (me) => {
    const t = practiceTicket(PRACTICE[0], 21, me), { TC, st } = opened(t);
    TC.battleSpeed(4);
    let v = st.view;
    for (let k = 0; k < 600 && !v.over; k++) v = TC.battleTick(4) as unknown as View;
    const r = v.over as { winner: Side; level: string; extra: SeaLosses };
    const end = TC.battleEnd() as unknown as { R: number; booked: boolean; after: SeaAfter };
    expect(end.booked).toBe(true);
    const a = end.after;
    expect(Object.keys(a)).toEqual(['won', 'level', 'title', 'kicker', 'lines', 'mine', 'theirs', 'expected']);
    expect(a.won).toBe(r.winner === me);
    expect(a.level).toMatch(a.won ? /victory$/ : /defeat$/);
    expect(a.title).toBe('Two battle lines');
    const sunk = (s: Side): number => t.place.fleets.filter((f) => f.side === s).reduce((n, f) => n + Object.values(r.extra.sunk[f.id] ?? {}).reduce((x, y) => x + (y ?? 0), 0), 0);
    const all = (x: Record<string, number>): number => Object.values(x).reduce((n, y) => n + y, 0);
    expect(all(a.mine)).toBe(sunk(me));
    expect(all(a.theirs)).toBe(sunk(me === 'att' ? 'def' : 'att'));
    expect(a.lines.length).toBeGreaterThan(0);
    expect(a.expected).toMatch(/staff (expected|feared): they|^It could have gone either way: the staff gave you about \d+%\.$/);
  }, 60_000);

  it('handed to the staff before a shot, the card says so and no more', () => {
    const t = practiceTicket(PRACTICE[0], 3), { TC } = opened(t);
    TC.battleOrder({ do: 'dice' } as never);
    let v = TC.battleTick(1) as unknown as View;
    for (let k = 0; k < 5 && !v.over; k++) v = TC.battleTick(4) as unknown as View;
    const r = v.over as never, lines = afterLines(t, r, 'att');
    expect(lines[0]).toMatch(/^The staff settled.*no shot had been fired\.$/);
    expect(lines.some((l) => l.startsWith('Before you handed it'))).toBe(false);
    expect(seaAfter(t, r, 'att', { told: { att: { bb: 0, cv: 0, ca: 1, dd: 2 }, def: { bb: 0, cv: 0, ca: 0, dd: 0 } } }).lines.at(-1)).toBe('In all you lost 1 cruiser and 2 destroyers, the GERs no ship.');
  });
});

describe('a people by its adjective', () => {
  it('no nation of the game makes a word English has not', () => {
    const adjs = Object.values(NATIONS as unknown as Record<string, { adj?: string }>).flatMap((n) => (n.adj ? [n.adj] : []));
    expect(adjs.length).toBeGreaterThan(20);
    for (const [adj, said] of [['British', 'the British'], ['French', 'the French'], ['Free French', 'the Free French'], ['Japanese', 'the Japanese'], ['Chinese', 'the Chinese'], ['Dutch', 'the Dutch'], ['Swiss', 'the Swiss'], ['German', 'the Germans'], ['American', 'the Americans'], ['Soviet', 'the Soviets'], ['Polish', 'the Poles'], ['New Zealand', 'the New Zealanders'], ['Thai', 'the Thais'], ['Turkish', 'the Turks']]) expect(people(adj)).toBe(said);
    for (const adj of adjs) expect(people(adj)).not.toMatch(/(shs|chs|eses|sss)$/);
  });
});
