// A WHOLE FORCE AT ONE PRESS on the BUILD screen (release 2, src/campaign/forces.ts, behind 'forcesrule'). Brian, 24
// December 2026: "I want the player to be able to build what they want based on how they want to attack or defend", and
// "it's fun and easy to know what is required to build these more advanced units". The screen asked how he wants to fight
// and lit the units that serve each answer; how many of which belong together he had to know.
//
// What is pinned here, through the doorway the 3D game uses:
// 1. Each way of fighting has its force: units he has a card for, few enough to pay for, with the day of each and of all.
// 2. One press and all of it comes on the day promised, for great and small; it is told of once, as one.
// 3. He may add, take away and swap before he presses. That is no part of the war: the save is the same.
// 4. Stopped, his staff orders nothing more for it and what is ordered still comes. A save halfway keeps it, and with the
//    rule taken off in a war its units go on one by one.
// 5. Where men are what holds it up the card says so, and the call-up it offers is worth what it says.
// 6. Off, the war is the same to the byte and the screen says nothing of it; no computer country ever reads it.
// 7. The forces are what the game's own battles say they are: a mix that beats any one kind for the same money.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { FORCES, FORCE_NEWS, forceNews, landAhead, setForces } from '../src/campaign/forces';
import { assess, limitAttackers } from '../src/campaign/game';
import { riverBetween } from '../src/campaign/rivers';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Build, Corps, Game } from '../src/campaign/types';
import type { Wish } from '../src/campaign/wish';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Row { part: string; id: string; own: boolean; key: string; name: string; why: string; n: number; cost: number; ready: string; turns: number; state: string; less: string; more: string; swap: string; swapAct: string; swapWhen: string; here: number; step: string }
interface Card { plan: string; name: string; say: string; rows: Row[]; on: boolean; can: boolean; why: string; label: string; act: string; under: string; works: { name: string; cost: number }[]; n: number; total: number; turns: number; ready: string; here: number; share: number; call: { label: string; terms: string; act: string; can: boolean } | null; reset: string }
interface Under { id: number; plan: string; name: string; ready: string; turns: number; n: number; here: number; share: number; act: string; open: number; rows: { id: string; name: string; n: number; here: number; state: string; step: string }[] }
interface Board { units: { key: string; id: string; state: string; city: number; needs: { ok: boolean; k: string; text: string; tail: string; fix: unknown }[] }[]; wishes?: { key: string }[]; forces?: Card[]; underWay?: Under[]; plans: { id: string }[] }
interface Told { title: string; text: string; more?: string; unit?: string; facts?: { label: string; value: string }[] }
const board = (): Board => TC().raiseBoard(-1) as Board;
const force = (plan: string): Card => board().forces!.find((f) => f.plan === plan)!;
const act = (a: string): { ok: boolean; note: string } => { const r = TC().act(a) as { ok: boolean; note: string }; return { ok: r.ok, note: r.note }; };
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const month = (): Told[] => (TC().endMonth() as { announce?: Told[] }).announce ?? [];
const count = (f: Card): Record<string, number> => Object.fromEntries(f.rows.map((r) => [r.part, r.n]));

const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
const cpp = src('Release2Ship.cpp');
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const WITHOUT = [...SHIP.filter((x) => x !== 'forcesrule' && x !== 'wishrule'), 'wishrule'], WITH = [...WITHOUT, 'forcesrule'];
function start(nat: string | null, ship = WITH, stop = 1): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human: nat, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: stop, ship });
  TC().r2Ship(ship);
}
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

describe('the card', () => {
  it('stands for every way of fighting, in great countries and small, with units he has a card for and a day for each', () => {
    for (const [nat, stop] of [['GER', 1], ['USA', 1], ['GRE', 1], ['LAT', 1], ['HUN', 3]] as [string, number][]) {
      start(nat, WITH, stop);
      const b = board(), at = (id: string): string => `${nat} ${id}`;
      expect(b.forces!.length, nat).toBeGreaterThanOrEqual(3);
      for (const f of b.forces!) {
        expect(b.plans.some((p) => p.id === f.plan)).toBe(true);
        expect(f, at(f.plan)).toMatchObject({ on: false, can: true, why: '', label: 'Build this force', act: `force:build:${f.plan}`, here: 0, reset: '' });
        expect(f.n, at(f.plan)).toBe(f.rows.reduce((t, r) => t + r.n, 0));
        expect(f.n, at(f.plan)).toBeGreaterThan(0);
        expect(f.n, at(f.plan)).toBeLessThanOrEqual(FORCES.all);
        expect(f.total, at(f.plan)).toBe(f.rows.reduce((t, r) => t + r.cost, 0) + f.works.reduce((t, w) => t + w.cost, 0));
        expect(f.say, at(f.plan)).toMatch(/^[A-Z].+\.$/);
        expect(f.rows.length, at(f.plan)).toBeLessThanOrEqual(5);
        for (const r of f.rows) {
          expect(b.units.some((u) => u.key === r.key && u.id === r.id), at(`${f.plan} ${r.key}`)).toBe(true);
          expect(r.key.startsWith('abroad'), at(r.key)).toBe(false);
          expect(r.why.length, at(r.key)).toBeGreaterThan(5);
          expect(r.less === '', at(`${f.plan} ${r.key}`)).toBe(r.n === 0);
          if (r.n) expect(r.ready, at(`${f.plan} ${r.key}`)).toMatch(/^([A-Z][a-z]{2,3}( 19\d\d)? to )?[A-Z][a-z]{2,3} 19\d\d$/);
          else expect(r.state).toBe('out');
        }
        // (The day of all of it is the day of the last of them.)
        expect(f.turns, at(f.plan)).toBe(Math.max(...f.rows.filter((r) => r.n).map((r) => r.turns)));
      }
      expect(b.underWay).toEqual([]);
    }
  }, 120_000);

  it('follows the land ahead: tanks lead on open ground, infantry in woods and towns, and mountains get men who climb', () => {
    const of = (nat: string): [string | null, Record<string, number>] => { start(nat); return [landAhead(game(), nat), count(force('break'))]; };
    const [open, ger] = of('GER');
    expect(open).toBe('open');
    expect(ger.tanks).toBeGreaterThan(ger.men);
    const [close, uk] = of('UK');
    expect(close).not.toBe('mountain');
    expect(uk.men).toBeGreaterThan(uk.tanks);
    const [high, gre] = of('GRE');
    expect(high).toBe('mountain');
    expect(gre.tanks).toBe(0);
    expect(gre.peaks).toBe(1);
  }, 60_000);

  it('he adds, takes away, swaps and gets the staff\'s choice back; the war itself does not change', () => {
    start('GER');
    const was = text(), first = force('break');
    expect(act(first.rows[0].less).ok).toBe(true);
    expect(count(force('break')).tanks).toBe(first.rows[0].n - 1);
    expect(force('break').reset).toBe('force:reset:break');
    const trucks = force('break').rows.find((r) => r.part === 'trucks')!;
    act(trucks.more);
    const f = force('break');
    expect(count(f).trucks).toBe(1);
    expect(f.total).toBe(f.rows.reduce((t, r) => t + r.cost, 0));
    // Another unit in the place of one, and the same press again brings the first back.
    const tanks = f.rows[0];
    expect(tanks.swap).toBe('heavy tanks');
    // (What he cannot order today is offered with its month: the screens' look of 26 December 2026.)
    const other = board().units.find((u) => u.id === 'heavy')!;
    expect(tanks.swapWhen).toMatch(other.state === 'ready' ? /^$/ : /^[A-Z][a-z]{2} \d{4}$/);
    act(tanks.swapAct);
    expect(force('break').rows[0]).toMatchObject({ part: 'tanks', id: 'heavy', swap: 'tanks' });
    expect(force('break').turns).toBeGreaterThan(f.turns);
    act(force('break').rows[0].swapAct);
    expect(force('break').rows[0].id).toBe('arm');
    // No more of one than three, no more in all than six, and with none left the press waits for one.
    for (let i = 0; i < 9; i++) for (const r of force('break').rows) if (r.more) act(r.more);
    const full = force('break');
    expect(full.n).toBe(FORCES.all);
    expect(full.rows.every((r) => r.n <= FORCES.most && r.more === '')).toBe(true);
    for (let i = 0; i < 9; i++) for (const r of force('break').rows) if (r.less) act(r.less);
    expect(force('break')).toMatchObject({ n: 0, can: false, why: 'Add a unit first.' });
    expect(act('force:build:break')).toEqual({ ok: false, note: 'Add a unit first.' });
    expect(act('force:reset:break').ok).toBe(true);
    expect(force('break')).toEqual(first);
    expect(text()).toBe(was);
  }, 60_000);

  it('names the works that go up first and counts their price in', () => {
    start('GRE');
    const f = force('sea');
    expect(f.works.length).toBeGreaterThan(0);
    for (const w of f.works) { expect(w.name).toMatch(/^(Shipyard|Harbour|Factory|Two|Three) /); expect(w.cost).toBeGreaterThan(0); }
  }, 30_000);
});

describe('one press', () => {
  it.each([['GER', 'break', 1], ['GRE', 'hold', 1], ['LAT', 'sky', 1], ['HUN', 'break', 3]] as [string, string, number][])('brings %s its force to %s by the day promised (stop %i)', (nat, plan, stop) => {
    start(nat, WITH, stop);
    const f = force(plan), r = act(f.act);
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(new RegExp(`^Your staff is at work on your ${f.name.toLowerCase()}: .+\\. All of it is here in ${f.turns} turns, ${f.ready}\\. `));
    const told: Told[] = [];
    let m = 0, share = 0;
    while (!told.length && m < f.turns + 2) {
      const u = board().underWay!;
      expect(u, `month ${m}`).toHaveLength(1);
      expect(u[0]).toMatchObject({ plan, name: f.name, n: f.n });
      expect(u[0].rows.reduce((t, x) => t + x.n, 0)).toBe(f.n);
      for (const x of u[0].rows) expect(x.step.length, `month ${m} ${x.name}`).toBeGreaterThan(3);
      expect(u[0].share).toBeGreaterThanOrEqual(share - 1e-9);
      share = u[0].share;
      // The same force on the panel, with the press that calls it off; and once all of it is ordered the panel offers the
      // next, and says that one is on its way.
      if (u[0].open) expect(force(plan)).toMatchObject({ on: true, act: `force:stop:${u[0].id}`, n: f.n, here: u[0].here });
      else expect(force(plan)).toMatchObject({ on: false, can: true, act: `force:build:${plan}`, under: expect.stringMatching(/^One like it is on its way already, all of it here in [A-Z][a-z]+ 19\d\d\. /) });
      // (Its units stand together there, not one by one beside it.)
      expect(board().wishes).toEqual([]);
      told.push(...month().filter((a) => /^YOUR [A-Z ]+ IS READY$/.test(a.title))); m++;
    }
    expect(m).toBeLessThanOrEqual(f.turns);
    expect(told).toHaveLength(1);
    expect(told[0].title).toBe(`YOUR ${f.name.toUpperCase()} IS READY`);
    expect(told[0].text).toMatch(new RegExp(`^The last of it is here: .+\\. You asked for it ${m} months ago\\.$`));
    // Told once; then he may ask for the next.
    expect(board().underWay).toEqual([]);
    expect(month().some((a) => / IS READY$/.test(a.title))).toBe(false);
    expect(force(plan)).toMatchObject({ on: false, can: true });
    expect(game().wishes).toBeUndefined();
  }, 180_000);

  // (The playtest of whole campaigns, 26 December 2026: YOUR BREAKTHROUGH FORCE IS READY filled the screen 204 times in 45
  // wars, twelve times in one German war of thirty months.)
  it('the first force of its kind has a card, the next a line of the month\'s news, and one with a new unit in it a card again', () => {
    start('GER');
    const lines = (): string[] => game().headlines.filter((h) => h.turn === game().turn && FORCE_NEWS.test(h.text)).map((h) => h.text);
    interface Ended { announce?: Told[]; month?: { home: { text: string; where?: string }[] } }
    /** One force from the press to the day it is whole: its card if it has one, and what the month's report says. */
    const bring = (): { card: Told | undefined; line: string[]; home: string[] } => {
      const f = force('break');
      expect(f, f.why).toMatchObject({ on: false, can: true });
      expect(act(f.act).ok).toBe(true);
      const id = board().underWay!.at(-1)!.id;
      for (let m = 0; m < 9; m++) {
        const r = TC().endMonth() as Ended;
        if (board().underWay?.some((x) => x.id === id)) { expect(lines()).toEqual([]); continue; }
        return { card: r.announce?.find((a) => / IS READY$/.test(a.title)), line: lines(), home: (r.month?.home ?? []).map((x) => x.text).filter((x) => /force/.test(x)) };
      }
      throw new Error('it never came');
    };
    const rich = (): void => { const s = JSON.parse(text()); s.nations.GER.pp = 60000; TC().load(JSON.stringify(s)); TC().r2Ship(WITH); };
    rich();
    const one = bring();
    expect(one.card).toMatchObject({ title: 'YOUR BREAKTHROUGH FORCE IS READY', more: 'It is strongest when it goes in together.' });
    expect([one.line, one.home]).toEqual([[], []]);
    const two = bring();
    expect(two.card).toBeUndefined();
    expect(two.line).toEqual([expect.stringMatching(/^Your breakthrough force is ready: .*tanks.*\.$/)]);
    // (The report says it once, first of what came, and not again as a line of news.)
    expect(two.home).toEqual(['Breakthrough force ready']);
    // He adds a unit none of the two had: that is news again, and the card says why.
    const fresh = force('break').rows.find((r) => r.part === 'trucks')!;
    expect(fresh).toMatchObject({ name: 'Motorised infantry', n: 0 });
    expect(act(fresh.more).ok).toBe(true);
    const three = bring();
    expect(three.line).toEqual([]);
    expect(three.card).toMatchObject({ title: 'YOUR BREAKTHROUGH FORCE IS READY', unit: fresh.id });
    expect(three.card!.more).toMatch(/^It is your first with .+\.$/);
    expect(three.card!.more!.toLowerCase()).toContain(fresh.name.toLowerCase());
  }, 180_000);

  it('the month\'s report knows every force\'s line', () => {
    for (const x of Object.values(FORCES.forces)) expect(FORCE_NEWS.exec(forceNews({ id: 1, plan: '', name: x.name, since: 1, due: 2 }, 'infantry (two) and tanks'))?.[1], x.name).toBe(x.name.toLowerCase());
  });

  // (The sweep of 26 December 2026, every plan in nine countries: Sweden's bombers never came. At the strictest stops of
  // history its works build them whatever factories it has, and the staff saved for two factories in Stockholm for ever.)
  it('asks for nothing a unit does not need: whatever can be ordered today has every need met, at every stop', () => {
    for (const stop of [1, 2, 3]) for (const nat of ['SWE', 'NED', 'HUN', 'FIN', 'GER']) {
      start(nat, WITH, stop);
      for (const u of board().units) if (u.state === 'ready') expect(u.needs.filter((x) => !x.ok).map((x) => x.text), `${nat} ${stop} ${u.key}`).toEqual([]);
    }
    start('SWE', WITH, 1);
    expect(board().units.find((u) => u.key === 'air:bmr')).toMatchObject({ state: 'ready', needs: [{ ok: true, k: 'works', text: 'aircraft works of your own', tail: 'they build bombers', fix: '' }, { ok: true, k: 'money' }] });
  }, 120_000);

  it('counts on one shipment from abroad at a time, and says where it comes from', () => {
    start('SWE', WITH, 1);
    const f = force('sky');
    expect(count(f)).toMatchObject({ ftr: 2, bmr: 1 });
    act(f.act);
    const row = (): Under['rows'][number] => board().underWay![0].rows.find((r) => r.id === 'ftr')!;
    expect(row().step).toBe('The shipment before it, ready November 1939');
    expect(board().units.find((u) => u.key === 'air:ftr')!.needs.find((x) => !x.ok && x.k === 'line')).toMatchObject({ text: 'the last shipment home first', tail: 'here in 2 turns' });
    let m = 0, seen = false;
    while (board().underWay!.length && m < f.turns + 2) { const s = row().step; if (s === 'On the way from Germany') seen = true; expect(s).not.toMatch(/Stockholm/); month(); m++; }
    expect(seen).toBe(true);
    expect(m).toBeLessThanOrEqual(f.turns);
  }, 60_000);

  it('takes no unit he asked for by itself, and a unit asked for by itself stands beside it', () => {
    start('GER');
    act('raise:wish:elite');
    act('force:build:break');
    const g = game();
    expect(g.wishes!.GER.filter((w) => w.force === undefined).map((w) => w.key)).toEqual(['elite']);
    expect(g.wishes!.GER.filter((w) => w.force !== undefined)).toHaveLength(4);
    expect(board().wishes!.map((w) => w.key)).toEqual(['elite']);
    expect(act('force:build:break').ok).toBe(false);
  }, 60_000);

  it('stopped, nothing more is ordered for it and what is ordered still comes', () => {
    start('GER');
    act('force:build:break');
    const orders = game().nations.GER.queue.length, f = force('break');
    expect(orders).toBeGreaterThan(0);
    expect(act(f.act).ok).toBe(true);
    const g = game();
    expect([g.forces, g.nations.GER.queue.length]).toEqual([undefined, orders]);
    expect((g.wishes?.GER ?? []).every((w) => w.order !== undefined && w.force === undefined)).toBe(true);
    expect(board().underWay).toEqual([]);
    expect(force('break').on).toBe(false);
  }, 60_000);

  // (The playtest of 26 December 2026. America took three ships back in a town's panel and the staff ordered the same three
  // again next month without a word; Britain took two fighters back and next month they counted as arrived.)
  const orders = (nat: string): { id: number; name: string }[] => game().nations[nat].queue.map((b) => ({ id: b.id, name: b.name }));
  for (const [how, back] of [['a town\'s panel', (id: number) => TC().cancel(id) as { ok: boolean; note: string }], ['HOME', (id: number) => act(`home:cancel:${id}`)]] as const) it(`an order of it taken back in ${how} stays taken back, and the last one ends it`, () => {
    for (const plan of ['sea', 'sky']) {
      start('USA');
      // (With money for all of it, so that every unit is ordered at the press.)
      const rich = JSON.parse(text()) as { nations: Record<string, { pp: number }> };
      rich.nations.USA.pp = 60_000;
      TC().load(JSON.stringify(rich)); TC().r2Ship(WITH);
      expect(act(`force:build:${plan}`).ok, plan).toBe(true);
      const list = orders('USA'), rest = game().wishes!.USA.filter((w) => w.order === undefined).length, name = game().forces![0].name.toLowerCase();
      expect(list.length, plan).toBeGreaterThan(1);
      const notes = list.map((b) => { const r = back(b.id); expect(r.ok, b.name).toBe(true); return r.note; });
      expect(notes[0]).toMatch(new RegExp(`^The order is taken back and the money returned\\. Your staff no longer works toward an? [a-z ]+\\. The rest of your ${name} still comes\\.$`));
      const g = game();
      expect(g.nations.USA.queue, plan).toEqual([]);
      expect(g.wishes?.USA?.length ?? 0, plan).toBe(rest);
      if (!rest) { expect(notes[notes.length - 1]).toMatch(new RegExp(` Your staff no longer works toward your ${name}\\.$`)); expect(g.forces).toBeUndefined(); expect(board().underWay).toEqual([]); }
      for (let m = 0; m < 3; m++) for (const a of month()) if (!rest) expect(a.unit, a.title).toBeUndefined();
      const h = game();
      if (!rest) expect(h.nations.USA.queue, plan).toEqual([]);
      expect(h.headlines.some((x) => /given up your/.test(x.text)), plan).toBe(false);
    }
  }, 120_000);

  it('a shipyard taken back is taken back for every ship that needs it', () => {
    start('SWE');
    act('force:build:sea');
    expect(orders('SWE')).toHaveLength(1);
    expect((TC().cancel(orders('SWE')[0].id) as { note: string }).note).toBe('The order is taken back and the money returned. Your staff no longer works toward your battle squadron.');
    expect([game().wishes, game().forces]).toEqual([undefined, undefined]);
    month();
    expect(orders('SWE')).toEqual([]);
  }, 60_000);

  it('the last unit still to come taken back, the force is over: it is neither given up nor complete, and another can be begun', () => {
    start('GRE');
    expect(act('force:build:hold').ok).toBe(true);
    // (One of its units is here, and one is ordered this month; the others are taken off the list.)
    const g = game(), list = g.wishes!.GRE.filter((w) => w.force !== undefined);
    month();
    const h = JSON.parse(text()) as { turn: number; wishes: Record<string, Wish[]>; nations: Record<string, { queue: Build[]; pp: number }> };
    expect(list.length).toBeGreaterThan(1);
    const [first, last] = [h.wishes.GRE.find((w) => w.came !== undefined)!, h.wishes.GRE.find((w) => w.came === undefined && w.key.startsWith('corps:'))!];
    h.wishes.GRE = [first, last];
    if (last.order === undefined) {
      h.nations.GRE.queue.push({ id: 9001, what: 'corps', kind: 'inf', divs: 1, name: 'XX Corps', region: first.city!, ordered: h.turn, eta: h.turn + 1, cost: 1 } as Build);
      Object.assign(last, { order: 9001, placed: h.turn });
    }
    TC().load(JSON.stringify(h)); TC().r2Ship(WITH);
    expect((TC().cancel(last.order!) as { note: string }).note).toMatch(/ The rest of your defense force is already here\.$/);
    expect(game().forces).toBeUndefined();
    expect(force('hold').can).toBe(true);
    for (const a of month()) expect(a.title).not.toMatch(/DEFENSE FORCE/);
    expect(game().headlines.some((x) => /given up your/.test(x.text))).toBe(false);
  }, 60_000);

  it('with MAKE IT HAPPEN switched off and on again nothing is left of it', () => {
    start('USA');
    act('force:build:sea');
    expect(act('wishrule:off').ok).toBe(true);
    expect('forces' in game()).toBe(false);
    act('wishrule:on');
    expect([game().forces, board().underWay]).toEqual([undefined, []]);
    expect(force('sea').on).toBe(false);
    month();
    expect(game().headlines.some((x) => /given up your/.test(x.text))).toBe(false);
  }, 60_000);

  it('a save halfway keeps it to the byte; with the rule taken off its units go on one by one', () => {
    start('GRE');
    act('force:build:hold');
    month();
    const g = game();
    expect(g.forces).toHaveLength(1);
    expect(saveGame(loadGame(saveGame(g))!)).toBe(saveGame(g));
    const open = g.wishes!.GRE.filter((w) => w.came === undefined).length;
    expect(act('forcesrule:off').ok).toBe(true);
    const h = game();
    expect([h.forces, h.flags['forces:on']]).toEqual([undefined, undefined]);
    expect(h.wishes!.GRE.filter((w) => w.came === undefined)).toHaveLength(open);
    expect(h.wishes!.GRE.some((w) => 'force' in w || 'group' in w)).toBe(false);
    expect(board().forces).toBeUndefined();
    expect(setForces(h, true)).toBe(true);
  }, 60_000);

  it('where men hold it up the card says so, and the call-up is worth what it says', () => {
    start('LAT');
    const f = force('hold');
    expect(f.call).toMatchObject({ can: true, act: 'men:wider' });
    const sooner = Number(/^all here (\d+) turns? sooner/.exec(f.call!.terms)![1]);
    // (The first press asks, the second gives the order, as everywhere.)
    act(f.call!.act); act(f.call!.act);
    const then = force('hold');
    expect(then.turns).toBe(f.turns - sooner);
    expect(then.n).toBe(f.n);
  }, 60_000);
});

describe('the switch', () => {
  it('nobody\'s war is the same save with it and without', () => {
    const saves = [WITH, WITHOUT].map((ship) => { start(null, ship); for (let i = 0; i < 2; i++) month(); act('forcesrule:on'); return text(); });
    expect(saves[0]).toBe(saves[1]);
    expect(saves[0]).not.toMatch(/forces:on/);
  }, 120_000);

  it('a player who presses nothing has the same war but for its own flag', () => {
    const [on, off] = [WITH, WITHOUT].map((ship) => { start('ROM', ship); for (let i = 0; i < 3; i++) month(); return game(); });
    expect(Object.keys(on.flags).filter((k) => /forces/.test(k)).sort()).toEqual(['forces:on', 'r2:forcesrule']);
    delete on.flags['forces:on']; delete on.flags['r2:forcesrule'];
    expect(saveGame(on)).toBe(saveGame(off));
  }, 120_000);

  it('off, or without MAKE IT HAPPEN, the screen holds nothing of it and every press refuses', () => {
    for (const ship of [WITHOUT, WITH.filter((x) => x !== 'wishrule')]) {
      start('GER', ship);
      const b = board();
      expect(b.forces).toBeUndefined();
      expect(b.underWay).toBeUndefined();
      for (const a of ['force:build:break', 'force:set:break:tanks:3', 'force:swap:break:tanks', 'force:stop:1']) expect(act(a).ok, a).toBe(false);
      expect(game().forces).toBeUndefined();
    }
  }, 60_000);

  it('has its row on the ship list and on OPTIONS, and the game reads what the screen is given', () => {
    expect(cpp).toMatch(/\{ TEXT\("forces"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("forcesrule"\), (true|false),/);
    const controller = src('Campaign/CampaignPlayerController.cpp'), session = src('Campaign/CampaignSession.cpp');
    expect(controller).toContain('Add(TEXT("forcesrule"), TEXT("A whole force at one press")');
    expect(controller).toContain('Id == TEXT("forcesrule") || ');
    expect(controller).toContain('Id == TEXT("forcesrule") ? Now.bForces : ');
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("forcesrule"), TEXT("armies") }');
    expect(session).toContain('Object->TryGetBoolField(TEXT("forces"), Out.bForces);');
    start('GER');
    expect((TC().view() as { forces: boolean }).forces).toBe(true);
    // (Every field of the card, of its rows and of the force under way is read by its own name.)
    const at = session.indexOf('ReadRaiseForces('), reads = session.slice(at, session.indexOf('\n}\n', at) + 1 || undefined).slice(0, 9000);
    const f = force('break');
    act('force:build:break');
    const u = board().underWay![0], names = new Set([...Object.keys(f), ...Object.keys(f.rows[0]), ...Object.keys(u), ...Object.keys(u.rows[0])]);
    // (Two the page has no use for: which part a row plays, and its turns, which its month says.)
    for (const k of names) if (k !== 'part') expect(reads, k).toContain(`TEXT("${k}")`);
  }, 30_000);
});

describe('the mixes, in the game\'s own battles', () => {
  // Germany's corps of September 1939 against two French infantry corps, by the rules' own reckoning of a battle; every
  // force beside one kind of unit for the same money, read between the two nearest whole numbers of corps.
  const COST: Record<string, [string, number, number]> = { inf: ['inf', 2, 3200], mtn: ['mtn', 2, 3400], arm: ['arm', 1, 3300], mot: ['mot', 1, 2500], art: ['art', 1, 3300], mg: ['mg', 1, 1600], at: ['at', 1, 2000] };
  let g: Game, from: Game['regions'][number], to: Game['regions'][number], like: Corps, them: Corps, rest: Corps[], id = 900_000;
  const setUp = (): void => {
    start('GER');
    g = game();
    const pair = g.regions.filter((r) => r.ctrl === 'GER').flatMap((r) => r.nb.map((j) => [r, g.regions[j]] as const)).find(([r, t]) => t.ctrl === 'FRA' && !riverBetween(g, r.id, t.id))!;
    [from, to] = pair; to.fort = null;
    if (!g.nations.GER.atWar.includes('FRA')) { g.nations.GER.atWar.push('FRA'); g.nations.FRA.atWar.push('GER'); }
    like = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf')!; them = g.corps.find((c) => c.nat === 'FRA' && c.kind === 'inf')!;
    rest = g.corps.filter((c) => c.reg !== from.id && c.reg !== to.id);
  };
  const men = (src: Corps, kind: string, reg: number, dug: boolean): Corps => ({ ...src, id: id++, kind: COST[kind][0], divs: COST[kind][1], str: 1, reg, dug: dug || undefined, supplied: true, trait: undefined, special: undefined, cmd: undefined, general: undefined, spent: 0 }) as unknown as Corps;
  const odds = (mine: string[], theirs: string[], terrain: string, foe = false): number => {
    to.terrain = terrain as typeof to.terrain;
    const A = mine.map((k) => men(like, k, from.id, false)), D = theirs.map((k) => men(them, k, to.id, true));
    from.units = A; to.units = D; g.corps = [...rest, ...A, ...D]; g.supplyDirty = false;
    const o = assess(g, limitAttackers(g, A, to), to).odds;
    return foe ? 1 / o : o;
  };
  const cost = (l: string[]): number => l.reduce((t, k) => t + COST[k][2], 0);
  /** What one kind alone does for this much money. */
  const alone = (k: string, money: number, f: (l: string[]) => number): number => { const x = money / COST[k][2], a = Math.floor(x), lo = a ? f(Array(a).fill(k)) : 0; return lo + (f(Array(a + 1).fill(k)) - lo) * (x - a); };
  const best = (l: string[], kinds: string[], f: (x: string[]) => number): number => f(l) / Math.max(...kinds.map((k) => alone(k, cost(l), f)));

  it('breaking a dug-in line, tanks, men and guns together beat the best of them alone for the same money on close ground', () => {
    setUp();
    const at = (t: string) => (l: string[]) => odds(l, ['inf', 'inf'], t);
    const gain = Object.fromEntries(['forest', 'hills', 'urban', 'mountain'].map((t) => [t, best(['inf', 'inf', 'arm', 'art'], ['inf', 'arm', 'mot', 'mtn'], at(t))]));
    expect(gain.forest).toBeGreaterThan(1.3);
    expect(gain.hills).toBeGreaterThan(1.25);
    expect(gain.urban).toBeGreaterThan(1.2);
    expect(best(['mtn', 'mtn', 'art', 'art'], ['inf', 'arm', 'mot', 'mtn'], at('mountain'))).toBeGreaterThan(1.4);
    // (On open ground tanks alone do about as well for the money. The guns are in that force for the woods and hills
    // between the plains, where it is far the better of the two.)
    const lead = ['arm', 'arm', 'inf', 'art'], kinds = ['inf', 'arm', 'mot', 'mtn'];
    expect(best(lead, kinds, at('plains'))).toBeGreaterThan(0.9);
    for (const t of ['forest', 'hills']) expect(best(lead, kinds, at(t)), t).toBeGreaterThan(1.3);
  }, 60_000);

  it('holding against tanks, guns and a few tanks behind the infantry stand firmer than infantry alone for the same money', () => {
    setUp();
    const hold = (t: string) => (l: string[]) => odds(['arm', 'arm', 'arm', 'mot'], l, t, true);
    for (const t of ['plains', 'forest', 'hills']) expect(best(['inf', 'inf', 'at', 'arm'], ['inf'], hold(t)), t).toBeGreaterThan(1.1);
  }, 60_000);
});
