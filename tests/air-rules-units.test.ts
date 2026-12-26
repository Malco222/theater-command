// The fighters in their air force's own tactical units (switch 'units', src/battle/air/squadrons.ts; Brian, 11 December
// 2026: "the fighter wings are too big with 100 fighters"). Off, a campaign fighter group comes into the air battle as
// one block, as today. On, a group bigger than one and a half of its air force's tactical groups comes up as several,
// each its own air group of the battle, named as its air force named it, on its own airfield; the campaign's count is
// the same and the battle hands every part's losses back to the group it came from.
import { afterEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { AirSim } from '../src/battle/air/sim';
import { airRules, airRulesOff } from '../src/battle/air/rules';
import { evenShares, partName, partsOf, squadOf, tacticalOf } from '../src/battle/air/squadrons';
import type { AirPlace } from '../src/battle/air/types';
import type { FieldTicket } from '../src/battle/core/types';
import { battleCalls } from '../unreal/TheaterCommand/Rules/battle-bridge';

type Ticket = FieldTicket<AirPlace>;
// The stand-in Bremen raid of the stock film (tools/air-record/spread.ts), imported as the module it is (tools/ is not in tsconfig).
interface Spread { bremen: (escorted: boolean) => { t: Ticket }; flyOnce: (t: Ticket, seed: number, show?: boolean) => { bmrLost: number; escLost: number; defLost: number; dropped: number } }
const spread = (): Promise<Spread> => import(/* @vite-ignore */ ['..', 'tools', 'air-record', 'spread'].join('/')) as Promise<Spread>;

const fly = (t: Ticket, seed: number): AirSim => {
  const s = new AirSim({ ...t, seed }, { show: true });
  s.ai.att = true; s.ai.def = true;
  let g = 0;
  while (!s.over && g++ < 200_000) s.step();
  return s;
};

afterEach(() => airRulesOff());

describe('tactical units: words and sizes (data/battle/air-units.json)', () => {
  it('each air force its own tactical group and squadron, in its own words', () => {
    expect(tacticalOf('GER')).toMatchObject({ group: 40, sq: 12, word: 'Gruppe', sqWord: 'Staffel' });
    expect(tacticalOf('UK')).toMatchObject({ group: 36, sq: 12, word: 'Wing', sqWord: 'Squadron' });
    expect(tacticalOf('USA')).toMatchObject({ group: 48, sq: 16 });
    expect(tacticalOf('ZZZ')).toEqual(tacticalOf('_default'));
  });

  it('a group of up to one and a half tactical groups stays one; a bigger one comes up as its tactical groups', () => {
    expect(partsOf(59, 'GER')).toBe(1);
    expect(partsOf(60, 'GER')).toBe(2);
    expect(partsOf(161, 'GER')).toBe(4);
    expect(partsOf(250, 'GER')).toBe(6);
    expect(partsOf(24, 'USA')).toBe(1);
    expect(partsOf(100, 'UK')).toBe(3);
    expect(evenShares(161, 4)).toEqual([41, 40, 40, 40]);
    expect(evenShares(7, 3).reduce((a, b) => a + b, 0)).toBe(7);
  });

  it('named as their air force named them', () => {
    expect([1, 2, 3, 4].map((k) => partName('Jagdgeschwader 1', 'GER', k, 4))).toEqual(['I./JG 1', 'II./JG 1', 'III./JG 1', 'IV./JG 1']);
    expect(partName('ZG 26', 'GER', 2, 3)).toBe('II./ZG 26');
    expect(partName('Luftflotte 3 fighters', 'GER', 2, 3)).toBe('II. Gruppe, Luftflotte 3 fighters');
    expect(partName('56th Fighter Group', 'USA', 2, 2)).toBe('56th Fighter Group B');
    expect(partName('No. 11 Group', 'UK', 2, 3)).toBe('No. 11 Group, 2nd Wing');
    expect(partName('Jagdgeschwader 1', 'GER', 1, 1)).toBe('Jagdgeschwader 1');
    // An American group flew as an A and a B group, never an E; a bigger one is numbered.
    expect(partName('1st Pursuit Group', 'USA', 5, 5)).toBe('1st Pursuit Group (5 of 5)');
    // Never a wing of a wing, a flottilj of a flottilj.
    expect(partName('No. 1 Wing RCAF', 'CAN', 2, 3)).toBe('No. 1 Wing RCAF (2 of 3)');
    expect(partName('Flygflottilj F 1', 'SWE', 1, 2)).toBe('Flygflottilj F 1 (1 of 2)');
    // A Soviet air division fought as its regiments.
    expect(partName('11th Fighter Aviation Division', 'SOV', 2, 11)).toBe('11th Fighter Aviation Division, 2nd Regiment');
    // A Gruppe's Staffeln number on from the Gruppe before; at the battle's scale each its share of the models.
    expect(squadOf('II./JG 1', 'GER', 40, 20)).toEqual({ of: 7, aircraft: 12, names: ['4./JG 1', '5./JG 1', '6./JG 1'] });
    expect(squadOf('354th Fighter Group', 'USA', 48, 24).names).toEqual(['1st Squadron', '2nd Squadron', '3rd Squadron']);
    expect(squadOf('No. 11 Group, 2nd Wing', 'UK', 4, 2)).toEqual({ of: 2, aircraft: 12, names: ['1st Squadron'] });
  });
});

describe('the Bremen raid with the switch (the stock film: 161 Fw 190s of "Jagdgeschwader 1")', () => {
  it('off: one block of 161, as today; nothing on the view for the squadrons', async () => {
    const { bremen } = await spread();
    const s = new AirSim(bremen(true).t, { show: true });
    const def = s.units.filter((u) => u.side === 'def');
    expect(def.map((u) => [u.name, u.n0])).toEqual([['Jagdgeschwader 1', 161]]);
    expect(s.units.some((u) => (u.extra as { squad?: unknown } | undefined)?.squad)).toBe(false);
  });

  it('on: four Gruppen of 41, 40, 40 and 40, each on its own field, with its Staffeln for the 3D game; the escort of 24 one group', async () => {
    const { bremen } = await spread();
    const { t } = bremen(true);
    airRules({ units: true });
    const s = new AirSim(t, { show: true });
    const def = s.units.filter((u) => u.side === 'def');
    expect(def.map((u) => [u.name, u.n0])).toEqual([['I./JG 1', 41], ['II./JG 1', 40], ['III./JG 1', 40], ['IV./JG 1', 40]]);
    expect(new Set(def.map((u) => u.corps)).size).toBe(1);
    expect(new Set(def.map((u) => u.id)).size).toBe(4);
    // Each on its own field, at least four kilometres from the next.
    for (let i = 1; i < def.length; i++) expect(Math.hypot(def[i].x - def[i - 1].x, def[i].y - def[i - 1].y)).toBeGreaterThan(4_000);
    const squads = def.map((u) => (u.extra as { squad: { names: string[] } }).squad.names);
    expect(squads.flat()).toEqual(Array.from({ length: 12 }, (_, i) => `${i + 1}./JG 1`));
    const esc = s.units.filter((u) => u.side === 'att' && u.air === 'ftr');
    expect(esc.map((u) => [u.name, u.n0])).toEqual([['354th Fighter Group', 24]]);
    // The scale is the battle's, the same for every part (one model stands for the same number of aircraft).
    expect(new Set(s.units.map((u) => u.per)).size).toBe(1);
  });

  it("on: what the battle hands back is by the campaign's group, the parts summed; the count flown is the campaign's", async () => {
    const { bremen } = await spread();
    const { t } = bremen(true);
    airRules({ units: true });
    const s = fly(t, t.seed);
    const o = s.outcome();
    const corps = t.def.forces.map((f) => f.corps);
    expect(o.groups.filter((g) => g.side === 'def').map((g) => g.id)).toEqual(corps);
    expect(o.groups.find((g) => g.id === corps[0])!.flewFtr).toBe(161);
    const lostParts = s.units.filter((u) => u.side === 'def').reduce((a, u) => a + u.n0 - u.n, 0);
    expect(o.groups.find((g) => g.id === corps[0])!.lostFtr).toBe(lostParts);
  });

  it("on: the raid card still holds over many days (each side's losses within a fifth of the card on average)", async () => {
    const { bremen, flyOnce } = await spread();
    const { t } = bremen(true);
    airRules({ units: true });
    const N = 24;
    let b = 0, d = 0;
    for (let k = 0; k < N; k++) { const r = flyOnce(t, (t.seed + k * 7919) >>> 0); b += r.bmrLost; d += r.defLost; }
    expect(b / N).toBeGreaterThan(t.place.forecast.bmr * 0.8);
    expect(b / N).toBeLessThan(t.place.forecast.bmr * 1.2);
    expect(d / N).toBeGreaterThan(t.place.forecast.foe * 0.7);
    expect(d / N).toBeLessThan(t.place.forecast.foe * 1.3);
  });
});

describe('the 3D game sets the switches through the battle bridge (TC.airRules)', () => {
  it('those given are set, the others kept; with none it answers which are on', () => {
    const TC = battleCalls({ game: () => null as never, attack: () => null });
    expect(TC.airRules()).toEqual({ units: false, day: false, aces: false, rejoin: false, crash: false });
    expect(TC.airRules({ units: true, day: true })).toEqual({ units: true, day: true, aces: false, rejoin: false, crash: false });
    expect(TC.airRules({ day: false, aces: 1 })).toEqual({ units: true, day: false, aces: true, rejoin: false, crash: false });
    expect(TC.airRules({ nonsense: true })).toEqual({ units: true, day: false, aces: true, rejoin: false, crash: false });
    expect(TC.airRules({ units: false, aces: false })).toEqual({ units: false, day: false, aces: false, rejoin: false, crash: false });
  });
});

describe("the 3D game's side (Unreal-only files, read as text: they cannot be built here)", () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
  it('four rows on the Battle rules card, off there, shipped on, and told to the rules before each battle in the air', () => {
    const rows = src('Battle/LandLive.cpp'), ship = src('Release2Ship.cpp'), sky = src('Battle/AirBattle.cpp');
    for (const [key, off, on] of [['flyRealUnits', 'TheaterAirNoRealUnits', 'TheaterAirRealUnits'], ['flyDayLuck', 'TheaterAirNoDayLuck', 'TheaterAirDayLuck'], ['flyAces', 'TheaterAirNoAces', 'TheaterAirAces'], ['flyCrashes', 'TheaterAirNoCrashes', 'TheaterAirCrashes']]) {
      expect(rows).toMatch(new RegExp(`\\{ TEXT\\("${key}"\\), TEXT\\("[^"]+"\\), TEXT\\("[^"]+"\\), TEXT\\("${off}"\\), false, TEXT\\("${on}"\\) \\}`));
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${key}"\\), EKind::LandRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${key}"\\), true, `));
      expect(sky).toContain(`FLandLive::RuleNow(TEXT("${key}"))`);
    }
    // Told before the battle's own call, in the shape TC.airRules takes.
    const at = sky.indexOf('CallBattle(TEXT("airRules")'), start = sky.indexOf('CallBattle(Function, ArgumentsJson');
    expect(at).toBeGreaterThan(0);
    expect(at).toBeLessThan(start);
    expect(sky).toContain('[{\\"units\\":%s,\\"day\\":%s,\\"aces\\":%s,\\"rejoin\\":%s,\\"crash\\":%s}]');
    // A battle of your own opens with no war running: the call must be among those answered then.
    const own = src('Campaign/CampaignSession.cpp');
    const set = own.slice(own.indexOf('bool IsOwnBattle('), own.indexOf('return Own.Contains(Function);'));
    expect(set).toContain('TEXT("airRules")');
  });
  it("the show reads a group's squadrons and a box's veteran crews", () => {
    const feed = src('Battle/AirFeed.cpp');
    expect(feed).toContain('X["squad"]');
    expect(feed).toContain('X["vets"]');
  });
});
