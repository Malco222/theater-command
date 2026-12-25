// HOLD WHERE NOTHING IS WORTH DOING, and the count of the armies that wait (src/campaign/openground.ts, round.ts; the
// campaign playtest of 24 December 2026, find 10): most of the armies the game said were waiting had no attack of 40% or
// better and no open ground beside them. One press tells those to hold their line; each waits for orders again by itself
// once that has changed; and the count on the map is of the armies with something worth doing.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { atWar, capture, computeSupply, removeCorps } from '../src/campaign/game';
import { armyHolds, armyRound, atFront, heldArmies, holdArmy, roundCount, settleStands } from '../src/campaign/round';
import { frontNow, lulled, lullsBack, settleLulls } from '../src/campaign/openground';
import { reservesOf } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string; offer?: boolean }
interface Did { ok: boolean; note: string; view: { todo: Todo[]; round: { bright: number; quiet: number } } }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): Did => TC().act(what, -1) as Did;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });
/** The Soviet Union, December 1941, as the 3D game opens the saved war: fourteen armies on the front. */
function open(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-sov-dec1941.save.json'));
  TC().r2Ship(SHIP);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
const at = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
const name = (g: Game, id: number): string => g.regions[id].name;
const clear = (g: Game, where: string): void => { const r = at(g, where); for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c); };
const waits = (g: Game, where: string): boolean => armyRound(g).some((a) => a.reg === at(g, where).id);
const worthAt = (g: Game, where: string) => frontNow(g).armies.find((a) => a.reg === at(g, where).id)?.worth;

describe('one press for the armies with nothing worth doing', () => {
  it('tells them to hold, leaves the others waiting, and says what it did', () => {
    let g = open();
    // (December 1941: Kharkov's army faces better odds against it than 40%; the others have an attack, open ground or danger.)
    expect(frontNow(g).idle.map((r) => g.regions[r].name)).toEqual(['Kharkov']);
    const b = page().top.find((x) => x.act === 'postidle')!;
    expect(b.label).toBe('HOLD 1 ARMY WITH NOTHING TO DO');
    expect(b.tip).toContain('no attack of 40% or better');
    expect(b.tip).toContain('until an attack from there looks fair, ground beside it lies open, an enemy army comes close or the front has moved on');
    // The same button stands beside HOLD THE REAR on YOUR FORCES.
    const top = (TC().page('forces') as Page).top.map((x) => x.act);
    expect(top.indexOf('postidle')).toBe(top.indexOf('postrear') + 1);
    const before = armyRound(g).length;
    expect(act('postidle')).toMatchObject({ ok: true, note: 'One army holds its line now and asks for no more orders. It comes back by itself when an attack from there looks fair, ground beside it lies open, an enemy army comes close or the front has moved on.' });
    g = game();
    expect(armyHolds(g, at(g, 'Kharkov').id)).toBe('all');
    expect(armyRound(g).length).toBe(before - 1);
    expect(lulled(g)).toEqual([at(g, 'Kharkov').id]);
    expect(page().top.some((x) => x.act === 'postidle')).toBe(false);
    expect((TC().page('forces') as Page).sections.flatMap((x) => x.rows).find((r) => r.title.startsWith('Kharkov'))!.lines).toContain('It holds this line until an attack from here looks fair, ground beside it lies open, an enemy army comes close or the front has moved on.');
    expect(act('postidle').ok).toBe(false);
  }, 60000);

  it('waits again as a month opens when ground beside it lies open, an attack looks fair or it is outweighed, and not before', () => {
    open(); act('postidle');
    const held = (TC().save() as { text: string }).text;
    const next = (change: (g: Game) => void): Game => { const g = loadGame(held)!; g.turn++; change(g); computeSupply(g); settleStands(g); return g; };
    // Nothing has changed: it holds on, month after month.
    let g = next(() => {});
    const kharkov = at(g, 'Kharkov').id;
    expect(settleLulls(g)).toEqual([]);
    expect(waits(g, 'Kharkov')).toBe(false);
    // The Germans leave Sumy: the ground beside it lies open.
    g = next((x) => clear(x, 'Sumy'));
    expect(settleLulls(g)).toEqual([kharkov]);
    expect(waits(g, 'Kharkov')).toBe(true);
    expect(lullsBack(g)).toEqual([kharkov]);
    expect(lulled(g)).toEqual([]);
    // They stand there, worn down to a shadow: an attack looks fair.
    g = next((x) => { for (const c of at(x, 'Sumy').units) { c.str = 0.15; c.org = 0.1; } });
    expect(settleLulls(g)).toEqual([kharkov]);
    expect(worthAt(g, 'Kharkov')?.what).toBe('attack');
    // His own army there is worn down: it is in danger.
    g = next((x) => { for (const c of at(x, 'Kharkov').units) c.str = 0.1; });
    expect(settleLulls(g)).toEqual([kharkov]);
    expect(worthAt(g, 'Kharkov')?.what).toBe('danger');
  }, 60000);

  // (The playtest of round five, find 1: Lwow fell, the front moved on, and in February 17 German corps still held their
  // lines with no enemy beside them, asleep and in no count of those that wait.)
  it('ends without a word where the front has moved on, and the army counts among those in the rear', () => {
    open(); act('postidle');
    const g = loadGame((TC().save() as { text: string }).text)!, kharkov = at(g, 'Kharkov'), corps = kharkov.units.filter((c) => !c.dead && c.nat === 'SOV');
    for (const j of kharkov.nb) for (const c of [...g.regions[j].units, ...(g.regions[j].garr ?? [])]) if (c.nat !== 'SOV') removeCorps(g, c);
    for (const j of kharkov.nb) if (atWar(g, 'SOV', g.regions[j].ctrl)) capture(g, g.regions[j], 'SOV');
    g.turn++; computeSupply(g); settleStands(g);
    expect(atFront(g, kharkov.id)).toBe(false);
    expect(settleLulls(g)).toEqual([]);
    expect(lulled(g)).toEqual([]);
    expect(lullsBack(g)).toEqual([]);
    expect(armyHolds(g, kharkov.id)).toBe('none');
    const now = reservesOf(g)!;
    for (const c of corps) expect(now.waiting.includes(c) || now.stays.some((x) => x.corps.includes(c) && x.why !== 'held')).toBe(true);
  }, 60000);

  it('is asked by the bridge as the month opens, and an army he told to hold by hand is left as he told it', () => {
    open(); act('postidle');
    const g = game(), kharkov = at(g, 'Kharkov').id, kiev = at(g, 'Tula').id;
    holdArmy(g, kiev, true); // (by hand, with a fair attack beside it)
    const [first, ...rest] = at(g, 'Kharkov').units;
    for (const c of rest) removeCorps(g, c);
    first.str = 0.3;
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    TC().endMonth();
    const after = game(), army = after.corps.find((c) => c.id === first.id);
    if (army && !army.dead && army.reg === kharkov) { expect(lulled(after)).toEqual([]); expect(Object.keys(after.flags)).toContain(`back:${first.id}`); }
    else expect(after.flags[`lull:${first.id}`]).toBeUndefined();
    if (at(after, 'Tula').units.some((c) => after.flags[`held:${c.id}`] !== undefined)) expect(heldArmies(after)).toContain(kiev);
  }, 90000);
});

// (The campaign playtest of 25 December 2026: with four desks of the staff at work, HOLD is the chore left over, in 19 of
// China's 24 months and 17 of the Soviet Union's. SEND THEM UP had its own EVERY MONTH, HOLD had none.)
describe('the same order given once, for every month', () => {
  interface Row { title: string; lines: string[]; buttons: Button[] }
  const row = (): Row | undefined => (page().sections.find((x) => x.heading === 'EVERY MONTH')?.rows as Row[]).find((r) => r.buttons[0].act.startsWith('moves:hold:'));
  const noted = (): string => (TC().page('moves') as { note: string }).note;

  it('stands under EVERY MONTH beside the one for the rear, holds those that have nothing to do now, and can be taken back', () => {
    const was = open(), kharkov = at(was, 'Kharkov').id;
    expect([row()!.title, row()!.buttons[0].label]).toEqual(['Armies at the front with nothing to do wait for your order', 'HOLD THEM EVERY MONTH']);
    expect(noted()).not.toContain('hold by themselves');
    const did = act('moves:hold:1');
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^From now on armies at the front with nothing to do hold their lines as each month opens\. One army holds its line now /);
    expect(lulled(game())).toEqual([kharkov]);
    expect([row()!.title, row()!.buttons[0].label]).toEqual(['Armies at the front with nothing to do hold their lines by themselves', 'STOP HOLDING THEM']);
    expect(noted()).toContain('Armies at the front with nothing to do hold by themselves.');
    // Taken back, the army that holds goes on holding, and the next month's wait for his order.
    expect(act('moves:hold:0')).toMatchObject({ ok: true, note: 'From next month armies with nothing to do wait for your order.' });
    expect(lulled(game())).toEqual([kharkov]);
    expect(Object.keys(game().flags).filter((k) => k.startsWith('holdk'))).toEqual([]);
    expect(row()!.buttons[0].act).toBe('moves:hold:1');
  }, 60000);

  it('does as each month opens what the press would do then, so the press never comes back', () => {
    open(); act('moves:hold:1');
    const kept = (TC().save() as { text: string }).text;
    let pressed = 0;
    for (let i = 0; i < 4; i++) {
      TC().endMonth();
      expect([i, frontNow(game()).idle]).toEqual([i, []]);
      expect(page().top.some((x) => x.act === 'postidle')).toBe(false);
    }
    // The same months without the order: the press is asked for again.
    const g = loadGame(kept)!; delete g.flags['holdk:SOV'];
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    for (let i = 0; i < 4; i++) { TC().endMonth(); if (act('postidle').ok) pressed++; }
    expect(pressed).toBeGreaterThan(0);
  }, 200000);

  it('is not there where the game does not offer HOLD THIS LINE', () => {
    open(); delete doors.TC_HOLD_ORDER;
    expect(row()).toBeUndefined();
    expect(act('moves:hold:1').ok).toBe(false);
    expect(game().flags['holdk:SOV']).toBeUndefined();
  }, 60000);
});

describe('the count of the armies that wait', () => {
  it('counts those with a fair attack, open ground or danger beside them, and the newly raised; the others still come up last', () => {
    const g = open(), f = frontNow(g), round = (TC().view() as Did['view']).round;
    expect(round.bright).toBe(roundCount(g).bright - f.idle.length);
    expect(round.bright).toBe(roundCount(g, f.worth).bright);
    expect(round.quiet).toBe(roundCount(g).quiet); // (the rear's number is the rear's)
    // Tab goes round them all, the armies with nothing to do after the bright ones.
    const seen: number[] = [], order: number[] = [];
    for (let i = 0; i < armyRound(g).length; i++) { const n = TC().nextArmy(seen, NaN, NaN) as { reg: number; seen: number[] }; order.push(n.reg); seen.splice(0, seen.length, ...n.seen); }
    expect(new Set(order).size).toBe(armyRound(g).length);
    expect(order.indexOf(at(g, 'Kharkov').id)).toBeGreaterThanOrEqual(round.bright);
  }, 60000);

  it('is not read anew for every picture: a second look at the same map is the same reading', () => {
    const g = open();
    expect(frontNow(g)).toBe(frontNow(g));
    const was = frontNow(g);
    at(g, 'Kharkov').units[0].str *= 0.9;
    expect(frontNow(g)).not.toBe(was);
  }, 60000);
});
