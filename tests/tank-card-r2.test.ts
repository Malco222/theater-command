// ODDS-5 and what was left of ODDS-2 (the land playtest of 15 December 2026). Two equal tank armies met at 2.3 to 2.6 to 1
// for whoever attacked, and the attacker won 40 of 40; and the card said nothing of whose tanks were the better, though
// the field does. Two campaign switches, both ON in release 2 (src/campaign/tankcard.ts):
//   tankstandrule "Tanks can hold against tanks": a defending tank corps counts against tanks as an attacking one does;
//   tankworthrule "The odds count how good the tanks are": the field's own sheet, on the card, and never twice.
// Off, each is today's card and today's battle to the figure.
import { describe, expect, it } from 'vitest';
import { customLook, customRules, customSandbox, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { liveTicket, type LiveOpts } from '../src/battle/land/live';
import { armourShare, blowWeight, setTankStand, setTankWorth, standMul, STAND_LINE, tankLine, tankOf, tankStandOn, TANKS_LINE, tankWorthOn } from '../src/campaign/tankcard';
import { attackOutlook, previewAttack } from '../src/campaign/turn';
import { assess, createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import type { LandUnit } from '../src/battle/land/units';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const side = (nat: string, kit: number, buys: Record<string, number>) => ({ nat, kit, train: 1, buys });
type Side = ReturnType<typeof side>;
const A2 = { arm: 2 }, I2 = { inf: 2 }, MIX = { arm: 1, inf: 2 };
const STAND = ['tankstandrule'], WORTH = ['tankworthrule'], GUNS = ['gunsbyresearchrule'], BOTH = [...STAND, ...WORTH], ALL = [...BOTH, ...GUNS];
const spec = (me: Side, them: Side, rules?: string[], role = 'att', seed = 1): CustomSpec => ({ domain: 'land', place: 'pomorze', size: 'great', role, seed, me, them, ...(rules ? { rules } : {}) }) as CustomSpec;
type Ticket = Parameters<typeof liveTicket>[0];
const look = (me: Side, them: Side, rules?: string[], role = 'att', seed = 1) => customLook(spec(me, them, rules, role, seed)) as unknown as { ticket: Ticket; live: Partial<LiveOpts> };
const odds = (me: Side, them: Side, rules?: string[]): number => Math.round(look(me, them, rules).ticket.reckoning.odds * 1000) / 1000;

// His game's rows (the playtester's list), each army with its own kit.
const HIS = { cutters: true, hide: true, relief: true, rider: true, phones: true, patrol: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worn: true, wet: true, captured: true, wrecks: true, bearers: false, smoke: false, mud: false, ownkit: true, sight: true };
/** How many of 'n' battles the attack wins on the field with the card at that figure: the two armies as given, their seeds 1 to n. */
const fieldWins = (me: Side, them: Side, rules: string[] | undefined, at: number, n: number): number => {
  const l = look(me, them, rules);
  let won = 0;
  for (let seed = 1; seed <= n; seed++) {
    const t = structuredClone(l.ticket);
    t.seed = seed * 7919; t.att.human = false; t.def.human = false;
    t.reckoning.odds = at; t.reckoning.D = t.reckoning.A / at;
    const L = liveTicket(t, { ...HIS, ...l.live } as LiveOpts);
    (L.sim as unknown as { drill: null }).drill = null;
    for (let i = 0; !L.sim.over && i < 400000; i++) L.sim.step();
    if (L.sim.over!.winner === 'att') won++;
  }
  return won;
};

describe('both switches off: today\'s card to the figure', () => {
  it('the cards of the playtest, and nothing new on the ticket', () => {
    expect(odds(side('GER', 3, A2), side('FRA', 3, A2))).toBe(2.52);
    expect(odds(side('GER', 1, A2), side('FRA', 1, A2))).toBe(2.291);
    expect(odds(side('GER', 4, A2), side('USA', 4, A2))).toBe(2.635);
    expect(odds(side('GER', 3, I2), side('FRA', 3, I2))).toBe(0.75);
    expect(odds(side('GER', 3, A2), side('FRA', 3, I2))).toBe(0.998);
    expect(odds(side('GER', 3, I2), side('FRA', 3, A2))).toBe(1.176);
    expect(odds(side('GER', 3, MIX), side('FRA', 3, MIX))).toBe(1.259);
    const t = look(side('GER', 3, MIX), side('FRA', 3, MIX)).ticket;
    expect(t.reckoning).not.toHaveProperty('tanks');
    expect(t.lines.some((l) => l.label === STAND_LINE || l.label === TANKS_LINE)).toBe(false);
    // (no rules named, none known, and a rule that is a war's alone: the same ticket)
    expect(look(side('GER', 3, MIX), side('FRA', 3, MIX), []).ticket).toEqual(t);
    expect(look(side('GER', 3, MIX), side('FRA', 3, MIX), ['bargainsrule', 'nosuchrule']).ticket).toEqual(t);
  });
});

describe('Tanks can hold against tanks', () => {
  it('two equal tank armies meet near even at every kit, whichever attacks', () => {
    for (const kit of [1, 2, 3, 4]) for (const [a, d] of [['GER', 'FRA'], ['FRA', 'GER'], ['USA', 'SOV']]) {
      const o = odds(side(a, kit, A2), side(d, kit, A2), STAND);
      expect(o).toBeGreaterThan(0.9);
      expect(o).toBeLessThan(1.1);
    }
  });
  it('an attack on foot, and any defence without tanks, read as before', () => {
    for (const [a, d] of [[I2, I2], [A2, I2], [I2, A2], [MIX, I2]]) expect(odds(side('GER', 3, a), side('FRA', 3, d), STAND)).toBe(odds(side('GER', 3, a), side('FRA', 3, d)));
  });
  it('between the two it goes by the share of the attack that is armour, and the field shares the defence out by it', () => {
    const w = (arm: number, inf: number) => [{ nat: 'GER', kind: 'arm' as const, w: arm }, { nat: 'GER', kind: 'inf' as const, w: inf }];
    expect(armourShare(w(1, 3))).toBeCloseTo(0.25, 9);
    expect(standMul(w(0, 3))).toBe(1);
    expect(standMul(w(2, 0)) * 11).toBeCloseTo(27, 9);
    expect(standMul(w(1, 1)) * 11).toBeCloseTo(19, 9);
    const share = (rules?: string[]) => look(side('GER', 3, MIX), side('FRA', 3, MIX), rules).ticket.def.forces.find((f) => f.kind === 'arm')!.share;
    expect(share(STAND)).toBeGreaterThan(share() * 1.3);
    const o = odds(side('GER', 3, MIX), side('FRA', 3, MIX), STAND);
    expect(o).toBeGreaterThan(1); expect(o).toBeLessThan(1.259);
  });
  it('stays in the field\'s power: it is no term of the field\'s own', () => {
    expect(look(side('GER', 3, A2), side('FRA', 3, A2), STAND).ticket.reckoning).not.toHaveProperty('tanks');
  });
});

describe('The odds count how good the tanks are', () => {
  it('better tanks give better odds, both ways round, and equal ones move nothing', () => {
    const even = odds(side('GER', 4, A2), side('USA', 4, A2), STAND);
    const panthers = odds(side('GER', 4, A2), side('USA', 4, A2), BOTH), shermans = odds(side('USA', 4, A2), side('GER', 4, A2), BOTH);
    expect(panthers / even).toBeGreaterThan(1.6);
    expect(shermans / even).toBeLessThan(0.65);
    // (the attack makes a little less of a wide gap, whichever side has the better of it: the field's own way)
    expect((panthers / even) * (shermans / even)).toBeGreaterThan(0.75);
    expect((panthers / even) * (shermans / even)).toBeLessThan(1);
    // (France and Hungary both field the plain medium of 1942 at that kit)
    expect(odds(side('FRA', 3, A2), side('HUN', 3, A2), BOTH)).toBe(odds(side('FRA', 3, A2), side('HUN', 3, A2), STAND));
    // A corps in Panthers against one in light tanks reads far better than the other way round.
    expect(odds(side('GER', 4, A2), side('SOV', 1, A2), BOTH)).toBeGreaterThan(3 * odds(side('SOV', 1, A2), side('GER', 4, A2), BOTH));
  });
  it('reads each side\'s own researched tank and the field\'s own sheet, never the month', () => {
    const box = customSandbox(spec(side('GER', 4, A2), side('USA', 4, A2), BOTH))!;
    const g = box.g, P = tankOf(g, 'GER')!, S = tankOf(g, 'USA')!;
    expect([P.model, S.model]).toEqual(['Panther', 'Sherman']);
    expect(blowWeight(P, S.model, g.turn)!).toBeGreaterThan(3 * blowWeight(S, P.model, g.turn)!);
    const was = assess(g, box.att, box.target).tanks;
    g.turn += 24;
    expect(assess(g, box.att, box.target).tanks).toEqual(was);
  });
  it('moves nothing where no tanks meet tanks, and less where infantry share the fight', () => {
    for (const [a, d] of [[I2, I2], [A2, I2], [I2, A2]]) expect(odds(side('GER', 4, a), side('USA', 4, d), WORTH)).toBe(odds(side('GER', 4, a), side('USA', 4, d)));
    const up = (b: Record<string, number>) => odds(side('GER', 4, b), side('USA', 4, b), BOTH) / odds(side('GER', 4, b), side('USA', 4, b), STAND);
    expect(up(MIX)).toBeGreaterThan(1.03);
    expect(up(MIX)).toBeLessThan(up(A2));
  });
  it('says so in plain words, to each side', () => {
    const line = (role: string, rules = BOTH) => (role === 'att' ? look(side('GER', 4, A2), side('USA', 4, A2), rules, 'att') : look(side('USA', 4, A2), side('GER', 4, A2), rules, 'def')).ticket.lines.find((l) => l.label === TANKS_LINE);
    expect(line('att')).toEqual({ label: 'Tank against tank', value: 'Your Panthers outgun their Shermans: hit for hit your guns do about 4 times the harm', effect: 'Attack up 73%' });
    expect(line('def')!.value).toBe('Their Panthers outgun your Shermans: hit for hit their guns do about 4 times the harm');
    expect(line('att', STAND)).toBeUndefined();
    const t = { att: 1.2, def: 1 / 1.2, ours: { model: 'Panther', blow: 2 }, theirs: { model: 'Sherman', blow: 0.5 } };
    expect(tankLine(t, null)!.value).toBe('The attackers\' Panthers outgun the defenders\' Shermans: hit for hit the attackers\' guns do about 4 times the harm');
    expect(tankLine({ ...t, att: 1.005, def: 1 / 1.005 }, null)).toBeNull();
  });
  it('tells nothing of tanks his staff has not identified', () => {
    const box = customSandbox(spec(side('GER', 4, A2), side('USA', 4, A2), BOTH))!;
    const told = (ls: { label: string }[]) => ls.filter((l) => l.label === TANKS_LINE || l.label === STAND_LINE).length;
    expect(told(previewAttack(box.g, box.att, box.target)!.lines)).toBe(2);
    const o = attackOutlook(box.g, box.att, box.target)!;
    expect(o.exact).toBe(false);
    expect(told(o.lines)).toBe(0);
  });
});

describe('never counted twice: the field fires the shells at the power before the term', () => {
  const opened = (rules: string[], armour?: boolean) => {
    const l = look(side('GER', 4, MIX), side('USA', 4, MIX), rules);
    return { t: l.ticket, sim: liveTicket(structuredClone(l.ticket), { ...HIS, ...l.live, ...(armour === undefined ? {} : { armour }) } as LiveOpts).sim };
  };
  const power = (us: readonly LandUnit[], s: string): number => us.filter((u) => u.side === s).reduce((a, u) => a + u.power0, 0);
  it('with the shells weighed, each side\'s blocks add up to the card\'s figure less its tank term; without, to the card\'s', () => {
    const { t, sim } = opened(BOTH), k = t.reckoning.tanks!;
    expect(k.att).toBeGreaterThan(1); expect(k.def).toBeLessThan(1);
    expect(power(sim.units, 'att')).toBeCloseTo(t.reckoning.A / k.att, 6);
    expect(power(sim.units, 'def')).toBeCloseTo(t.reckoning.D / k.def, 6);
    const plain = opened(BOTH, false);
    expect(power(plain.sim.units, 'att')).toBeCloseTo(t.reckoning.A, 6);
    expect(power(plain.sim.units, 'def')).toBeCloseTo(t.reckoning.D, 6);
    // (set again, and back: once is once)
    sim.measured = true;
    expect(power(sim.units, 'att')).toBeCloseTo(t.reckoning.A / k.att, 6);
    sim.measured = false;
    expect(power(sim.units, 'att')).toBeCloseTo(t.reckoning.A, 6);
  });
  it('so the field is laid as it would be with the switch off, the card alone having moved', () => {
    const on = opened(BOTH).sim.units, off = opened(STAND).sim.units;
    expect(on.map((u) => u.id)).toEqual(off.map((u) => u.id));
    on.forEach((u, i) => expect(u.power0).toBeCloseTo(off[i].power0, 6));
  });
});

describe('the field agrees with the card', () => {
  // (Laid at 1.2 on the card, its own even chance: whose tanks are the better no longer settles it, either way round. The
  // notes have twenty pairings at 60 battles each. Of 24 battles at even, 6 to 18 is two and a half standard errors.)
  const GER = side('GER', 4, A2), USA = side('USA', 4, A2);
  it('Panthers on Shermans, and Shermans on Panthers, at the same odds on the card: about even both ways', () => {
    for (const [a, d] of [[GER, USA], [USA, GER]]) {
      const won = fieldWins(a, d, BOTH, 1.2, 24);
      expect(won).toBeGreaterThanOrEqual(6);
      expect(won).toBeLessThanOrEqual(18);
    }
  }, 180000);
  it('and with the odds blind to the tanks, the same figure on the card was a walkover', () => {
    expect(fieldWins(GER, USA, STAND, 1.2, 12)).toBeGreaterThanOrEqual(11);
    expect(fieldWins(USA, GER, STAND, 1.2, 12)).toBeLessThanOrEqual(1);
  }, 180000);
});

describe('the switches', () => {
  it('are the grand campaign\'s only, and set in any month', () => {
    const g: Game = createGame(5, 'GER');
    expect(setTankStand(g, true)).toBe(false);
    expect(setTankWorth(g, true)).toBe(false);
    const box = customSandbox(spec(side('GER', 3, A2), side('FRA', 3, A2)))!;
    expect([tankStandOn(box.g), tankWorthOn(box.g)]).toEqual([false, false]);
    expect([setTankStand(box.g, true), setTankWorth(box.g, true)]).toEqual([true, true]);
    expect([setTankStand(box.g, false), setTankWorth(box.g, false)]).toEqual([false, false]);
    expect(box.g.flags).not.toHaveProperty('tankStand');
    expect(box.g.flags).not.toHaveProperty('tankWorth');
  });
  it('the 3D ship list turns them on once in a running war, the Options rows off and on again, and a save keeps them', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 11 });
    const read = (): Game => loadGame((TC().save() as { text: string }).text)!;
    const state = () => [tankStandOn(read()), tankWorthOn(read())];
    expect(state()).toEqual([false, false]);
    expect(TC().r2Ship(['tankstandrule', 'tankworthrule'])).not.toBeNull();
    expect(state()).toEqual([true, true]);
    const act = (cmd: string) => TC().act(cmd) as { ok: boolean; note: string; view: { tankStand: boolean; tankWorth: boolean } };
    const off = act('tankstandrule:off');
    expect([off.ok, off.view.tankStand, off.view.tankWorth]).toEqual([true, false, true]);
    expect(act('tankworthrule:off').view.tankWorth).toBe(false);
    expect(TC().r2Ship(['tankstandrule', 'tankworthrule'])).toBeNull();
    expect(state()).toEqual([false, false]);
    expect(act('tankworthrule:on').ok).toBe(true);
    const g = read();
    expect([tankStandOn(g), tankWorthOn(g)]).toEqual([false, true]);
    // (a battle of his own follows the war he has open)
    const own = TC().customLook(spec(side('GER', 4, A2), side('USA', 4, A2))) as { ticket: Ticket };
    expect(Math.round(own.ticket.reckoning.odds * 1000) / 1000).toBe(odds(side('GER', 4, A2), side('USA', 4, A2), [...WORTH, ...GUNS]));
    expect(act('tankstandrule:on').ok).toBe(true);
    expect(tankWorthOn(loadGame(saveGame(g))!)).toBe(true);
    const both = TC().customLook(spec(side('GER', 4, A2), side('USA', 4, A2))) as { ticket: Ticket };
    expect(Math.round(both.ticket.reckoning.odds * 1000) / 1000).toBe(odds(side('GER', 4, A2), side('USA', 4, A2), ALL));
  });
  it('a battle of his own follows them all where no war says otherwise', () => {
    expect(customRules(null)).toEqual(ALL);
    const box = customSandbox(spec(side('GER', 4, A2), side('USA', 4, A2)))!;
    expect(customRules(box.g)).toEqual(ALL);
    box.g.flags['r2:tankworthrule'] = 1;
    expect(customRules(box.g)).toEqual([...STAND, ...GUNS]);
  });
  // (The land testers' RECHECK2-1 of 26 December 2026: 1.50, 1.54, 1.23, 1.29 for the four kits, the defenders' guns read by
  // the year of the attackers' new tanks.)
  it('better tanks make his attack better, kit by kit', () => {
    const by = (rules: string[]): number[] => [1, 2, 3, 4].map((kit) => odds(side('GER', kit, A2), side('FRA', 1, I2), rules));
    const was = by(BOTH), now = by(ALL);
    expect(was[2]).toBeLessThan(was[0]);
    for (let i = 1; i < 4; i++) expect(now[i], `kit ${i + 1}`).toBeGreaterThan(now[i - 1]);
    expect(now[0]).toBeCloseTo(was[0], 2);
  });
});
