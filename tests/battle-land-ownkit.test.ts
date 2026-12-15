// ODDS-1, ODDS-2 and GROUND-16 (the land playtest of 15 December 2026): the same two armies with the same kit won or lost
// by the battle's month (USA v SOV at kit 3: 71% in a 1940 field, 80% in 1943, 21% in 1944) and by the flag on the hull
// (GER v FRA 98%, FRA v GER 41%, the card 62% for both). The field's model, radio wait, telephones, foot anti-tank
// weapon, night patrol and hedge cutters went by the battle's month and by nation. The Battle rules card's "Each army
// fights with its own kit" (ownkit, ON in release 2) reads each side's own kit year instead, one table for every flag.
// Off is today's battle to the byte.
import { describe, expect, it } from 'vitest';
import { customLook, customSandbox, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { liveTicket, livePiece, type LiveOpts } from '../src/battle/land/live';
import { kitTankOf, kitVehicleOf, through } from '../src/battle/land/armour';
import { LAND } from '../src/battle/land/rules';
import { armourYear, kitYear } from '../src/campaign/tech';
import type { LandBattle } from '../src/battle/land/sim';
import { hashString } from '../src/core/rng';
import type { LandUnit } from '../src/battle/land/units';

// His game's rows (the playtester's list): looks and rules rows on; bearers, smoke and old ruts off.
const HIS = { cutters: true, hide: true, relief: true, rider: true, phones: true, patrol: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worn: true, wet: true, captured: true, wrecks: true, bearers: false, smoke: false, mud: false };
const side = (nat: string, kit: number, buys: Record<string, number>) => ({ nat, kit, train: 1, buys });
const spec = (a: ReturnType<typeof side>, d: ReturnType<typeof side>, place = 'pomorze', seed = 1): CustomSpec => ({ domain: 'land', place, size: 'great', role: 'att', seed, me: a, them: d }) as CustomSpec;
const turnOf = (year: number, month: number): number => { const t = (year - 1939) * 12 + (month - 1) - 7; return t >= 1 ? t : t + 12; };
const h = (x: unknown): string => { const s = JSON.stringify(x); return hashString(s).toString(16).padStart(8, '0') + hashString(`#${s}`).toString(16).padStart(8, '0'); };
// (a whole battle, the drill set aside: it never changes a result. Its figures and its events, the words left out: the
// after card's level, ending and lines and the dispatches' text are mended on their own (ODDS-9, ODDS-10), and nothing
// of this row's writes a word but the hedge cutters' reason, checked below)
const bare = (o: object): object => { const { lines, level, how, ...rest } = o as Record<string, unknown>; void lines; void level; void how; return rest; };
const whole = (L: { sim: LandBattle }): string => {
  (L.sim as unknown as { drill: null }).drill = null;
  for (let i = 0; !L.sim.over && i < 400000; i++) L.sim.step();
  return h({ over: bare(L.sim.over!), units: L.sim.units.map((u) => [u.id, u.str, u.x, u.y, u.state, u.mor]), log: L.sim.log.map(({ text, ...e }) => { void text; return e; }) });
};
// (the foot's own anti-tank weapon: private to the field)
const overrun = (sim: LandBattle, u: LandUnit): boolean => (sim as unknown as { ownAntiTank(u: LandUnit): boolean }).ownAntiTank(u);
const custom = (s: CustomSpec, extra: Partial<LiveOpts> = {}, year?: number) => {
  const l = customLook(s) as unknown as { ticket: Parameters<typeof liveTicket>[0]; live: Partial<LiveOpts> };
  const t = structuredClone(l.ticket);
  if (year) t.turn = turnOf(year, 9);
  return liveTicket(t, { ...HIS, ...l.live, ...extra } as LiveOpts);
};

describe('ownkit off: today\'s battle to the byte', () => {
  // (the digests of the base, f46c4c029, with the same rows: a later rule that moves them re-pins them)
  const BASE: [string, () => { sim: LandBattle }][] = [
    ['eccce7f457414171', () => custom(spec(side('GER', 3, { arm: 1, inf: 2 }), side('FRA', 3, { arm: 1, inf: 2 })))],
    ['ed279c7b34151e8e', () => custom(spec(side('USA', 1, { arm: 1, inf: 2 }), side('SOV', 4, { arm: 1, inf: 2 }), 'pomorze', 7))],
    ['b6e28a97bd4a5d66', () => custom(spec(side('UK', 4, { arm: 2, inf: 1 }), side('ITA', 2, { inf: 2 }), 'maine', 3))],
    ['60a97197bcc7e968', () => livePiece('normandy-1944', undefined, { ...HIS } as LiveOpts)],
  ];
  it('a battle of your own and a set piece, the row left out', () => {
    for (const [digest, open] of BASE) expect(whole(open())).toBe(digest);
  });
  it('the row false is the row left out', () => {
    expect(whole(custom(spec(side('GER', 3, { arm: 1, inf: 2 }), side('FRA', 3, { arm: 1, inf: 2 })), { ownkit: false }))).toBe(BASE[0][0]);
    expect(whole(livePiece('normandy-1944', undefined, { ...HIS, ownkit: false } as LiveOpts))).toBe(BASE[3][0]);
  });
});

describe('ownkit on: the battle\'s month no longer moves the battle', () => {
  it('USA v SOV at kit 3, the same seed, fought in a 1940, a 1943 and a 1944 field: the same battle', () => {
    const s = spec(side('USA', 3, { arm: 1, inf: 2 }), side('SOV', 3, { arm: 1, inf: 2 }));
    const d = [1940, 1943, 1944].map((y) => whole(custom(s, { ownkit: true }, y)));
    expect(d[1]).toBe(d[0]);
    expect(d[2]).toBe(d[0]);
    // (and off, the month moved it: the fault)
    expect(whole(custom(s, {}, 1940))).not.toBe(whole(custom(s, {}, 1944)));
  });
});

describe('ownkit on: each side by its own kit, one table for every flag', () => {
  it('each army keeps its own tank line by its kit\'s year, the generic where its own has nothing newer', () => {
    const at = (nat: string) => [1939, 1940, 1941, 1942, 1943, 1944, 1945].map((y) => kitTankOf(nat, y));
    expect(at('GER')).toEqual(['PanzerIV:short', 'PanzerIV:short', 'PanzerIV:short', 'PanzerIV', 'PanzerIV', 'Panther', 'Panther']);
    expect(at('USA')).toEqual(['LightTank', 'LightTank', 'LightTank', 'Sherman', 'Sherman', 'Sherman', 'Sherman']);
    expect(at('SOV')).toEqual(['LightTank', 'LightTank', 'T34', 'T34', 'T34', 'T34-85', 'T34-85']);
    expect(at('UK')).toEqual(['Matilda', 'Matilda', 'Matilda', 'MediumTank', 'Sherman', 'Sherman', 'Sherman']);
    // (France's Char B1 and Italy's M13 are their only models: their 1942 kit on, the plain medium)
    expect(at('FRA')).toEqual(['CharB1', 'CharB1', 'CharB1', 'MediumTank', 'MediumTank', 'MediumTank', 'MediumTank']);
    expect(at('ITA')).toEqual(['M13', 'M13', 'M13', 'MediumTank', 'MediumTank', 'MediumTank', 'MediumTank']);
    expect(at('JAP')).toEqual(['Type97', 'Type97', 'Type97', 'Type97:47', 'Type97:47', 'Type97:47', 'Type97:47']);
    for (const nat of ['GER', 'USA', 'SOV', 'UK', 'FRA', 'ITA', 'JAP']) for (const y of [1940, 1943, 1944]) expect(kitVehicleOf('arm', nat, y)).toBe(kitTankOf(nat, y));
  });

  it('a gun\'s hollow-charge round by its own kit\'s year, not the month', () => {
    const T41 = turnOf(1941, 6), T43 = turnOf(1943, 6);
    expect(through('PanzerIV:short', 'Matilda', 'front', 500, T41)).toBe(0);
    expect(through('PanzerIV:short', 'Matilda', 'front', 500, T43)).toBeGreaterThan(0);
    expect(through('PanzerIV:short', 'Matilda', 'front', 500, T41, 1943)).toBe(through('PanzerIV:short', 'Matilda', 'front', 500, T43));
    expect(through('PanzerIV:short', 'Matilda', 'front', 500, T43, 1941)).toBe(0);
  });

  it('GER v FRA at the same kit: the same radio wait, telephones, fallback and foot anti-tank for each flag', () => {
    const L = custom(spec(side('FRA', 3, { arm: 1, inf: 2 }), side('GER', 3, { arm: 1, inf: 2 })), { ownkit: true });
    const sim = L.sim;
    expect(sim.ownkit).toBe(true);
    expect(sim.ownYears).toEqual({ FRA: 1943, GER: 1943 });
    const of = (s: 'att' | 'def', kind: string) => sim.units.find((u) => u.side === s && u.kind === kind && !u.team)!;
    const fra = of('att', 'inf'), ger = of('def', 'inf');
    expect(fra.nat).toBe('FRA');
    expect(ger.nat).toBe('GER');
    expect(sim.radioOf(fra)).toBe(sim.radioOf(ger));
    expect(sim.radioOf(ger)).toBe(1);
    expect(sim.fallbackOf(fra)).toBe(sim.fallbackOf(ger));
    expect(sim.fallbackOf(ger)).toBe('radio');
    expect(overrun(sim, fra)).toBe(overrun(sim, ger));
    expect(overrun(sim, fra)).toBe(true);
    // (the clock started: the defence's wires laid, the night's patrol out, France's rifle block sending it)
    (sim as unknown as { patrolBy: number }).patrolBy = fra.id;
    for (let i = 0; i < 40 && !sim.wires.length; i++) sim.step();
    expect(sim.wires.length).toBeGreaterThan(0);
    for (const w of sim.wires) expect(w.lines).toBe(LAND.phones.lines._);
    // (the night patrol: every army's the same size, France's 2 riflemen as Germany's 10 would be)
    expect(sim.nightPatrol?.men).toBe(LAND.patrol.size._);
    // (off, the flags differ: the fault)
    const O = custom(spec(side('FRA', 3, { arm: 1, inf: 2 }), side('GER', 3, { arm: 1, inf: 2 }))).sim;
    const fo = O.units.find((u) => u.side === 'att' && u.kind === 'inf')!, go = O.units.find((u) => u.side === 'def' && u.kind === 'inf')!;
    expect(O.radioOf(fo)).not.toBe(O.radioOf(go));
  });

  it('a 1942 kit waits on runners and has no launcher; a 1943 kit has both, whatever its flag', () => {
    const L = custom(spec(side('SOV', 2, { arm: 1, inf: 2 }), side('USA', 3, { arm: 1, inf: 2 })), { ownkit: true });
    const sim = L.sim;
    // (kit 2 is the 1941 kit: Medium tanks done, so its kit year is 1942; kit 3 adds Heavy tanks, 1943)
    expect(sim.ownYears).toEqual({ SOV: 1942, USA: 1943 });
    const sov = sim.units.find((u) => u.side === 'att' && u.kind === 'inf')!, usa = sim.units.find((u) => u.side === 'def' && u.kind === 'inf')!;
    expect(sim.radioOf(sov)).toBe(1.25);
    expect(sim.radioOf(usa)).toBe(1);
    expect(sim.fallbackOf(sov)).toBe('runner');
    expect(sim.fallbackOf(usa)).toBe('radio');
    expect(overrun(sim, sov)).toBe(false);
    expect(overrun(sim, usa)).toBe(true);
    expect(sim.vehicle(sim.units.find((u) => u.side === 'att' && u.kind === 'arm')!)).toBe('T34');
    expect(sim.vehicle(sim.units.find((u) => u.side === 'def' && u.kind === 'arm')!)).toBe('Sherman');
  });

  it('hedge cutters come with the 1944 kit, not in July 1944', () => {
    // (the hedges as the 3D game lays them on the field: one line across it)
    const hedged = (L: { sim: LandBattle }): LandBattle => { L.sim.hedgesOn([{ kind: 'hedge', points: [[50, L.sim.field.h / 2], [L.sim.field.w - 50, L.sim.field.h / 2]] }]); return L.sim; };
    const sim = hedged(custom(spec(side('UK', 4, { arm: 2, inf: 1 }), side('ITA', 2, { inf: 2 }), 'maine', 3), { ownkit: true }, 1943));
    const tank = sim.units.find((u) => u.side === 'att' && u.kind === 'arm')!;
    expect(sim.kitYear(tank)).toBe(1944);
    expect(sim.hedges.length).toBeGreaterThan(0);
    expect(sim.cutterOf(tank)).toBe(true);
    // (off, in a 1943 field: none)
    const O = hedged(custom(spec(side('UK', 4, { arm: 2, inf: 1 }), side('ITA', 2, { inf: 2 }), 'maine', 3), {}, 1943));
    const t2 = O.units.find((u) => u.side === 'att' && u.kind === 'arm')!;
    expect(O.cutterOf(t2)).toBe(false);
    expect(O.cutWhy(t2)).toBe('Hedge cutters come in July 1944.');
    // (on, a 1943 kit: none, and the line says why)
    const P = hedged(custom(spec(side('UK', 3, { arm: 2, inf: 1 }), side('ITA', 2, { inf: 2 }), 'maine', 3), { ownkit: true }));
    const t3 = P.units.find((u) => u.side === 'att' && u.kind === 'arm')!;
    expect(P.cutterOf(t3)).toBe(false);
    expect(P.cutWhy(t3)).toBe('Hedge cutters come with the 1944 kit.');
  });
});

describe('the kit year: each side\'s own research, never the calendar or the newer side\'s', () => {
  it('a battle of your own: each side its own kit\'s year', () => {
    const l = customLook(spec(side('USA', 1, { arm: 1, inf: 2 }), side('SOV', 4, { arm: 1, inf: 2 }))) as unknown as { live: { kitYears: Record<string, number> } };
    expect(l.live.kitYears).toEqual({ USA: 1939, SOV: 1944 });
    for (const [kit, year] of [[1, 1939], [2, 1942], [3, 1943], [4, 1944]]) {
      const l2 = customLook(spec(side('GER', kit, { arm: 1, inf: 2 }), side('FRA', 3, { arm: 1, inf: 2 }))) as unknown as { live: { kitYears: Record<string, number> } };
      expect(l2.live.kitYears.GER).toBe(year);
    }
  });
  it('the campaign\'s: by the tank rows done, the month never read (armourYear, the looks, still reads it after Heavy tanks)', () => {
    const box = customSandbox(spec(side('GER', 3, { arm: 1, inf: 2 }), side('FRA', 1, { arm: 1, inf: 2 })))!;
    const g = box.g;
    expect(kitYear(g, 'GER')).toBe(1943);
    expect(kitYear(g, 'FRA')).toBe(1939);
    const was = g.turn;
    g.turn = turnOf(1945, 3);
    expect(kitYear(g, 'GER')).toBe(1943);
    expect(armourYear(g, 'GER')).toBe(1945);
    g.turn = was;
    g.nations.GER.tech!.done.push('latetanks');
    expect(kitYear(g, 'GER')).toBe(1944);
  });
});
