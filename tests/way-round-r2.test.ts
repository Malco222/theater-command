// THE WAY ROUND (release 2; unreal/TheaterCommand/Rules/moves-around.ts; find 47 of the campaign playtest of 25 December
// 2026: Germany's list had no safe attack for nine months in five wars of six, and never named the way through a country at
// peace beside the front). A front that has stood still for three months names such a way, its chance and its price; the war
// stays the player's own to declare, on the card that asks for it.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeAll, beforeEach, describe, expect, it } from 'vitest';
import { attacksNow, type GoodAttack } from '../src/campaign/goodattacks';
import { looking } from '../src/campaign/look';
import { frontNow } from '../src/campaign/openground';
import { quietRowClass } from '../src/campaign/quiet';
import { armyRound, holdArmy } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { STILL, stillRow, stillTold, stoodStill, waysRound, type Way } from '../unreal/TheaterCommand/Rules/moves-around';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { sections: { heading: string; text: string; rows: { nat: string; title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string; sort?: string }
interface Stop { reasons: { key: string; why: string }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
const on = (): void => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; };
beforeEach(on);
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });

const text = (): string => (TC().save() as { text: string }).text;
const war = (): Game => loadGame(text())!;
const row = (): Todo | undefined => (TC().view() as { todo: Todo[] }).todo.find((r) => r.t === 'YOUR FRONT STANDS STILL');
const part = (): Page['sections'][number] | undefined => (TC().page('moves') as Page).sections.find((x) => x.heading === 'ANOTHER WAY ROUND');
const stood = (): Record<string, number> => (JSON.parse(text()) as { flags: { todoStood?: Record<string, number> } }).flags.todoStood ?? {};

/** France along the Saar, its months handed on with nothing ordered: the last of them before the way round is named, and the month it is. */
let before = '', told = '';
beforeAll(() => {
  on();
  TC().start({ human: 'FRA', seed: 5, view: 'grand' });
  for (let i = 0; i < 12 && !told; i++) { before = text(); TC().endMonth(); if (row()) told = text(); }
}, 120000);

describe('a front that has stood still for months', () => {
  it('is counted from month to month, and named with its way round no sooner than the third', () => {
    expect(told).not.toBe('');
    const { still, 'still:at': at } = stood();
    expect(still).toBeGreaterThanOrEqual(STILL.from);
    expect(at).toBe(still);
    expect(stoodStill(war())).toBe(true);
    // (The month before had an army in danger on the list, or was too soon.)
    TC().load(before);
    expect(row()).toBeUndefined();
  }, 60000);

  it('says on the list which country, at what chance, and that it is at peace with him; and stops a quiet run once', () => {
    TC().load(before);
    TC().quietBegin();
    TC().endMonth();
    const r = row()!;
    expect(r.k).toBe('page:moves');
    expect(r.tip).toMatch(/^Your front has stood still for [a-z]+ months, and there is another way round, through [A-Z][a-z ]+\. It is at peace with you and lies beside your enemy's ground\. At war with it, your staff gives your army (at|in) .+ about \d+% (at|in) .+\. .*Click to open MOVE THE ARMY, where each way stands with its price\.$/);
    expect((TC().needsYou() as Stop).reasons.filter((x) => /^Your front has stood still /.test(x.why))).toHaveLength(1);
    expect(quietRowClass({ k: r.k, t: r.t, tip: r.tip }).id).toBe('still');
    TC().endMonth();
    if (stood().still) expect([row(), (TC().needsYou() as Stop).reasons.some((x) => /stood still/.test(x.why))]).toEqual([undefined, false]);
  }, 60000);

  it('has a row on the page for each way, with the corps, what it borders and what the war brings; and looking changes nothing', () => {
    TC().load(told);
    const kept = text(), s = part()!;
    expect(s.text).toMatch(/^Your front has stood still for [a-z]+ months: no attack there has had 70% or better\. .+ it is a step you cannot take back\.$/);
    expect(s.rows.length).toBeGreaterThan(0);
    expect(s.rows.length).toBeLessThanOrEqual(STILL.rows);
    const g = war(), r = s.rows[0];
    expect(g.nations.FRA.atWar).not.toContain(r.nat);
    expect(r.title).toMatch(/^Through [A-Z][a-z ]+ {2}\u00B7 {2}about \d+% (at|in) /);
    expect(r.lines[0]).toMatch(/^\d+ corps from .+ against \d+ there\. [A-Z][a-z ]+ borders .+, held by your enemy\.$/);
    expect(r.lines[1]).toMatch(/ the moment it is attacked, and its \d+ divisions? fights? for them\.$/);
    expect(r.buttons.map((b) => b.label)).toEqual(['PICK UP THE ARMY', 'GO THERE']);
    expect(r.buttons[0].tip).toContain('Nothing happens unless you say yes.');
    // The army it names stands beside the place it names.
    const from = Number(r.buttons[0].act.split(':')[2]), to = Number(r.buttons[1].act.split(':')[2]);
    expect(g.regions[from].nb).toContain(to);
    expect(g.regions[to].ctrl).toBe(r.nat);
    expect(text()).toBe(kept);
  }, 60000);

  it('is over once he has declared that war: the attack stands on the list of attacks, and no longer as a way round', () => {
    TC().load(told);
    const r = part()!.rows[0], to = Number(r.buttons[1].act.split(':')[2]), name = war().regions[to].name;
    expect((TC().declare(r.nat) as { ok: boolean }).ok).toBe(true);
    const attacks = (TC().page('moves') as Page).sections.find((x) => x.heading.startsWith('ATTACKS WORTH MAKING'))!;
    expect(attacks.rows.some((x) => x.title.startsWith(name))).toBe(true);
    expect(part()?.rows.some((x) => x.nat === r.nat) ?? false).toBe(false);
    expect(row()?.tip.includes(`through ${war().nations[r.nat].name}`) ?? false).toBe(false);
  }, 60000);

  it('is not counted in peace, while ground beside his armies lies open, or in a month after he took some', () => {
    const none = (change: (g: Game) => void): Game => { const g = loadGame(told)!; change(g); return g; };
    expect(stoodStill(none(() => {}))).toBe(true);
    // (Peace.)
    expect(stoodStill(none((g) => { g.nations.FRA.atWar = []; }))).toBe(false);
    // (The Soviet Union, December 1941: two provinces beside its fourteen armies lie open.)
    expect(stoodStill(loadGame(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel3-sov-dec1941.save.json', import.meta.url), 'utf8') as string)!)).toBe(false);
    // (Ground taken the month before: the front has moved.)
    expect(stoodStill(none((g) => { const r = g.regions.find((x) => x.ctrl === 'FRA' && x.owner === 'FRA')!; r.owner = 'GER'; r.since = g.turn - 1; }))).toBe(false);
    // (Nor where the enemy came forward beside it: that front falls back. Ground lost months ago is no news.)
    const lost = (ago: number) => (g: Game): void => { const r = g.regions.find((x) => x.ctrl === 'GER' && x.nb.some((j) => g.regions[j].ctrl === 'FRA'))!; r.since = g.turn - ago; };
    expect(stoodStill(none(lost(1)))).toBe(false);
    expect(stoodStill(none(lost(2)))).toBe(true);
    // Nothing but the countries that lie between: with no war to be had with them, no way.
    expect(waysRound(none(() => {}), () => null)).toEqual([]);
  }, 60000);

  // (The playtest of 25 December 2026, evening: Germany's row named the Soviet Union first, and its way led to Poland's last
  // province; and one press on HOLD ended the count, for armies told to hold no longer wait for orders.)
  it('is counted on while his armies are told to hold the line, and the ways stand on the page as before', () => {
    const g = loadGame(told)!;
    for (const a of armyRound(g)) if (a.front) expect(holdArmy(g, a.reg, true)).toBeGreaterThan(0);
    const kept = JSON.stringify(g.flags);
    expect(frontNow(g).armies).toEqual([]);
    expect(stoodStill(g)).toBe(true);
    expect(JSON.stringify(g.flags)).toBe(kept);
    // The month before it is named, with every army at the front told to hold: the count goes on as it did with none.
    TC().load(told);
    const { still } = stood(), h = loadGame(before)!, raw = JSON.parse(before) as { flags: Record<string, unknown> };
    for (const a of armyRound(h)) if (a.front) holdArmy(h, a.reg, true);
    TC().load(JSON.stringify({ ...raw, flags: { ...raw.flags, ...h.flags } }));
    TC().endMonth();
    expect(stood().still).toBe(still);
    expect(row()).toBeDefined();
  }, 60000);

  it('names a small country before a great power, and only a way to new ground of an enemy his front faces', () => {
    const g = loadGame(told)!, ways = waysRound(g, (on) => { const h = loadGame(told)!; h.nations.FRA.atWar.push(on); h.nations[on].atWar.push('FRA'); return h; });
    expect(ways.length).toBeGreaterThan(0);
    const beside = new Set(armyRound(g).filter((a) => a.front).flatMap((a) => g.regions[a.reg].nb).filter((j) => g.nations.FRA.atWar.includes(g.regions[j].ctrl))), faced = new Set([...beside].map((j) => g.regions[j].ctrl));
    for (const w of ways) { expect(w.beyond.every((j) => faced.has(g.regions[j].ctrl))).toBe(true); expect(w.beyond.some((j) => !beside.has(j))).toBe(true); }
    expect(ways.map((w) => !!w.great)).toEqual([...ways.map((w) => !!w.great)].sort((a, b) => Number(a) - Number(b)));
    // The row: beside a small one the great power is not named; alone, it is named with its divisions.
    const small = { ...ways[0], great: undefined } as Way, great = { ...ways[0], nat: 'SOV', great: 113 } as Way;
    expect(stillRow(g, 3, [small, great])!.tip).not.toContain('Soviet Union');
    expect(stillRow(g, 3, [great])!.tip).toContain("through the Soviet Union. It is at peace with you and lies beside your enemy's ground. It is a great power, with 113 divisions in the field. At war with it, ");
  }, 60000);

  // (Speed, 26 December 2026: each neighbour is asked about by itself, on a copy of the war, and the rest of a long front was
  // read each time. An army that could go either way still chooses as it does on the whole list.)
  // The button of one attack reads its own place the same way.
  it('reads of one country, or of one place, what the whole list says of it', () => {
    const save = (name: string): Game => loadGame(readFileSync(new URL(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`, import.meta.url), 'utf8') as string)!;
    let rows = 0, spared = 0;
    for (const g of [save('feel4-ger-dec1941'), save('feel7-ger-sep1940'), save('feel3-sov-dec1941')]) {
      const whole = attacksNow(g), of = (l: GoodAttack[], nat: string): GoodAttack[] => l.filter((x) => g.regions[x.at].ctrl === nat);
      for (const nat of g.nations[g.human!].atWar) {
        const some = looking(g, () => attacksNow(g, undefined, (r) => r.ctrl === nat));
        expect(of(some, nat)).toEqual(of(whole, nat));
        rows += of(some, nat).length; spared += whole.length - some.length;
      }
      for (const x of whole) expect(looking(g, () => attacksNow(g, undefined, (r) => r.id === x.at)).filter((y) => y.at === x.at)).toEqual(whole.filter((y) => y.at === x.at));
    }
    expect(rows).toBeGreaterThan(8);
    expect(spared).toBeGreaterThan(0);
  }, 60000);

  it('is told once, and again after half a year while nothing has changed', () => {
    const one = (): Way[] => [{} as Way], no = (): Way[] => [];
    expect([1, 2, 3, 4].map((m) => stillTold(m, 0, one))).toEqual([false, false, true, true]);
    expect(stillTold(3, 0, no)).toBe(false);
    expect([4, 8, 9, 10].map((m) => stillTold(m, 3, one))).toEqual([false, false, true, true]);
  });
});
