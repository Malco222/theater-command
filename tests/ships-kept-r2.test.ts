// The landing that never sailed (the second night of whole campaigns, 26 December 2026). America, December 1942: "THE LANDING
// AT RENNES IS READY", four corps in Wales, a beach nobody was seen on, and no button to sail them by, for the corps on
// their way over the ocean had taken every ship on the first day of the month. So it stood for months, in another war for
// ten; the same war with the ships kept in port lands in March 1943. On the saved game of January 1943.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { marchOf } from '../src/campaign/marches';
import { liftLeft, planCrossing } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { ghostsOf } from '../src/campaign/spyreport';
import type { Corps, Game } from '../src/campaign/types';
import { secondStands, shipsKept, wayReady, waysOver } from '../src/campaign/wayover';
import { landingRow } from '../unreal/TheaterCommand/Rules/moves-way';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
const TEXT = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/whole-far-usa-jan1943.save.json.gz', import.meta.url))).toString();
const game = (): Game => loadGame(TC.save().text)!;
const row = (): { k: string; t: string; tip: string } | undefined => TC.view().todo.find((r: { t: string }) => /LANDING (?:AT|IS|WAITS|NEEDS)/.test(r.t));
interface Btn { label: string; act: string; ok: boolean; tip: string }
const sections = (): { heading: string; text: string; rows: { lines: string[]; buttons: Btn[] }[] }[] => TC.page('moves').sections;
const way = () => sections().find((s) => s.heading === 'THE WAY TO GERMANY')!.rows[0];
const land = (): Btn | undefined => way().buttons.find((b) => /^LAND \d CORPS NOW$/.test(b.label));
/** His corps that wait in this harbour with an order over the sea. */
const bound = (g: Game, place: string): Corps[] => g.corps.filter((c) => !c.dead && c.nat === 'USA' && c.reg === g.byName[place].id && marchOf(g, c) >= 0);

describe('a landing that is ready to sail, February 1943', () => {
  let feb = '';
  beforeAll(() => { TC.load(TEXT); TC.endMonth(); feb = TC.save().text; }, 120000);

  it('has its ships as the month opens: the corps on their way overseas wait for the next', () => {
    TC.load(feb);
    const g = game();
    expect([TC.view().date, liftLeft(g, 'USA'), g.nations.USA.sealift, shipsKept(g)]).toEqual(['February 1943', 3, 3, 3]);
    expect(row()).toMatchObject({ t: 'THE LANDING AT RENNES IS READY', k: `siege:${g.byName['Wales'].id}` });
    expect(land()).toMatchObject({ label: 'LAND 3 CORPS NOW', ok: true });
    // They keep their orders, and the news says what they wait for.
    expect(bound(g, 'Philadelphia').length).toBeGreaterThanOrEqual(3);
    const news = g.headlines.filter((h) => h.turn === g.turn && h.nat === 'USA').map((h) => h.text).join('\n');
    expect(news).toContain('2 of your corps wait at Philadelphia for ships to Ulster: your ships stay in port for the landing you have planned. They keep their orders and try again next month.');
    // The wait is no fault of the crossing: it does not count toward the two months without a ship that end an order.
    const jan = loadGame(TEXT)!;
    for (const c of bound(g, 'Philadelphia')) expect(g.flags[`marchWait:${c.id}`], c.name).toBe(jan.flags[`marchWait:${c.id}`]);
  }, 60000);

  it('sails at the press', () => {
    TC.load(feb);
    TC.act(land()!.act, -1);
    const g = game();
    expect(g.byName['Rennes'].ctrl).toBe('USA');
    expect(liftLeft(g, 'USA')).toBe(0);
  }, 60000);

  it('says so where he has sent his ships elsewhere himself, on the list and on the page', () => {
    TC.load(feb);
    for (const place of ['Norfolk', 'New York', 'Philadelphia', 'Boston']) for (const c of game().byName[place]?.units ?? []) {
      if (liftLeft(game(), 'USA') > 0 && !c.dead && c.nat === 'USA') TC.move([c.id], game().byName['Gibraltar'].id);
    }
    expect(liftLeft(game(), 'USA')).toBe(0);
    const r = row()!;
    expect(r).toMatchObject({ t: 'YOUR LANDING WAITS FOR SHIPS', k: 'page:moves' });
    expect(r.tip).toContain('Your ships have all sailed this month. Next month they stay in port for this landing, and corps on their way overseas wait for the ship after it.');
    expect(land()).toMatchObject({ ok: false });
    expect(land()!.tip).toContain('Your ships have all sailed this month.');
    expect(way().lines.some((l) => l.endsWith('Your ships carry three corps a month. All of them have sailed this month.'))).toBe(true);
  }, 60000);

  it('keeps no ship without a plan, nor while the second wave it needs is still on its way', () => {
    TC.load(TEXT);
    TC.act('moves:way:drop', -1);
    TC.endMonth();
    expect(shipsKept(game())).toBe(0);
    expect(liftLeft(game(), 'USA')).toBe(0);
    // (The reading is kept for the month, so what it says is set there. The orders of the second wave come first: they are read with it.)
    const g = loadGame(feb)!, quay = g.byName['Clydeside'].id, home = g.byName['Washington'].id, more = g.corps.filter((c) => !c.dead && c.nat === 'USA' && c.reg !== home && g.regions[c.reg].nb.includes(home) && c.kind !== 'fort').slice(0, 4);
    expect(more).toHaveLength(4);
    for (const c of more) g.flags[`march:${c.id}`] = quay + 1;
    const told = ghostsOf(g, 'USA'), w = waysOver(g, told).find((x) => x.planned)!;
    expect(w.beach).toBe(g.byName['Rennes'].id);
    Object.assign(w, { second: null, after: 'holds' });
    expect([wayReady(g, w), shipsKept(g, told), landingRow(g, true)?.t]).toEqual([true, 3, 'THE LANDING AT RENNES IS READY']);
    Object.assign(w, { after: 'lost', second: { beach: g.byName['Brittany'].id, quay, force: more.map((c) => ({ c, by: 'sea', months: 2 })), months: 2, after: 'even' } });
    expect([secondStands(w), wayReady(g, w), shipsKept(g, told), landingRow(g, true)]).toEqual([false, false, 0, null]);
    // As many of it on their quay as his ships carry in a month, and the first can go.
    for (const x of w.second!.force.slice(0, 3)) x.c = { ...x.c, reg: quay };
    expect([secondStands(w), wayReady(g, w), shipsKept(g, told), landingRow(g, true)?.t]).toEqual([true, true, 3, 'THE LANDING AT RENNES IS READY']);
  }, 120000);
});

// The same night, America, November 1942: Marseille in British hands, its harbour wrecked for three months more. The order to
// send a corps there did nothing and said nothing; the pointer said why for the armies on the quays alone.
describe('an order over the sea to a harbour no ship can use', () => {
  it('says why, for an army on the quay, for one beside it and for one far inland', () => {
    const g = loadGame(TEXT)!, to = g.byName['Gibraltar'];
    g.flags[`pzo:${to.id}:harbour`] = g.turn + 3;
    const text = saveGame(g);
    for (const place of ['New York', 'Washington', 'Chicago']) {
      TC.load(text);
      const c = game().byName[place].units.find((u) => !u.dead && u.nat === 'USA' && u.ap > 0)!;
      const said = TC.move([c.id], to.id), why = 'The harbour of Gibraltar is wrecked: no ship will use it for 3 months more.';
      expect(said.moved, place).toEqual([]);
      expect(said.note, place).toMatch(/^The way there is by sea, but no ship can take .+ now\. /);
      expect(said.note, place).toContain(why);
      expect(TC.approach([c.id], to.id).none, place).toContain(why);
    }
  }, 60000);
});

// America again, July 1942 to April 1943: YOUR LANDING IS TOO WEAK stood on the list for ten months, five corps waited in
// Wales, and nothing said what else to do with them.
describe('a landing his staff would not take', () => {
  it('names the shore it would take instead, or else what would change its mind', () => {
    const g = loadGame(TEXT)!, wales = g.byName['Wales'];
    expect(planCrossing(g, 'USA', wales, g.byName['Jutland'])).toBe(true);
    const w = waysOver(g, ghostsOf(g, 'USA')).find((x) => x.planned)!;
    expect([w.fair, w.after, w.second]).toEqual([false, 'lost', null]);
    expect(w.better).toMatchObject({ quay: wales.id, beach: g.byName['Cotentin'].id, fair: true });
    expect(landingRow(g, true)).toMatchObject({ t: 'YOUR LANDING IS TOO WEAK', k: 'page:moves' });
    expect(landingRow(g, true)!.tip).toContain('Your staff would rather land at the Cotentin. ');
    w.better = null;
    expect(landingRow(g, true)!.tip).toContain('Your staff sees no better shore this month. What would change that: ships enough to carry all five at once, more corps at Wales or stronger ones, or an enemy busy elsewhere. ');
    w.lift = 5;
    expect(landingRow(g, true)!.tip).toContain('What would change that: more corps at Wales or stronger ones, or an enemy busy elsewhere. ');
  }, 60000);

  it('keeps the press for troopships on the page while his purse holds less than one costs', () => {
    const buy = (pp: number): Btn | undefined => {
      const g = loadGame(TEXT)!;
      g.nations.USA.pp = pp;
      TC.load(saveGame(g));
      return way().buttons.find((b) => b.label.startsWith('ORDER TROOPSHIPS'));
    };
    expect(buy(40)).toMatchObject({ label: 'ORDER TROOPSHIPS FOR 2 MORE CORPS', ok: true });
    expect(buy(5)).toMatchObject({ label: 'ORDER TROOPSHIPS FOR 1 MORE CORPS', ok: false });
    expect(buy(5)!.tip).toMatch(/^Troopships for one more corps a month cost [\d,]+, and your treasury holds [\d,]+ today\. Your ships carry three corps a month\.$/);
  }, 60000);
});
