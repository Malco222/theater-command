// VETERANS and RUSH on the BUILD screen (release 2, src/campaign/unitcards.ts, behind 'vetcadresrule' and 'rushrule').
// The testers of 26 December 2026: both stood on a town's TROOPS tab alone, so a player who orders his units on the BUILD
// screen never met them. They are rows of a unit's own list now, with the press under them.
//
// What is pinned here, through the doorway the 3D game uses:
// 1. A unit that can be ordered says which corps would lend it veterans, what it starts as and what that corps gives; one
//    press orders it, at the card's own size, price and turns, and no card offers it again until that corps can give again.
// 2. A unit that is forming can be had a turn sooner from its card, at the price the town's tab asks.
// 3. One his staff placed for him and that is rushed has come on its new day: it is told of, and no second one is ordered.
// 4. With either switch off its row is gone, and nothing else on the screen has changed.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import { CADRE } from '../src/campaign/unitcards';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => unknown>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
interface Need { k: string; ok: boolean; text: string; tail: string; fix: string; terms: string; act: string; can: boolean }
interface Unit { key: string; id: string; name: string; state: string; cost: number; turns: number; needs: Need[]; wish?: { act: string } }
interface Told { title: string; unit?: string }
const board = (): { money: number; units: Unit[] } => TC().raiseBoard(-1) as { money: number; units: Unit[] };
const unit = (key: string): Unit => board().units.find((u) => u.key.split('@')[0] === key)!;
const row = (key: string, what: 'vet' | 'rush'): Need | undefined => unit(key).needs.find((x) => x.act.startsWith(`raise:${what}:`));
const act = (a: string): { ok: boolean; note: string } => { const r = TC().act(a) as { ok: boolean; note: string }; return { ok: r.ok, note: r.note }; };
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;

const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

function start(nat: string, ship = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human: nat, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: 1, ship });
  TC().r2Ship(ship);
}
/** The treasury as the test needs it. */
const purse = (nat: string, pp: number, ship = SHIP): void => { const s = JSON.parse(text()); s.nations[nat].pp = pp; TC().load(JSON.stringify(s)); TC().r2Ship(ship); };

const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

describe('veterans for a new unit, from its card', () => {
  it('says who lends them and what they are worth, and one press orders it', () => {
    start('GER');
    const u = unit('corps:arm'), x = row('corps:arm', 'vet')!;
    expect(u.state).toBe('ready');
    expect(x).toMatchObject({ k: 'men', ok: true, can: true, fix: 'Build it round them', terms: `the same price, ${u.turns} turn${u.turns === 1 ? '' : 's'}` });
    const who = /^(.+) can lend it veterans$/.exec(x.text)![1], before = game(), giver = before.corps.find((c) => c.nat === 'GER' && c.name === who)!, money = board().money;
    expect(x.tail).toMatch(new RegExp(`^it starts [a-z]+, not [a-z]+, and ${who} is a tenth weaker$`));
    const r = act(x.act);
    expect(r).toMatchObject({ ok: true, note: expect.stringContaining(`round veterans of ${who}. Ready `) });
    const g = game(), b = g.nations.GER.queue.at(-1)!;
    expect(b).toMatchObject({ what: 'corps', kind: 'arm', vet: giver.id, eta: g.turn + u.turns, divs: u.key.includes('@') ? Number(u.key.split('@')[1]) : b.divs });
    expect(money - board().money).toBe(u.cost);
    expect(giver.str - g.corps.find((c) => c.id === giver.id)!.str).toBeCloseTo(CADRE.str, 6);
    // That corps gives again only after half a year: the next in line is offered, or nobody.
    for (const k of ['corps:inf', 'corps:arm', 'corps:mot']) expect(row(k, 'vet')?.text ?? '', k).not.toContain(`${who} can lend`);
  }, 60_000);

  // (The playtest that tries to break the game, the same night: "Far East rifle divisions is a tenth weaker", and the 7th
  // Armoured Brigade, whole at 0.35 of a division, went to 0.25 as "a tenth weaker".)
  it('names what a small unit gives, and speaks of divisions as many', () => {
    start('GER');
    const s = JSON.parse(text()), who = /^(.+) can lend it veterans$/.exec(row('corps:inf', 'vet')!.text)![1], c = s.corps.find((x: { nat: string; name: string }) => x.nat === 'GER' && x.name === who);
    c.name = 'Far East rifle divisions';
    TC().load(JSON.stringify(s)); TC().r2Ship(SHIP);
    expect(row('corps:inf', 'vet')!.tail).toMatch(/, and Far East rifle divisions are a tenth weaker$/);
    c.name = '7th Tank Brigade'; c.str = c.full = 0.35;
    TC().load(JSON.stringify(s)); TC().r2Ship(SHIP);
    expect(row('corps:inf', 'vet')!.tail).toMatch(/, and 7th Tank Brigade is 29% weaker$/);
  }, 60_000);

  it('stands on the arms that attack and hold, and only where it makes the unit better', () => {
    start('GER');
    expect(board().units.filter((u) => u.needs.some((x) => x.act.startsWith('raise:vet:'))).map((u) => u.key.split('@')[0]).every((k) => ['corps:inf', 'corps:mtn', 'corps:mot', 'corps:arm', 'corps:cav'].includes(k))).toBe(true);
    // A country with no seasoned corps is offered none.
    start('USA');
    expect(board().units.some((u) => u.needs.some((x) => x.act.startsWith('raise:vet:')))).toBe(false);
  }, 60_000);
});

describe('a unit that is forming, a turn sooner', () => {
  it('is rushed from its card at the price the town asks, once', () => {
    start('ITA');
    purse('ITA', 40000);
    expect(row('corps:arm', 'rush')).toBeUndefined();
    const u = unit('corps:arm');
    expect(u).toMatchObject({ state: 'ready', turns: 2 });
    expect(act(`raise:order:1:-1:${u.key}`).ok).toBe(true);
    const b = game().nations.ITA.queue.at(-1)!, x = row('corps:arm', 'rush')!, money = board().money;
    expect(x).toMatchObject({ k: 'men', ok: true, can: true, fix: 'Rush it', text: `${b.name} is forming`, act: `raise:rush:${b.id}` });
    const price = Number(/^a turn sooner for ([\d,]+)$/.exec(x.terms)![1].replace(/,/g, ''));
    expect(act(x.act)).toMatchObject({ ok: true, note: expect.stringMatching(new RegExp(`^${b.name} is rushed: ready `)) });
    expect(game().nations.ITA.queue.find((q) => q.id === b.id)!.eta).toBe(b.eta - 1);
    expect(money - board().money).toBe(price);
    expect(row('corps:arm', 'rush')).toBeUndefined();
    expect(act(x.act).ok).toBe(false);
  }, 60_000);

  it('one his staff placed comes on its new day, is told of, and is not ordered twice', () => {
    start('ITA');
    purse('ITA', 1);
    expect(unit('corps:arm').state).toBe('poor');
    expect(act(unit('corps:arm').wish!.act).ok).toBe(true);
    purse('ITA', 40000);
    const tanks = (): Game['nations'][string]['queue'] => game().nations.ITA.queue.filter((q) => q.what === 'corps' && q.kind === 'arm');
    let m = 0;
    while (!tanks().length && m++ < 3) TC().endMonth();
    const b = tanks()[0], had = game().corps.filter((c) => c.nat === 'ITA' && c.kind === 'arm' && !c.dead).length;
    expect(act(`raise:rush:${b.id}`).ok).toBe(true);
    const told = (TC().endMonth() as { announce?: Told[] }).announce ?? [];
    expect(told.some((a) => a.unit === 'arm')).toBe(true);
    expect(tanks()).toEqual([]);
    expect(game().corps.filter((c) => c.nat === 'ITA' && c.kind === 'arm' && !c.dead).length).toBeGreaterThanOrEqual(had);
    TC().endMonth();
    expect(tanks()).toEqual([]);
  }, 120_000);
});

describe('the switches', () => {
  it('off, the rows are gone and the rest of the screen is as it was', () => {
    const plain = (ship: string[]): string => { start('GER', ship); return JSON.stringify(board().units.map((u) => ({ ...u, needs: u.needs.filter((x) => !/^raise:(vet|rush):/.test(x.act)) }))); };
    const off = SHIP.filter((x) => x !== 'vetcadresrule' && x !== 'rushrule'), on = plain(SHIP);
    expect(plain(off)).toBe(on);
    expect(board().units.some((u) => u.needs.some((x) => /^raise:(vet|rush):/.test(x.act)))).toBe(false);
  }, 60_000);
});
