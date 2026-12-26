// What the campaign playtest of 22 December 2026 found by playing whole wars through the 3D game's own rules calls
// (release 2): the first month card after a load counted the month before again; with the one BUILD door the tips still
// named the ARSENAL and THE HOME FRONT, doors it hides; a town 6 per cent damaged was "IN RUINS"; a town whose damage
// costs nothing "pays for itself in 3197.1 months"; and a corps named for its country was given the country twice.
import { afterEach, describe, expect, it } from 'vitest';
import { KEEP_REPORTS, KEEP_SEA, loadGame, saveGame } from '../src/campaign/save';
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

  // (The Pacific's saved picture wars on the Mac, 24 December 2026: a war saved in May 1940 carried March's mark, and
  // the card that closed May was headed "March 1940".) A mark of another month is no mark of this one; and a war
  // picked up with no mark is given one from the map as the file shows it, so its first card can tell of ground.
  it('heads its card with the month that was played, whatever mark the file carries', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 1939 });
    const first = JSON.parse(text()).flags.monthBook as unknown;
    TC().endMonth(); TC().endMonth();
    const kept = text(), date = (TC().view() as unknown as { date: string }).date;
    type Out = { month: { date: string; lead: unknown; score: unknown; rows: unknown } };
    const end = (file: string): Out['month'] => { expect(TC().load(file)).toBeTruthy(); return (TC().endMonth() as Out).month; };
    const whole = end(kept);
    expect(date).toContain(whole.date);
    const old = JSON.parse(kept) as { flags: Record<string, unknown> };
    old.flags.monthBook = first;
    expect(end(JSON.stringify(old)).date).toBe(whole.date);
    delete old.flags.monthBook;
    const bare = end(JSON.stringify(old));
    expect(bare.date).toBe(whole.date);
    expect(bare.score).toEqual(whole.score);
  }, 240000);

  // (The playtest's second find, 22 December: from about the eighth month of Germany's war the first card after a load
  // counted the month before again after all. A save keeps only the newest reports of each kind, and the mark pointed
  // past the shortened lists, so the loaded file's mark was refused. The mark is moved back by as many as are left out.)
  it('is still the right one in a long war, where the save leaves old reports out: the mark moves back with them', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 1939 });
    for (let m = 0; m < 2; m++) TC().endMonth();
    // (a long war in little: each list filled to what a save keeps with copies of its own oldest report in front, and
    // the mark moved up by as many, so the next month's reports pass what a save keeps)
    const g = loadGame(text())! as Game;
    const mark = (g.flags as unknown as { monthBook: { r: number; s: number; a: number } }).monthBook;
    const fill = <T,>(list: T[], keep: number): number => {
      const more = list.length ? Math.max(0, keep - list.length) : 0;
      list.unshift(...Array.from({ length: more }, () => structuredClone(list[0])));
      return more;
    };
    mark.a += fill(g.airReports, KEEP_SEA);
    mark.r += fill(g.reports, KEEP_REPORTS);
    mark.s += fill(g.seaReports, KEEP_SEA);
    expect(g.airReports.length === KEEP_SEA || g.reports.length === KEEP_REPORTS).toBe(true);
    expect(TC().load(saveGame(g))).toBeTruthy();
    TC().endMonth();
    const kept = text();
    const file = JSON.parse(kept) as { flags: { monthBook: { r: number; s: number; a: number } }; airReports: unknown[]; reports: unknown[]; seaReports: unknown[] };
    expect(file.flags.monthBook.a).toBeLessThanOrEqual(file.airReports.length);
    expect(file.flags.monthBook.r).toBeLessThanOrEqual(file.reports.length);
    expect(file.flags.monthBook.s).toBeLessThanOrEqual(file.seaReports.length);
    const card = (): string => {
      const out = TC().endMonth() as { month: { score: unknown; rows: unknown; lead: unknown } | null };
      expect(out.month).not.toBeNull();
      return JSON.stringify([out.month!.score, out.month!.lead, out.month!.rows]);
    };
    const straight = card();
    expect(TC().load(kept)).toBeTruthy();
    expect(card()).toBe(straight);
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
  const withDamage = (pct: number, light = 0): { todo: Todo | undefined; page: Page } => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    const g = loadGame(text())! as Game;
    const berlin = g.nations.GER.capital;
    g.flags['dmg:any'] = 1;
    g.flags[`dmg:${berlin}`] = pct;
    for (const r of g.regions.filter((x) => x.ctrl === 'GER' && x.id !== berlin).slice(0, light)) g.flags[`dmg:${r.id}`] = 0.01;
    expect(TC().load(saveGame(g))).toBeTruthy();
    // (Since the sixth round of 24 December 2026 the ground his armies could take has a row in the war's first month; with
    // research at the staff there is room beside it for the damaged town's own.)
    TC().act('desk:research:staff');
    return { todo: (TC().view() as View).todo.find((t) => t.k === 'page:repairs'), page: TC().page('repairs') as Page };
  };

  it('a town 6 per cent damaged is DAMAGED, and IN RUINS from two fifths', () => {
    const light = withDamage(6);
    expect(light.todo?.t).toMatch(/ IS DAMAGED$/);
    expect(light.page.headline).toMatch(/^1 town damaged, costing /);
    // (the row names what the damage costs, what one press repairs and the price, as the page has them; 25 December 2026)
    expect(light.todo?.tip).toMatch(/^Berlin \(6%\): it pays [\d,]+ a month less until repaired\. One press on DAMAGED TOWNS repairs it for [\d,]+, done at once and earned back in \d+ months?\. Your staff can see to this every month: REPAIR THEM EVERY MONTH, on the same page\.$/);
    const heavy = withDamage(45);
    expect(heavy.todo?.t).toMatch(/ IS IN RUINS$/);
    expect(heavy.page.headline).toMatch(/^1 town in ruins, costing /);
  }, 120000);

  it('one whose damage costs nothing a month is on the page without a month count, and off the to-do list', () => {
    const none = withDamage(0.01);
    const rows = none.page.sections.flatMap((s) => s.rows);
    expect(rows.map((r) => r.title)).toEqual(['Berlin  \u00B7  UNDER 1% DAMAGED']);
    expect(rows[0].lines[0]).toMatch(/^The damage costs you nothing a month yet\.  \u00B7  Repair [\d,]+, done at once\.$/);
    expect(rows[0].lines.join(' ')).not.toMatch(/pays? for itself/i);
    expect(none.todo).toBeUndefined();
    // (and a town that costs something says its months as before)
    const some = withDamage(6);
    expect(some.page.sections.flatMap((s) => s.rows)[0].title).toBe('Berlin  \u00B7  6% DAMAGED');
    expect(some.page.sections.flatMap((s) => s.rows)[0].lines[0]).toMatch(/It pays for itself in \d+ months\.$/);
    expect(withDamage(45).page.sections.flatMap((s) => s.rows)[0].title).toBe('Berlin  \u00B7  45% IN RUINS');
  }, 120000);

  it('several whose damage costs nothing share one line by name, not a row each (pages read on 26 December 2026)', () => {
    const { page } = withDamage(6, 14), [cost, free] = page.sections as unknown as { heading: string; text: string; rows: unknown[] }[];
    expect(page.headline).toMatch(/^15 towns damaged, costing /);
    expect(page.sections.length).toBe(2);
    expect([cost.rows.length, free.rows.length]).toEqual([1, 0]);
    expect(free.text).toMatch(/^[^,]+, [^,]+, [^,]+ and 11 more: the damage there costs you nothing a month, so a repair can wait\. Click a town on the map to repair it all the same\.$/);
    // (with nothing dearer beside them they are the page's one section; one alone keeps its row)
    expect((withDamage(0.01, 2).page.sections as unknown as { heading: string }[]).map((x) => x.heading)).toEqual(['HIT A LITTLE']);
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

describe('a reserve with the men for one division', () => {
  it('is not refused every size for want of the men for three: one division says yes, a bigger size says its own no', () => {
    TC().start({ view: 'grand', human: 'SWE', seed: 7 });
    TC().r2Ship(['owncorpsrule']);
    const g = loadGame(text())! as Game;
    (g.flags as unknown as Record<string, number>)['mp:SWE'] = 1.4;
    g.nations.SWE.pp = 20000;
    expect(TC().load(saveGame(g))).toBeTruthy();
    interface Size { divs: number; ok: boolean; why: string }
    const p = TC().province(g.nations.SWE.capital) as { raise: { kind: string; ok: boolean; why: string; sizes: Size[] }[] };
    const inf = p.raise.find((x) => x.kind === 'inf')!;
    // (the arm's own three divisions are beyond the reserve, and its card says so)
    expect(inf.ok).toBe(false);
    expect(inf.why).toMatch(/^The reserve is short of men: this takes 45,000 /);
    const size = (d: number): Size => inf.sizes.find((x) => x.divs === d)!;
    expect(size(1).ok, size(1).why).toBe(true);
    expect(size(2).ok).toBe(false);
    expect(size(2).why).toBe('The reserve of men cannot fill 2 divisions.');
    // (and with the men for none, the one division says so in the singular)
    const h = loadGame(text())! as Game;
    (h.flags as unknown as Record<string, number>)['mp:SWE'] = 0.4;
    expect(TC().load(saveGame(h))).toBeTruthy();
    const q = TC().province(h.nations.SWE.capital) as typeof p;
    const none = q.raise.find((x) => x.kind === 'inf')!.sizes.find((x) => x.divs === 1)!;
    expect(none.ok).toBe(false);
    expect(none.why).toBe('The reserve of men cannot fill 1 division.');
  }, 120000);
});
