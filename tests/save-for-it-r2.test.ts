// "SAVE FOR IT" on the BUILD screen (release 2, staffspends.ts, behind 'staffspendsrule'). The playtester's last look of
// 24 December 2026: "The staff spends next month what he puts by over its reserve, and the BUILD card's SAVE 1 TURN
// doesn't know it." With recruitment and the towns at the staff Hungary's artillery corps came after four turns where the
// card said two, and at a share of 100% it never came.
//
// What is pinned here, through the doorway the 3D game uses:
// 1. The money's line of a unit he cannot pay for has the press where a desk of his staff's spends, and not where none does.
// 2. With it pressed the staff spends nothing below the price, at any share, and the unit comes when the card says.
// 3. A run of quiet months stops, once, the month the money is there, and the list says so though the desk is the staff's.
//    And where the money is there and the research, the factory or the men are not, the list says which.
// 4. The men the unit takes stay in the reserve as its price stays in the treasury.
// 5. Ordering the unit ends it, a second press stops it, another unit takes its place, a save keeps it, and the switch
//    taken off leaves nothing of it in the war.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import { menBy, putBy, savesFor, savingWords, setStaffSpends, staffMay } from '../src/campaign/staffspends';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Need { k: string; ok: boolean; tail: string; fix: string; terms: string; act: string; can: boolean }
interface Unit { key: string; name: string; state: string; cost: number; save: number; needs: Need[] }
interface Board { money: number; net: number; units: Unit[] }
const board = (): Board => TC().raiseBoard(-1) as Board;
const unit = (key: string): Unit => board().units.find((u) => u.key.split('@')[0] === key)!;
const purse = (u: Unit): Need => u.needs.find((x) => x.k === 'money')!;
const act = (a: string): { ok: boolean; note: string } => TC().act(a) as { ok: boolean; note: string };
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const rows = (): { k: string; t: string; tip: string }[] => (TC().view() as { todo: { k: string; t: string; tip: string }[] }).todo;
const enough = () => rows().find((r) => r.t === 'YOU HAVE SAVED ENOUGH');
const waits = () => rows().find((r) => r.t.startsWith('YOUR SAVINGS WAIT'));
const stops = (): string[] => (TC().needsYou() as { reasons: { why: string }[] }).reasons.map((r) => r.why).filter((w) => /saving for/.test(w));
const kept = (g: Game): string[] => Object.keys(g.flags).filter((k) => /^spend:(for|men)/.test(k));

const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
// (Without 'wishrule', on since 25 December 2026: its MAKE IT HAPPEN saves for the unit as well and takes this press's place, and
// what he saves for goes over to it; tests/wish-r2.test.ts. This press is what he has with that one switched off.)
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true' && m[2] !== 'wishrule') SHIP.push(m[2]);

function start(nat: string, desks: string[], share = 50, ship = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human: nat, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: 3, ship });
  TC().r2Ship(ship);
  for (const d of ['build', 'towns']) act(`desk:${d}:${desks.includes(d) ? 'staff' : 'own'}`);
  act(`cap:${share}`);
}

// (As the 3D game sets them before the rules load: its one BUILD door, and the towns on the list.)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

describe('save for it', () => {
  it('is offered where a desk of his staff spends, and the turns on the card come true at any share', () => {
    for (const [nat, share] of [['HUN', 50], ['SVK', 100]] as const) {
      start(nat, ['build', 'towns'], share);
      const u = unit('corps:art'), p = purse(u);
      expect([u.state, p.ok, p.fix, p.can], nat).toEqual(['poor', false, 'Save for it', true]);
      expect(p.tail).toMatch(/^you have [\d,]+, about (a turn|\d+ turns) away if you save$/);
      expect(u.save).toBeGreaterThan(0);
      const said = act(p.act);
      expect(said).toMatchObject({ ok: true });
      expect(said.note).toMatch(/^Your staff leaves the treasury alone until you have 3,300 for it: about (a turn|\d+ turns)\. /);
      expect([purse(unit('corps:art')).fix, purse(unit('corps:art')).tail.endsWith('. Your staff leaves it alone')]).toEqual(['Stop saving', true]);
      TC().quietBegin();
      for (let k = 1; k <= u.save; k++) {
        expect([enough(), stops()], `${nat}, month ${k}`).toEqual([undefined, []]);
        TC().endMonth();
      }
      const now = board();
      expect(now.money, nat).toBeGreaterThanOrEqual(u.cost);
      expect(unit('corps:art').state, nat).toBe('ready');
      // The month the money is there: the list says it, and a run of quiet months stops for it once.
      expect(enough()).toMatchObject({ k: 'arsenal' });
      expect(enough()!.tip).toBe('The treasury holds the 3,300 you were saving for an artillery corps. Open BUILD to order it: until you do, or stop saving there, your staff leaves that money alone.');
      expect(stops()).toEqual(['The treasury holds the 3,300 you were saving for an artillery corps.']);
      TC().quietBegin(); TC().endMonth();
      expect(stops()).toEqual([]);
      expect(board().money, 'left alone for as long as he waits').toBeGreaterThanOrEqual(u.cost);
      // Ordered, there is nothing left to save for.
      expect(act(`raise:order:1:-1:${unit('corps:art').key}`).ok).toBe(true);
      expect([enough(), kept(game())]).toEqual([undefined, []]);
    }
  }, 240_000);

  it('without the press his staff spends what he puts by, which is why the card says "if"', () => {
    start('HUN', ['build', 'towns'], 100);
    const u = unit('corps:art');
    for (let k = 0; k < u.save; k++) TC().endMonth();
    expect(board().money).toBeLessThan(u.cost);
  }, 120_000);

  it('holds the money against every desk that spends: the towns alone at the staff, too', () => {
    start('HUN', ['towns'], 100);
    const u = unit('corps:art');
    expect(purse(u).fix).toBe('Save for it');
    act(purse(u).act);
    let least = board().money;
    for (let k = 0; k < u.save; k++) { TC().endMonth(); expect(board().money).toBeGreaterThan(least); least = board().money; }
    expect(least).toBeGreaterThanOrEqual(u.cost);
  }, 120_000);

  it('is offered on a card that waits for research besides the money, and says there is enough only once it can be ordered', () => {
    // (Tanks in Hungary: three turns of research while the staff spends what they cost.)
    start('HUN', ['build', 'towns'], 100);
    const arm = unit('corps:arm'), road = arm.needs.find((x) => x.k === 'tech')!;
    expect([arm.state, purse(arm).fix, road.can]).toEqual(['locked', 'Save for it', true]);
    expect(act(road.act).ok).toBe(true);
    expect(act(`raise:order:1:-1:${arm.key}`).ok, 'not before it is researched, whatever the treasury holds').toBe(false);
    expect(act(purse(unit('corps:arm')).act).ok).toBe(true);
    let when = -1;
    for (let k = 1; k <= 14 && when < 0; k++) {
      TC().endMonth();
      const now = unit('corps:arm'), next = now.needs.find((x) => x.k === 'tech' && !x.ok && x.can);
      if (next) act(next.act);
      expect(!!enough(), `month ${k}: ${now.state}`).toBe(now.state === 'ready');
      if (now.state === 'ready') when = k;
    }
    expect(when).toBeGreaterThan(0);
    expect(when).toBeLessThanOrEqual((arm as unknown as { away: number; turns: number }).away - (arm as unknown as { turns: number }).turns);
  }, 240_000);

  it('is offered where the money is there and the research is not, and the list says what the savings wait for', () => {
    // (Romania, October 1939: 3,915 for tanks of 3,300, three turns of research to go, no press; two turns later 2,011.)
    start('ROM', [], 100);
    for (let k = 0; k < 12 && !purse(unit('corps:arm')).ok; k++) TC().endMonth();
    expect(purse(unit('corps:arm')), 'every desk his own').toMatchObject({ ok: true, fix: '' });
    for (const d of ['build', 'towns']) act(`desk:${d}:staff`);
    const arm = unit('corps:arm'), had = board().money;
    expect([arm.state, purse(arm).ok, purse(arm).fix, purse(arm).can]).toEqual(['locked', true, 'Save for it', true]);
    expect(purse(arm).tail).toBe(`you have ${had.toLocaleString('en-US')}, but your staff may spend it first`);
    expect(act(purse(arm).act).note).toBe(`Your staff leaves ${arm.cost.toLocaleString('en-US')} and 15,000 men alone for it. Your list says when you can order it.`);
    // Nobody is at work on the research: the list says so, and a run of quiet months stops for it once.
    TC().quietBegin();
    expect(waits()).toMatchObject({ k: 'arsenal', t: 'YOUR SAVINGS WAIT FOR RESEARCH' });
    expect(waits()!.tip).toBe(`The treasury holds the ${arm.cost.toLocaleString('en-US')} you were saving for an armoured corps, but that takes Tank arm research first, and no team is at work on it. Open BUILD to begin it there, or to stop saving: until then your staff leaves that money alone.`);
    expect(act(arm.needs.find((x) => x.k === 'tech')!.act).ok).toBe(true);
    expect([waits(), enough()], 'under way, he has only to wait').toEqual([undefined, undefined]);
    for (let k = 1; k <= 6 && !enough(); k++) {
      TC().endMonth();
      expect(board().money, `month ${k}`).toBeGreaterThanOrEqual(arm.cost);
      const next = unit('corps:arm').needs.find((x) => x.k === 'tech' && !x.ok && x.can);
      if (next) act(next.act);
    }
    expect([unit('corps:arm').state, !!enough(), waits()]).toEqual(['ready', true, undefined]);
  }, 240_000);

  it('keeps the men for it as it keeps the money, while he lets quiet months go by', () => {
    // (Hungary had saved enough in November 1939; by August 1940 the staff's small corps had taken the men it needs.)
    start('HUN', ['build', 'towns'], 100);
    act(purse(unit('corps:art')).act);
    let g = game();
    expect(menBy(g, 'HUN')).toBe(1);
    expect(savingWords(g)).toBe(' Your staff leaves 3,300 and 15,000 men alone while you save for an artillery corps.');
    // With an enemy on his own ground the staff takes every man there is.
    const lost = g.regions.find((r) => r.owner === 'HUN' && r.ctrl === 'HUN' && !r.overseas && r.id !== g.nations.HUN.capital)!;
    lost.ctrl = 'ROM'; g.nations.HUN.atWar = ['ROM']; g.nations.ROM.atWar = ['HUN'];
    expect([menBy(g, 'HUN'), putBy(g, 'HUN') > 0]).toEqual([0, true]);
    const told: number[] = [];
    let since = 0;
    for (let k = 1; k <= 14; k++) {
      TC().quietBegin();
      TC().endMonth();
      if (enough() && !since) since = k;
      if (stops().length) told.push(k - since);
      if (since) expect(unit('corps:art').state, `month ${k}`).toBe('ready');
    }
    g = game();
    expect(g.nations.HUN.queue.length + g.corps.filter((c) => c.nat === 'HUN' && !c.dead).length, 'the staff raised corps with the rest').toBeGreaterThan(3);
    // A run of quiet months stops for it when the money is there, after three months more, and after a year.
    expect(told).toEqual([0, 3, 12]);
  }, 240_000);

  it('one unit at a time; a save keeps it; a second press or the switch ends it; and it is not offered where nobody else spends', () => {
    start('HUN', ['build', 'towns']);
    const art = unit('corps:art');
    act(purse(art).act);
    let g = game();
    expect(savesFor(g)).toMatchObject({ key: art.key });
    expect(putBy(g, 'HUN') * 100).toBeCloseTo(art.cost, 6);
    expect(staffMay(g, 'HUN')).toBe(0);
    expect(putBy(g, 'ROM'), 'a computer country reads nothing of it').toBe(0);
    expect((TC().load(saveGame(g)) as { ok?: boolean } | null)?.ok).not.toBe(false);
    expect(purse(unit('corps:art')).fix).toBe('Stop saving');
    const other = board().units.find((u) => u.key.split('@')[0] !== 'corps:art' && purse(u)?.fix === 'Save for it');
    if (other) {
      expect(act(purse(other).act).note).toMatch(/ You no longer save for an artillery corps\.$/);
      expect(savesFor(game())).toMatchObject({ key: other.key });
      expect(kept(game())).toHaveLength(3);
      act(purse(board().units.find((u) => u.key === other.key)!).act);
    } else act(purse(unit('corps:art')).act);
    expect(kept(game())).toEqual([]);
    expect(purse(unit('corps:art')).fix).toBe('Save for it');
    // The rule taken off takes it along.
    act(purse(unit('corps:art')).act);
    g = game();
    expect(kept(g)).toHaveLength(3);
    setStaffSpends(g, false);
    expect(kept(g)).toEqual([]);
    // Every desk his own: what he saves is his already.
    start('HUN', []);
    expect(purse(unit('corps:art'))).toMatchObject({ ok: false, fix: '', act: '' });
    expect(purse(unit('corps:art')).tail).toMatch(/of saving away$/);
    expect(act(`raise:save:${unit('corps:art').key}`)).toMatchObject({ ok: false });
    expect(kept(game())).toEqual([]);
    // And with the rule off the screen is as it was.
    start('HUN', ['build', 'towns'], 50, SHIP.filter((x) => x !== 'staffspendsrule'));
    expect(purse(unit('corps:art')).fix).toBe('');
  }, 240_000);
});
