// The air battle's words after a raid and at its start, as the air battle tester found them on 26 December 2026
// (/mnt/project-files/playtest/air-battles-1226/FINDINGS.md): a raid that came through stamped a defeat with no reason
// (find 2), odds the raid card never showed (6), what the enemy's controllers do told to the raider (8), an ally's
// squadron under the wrong country (9), and bombers that never took off said to have jettisoned their bombs (11).
import { describe, expect, it } from 'vitest';
import { afterCard, bombsDid, LITTLE, reckoned, type FoughtAir } from '../src/campaign/airfought';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { AirReport, Game } from '../src/campaign/types';
import { airRules } from '../src/battle/air/rules';
import { AirSim } from '../src/battle/air/sim';
import { airTicket, foughtAir } from '../src/battle/air/ticket';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as Record<string, unknown>).TC as any;
const RESULT = "The bombing stopped 8% of Vitebsk's output for a month: 0.1% of Soviet production.";
const rep = (over: Partial<AirReport> = {}): AirReport => ({
  id: 1, turn: 45, mission: 'bomb', region: 0, zone: -1, place: 'Vitebsk', attNat: 'GER', defNat: 'SOV',
  att: [{ id: 7, fleet: 'KG 4', nat: 'GER', ftr: 0, bmr: 700, lostFtr: 0, lostBmr: 12 } as AirReport['att'][number]], def: [],
  lines: [], odds: 9, level: 'Decisive defeat', won: false, sky: false, hold: 0, result: RESULT, dropped: 688, ...over,
});
const game = { human: 'GER', nations: { GER: { adj: 'German' }, SOV: { adj: 'Soviet' } } } as unknown as Game;
const fought = (over: Partial<FoughtAir> = {}): FoughtAir => ({ lost: { 7: { ftr: 0, bmr: 12, back: 0 } }, dropped: 688, lostBefore: 12, flew: { 7: { ftr: 0, bmr: 700 } }, chance: 0.15, ...over });

describe('what the bombs did, on the after card', () => {
  it('a raid that came through and is booked a defeat says what its bombs did and why, and is not stamped a defeat', () => {
    const c = afterCard(game, rep(), fought());
    expect(c.lines).toEqual([
      '688 of your 700 bombers dropped their bombs on Vitebsk; 12 were lost before the target.',
      RESULT,
      'There was little there to hit: the staff counts the damage as worth less than the 12 aircraft it cost you.',
      'The raid cost you 12 bombers, and the Soviets lost no aircraft.',
    ]);
    expect(c.stamp).toBe(LITTLE.stamp);
    expect(c.level).toBe('Decisive defeat'); // (what was booked)
  });

  it("two allies' groups of one name are told with their country; one nation's own, and names that stand alone, as they are", () => {
    const nations = { ...game.nations, UK: { adj: 'British' }, NOR: { adj: 'Norwegian' } };
    const g = { ...game, nations } as unknown as Game;
    const row = (id: number, nat: string, fleet: string): AirReport['att'][number] => ({ id, nat, fleet, ftr: 20, bmr: 0, lostFtr: 1, lostBmr: 0 }) as AirReport['att'][number];
    const names = (def: AirReport['att']): string[] => afterCard(g, rep({ defNat: 'UK', def }), fought()).groups.map((x) => x.name);
    expect(names([row(1, 'UK', '1st Fighter Group'), row(2, 'NOR', '1st Fighter Group'), row(3, 'UK', 'No. 11 Group')])).toEqual(['KG 4', 'British 1st Fighter Group', 'Norwegian 1st Fighter Group', 'No. 11 Group']);
    expect(names([row(3, 'UK', 'No. 11 Group'), row(4, 'UK', 'No. 11 Group')])).toEqual(['KG 4', 'No. 11 Group', 'No. 11 Group']);
  });

  it('a raid that lost its bombers, or turned back, or won keeps its stamp; and only a raid on a province or its airfields has the line', () => {
    const did = (over: Partial<AirReport>, w: Partial<{ bombers: number; dropped: number; flew: number; lost: number }> = {}, me: 'att' | 'def' = 'att') =>
      bombsDid(rep(over), me, { bombers: 700, dropped: 688, flew: 700, lost: 12, ...w });
    expect(did({}, { lost: 80, dropped: 640 })).toEqual({ lines: [RESULT] });
    expect(did({ result: `${RESULT} Vitebsk took 7% more damage and is now 9% in ruins: its factories and its pay are down by as much until it is repaired.` }, { lost: 80 }).lines).toEqual([`${RESULT} Vitebsk took 7% more damage and is now 9% in ruins.`]);
    // (a town hit hard and few lost: no word of little to hit; and one that cost nobody says why it counts for little)
    expect(did({ result: `${RESULT} Vitebsk took 12% more damage and is now 14% in ruins: its factories and its pay are down by as much until it is repaired.` }).lines[1]).toBe('The staff counts that damage as worth less than the 12 aircraft it cost you.');
    // (under 3% the town is hardly hurt: "took less than 1% more damage" is little to hit too, Hengyang in the third round)
    for (const took of ['less than 1%', '2%']) {
      expect(did({ result: `${RESULT} Vitebsk took ${took} more damage and is now 14% in ruins: its factories and its pay are down by as much until it is repaired.` }).lines[1]).toBe('There was little there to hit: the staff counts the damage as worth less than the 12 aircraft it cost you.');
    }
    expect(did({}, { lost: 0 })).toEqual({ lines: [RESULT, 'There was little there to hit, so it counts for little.'], stamp: LITTLE.stamp });
    expect(did({}, { dropped: 300 })).toEqual({ lines: [RESULT] });
    expect(did({ won: true })).toEqual({ lines: [RESULT] });
    expect(did({}, {}, 'def')).toEqual({ lines: [RESULT] });
    expect(did({}, { dropped: 0 })).toEqual({ lines: [] });
    // (bombers in a fight for the sky go for the airfields: the line without every squadron's name)
    expect(did({ mission: 'superiority', won: true, result: 'The airfields of the 5th Air Brigade, the 2nd Sentai and Jagdgeschwader 1 were bombed: readiness cut by 12%. 37 aircraft destroyed on the ground.' }))
      .toEqual({ lines: ['The bombs hit the airfields: the squadrons there are 12% less ready to fly. 37 aircraft destroyed on the ground.'] });
    expect(did({ mission: 'superiority', result: '' }, { dropped: 0 })).toEqual({ lines: [] });
    expect(did({ mission: 'ground' })).toEqual({ lines: [] });
    expect(did({}, { lost: 1 }).lines[1]).toBe('There was little there to hit: the staff counts the damage as worth less than the one aircraft it cost you.');
  });

  it('a strike on ships names the fleet it bombed and the ships it sank', () => {
    const none = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 };
    const row = (fleet: string, sunk: object, kept?: object) => ({ fleet, nat: 'SOV', ships: { ...none, bb: 1, ca: 3, dd: 9 }, sunk: { ...none, ...sunk }, ...(kept ? { kept: { ...none, ...kept } } : {}) }) as unknown as NonNullable<AirReport['ships']>[number];
    const card = (over: Partial<AirReport>) => afterCard(game, rep({ mission: 'fleet', place: 'the Gulf of Finland', ...over }), fought()).lines;
    const sank = 'One battleship, 1 cruiser and 4 destroyers of the Baltic Fleet are sunk.';
    expect(card({ result: sank, ships: [row('Baltic Fleet', { bb: 1, ca: 1, dd: 4 })] })).toEqual([
      '688 of your 700 bombers dropped their bombs on the Baltic Fleet; 12 were lost before the target.', sank, 'The raid cost you 12 bombers, and the Soviets lost no aircraft.']);
    // (plain "Force H", never "the Force H"; none sunk is told too)
    expect(card({ result: 'Ships of Force H were hit, but none was sunk.', ships: [row('Force H', {})] }).slice(0, 2)).toEqual([
      '688 of your 700 bombers dropped their bombs on Force H; 12 were lost before the target.', 'Ships of Force H were hit, but none was sunk.']);
    // (a ship the repair parties saved has its own line there already: told once, with the ships sunk or without)
    const saved = card({ result: `${sank} One of its cruisers is badly hit, but the repair parties keep the ship afloat.`, ships: [row('Baltic Fleet', { bb: 1, ca: 1, dd: 4 }, { ca: 1 })] });
    expect(saved.filter((l) => l.includes('sunk'))).toEqual([sank]);
    expect(saved.filter((l) => l.includes('repair parties')).length).toBe(1);
    const afloat = card({ result: 'Ships of the Baltic Fleet were hit, but none was sunk: the repair parties kept a badly hit cruiser afloat.', ships: [row('Baltic Fleet', {}, { ca: 1 })] });
    expect(afloat.filter((l) => l.includes('none was sunk')).length).toBe(1);
    // (a harbour keeps its own name for where the bombs fell)
    expect(card({ mission: 'harbour', place: 'Bremen', result: 'One battleship of the Battle Fleet is sunk at anchor.', ships: [row('Battle Fleet', { bb: 1 })] }).slice(0, 2)).toEqual([
      '688 of your 700 bombers dropped their bombs on Bremen; 12 were lost before the target.', 'One battleship of the Battle Fleet is sunk at anchor.']);
  });

  it('a strike that sank nothing and is booked won for the aircraft shot down says so, to both sides', () => {
    const none = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 }, result = 'No ship of the China Fleet was hit.';
    const ships = (sunk: object) => [{ fleet: 'China Fleet', nat: 'SOV', ships: { ...none, cv: 1, dd: 5 }, sunk: { ...none, ...sunk } }] as unknown as NonNullable<AirReport['ships']>;
    const did = (over: Partial<AirReport>, me: 'att' | 'def' = 'att') => bombsDid(rep({ mission: 'fleet', place: 'the South China Sea', result, ships: ships({}), won: true, ...over }), me, { bombers: 180, dropped: 175, flew: 220, lost: 7 });
    expect(did({})).toEqual({ lines: [result, 'It counts as won for the aircraft shot down alone.'], stamp: LITTLE.stamp });
    expect(did({}, 'def')).toEqual({ lines: [result, 'It counts as lost for the aircraft shot down alone.'] });
    // (lost, or with a ship sunk, there is nothing to explain)
    expect(did({ won: false })).toEqual({ lines: [result] });
    expect(did({ result: 'One destroyer of the China Fleet is sunk.', ships: ships({ dd: 1 }) })).toEqual({ lines: ['One destroyer of the China Fleet is sunk.'] });
  });

  it('bombers left on a crowded airfield did not jettison anything', () => {
    const c = afterCard(game, rep({ dropped: 335 }), fought({ dropped: 335, lost: { 7: { ftr: 0, bmr: 7, back: 0 } }, lostBefore: 7, flew: { 7: { ftr: 0, bmr: 342 } } }));
    expect(c.lines[0]).toBe('335 of your 342 bombers dropped their bombs on Vitebsk; 7 were lost before the target.');
  });

  it('the reckoning is held to what the raid card said, where that was a guess', () => {
    expect(afterCard(game, rep({ won: true, level: 'Close victory' }), fought({ chance: 0.86, told: 0 })).reckoning).toBe(reckoned(true, 0));
    expect(afterCard(game, rep(), fought({ chance: 0.15 })).reckoning).toBe(reckoned(false, 0.15));
  });
});

describe('what each side is told in the battle', () => {
  TC.start({ view: 'grand', human: 'GER', from: 33, seed: 11 });
  const g = loadGame(TC.save().text)!;
  const tickets = raidTargets(g, 'bomb', 'GER').map((t) => ({ t, p: planRaid(g, 'bomb', t.id, undefined, 'GER') })).filter(({ p }) => !p.why && p.bombers > 0)
    .map(({ t, p }) => airTicket(g, 'bomb', t.id, p.picked, 'GER').ticket).filter((x) => !!x && x.def.forces.length > 0).slice(0, 8) as NonNullable<ReturnType<typeof airTicket>['ticket']>[];

  it('how the enemy\'s controllers or escort are doing is told to their own side alone, and the battle is the same', () => {
    const was = { ...airRules() };
    airRules({ day: true });
    let own = 0;
    for (const tk of tickets) {
      const run = (me: 'att' | 'def') => {
        const s = new AirSim({ ...tk, att: { ...tk.att, human: me === 'att' }, def: { ...tk.def, human: me === 'def' } }, { show: false });
        const said: { side?: string; how: unknown; day: unknown }[] = [];
        while (!s.over && s.t < 1500) { s.step(); for (const e of s.view().events) if (e.what === 'air:day' && e.extra?.hold !== undefined) said.push({ side: e.side, how: e.extra.how, day: e.extra.day }); }
        return said;
      };
      for (const me of ['att', 'def'] as const) { const said = run(me); expect(said.every((x) => x.side === me)).toBe(true); own += said.length; }
    }
    airRules(was);
    expect(tickets.length).toBeGreaterThan(0);
    expect(own).toBeGreaterThan(0);
  });

  it('an ally\'s squadron carries its own country\'s word, and its side\'s own squadrons none in the ticket', () => {
    const tk = tickets[0], f = tk.def.forces[0];
    expect(tk.def.forces.filter((x) => x.nat === tk.def.nat).every((x) => x.adj === undefined)).toBe(true);
    const s = new AirSim({ ...tk, def: { ...tk.def, human: false, forces: [{ ...f, name: 'VMF-211', nat: 'USA', adj: 'American' }, ...tk.def.forces.slice(1)] } });
    const u = s.units.find((x) => x.corps === f.corps)!;
    expect(s.called(u)).toBe(`American ${u.name}`);
    const other = s.units.find((x) => x.side === 'def' && x.corps !== f.corps);
    if (other) expect(s.called(other).startsWith('American ')).toBe(false);
  });

  it("two allies' groups of one name fly under their country's word, one nation's own as they are", () => {
    const war = startOpen(createGame(7, 'GER'));
    for (const w of ['UK', 'FRA']) setWar(war, 'GER', w);
    for (const f of war.airFleets) if (f.nat === 'UK' || f.nat === 'FRA') f.name = '1st Fighter Group';
    const field = war.airFleets.find((f) => f.nat === 'FRA' && f.ftr > 0 && f.ship === undefined)!.base;
    for (const f of war.airFleets) if (f.nat === 'UK' && f.ftr > 0 && f.ship === undefined) f.base = field;
    const flown = raidTargets(war, 'bomb', 'GER').map((t) => airTicket(war, 'bomb', t.id, planRaid(war, 'bomb', t.id, undefined, 'GER').picked, 'GER').ticket).filter((x) => !!x);
    const nats = (x: typeof flown[number]): number => new Set(x!.def.forces.map((f) => f.nat)).size;
    const both = flown.find((x) => nats(x) > 1)!, one = flown.find((x) => nats(x) === 1 && x!.def.forces.length > 1)!;
    expect(both.def.forces.map((f) => f.name)).toEqual(both.def.forces.map((f) => (f.nat === 'UK' ? 'British 1st Fighter Group' : 'French 1st Fighter Group')));
    expect(one.def.forces.every((f) => f.name === '1st Fighter Group')).toBe(true);
    const s = new AirSim(both), u = s.units.find((x) => x.side === 'def' && x.nat === 'FRA')!;
    expect(s.called(u)).toMatch(/^French 1st Fighter Group/);
  });

  it('a raid\'s bombers that flew come back with the battle', () => {
    const s = new AirSim(tickets[0]);
    expect(foughtAir(s.outcome()).chance).toBe(tickets[0].place.chance);
    expect(foughtAir(s.outcome()).told).toBe(tickets[0].place.told);
  });
});
