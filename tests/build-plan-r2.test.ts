// THE STAFF'S BUILDING PLAN (release 2; the campaign playtest of 24 December 2026, find 9: "27,548 in hand in May 1941;
// 71 to 87 towns 'can build', one press each"). One press spends a quarter, a half or all he can spare on his home towns
// by the chooser every computer country builds by. It gives no order he could not give by hand, at the same price and time.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { civicAI, civicOffers, civicPlan } from '../src/campaign/buildings';
import { CLOSING, LESSONS } from '../src/campaign/lessons';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Build { label: string; cost: number; months: number; effect: string; ok: boolean; act: string }
interface Town { region: number; town: string; own: boolean; state: string; best: Build | null; more: Build[]; going: { id: number; act: string } | null }
interface Board { money: number; towns: Town[]; counts: { ready: number; going: number; all: number } }
interface Page { sections: { heading: string; rows: { title: string; buttons: { act: string }[] }[] }[]; home: Board }
interface Acted { ok: boolean; note: string }

const flags = globalThis as { TC_HOME_FRONT?: unknown };
const text = (): string => (TC().save() as { text: string }).text;
const page = (): Page => TC().page('home') as Page;
const board = (): Board => TC().homeFront() as Board;
const act = (a: string): Acted => TC().act(a) as Acted;
const cards = (): Build[] => { const t = page().home.towns[0]; return t.region === -1 ? [t.best!, ...t.more] : []; };
const built = (g: Game) => g.nations.GER.queue.filter((b) => b.what === 'civic').map((b) => ({ region: b.region, item: b.item, cost: b.cost, eta: b.eta }));
/** Germany's opening month with this much in the treasury (in the player's money). */
const rich = (money: number): string => {
  TC().start({ human: 'GER', seed: 7, view: 'grand' });
  const g = loadGame(text())!;
  g.nations.GER.pp = money / 100;
  const saved = saveGame(g);
  TC().load(saved);
  return text();
};

afterEach(() => { delete flags.TC_HOME_FRONT; });

describe("the staff's building plan", () => {
  it('stands first on the board, in budgets that name what they order, and looking at it writes nothing', () => {
    const was = rich(12000);
    const all = cards();
    expect(all.map((c) => c.act)).toEqual(['home:plan:25', 'home:plan:50', 'home:plan:100']);
    expect(all[0].cost).toBeLessThanOrEqual(3000);
    expect(all[1].cost).toBeLessThanOrEqual(6000);
    expect(all[2].cost).toBeLessThanOrEqual(9000); // (3,000 is what every country's builders keep in hand)
    for (const c of all) { expect(c.ok).toBe(true); expect(c.label).toMatch(/^\d+ buildings$/); expect(c.effect).toMatch(/, in \d+ towns: .+ at .+, .+ at .+\./); }
    expect(all[0].effect).toMatch(/^Up to a quarter of the treasury, in \d+ towns: .+ The rule is the one every country builds by: the kind of building you have least of for its weight, in the richest home town with room for it\./);
    expect(all[1].effect).toMatch(/^Up to half the treasury/);
    expect(all[2].effect).toMatch(/^All you can spare, with at least 3,000 kept in hand/);
    const s = page().sections.find((x) => x.heading === "THE STAFF'S BUILDING PLAN")!;
    expect(s.rows.map((r) => r.buttons[0].act)).toEqual(all.map((c) => c.act));
    expect(text()).toBe(was);
  });

  it('the press orders exactly what the card named, and the towns that can build fall by as many', () => {
    flags.TC_HOME_FRONT = 1;
    for (const at of [0, 1, 2]) {
      const was = rich(12000);
      const card = cards()[at], before = board();
      const named = civicPlan(loadGame(was)!, 'GER', 30).slice(0, Number(card.label.split(' ')[0]));
      const done = act(card.act), after = board();
      expect(done.ok).toBe(true);
      const count = Number(card.label.split(' ')[0]);
      expect(done.note).toMatch(new RegExp(`^${count} buildings ordered in ${count} towns for ${card.cost.toLocaleString('en-US')}: .+ (and|at) .+\\. ${after.money.toLocaleString('en-US')} is left in the treasury\\. Any of them can be taken back this month\\.$`));
      expect(card.effect).toContain(done.note.split(': ')[1].split('. ')[0]);
      expect(before.money - after.money).toBe(card.cost);
      expect(before.counts.ready - after.counts.ready).toBe(count);
      expect(after.counts.going - before.counts.going).toBe(count);
      const queue = built(loadGame(text())!);
      expect(queue.map((b) => [b.region, b.item])).toEqual(named.map((o) => [o.region, o.line]));
      const can = (TC().view() as { todo: { k: string; t: string }[] }).todo.find((t) => t.k === 'page:home');
      // (the row counts the towns the treasury can still pay for: find A2 of the playtest of 24 December 2026)
      const g = loadGame(text())!;
      const prices = g.regions.filter((r) => r.ctrl === 'GER').map((r) => civicOffers(g, 'GER', r.id).filter((o) => o.why === null).map((o) => o.cost)).filter((l) => l.length).map((l) => Math.min(...l)).sort((a, b) => a - b);
      let left = g.nations.GER.pp, pays = 0;
      for (const c of prices) { if (c > left) break; left -= c; pays++; }
      if (after.money >= 1000) expect([can!.t, prices.length]).toEqual([`${pays} TOWNS CAN BUILD`, after.counts.ready]);
    }
  });

  it('gives the same orders as his own presses would, at the same price, and each can be taken back', () => {
    const was = rich(12000);
    const list = civicPlan(loadGame(was)!, 'GER', 30);
    act('home:plan:100');
    const plan = text();
    TC().load(was);
    for (const o of list) expect(act(`civic:${o.region}:${o.line}`).ok).toBe(true);
    expect(text()).toBe(plan);
    for (const t of board().towns) if (t.going) expect(act(t.going.act).ok).toBe(true);
    expect(board().money).toBe(12000);
  });

  it("is the computer's own choice: civicAI with the money for them orders the same buildings in the same towns", () => {
    const was = rich(12000);
    const list = civicPlan(loadGame(was)!, 'GER', 30);
    const g = loadGame(was)!;
    g.human = null;
    g.flags['cvb:GER'] = 1e4;
    civicAI(g, 'GER', 0);
    const ai = built(g);
    expect(ai.length).toBeGreaterThan(1);
    expect(ai.map((b) => [b.region, b.item])).toEqual(list.slice(0, ai.length).map((o) => [o.region, o.line]));
  });

  it('is not offered where it would save no more than a press or two', () => {
    rich(3500);
    expect(cards()).toEqual([]);
    expect(act('home:plan:25')).toMatchObject({ ok: false, note: 'The staff has nothing to order for that now.' });
    expect(act('home:plan:7').ok).toBe(false);
  });

  it('steps aside while the staff note asks for one building in a town, and is back once it is done', () => {
    flags.TC_HOME_FRONT = 1;
    const f = globalThis as { TC_BUILD_DOOR?: unknown };
    f.TC_BUILD_DOOR = 1;
    try {
      TC().start({ human: 'GER', view: 'grand', seed: 7, level: 'cadet', depth: 'field', first: true });
      for (let k = 0; k < 5; k++) TC().endMonth();
      const g = loadGame(text())!;
      g.nations.GER.pp = 120;
      TC().load(saveGame(g));
      TC().notebook({ on: true, set: false, done: [...LESSONS.map((l) => l.id), CLOSING.id, 'goals'], later: [], tips: ['kept', 'cut'] });
      expect((TC().lessonNow({}) as { note: { id: string } | null }).note?.id).toBe('town');
      expect(cards()).toEqual([]);
      const one = page().home.towns.find((t) => t.best?.ok)!;
      expect(act(one.best!.act).ok).toBe(true);
      expect((TC().lessonNow({}) as { note: unknown }).note).toBeNull();
      expect(cards().length).toBeGreaterThan(1);
    } finally { delete f.TC_BUILD_DOOR; TC().notebook({ on: false }); }
  });
});

describe("the plan's row in the 3D game's list of towns", () => {
  // The row is no town (its number is -1), and three of a town row's presses did nothing useful on it: folding it away
  // (it lies open while no town does), SHOW ON THE MAP (which only shut the board) and TOWN PLAN (which shut it and
  // could open another province's card). The town row leaves all three out for a row with no town, and keeps the room
  // of the two squares so that the plan's BUILD stands in line with the towns'.
  const hud = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp', import.meta.url), 'utf8') as string;
  const row = hud.slice(hud.indexOf('TSharedRef<SWidget> HomeTownRow(const FHomeTown& Town, bool bUnfolded, bool bAim)'), hud.indexOf('return SNew(SBorder).BorderImage(bKept ? &Home.RowKept : &Look.Tile)'));
  it('is found in the town row', () => { expect(row.length).toBeGreaterThan(2000); });
  it('has no fold square while it lies open, and none for the map', () => {
    expect(row).toContain('SNew(SBox).Visibility(Region < 0 && bUnfolded ? EVisibility::Hidden : EVisibility::Visible)');
    expect(row).toContain('SNew(SBox).Visibility(Region >= 0 ? EVisibility::Visible : EVisibility::Hidden)');
    expect(row).toContain('TEXT("The plan at its other sizes.")');
  });
  it('has no TOWN PLAN', () => {
    expect(row).toMatch(/if \(Region >= 0\)[^\n]*\n\s*\{\n\s*Whole->AddSlot\(\)[^\n]*\n\s*\[\n\s*OfficeButton\(TEXT\("TOWN PLAN"\)/);
  });
  it('gives the rules the row as the 3D game expects it: number -1, a first budget and the others under it', () => {
    const f = globalThis as { TC_HOME_FRONT?: unknown };
    f.TC_HOME_FRONT = 1;
    TC().load(rich(27548));
    const t = page().home.towns[0];
    expect(t.region).toBe(-1);
    expect(t.best!.act).toMatch(/^home:plan:/);
    expect(t.more.every((b) => /^home:plan:/.test(b.act))).toBe(true);
  });
});
