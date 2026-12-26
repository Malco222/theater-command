// Room at home for a new corps (release 2, billets.ts; the campaign playtest of 24 December 2026, third look, find 1):
// a province holds five corps, and in a country with every place taken a corps that was paid for was struck off without a
// word, with its price and its men. Hungary has three provinces, so fifteen places.
//
// What is pinned here, through the doorway the 3D game uses:
// 1. An order that could find no room is refused and says why, the corps on order counted, and nothing is paid.
// 2. With every place taken, one division still finds a place in a corps that stands: BUILD offers it, says so before and
//    after, and it joins that corps when it is ready.
// 3. A corps that is ready and finds no room waits on the order list, told once; it holds no factory's line, forms up as
//    soon as there is room, and can be taken back for its price and its men.
// 4. His staff fills up the corps that stand once half the places are taken, and no corps it pays for is lost.
// 5. Computer countries are left as they were.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { homePlaces, placesLeft, roomsFor, waitForRoom, whyNoPlace } from '../src/campaign/billets';
import { canRaise } from '../src/campaign/economy';
import { addCorps } from '../src/campaign/game';
import { busyLines } from '../src/campaign/lines';
import { menLeft } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import { townName } from '../src/campaign/towns';
import { MEN_PER_DIV, type Game, type Kind } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Unit { key: string; id: string; state: string; why: string; note: string; most: number; needs: { k: string; ok: boolean; text: string }[] }
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const act = (a: string): { ok: boolean; note: string } => TC().act(a) as { ok: boolean; note: string };
const load = (g: Game): void => { expect((TC().load(saveGame(g)) as { ok?: boolean } | null)?.ok).not.toBe(false); };
const unit = (id: string): Unit => (TC().raiseBoard(-1) as { units: Unit[] }).units.find((u) => u.id === id)!;
const told = (g: Game, what: RegExp): string[] => g.headlines.filter((h) => what.test(h.text)).map((h) => h.text);

const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

function start(desk = 'own'): Game {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human: 'HUN', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
  TC().r2Ship(SHIP);
  act(`desk:build:${desk}`);
  return game();
}
/** Hungary with so many of its fifteen places left free, the corps that fill the rest of this size, a full treasury and men for ten divisions. */
function filled(g: Game, free: number, divs: number, kind: Kind = 'inf'): Game {
  g.nations.HUN.pp = 200; g.nations.HUN.queue = [];
  let left = homePlaces(g, 'HUN').free - free;
  for (const r of g.regions) while (left > 0 && canRaise(g, 'HUN', r) && r.units.length < 5) { addCorps(g, 'HUN', `${40 + left} Corps`, kind, divs, r.id, {}); left--; }
  g.flags['mp:HUN'] = 10;
  return g;
}
const corps = (g: Game) => g.corps.filter((c) => c.nat === 'HUN' && !c.dead);

describe('an order with no room at home', () => {
  it('is refused with the reason, and nothing is paid; one on order counts as a corps that stands', () => {
    let g = filled(start(), 1, 4);
    expect(homePlaces(g, 'HUN')).toEqual({ all: 15, free: 1 });
    for (const c of corps(g)) c.divs = 4;
    load(g);
    expect(unit('inf').most).toBe(1);
    expect((TC().raise('inf', g.nations.HUN.capital) as { ok: boolean }).ok).toBe(true);
    g = game();
    const pp = g.nations.HUN.pp;
    const no = TC().raise('inf', g.nations.HUN.capital) as { ok: boolean; why: string };
    expect(no.ok).toBe(false);
    expect(no.why).toMatch(/^No room for it: every province of Hungary holds five corps, those on order counted\. March a corps out/);
    expect(game().nations.HUN.pp).toBe(pp);
    const u = unit('inf');
    expect([u.state === 'ready', u.most]).toEqual([false, 0]);
    expect(u.why).toMatch(/^No room for it/);
    expect(u.needs.filter((x) => !x.ok).map((x) => x.text)).toContain('room for one more corps');
  }, 120_000);

  it('takes one division where a corps that stands has room for it, says so, and the division joins it', () => {
    let g = filled(start(), 0, 4);
    for (const c of corps(g)) c.divs = 4;
    const host = corps(g).find((c) => c.kind === 'inf')!;
    host.divs = 3; host.xp = 0.5;
    load(g);
    const before = corps(g).length, u = unit('inf');
    expect([u.key, u.state, u.most]).toEqual(['corps:inf@1', 'ready', 1]);
    const joins = `Every province is full: the division joins ${host.name} at ${townName(g.regions[host.reg])}.`;
    expect(u.note).toContain(joins);
    const done = act(`raise:order:1:-1:${u.key}`);
    expect(done.ok).toBe(true);
    // (The fourth look: "XVIII Corps ordered", and nobody heard of XVIII Corps again.)
    expect(done.note).toContain(joins);
    expect(done.note).toMatch(/^Infantry division ordered in Budapest\./);
    expect(game().nations.HUN.queue.find((b) => b.what === 'corps')).toMatchObject({ name: `Infantry division for ${host.name}`, joins: host.id });
    expect(act(`raise:order:1:-1:${u.key}`).ok).toBe(false);
    for (let k = 0; k < 4 && game().nations.HUN.queue.some((b) => b.what === 'corps'); k++) TC().endMonth();
    g = game();
    const now = g.corps.find((c) => c.id === host.id)!;
    expect(now.divs).toBe(4);
    expect(now.xp).toBeLessThan(0.5);
    expect(corps(g).length).toBeLessThanOrEqual(before);
    expect(told(g, /has joined .* at .*, now four divisions strong: no province at home has room/)).toHaveLength(1);
  }, 120_000);
});

describe('a full country that cannot raise a division all the same', () => {
  type Row = { key: string; label: string; ok: boolean; why: string };
  const infantry = (): Row => (TC().homeFront() as { raise: Row[] }).raise.find((r) => r.key === 'corps:inf')!;
  it('hears that the men are gone, and not that there is no room', () => {
    // (The fourth look, find 1: Slovakia's card for one division was locked with "No room for it ... One division would still find a place".)
    const g = filled(start(), 0, 4);
    for (const c of corps(g)) c.divs = 3;
    g.flags['mp:HUN'] = 0.5; g.nations.HUN.pp = 120;
    load(g);
    const u = unit('inf');
    expect(u.why).toMatch(/^The reserve (of men cannot fill one division|is short of men)/);
    expect(infantry()).toMatchObject({ ok: false });
    expect(infantry().why).toMatch(/^The reserve of men cannot fill 1 division\./);
    expect(act('home:raise:inf:1').note).toBe('The reserve of men cannot fill 1 division.');
    const rows = (TC().view() as { todo: { t: string }[] }).todo.map((t) => t.t);
    expect(rows).toContain('NO MEN LEFT FOR A NEW CORPS');
  }, 120_000);
  it('hears that there is no room where not one more division has any, whatever the treasury holds', () => {
    // (Slovakia with 3,224 in hand and a price of 1,600 read "1 short: the treasury holds 3,224".)
    const g = filled(start(), 0, 5);
    for (const c of corps(g)) c.divs = 5;
    g.flags['mp:HUN'] = 2; g.nations.HUN.pp = 32;
    load(g);
    expect(infantry().ok).toBe(false);
    expect(infantry().why).toMatch(/^No room for it: every province of Hungary holds five corps/);
    expect(infantry().why).not.toContain('One division would still');
  }, 120_000);
});

describe('a corps that is ready and finds no room', () => {
  /** Hungary with an order under way and every place taken since. */
  function late(): Game {
    const g = filled(start(), 1, 4);
    for (const c of corps(g)) c.divs = 4;
    load(g);
    expect((TC().raise('inf', g.nations.HUN.capital) as { ok: boolean }).ok).toBe(true);
    const h = game(), r = h.regions.find((x) => canRaise(h, 'HUN', x) && x.units.length < 5)!;
    addCorps(h, 'HUN', 'LX Corps', 'inf', 4, r.id, {});
    expect(placesLeft(h, 'HUN')).toBe(-1);
    load(h);
    for (let k = 0; k < 6 && game().nations.HUN.queue.some((b) => b.what === 'corps' && b.waits === undefined); k++) TC().endMonth();
    return game();
  }
  it('waits, told once, holds no line, and forms up when there is room', () => {
    let g = late();
    const b = g.nations.HUN.queue.find((x) => x.what === 'corps')!;
    expect(b.waits).toBeDefined();
    // (Said wherever the order is listed: the month card had it "next month" every month.)
    const listed = (TC().homeFront() as { orders: { name: string; due: string; months: number }[] }).orders.find((o) => o.name.includes('waits'))!;
    expect(listed).toMatchObject({ due: 'when there is room at home', months: 0 });
    expect(listed.name).toMatch(/ waits for room$|, waits for room$/);
    if (b.line !== undefined) expect(busyLines(g, 'HUN').get(b.line)?.foot ?? 0).toBe(0);
    TC().endMonth(); g = game();
    expect(g.nations.HUN.queue.some((x) => x.id === b.id)).toBe(true);
    expect(told(g, /is ready, but every province at home holds five corps\. It waits/)).toHaveLength(1);
    // (One of the corps at home is gone.)
    g.corps = g.corps.filter((c) => c.name !== 'LX Corps');
    for (const r of g.regions) r.units = r.units.filter((c) => c.name !== 'LX Corps');
    load(g); TC().endMonth(); g = game();
    expect(g.nations.HUN.queue.some((x) => x.id === b.id)).toBe(false);
    expect(corps(g).some((c) => c.name === b.name)).toBe(true);
  }, 120_000);
  it('in a country overrun is told that it is ground it wants', () => {
    const g = late(), b = g.nations.HUN.queue.find((x) => x.what === 'corps')!;
    for (const r of g.regions) if (canRaise(g, 'HUN', r)) r.ctrl = 'YUG';
    delete b.waits;
    waitForRoom(g, 'HUN', b);
    expect(told(g, /is ready, but no home ground is left for it to form up on\. It waits until you have some back; or take the order back/)).toHaveLength(1);
  }, 120_000);
  it('can be taken back for its price and its men', () => {
    const g = late(), b = g.nations.HUN.queue.find((x) => x.what === 'corps')!, no = g.nations.HUN.corpsNo;
    expect(g.turn).toBeGreaterThan(b.ordered);
    const men = menLeft(g, 'HUN');
    expect(act(`home:cancel:${b.id}`).ok).toBe(true);
    const h = game();
    expect(h.nations.HUN.queue.some((x) => x.id === b.id)).toBe(false);
    expect(h.nations.HUN.pp).toBeCloseTo(g.nations.HUN.pp + b.cost, 6);
    expect(menLeft(h, 'HUN') - men).toBeCloseTo(b.divs!, 6);
    expect(h.nations.HUN.corpsNo).toBe(no);
    expect(MEN_PER_DIV).toBe(15_000);
  }, 120_000);
});

describe('his staff in a small country', () => {
  it('leaves him the corps he can pay for: a smaller one is his to order while the staff builds', () => {
    // (Hungary with 3,249 in hand and the building desk with the staff read "The treasury cannot cover it" on a division at 1,600.)
    const g = start('staff');
    g.nations.HUN.pp = 33; g.nations.HUN.queue = []; g.flags['mp:HUN'] = 10;
    load(g); act('desk:build:staff');
    const u = unit('inf');
    expect([u.key, u.state, u.why]).toEqual(['corps:inf@2', 'ready', '']);
    expect(act(`raise:order:1:-1:${u.key}`).ok).toBe(true);
    expect(game().nations.HUN.queue.filter((b) => b.what === 'corps').map((b) => b.divs)).toEqual([2]);
  }, 120_000);
  it('fills up the corps that stand once half the places are taken, and loses none it pays for', () => {
    const g = filled(start('staff'), 6, 1);
    act('desk:build:staff'); act('cap:100');
    load(g);
    const was = corps(g).length, divs = corps(g).reduce((n, c) => n + c.divs, 0);
    let paid = 0, joined = 0;
    const seen = new Set<number>();
    for (let k = 0; k < 14; k++) {
      TC().endMonth();
      const h = game();
      for (const b of h.nations.HUN.queue) if (b.what === 'corps' && !seen.has(b.id)) { seen.add(b.id); paid += b.divs!; if (b.joins !== undefined) joined++; }
    }
    const h = game(), waiting = h.nations.HUN.queue.filter((b) => b.what === 'corps').reduce((n, b) => n + b.divs!, 0);
    expect(joined).toBeGreaterThan(0);
    expect(corps(h).reduce((n, c) => n + c.divs, 0)).toBe(divs + paid - waiting);
    expect(corps(h).length).toBeLessThan(was + seen.size);
  }, 240_000);
});

describe('a country the computer runs', () => {
  it('orders as before, whatever room it has', () => {
    const g = start();
    for (const nat of ['BUL', 'SVK', 'GER']) {
      expect(roomsFor(g, nat, 'inf', 3)).toBe(Infinity);
      expect(whyNoPlace(g, nat, 'inf', 3)).toBe(null);
    }
  }, 60_000);
  // (The second night of whole campaigns, 26 December 2026: Belgium fought on from the Congo and read for nine months that
  // "every province of Belgium holds five corps", with Brussels German and the Congo empty but for one harbour.)
  it('hears where new corps form, where that is one place', () => {
    start();
    TC().start({ human: 'SVK', view: 'grand', seed: 1, world: true, ship: SHIP });
    const g = game(), at = g.regions.filter((r) => canRaise(g, 'SVK', r));
    expect(at).toHaveLength(1);
    for (let k = homePlaces(g, 'SVK').free; k > 0; k--) addCorps(g, 'SVK', `${40 + k} Corps`, 'inf', 5, at[0].id, {});
    for (const c of g.corps) if (c.nat === 'SVK') c.divs = 5;
    expect(whyNoPlace(g, 'SVK', 'inf', 1)).toMatch(new RegExp(`^No room for it: new corps form at ${townName(at[0])} alone, and it holds five, those on order counted\\. March a corps away from there first`));
  }, 120_000);
});
