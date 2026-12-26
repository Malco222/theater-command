// Release 2: HOLD THIS LINE from the FORCES list, and the whole rear at one press.
//
// Brian, 16 December 2026, of the campaign: "very choppy, clunky". The plan he answered "yes to all" (its part 5, for
// the great powers): "'Hold this line' orders that last. Armies you've posted stay posted and stop asking for orders
// every month." The order itself is hold-order-r2's; it was one army's card at a time, and nothing listed who held.
// The Soviet Union opens with twenty-one armies that ask for orders and no enemy beside any of them.
//
// 1. The FORCES page (laid out by the rules) says which armies hold their line, lists those that still ask first, and
//    gives each army HOLD THIS LINE or TAKE THE ORDER BACK.
// 2. At its head HOLD THE REAR tells every army with no enemy next door to hold, at one press; armies beside the
//    enemy are left to him. TAKE BACK n HOLD ORDERS ends them all.
// 3. A new order is offered only where the game in hand offers it on the army's card (the 3D game sets
//    globalThis.TC_HOLD_ORDER from tc.UI.HoldOrder before the rules load); an order given can always be taken back.
// 4. It is the same order as the card's: the save after one press is the save after each army's own order.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { armyHolds, armyRound, atFront, heldArmies, holdArmy, holdRear, rearToPost, releaseHolds, roundCount, settleStands } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const others = (g: Game): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };
/** September 1939 on the wider world, the player up with his first month in front of him. */
const start = (nat: string): string => { const g = startOpen(createGame(7, nat)); others(g); beginHuman(g); return saveGame(g); };
const STARTS: Record<string, string> = {};
const game = (nat: string): Game => loadGame((STARTS[nat] ??= start(nat)))!;

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const world = globalThis as { TC_HOLD_ORDER?: unknown };
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { title: string; lines: string[]; buttons: Button[] }
interface Forces { note: string; top: Button[]; sections: { heading: string; rows: Row[] }[] }
const forces = (): Forces => TC.page('forces') as Forces;
const armies = (): Row[] => forces().sections.find((x) => x.heading === 'ARMIES')!.rows;
const round = (): { bright: number; quiet: number; all: number } => (TC.view() as { round: { bright: number; quiet: number; all: number } }).round;
const act = (a: string): { ok: boolean; note: string } => TC.act(a) as { ok: boolean; note: string };
const saved = (): Game => loadGame((TC.save() as { text: string }).text)!;
/** The orders to hold a saved war carries, and the marks of lines the enemy reached: none where nothing was ordered. */
const orders = (): string[] => Object.keys(saved().flags).filter((k) => k.startsWith('held:') || k.startsWith('woke:'));
/** Opens a start through the doorway and gives its save as the doorway keeps it, with the page and the picture read once. */
const opened = (nat: string): string => { TC.load((STARTS[nat] ??= start(nat))); forces(); TC.view(); return (TC.save() as { text: string }).text; };
afterEach(() => { delete world.TC_HOLD_ORDER; });

describe('the rule: the rear at one press', () => {
  it('names every army with no enemy next door that could be told to hold, and none at the front', () => {
    const g = game('GER');
    const rear = rearToPost(g);
    expect(rear.length).toBe(9);
    expect(rear.every((reg) => !atFront(g, reg) && armyHolds(g, reg) === 'none')).toBe(true);
    // (everything in the round that is not at the front: the same nine)
    expect([...rear].sort((a, b) => a - b)).toEqual(armyRound(g).filter((a) => !a.front).map((a) => a.reg).sort((a, b) => a - b));
  });

  it('one press posts them all, and the round is the front alone', () => {
    const g = game('GER');
    expect(roundCount(g)).toMatchObject({ bright: 11, quiet: 9 });
    const posted = holdRear(g);
    expect(posted.length).toBe(9);
    expect(posted.every((reg) => armyHolds(g, reg) === 'all')).toBe(true);
    expect(roundCount(g)).toMatchObject({ bright: 11, quiet: 0 });
    expect(armyRound(g).every((a) => a.front)).toBe(true);
    expect(rearToPost(g)).toEqual([]);
    expect([...heldArmies(g)].sort((a, b) => a - b)).toEqual([...posted].sort((a, b) => a - b));
    // A second press does nothing.
    expect(holdRear(g)).toEqual([]);
  });

  it('is the orders given one army at a time: the same save', () => {
    const a = game('SOV'), b = game('SOV');
    const rear = rearToPost(a);
    expect(rear.length).toBe(21);
    holdRear(a);
    for (const reg of rear) expect(holdArmy(b, reg, true)).toBeGreaterThan(0);
    expect(saveGame(a)).toBe(saveGame(b));
    // And taking them all back leaves the war as it began.
    expect(releaseHolds(a).length).toBe(21);
    expect(saveGame(a)).toBe(STARTS.SOV);
    expect(heldArmies(a)).toEqual([]);
  });

  it('the orders last: next month the posted rear still asks for nothing', () => {
    const g = game('SOV');
    holdRear(g);
    endHuman(g);
    others(g);
    beginHuman(g);
    settleStands(g);
    const still = heldArmies(g).length;
    expect(still).toBeGreaterThan(0);
    // (whatever the month brought, an army that still holds is not in the round)
    const asking = new Set(armyRound(g).map((a) => a.reg));
    expect(heldArmies(g).filter((reg) => armyHolds(g, reg) === 'all' && asking.has(reg))).toEqual([]);
  }, 120000);

  it('answers nothing when it is not his month', () => {
    const g = game('GER');
    endHuman(g);
    expect(rearToPost(g)).toEqual([]);
    expect(holdRear(g)).toEqual([]);
  });
});

describe('the FORCES page, as the 3D game shows it', () => {
  it('offers HOLD THIS LINE on every army and HOLD THE REAR at its head', () => {
    world.TC_HOLD_ORDER = 1;
    TC.load(STARTS.SOV ??= start('SOV'));
    const page = forces();
    expect(page.note).toBe('21 of your armies can still move this month. They are listed first.');
    const top = page.top.find((b) => b.act === 'postrear')!;
    expect(top.label).toBe('HOLD THE REAR: 21 ARMIES');
    expect(top.tip).toBe('21 armies stand where no enemy is next door. One press tells them all to hold: they ask for no more orders, month after month, until you give one or an enemy comes next door. Armies beside the enemy are left to you.');
    expect(page.top.some((b) => b.act === 'postnone')).toBe(false);
    for (const row of armies()) expect(row.buttons.map((b) => b.label)).toEqual(['GO THERE', 'HOLD THIS LINE']);
    // (The page's note says that they can still move; a row says it only where some of its corps have used their month.)
    for (const row of armies()) expect(row.lines.join(' ')).not.toMatch(/\. \d+ corps can still move/);
  });

  it('one press: the notice says how many, nobody asks for orders, and every row says it holds', () => {
    world.TC_HOLD_ORDER = 1;
    const asOpened = opened('SOV');
    expect(round()).toMatchObject({ quiet: 21, all: 21 });
    expect(act('postrear')).toMatchObject({ ok: true, note: '21 armies in the rear hold their lines now. They ask for no more orders until you give one, or an enemy comes next door.' });
    expect(round()).toMatchObject({ bright: 0, quiet: 0, all: 0 });
    const page = forces();
    expect(page.note).toBe('No army is waiting for an order. 21 armies hold their lines and ask for no orders.');
    expect(page.top.filter((b) => b.act.startsWith('post')).map((b) => b.label)).toEqual(['TAKE BACK 21 HOLD ORDERS']);
    for (const row of armies()) {
      expect(row.lines[1]).toBe('It holds this line and asks for no orders until you give it one, or an enemy comes next door.');
      expect(row.buttons.map((b) => b.label)).toEqual(['GO THERE', 'TAKE THE ORDER BACK']);
    }
    expect(act('postrear')).toMatchObject({ ok: false, note: 'No army in the rear is waiting to be told.' });
    // It is kept with the saved game, as the card's order is.
    expect(heldArmies(saved()).length).toBe(21);
    expect(act('postnone')).toMatchObject({ ok: true, note: 'Every order to hold is taken back: 21 armies wait for your orders again.' });
    expect(round()).toMatchObject({ quiet: 21, all: 21 });
    // (taken back, the war is as it was opened: the order is book-keeping and nothing else)
    expect(orders()).toEqual([]);
    expect((TC.save() as { text: string }).text).toBe(asOpened);
    expect(act('postnone')).toMatchObject({ ok: false, note: 'No army has an order to hold.' });
  });

  it('the front is left to him, listed first; the armies that hold come after', () => {
    world.TC_HOLD_ORDER = 1;
    TC.load(STARTS.GER ??= start('GER'));
    expect(forces().top.find((b) => b.act === 'postrear')!.label).toBe('HOLD THE REAR: 9 ARMIES');
    expect(act('postrear').ok).toBe(true);
    // (Find 10 of the playtest of 24 December 2026: two of the eleven have nothing worth doing, and are not counted.)
    expect(round()).toMatchObject({ bright: 9, quiet: 0, all: 11 });
    const page = forces(), rows = armies();
    expect(page.note).toBe('11 of your armies can still move this month. They are listed first. 9 armies hold their lines and ask for no orders.');
    const holds = rows.map((r) => r.lines[1]?.startsWith('It holds this line'));
    expect(holds.filter(Boolean).length).toBe(9);
    expect(holds.indexOf(true)).toBe(11);
    expect(holds.slice(11).every(Boolean)).toBe(true);
  });

  it('one army from its own row: told to hold beside the enemy, and its order taken back', () => {
    world.TC_HOLD_ORDER = 1;
    const g = game('GER');
    const front = armyRound(g).find((a) => a.front)!;
    const asOpened = opened('GER');
    expect(act(`posthold:${front.reg}:1`)).toMatchObject({ ok: true, note: 'This army holds its line. It asks for no more orders until you give it one or take this back.' });
    const name = saved().regions[front.reg].name;
    const row = armies().find((r) => r.title.startsWith(name))!;
    expect(row.lines[1]).toBe('It holds this line and asks for no orders until you give it one.');
    expect(row.buttons.map((b) => b.act)).toEqual([`goto:army:${front.reg}`, `posthold:${front.reg}:0`]);
    expect(forces().note).toContain('One army holds its line and asks for no orders.');
    expect(forces().top.find((b) => b.act === 'postnone')!.label).toBe('TAKE BACK 1 HOLD ORDER');
    expect(act(`posthold:${front.reg}:1`)).toMatchObject({ ok: false, note: 'That army cannot be told to hold now.' });
    expect(act(`posthold:${front.reg}:0`)).toMatchObject({ ok: true, note: 'The order to hold is taken back: this army waits for orders again.' });
    expect(act(`posthold:${front.reg}:0`)).toMatchObject({ ok: false, note: 'That army has no order to hold.' });
    expect(act('posthold:99999:1').ok).toBe(false);
    expect((TC.save() as { text: string }).text).toBe(asOpened);
  });

  it('with the switch off the page offers no new order, and still takes one back', () => {
    const asOpened = opened('GER');
    const before = forces();
    expect(before.top.some((b) => b.act.startsWith('post'))).toBe(false);
    for (const row of armies()) expect(row.buttons.map((b) => b.label)).toEqual(['GO THERE']);
    expect(before.note).toBe('20 of your armies can still move this month. They are listed first.');
    expect(act('postrear')).toMatchObject({ ok: false });
    const g = game('GER');
    const rear = rearToPost(g)[0];
    expect(act(`posthold:${rear}:1`)).toMatchObject({ ok: false });
    expect((TC.save() as { text: string }).text).toBe(asOpened);
    // An order given while it was on (or in an older save) is shown, and can be taken back.
    holdArmy(g, rear, true);
    TC.load(saveGame(g));
    const row = armies().find((r) => r.lines[1]?.startsWith('It holds this line'))!;
    expect(row.buttons.map((b) => b.label)).toEqual(['GO THERE', 'TAKE THE ORDER BACK']);
    expect(forces().top.filter((b) => b.act.startsWith('post')).map((b) => b.label)).toEqual(['TAKE BACK 1 HOLD ORDER']);
    expect(act(`posthold:${rear}:0`).ok).toBe(true);
  });

  it('a country at peace posts its whole army and is asked nothing more', () => {
    world.TC_HOLD_ORDER = 1;
    TC.load(STARTS.SWE ??= start('SWE'));
    expect(forces().top.find((b) => b.act === 'postrear')!.label).toBe('HOLD THE REAR: 2 ARMIES');
    expect(act('postrear').note).toBe('2 armies in the rear hold their lines now. They ask for no more orders until you give one, or an enemy comes next door.');
    expect(round()).toMatchObject({ bright: 0, quiet: 0, all: 0 });
  });
});

describe('the 3D game tells the rules that the order is offered', () => {
  const session = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignSession.cpp', 'utf8');
  it('sets TC_HOLD_ORDER from the switch before the rules load, beside the BUILD door', () => {
    const at = session.indexOf('globalThis.TC_HOLD_ORDER = 1;');
    expect(at).toBeGreaterThan(session.indexOf('globalThis.TC_BUILD_DOOR = 1;'));
    expect(at).toBeLessThan(session.indexOf('Host->LoadScript(bReal ? RealRules'));
    const block = session.slice(session.lastIndexOf('// ---- (release 2, tc.UI.HoldOrder) The FORCES page', at), at);
    expect(block).toContain('FindConsoleVariable(TEXT("tc.UI.HoldOrder"))');
    expect(block).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterHoldOrder"))');
    // (the Mac's -Wshadow -Werror: the local's name is no member's and no other local's)
    expect(session.match(/\bHoldLine\b/g)!.length).toBe(3);
  });
  it('the page buttons need no screen code: every act that is not goto: or open: goes to the rules', () => {
    const pc = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', 'utf8');
    const press = pc.slice(pc.indexOf('void ACampaignPlayerController::PressPage(const FString& Action)'));
    expect(press.indexOf('Session->Act(Action, PageRegion(Page.Id), Note, &Sorties, &Next, &Extras)')).toBeGreaterThan(0);
  });
});
