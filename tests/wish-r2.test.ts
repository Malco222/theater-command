// MAKE IT HAPPEN on the BUILD screen (release 2, src/campaign/wish.ts, behind 'wishrule'). Brian, 24 December 2026: "I want
// the player to be able to build what they want", "I want to put a big emphasis on this part of the game, so it's fun and
// easy to know what is required to build these more advanced units". Heavy tanks were three visits to that screen over
// twelve turns, each in exactly the right one.
//
// What is pinned here, through the doorway the 3D game uses:
// 1. The button stands on every unit he cannot order yet that some road leads to, and on no other; its date is the card's.
// 2. One press and the unit comes on the day promised, for great and small, with nothing more pressed.
// 3. Two that need the same factory and the same money do not put each other off, and three at once is the most.
// 4. Nothing his staff spends on besides touches the money; an order of his own says what it puts off.
// 5. An order taken back ends it, ordering it himself fulfils it, an order lost begins again, and a save halfway keeps it.
// 6. A unit short of men names the true month and says what a call-up is worth: his staff never makes one.
// 7. Off, the war is the same to the byte and the screen says nothing of it; no computer country ever reads it.
// 8. After the playtest of 25 December 2026 (six small countries, 24 months each, three units always asked for): the list
//    still tells him of money nobody has a use for, a unit without a card gives its place up, a month that moves is told
//    with its reason, also with the BUILD desk in his staff's hands, and the card says the price in infantry.
// 9. After its second playtest that evening (34 wars): a unit asked for later goes out as soon as it puts off none before
//    it; one that has its men goes before one that waits for men, within a limit; what is free is told of when it buys a
//    corps; and units held up, or short of men, share a row.
// 10. Where every research team is busy, one leaves other work for a unit he asked for if that brings it two turns sooner
//    at the least and no other unit later. What it has learned is kept, and it goes back by itself.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import { putBy, savesFor, unitWords } from '../src/campaign/staffspends';
import { quietRowClass, quietRowSigns } from '../src/campaign/quiet';
import { planKeeps } from '../src/campaign/townworth';
import { LATE, manyOf, menPool, noteLate, orderLost, plan, saidName, setWish, wholeName, wishFor, wishMen, wishMoney, wishStep, wishesOf, type Aim, type Plan, type Pool, type Wish, type WishHands } from '../src/campaign/wish';
import { surplusDue } from '../src/campaign/surplus';
import type { BoardUnit } from '../src/campaign/raiseboard';
import type { Build, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Row { k: string; text: string; when: string; from: number; to: number; state: string }
interface Card { on: boolean; can: boolean; why: string; label: string; terms: string; under: string; act: string; turns: number; ready: string; share: number; step: string; title: string; has: string; rows: Row[]; now: number }
interface Unit { key: string; id: string; name: string; own: boolean; state: string; cost: number; away: number; needs: { k: string; ok: boolean; fix: string; act: string }[]; wish?: Card }
interface Coming { key: string; id: string; name: string; ready: string; turns: number; share: number; step: string; act: string; order: number }
interface Board { money: number; net: number; orders: number; units: Unit[]; wishes?: Coming[] }
interface Told { title: string; text: string; more?: string; facts?: { label: string; value: string }[]; unit?: string; own?: boolean }
const board = (): Board => TC().raiseBoard(-1) as Board;
const bare = (key: string): string => key.split('@')[0];
const unit = (key: string): Unit => board().units.find((u) => bare(u.key) === key)!;
const act = (a: string): { ok: boolean; note: string } => { const r = TC().act(a) as { ok: boolean; note: string }; return { ok: r.ok, note: r.note }; };
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const press = (key: string): { ok: boolean; note: string; turns: number } => { const w = unit(key).wish!; return { ...act(w.act), turns: w.turns }; };
/** Ends the month and hands back the cards of the units that are here. */
const month = (): Told[] => ((TC().endMonth() as { announce?: Told[] }).announce ?? []).filter((a) => a.unit !== undefined);

const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
const cpp = src('Release2Ship.cpp');
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const WITHOUT = SHIP.filter((x) => x !== 'wishrule'), WITH = [...WITHOUT, 'wishrule'];

function start(nat: string | null, ship = WITH, stop = 1): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human: nat, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: stop, ship });
  TC().r2Ship(ship);
}
/** Presses for these and ends months until each is here: the turns promised, and the turns they took. */
function bring(keys: string[], most = 20, each: (m: number) => void = () => {}): { promised: number[]; came: number[] } {
  const promised = keys.map((k) => { const p = press(k); expect(p.ok, `${k}: ${p.note}`).toBe(true); return p.turns; }), came = keys.map(() => -1);
  for (let m = 1; m <= most && came.some((x) => x < 0); m++) {
    for (const a of month()) { const i = keys.findIndex((k, j) => came[j] < 0 && unit(k).id === a.unit); if (i >= 0) came[i] = m; }
    each(m);
  }
  return { promised, came };
}

const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

describe('the button', () => {
  it('stands on every unit he cannot order yet that a road leads to, with the date the card says', () => {
    for (const nat of ['GER', 'YUG', 'BRA']) {
      start(nat, WITHOUT);
      const before = new Map(board().units.map((u) => [u.key, u]));
      start(nat);
      const b = board();
      expect(b.wishes, nat).toEqual([]);
      for (const u of b.units) {
        const was = before.get(u.key)!, w = u.wish;
        expect(u.state, `${nat} ${u.key}`).toBe(was.state);
        if (u.state === 'ready') { expect(w, `${nat} ${u.key} can be ordered`).toBeUndefined(); continue; }
        if (!w) { expect(was.away, `${nat} ${u.key}: nothing brings it`).toBeGreaterThanOrEqual(100); continue; }
        expect(w, `${nat} ${u.key}`).toMatchObject({ on: false, can: true, why: '', label: 'Make it happen', act: `raise:wish:${bare(u.key)}` });
        expect(u.away).toBe(w.turns);
        // (The road says what the card said before, but where the men of a call-up were counted in: that press is his own.)
        if (!u.needs.some((x) => x.k === 'men' && !x.ok)) expect(w.turns, `${nat} ${u.key}`).toBe(Math.min(100, was.away));
        if (w.turns < 100) {
          expect(w.terms).toMatch(new RegExp(`^(it is|they are) here in ${w.turns} turns?: ${w.ready}$`));
          expect(w.rows.at(-1)).toMatchObject({ k: 'build', when: w.ready, to: 1 });
          for (const r of w.rows) { expect(r.to, `${nat} ${u.key} ${r.text}`).toBeGreaterThan(r.from); expect(r.when).toMatch(/^[A-Z][a-z]+ 19\d\d$/); }
        }
      }
      expect(b.units.some((u) => u.wish), nat).toBe(true);
    }
  }, 120_000);

  it('is not there before his first month, says so in words, and with it on nothing asks him to save by hand', () => {
    start('GER');
    act('desk:build:staff'); act('desk:towns:staff');
    for (const u of board().units) expect(u.needs.some((x) => x.act.startsWith('raise:save:')), u.key).toBe(false);
    start('POL');
    const w = board().units.find((u) => u.wish)?.wish;
    if (w) { expect(w.can).toBe(false); expect(w.why).toMatch(/^Your enemy moves first\./); expect(act(w.act).ok).toBe(false); }
  }, 60_000);
});

describe('one press', () => {
  it.each([['YUG', 'corps:arm', 1], ['SWE', 'ship:ca', 1], ['ROM', 'air:bmr', 3], ['HUN', 'corps:arm', 5], ['GER', 'elite', 1]] as [string, string, number][])('brings %s %s on the day promised (stop %i)', (nat, key, stop) => {
    start(nat, WITH, stop);
    const first = press(key);
    expect(first.ok).toBe(true);
    expect(first.note).toMatch(/^Your staff is at work on .+: here in \d+ turns?, [A-Z][a-z]+ 19\d\d\. [A-Z]/);
    const seen: Coming[] = [];
    let here: Told | undefined, m = 0;
    while (!here && m < 20) {
      const c = board().wishes!;
      expect(c, `month ${m}`).toHaveLength(1);
      expect(c[0].turns, `month ${m}: the day stands`).toBe(first.turns - m);
      expect(c[0].step.length, `month ${m} says what is done`).toBeGreaterThan(8);
      seen.push(c[0]);
      here = month()[0]; m++;
    }
    expect(m).toBe(first.turns);
    for (let i = 1; i < seen.length; i++) expect(seen[i].share).toBeGreaterThanOrEqual(seen[i - 1].share);
    const u = unit(key);
    expect(here).toMatchObject({ unit: u.id, own: u.own });
    expect(here!.title).toMatch(/^YOUR [A-Z ]+ (IS|ARE) HERE$/);
    expect(here!.text).toMatch(new RegExp(`You asked for (it|them) ${m} months? ago\\.$`));
    expect(here!.more).toMatch(/for your orders in .+\.$/);
    expect(here!.text).toMatch(/ ARE HERE$/.test(here!.title) ? / ago\.$/ : /^(It has|The first crews|The yard)/);
    // It is told once, and nothing of it is left in the war after that.
    expect(board().wishes).toEqual([]);
    expect(month()).toEqual([]);
    expect(game().wishes).toBeUndefined();
    expect(JSON.parse(text()).wishes).toBeUndefined();
  }, 120_000);

  it('two that need the same factory and the same money come on their days', () => {
    start('ROM', WITH, 3);
    const r = bring(['corps:arm', 'air:bmr']);
    r.came.forEach((m, i) => { expect(m).toBeGreaterThan(0); expect(m, `promised ${r.promised[i]}`).toBeLessThanOrEqual(r.promised[i]); });
  }, 120_000);

  it('a third is the last, and one dropped makes room', () => {
    start('YUG');
    const keys = board().units.filter((u) => u.wish?.can && u.wish.turns < 100).map((u) => bare(u.key));
    expect(keys.length).toBeGreaterThan(3);
    for (const k of keys.slice(0, 3)) expect(press(k).ok).toBe(true);
    const more = unit(keys[3]).wish!;
    expect(more).toMatchObject({ can: false, why: 'Your staff is at work on 3 units already. Drop one, or wait until one is here.' });
    expect(act(more.act)).toEqual({ ok: false, note: more.why });
    expect(board().wishes!.map((w) => w.key)).toEqual(keys.slice(0, 3));
    expect(board().orders).toBeGreaterThanOrEqual(3);
    expect(act(unit(keys[1]).wish!.act).note).toMatch(/^Your staff no longer works toward /);
    expect(board().wishes!.map((w) => w.key)).toEqual([keys[0], keys[2]]);
    expect(unit(keys[3]).wish).toMatchObject({ can: true, why: '' });
  }, 60_000);
});

describe('beside his staff and his own orders', () => {
  it('no desk of his staff spends what it takes, at any share', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:staff'); act('cap:100');
    const r = bring(['corps:arm']);
    expect(r.came[0]).toBeGreaterThan(0);
    expect(r.came[0]).toBeLessThanOrEqual(r.promised[0]);
    // And the money put by is the player's alone.
    start('ROM');
    press('corps:arm');
    const g = game(), n = Object.keys(g.nations).filter((x) => x !== 'ROM' && (putBy(g, x) > 0 || wishMoney(g, x) > 0));
    expect(n).toEqual([]);
    expect(wishMoney(g, 'ROM')).toBe(putBy(g, 'ROM'));
  }, 120_000);

  it('a unit held up by one he asked for before it says so, and that he can have it sooner by his own order', () => {
    start('HUN');
    const alone = unit('corps:art').wish!; // (nothing but the price is missing)
    expect(alone.under).toMatch(/in all, the price of about \d+ infantry divisions\.$/);
    press('elite'); // (his rapid corps)
    const u = unit('corps:art'), w = u.wish!;
    expect(u.state).toBe('poor');
    expect(w.turns).toBeGreaterThan(alone.turns);
    expect(w.under).toContain('Your rapid corps comes first: order this unit yourself to have it sooner.');
    expect(unit('elite').wish!.under).not.toContain('first');
    // (Heavy tanks whose research takes a year hold up neither: it stands beside them on its own day.)
    act('raise:wish:elite'); press('elite:heavy');
    expect(unit('corps:art').wish!.turns).toBeLessThanOrEqual(w.turns);
    // The second playtest of 25 December 2026: Japan's artillery came later because "the money comes in more slowly", which it did not.
    act('raise:wish:elite:heavy'); press('elite'); press('corps:art');
    const s = JSON.parse(text()) as { wishes: Record<string, Wish[]> };
    s.wishes.HUN[1].due -= 3;
    TC().load(JSON.stringify(s)); TC().r2Ship(WITH);
    expect(unit('corps:art').wish!.under).toMatch(/^Promised for [A-Z][a-z]+ 19\d\d, now [A-Z][a-z]+ 19\d\d: your rapid corps comes first\./);
  });

  it('an order of his own says how much later his unit comes for it', () => {
    start('GRE');
    press('corps:arm');
    let said = '';
    for (let m = 0; m < 6 && !said; m++) {
      const day = board().wishes![0].turns, u = board().units.find((x) => x.state === 'ready' && x.cost > 0 && bare(x.key) === 'corps:inf');
      if (u) {
        const note = act(`raise:order:1:-1:${u.key}`).note, late = board().wishes![0].turns - day;
        if (late > 0) { said = note; expect(note).toMatch(new RegExp(` Your tanks come ${late === 1 ? 'a turn' : `${late} turns`} later for it: [A-Z][a-z]+ 19\\d\\d\\.$`)); } else expect(note).not.toMatch(/later for it/);
      }
      month();
    }
    expect(said).not.toBe('');
  }, 120_000);
});

describe('what can happen on the way', () => {
  const placed = (nat: string, key: string): Wish => { start(nat); press(key); for (let i = 0; i < 14 && wishesOf(game(), nat)[0]?.order === undefined; i++) month(); return wishesOf(game(), nat)[0]; };

  it('taking its order back ends it, and says so; its works too', () => {
    const w = placed('YUG', 'corps:arm');
    expect(board().wishes![0]).toMatchObject({ order: w.order });
    expect(act(`home:cancel:${w.order}`).note).toMatch(/ Your staff no longer works toward an armoured corps\.$/);
    expect(board().wishes).toEqual([]);
    start('SWE'); press('ship:ca');
    const works = wishesOf(game(), 'SWE')[0].works!;
    expect(works).toHaveLength(1);
    expect(act(`home:cancel:${works[0]}`).note).toMatch(/ Your staff no longer works toward a cruiser\.$/);
    expect(game().wishes).toBeUndefined();
    // (The same by a town's panel, which has a doorway of its own, TC.cancel; and works two units wait for are taken back for both.)
    start('SWE'); press('ship:ca'); press('ship:dd');
    expect(TC().cancel(wishesOf(game(), 'SWE')[0].works![0])).toMatchObject({ ok: true, note: 'The order is taken back and the money returned. Your staff no longer works toward a cruiser and a destroyer flotilla.' });
    expect(game().wishes).toBeUndefined();
    expect(TC().cancel(9999)).toMatchObject({ ok: false, note: 'An order can only be taken back in the month it was placed.' });
  }, 120_000);

  it('a save halfway keeps it to the day', () => {
    const run = (saves: boolean): string[] => {
      start('SWE'); press('ship:ca');
      const out: string[] = [];
      for (let m = 1; m <= 12 && board().wishes!.length; m++) { if (saves && m % 3 === 2) { TC().load(text()); TC().r2Ship(WITH); } month(); out.push(JSON.stringify(board().wishes)); }
      return out;
    };
    expect(run(true)).toEqual(run(false));
  }, 120_000);

  // (A war begun with the update before this one, in which he had pressed "Save for it".)
  it('what he was saving for when it comes on goes over to it, and one he can order already stays put by until he does', () => {
    const later = (): Game => { TC().load(text()); TC().r2Ship(WITH); return game(); };
    const saving = (key = 'corps:art'): void => { start('HUN', WITHOUT, 3); act('desk:build:staff'); act('desk:towns:staff'); act('cap:100'); expect(act(unit(key).needs.find((x) => x.k === 'money')!.act).ok).toBe(true); };
    saving();
    expect(savesFor(game())!.key).toMatch(/^corps:art/);
    let g = later();
    expect([savesFor(g), g.wishes!.HUN?.map((w) => w.key) ?? g.wishes]).toEqual([null, ['corps:art']]);
    expect(putBy(g, 'HUN')).toBeGreaterThan(0);
    // (One that waits for research too: that is begun the same day, and the unit is here on the day the card then says.)
    saving('corps:arm');
    g = later();
    const coming = board().wishes![0];
    let turns = 0;
    while (turns < 20 && !month().some((a) => a.unit === unit('corps:arm').id)) turns++;
    expect([coming.key.split('@')[0], g.nations.HUN.tech!.work.length > 0, turns + 1]).toEqual(['corps:arm', true, coming.turns]);
    saving();
    for (let m = 0; m < 12 && unit('corps:art').state !== 'ready'; m++) TC().endMonth();
    expect(unit('corps:art').state).toBe('ready');
    g = later();
    const kept = savesFor(g)!.cost;
    expect(kept).toBeGreaterThan(0);
    const told = (): boolean => (TC().view() as { todo: { t: string }[] }).todo.some((r) => r.t === 'YOU HAVE SAVED ENOUGH');
    expect(told()).toBe(true);
    TC().endMonth(); TC().endMonth();
    expect(unit('corps:art').state).toBe('ready');
    expect(board().money).toBeGreaterThanOrEqual(kept);
    expect(act(`raise:order:1:-1:${unit('corps:art').key}`).ok).toBe(true);
    expect([savesFor(game()), told()]).toEqual([null, false]);
  }, 120_000);

  it('tanks whose seller went to war on the day they were due are not here: they are begun again', () => {
    const w = placed('YUG', 'corps:arm'), g = game(), b = g.nations.YUG.queue.find((q) => q.id === w.order)!;
    b.surplus = 'ITA'; b.eta = g.turn; g.nations.ITA.atWar.push('FRA');
    surplusDue(g, 'YUG');
    expect(g.nations.YUG.queue.includes(b)).toBe(false);
    expect(wishFor(g, 'YUG', 'corps:arm')!.order).toBeUndefined();
  }, 60_000);

  it('an order that was due and could not be handed over begins again', () => {
    const w = placed('YUG', 'corps:arm'), g = game();
    orderLost(g, 'YUG', w.order! + 9999);
    expect(wishFor(g, 'YUG', 'corps:arm')!.order).toBe(w.order);
    orderLost(g, 'YUG', w.order!);
    const x = wishFor(g, 'YUG', 'corps:arm')!;
    expect([x.order, x.placed, x.city, x.label, x.divs]).toEqual([undefined, undefined, undefined, undefined, undefined]);
    expect(x.steps).toEqual(w.steps);
    // (An order gone from the queue before its day, as one lost with its city: his staff places it again.)
    const s = JSON.parse(saveGame(g)) as { nations: Record<string, { queue: { id: number }[] }> };
    s.nations.YUG.queue = s.nations.YUG.queue.filter((q) => q.id !== w.order);
    TC().load(JSON.stringify(s)); TC().r2Ship(WITH);
    let here = 0;
    for (let m = 1; m <= 8 && !here; m++) if (month().length) here = m;
    expect(here).toBeGreaterThan(0);
  }, 120_000);

  it('short of men it names the month the classes bring them, and what a call-up is worth', () => {
    start('SWE');
    press('corps:arm');
    // (He raises what he can beside it until the reserve is empty.)
    let u: Unit | undefined, m = 0;
    do {
      const inf = board().units.find((x) => bare(x.key) === 'corps:inf' && x.state === 'ready');
      if (inf) act(`raise:order:1:-1:${inf.key}`);
      month(); u = unit('corps:arm'); m++;
    } while (m < 12 && !(u.needs.some((x) => x.k === 'men' && !x.ok) && board().wishes![0]?.order === -1 && u.needs.every((x) => x.ok || x.k === 'men' || x.k === 'money')));
    const w = u.wish!, soon = Number(/ (\d+) turns? sooner if you call up more men\.$/.exec(w.under)?.[1] ?? 0);
    expect(w.rows.some((r) => r.k === 'men' && r.text === 'Men come of age')).toBe(true);
    expect(soon).toBeGreaterThan(0);
    const call = u.needs.find((x) => x.k === 'men')!;
    expect(call.act).not.toBe('');
    act(call.act); // (the first press says what it costs)
    expect(act(call.act).ok).toBe(true);
    expect(unit('corps:arm').away).toBe(w.turns - soon);
  }, 120_000);
});

describe('after the playtest of 25 December 2026', () => {
  interface Listed { k: string; t: string; tip: string; sort?: string }
  const todo = (): Listed[] => (TC().view() as { todo: Listed[] }).todo;
  const row = (re: RegExp): Listed | undefined => todo().find((r) => re.test(r.t));
  const amount = (s: string): number => Number(/^([\d,]+)/.exec(s)![1].replace(/,/g, ''));
  /** The war as it stands, with its wishes changed by hand. */
  const changed = (nat: string, by: (list: Wish[], turn: number) => void): void => { const s = JSON.parse(text()) as { turn: number; wishes: Record<string, Wish[]> }; by(s.wishes[nat], s.turn); TC().load(JSON.stringify(s)); TC().r2Ship(WITH); };
  const news = (): string[] => game().headlines.filter((n) => n.turn === game().turn).map((n) => n.text);

  it('what is free beside a unit asked for is still told of: nothing else on order, then money that lies idle', () => {
    start('GRE');
    expect(press('elite:heavy').ok).toBe(true);
    const seen = new Set<string>();
    for (let m = 0; m < 12 && !seen.has('MONEY LIES IDLE'); m++) {
      const g = game(), put = wishMoney(g, 'GRE'), free = board().money - Math.ceil(put * 100) - 1, r = row(/^NOTHING ELSE IS ON ORDER$|^MONEY LIES IDLE$/);
      expect(row(/^NOTHING IS ON ORDER$/)).toBeUndefined();
      if (r) {
        // (The second playtest: 1,273 free beside a unit asked for, and the cheapest corps took 1,470.)
        if (r.t !== 'MONEY LIES IDLE') expect(board().units.some((u) => /^corps:/.test(u.key) && u.state === 'ready' && u.cost <= free), r.tip).toBe(true);
        seen.add(r.t);
        expect(Math.abs(amount(r.tip) - free), r.tip).toBeLessThan(5);
        expect(r.tip.includes(' beside what your staff keeps for your heavy tanks'), r.tip).toBe(put > 0);
        // (A run of quiet months stops for it by its own sentence, and never says that nothing at all is on order.)
        expect(quietRowClass({ ...r, sort: 'new' }).id).toBe(r.t === 'MONEY LIES IDLE' ? 'money' : 'order-else');
        expect(quietRowSigns([{ ...r, sort: 'new' }], [], () => false)[0].why).not.toMatch(/Nothing is on order/);
      }
      month();
    }
    expect([...seen]).toEqual(['NOTHING ELSE IS ON ORDER', 'MONEY LIES IDLE']);
    // What the staff's building plan keeps in hand holds the money put by, whole.
    for (let m = 0; m < 12 && !wishMoney(game(), 'GRE'); m++) month();
    const g = game(), put = wishMoney(g, 'GRE'), kept = planKeeps(g, 'GRE');
    expect(put).toBeGreaterThan(0);
    delete g.wishes;
    expect(kept - planKeeps(g, 'GRE')).toBeCloseTo(put, 6);
  }, 120_000);

  it('tanks bought abroad that can no longer be had give way to tanks of his own, and the news says so', () => {
    start('GRE');
    for (const k of ['elite:heavy', 'abroad:arm']) expect(press(k).ok, k).toBe(true);
    let told = '';
    for (let m = 0; m < 8 && !told; m++) { month(); told = news().find((x) => /can no longer buy/.test(x)) ?? ''; expect(row(/CANNOT COME/)).toBeUndefined(); }
    expect(told).toMatch(/^Your staff can no longer buy [A-Z][a-z]+ tanks: it works toward an armoured corps of your own instead, here [A-Z][a-z]+ 19\d\d\.$/);
    expect(board().wishes!.map((w) => w.key)).toEqual(['elite:heavy', 'corps:arm']);
    let here = '';
    for (let m = 0; m < 12 && !here; m++) here = month().find((a) => /TANKS ARE HERE/.test(a.title))?.title ?? '';
    expect(here).toBe('YOUR TANKS ARE HERE');
  }, 120_000);

  it('a unit nothing brings any more is told of for a month, then gives its place up, also with BUILD in his staff\'s hands', () => {
    start('GRE');
    act('desk:build:staff');
    expect(press('corps:arm').ok).toBe(true);
    changed('GRE', (list) => list.push({ key: 'abroad:none', name: 'Italian tanks', since: 1, due: 9, steps: [] }));
    expect(row(/CANNOT COME/)).toBeUndefined();
    month();
    const r = row(/CANNOT COME/)!;
    expect(r.t).toBe('YOUR ITALIAN TANKS CANNOT COME');
    expect(r.tip).toBe('Your country can no longer raise Italian tanks. If that is still so next month your staff gives them up, and you can ask for another unit in their place.');
    expect(quietRowClass({ ...r, sort: 'wish' }).id).toBe('wish');
    expect(wishesOf(game(), 'GRE')).toHaveLength(2);
    month();
    expect(news()).toContain('Your staff has given up Italian tanks: your country can no longer raise them.');
    expect(wishesOf(game(), 'GRE').map((w) => w.key)).toEqual(['corps:arm']);
    expect(row(/CANNOT COME/)).toBeUndefined();
  }, 60_000);

  it('a month that moves is told on the card and in the month\'s news, with its reason, and not on the list where nothing he can press would help', () => {
    start('GRE');
    act('desk:build:staff');
    for (const k of ['elite:heavy', 'para']) expect(press(k).ok, k).toBe(true);
    month();
    expect(unit('elite:heavy').wish!.under).toMatch(/^Your staff takes every step by itself\./);
    // (As if both had been promised far sooner than things now stand.)
    changed('GRE', (list) => { list[0].due -= LATE + 2; });
    expect(unit('elite:heavy').wish!.under).toMatch(/^Promised for [A-Z][a-z]+ 19\d\d, now [A-Z][a-z]+ 19\d\d: (the war is taking your men|your reserve of men is short|rifles are short|your factory is busy|your paratroopers come first|its research takes longer|the factory for it is not up yet|the money comes in more slowly)\./);
    month();
    // (The playtest of whole campaigns, 26 December 2026: the row took one of the list's five places in 101 months of 1,652.)
    const late = (): string[] => news().filter((x) => /promised for /.test(x));
    expect(late()).toEqual([expect.stringMatching(/^Your heavy tanks were promised for [A-Z][a-z]+ 19\d\d and now come in [A-Z][a-z]+ 19\d\d: [a-z ]+\.$/)]);
    expect(row(/LATER$/)).toBeUndefined();
    month();
    expect(late()).toEqual([]);
    changed('GRE', (list) => { for (const w of list) { w.due -= 2 * LATE; delete w.told; delete w.late; } });
    month();
    expect(row(/LATER$/)).toBeUndefined();
    expect(late()).toHaveLength(1);
    expect(late()[0]).toMatch(/^Two units come later than promised.*: heavy tanks in [A-Z][a-z]+ 19\d\d \(promised for .+\) and paratroopers in /);
  }, 60_000);

  it('units short of men share a row, which stops a run of quiet months once and goes to the standing jobs after three', () => {
    start('GRE');
    for (const k of ['elite', 'corps:art']) expect(press(k).ok, k).toBe(true);
    const spent = (): void => { const s = JSON.parse(text()); s.flags['mp:GRE'] = 0; s.nations.GRE.pp = 5; TC().load(JSON.stringify(s)); TC().r2Ship(WITH); };
    const news: (number | undefined)[] = [], shown: string[] = [];
    for (let m = 0; m < 6; m++) {
      spent(); month();
      news.push((JSON.parse(text()) as { flags: { todoStood: Record<string, number> } }).flags.todoStood['wishmen:new']);
      shown.push(todo().map((r) => r.t).find((t) => /^2 UNITS/.test(t)) ?? '');
      const r = row(/WAIT FOR MEN$/), later = row(/LATER$/);
      // (More men would bring them sooner: that is his to press, so it stands on the list and stops a run of quiet months.)
      if (later) { expect(later.tip).toMatch(/ If you call up more of your people, they come sooner\.$/); expect(quietRowSigns([{ ...later, sort: 'wish' }], [], () => false)[0].key).toBe('list'); }
      if (r) expect(r.tip).toBe('Your staff has done what it can for your Evzones and artillery: they take 30,000 men and 15,000 men, and you have 1,900. If you call up more of your people, they come sooner. That is yours to decide.');
    }
    // (The month a delay is found it says so in the same place, and the count goes on.)
    expect(shown).toEqual(['2 UNITS COME LATER', '2 UNITS WAIT FOR MEN', '2 UNITS WAIT FOR MEN', '2 UNITS COME LATER', '', '']);
    expect(news).toEqual([1, undefined, undefined, undefined, undefined, undefined]);
    expect(row(/CHORES WAIT$|STANDING JOBS$/)!.tip).toContain('2 units you asked for wait for men');
    expect(quietRowClass({ k: 'arsenal', t: '2 UNITS WAIT FOR MEN', tip: '', sort: 'wish' }).id).toBe('wish');
    expect(quietRowClass({ k: 'arsenal', t: '2 UNITS WAIT FOR MEN', tip: '', sort: 'wish-old' }).id).toBe('wish-old');
  }, 60_000);

  it('a day that moves every month is not told of every month, and one back in time is forgotten', () => {
    const g = { turn: 10 } as Game, w: Wish = { key: 'para', name: 'Paratroopers', since: 8, due: 20, steps: [] }, told: number[] = [];
    for (let t = 10; t < 20; t++) { g.turn = t; noteLate(g, w, 20 + 4 * (t - 9)); if (w.late === t) told.push(t); }
    expect(told).toEqual([10, 13, 16, 19]);
    noteLate(g, w, 20);
    expect([w.told, w.late]).toEqual([undefined, undefined]);
    g.turn = 20; noteLate(g, w, 22);
    expect(w.late).toBeUndefined();
    noteLate(g, w, 23);
    expect([w.told, w.late]).toEqual([23, 20]);
    // (The second playtest: a battleship 22 turns away was told of for three turns' delay, and was back in time a month after. A long road is late from a sixth of it on.)
    const far: Wish = { key: 'ship:bb', name: 'Battleships', since: 1, due: 25, steps: [] };
    noteLate(g, far, 28); expect(far.late).toBeUndefined();
    noteLate(g, far, 29); expect([far.told, far.late]).toEqual([29, 20]);
  });

  it('the card says the price in divisions of infantry too', () => {
    start('GRE');
    const inf = board().units.find((u) => bare(u.key) === 'corps:inf') as Unit & { size: string }, w = unit('elite:heavy').wish!, m = /: ([\d,]+) in all, the price of about ([\d,]+) infantry divisions\.$/.exec(w.under)!;
    expect(m).not.toBeNull();
    expect(Number(m[2].replace(/,/g, ''))).toBe(Math.round(Number(m[1].replace(/,/g, '')) / (inf.cost / Number(/^\d+/.exec(inf.size)![0]))));
  }, 60_000);

  it('a building he orders in a town says what it puts off', () => {
    start('GRE');
    press('corps:arm');
    let said = false, quiet = false;
    for (let m = 0; m < 4; m++) {
      for (let q = 0; q < 4; q++) {
        const best = (TC().homeFront() as { towns: { best?: { ok: boolean; act: string } }[] }).towns.find((t) => t.best?.ok)?.best, w = board().wishes![0];
        if (!best || w.order >= 0) break;
        const note = act(best.act).note, late = board().wishes![0].turns - w.turns;
        if (late > 0) { said = true; expect(note).toMatch(new RegExp(` Your tanks come ${late === 1 ? 'a turn' : `${late} turns`} later for it: [A-Z][a-z]+ 19\\d\\d\\.$`)); } else { quiet = true; expect(note).not.toMatch(/later for it/); }
      }
      month();
    }
    expect(quiet).toBe(true);
    expect(said).toBe(true);
  }, 120_000);
});

// What is spoken for, in the war's own money (a hundredth of what the screens show) and in divisions' worth of men.
describe('who goes first (the second playtest of 25 December 2026)', () => {
  let g: Game;
  beforeEach(() => { start('GRE'); g = game(); });
  const aim = (name: string, cost: number, men: number, road: Partial<Aim['road']> = {}, more: Partial<Aim> = {}): Aim => ({ name, cost, men, turns: 2, where: '', road: { tech: [], works: null, line: 0, men: 0, arms: 0, stuck: false, called: 100, lines: [], ...road }, ...more });
  const reckon = (aims: Aim[], money: number, gain: number, pool: Pool | null = null): Plan => plan(g, 'GRE', aims, money, gain, pool);

  it('a unit asked for later goes out at once when the one before it keeps its day', () => {
    // Greece, March 1940: heavy tanks at 8,800 whose research takes seven turns, 3,719 in hand, 1,315 a turn, artillery at 3,040.
    const both = reckon([aim('Heavy tanks', 88, 2, { arms: 7 }), aim('Artillery', 30.4, 1)], 37.19, 13.15);
    expect(both.at).toEqual([7, 0]);
    expect(both.gives).toEqual([]);
    // Yugoslavia the month after: at 1,143 a turn it would come two turns later, so the artillery waits its turn.
    const less = reckon([aim('Heavy tanks', 88, 2, { arms: 6 }), aim('Artillery', 30.4, 1)], 36.74, 11.43);
    expect(less.at[0]).toBe(6);
    expect(less.at[1]).toBeGreaterThan(6);
    expect(less.free.money).toBeLessThan(30.4);
  });

  it('one that has everything today goes before one that waits for men, and says how much later that one comes', () => {
    const heavy = aim('Heavy tanks', 88, 2, {}, { day: 9, gives: 2 }), tanks = aim('Tanks', 30.4, 1);
    // Finland, August 1940: 19,000 men, 1,400 more a month, and armies short of 31,000 that draw 4,500 a month at the most.
    const pool: Pool = { have: 1.27, month: 0.093, short: 2.07, rate: 0.3 }, alone = reckon([heavy], 200, 10, pool).at[0], p = reckon([heavy, tanks], 200, 10, pool);
    expect(alone).toBeGreaterThan(24);
    expect(p.order).toEqual([1, 0]);
    expect(p.at[1]).toBe(0);
    expect(p.gives).toEqual([{ ahead: 1, behind: 0, turns: p.at[0] - alone, men: true }]);
    // Never by more than half of what that one still waits.
    expect(p.at[0] - alone).toBeLessThanOrEqual(alone / 2);
    expect(reckon([heavy, { ...tanks, men: 1.6 }], 200, 10, { have: 1.7, month: 0.093, short: 0, rate: 0 }).order).toEqual([0, 1]);
  });

  it('counts what the armies\' replacements take of the treasury, and a store of rifles once for all of them', () => {
    // Japan, September 1939: 29 a month come in, five of them go to the divisions in China.
    const guns = aim('Artillery', 33, 1), pool: Pool = { have: 9, month: 1, short: 20, rate: 1.25 };
    expect(reckon([guns, guns], 17, 29, pool).at).toEqual([1, 2]);
    expect(reckon([guns, guns], 17, 29, { ...pool, paid: 4 }).at).toEqual([1, 3]);
    // China: a division's rifles come in every two and a half months.
    const foot = aim('Infantry', 0, 1, {}, { rifles: 1 }), planes = aim('Fighters', 12, 0), store: Pool = { have: 9, month: 1, short: 0, rate: 0, rifles: { have: 0.4, month: 0.4 } };
    expect(reckon([foot, foot, planes], 20, 19, store).at).toEqual([2, 4, 0]);
    expect(reckon([foot], 20, 19, { ...store, rifles: { have: 0.4, month: 0 } }).roads[0].ready).toBe(100);
  });

  it('it does not where that one comes soon, nor where the later one could not go out today', () => {
    const heavy = aim('Heavy tanks', 88, 2, {}, { day: 4, gives: 2 }), tanks = aim('Tanks', 30.4, 1);
    const pool: Pool = { have: 1.7, month: 0.1, short: 0, rate: 0 };
    expect(reckon([heavy], 200, 10, pool).at).toEqual([3]);
    expect(reckon([heavy, tanks], 200, 10, pool).order).toEqual([0, 1]);
    const far: Pool = { have: 1, month: 1 / 12, short: 0, rate: 0 };
    expect(reckon([heavy, { ...tanks, first: 0, road: { ...tanks.road, arms: 1 } }], 200, 10, far).order).toEqual([0, 1]);
  });

  it('at war one that can go out within three turns goes before one that cannot, unless it takes its money or its place', () => {
    // Finland, February 1940: 15,000 men in hand and a turn short of artillery's price, heavy tanks eight turns of research away. In eight months the armies had those men, and neither unit came.
    const heavy = aim('Heavy tanks', 88, 2, { arms: 8 }, { day: 9, gives: 2 }), guns = aim('Artillery', 30.4, 1), pool: Pool = { have: 1.2, month: 0.12, short: 0, rate: 0 };
    expect(reckon([heavy, guns], 25, 14, pool).at[0]).toBeLessThan(9);
    expect(reckon([heavy, guns], 25, 14, pool).order).toEqual([0, 1]); // (in peace the men are still there in autumn)
    g.nations.GRE.atWar = ['ITA'];
    const p = reckon([heavy, guns], 25, 14, pool);
    expect(p.order).toEqual([1, 0]);
    expect(p.at[1]).toBe(1);
    expect(p.gives).toEqual([{ ahead: 1, behind: 0, turns: p.at[0] - 8, men: false }]);
    // Not where it takes the first one's money, nor where that one is as near, nor where it is as far itself.
    expect(reckon([heavy, guns], 25, 9, pool).order).toEqual([0, 1]);
    expect(reckon([{ ...heavy, road: { ...heavy.road, arms: 3 } }, guns], 100, 14, { ...pool, have: 2.1 }).order).toEqual([0, 1]);
    expect(reckon([heavy, { ...guns, road: { ...guns.road, arms: 4 } }], 25, 14, pool).order).toEqual([0, 1]);
  });

  it('men who are there today and gone before the research is through are what it waits for', () => {
    // Finland, May 1940: 31,000 men, armies short of 20,000, and five turns of research to go.
    const p = reckon([aim('Heavy tanks', 88, 2, { arms: 5 })], 200, 10, { have: 2.07, month: 0.093, short: 1.33, rate: 0.3 });
    expect(p.at[0]).toBeGreaterThan(8);
    expect(p.men[0]).toBe(p.at[0]);
    expect(p.roads[0].legs.filter((x) => x.k !== 'build').sort((a, b) => b.to - a.to)[0].k).toBe('men');
    expect(reckon([aim('Heavy tanks', 88, 2, { arms: 5 })], 200, 10, { have: 2.07, month: 0.093, short: 0, rate: 0 }).men).toEqual([0]);
  });

  it('the card says beforehand which unit it goes before, and the press says the same', () => {
    start('GRE');
    press('elite:heavy');
    const s = JSON.parse(text());
    s.nations.GRE.atWar.push('ITA'); s.nations.ITA.atWar.push('GRE'); s.flags['mp:GRE'] = 1.2; s.nations.GRE.pp = 28;
    TC().load(JSON.stringify(s)); TC().r2Ship(WITH);
    const w = unit('corps:art').wish!;
    expect(w.turns).toBeLessThanOrEqual(LATE);
    const m = / It goes before your heavy tanks, which come (a turn|\d+ turns) later for it\.$/.exec(w.under)!;
    expect(m, w.under).not.toBeNull();
    expect(act(w.act).note).toMatch(new RegExp(` Your heavy tanks come ${m[1]} later for it: [A-Z][a-z]+ 19\\d\\d\\.$`));
    expect(unit('elite:heavy').wish!.under).toMatch(/, now [A-Z][a-z]+ 19\d\d: your artillery comes first\./);
  }, 60_000);

  it('at war the whole price lies ready while the men are three turns away, and none for men that never come', () => {
    // Japan, September 1943: all but 80 of the heavy tanks' 8,800 in hand, and the staff kept 1,271 of it.
    const card = { key: 'elite:heavy', name: 'Heavy tanks', state: 'poor', cost: 88, men: 2, turns: 3, city: -1, needs: [], road: { tech: [], works: null, line: 0, men: 0, arms: 0, stuck: false, called: 100, lines: [] } } as unknown as BoardUnit;
    const hands = { board: () => ({ units: [card], cities: [], road: '' }), gain: () => 13, research: () => false, works: () => null, order: () => null, words: () => 'heavy tanks', instead: () => null } as unknown as WishHands;
    const kept = (war: string[], men: (month: number) => number): number => {
      const now = loadGame(text())! as Game;
      setWish(now, true); now.nations.GRE.atWar = war; now.nations.GRE.pp = 87.2;
      now.flags['mp:GRE'] = men(menPool(now, 'GRE')!.month);
      now.wishes = { GRE: [{ key: 'elite:heavy', name: 'Heavy tanks', since: 1, due: 9, steps: [] }] };
      wishStep(now, 'GRE', hands);
      if (war.length === 0) expect(wishMen(now, 'GRE')).toBeGreaterThan(1.5); // (nor does anything else take the men that are there)
      return wishMoney(now, 'GRE');
    };
    expect(kept(['ITA'], (m) => 2 - 2.5 * m)).toBeCloseTo(88, 6);
    expect(kept([], (m) => 2 - 2.5 * m)).toBeLessThan(75); // (in peace they come as they were reckoned)
    expect(kept(['ITA'], () => 0)).toBe(0); // (more than a year away: the money buys something else, and is there again before they are)
  });

  it('in a whole war: heavy tanks come on the day promised, and artillery asked for after them long before', () => {
    start('YUG');
    const { promised, came } = bring(['elite:heavy', 'corps:art'], 18);
    expect(came).toEqual(promised);
    expect(promised[1]).toBeLessThan(promised[0] / 2);
  }, 120_000);
});

describe('the words', () => {
  it('buys tanks from abroad without an article, and calls a unit whose card is gone by its own name', () => {
    start('GRE');
    expect(unitWords(game(), 'GRE', 'abroad:arm')).toMatch(/^tanks from [A-Z]/);
    press('corps:arm');
    const s = JSON.parse(text()) as { wishes: Record<string, Wish[]> };
    s.wishes.GRE.push({ key: 'abroad:none', name: 'Italian tanks', since: 1, due: 9, steps: [] });
    TC().load(JSON.stringify(s)); TC().r2Ship(WITH);
    expect(act('raise:wish:abroad:none').note).toMatch(/^Your staff no longer works toward Italian tanks\./);
    expect([wholeName({ name: 'Motorised', own: false }), manyOf('Tanks from Italy'), manyOf('Motorised infantry')]).toEqual(['Motorised infantry', true, false]);
  });

  it('names a corps of his own whole, and speaks of each as one would', () => {
    const own = (name: string) => wholeName({ name, own: true });
    expect(['Colonial', 'Heavy tanks', 'Marines', 'Guards', 'Cavalry', 'Evzones', 'Ardennes rifles', 'Rapid'].map(own)).toEqual(['Colonial corps', 'Heavy tanks', 'Marines', 'Guards', 'Cavalry', 'Evzones', 'Ardennes rifles', 'Rapid corps']);
    expect(wholeName({ name: 'Cruiser', own: false })).toBe('Cruiser');
    expect(['Heavy tanks', 'Marines', 'Soviet tanks', 'Colonial corps', 'Battleship'].map(saidName)).toEqual(['heavy tanks', 'Marines', 'Soviet tanks', 'colonial corps', 'battleship']);
    expect(['Heavy tanks', 'Colonial corps', 'Marines', 'Battleship', 'Bombers'].map(manyOf)).toEqual([true, false, true, false, true]);
  });
});

describe('research teams that are busy with something else', () => {
  interface Node { id: string; name: string; state: string; months: number; left: number; branch: string; can: boolean; why: string }
  const tree = (): { idle: number; nodes: Node[] } => TC().tech() as { idle: number; nodes: Node[] };
  const node = (id: string): Node => tree().nodes.find((x) => x.id === id)!;
  const put = (...ids: string[]): void => { for (const id of ids) expect((TC().techStart(id) as { ok: boolean }).ok, id).toBe(true); };
  const work = (nat: string): string[] => game().nations[nat].tech!.work.filter((w) => !w.spy).map((w) => `${w.id} ${w.left}`).sort();
  /** The same war with so many months left of a team's work. */
  const with_ = (nat: string, left: Record<string, number>): void => { const g = game(); for (const w of g.nations[nat].tech!.work) w.left = left[w.id] ?? w.left; TC().load(saveGame(g)); };

  it('one leaves its work for the unit, the card says which and until when, and what it learned is kept', () => {
    start('GER');
    const free = unit('elite').wish!.turns;
    put('escorts', 'heavybombers');
    for (let i = 0; i < 3; i++) month();
    const long = node('escorts').left, c = unit('elite').wish!;
    expect([long, c.turns]).toEqual([25, free]);
    expect(c.under).toContain(' A research team leaves Long-range fighters until October 1940 for them, and nothing it has learned is lost.');
    const p = press('elite');
    expect(p.note).toContain('A team leaves Long-range fighters until October 1940 and begins Medium tanks, ready June 1940.');
    expect(node('mediums').state).toBe('work');
    expect(node('escorts')).toMatchObject({ state: 'ready', months: long, can: false, why: 'Its team was needed for a unit you asked for. The 3 months of work on it are kept, and a team goes back to it when one is free.' });
    expect(unit('elite').wish!.under).toContain('Your staff takes every step by itself. Work on Long-range fighters waits until October 1940.');
    // (One team was enough: the other stays where it is.)
    expect(node('heavybombers').state).toBe('work');
  }, 60_000);

  it('the unit comes on the day promised, and the team is back at its work as soon as the unit needs it no more', () => {
    start('ROM');
    const free = unit('corps:arm').wish!.turns;
    put('winterkit');
    let back = -1, news = '';
    const r = bring(['corps:arm'], 12, (m) => { if (back < 0 && node('winterkit').state === 'work') { back = m; news = game().headlines.filter((h) => h.turn === game().turn && h.nat === 'ROM').map((h) => h.text).join(' '); expect(node('winterkit').left).toBe(28); } });
    expect(r.promised).toEqual([free]);
    expect(r.came).toEqual(r.promised);
    expect(back).toBe(3);
    expect(news).toMatch(/Research complete: Tank arm\./);
    expect(news).toMatch(/A research team is back at work on Winter equipment, ready [A-Z][a-z]+ 1942\./);
    expect(news).not.toMatch(/A research team is free for new work/);
    expect(game().nations.ROM.tech!.aside).toBeUndefined();
  }, 120_000);

  it('none leaves work that is through next month, nor work another unit he asked for needs', () => {
    start('GER');
    put('escorts', 'heavybombers');
    const terms = (left: Record<string, number>): string => { with_('GER', left); return unit('elite').wish!.under; };
    // (A team is free next month: the unit would gain one turn, and that is not worth it.)
    expect(terms({ escorts: 1, heavybombers: 28 })).not.toMatch(/research team leaves/);
    expect(terms({ escorts: 1, heavybombers: 1 })).not.toMatch(/research team leaves/);
    expect(terms({ escorts: 2, heavybombers: 28 })).toMatch(/A research team leaves Four-engined bombers until /);
    start('ROM');
    press('corps:arm');
    expect(work('ROM')).toEqual(['tanks 3']);
    expect(unit('para').wish!.under).not.toMatch(/research team leaves/);
    expect(act(unit('para').wish!.act).ok).toBe(true);
    expect(work('ROM')).toEqual(['tanks 3']);
  }, 60_000);

  it('none leaves its work for a unit that waits longer for something else', () => {
    start('GER');
    put('escorts', 'heavybombers');
    const g = game();
    const aim = (tech: string[], cost: number): Aim => ({ name: 'Heavy tanks', cost, men: 0, turns: 2, city: -1, where: '', road: { tech, works: null, line: 0, men: 0, called: 0, arms: 0, stuck: false, lines: [] } });
    const near = plan(g, 'GER', [aim(['mediums', 'heavies'], 100)], 0, 10, null), far = plan(g, 'GER', [aim(['mediums', 'heavies'], 1000)], 0, 10, null);
    expect(near.lent.map((x) => [x.tech, x.t])).toEqual([['mediums', 0]]);
    expect([near.at[0], far.at[0], far.lent]).toEqual([10, 100, []]);
    const slow = plan(g, 'GER', [aim(['mediums', 'heavies'], 380)], 0, 10, null);
    expect([slow.at[0], slow.lent]).toEqual([38, []]);
  }, 60_000);

  it('pressed and thought better of in the same month, the teams are as they were; a save halfway keeps what was put aside', () => {
    start('GER');
    put('escorts', 'heavybombers');
    month();
    const was = work('GER');
    press('elite');
    expect(work('GER')).not.toEqual(was);
    const g = game();
    expect(loadGame(saveGame(g))!.nations.GER.tech!.aside).toEqual([{ id: 'escorts', left: 27, of: 28 }]);
    press('elite');
    expect(work('GER')).toEqual(was);
    expect(game().nations.GER.tech!.aside).toBeUndefined();
  }, 60_000);

  it('switched off meanwhile, the team still goes back, and the staff\'s own research desk begins nothing from the start again', () => {
    start('ROM');
    put('antitank');
    month();
    press('corps:arm');
    expect(work('ROM')).toEqual(['tanks 3']);
    act('desk:research:staff'); act('wishrule:off');
    for (let i = 0; i < 3; i++) month();
    expect(work('ROM')).toEqual(['antitank 4']);
  }, 120_000);
});

describe('the switch', () => {
  it('nobody\'s war is the same save with it and without, and the press refuses there', () => {
    const saves = [WITH, WITHOUT].map((ship) => { start(null, ship); for (let i = 0; i < 2; i++) month(); act('wishrule:on'); return text(); });
    expect(saves[0]).toBe(saves[1]);
    expect(saves[0]).not.toMatch(/wish/);
  }, 120_000);

  it('a player who presses nothing has the same war but for its own flag', () => {
    const [on, off] = [WITH, WITHOUT].map((ship) => { start('ROM', ship); for (let i = 0; i < 3; i++) month(); return game(); });
    expect(Object.keys(on.flags).filter((k) => /wish/.test(k)).sort()).toEqual(['r2:wishrule', 'wish:on']);
    delete on.flags['wish:on']; delete on.flags['r2:wishrule'];
    expect(saveGame(on)).toBe(saveGame(off));
  }, 120_000);

  it('off, the screen holds nothing of it; taken off in a war, it forgets what was asked and what was begun goes on', () => {
    start('YUG', WITHOUT);
    const b = board();
    expect(b.wishes).toBeUndefined();
    expect(b.units.some((u) => 'wish' in u)).toBe(false);
    expect(act('raise:wish:corps:arm').ok).toBe(false);
    start('YUG');
    expect((TC().view() as { wish: boolean }).wish).toBe(true);
    press('corps:arm');
    const work = game().nations.YUG.tech!.work.length;
    expect(work).toBeGreaterThan(0);
    expect(act('wishrule:off').ok).toBe(true);
    const g = game();
    expect([g.wishes, g.flags['wish:on'], g.nations.YUG.tech!.work.length]).toEqual([undefined, undefined, work]);
    expect(board().wishes).toBeUndefined();
    expect(setWish(g, true)).toBe(true);
  }, 60_000);

  it('has its row on the ship list and on OPTIONS, and the game reads what the screen is given', () => {
    expect(cpp).toMatch(/\{ TEXT\("wish"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("wishrule"\), (true|false),/);
    const controller = src('Campaign/CampaignPlayerController.cpp'), session = src('Campaign/CampaignSession.cpp');
    expect(controller).toContain('Id == TEXT("wishrule") || ');
    expect(controller).toContain('Id == TEXT("wishrule") ? Now.bWish : ');
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("wishrule"), TEXT("armies") }');
    expect(session).toContain('Object->TryGetBoolField(TEXT("wish"), Out.bWish);');
    start('YUG');
    press('corps:arm');
    const b = board(), read = (from: string, to: string): string => session.slice(session.indexOf(from), session.indexOf(to, session.indexOf(from)));
    // (Every field of the road's card is read by its own name.)
    const card = read('void ReadRaiseWish(', '\n\t}\n');
    for (const k of Object.keys(b.units.find((u) => u.wish)!.wish!)) expect(card, k).toContain(`TEXT("${k}")`);
    const list = read('TryGetArrayField(TEXT("wishes")', 'return');
    for (const k of Object.keys(b.wishes![0])) expect(list, k).toContain(`TEXT("${k}")`);
  }, 60_000);
});
