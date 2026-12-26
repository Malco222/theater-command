// The oil and the supplies run down, and the player is told in time (release 2; the campaign playtest of 24 December
// 2026, Japan's war, J53, J55 and J63: the oil fell from 61 to nothing in five months, the supplies in twenty-nine, and
// neither the chief's list nor the alerts ever said so). Everything here goes through the game's own functions: a war is
// opened as the 3D game opens it, a depot is run down by hand in its save, and the screens are read.
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { QUIET_ROWS, quietRowClass } from '../src/campaign/quiet';
import { RES, stores, type Book, type Good } from '../src/campaign/resources';
import { DRY, dryAlert, dryHelps, dryRow, dryState, dryTitle, type DryState } from '../src/campaign/runningdry';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Section { heading: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string }[] }[] }
interface View { date: string; human: string; todo: Row[]; alerts: string[]; pages: { id: string; label: string }[]; stores: { oil: { months: number; met: number }; sup: { months: number; met: number } } | null }
const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; view(): View; save(): { text: string }; endMonth(): { view: View };
  page(id: string): { ok?: boolean; title: string; headline: string; sections: Section[] };
  quietBegin(): { ok: boolean }; needsYou(): { stop: boolean; full: boolean; reasons: { key: string; why: string }[] }; quietEnd(cause?: string): { line: string };
} }).TC;

/** A war as the 3D game opens it on the map of Europe, with this country in his hands. */
function seated(nat: string): Game {
  const g = startOpen(createGame(5, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
const rows = (v: View, page: string): Row[] => v.todo.filter((r) => r.k === `page:${page}`);
const oilRow = (v: View): Row | undefined => rows(v, 'oil')[0];
const shown = (g: Game): View => { TC.load(saveGame(g)); return TC.view(); };

/**
 * Germany whose books say that more goes out than comes in, by hand and in the field alone: its corps on foot ride in
 * lorries (the oil), or stand at three times their divisions (the supplies). Nothing of the books themselves is touched.
 */
const FAST = (g: Game): void => { for (const c of g.corps) if (c.nat === 'GER' && c.kind === 'inf') c.kind = 'mot'; };
const MANY = (g: Game): void => { for (const c of g.corps) if (c.nat === 'GER' && c.kind === 'inf') c.divs *= 3; };
let hungry = '', crowded = '';
beforeAll(() => {
  const g = seated('GER'), kept = saveGame(g);
  FAST(g); hungry = saveGame(g);
  const h = loadGame(kept)!;
  MANY(h); crowded = saveGame(h);
}, 120000);
/** One stock set so that it lasts this many months at the month's own rate (below none: empty, with this share of the need met). */
function lasting(text: string, good: Good, months: number, met = 1): Game {
  const g = loadGame(text)!, st = g.nations.GER.res!, b = stores(g, 'GER')![good];
  expect(b.net, 'more goes out than comes in').toBeLessThan(-1);
  st[good] = months < 0 ? 0 : -b.net * (months + 0.5);
  st[good === 'oil' ? 'oilMet' : 'supMet'] = met;
  return g;
}

describe('how a stock stands', () => {
  const book = (good: Good, made: number, need: number, stock: number, met = 1): Book => ({ good, stock, cap: 1000, income: [], spend: [], made, need, net: made - need, months: made < need ? stock / (need - made) : Infinity, met, effects: [] }) as Book;

  it("the lines are the rules' own: told from three months, forgotten above six", () => {
    expect(DRY).toMatchObject({ soon: 3, clear: 6, year: 12, yearOff: 18 });
    expect(DRY.clear).toBe(RES.ai.armourAt);
    // one line for each way it can stand
    for (const [months, was, stands] of [
      [40, 0, 0], [13, 0, 0], [12, 0, 1], [9, 0, 1], [4, 0, 1], [3, 0, 2], [1, 0, 2], [0, 0, 2],
      // and it does not flap: each is left later than it is entered
      [15, 1, 1], [18, 1, 1], [19, 1, 0], [5, 2, 2], [6, 2, 2], [7, 2, 1], [18, 2, 1], [19, 2, 0],
    ] as [number, DryState, DryState][]) expect(dryState(book('oil', 10, 20, months * 10 + 5), was), `${months} months, was ${was}`).toBe(stands);
    // steady or growing is nothing to say, whatever lies in the depots
    expect(dryState(book('sup', 20, 20, 3), 0)).toBe(0);
    expect(dryState(book('sup', 21, 20, 3), 2)).toBe(0);
  });

  it('red while the need is not met, and it is not over until the depots hold a month or more flows in', () => {
    expect(dryState(book('oil', 10, 20, 0, 0.5), 2)).toBe(3);
    // one good month after it, with nothing in store: still there, and no longer red
    const back = book('oil', 20.5, 20, 0.5);
    expect(dryState(back, 3)).toBe(3);
    expect(dryTitle(back, 3)).toBe('OIL DEPOTS STILL NEARLY EMPTY');
    expect(dryState(back, 0), 'a depot that was never short says nothing').toBe(0);
    expect(dryState(book('oil', 20.5, 20, 21), 3)).toBe(0);
    expect(dryState(book('oil', 23, 20, 0.5), 3)).toBe(0);
  });

  it('a rate that swings from month to month moves the row once each way', () => {
    // (Japan's own fleet put to sea and came home: 2 and 5 months in turn, the figures of its save of April 1943.)
    let was: DryState = 0;
    const seen: DryState[] = [];
    for (const months of [14, 11, 13, 12, 16, 9, 5, 3, 5, 2, 4, 6, 3, 1]) { was = dryState(book('oil', 10, 20, months * 10 + 5), was); seen.push(was); }
    expect(seen).toEqual([0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2]);
  });

  it('every title fits the list, and says how long', () => {
    const at = (good: Good, months: number): string => dryTitle(book(good, 10, 20, months * 10 + 5), dryState(book(good, 10, 20, months * 10 + 5), 0));
    expect([9, 2, 1, 0].map((m) => at('oil', m))).toEqual(['OIL FOR 9 MORE MONTHS', 'OIL RUNS OUT IN 2 MONTHS', 'OIL RUNS OUT IN 1 MONTH', 'OIL RUNS OUT THIS MONTH']);
    expect([9, 2, 1, 0].map((m) => at('sup', m))).toEqual(['SUPPLIES FOR 9 MORE MONTHS', 'SUPPLIES RUN OUT IN 2 MONTHS', 'SUPPLIES RUN OUT IN 1 MONTH', 'SUPPLIES RUN OUT THIS MONTH']);
    expect(dryTitle(book('oil', 10, 20, 0, 0.5), 3)).toBe('THE OIL HAS RUN OUT');
    expect(dryTitle(book('sup', 10, 20, 0, 0.5), 3)).toBe('THE SUPPLY DEPOTS ARE EMPTY');
    for (const good of ['oil', 'sup'] as Good[]) {
      for (const m of [0, 1, 2, 3, 12]) expect(at(good, m).length).toBeLessThanOrEqual(34);
      expect(dryTitle(book(good, 20.5, 20, 0.5), 3).length).toBeLessThanOrEqual(34);
    }
  });
});

describe("the chief's list, the alerts and the page (TC.view, TC.page)", () => {
  it('a country with full depots is told nothing, and one that keeps no stores never is', () => {
    for (const nat of ['GER', 'SWE', 'ITA']) {
      const v = shown(seated(nat));
      expect(v.human).toBe(nat);
      expect(v.todo.filter((r) => /^page:(oil|supplies)$/.test(r.k)), nat).toEqual([]);
      expect(v.alerts.filter((a) => /oil|depot|suppl/i.test(a)), nat).toEqual([]);
      expect(v.pages.some((p) => p.id === 'oil'), nat).toBe(nat !== 'SWE');
      if (nat === 'SWE') expect(TC.page('oil')).toEqual({ ok: false });
    }
  }, 120000);

  const with0 = (months: number, met = 1): View => shown(lasting(hungry, 'oil', months, met));

  it('plain nine months ahead, amber at three, red when the need is not met; an alert from three months down', () => {
    const nine = with0(9);
    expect(oilRow(nine)).toMatchObject({ t: 'OIL FOR 9 MORE MONTHS' });
    expect(oilRow(nine)!.tone).toBeUndefined();
    expect(nine.alerts.some((a) => /OIL/.test(a))).toBe(false);
    const two = with0(2);
    expect(oilRow(two)).toMatchObject({ t: 'OIL RUNS OUT IN 2 MONTHS', tone: 1 });
    expect(two.alerts.filter((a) => /OIL/.test(a))).toEqual([expect.stringMatching(/^Each month [\d.]+ oil goes out and [\d.]+ comes in, enough for 2 months more\. Open DIPLOMACY, OIL\.$/)]);
    const none = with0(-1, 0.43);
    expect(oilRow(none)).toMatchObject({ t: 'THE OIL HAS RUN OUT', tone: 2 });
    expect(none.alerts.filter((a) => /OIL/.test(a))).toEqual(['The oil has run out: only 43% of what the forces need came in. Open DIPLOMACY, OIL.']);
    // One row and no more, and it stands by itself, never among the chores.
    expect(rows(none, 'oil')).toHaveLength(1);
  }, 60000);

  it("the tip says what comes in and goes out, what it costs in the rules' own words, and what he can do", () => {
    const now = oilRow(with0(-1, 0.43))!.tip.split('\n');
    expect(now[0]).toMatch(/^The oil depots are empty, and only 43% of what the forces need came in as this month opened: [\d.]+ a month comes in and [\d.]+ goes out\.$/);
    // (the effects are what the gauge's own book says of a month met at 43%)
    const g = loadGame(hungry)!;
    g.nations.GER.res!.oilMet = 0.43;
    const said = stores(g, 'GER')!.oil.effects;
    expect(said.length).toBeGreaterThan(2);
    expect(now[1]).toBe(`What it costs you now: ${said.map((x) => x.charAt(0).toLowerCase() + x.slice(1)).join('; ')}.`);
    expect(now[2]).toBe('What you can do:');
    const told = now.filter((l) => l.startsWith('\u00B7 '));
    expect(told.length).toBeGreaterThan(0);
    expect(told.length).toBeLessThanOrEqual(3);
    // (each by its name on the page and its worth: the page has the rest, and the tip is no page)
    for (const l of told) expect(l).toMatch(/^\u00B7 [^:.]+: up to [\d.]+ a month$/);
    expect(now.join(' ').length).toBeLessThan(620);
    expect(now[now.length - 1]).toBe('Click to open OIL, with every line of the books.');
    // before it is empty the same line says what it would cost
    expect(oilRow(with0(2))!.tip).toMatch(/\nOnce they are empty: tanks and lorried troops attack \d+% weaker/);
    // Nothing of history, and no date, in a word of it.
    expect(now.join(' ')).not.toMatch(/19[34]\d|histor/i);
  }, 60000);

  it('what he can do comes from the map: a place in enemy hands is named, and an own ally is not', () => {
    const g = loadGame(hungry)!;
    const texts = (): string => dryHelps(g, 'GER', stores(g, 'GER')!, 'oil').map((h) => h.text).join('\n');
    const at = g.byName.Ploiesti;
    expect(at.ctrl).toBe('ROM');
    // (Romania sells its oil to Germany, so the field is no prize; its neighbour's hands on it stop the oil, and that is said with the place.)
    at.ctrl = 'SOV';
    expect(texts()).toMatch(/Ploiesti/);
    at.ctrl = 'GER';
    expect(texts()).not.toMatch(/Ploiesti/);
    // His idle aircraft burn as much as flying ones (J52), so nobody tells him to fly less.
    expect(texts()).not.toMatch(/fewer raids/i);
  });

  it('a press on the row opens the books, with a door to each place named; the doors stand in DIPLOMACY too', () => {
    with0(2);
    expect(TC.view().pages.filter((p) => /^(oil|supplies)$/.test(p.id))).toEqual([{ id: 'oil', label: 'OIL' }, { id: 'supplies', label: 'SUPPLIES' }]);
    const p = TC.page('oil'), b = stores(loadGame(TC.save().text)!, 'GER')!.oil;
    expect(p.sections.map((x) => x.heading.split('  \u00B7  ')[0])).toEqual(['WHAT YOU CAN DO', 'YOUR FLEETS AT SEA', 'COMES IN EACH MONTH', 'GOES OUT EACH MONTH']);
    expect(p.headline).toBe('Enough for 2.5 months at this rate: empty in December');
    // a place that is named has a button to it, and every line of the books that is anything stands on the page
    expect(p.sections[0].rows.some((r) => r.buttons.some((x) => /^goto:region:\d+$/.test(x.act)))).toBe(true);
    expect(p.sections[3].rows.length).toBe(b.spend.filter((l) => l.amount >= 0.05).length);
    expect(TC.page('supplies').sections.length).toBeGreaterThanOrEqual(2);
  }, 60000);
});

describe('from month to month', () => {
  it('RUN QUIET MONTHS stops once when the oil is nearly out and once when it is, and the memory rides in the save', () => {
    // each of the four has a class of its own, above the last class that takes every row
    const cls = (page: string, t: string): string => quietRowClass({ k: `page:${page}`, t, tip: '' }).id;
    expect([cls('oil', 'OIL RUNS OUT IN 2 MONTHS'), cls('oil', 'OIL RUNS OUT THIS MONTH'), cls('oil', 'THE OIL HAS RUN OUT'), cls('oil', 'OIL DEPOTS STILL NEARLY EMPTY'), cls('oil', 'OIL FOR 9 MORE MONTHS')]).toEqual(['oil-low', 'oil-low', 'oil-out', 'oil-out', 'stores-year']);
    expect([cls('supplies', 'SUPPLIES RUN OUT IN 2 MONTHS'), cls('supplies', 'THE SUPPLY DEPOTS ARE EMPTY'), cls('supplies', 'SUPPLY DEPOTS STILL NEARLY EMPTY'), cls('supplies', 'SUPPLIES FOR 9 MORE MONTHS')]).toEqual(['supplies-low', 'supplies-out', 'supplies-out', 'stores-year']);
    expect(QUIET_ROWS.find((c) => c.id === 'stores-year')!.key).toBeNull();

    let v = shown(lasting(hungry, 'oil', 4));
    expect(oilRow(v)!.t).toBe('OIL FOR 4 MORE MONTHS');
    const why: string[] = [], states: number[] = [];
    for (let m = 0; m < 6 && !why.some((x) => /has run out/.test(x)); m++) {
      TC.quietBegin();
      v = TC.endMonth().view;
      const need = TC.needsYou();
      why.push(...need.reasons.map((r) => r.why).filter((x) => /\boil\b/i.test(x)));
      TC.quietEnd('need');
      states.push((JSON.parse(TC.save().text) as { flags: { todoStood?: Record<string, number> } }).flags.todoStood?.['dry:oil'] ?? 0);
      if (oilRow(v)?.tone === 1) {
        // the state is kept for the next month, and a save laid down and taken up again shows the same row
        const before = oilRow(v);
        TC.load(TC.save().text);
        expect(oilRow(TC.view())).toEqual(before);
      }
    }
    expect(why.length, why.join(' | ')).toBe(2);
    expect(why[0]).toMatch(/^Oil runs out in 3 months\.$/);
    expect(why[1]).toBe('The oil has run out.');
    expect(states[states.length - 1]).toBe(3);
    expect([...states].sort((a, b) => a - b)).toEqual(states);
  }, 170000);

  it('the supplies the same way, by their own row and alert', () => {
    const g = lasting(crowded, 'sup', 2);
    const v = shown(g);
    expect(rows(v, 'supplies')[0]).toMatchObject({ t: 'SUPPLIES RUN OUT IN 2 MONTHS', tone: 1 });
    expect(v.alerts.some((a) => /^Each month [\d.]+ supplies go out and [\d.]+ come in, enough for 2 months more\. Open DIPLOMACY, SUPPLIES\.$/.test(a))).toBe(true);
    const r = dryRow(g, 'GER', stores(g, 'GER')!, 'sup', 2)!;
    expect(r.tip).toContain('What you can do:');
    expect(dryAlert(stores(g, 'GER')!.sup, 1)).toBe('');
  }, 60000);
});
