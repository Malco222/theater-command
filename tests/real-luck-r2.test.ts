// Luck like real battles (release 2; Brian, 22 December 2026; the land playtest's ODDS-6, ODDS-7 and ODDS-8): the
// campaign's switch 'realLuck' (Options realluckrule). An attack wins as often as attacks at like odds did in the
// record, on the card, settled by the staff and fought on the field alike; each army's breaking point is drawn afresh
// for the battle, so a beaten side's losses differ; the enemy's is never shown. Off is today's battle and today's save.
// The table by odds over a good mix is tools/land-luck/run.sh's; the samples here are small, and only guard it.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { customLook, customSandbox, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { liveTicket } from '../src/battle/land/live';
import { LAND } from '../src/battle/land/rules';
import { landTicket, handBack } from '../src/battle/land/ticket';
import { REALLUCK, cardChance, chanceFrom, exchangeAt, meetingOf, middles, pointAt, shareUnder, verdictR, zOf } from '../src/battle/land/realluck';
import { billSpread, realLuckFor, realLuckOn, setRealLuck } from '../src/campaign/realluck';
import { assess, chanceOn, createGame } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { orderAttack, previewAttack, stepAI } from '../src/campaign/turn';
import { loadGame, saveGame } from '../src/campaign/save';
import type { FieldResult } from '../src/battle/core/types';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Ticket = Parameters<typeof liveTicket>[0];
type Look = { ticket: Ticket; live: Record<string, unknown> };
const spec = (att: number, def: number, more: Partial<CustomSpec> & { works?: number } = {}): CustomSpec => ({
  domain: 'land', place: 'pomorze', size: 'great', role: 'att', seed: 1,
  me: { nat: 'GER', kit: 3, train: 1, buys: { inf: att } }, them: { nat: 'FRA', kit: 3, train: 1, buys: { inf: def }, works: more.works ?? 0 }, ...more,
});
const look = (s: CustomSpec): Look => { const L = customLook(s) as unknown as Look; expect(L.ticket).toBeTruthy(); return L; };
/** His game's rows, the drawn men off for speed (they never change a result). */
const open = (L: Look, seed = 0) => {
  const t = structuredClone(L.ticket);
  if (seed) { t.seed = (t.seed + seed * 7919) >>> 0; if (t.reckoning.spread?.real) t.reckoning.spread = realLuckFor(t); }
  const live = liveTicket(t, { ...L.live, bearers: false, smoke: false, mud: false, blast: true, escort: true, trucks: true, mech: true } as never);
  (live.sim as unknown as { drill: unknown }).drill = null;
  return live.sim;
};
const fight = (L: Look, seed = 0): FieldResult => { const sim = open(L, seed); for (let i = 0; !sim.over && i < 400000; i++) sim.step(); return sim.over as FieldResult; };
const mean = (a: number[]): number => a.reduce((x, y) => x + y, 0) / a.length;
const sd = (a: number[]): number => Math.sqrt(mean(a.map((v) => (v - mean(a)) ** 2)));

describe('Luck like real battles, off', () => {
  it('is today\'s card and today\'s ticket: no draw on it, today\'s luck, no words for the record\'s', () => {
    const L = look(spec(3, 2));
    expect(L.ticket.reckoning.dice).toEqual([0.8, 1.2]);
    expect('luck' in L.ticket.reckoning).toBe(false);
    expect('spread' in L.ticket.reckoning).toBe(false);
    const sim = open(L);
    expect(sim.spentOf('att')).toBe(0.13);
    expect(sim.spentOf('def')).toBe(0.18);
  });
  it('switched on and off again leaves the war as it was, to the byte of its save', () => {
    const a = startOpen(createGame(5, null)), b = startOpen(createGame(5, null));
    expect(setRealLuck(b, true)).toBe(true);
    expect(saveGame(b)).not.toBe(saveGame(a));
    expect(setRealLuck(b, false)).toBe(false);
    expect(saveGame(b)).toBe(saveGame(a));
    while (a.turn <= 2) stepAI(a);
    while (b.turn <= 2) stepAI(b);
    expect(saveGame(b)).toBe(saveGame(a));
  });
  it('is not to be had outside the grand campaign', () => {
    const g = createGame(1, null);
    expect(setRealLuck(g, true)).toBe(false);
    expect(realLuckOn(g)).toBe(false);
  });
});

describe('Luck like real battles, on: the card', () => {
  it('gives the record\'s chance at every odds: 1 to 1 56 in 100, 2 to 1 78, 3 to 1 85, never sure, none under 0.44', () => {
    const box = customSandbox({ ...spec(3, 2), luck: true })!, a = previewAttack(box.g, box.att, box.target)!;
    expect(a.dice).toEqual([0, 2.74]);
    expect(a.luck).toEqual([0.8, 1.2]);
    const at = (o: number): number => Math.round(chanceOn(o, a.dice) * 100);
    expect([0.4, 0.75, 1, 1.5, 2, 3, 5, 10].map(at)).toEqual([0, 42, 56, 71, 78, 85, 91, 96]);
    for (const o of [0.5, 1, 2.4]) expect(cardChance(o, a.dice)).toBeCloseTo(chanceOn(o, a.dice), 12);
  });
  it('a line dug in and fed is harder: the same odds win less often, as before', () => {
    const open = customSandbox({ ...spec(3, 2), luck: true })!, dug = customSandbox({ ...spec(3, 2, { works: 1 }), luck: true })!;
    const a = previewAttack(open.g, open.att, open.target)!, b = previewAttack(dug.g, dug.att, dug.target)!;
    expect(b.prepared).toBeGreaterThan(0);
    expect(b.dice[1]).toBeLessThan(a.dice[1]);
    expect(chanceOn(1.5, b.dice)).toBeLessThan(chanceOn(1.5, a.dice));
  });
  it('a town is stormed on a run between the old one and the record\'s: never sure, never hopeless at near even', () => {
    const box = customSandbox(spec(3, 2))!;
    const off = assess(box.g, box.att, box.target, { town: true }).dice;
    setRealLuck(box.g, true);
    const a = assess(box.g, box.att, box.target, { town: true });
    expect(a.luck).toEqual(off);
    expect(a.dice).toEqual(REALLUCK.town.dice);
    expect(chanceOn(0.833, off)).toBe(0);
    expect(chanceOn(0.833, a.dice)).toBeGreaterThan(0.2);
    expect(chanceOn(0.833, a.dice)).toBeLessThan(cardChance(0.833, [0, 2.74]));
    expect(chanceOn(3, off)).toBe(1);
    expect(chanceOn(3, a.dice)).toBeLessThan(0.85);
  });
});

describe('Luck like real battles, on: the draw', () => {
  it('is laid on the ticket by its own seed and attempt: the same battle the same, the next attack another', () => {
    const L = look({ ...spec(3, 2), luck: true }), S = L.ticket.reckoning.spread!;
    expect(S.real).toBeTruthy();
    expect(realLuckFor(L.ticket)).toEqual(S);
    expect(realLuckFor({ ...L.ticket, attempt: 1 }).W).not.toEqual(S.W);
    expect(S.shown).toEqual(S.real!.mid);
    for (const s of ['att', 'def'] as const) { expect(S.W[s]).toBeGreaterThanOrEqual(REALLUCK.hold[0]); expect(S.W[s]).toBeLessThanOrEqual(REALLUCK.hold[1]); }
  });
  it('lays nothing on the battle\'s own luck: the campaign\'s dice stand where they stood', () => {
    const a = customSandbox(spec(3, 2))!, b = customSandbox({ ...spec(3, 2), luck: true })!;
    landTicket(b.g, b.att, b.target);
    delete b.g.flags.realLuck;
    expect(saveGame(b.g)).toBe(saveGame(a.g));
  });
  it('where the staff only guess the odds, the enemy\'s bar is shown against their guess, never the truth', () => {
    const t = structuredClone(look({ ...spec(3, 2), luck: true }).ticket);
    t.reckoning.seen = t.reckoning.odds * 1.4;
    const S = realLuckFor(t);
    expect(S.shown).toEqual(middles(t.reckoning.seen, t.reckoning.dice, 'plains'));
    expect(S.shown!.def).not.toBeCloseTo(S.real!.mid.def, 3);
  });
  it('the enemy\'s bar, its words and the staff\'s chance never tell his breaking point while he stands', () => {
    const L = look({ ...spec(3, 2), luck: true });
    const told = (W: number): unknown[] => {
      const t = structuredClone(L.ticket);
      t.reckoning.spread!.W = { att: 0.4, def: W };
      const sim = open({ ...L, ticket: t }), out: unknown[] = [];
      for (let i = 0; i < 2100 && !sim.over; i++) { sim.step(); if (i % 100 === 0) out.push(sim.shownBar('def', 'att'), sim.causeAs('def', 'att'), sim.chanceNow()); }
      expect(sim.over).toBeFalsy();
      return out;
    };
    // (an army that would quit at 30 in 100 and one at 44: neither near it yet)
    expect(told(0.3)).toEqual(told(0.44));
  });
});

describe('Luck like real battles, on: the field', () => {
  // Three fights on the plains, 24 battles each. The bands are wide, for the samples are small: the whole at three
  // standard errors, each fight well inside what no luck at all gives (0, 100).
  const cases = [spec(2, 2), spec(3, 2), spec(4, 2)].map((s) => { const L = look({ ...s, luck: true }); return { L, card: cardChance(L.ticket.reckoning.odds, L.ticket.reckoning.dice), out: [] as FieldResult[] }; });
  const N = 24;
  it('is won about as often as the card said, at poor odds and at good', () => {
    for (const c of cases) for (let i = 1; i <= N; i++) c.out.push(fight(c.L, i));
    let won = 0, said = 0, v = 0;
    for (const c of cases) {
      const w = c.out.filter((o) => o.winner === 'att').length;
      won += w; said += c.card * N; v += N * c.card * (1 - c.card);
      expect(w / N).toBeGreaterThan(c.card - 0.33);
      expect(w / N).toBeLessThan(c.card + 0.33);
    }
    expect(Math.abs(won - said)).toBeLessThan(3 * Math.sqrt(v));
    // (The poorest attack wins sometimes, and the best fails sometimes.)
    expect(cases[0].out.some((o) => o.winner === 'att')).toBe(true);
    expect(cases[2].out.some((o) => o.winner === 'def')).toBe(true);
  }, 300_000);
  it('a beaten army\'s losses differ from battle to battle, about the size they were', () => {
    const lost = cases.flatMap((c) => c.out.map((o) => (o.winner === 'att' ? o.lost.def : o.lost.att)));
    expect(sd(lost)).toBeGreaterThan(0.04);
    expect(new Set(lost.map((x) => Math.round(x * 100))).size).toBeGreaterThan(10);
    expect(mean(lost)).toBeGreaterThan(0.13);
    expect(mean(lost)).toBeLessThan(0.23);
  });
  it('says what this army would stand, not what any army does', () => {
    const spent = cases.flatMap((c) => c.out).filter((x) => x.how === 'spent');
    for (const o of spent) {
      expect(o.brokeBy!.drawn).toBe(true);
      // (`worn` is kept to three places and `early` read before the rounding: an army at the bound itself may read either way.)
      if (Math.abs(o.brokeBy!.worn - LAND.early) > 0.0005) expect(o.brokeBy!.early).toBe(o.brokeBy!.worn < LAND.early ? true : undefined);
      // (An army called off with hardly a loss lost no "more men than it could stand": the land testers, 26 December 2026.)
      expect(o.lines[0]).toMatch(o.brokeBy!.early ? /: its generals saw no way to win that day/ : /: it had lost more men than it could stand that day/);
    }
    expect(spent.some((o) => !o.brokeBy!.early)).toBe(true);
    expect(spent.some((o) => o.brokeBy!.early)).toBe(true);
  });
  it('is booked by the campaign as he watched it: the same winner, the same name, the beaten side\'s loss near the field\'s', () => {
    // (Seed 1 is a win that cost the attack the larger share on the field, and the enemy the larger once he is pursued.)
    for (const [men, seed] of [[3, 1], [3, 4], [2, 5]] as const) {
      const s = { ...spec(men, 2), seed, luck: true }, L = look(s);
      const over = fight(L), box = customSandbox(s)!, rep = handBack(box.g, box.att, box.target, over)!;
      expect(/victory/.test(rep.level)).toBe(over.winner === 'att');
      expect(rep.level).toBe(over.level);
      const share = over.winner === 'att' ? rep.defLost / rep.defenders.reduce((a, u) => a + u.men, 0) : rep.attLost / rep.attackers.reduce((a, u) => a + u.men, 0);
      expect(share).toBeGreaterThan(over.lost[over.winner === 'att' ? 'def' : 'att'] / 1.2);
    }
  });
});

describe('Luck like real battles, on: the staff', () => {
  it('settle an attack as often as the card says, and no two defeats cost the same', () => {
    const run = (luck: boolean): { won: number; lost: number[]; card: number } => {
      let won = 0, card = 0; const lost: number[] = [];
      for (let seed = 1; seed <= 60; seed++) {
        const box = customSandbox({ ...spec(3, 2), seed, luck })!;
        const a = previewAttack(box.g, box.att, box.target)!; card = chanceOn(a.odds, a.dice);
        const rep = orderAttack(box.g, box.att, box.target)!;
        if (/victory/.test(rep.level)) won++; else lost.push(rep.attLost / rep.attackers.reduce((x, u) => x + u.men, 0));
      }
      return { won: won / 60, lost, card };
    };
    const off = run(false), on = run(true);
    expect(Math.abs(on.won - on.card)).toBeLessThan(3 * Math.sqrt((on.card * (1 - on.card)) / 60));
    expect(on.card).toBeGreaterThan(off.card);
    expect(sd(on.lost)).toBeGreaterThan(2 * sd(off.lost));
    expect(Math.abs(mean(on.lost) - mean(off.lost))).toBeLessThan(0.035);
  });
  it('the bills\' own spread averages one, so the campaign\'s losses stay where they were', () => {
    const m = Array.from({ length: 4000 }, (_, i) => billSpread(i * 7919 + 1, 0, false));
    expect(mean(m.map((x) => x.att))).toBeCloseTo(1, 1);
    expect(mean(m.map((x) => x.def))).toBeCloseTo(1, 1);
    expect(sd(m.map((x) => x.att))).toBeGreaterThan(0.4);
  });
  it('handed the battle before the armies meet, they throw the card\'s own chance; half way, they go by the fight', () => {
    const L = look({ ...spec(3, 2), luck: true }), k = L.ticket.reckoning, sim = open(L);
    expect(sim.chanceNow()).toBeCloseTo(cardChance(k.odds, k.dice), 6);
    // His army all but done against a fresh enemy is no fresh throw, and the other way about.
    const mid = middles(k.odds, k.dice, 'plains'), was = exchangeAt(k.odds, 'plains');
    const from = (aw: number, dw: number): number => chanceFrom({ worn: mid.att * aw, running: 0, middle: mid.att, point: mid.att }, { worn: mid.def * dw, running: 0, middle: mid.def }, was);
    expect(from(0.95, 0.2)).toBeLessThan(0.05);
    expect(from(0.05, 0.9)).toBeGreaterThan(0.8);
    expect(from(0.3, 0.3)).toBeGreaterThan(from(0.6, 0.3));
  });
  it('their verdict falls on the winner\'s side of the line, inside the day\'s luck where it can', () => {
    for (const odds of [0.4, 1, 3]) for (const roll of [0, 0.3, 0.999]) {
      const k = { odds, dice: [0, 2.74] as [number, number] };
      expect(verdictR(k, true, roll)).toBeGreaterThanOrEqual(1.2);
      expect(verdictR(k, false, roll)).toBeLessThan(1.2);
      expect(verdictR(k, true, roll)).toBeLessThanOrEqual(Math.max(1.2, odds * 2.74));
    }
  });
});

describe('Luck like real battles: the arithmetic', () => {
  it('the two middles stand apart by the card\'s chance and the field\'s own exchange', () => {
    for (const o of [0.8, 1.2, 2]) {
      const m = middles(o, [0, 2.74], 'plains'), z = zOf(cardChance(o, [0, 2.74]));
      expect(Math.log(m.att / m.def)).toBeCloseTo(REALLUCK.sigma * Math.SQRT2 * z + exchangeAt(o, 'plains'), 6);
    }
    expect(pointAt(0.5, 0.1)).toBeCloseTo(0.1, 6);
    expect(shareUnder(zOf(0.3))).toBeCloseTo(0.3, 5);
  });
});

describe('Luck like real battles: what the card does not price', () => {
  const X = REALLUCK.exchange, at = { terrain: 'plains', size: X.size.from, numbers: 1, dug: 0, tanks: 0 };
  it('the usual meeting is what a place alone says, so a bar shown on a guess gives nothing away', () => {
    for (const o of [0.6, 1, 3]) for (const g of ['plains', 'marsh', 'desert']) expect(exchangeAt(o, { ...at, terrain: g })).toBeCloseTo(exchangeAt(o, g), 9);
  });
  it('bigger armies, more divisions for the same strength and men dug in each wear an attack faster; tanks in a swamp too, and only there', () => {
    const was = exchangeAt(1, at);
    expect(exchangeAt(1, { ...at, size: 1 })).toBeLessThan(was);
    expect(exchangeAt(1, { ...at, size: 12 })).toBeGreaterThan(was);
    expect(exchangeAt(1, { ...at, numbers: 2 })).toBeGreaterThan(was);
    expect(exchangeAt(1, { ...at, dug: 1 })).toBeGreaterThan(was);
    expect(exchangeAt(1, { ...at, tanks: 1 })).toBe(was);
    expect(exchangeAt(1, { ...at, terrain: 'marsh', tanks: 1 })).toBeGreaterThan(exchangeAt(1, { ...at, terrain: 'marsh' }));
  });
  it('is read off the ticket\'s own corps', () => {
    const L = look({ ...spec(3, 2), luck: true }), M = meetingOf(L.ticket), divs = (s: 'att' | 'def'): number => L.ticket[s].forces.reduce((n, f) => n + f.divs, 0);
    expect(M.terrain).toBe(L.ticket.place.terrain);
    expect(M.size).toBeCloseTo((divs('att') + divs('def')) / 2, 6);
    expect(M.numbers).toBeCloseTo(divs('att') / divs('def'), 6);
    const t = structuredClone(L.ticket);
    for (const f of t.def.forces) f.dug = true;
    expect(meetingOf(t).dug).toBe(1);
    // (an army that stands in works is a harder nut on the field than the card says, so its middle is drawn the lower)
    expect(realLuckFor(t).real!.mid.def).toBeLessThan(realLuckFor({ ...t, def: { ...t.def, forces: t.def.forces.map((f) => ({ ...f, dug: false })) } }).real!.mid.def);
  });
});

describe('Luck like real battles: the switch', () => {
  it('a running war takes it and gives it back in any month, and a save keeps it', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 11 });
    const read = (): Game => loadGame((TC().save() as { text: string }).text)!;
    expect(realLuckOn(read())).toBe(false);
    expect(TC().r2Ship(['realluckrule'])).not.toBeNull();
    expect(realLuckOn(read())).toBe(true);
    const off = TC().act('realluckrule:off') as { ok: boolean; note: string; view: { realLuck: boolean } };
    expect([off.ok, off.view.realLuck]).toEqual([true, false]);
    // (Turned off by hand, the ship list never turns it on again; and a battle of his own follows his choice.)
    expect(TC().r2Ship(['realluckrule'])).toBeNull();
    expect((TC().customLook(spec(3, 2)) as Look).ticket.reckoning.spread).toBeUndefined();
    const on = TC().act('realluckrule:on') as { ok: boolean; view: { realLuck: boolean } };
    expect([on.ok, on.view.realLuck]).toEqual([true, true]);
    expect((TC().customLook(spec(3, 2)) as Look).ticket.reckoning.spread!.real).toBeTruthy();
  });
  it('is on the ship list, on, with an Options row in plain words', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    expect(src('Release2Ship.cpp')).toMatch(/EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("realluckrule"\), true/);
    expect(src('Campaign/CampaignPlayerController.cpp')).toContain('Add(TEXT("realluckrule"), TEXT("Luck like real battles")');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("realLuck"), Out.bRealLuck)');
  });
});
