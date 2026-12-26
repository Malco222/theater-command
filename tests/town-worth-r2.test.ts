// TOWNS WORTH BUILDING IN (release 2; the campaign playtest of 24 December 2026, find 5: "110 TOWNS CAN BUILD" on Germany's
// list, 74 of them conquered towns that pay next to nothing, only 17 with a building that pays for itself in two years,
// a school first on the board; "The staff's plan row keeps 3,000 back, so a small country never sees it.")
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { CIVIC, civicOffers, civicPrice, civicReach, whyNotCivic } from '../src/campaign/buildings';
import { BUDGET, ledger } from '../src/campaign/economy';
import { loadGame, saveGame } from '../src/campaign/save';
import { TOWN_WORTH, backIn, backSaid, factoryGain, planKeeps, townBooks, townGain, townsWorth, worthPlan } from '../src/campaign/townworth';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Build { line: string; label: string; cost: number; months: number; effect: string; ok: boolean; why: string; act: string }
interface Town { region: number; town: string; size: string; own: boolean; state: string; best: Build | null; more: Build[]; note: string }
interface Board { money: number; net: number; towns: Town[]; raise: { ok: boolean }[]; counts: { ready: number; going: number; all: number }; tiles: { k: string; sub: string }[]; staff: { line: string } | null }
interface Row { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip: string }[] }
interface Page { headline: string; sections: { heading: string; text: string; rows: Row[] }[]; home: Board }
interface Todo { k: string; t: string; tip: string }
const flags = globalThis as { TC_HOME_FRONT?: unknown };
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('home') as Page;
const todo = (): Todo[] => (TC().view() as { todo: Todo[] }).todo;
/** The country's opening month in September 1939, with this much in the treasury where a sum is given (in the player's money), and what `change` makes of it. */
const start = (human: string, money?: number, change?: (g: Game) => void): Game => {
  TC().start({ human, seed: 7, view: 'grand' });
  if (money === undefined && !change) return war();
  const g = war();
  if (money !== undefined) g.nations[human].pp = money / 100;
  change?.(g);
  TC().load(saveGame(g));
  return war();
};
/** What the income ledger itself gains by one more level: the level laid on, the books read, and it is taken off again. */
const ledgerGain = (g: Game, nat: string, region: number, line: string): number => {
  const key = `cv:${line}:${region}`, was = g.flags[key], any = g.flags['cv:any'], before = ledger(g, nat).net;
  g.flags['cv:any'] = 1;
  g.flags[key] = ((was as number | undefined) ?? 0) + 1;
  const after = ledger(g, nat).net;
  if (was === undefined) delete g.flags[key]; else g.flags[key] = was;
  if (any === undefined) delete g.flags['cv:any']; else g.flags['cv:any'] = any;
  return after - before;
};
const EARNS = ['market', 'farm', 'hall'];
/** The months a card's words name, Infinity where they name none within three years. */
const monthsIn = (effect: string): number => { const m = /Pays back in (a month|(\d+) months)/.exec(effect); return !m ? Infinity : m[2] ? Number(m[2]) : 1; };

beforeEach(() => { flags.TC_HOME_FRONT = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; });

describe('what a building brings', () => {
  it.each(['ITA', 'ROM', 'GER'])('is reckoned as the income ledger itself would show it, for every building of %s', (nat) => {
    // A home town, and a neighbour's town taken: the taken town pays its conquered share, and a prefecture lifts what its province pays.
    const g = start(nat);
    const taken = g.regions.find((r) => r.ctrl !== nat && r.nb.some((id) => g.regions[id].owner === nat && g.regions[id].ctrl === nat))!;
    taken.ctrl = nat;
    const books = townBooks(g, nat);
    let checked = 0;
    for (const r of g.regions) {
      if (r.ctrl !== nat) continue;
      for (const l of CIVIC.lines) {
        if (whyNotCivic(g, nat, r, l.id) !== null) continue;
        expect(townGain(g, nat, books, r, l.id), `${r.name}, ${l.id}`).toBeCloseTo(ledgerGain(g, nat, r.id, l.id), 9);
        checked++;
      }
    }
    expect(checked).toBeGreaterThan(30);
    const cap = g.regions[g.nations[nat].capital], before = ledger(g, nat).net, gain = factoryGain(g, nat, books, cap);
    cap.fac += 1;
    expect(gain).toBeCloseTo(ledger(g, nat).net - before, 9);
  });

  it('stands on every card that offers it, before what it does: the board, the town plan, the town on the map and the BUILD board', () => {
    const g = start('ITA'), at = g.nations.ITA.capital;
    const market = civicOffers(g, 'ITA', at).find((o) => o.line === 'market')!;
    const gain = Math.round(ledgerGain(g, 'ITA', at, 'market') * BUDGET.scale), back = Math.round(market.cost * BUDGET.scale / gain);
    const own = Number(/^(\d+) more a month/.exec(market.effect)![1]);
    expect([gain > own, back <= 36]).toEqual([true, true]);
    const said = `Pays back in ${back} months, at ${gain} a month in all. ${market.effect}`;
    const home = page().home.towns.find((t) => t.region === at)!;
    expect([home.best!, ...home.more].find((b) => b.line === 'market')!.effect).toBe(said);
    expect((TC().page(`town:${at}`) as Page).sections.flatMap((x) => x.rows).some((r) => r.lines.includes(said))).toBe(true);
    const map = TC().province(at) as { plots: { offers: { line: string; effect: string }[] } };
    expect(map.plots.offers.find((o) => o.line === 'market')!.effect).toBe(said);
    const board = TC().buildBoard(at) as { cards: { key: string; tip: string }[] };
    expect(board.cards.find((c) => c.key === 'civic:market')!.tip).toContain(` In all it adds about ${gain} a month to what is left. It pays back in ${back} months.`);
    // One that earns nothing says what it does, as before.
    const school = civicOffers(g, 'ITA', at).find((o) => o.line === 'school')!;
    expect([home.best!, ...home.more].find((b) => b.line === 'school')!.effect).toBe(school.effect);
  });

  it('says a slow one is slow', () => {
    expect([backSaid(backIn(7.2, 0.45)), backSaid(backIn(7.2, 7.2)), backSaid(backIn(7.2, 0.12)), backSaid(backIn(7.2, 0.01)), backSaid(backIn(7.2, 0))])
      .toEqual(['Pays back in 16 months.', 'Pays back in a month.', 'Pays back only in about 5 years.', 'Hardly earns its price back.', '']);
    expect(civicPrice(start('ITA'), CIVIC.lines[0], 0, 1).cost).toBeGreaterThan(0);
  });
});

describe('towns worth building in', () => {
  const none = { farms: 0, men: false };
  /** Germany in its opening month with the province of a neighbour in its hands, so that it holds a town that pays the conquered share. */
  const german = (money: number, change?: (g: Game) => void): Game => start('GER', money, (g) => {
    const taken = g.regions.find((r) => r.owner === 'POL' && r.vp > 0 && !r.cap)!;
    taken.ctrl = 'GER';
    change?.(g);
  });

  it('are those with a building the ledger pays back within three years, taken towns and home towns alike', () => {
    const g = german(4000), w = townsWorth(g, 'GER', none);
    const quick = new Set<string>();
    let slow = 0, taken = 0;
    for (const r of g.regions) {
      if (r.ctrl !== 'GER') continue;
      if (r.owner !== 'GER') taken++;
      for (const l of EARNS) {
        const o = civicOffers(g, 'GER', r.id).find((x) => x.line === l);
        if (!o || !(o.why === null || o.poor)) continue;
        if (backIn(o.cost, ledgerGain(g, 'GER', r.id, l)) <= TOWN_WORTH.back) quick.add(`${r.id}:${l}`); else slow++;
      }
    }
    expect(new Set(w.all.map((o) => `${o.region}:${o.line}`))).toEqual(quick);
    expect([quick.size > 10, slow > 10, taken > 0]).toEqual([true, true, true]);
    const backs = w.best.map((o) => o.back);
    expect(backs).toEqual(backs.slice().sort((a, b) => a - b));
    expect(w.best.length + w.small).toBe(civicReach(g, 'GER').ready);
  });

  // (Find 48 of the playtest of 25 December 2026: the row said "enough this month" while the plan on its page said "Save one
  // more month", in 78 of 157 months. It counts what that plan would order: what the treasury pays for beyond what it keeps.)
  it('are what the list counts, as many as the plan would build in this month, and the board shows them first with the rest in one row', () => {
    const g = start('GER', 4000), w = townsWorth(g, 'GER', none); // (no conquest here: an alarm folds the row in with the chores)
    const plan = worthPlan(g, 'GER', w.all, planKeeps(g, 'GER'), ledger(g, 'GER').net).list, pays = plan.length;
    const buys = w.all.filter((o) => plan.some((x) => x.region === o.region && x.line === o.line));
    expect([pays, new Set(buys.map((o) => o.region)).size]).toEqual([2, 2]);
    expect(buys.reduce((sum, o) => sum + o.cost, 0)).toBeLessThanOrEqual(40 - planKeeps(g, 'GER'));
    // (Since the sixth round of 24 December 2026 the ground his armies could take has a row in the war's first month; with
    // research at the staff there is room beside it for the towns' own.)
    TC().act('desk:research:staff');
    const row = todo().find((t) => t.k === 'page:home')!;
    // (It counts buildings since 26 December 2026: beside the page's own count of the towns worth one, two counts of towns
    // that never agreed read as a fault.)
    expect(row.t).toBe(`YOU CAN PAY FOR ${pays} BUILDINGS`);
    expect(row.tip).toMatch(new RegExp(`^The treasury holds 4,000\\. With about two months of upkeep and orders kept in hand, as your staff keeps them, it pays this month for 2 buildings worth their price: .+ at ${buys[0].town} \\(price back in ${buys[0].back} months\\) and .+ at ${buys[1].town} \\(price back in ${buys[1].back} months\\)\\. Open `));
    expect(row.tip).toContain(": the staff's plan there orders them at one press.");
    const p = page(), towns = p.home.towns.filter((t) => t.state !== 'small'), fold = towns.findIndex((t) => t.region < 0 && !t.best);
    expect(towns.slice(0, fold).filter((t) => t.region >= 0).map((t) => t.region)).toEqual(w.best.map((o) => o.region));
    const backs = towns.slice(0, fold).filter((t) => t.region >= 0).map((t) => monthsIn(t.best!.effect));
    expect(backs).toEqual(backs.slice().sort((a, b) => a - b));
    expect(backs[backs.length - 1]).toBeLessThanOrEqual(36);
    expect(towns[fold]).toMatchObject({ town: `${w.small} more towns`, size: 'small gains', best: null, state: 'ready' });
    expect(towns[fold].note).toBe('Nothing they can build earns its price back within three years, or gives you what you are short of now. ALL lists them.');
    const small = p.home.towns.filter((t) => t.state === 'small');
    expect(small).toHaveLength(w.small);
    expect(small.every((t) => t.best && monthsIn(t.best.effect) > 36)).toBe(true);
    expect(p.home.tiles.find((t) => t.k === 'towns')!.sub).toMatch(new RegExp(`^${w.best.length} worth building in\\b`));
    expect(p.headline).toBe(`4,000 to spend, and ${w.best.length} towns are worth building in`);
    // A page made of rows: the worth-while towns, then the first eight of the rest with their number.
    expect(p.sections.find((x) => x.heading === 'SMALL GAINS')).toMatchObject({ text: `${w.small} more towns can take a building, and none that earns its price back within three years or gives you what you are short of now. The first eight:` });
    expect(p.sections.find((x) => x.heading === 'SMALL GAINS')!.rows).toHaveLength(8);
    const list = TC().page('towns') as Page;
    expect(list.headline).toBe(`${w.best.length} towns are worth building in`);
    expect(list.sections[0].rows.map((r) => monthsIn(r.lines[1])).slice(0, 5)).toEqual(w.best.slice(0, 5).map((o) => o.back));
  });

  it('none he can pay for, or none worth it: no row, though a town could build', () => {
    german(500);
    expect(todo().some((t) => t.k === 'page:home')).toBe(false);
    // Every market and factory that would pay stands already: what is left pays back in many years.
    const g = german(2000, (x) => { x.flags['cv:any'] = 1; for (const r of x.regions) if (r.ctrl === 'GER') x.flags[`cv:market:${r.id}`] = 3; });
    expect([townsWorth(g, 'GER', none).best.length, civicReach(g, 'GER').pays > 0]).toEqual([0, true]);
    expect(todo().some((t) => t.k === 'page:home')).toBe(false);
  });

  it('count what he is short of now: farms while the supplies run down, a hospital by his wounded while men are short, a factory where no town can raise a tank', () => {
    const g = german(4000, (x) => { const c = x.corps.find((k) => k.nat === 'GER' && !k.dead && x.regions[k.reg].owner === 'GER')!; x.flags.fieldhospitals = 1; c.wd = 1; });
    const farms = townsWorth(g, 'GER', { farms: 2, men: false }).all.filter((o) => o.line === 'farm');
    expect(farms).toHaveLength(2);
    expect(farms[0].need).toBe('Your supplies are running down, and this sends more.');
    expect(townsWorth(g, 'GER', none).all.some((o) => o.line === 'farm' || o.line === 'hospital')).toBe(false);
    const wards = townsWorth(g, 'GER', { farms: 0, men: true }).all.filter((o) => o.line === 'hospital');
    const hurt = g.corps.find((c) => c.wd === 1)!;
    if (g.flags.fieldhospitals === 1 && wards.length) {
      for (const o of wards) { expect([hurt.reg, ...g.regions[hurt.reg].nb]).toContain(o.region); expect(o.need).toMatch(/^Men are short, and this brings about [\d,]+ more of your wounded back each month\.$/); }
    }
    // Romania has one factory at Bucharest and a tank corps needs two.
    const r = start('ROM', 6000), cap = r.nations.ROM.capital;
    const town = page().home.towns.find((t) => t.region === cap)!, works = [town.best!, ...town.more].find((b) => b.line === 'factory')!;
    expect(works.effect).toMatch(/^No town of yours has the 2 factories a tank corps needs, and this gives you one that has\. Pays back /);
    expect(works.act).toBe(`home:factory:${cap}`);
    const done = TC().act(works.act) as { ok: boolean; note: string };
    expect([done.ok, done.note]).toEqual([true, expect.stringMatching(/^Factory at Bucharest ordered\. Due /)]);
    const after = war().nations.ROM;
    expect([after.queue.length, Math.round(after.pp * 100)]).toEqual([1, 6000 - works.cost]);
  });
});

// (The playtest of 25 December 2026: "factory at Bucharest" stood on Romania's list for eleven months. The plan leaves a
// factory to him, so no press but his own takes it off, and "your staff can see to this every month" was not true of it.)
describe('a factory he passes over', () => {
  const row = (): Todo | undefined => todo().find((t) => t.k === 'page:home' && /^YOU CAN PAY FOR /.test(t.t));
  it('is named for three months after the one it first stood in, and then rests, and no staff is said to see to it', () => {
    // Every other building that would pay stands already.
    start('ROM', 6000, (g) => { g.flags['cv:any'] = 1; for (const r of g.regions) if (r.ctrl === 'ROM') for (const line of ['market', 'farm', 'hall']) g.flags[`cv:${line}:${r.id}`] = 3; });
    // (In a full month the row stands with the chores: "you can pay for a building (THE HOME FRONT)".)
    const named = (): boolean => /you can pay for a building/i.test(todo().map((t) => `${t.t} ${t.tip}`).join(' ')), seen: [boolean, string][] = [];
    for (let k = 0; k < 6; k++) { seen.push([named(), row()?.tip ?? '']); if (k < 5) TC().endMonth(); }
    expect(seen.map((x) => x[0])).toEqual([true, true, true, true, false, false]);
    const said = seen.map((x) => x[1]).filter(Boolean);
    expect(said.length).toBeGreaterThan(0);
    for (const t of said) { expect(t).toContain('one building worth its price: factory at Bucharest'); expect(t).not.toContain('Your staff can see to'); }
    // The save keeps the count; once he builds it, the count is gone.
    TC().load((TC().save() as { text: string }).text);
    expect(named()).toBe(false);
    const cap = war().nations.ROM.capital;
    expect((TC().act(`home:factory:${cap}`) as { ok: boolean }).ok).toBe(true);
    TC().endMonth();
    expect((JSON.parse((TC().save() as { text: string }).text) as { flags: { todoStood?: Record<string, number> } }).flags.todoStood?.plant ?? 0).toBeLessThan(2);
  }, 60000);

  // (Romania and Turkey, 24 months at peace with the plan said once for every month: the factory's row stood there all the
  // same, and nothing on it said why.)
  it('says that a factory is his to decide while his staff builds up his towns every month', () => {
    start('ROM', 6000, (g) => { g.flags['cv:any'] = 1; for (const r of g.regions) if (r.ctrl === 'ROM') for (const line of ['market', 'farm', 'hall']) g.flags[`cv:${line}:${r.id}`] = 3; });
    const own = ' Your staff builds up your towns every month, but a factory is yours to decide.';
    for (let k = 0; k < 3 && !row(); k++) TC().endMonth(); // (in a full month the row stands with the chores)
    expect(row()!.tip.endsWith(own)).toBe(false);
    expect((TC().act('home:plan:every') as { ok: boolean }).ok).toBe(true);
    expect(row()!.tip).toMatch(new RegExp(` Open [A-Z ]+ to order it\\.${own.replace('.', '\\.')}$`));
  }, 60000);
});

describe("the staff's plan for a small purse", () => {
  it('keeps two months of upkeep and orders back, never more than 3,000, and a small country sees it', () => {
    const rich = start('GER', 60000);
    rich.nations.GER.queue.push({ ...({} as Game['nations'][string]['queue'][number]), id: 9e5, what: 'corps', name: 'x', region: 0, ordered: rich.turn, eta: rich.turn + 1, cost: 900 } as never);
    expect(planKeeps(rich, 'GER')).toBe(30);
    const g = start('ROM', 3400), keeps = planKeeps(g, 'ROM');
    expect(keeps).toBeCloseTo(2 * ledger(g, 'ROM').upkeepTotal, 6);
    expect(keeps).toBeLessThan(5);
    const plan = page().home.towns[0];
    expect([plan.region, plan.town, plan.size]).toEqual([-1, "The staff's plan", 'one press, 3 towns']);
    const last = [plan.best!, ...plan.more].filter((c) => c.act !== 'home:plan:every').pop()!; // (the last card is the standing order: every-month-r2.test.ts)
    expect(last.effect).toContain(`with at least ${Math.round(keeps * 100)} kept in hand, about two months of upkeep and orders`);
    const list = worthPlan(g, 'ROM', townsWorth(g, 'ROM', { farms: 0, men: false }).all, keeps, ledger(g, 'ROM').net).list;
    const was = Number(last.label.split(' ')[0]);
    expect([list.length, list.length >= 3]).toEqual([was, true]);
    // Best return first, and each is one he could order by hand: the press orders them all.
    const done = TC().act(last.act) as { ok: boolean; note: string };
    expect(done.ok).toBe(true);
    expect(war().nations.ROM.queue.map((b) => [b.region, b.item])).toEqual(list.map((o) => [o.region, o.line]));
    expect(war().nations.ROM.pp).toBeGreaterThanOrEqual(keeps - 1e-9);
  });

  it('says to save for the best building where it is up to three months off, and buys nothing poorer', () => {
    const price = Math.round(townsWorth(start('ITA'), 'ITA', { farms: 0, men: false }).best[0].cost * 100), has = price + 40;
    const g = start('ITA', has), was = (TC().save() as { text: string }).text;
    const keeps = planKeeps(g, 'ITA'), net = ledger(g, 'ITA').net, w = townsWorth(g, 'ITA', { farms: 0, men: false });
    const best = w.best[0], months = Math.ceil((best.cost + keeps - has / 100) / net);
    expect([best.town, best.label, best.cost <= has / 100, months > 0 && months <= 3]).toEqual(['Rome', 'Market hall', true, true]);
    const plan = page().home.towns[0];
    expect(plan).toMatchObject({ region: -1, town: "The staff's plan", size: 'save for the best', best: null, more: [] });
    expect(plan.note).toBe(`Save ${months === 1 ? 'one more month' : `${['', '', 'two', 'three'][months]} more months`} for the market hall at Rome: it pays back in ${best.back} months. The plan keeps ${Math.round(keeps * 100).toLocaleString('en-US')} in hand, about two months of upkeep and orders; BUILD on its own row orders it today out of that.`);
    expect(page().sections[0]).toMatchObject({ heading: "THE STAFF'S BUILDING PLAN", rows: [{ title: 'Save for the best', lines: [plan.note], buttons: [] }] });
    expect(TC().act('home:plan:100')).toMatchObject({ ok: false, note: 'The staff has nothing to order for that now.' });
    expect((TC().save() as { text: string }).text).toBe(was);
    // Short of the price itself, the months still count what the plan keeps, and it says so beside the row's own months.
    start('ITA', price - 40);
    expect(page().home.towns[0].note).toMatch(/^Save (one|two|three) more months? for the market hall at Rome: it pays back in \d+ months\. That leaves [\d,]+ in hand, about two months of upkeep and orders\.$/);
  });

  it('leaves a dearer building four months off for one he can have, and orders nothing in a town he has queued for himself', () => {
    const g = start('ROM', 1000), w = townsWorth(g, 'ROM', { farms: 0, men: false });
    const poor = worthPlan(g, 'ROM', w.all, 0, 0.5), only = poor.list.length ? poor.list[0] : null;
    expect([only?.town, only?.label, poor.save]).toEqual([w.all[0].town, w.all[0].label, null]);
    // (1,000 pays for the first; at 50 a month nothing dearer than what is left is waited for, and nothing cheaper fits)
    g.townQueue = { ROM: [{ region: w.all[0].region, line: 'school', level: 1 }] };
    expect(worthPlan(g, 'ROM', w.all, 0, 0.5).list.some((o) => o.region === w.all[0].region)).toBe(false);
    expect([g.nations.ROM.queue.length, Math.round(g.nations.ROM.pp * 100)]).toEqual([0, 1000]);
  });
});
