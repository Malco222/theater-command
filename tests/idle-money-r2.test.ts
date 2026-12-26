// MONEY THAT DOES NOTHING (release 2; the campaign playtest of 24 December 2026, find 6: Romania's treasury went from 5,743
// to 13,591 in seventeen months with nothing on order, and RUN QUIET MONTHS went past every one of them).
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import { arsenalOffers } from '../src/campaign/turn';
import { TOWN_WORTH, bankFull, idleMonth, idleTold, planKeeps, type IdleMoney } from '../src/campaign/townworth';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Todo { k: string; t: string; tip: string }
interface Stop { stop: boolean; why: string; reasons: { key: string; why: string }[] }
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
const text = (): string => (TC().save() as { text: string }).text;
const war = (): Game => loadGame(text())!;
const money = (): number => Math.floor(war().nations.ROM.pp * 100 + 1e-6);
const todo = (): Todo[] => (TC().view() as { todo: Todo[] }).todo;
const row = (): Todo | undefined => todo().find((r) => r.t === 'MONEY LIES IDLE');
const nothing = (): boolean => todo().some((r) => r.t === 'NOTHING IS ON ORDER' || /nothing is on order \(/.test(r.tip));
const idleStops = (): string[] => (TC().needsYou() as Stop).reasons.map((r) => r.why).filter((w) => / lies idle: /.test(w));
/** Romania's opening month with this much in the treasury, nothing on order, and the chores of the first month done. */
const romania = (pp: number): void => {
  TC().start({ human: 'ROM', seed: 7, view: 'grand' });
  const g = war();
  g.nations.ROM.pp = pp / 100;
  TC().load(saveGame(g));
};
const change = (make: (g: Game) => void): void => { const g = war(); make(g); TC().load(saveGame(g)); };

beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

describe('money that does nothing', () => {
  it('is counted from the month it could pay for something, and told once until it is spent or doubles, and while something is on order also after half a year more', () => {
    const none: IdleMoney = { months: 0, at: 0, fresh: false };
    expect(idleMonth(none, false, 10, 20)).toEqual(none);
    let i = none;
    for (const has of [20, 30, 40]) i = idleTold(idleMonth(i, true, has - 10, has), has);
    expect(i).toEqual({ months: 3, at: 40, fresh: true, told: 3 });
    i = idleTold(idleMonth(i, true, 40, 50), 50);
    expect(i).toEqual({ months: 4, at: 40, fresh: false, told: 3 });
    expect(idleTold(idleMonth(i, true, 50, 45), 45)).toEqual({ months: 4, at: 40, fresh: false, told: 3 }); // (a month of loss)
    expect(idleTold(idleMonth(i, true, 70, 80), 80)).toEqual({ months: 5, at: 80, fresh: true, told: 5 });
    // (Germany, building in its towns all the while, was told at 18,941 in April 1941 and heard no more of it until 37,827, eleven months later.)
    const later = (gone: boolean): number[] => { let x = i; const told: number[] = []; for (let has = 51; has < 66; has++) { x = idleTold(idleMonth(x, true, has - 1, has), has, gone); if (x.fresh) told.push(x.months); } return told; };
    expect([later(true), later(false)]).toEqual([[9, 15], []]);
    expect(idleMonth(i, false, 50, 60)).toEqual(none);
  });

  it('stops a run of quiet months once, in the third month, and the list says it from then on in the place of NOTHING IS ON ORDER', () => {
    romania(5000);
    expect([nothing(), row()]).toEqual([true, undefined]);
    TC().quietBegin();
    for (let k = 0; k < 2; k++) { TC().endMonth(); expect([row(), idleStops(), nothing()]).toEqual([undefined, [], true]); }
    TC().endMonth();
    const said = row()!, held = money();
    const first = /^([\d,]+) lies idle: it would pay for an? [a-z ]+ corps, or an? [a-z ]+ at [A-Z][A-Za-z -]+\./.exec(said.tip)!;
    expect(first[1]).toBe(held.toLocaleString('en-US'));
    expect(said.tip).toMatch(/ Nothing is on order, and the treasury has grown for 3 months with nothing bought\. Open BUILD to spend it\.$/);
    expect(said.k).toBe('arsenal');
    expect(idleStops()).toEqual([first[0]]);
    expect(nothing()).toBe(false);
    // What it names can be had: the building is on the board and lit.
    const named = /, or an? ([a-z ]+) at ([A-Z][A-Za-z -]+)\./.exec(said.tip)!;
    const towns = (TC().page('home') as { home: { towns: { town: string; best: { label: string; ok: boolean } | null; more: { label: string; ok: boolean }[] }[] } }).home.towns;
    expect(towns.filter((t) => t.town === named[2]).flatMap((t) => [t.best!, ...t.more]).find((b) => b.label.toLowerCase() === named[1])!.ok).toBe(true);
    // A save keeps the count; the next months it stands and stops nothing.
    TC().load(text());
    expect(row()!.tip).toBe(said.tip);
    TC().endMonth();
    expect([row()!.tip.includes('grown for 4 months'), idleStops(), nothing()]).toEqual([true, [], false]);
  });

  it('speaks again when the money has doubled, and is silent from the month he spends', () => {
    romania(5000);
    for (let k = 0; k < 4; k++) TC().endMonth();
    expect([row() !== undefined, idleStops()]).toEqual([true, []]);
    change((g) => { g.nations.ROM.pp *= 2.2; });
    TC().quietBegin();
    TC().endMonth();
    expect(idleStops()).toHaveLength(1);
    // Anything bought ends it: a building.
    const board = TC().page('home') as { home: { towns: { best: { act: string; ok: boolean } | null }[] } };
    const act = board.home.towns.map((t) => t.best).find((b) => b?.ok && /^civic:/.test(b.act))!.act;
    expect((TC().act(act) as { ok: boolean }).ok).toBe(true);
    expect([row(), nothing()]).toEqual([undefined, false]);
    TC().endMonth();
    expect([row(), idleStops()]).toEqual([undefined, []]);
  });

  it('says nothing to a country that saves for its first order, nor of what his staff buys for him', () => {
    romania(100);
    for (let k = 0; k < 2; k++) { TC().endMonth(); expect(row()).toBeUndefined(); }
    romania(5000);
    for (let k = 0; k < 3; k++) TC().endMonth();
    expect(row()!.k).toBe('arsenal');
    TC().act('desk:build:staff');
    const left = row();
    if (left) { expect(left.k).toBe('page:home'); expect(left.tip).toMatch(/^[\d,]+ lies idle: it would pay for an? [a-z ]+ at /); }
  });

  // (Find 46 of the campaign playtest of 25 December 2026: one market hall counted as an order, so Germany's treasury went
  // from 4,421 to 62,000 in 24 months of building in towns with no word of it.)
  it('speaks also while he builds in his towns, once the treasury fills all the same, and is silent once a corps is ordered', () => {
    const builds = (): void => {
      const towns = (TC().page('home') as { home: { towns: { region: number; best: { act: string; ok: boolean } | null }[] } }).home.towns;
      const act = towns.filter((t) => t.region >= 0).map((t) => t.best).find((b) => b?.ok && b.act.startsWith('civic:'))?.act;
      if (act) expect((TC().act(act) as { ok: boolean }).ok).toBe(true);
    };
    const germany = (pp: number): void => {
      TC().start({ human: 'GER', seed: 5, view: 'grand' });
      change((g) => { g.nations.GER.pp = pp / 100; });
      builds();
    };
    germany(20000);
    expect(war().nations.GER.queue.map((b) => b.what)).toEqual(['civic']);
    TC().quietBegin();
    for (let k = 0; k < 2; k++) { TC().endMonth(); expect([row(), idleStops()]).toEqual([undefined, []]); builds(); }
    TC().endMonth();
    expect(war().nations.GER.queue.length).toBeGreaterThan(0);
    const said = row()!;
    expect(said.tip).toMatch(/^[\d,]+ lies idle: it would pay for an? [a-z ]+ corps, or an? .+\. What you build takes only a part of it: the treasury has grown for 3 months, and no corps, aircraft or ship is on order\. Open BUILD to spend it\.$/);
    expect(said.k).toBe('arsenal');
    expect(idleStops()).toHaveLength(1);
    // With corps on order for half of it or more it is no idle money; one brigade among all of it changes nothing but the words.
    const kept = text(), corps = (cost: number): void => change((g) => { const b = g.nations.GER.queue[0]; g.nations.GER.queue.push({ ...b, id: b.id + 1000, what: 'corps', kind: 'inf', divs: 3, name: 'Test Corps', item: undefined, cost }); });
    corps(war().nations.GER.pp / 2);
    expect(row()).toBeUndefined();
    TC().load(kept);
    corps(5);
    expect(row()!.tip).toContain('What is on order takes only a part of it: the treasury has grown for 3 months. Open BUILD to spend it.');
    // Said once, not month after month, until the money has doubled.
    TC().load(kept);
    expect(row()!.tip).toBe(said.tip);
    builds();
    TC().endMonth();
    expect([row(), idleStops()]).toEqual([undefined, []]);
    // A treasury of an army's month is none, while something is built.
    germany(6000);
    for (let k = 0; k < 3; k++) { TC().endMonth(); expect(row()).toBeUndefined(); builds(); }
  }, 120000);

  // (The same playtest's second round: America's treasury went to 15,920 and Turkey's to 11,768 with no word of it, for the
  // staff's plan was paid each month and what it left was looked at, not what the month had opened with.)
  it('looks at the treasury the month opened with, whatever the plan took of it', () => {
    TC().start({ human: 'GER', seed: 5, view: 'grand' });
    change((g) => { g.nations.GER.pp = 124; });
    const left: number[] = [];
    let told: Todo | undefined;
    for (let k = 0; k < 6 && !(told = row()); k++) {
      const plan = (TC().page('home') as { home: { towns: { region: number; best: { act: string; ok: boolean } | null }[] } }).home.towns.find((t) => t.region === -1)?.best;
      expect((TC().act(plan!.act) as { ok: boolean }).ok).toBe(true);
      const g = war(), price = arsenalOffers(g).find((o) => o.key === 'corps:inf')!.cost;
      left.push((g.nations.GER.pp - planKeeps(g, 'GER')) / price);
      expect(bankFull(g, 'GER', price, 200)).toBe(true);
      TC().endMonth();
    }
    expect(told?.tip).toMatch(/^1\d,\d{3} lies idle: it would pay for .+\. What you build takes only a part of it: the treasury has grown for 3 months, and no corps, aircraft or ship is on order\./);
    // (What the plan left would have paid for less than two infantry corps over what it keeps, in the first of those months.)
    expect(left[0]).toBeLessThan(TOWN_WORTH.bank);
  }, 120000);

  // (Find 13 of the campaign playtest of 26 December 2026: Iraq's treasury went to 23,206, two thousand a month, and the row
  // never came, for he put up a building of 600 now and then and each began the three months again.)
  it('says it on while a treasury of six months and more grows, whatever small thing he buys, and what holds his corps back', () => {
    TC().start({ human: 'GER', seed: 5, view: 'grand' });
    change((g) => { g.nations.GER.pp = 400; });
    const builds = (): void => {
      const towns = (TC().page('home') as { home: { towns: { region: number; best: { act: string; ok: boolean } | null }[] } }).home.towns;
      const act = towns.filter((t) => t.region >= 0).map((t) => t.best).find((b) => b?.ok && b.act.startsWith('civic:'))?.act;
      if (act) expect((TC().act(act) as { ok: boolean }).ok).toBe(true);
    };
    const said: (string | undefined)[] = [];
    let stops = 0;
    for (let k = 0; k < 9; k++) {
      builds();
      if (k > 3) expect(row()).toBeUndefined(); // (in the month he buys something it keeps still)
      TC().quietBegin();
      TC().endMonth();
      said.push(row()?.tip);
      stops += idleStops().length;
    }
    expect(said.map((x) => x !== undefined)).toEqual([false, false, true, true, true, true, true, true, true]);
    expect(said[8]).toMatch(/^[\d,]+ lies idle, the income of [a-z0-9 -]+ months, and the treasury still grows: it would pay for .+\. Open BUILD to spend it\.$/);
    // It is on the list every month and stops the run of quiet months no more often than it did.
    expect(stops).toBeLessThanOrEqual(2);
    // With no men left it says why no corps comes of it, and what the money buys all the same.
    change((g) => { g.flags['mp:GER'] = 0; });
    const stuck = row()!.tip;
    expect(stuck).toMatch(/: it would pay for an? .+\. No corps can be raised with it today\. [A-Z].+\. Open [A-Z ]+ to spend it\.$/);
  }, 120000);

  it('leaves no trace in a war while he has nothing idle', () => {
    romania(100);
    const kept = (JSON.parse(text()) as { flags?: Record<string, unknown> }).flags?.todoStood as Record<string, number> | undefined;
    expect(Object.keys(kept ?? {}).filter((k) => /^idle/.test(k))).toEqual([]);
  });
});
