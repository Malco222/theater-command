// Fleet actions by night (release 2; src/battle/sea/sim.ts lookOut, data/battle/sea.json night): with a night on the ticket
// nobody shoots at what he cannot see, a fleet can creep close with silent guns, a star shell lights the enemy, and the
// screen is told only what its side can know. Without one, a battle is as it was to the byte.
import { describe, expect, it } from 'vitest';
import { DT, type Side } from '../src/battle/core/types';
import { sceneField, seaDesk } from '../src/battle/sea/desk';
import { SEA } from '../src/battle/sea/numbers';
import { SeaSim } from '../src/battle/sea/sim';
import { byNight, fleetTicket, moonWords, nightFor, nightWords, plainTicket, seaNightsOn, type PlainFleet } from '../src/battle/sea/ticket';
import type { SeaCommand, SeaNight, SeaUnit } from '../src/battle/sea/types';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const N = SEA.night;
const LINE: PlainFleet = { name: 'Home Fleet', nat: 'UK', ships: { ca: 3, dd: 8 } };
const FOES: PlainFleet = { name: 'Battle Fleet', nat: 'GER', ships: { ca: 3, dd: 8 } };
const DARK: SeaNight = { moon: { lit: 0, up: -10, from: 0 } };

/** A battle against a computer's admiral who neither holds his fire nor lights first, unless 'plain' is false. */
function field(night: SeaNight | null = DARK, seed = 7, plain = true): { sim: SeaSim; s: any; ids: number[]; near: () => number } {
  const sim = new SeaSim(plainTicket({ att: [LINE], def: [FOES], seed, human: 'att', admiral: true, night: night ?? undefined })), s = sim as any;
  if (plain) { s.holds.clear(); s.lightAt = { att: 0, def: 0 }; }
  const alive = (side: Side): SeaUnit[] => sim.units.filter((u) => u.side === side && u.state !== 'gone' && u.state !== 'withdrawn');
  const near = (): number => Math.min(...alive('att').flatMap((a) => alive('def').map((b) => Math.hypot(a.x - b.x, a.y - b.y))));
  return { sim, s, ids: alive('att').map((u) => u.id), near };
}
const order = (sim: SeaSim, c: SeaCommand): boolean => sim.command(c, 'att');
const until = (sim: SeaSim, done: () => boolean, most = 900): void => { for (let i = 0; i < most / DT && !sim.over && !done(); i++) sim.step(); };
const events = (sim: SeaSim, seconds: number, as: Side): { what: string; text?: string; side?: Side; unit?: number; extra?: Record<string, unknown> }[] => {
  const out: any[] = [];
  for (let i = 0; i < seconds / DT && !sim.over; i++) { sim.step(); out.push(...sim.view(as).events); }
  return out;
};

describe('in the dark', () => {
  it('no gun fires before an enemy has been made out and the guns are laid; by day they fire from as far as they reach', () => {
    const day = field(null);
    until(day.sim, () => day.sim.contactTime !== null);
    expect(day.near()).toBeGreaterThan(4800);
    const dark = field();
    until(dark.sim, () => dark.s.sighted.att !== null);
    expect(dark.near()).toBeLessThanOrEqual(N.see.ca + 60);
    expect(dark.sim.contactTime).toBeNull();
    const seen = dark.sim.t;
    until(dark.sim, () => dark.sim.contactTime !== null);
    expect(dark.sim.t - seen).toBeGreaterThanOrEqual(N.lay - 1);
  });

  it('a ship is made out further off against the moon, and by radar further still', () => {
    const at = (night: SeaNight): number => { const f = field(night); until(f.sim, () => f.s.sighted.att !== null); return f.near(); };
    const dark = at(DARK), moon = at({ moon: { lit: 1, up: 30, from: 0 } }), radar = at({ ...DARK, radar: { att: true } });
    expect(moon).toBeGreaterThan(dark + 300);
    expect(radar).toBeGreaterThan(dark + 1000);
  });

  it('ships that hold their fire are found later, open on his word with their guns laid, and catch an enemy who has seen nobody', () => {
    const { sim, s, ids, near } = field();
    expect(order(sim, { do: 'sea:holdFire', units: ids, on: true })).toBe(true);
    until(sim, () => s.sighted.att !== null);
    expect(s.sighted.def).toBeNull();
    const desk = seaDesk(sim, 'att').night!;
    expect([desk.sighted, desk.hidden, desk.met, desk.held === desk.guns]).toEqual([true, true, false, true]);
    // (the nearest he has in sight: one nearer still may lie unseen)
    expect(desk.near!).toBeGreaterThan(near() - 80);
    expect(desk.near!).toBeLessThan(N.see.ca + 100);
    until(sim, () => near() < 2700);
    expect(sim.contactTime).toBeNull();
    expect(order(sim, { do: 'sea:holdFire', units: ids, on: false })).toBe(true);
    until(sim, () => sim.contactTime !== null, 5);
    expect(sim.contactTime).not.toBeNull();
    expect(s.laid.def - sim.t).toBeGreaterThan(N.shock - 2);
    // (once the guns have met, there is no more hiding)
    expect(order(sim, { do: 'sea:holdFire', units: ids, on: true })).toBe(false);
  });

  it('they open by themselves with the enemy close aboard, or once he fires', () => {
    const { sim, s, ids, near } = field();
    order(sim, { do: 'sea:holdFire', units: ids, on: true });
    until(sim, () => s.holds.size === 0);
    expect(near() < N.point + 60 || sim.contactTime !== null).toBe(true);
    expect(sim.over).toBeNull();
  });

  it('a star shell lights the enemy before any lookout has him, and the next takes time', () => {
    const { sim, s, ids, near } = field();
    expect(order(sim, { do: 'sea:star', units: ids })).toBe(false); // (nobody in reach)
    until(sim, () => near() < 5000);
    expect(s.sighted.att).toBeNull();
    expect(order(sim, { do: 'sea:star', units: ids })).toBe(true);
    expect(order(sim, { do: 'sea:star', units: ids })).toBe(false);
    expect(seaDesk(sim, 'att').night!.star).toBeGreaterThan(80);
    until(sim, () => s.sighted.att !== null, N.star.flight + 2);
    expect(s.sighted.att).not.toBeNull();
    until(sim, () => sim.contactTime !== null, 20);
    expect(near()).toBeGreaterThan(N.see.ca);
  });

  it('ships that hold their fire open it as their own star shell bursts, and say why', () => {
    const { sim, s, ids, near } = field();
    order(sim, { do: 'sea:holdFire', units: ids, on: true });
    until(sim, () => near() < 5000);
    expect(order(sim, { do: 'sea:star', units: ids })).toBe(true);
    const told = events(sim, N.star.flight + 1, 'att').filter((e) => e.what === 'sea:openFire');
    expect(told).toHaveLength(1);
    expect(told[0]!.extra!.why).toBe('light');
    expect(s.holds.size).toBe(0);
  });

  it('by day both orders are refused, and the desk and the scene say nothing of a night', () => {
    const { sim, ids } = field(null);
    expect(order(sim, { do: 'sea:holdFire', units: ids, on: true })).toBe(false);
    expect(order(sim, { do: 'sea:star', units: ids })).toBe(false);
    expect('night' in seaDesk(sim, 'att')).toBe(false);
    expect('night' in sceneField(sim.ticket, sim, { when: { year: 1941, month: 4 }, latLon: [58, 2] })).toBe(false);
    expect(sim.view('att').units.some((u) => 'unseen' in u.extra || 'holdsFire' in u.extra)).toBe(false);
  });
});

describe('what a side is told', () => {
  it('an enemy it has not in sight says so, and nothing he does is put into words', () => {
    const { sim } = field(DARK, 11);
    expect(sim.view('att').units.filter((u) => u.side === 'def').every((u) => u.extra.unseen === true)).toBe(true);
    for (let i = 0; i < 700 / DT && !sim.over; i++) {
      sim.step();
      const v = sim.view('att'), at = new Map(v.units.map((u) => [u.id, u]));
      for (const e of v.events) {
        const u = e.unit === undefined ? undefined : at.get(e.unit);
        if (!u || u.side === 'att' || u.state === 'gone' || !u.extra.unseen) continue;
        expect([e.what, e.text]).toEqual([e.what, '']);
      }
      expect(v.events.some((e) => e.extra?.only === 'def')).toBe(false);
    }
    const fresh = field(DARK, 11), foe = fresh.sim.units.find((u) => u.side === 'def')!, mine = fresh.sim.units.find((u) => u.side === 'att')!;
    const told = (e: object): unknown => fresh.s.toldTo('att', e);
    expect(told({ what: 'sea:turn', unit: foe.id, side: 'def', text: 'A cruiser turns.', cue: 'horn' })).toEqual([{ what: 'sea:turn', unit: foe.id, side: 'def', text: '' }]);
    expect(told({ what: 'sea:turn', unit: mine.id, side: 'att', text: 'A cruiser turns.' })).toHaveLength(1);
    expect(told({ what: 'sea:sighted', unit: foe.id, side: 'def', text: 'x', extra: { only: 'def' } })).toEqual([]);
  });

  it('no aircraft fly, and torpedoes nobody saw launched are made out late', () => {
    const { sim } = field(DARK, 3);
    const all = events(sim, 900, 'att');
    expect(all.some((e) => e.what === 'sea:strike' || e.what === 'sea:airRaid')).toBe(false);
  });

  it('the water of a salvo nobody saw launched is marked only once its tracks can be seen', () => {
    // (Destroyers run in past the lookouts' range before they launch, so this one is let go by hand, out of sight.)
    const { sim, s } = field(DARK, 3);
    until(sim, () => sim.t > 5);
    const boat = sim.units.find((u) => u.side === 'def' && u.extra.cls === 'dd')!, mark = sim.units.find((u) => u.side === 'att')!;
    const water = (side: Side): number => sim.view(side).zones.filter((z) => z.kind === 'torpedo').length;
    s.bank[boat.id] = 0.2;
    s.launch(boat, mark, null);
    const salvo = s.torps[0];
    expect(salvo.unseen).toBe(true);
    expect([water('att'), water('def')]).toEqual([0, 1]);
    until(sim, () => salvo.at - sim.t <= N.fish + 1);
    expect(water('att')).toBe(0);
    until(sim, () => salvo.at - sim.t <= N.fish);
    expect(water('att')).toBe(1);
  });
});

describe('in the campaign', () => {
  type Calls = { start: (o: unknown) => unknown; save: () => unknown; r2Ship: (ids: string[]) => unknown; act: (id: string) => { note: string }; view: () => { seaNights: boolean } };
  const TC = (): Calls => (globalThis as unknown as { TC: Calls }).TC;
  const read = (): Game => loadGame((TC().save() as { text: string }).text)!;

  it('the switch is taken once from the ship list, and stays off once he turns it off, with no mark left in the save', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 11 });
    TC().r2Ship(['nicknames']);
    expect(seaNightsOn(read())).toBe(false);
    TC().r2Ship(['seanightsrule']);
    expect([seaNightsOn(read()), TC().view().seaNights]).toEqual([true, true]);
    expect(TC().act('seanightsrule:off').note).toContain('by day');
    expect(read().flags.seaNights).toBeUndefined();
    TC().r2Ship(['seanightsrule']);
    expect(seaNightsOn(read())).toBe(false);
  });

  it('about three actions in ten are fought by night, never one with a carrier, and the same one always in the same light', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 11 });
    const g = read(), guns = g.fleets.filter((f) => f.ships.cv < 1 && f.ships.ca + f.ships.dd > 0).slice(0, 2), deck = g.fleets.find((f) => f.ships.cv > 0)!;
    const of = (fs: typeof guns) => fs.map((f) => fleetTicket(g, f, 'att'));
    const meets = Array.from({ length: 60 }, (_, turn) => g.seas.map((z) => ({ turn, zone: z.id, nat: 'UK' }))).flat();
    expect(meets.some((m) => byNight(g, m, of(guns)))).toBe(false); // (the switch is off)
    g.flags.seaNights = 1;
    const dark = meets.filter((m) => byNight(g, m, of(guns)));
    expect(Math.abs(dark.length / meets.length - N.share)).toBeLessThan(0.06);
    expect(dark.every((m) => byNight(g, m, of(guns)))).toBe(true);
    expect(meets.some((m) => byNight(g, m, of([...guns, deck])))).toBe(false);
    const nights = dark.map((m) => nightFor(g, m, { att: 'UK', def: 'GER' }));
    expect(nights.every(({ moon }) => moon.lit >= 0 && moon.lit <= 1 && moon.up >= -25 && moon.up <= 55 && moon.from >= 0 && moon.from < 6.29)).toBe(true);
    expect(new Set(nights.map((n) => moonWords(n.moon))).size).toBeGreaterThan(5);
    expect(nights.some((n) => n.radar)).toBe(false);
    g.nations.GER.tech!.done.push('firecontrol');
    expect(nightWords(nightFor(g, dark[0], { att: 'UK', def: 'GER' }), { att: 'British', def: 'German' })).toMatch(/^A night action, with .*moon.*\. The German fleet has radar\.$/);
  });

  it('a sea battle of his own is offered by night only to a table that can fight one, and leaves the carriers in port', () => {
    type Spec = Record<string, unknown>;
    const T = (globalThis as unknown as { TC: { customOffer: (o: unknown) => { sea: { kinds?: { id: string }[] }; seaPlaces: { id: string }[]; kit: number }; customCheck: (s: Spec) => { ok: boolean; why?: string }; customArmy: (s: Spec, who: string) => { buys: Record<string, number> }; customSeaStart: (s: Spec) => { field: { night?: SeaNight }; look: { night?: SeaNight }; view: { sea: { night?: unknown } } } | null } }).TC;
    expect(T.customOffer({ sea: true }).sea.kinds).toBeUndefined();
    const offer = T.customOffer({ sea: true, night: true });
    expect(offer.sea.kinds!.map((k) => k.id)).toEqual(['day', 'night']);
    const spec = (kind: string, buys: Record<string, number> | null = null): Spec => ({ domain: 'sea', place: offer.seaPlaces[0].id, size: 'war', role: 'att', kind, seed: 5, me: { nat: 'UK', kit: 0, train: 1, buys }, them: { nat: 'JAP', kit: 0, train: 1 }, rules: ['seaordersrule'] });
    expect('cv' in T.customArmy(spec('night'), 'me').buys).toBe(false);
    expect(T.customCheck(spec('night', { bb: 2, cv: 1, ca: 1, dd: 1 })).why).toContain('dark');
    const night = T.customSeaStart(spec('night'))!, day = T.customSeaStart(spec('day'))!;
    expect(night.look.night!.moon).toBeDefined();
    expect(night.field.night).toEqual(night.look.night); // (the desk's: its keys Z and X)
    expect('night' in day.field).toBe(false);
    expect(night.view.sea.night).toBeDefined();
    expect('night' in day.look || 'night' in day.view.sea).toBe(false);
  });
});
