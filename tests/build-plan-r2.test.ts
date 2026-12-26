// THE STAFF'S BUILDING PLAN (release 2; the campaign playtest of 24 December 2026, find 9: "27,548 in hand in May 1941;
// 71 to 87 towns 'can build', one press each"). One press spends a quarter, a half or all he can spare on his home towns
// best return first (find 5 of the same playtest: before, by the chooser every computer country builds by). It gives no
// order he could not give by hand, at the same price and time.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { civicAI, civicPlan } from '../src/campaign/buildings';
import { ledger } from '../src/campaign/economy';
import { CLOSING, LESSONS } from '../src/campaign/lessons';
import { loadGame, saveGame } from '../src/campaign/save';
import { planKeeps, townsWorth, worthPlan } from '../src/campaign/townworth';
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

/** The player's plan as the game works it out: what is worth its price, best return first, down to what it keeps in hand. */
const planned = (g: Game) => worthPlan(g, 'GER', townsWorth(g, 'GER', { farms: 0, men: false }).all, planKeeps(g, 'GER'), ledger(g, 'GER').net).list;

afterEach(() => { delete flags.TC_HOME_FRONT; });

describe("the staff's building plan", () => {
  it('stands first on the board, in budgets that name what they order, and looking at it writes nothing', () => {
    const was = rich(12000);
    const all = cards();
    expect(all.map((c) => c.act)).toEqual(['home:plan:25', 'home:plan:50', 'home:plan:100', 'home:plan:every']);
    expect(all[0].cost).toBeLessThanOrEqual(3000);
    expect(all[1].cost).toBeLessThanOrEqual(6000);
    // (Find 5 of the campaign playtest of 24 December 2026: it keeps two months of upkeep and orders, no longer a flat 3,000.)
    const keeps = Math.round(planKeeps(loadGame(was)!, 'GER') * 100);
    expect([keeps > 0, keeps <= 3000, all[2].cost <= 12000 - keeps]).toEqual([true, true, true]);
    // (The last card is the standing order: every-month-r2.test.ts.)
    for (const c of all.slice(0, 3)) { expect(c.ok).toBe(true); expect(c.label).toMatch(/^\d+ buildings$/); expect(c.effect).toMatch(/\. .+ at .+: price back (in|within) .+\.$/); expect(c.effect.length).toBeLessThan(230); }
    // (Two lines of the page each since 26 December 2026, five before: how much, what and where, and when the money is back.)
    expect(all[0].effect).toMatch(/^Up to a quarter of the treasury\. Market halls at .+: price back in \d+ months\.$/);
    expect(all[1].effect).toMatch(/^Up to half the treasury/);
    expect(all[2].effect).toContain(`All you can spare, with at least ${keeps.toLocaleString('en-US')} kept in hand, about two months of upkeep and orders. `);
    const s = page().sections.find((x) => x.heading === "THE STAFF'S BUILDING PLAN")!;
    expect(s.rows.map((r) => r.buttons[0].act)).toEqual(all.map((c) => c.act));
    expect(text()).toBe(was);
  });

  it('the press orders exactly what the card named, and the towns that can build fall by as many', () => {
    flags.TC_HOME_FRONT = 1;
    for (const at of [0, 1, 2]) {
      const was = rich(12000);
      const card = cards()[at], before = board();
      const named = planned(loadGame(was)!).slice(0, Number(card.label.split(' ')[0]));
      const done = act(card.act), after = board();
      expect(done.ok).toBe(true);
      const count = Number(card.label.split(' ')[0]);
      expect(done.note).toMatch(new RegExp(`^${count} buildings ordered in ${count} towns for ${card.cost.toLocaleString('en-US')}: .+ (and|at) .+\\. ${after.money.toLocaleString('en-US')} is left in the treasury\\. Any of them can be taken back this month\\.$`));
      expect(card.effect.toLowerCase()).toContain(done.note.split(': ')[1].split('. ')[0].toLowerCase());
      expect(before.money - after.money).toBe(card.cost);
      expect(before.counts.ready - after.counts.ready).toBe(count);
      expect(after.counts.going - before.counts.going).toBe(count);
      const queue = built(loadGame(text())!);
      expect(queue.map((b) => [b.region, b.item])).toEqual(named.map((o) => [o.region, o.line]));
      const can = (TC().view() as { todo: { k: string; t: string }[] }).todo.find((t) => t.k === 'page:home');
      // (Find 48 of the playtest of 25 December 2026: the row stood in 77 of 90 months after the plan's press. How much of his
      // money goes into towns this month is settled by it, so the row rests, though more could be paid for; taken back, it is there.)
      const { best, small } = townsWorth(loadGame(text())!, 'GER', { farms: 0, men: false });
      expect([can, best.length + small]).toEqual([undefined, after.counts.ready]);
      for (const t of board().towns) if (t.going) act(t.going.act);
      expect((TC().view() as { todo: { t: string; tip: string }[] }).todo.some((t) => /^YOU CAN PAY FOR/.test(t.t) || /you can pay for \d+ buildings/.test(t.tip))).toBe(true);
    }
  });

  it('gives the same orders as his own presses would, at the same price, and each can be taken back', () => {
    const was = rich(12000);
    const list = planned(loadGame(was)!);
    act('home:plan:100');
    const plan = text();
    TC().load(was);
    for (const o of list) expect(act(`civic:${o.region}:${o.line}`).ok).toBe(true);
    expect(text()).toBe(plan);
    for (const t of board().towns) if (t.going) expect(act(t.going.act).ok).toBe(true);
    expect(board().money).toBe(12000);
  });

  it("leaves the chooser of every computer country alone: civicAI orders what civicPlan names, as before, and not the player's plan", () => {
    const was = rich(12000);
    const list = civicPlan(loadGame(was)!, 'GER', 30);
    const g = loadGame(was)!;
    g.human = null;
    g.flags['cvb:GER'] = 1e4;
    civicAI(g, 'GER', 0);
    const ai = built(g);
    expect(ai.length).toBeGreaterThan(1);
    expect(ai.map((b) => [b.region, b.item])).toEqual(list.slice(0, ai.length).map((o) => [o.region, o.line]));
    expect(ai.map((b) => [b.region, b.item])).not.toEqual(planned(loadGame(was)!).slice(0, ai.length).map((o) => [o.region, o.line]));
  });

  // (Find 48: the row of the list counts what the plan would order, so the plan is there from two buildings on.)
  it('is offered from two buildings on, and not for one, whose own row has the same press', () => {
    rich(3500);
    expect(cards().map((c) => [c.act, c.label])).toEqual([['home:plan:100', '2 buildings'], ['home:plan:every', '1 building, and so every month']]);
    rich(2600);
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
