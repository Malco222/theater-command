// What the campaign playtest of 22 December 2026 found by playing whole wars through the 3D game's own rules calls
// (release 2): the first month card after a load counted the month before again; with the one BUILD door the tips still
// named the ARSENAL and THE HOME FRONT, doors it hides; a town 6 per cent damaged was "IN RUINS"; a town whose damage
// costs nothing "pays for itself in 3197.1 months"; and a corps named for its country was given the country twice.
import { afterEach, describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import { buildDoorOn, orderDoor, townsDoor } from '../src/campaign/doorwords';
import { markBattle } from '../src/campaign/marked';
import type { BattleReport, Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Todo { k: string; t: string; tip: string }
interface View { todo: Todo[] }
interface Page { headline: string; sections: { rows: { title: string; lines: string[] }[] }[] }
const text = (): string => (TC().save() as { text: string }).text;
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown };

afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; });

describe('the month card after a load', () => {
  it('counts the month from where it opened: the card is the one the war played straight through gives', () => {
    const play = (viaFile: boolean): string => {
      TC().start({ view: 'grand', human: 'GER', seed: 1939 });
      for (let m = 0; m < 3; m++) TC().endMonth();
      if (viaFile) {
        const kept = text();
        // (the mark is in the file while the month is open, and is no part of the war once it is read)
        expect(JSON.parse(kept).flags.monthBook.turn).toBeGreaterThan(0);
        TC().start({ view: 'grand', human: 'FIN', seed: 5 });
        expect(TC().load(kept)).toBeTruthy();
        expect(JSON.parse(saveGame(loadGame(text())!)).flags.monthBook).toBeDefined();
      }
      const out = TC().endMonth() as { month: { score: unknown; rows: unknown; lead: unknown } | null };
      expect(out.month).not.toBeNull();
      return JSON.stringify([out.month!.score, out.month!.lead, out.month!.rows]);
    };
    expect(play(true)).toBe(play(false));
  }, 240000);

  it('reads a file with no mark, or with a mark that is not of this map, as before', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 1939 });
    TC().endMonth();
    const g = loadGame(text())! as Game;
    const flags = g.flags as unknown as Record<string, unknown>;
    expect(flags.monthBook).toBeDefined();
    delete flags.monthBook;
    expect(TC().load(saveGame(g))).toBeTruthy();
    expect((TC().endMonth() as { month: unknown }).month).not.toBeNull();
    const h = loadGame(text())! as Game;
    (h.flags as unknown as Record<string, unknown>).monthBook = { turn: 1, h: 0, r: 0, s: 0, a: 0, shore: 0, before: ['GER'], warring: [], orders: [] };
    expect(TC().load(saveGame(h))).toBeTruthy();
    expect((TC().endMonth() as { month: unknown }).month).not.toBeNull();
    // (and the mark never stays among the war's flags once the file is read)
    expect(text()).toContain('"monthBook"');
  }, 240000);
});

describe('the tips behind the one BUILD door', () => {
  it('name the ARSENAL and THE HOME FRONT where the door is not shown, as before', () => {
    expect(buildDoorOn()).toBe(false);
    expect(orderDoor()).toBe('the ARSENAL');
    expect(townsDoor()).toBe('THE HOME FRONT');
  });

  it('name BUILD where it is: the to-do chips send the player to the door he can see', () => {
    doors.TC_HOME_FRONT = 1;
    const off = TC().start({ view: 'grand', human: 'GER', seed: 3 }) as View;
    const tipsOff = off.todo.filter((t) => t.k === 'arsenal' || t.k === 'page:home').map((t) => t.tip);
    expect(tipsOff.length).toBeGreaterThan(0);
    for (const tip of tipsOff) expect(tip).toMatch(/Open (the ARSENAL|THE HOME FRONT) /);
    doors.TC_BUILD_DOOR = 1;
    const on = TC().view() as View;
    const tipsOn = on.todo.filter((t) => t.k === 'arsenal' || t.k === 'page:home').map((t) => t.tip);
    expect(tipsOn.length).toBe(tipsOff.length);
    for (const tip of tipsOn) {
      expect(tip).toMatch(/Open BUILD /);
      expect(tip).not.toMatch(/ARSENAL|HOME FRONT/);
    }
    // (every other word of each tip is the same)
    expect(tipsOn.map((t) => t.replace('Open BUILD ', ''))).toEqual(tipsOff.map((t) => t.replace(/Open (the ARSENAL|THE HOME FRONT) /, '')));
  }, 120000);
});

describe('damaged towns', () => {
  const withDamage = (pct: number): { todo: Todo | undefined; page: Page } => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    const g = loadGame(text())! as Game;
    const berlin = g.nations.GER.capital;
    g.flags['dmg:any'] = 1;
    g.flags[`dmg:${berlin}`] = pct;
    expect(TC().load(saveGame(g))).toBeTruthy();
    return { todo: (TC().view() as View).todo.find((t) => t.k === 'page:repairs'), page: TC().page('repairs') as Page };
  };

  it('a town 6 per cent damaged is DAMAGED, and IN RUINS from two fifths', () => {
    const light = withDamage(6);
    expect(light.todo?.t).toMatch(/ IS DAMAGED$/);
    expect(light.page.headline).toMatch(/^1 town damaged, costing /);
    const heavy = withDamage(45);
    expect(heavy.todo?.t).toMatch(/ IS IN RUINS$/);
    expect(heavy.page.headline).toMatch(/^1 town in ruins, costing /);
  }, 120000);

  it('one whose damage costs nothing a month is on the page without a month count, and off the to-do list', () => {
    const none = withDamage(0.01);
    const rows = none.page.sections.flatMap((s) => s.rows);
    expect(rows.map((r) => r.title)).toEqual(['Berlin  \u00B7  UNDER 1% DAMAGED']);
    expect(rows[0].lines[0]).toMatch(/^The damage costs you nothing a month yet\.  \u00B7  Repair [\d,]+, done at once\.$/);
    expect(rows[0].lines.join(' ')).not.toMatch(/Pays for itself/);
    expect(none.todo).toBeUndefined();
    // (and a town that costs something says its months as before)
    const some = withDamage(6);
    expect(some.page.sections.flatMap((s) => s.rows)[0].title).toBe('Berlin  \u00B7  6% DAMAGED');
    expect(some.page.sections.flatMap((s) => s.rows)[0].lines[0]).toMatch(/Pays for itself in [\d.]+ months\.$/);
    expect(withDamage(45).page.sections.flatMap((s) => s.rows)[0].title).toBe('Berlin  \u00B7  45% IN RUINS');
  }, 120000);
});

describe('a corps named for its country', () => {
  it('is not given the country twice by the marked army\'s news', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    const g = loadGame(text())! as Game;
    g.flags.marked = 1;
    const target = g.regions[g.nations.GER.capital];
    const foe: Corps = { ...g.corps.find((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort')!, name: 'British Troops in Egypt' };
    delete foe.mark;
    const mine = g.corps.find((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort')!;
    if (!g.nations.GER.atWar.includes('UK')) { g.nations.GER.atWar.push('UK'); g.nations.UK.atWar.push('GER'); }
    const before = g.headlines.length;
    markBattle(g, { taken: true, siege: false, attNat: 'UK', defNat: 'GER' } as unknown as BattleReport, target, [foe], [mine]);
    const said = g.headlines.slice(before).map((h) => h.text).join(' ');
    expect(said).toContain('The British Troops in Egypt took');
    expect(said).not.toContain('British British');
    // (and any other corps keeps its country: "The British 1st Army")
    const other: Corps = { ...foe, id: foe.id + 100000, name: '1st Army' };
    delete other.mark;
    delete foe.mark;
    g.headlines.length = before;
    markBattle(g, { taken: true, siege: false, attNat: 'UK', defNat: 'GER' } as unknown as BattleReport, target, [other], [mine]);
    expect(g.headlines.slice(before).map((h) => h.text).join(' ')).toContain('The British 1st Army took');
  }, 120000);
});
