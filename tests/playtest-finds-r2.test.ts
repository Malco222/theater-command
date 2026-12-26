// Release 2: the finds of the whole-war playtest of 22 December 2026 that waited for a second pass (the campaign played
// through, great powers and small countries, by a player who reads only what the 3D game is sent).
//
// A. The chief's list never emptied: "185 TOWNS CAN BUILD", "A TRADING HOUSE STANDS IDLE" and "N TOWNS IN RUINS" stood
//    in it month after month, so a row that mattered looked like one that never left. A standing job left as it is for
//    three months running goes to the foot of the list, and two or more of them are one row there.
// B. The month report's home box read "1 commerce building finished" beside the news "The market hall at New York is
//    finished.": the same building twice, and once without its name. It is told once, by its name.
// D. The war diary said "Quiet on every front" in months when provinces were lost, and the report's row for it read
//    "From the war diary: September 1940." and no more.
// E. The BUILD board showed a small country only the arm's own three divisions, twenty months of saving away, while one
//    division was six. The board offers the size the country can pay for and man.
// G. Nobody said when enemy ground lay open: a player who did not know that empty ground is marched into stood idle
//    for years. The list names it, and a press takes the army beside it in hand.
//
// Rules, data and the doorway file only: the 3D game draws the list's rows and the board's cards as it is sent them.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { CIVIC, deliverCivic, orderCivic, setTitles, titlesOn } from '../src/campaign/buildings';
import { setDamage } from '../src/campaign/citydamage';
import { DIARY, diaryEntry, diaryMonth, setDiary } from '../src/campaign/diary';
import { createGame, headline, placeName } from '../src/campaign/game';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { townName } from '../src/campaign/towns';
import { orderRepair } from '../src/campaign/turn';
import { planKeeps } from '../src/campaign/townworth';
import { sizeTerms } from '../src/campaign/unitcards';
import { turnToDate } from '../src/core/ticket';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Todo { k: string; t: string; tip: string; tone?: number }
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const todo = (): Todo[] => (TC().view() as { todo: Todo[] }).todo;
const stoodIn = (g: Game): Record<string, number> | undefined => (g.flags as unknown as Record<string, Record<string, number> | undefined>).todoStood;
const setStood = (g: Game, v: unknown): void => { (g.flags as unknown as Record<string, unknown>).todoStood = v; };

// The switches the 3D game ships ON (Release2Ship.cpp): a campaign there is started, and then these are set.
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

// The 3D game shows THE HOME FRONT behind its one BUILD door; the doorway file reads both as the page is asked for.
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown };
const board = (): void => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; };
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; });

/** A campaign as the 3D game starts it on Brian's map: the wider chart, then the shipped switches. */
function start(human: string, ship = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship });
  TC().r2Ship(ship);
}

/** A country's provinces, the ones with most factories and points first: damage to these costs it something every month. */
const richest = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.ctrl === nat).sort((a, b) => b.fac - a.fac || b.vp - a.vp || a.id - b.id);

const OPEN_ROAD = /^(THE ROAD TO .+ IS OPEN|ENEMY GROUND LIES OPEN|ONLY A TOWN GUARD HOLDS .+|A TOWN HAS ONLY ITS GUARD|NO ARMY BARS THE WAY.*)$/;

describe('the chief\'s list says when enemy ground lies open (find G)', () => {
  it('names empty enemy ground beside an army of his once he is at war, and a press takes that army in hand', () => {
    start('TUR');
    // At peace nothing is anybody's to march into.
    expect(todo().some((r) => OPEN_ROAD.test(r.t))).toBe(false);
    expect((TC().declare('BUL') as { ok: boolean }).ok).toBe(true);
    const row = todo().find((r) => OPEN_ROAD.test(r.t))!;
    expect(row, todo().map((r) => r.t).join(' | ')).toBeDefined();
    expect(row.t).toBe('THE ROAD TO PLOVDIV IS OPEN');
    // (The 3D game draws a row whose key begins 'goto:' as a town about to be lost. 'siege:<province>' goes to that
    // province and picks up the army in it: the army's own, not the enemy's.)
    const from = Number(/^siege:(\d+)$/.exec(row.k)?.[1] ?? -1);
    expect(row.tone ?? 0).toBe(0);
    const g = game();
    const plovdiv = g.regions.find((r) => r.name === 'Plovdiv')!;
    expect(g.regions[from].ctrl).toBe('TUR');
    expect(g.regions[from].nb).toContain(plovdiv.id);
    const mine = g.corps.filter((c) => c.nat === 'TUR' && !c.dead && c.reg === from);
    expect(mine.length).toBeGreaterThan(0);
    expect(plovdiv.ctrl).toBe('BUL');
    expect(g.corps.some((c) => !c.dead && c.reg === plovdiv.id)).toBe(false);
    expect(row.tip).toContain('Plovdiv');
    expect(mine.some((c) => row.tip.includes(c.name))).toBe(true);
    expect(row.tip).toMatch(/A press takes that army in hand: the map marks the ground it can take\.$/);
    // It is among the five rows the 3D game shows.
    expect(todo().indexOf(row)).toBeLessThan(5);

    // An enemy corps on that ground: it is a battle now, and the attack card's to tell, not this row's.
    const foe = g.corps.find((c) => c.nat === 'BUL' && !c.dead)!;
    foe.reg = plovdiv.id;
    expect(TC().load(saveGame(g))).toBeTruthy();
    expect(todo().some((r) => /PLOVDIV/.test(r.t))).toBe(false);
  }, 120000);

  it('says nothing of ground he is not at war over, nor to a country at peace', () => {
    start('GER');
    // Germany opens at war with Poland, whose armies stand on its border: whatever is named is Polish or an ally's of Poland.
    const g = game();
    for (const r of todo().filter((x) => OPEN_ROAD.test(x.t))) {
      const from = Number(/^siege:(\d+)$/.exec(r.k)![1]);
      expect(g.regions[from].ctrl).toBe('GER');
      expect(g.regions[from].nb.some((id) => g.nations.GER.atWar.includes(g.regions[id].ctrl))).toBe(true);
    }
    start('SWE');
    expect(todo().some((r) => OPEN_ROAD.test(r.t))).toBe(false);
  }, 120000);
});

describe('standing jobs go to the foot of the chief\'s list (find A)', () => {
  it('counts the months a standing job is shown as each opens, keeps the count in a save and not in the war, and forgets it in a new war', () => {
    board();
    start('GER');
    expect(todo().some((r) => /WORTH BUILDING IN$/.test(r.t))).toBe(true);
    expect(stoodIn(game())).toBeUndefined();
    TC().endMonth();
    expect(stoodIn(game())?.towns).toBe(1);
    TC().endMonth();
    const kept = text();
    expect(stoodIn(loadGame(kept)! as Game)?.towns).toBe(2);
    // (Loaded, the count is the table's again, and the next save carries it on.)
    expect(TC().load(kept)).toBeTruthy();
    expect(stoodIn(game())?.towns).toBe(2);
    start('GER');
    expect(stoodIn(game())).toBeUndefined();
  }, 240000);

  it('still counts for a player who has spent his money by the month\'s end (the playtest\'s Turkey and America)', () => {
    board();
    start('GER');
    TC().endMonth();
    expect(stoodIn(game())?.towns).toBe(1);
    // He spends the treasury on other things: as the month ends it holds no more than his staff keeps in hand, and the row is gone.
    const g = game();
    g.nations.GER.pp = planKeeps(g, 'GER');
    expect(TC().load(saveGame(g))).toBeTruthy();
    expect(todo().some((r) => /WORTH BUILDING IN$/.test(r.t))).toBe(false);
    // The next month opens with its income, the row is back (among the chores: the French beside the Saar take a row of
    // their own by now, arrived.ts), and it was left a second month: it is not a new job.
    TC().endMonth();
    expect(todo().some((r) => /WORTH BUILDING IN$|CHORES WAIT$/.test(r.t))).toBe(true);
    expect(stoodIn(game())?.towns).toBe(2);
  }, 240000);

  // (Sweden for these two: at peace nothing damages a town or hands him a damaged one between two months, so the
  // numbers are the test's own.)
  it('starts again from nothing once he does the job: a building ordered in a town, a town repaired', () => {
    board();
    start('SWE');
    const g = game();
    const [first, second] = richest(g, 'SWE');
    setDamage(g, first, 12);
    setDamage(g, second, 12);
    g.nations.SWE.pp += 80000;
    setStood(g, { towns: 9, ruins: 9, 'ruins:at': 2 });
    // Left alone, both are counted on as the next month opens.
    expect(TC().load(saveGame(g))).toBeTruthy();
    expect(todo().at(-1)!.t, todo().map((r) => r.t).join(' | ')).toBe('2 STANDING JOBS');
    TC().endMonth();
    expect(stoodIn(game())).toMatchObject({ towns: 10, ruins: 10, 'ruins:at': 2 });

    // A building ordered in a town this month: the towns' job was done, and is a new job next month.
    const built = loadGame(saveGame(g))! as Game;
    const town = built.regions.find((r) => r.ctrl === 'SWE' && orderCivic(built, 'SWE', r.id, 'market') !== null)!;
    expect(town).toBeDefined();
    expect(TC().load(saveGame(built))).toBeTruthy();
    TC().endMonth();
    expect(stoodIn(game())).toMatchObject({ towns: 1, ruins: 10 });
    expect(todo().some((r) => /WORTH BUILDING IN/.test(r.t))).toBe(true);

    // A town repaired this month: the damaged towns' job was done, and the one still damaged is a new job next month.
    const mended = loadGame(saveGame(g))! as Game;
    expect(orderRepair(mended, first.id)).toBe(true);
    expect(TC().load(saveGame(mended))).toBeTruthy();
    TC().endMonth();
    const stood = stoodIn(game())!;
    expect(stood.towns).toBe(10);
    expect(stood.ruins).toBe(1);
    expect(stood['ruins:at']).toBeUndefined();
    expect(todo().some((r) => / IS DAMAGED$/.test(r.t))).toBe(true);
  }, 240000);

  it('makes one row of two or more after three months shown fresh, names each in it, and does not believe a count that reads wrong', () => {
    board();
    start('GER');
    const g = game();
    const berlin = g.regions[g.nations.GER.capital];
    setDamage(g, berlin, 12);
    g.nations.GER.pp += 50000;
    setStood(g, { towns: 4, ruins: 4, 'ruins:at': 1 });
    expect(TC().load(saveGame(g))).toBeTruthy();
    const rows = todo();
    const heap = rows.at(-1)!;
    expect(heap.t, rows.map((r) => r.t).join(' | ')).toBe('2 STANDING JOBS');
    expect(heap.tip).toContain(`${townName(berlin)} is damaged (DAMAGED TOWNS)`);
    expect(heap.tip).toMatch(/towns are worth building in \(BUILD\)/); // (find 5 of the campaign playtest of 24 December 2026)
    expect(heap.tip).toMatch(/A press opens the first\.$/);
    expect(heap.k).toBe('page:repairs');
    expect(rows.filter((r) => /WORTH BUILDING IN$| IS DAMAGED$| TOWNS DAMAGED$/.test(r.t))).toEqual([]);

    // Shown fresh at three openings is not yet left for three months: both stand as they did.
    const h = loadGame(saveGame(g))! as Game;
    setStood(h, { towns: 3, ruins: 3 });
    expect(TC().load(saveGame(h))).toBeTruthy();
    TC().act('desk:research:staff'); // (the ground his armies could take has a row since the sixth round: this leaves room for both)
    expect(todo().some((r) => /STANDING JOBS$/.test(r.t))).toBe(false);
    expect(todo().some((r) => / IS DAMAGED$/.test(r.t))).toBe(true);

    // One job folded and one fresh: the folded one waits at the foot as itself, under the fresh one.
    const one = loadGame(saveGame(g))! as Game;
    setStood(one, { towns: 2, ruins: 6, 'ruins:at': 1 });
    expect(TC().load(saveGame(one))).toBeTruthy();
    TC().act('desk:research:staff');
    const after = todo();
    expect(after.some((r) => /STANDING JOBS$/.test(r.t))).toBe(false);
    expect(after.at(-1)!.t).toMatch(/ IS DAMAGED$/);
    expect(after.at(-2)!.t).toMatch(/WORTH BUILDING IN$/);

    // A save's count that does not read right is not believed.
    const bad = loadGame(saveGame(g))! as Game;
    setStood(bad, { towns: 'always', ruins: -4 });
    expect(TC().load(saveGame(bad))).toBeTruthy();
    expect(todo().some((r) => /STANDING JOBS$/.test(r.t))).toBe(false);
    expect(stoodIn(game())).toBeUndefined();
  }, 240000);

  it('calls folded damage news again only when a quarter more towns are damaged, and never when fewer are (the playtest\'s Germany: 54 months of 55)', () => {
    board();
    start('SWE');
    const g = game();
    const towns = richest(g, 'SWE').slice(0, 5);
    expect(towns.length).toBe(5);
    g.nations.SWE.pp += 400000;
    const damaged = (n: number, at: number): Todo[] => {
      const h = loadGame(saveGame(g))! as Game;
      for (const r of towns.slice(0, n)) setDamage(h, r, 30); // (enough in the poorest of the five to be worth its price, repairs.ts REPAIR_BACK)
      setStood(h, { ruins: 6, 'ruins:at': at });
      expect(TC().load(saveGame(h))).toBeTruthy();
      TC().endMonth();
      return todo();
    };
    const DAMAGE = / TOWNS DAMAGED$| TOWNS IN RUINS$/;
    const fresh = (rows: Todo[]): boolean => { const i = rows.findIndex((r) => DAMAGE.test(r.t)); return i >= 0 && i < rows.findIndex((r) => /WORTH BUILDING IN/.test(r.t)); };
    const count = (rows: Todo[]): number => Number(/^(\d+) TOWNS/.exec(rows.find((r) => DAMAGE.test(r.t))?.t ?? '')?.[1] ?? 0);

    // Folded at four towns. Four a month later is the same old job, and so is three: it stays at the foot.
    let rows = damaged(4, 4);
    expect(count(rows), rows.map((r) => r.t).join(' | ')).toBe(4);
    expect(fresh(rows)).toBe(false);
    expect(stoodIn(game())).toMatchObject({ ruins: 7, 'ruins:at': 4 });
    rows = damaged(3, 4);
    expect(count(rows)).toBe(3);
    expect(fresh(rows)).toBe(false);
    expect(stoodIn(game())).toMatchObject({ ruins: 7, 'ruins:at': 4 });
    // Five towns is a quarter more than four: news again, in its own place, and counted from one.
    rows = damaged(5, 4);
    expect(count(rows)).toBe(5);
    expect(fresh(rows)).toBe(true);
    expect(stoodIn(game())!.ruins).toBe(1);
    expect(stoodIn(game())!['ruins:at']).toBeUndefined();
  }, 240000);
});

describe('the BUILD board offers a corps at the size the country can raise (find E)', () => {
  // (Without Quick building, which gives a small country money at once and offers what this turn's money buys, however near
  // the whole corps is: tests/raiseboard-r2.test.ts asks after its sizes.)
  const slow = SHIP.filter((id) => id !== 'quickbuildrule');
  interface Raise { key: string; group: string; label: string; cost: number; months: number; where: string; note: string; ok: boolean; why: string; act: string }
  interface Size { divs: number; cost: number; months: number; ok: boolean }
  const raise = (): Raise[] => (TC().page('home') as { home: { raise: Raise[] } }).home.raise;
  const inf = (): Raise => raise().find((x) => x.key === 'corps:inf')!;
  const sizesAt = (g: Game, nat: string): Size[] => (TC().province(g.nations[nat].capital) as { raise: { kind: string; sizes: Size[] }[] }).raise.find((x) => x.kind === 'inf')!.sizes;

  it('Greece on its first day is shown one division, at the price and months a town\'s TROOPS tab gives it', () => {
    board();
    start('GRE', slow);
    const g = game();
    const card = inf();
    const one = sizesAt(g, 'GRE').find((x) => x.divs === 1)!, three = sizesAt(g, 'GRE').find((x) => x.divs === 3)!;
    expect(card.label).toBe('Infantry corps, 1 division');
    expect(card.act).toBe('home:raise:inf:1');
    expect(card.cost).toBe(one.cost);
    expect(card.months).toBe(one.months);
    expect(card.cost).toBeLessThan(three.cost);
    expect(card.ok).toBe(false);
    expect(card.why).toMatch(/ short: the treasury holds /);
    expect(card.note).toBe(`Smaller than the usual corps of 3 divisions (${three.cost.toLocaleString('en-US')}), which is about ${/about (\d+) months/.exec(card.note)?.[1]} months of saving away. A town's TROOPS tab raises any size.`);
    // (the key is the arm's still: the 3D game's picture and its x1 x2 x3 go by it)
    expect(card.key).toBe('corps:inf');
    // An arm that waits on a technology or a factory keeps its own card and its own reason.
    for (const r of raise().filter((x) => /^Needs /.test(x.why))) expect(r.act.startsWith('home:order:'), r.label).toBe(true);
  }, 120000);

  it('one press raises that division once the treasury holds its price, where the arm\'s own card could not be pressed', () => {
    board();
    start('GRE', slow);
    const g = game();
    g.nations.GRE.pp = sizeTerms(g, 'GRE', 'inf', 1)!.cost + 1;
    expect(TC().load(saveGame(g))).toBeTruthy();
    const card = inf();
    expect(card.label).toBe('Infantry corps, 1 division');
    expect(card.ok, card.why).toBe(true);
    expect(card.why).toBe('');
    // With nothing else on order the list says so: a small country's first division is such an order.
    expect(todo().some((r) => r.t === 'NOTHING IS ON ORDER')).toBe(true);
    const was = g.nations.GRE.queue.length;
    const done = TC().act(card.act, -1) as { ok: boolean; note: string };
    expect(done.ok, done.note).toBe(true);
    expect(done.note).toMatch(/ ordered\. Due [A-Z][a-z]+ \d{4}\.$/);
    const now = game().nations.GRE.queue;
    expect(now.length).toBe(was + 1);
    expect(now.at(-1)).toMatchObject({ what: 'corps', kind: 'inf', divs: 1 });
    // The treasury is spent: a second press is refused, and nothing more is ordered.
    const again = TC().act(card.act, -1) as { ok: boolean; note: string };
    expect(again.ok).toBe(false);
    expect(game().nations.GRE.queue.length).toBe(was + 1);
    // A size the rules do not have is refused in words.
    expect((TC().act('home:raise:inf:9', -1) as { ok: boolean }).ok).toBe(false);
    expect((TC().act('home:raise:nosucharm:1', -1) as { ok: boolean }).ok).toBe(false);
  }, 120000);

  it('leaves the arm\'s own card to a country that can pay for it, or will within two months', () => {
    board();
    start('GER', slow);
    expect(inf().label).toBe('Infantry corps');
    expect(inf().act).toBe('home:order:corps:inf');
    // Greece a whisker short of the whole corps: the card is the whole corps, a month of saving away.
    start('GRE', slow);
    const g = game();
    g.nations.GRE.pp = sizeTerms(g, 'GRE', 'inf', 3)!.cost - 1;
    expect(TC().load(saveGame(g))).toBeTruthy();
    expect(inf().label).toBe('Infantry corps');
    expect(inf().act).toBe('home:order:corps:inf');
    expect(inf().ok).toBe(false);
    // And with the men for two divisions only, it is two the board offers, whatever the treasury holds.
    const h = loadGame(saveGame(g))! as Game;
    h.nations.GRE.pp = sizeTerms(h, 'GRE', 'inf', 3)!.cost * 4;
    (h.flags as unknown as Record<string, number>)['mp:GRE'] = 2.5;
    expect(TC().load(saveGame(h))).toBeTruthy();
    expect(inf().label).toBe('Infantry corps, 2 divisions');
    expect(inf().act).toBe('home:raise:inf:2');
    expect(inf().ok, inf().why).toBe(true);
    expect(inf().note).toMatch(/^Smaller than the usual corps of 3 divisions \([\d,]+\), which takes more men than the reserve has\. /);
  }, 240000);
});

describe('the month report names a finished town building once (find B)', () => {
  const war = (): Game => startOpen(createGame(3, 'GER'));
  /** A level of a line of building ordered at a town of his and handed over within the month, as the month's end does it. */
  function build(g: Game, r: Region, line: string): { mark: ReturnType<typeof monthMark>; news: string } {
    g.nations.GER.pp += 100000;
    const b = orderCivic(g, 'GER', r.id, line)!;
    expect(b, `${line} at ${r.name}`).not.toBeNull();
    const mark = monthMark(g, 'GER');
    g.nations.GER.queue = g.nations.GER.queue.filter((x) => x.id !== b.id);
    const news = deliverCivic(g, 'GER', b)!;
    g.headlines.push({ turn: g.turn, week: 2, kind: 'info', text: news, nat: 'GER', region: r.id });
    return { mark, news };
  }
  const town = (g: Game, n = 0): Region => g.regions.filter((r) => r.owner === 'GER' && r.ctrl === 'GER' && orderable(g, r))[n];
  const orderable = (g: Game, r: Region): boolean => { const h = loadGame(saveGame(g))! as Game; h.nations.GER.pp += 100000; return orderCivic(h, 'GER', r.id, 'market') !== null; };

  it('as a delivery by its own name and town, with no number before it, and the line of news is not said again', () => {
    const g = war();
    const r = town(g);
    const { mark, news } = build(g, r, 'market');
    const level = CIVIC.lines.find((l) => l.id === 'market')!.levels[0];
    expect(news).toBe(`The ${level.toLowerCase()} at ${townName(r)} is finished.`);
    const card = monthCard(g, mark, 'GER', { whole: true });
    const row = card.home.find((x) => x.region === r.id)!;
    expect(row).toMatchObject({ text: `${level} finished`, place: townName(r), bare: true, count: 1 });
    expect(card.home.some((x) => /building/.test(x.text))).toBe(false);
    expect([...card.also, ...card.alsoFull].some((t) => t.includes(news))).toBe(false);
  });

  it('where the news also gives the town its title, the news tells it whole and the delivery is left out', () => {
    const g = war();
    setTitles(g, true);
    expect(titlesOn(g)).toBe(true);
    const r = town(g);
    // (The level that earns the title: the ones below it are put in place first, each in its own month.)
    let last = build(g, r, 'market');
    for (let lv = 1; lv < CIVIC.titles.level; lv++) last = build(g, r, 'market');
    expect(last.news).toMatch(new RegExp(`^The .+ at ${townName(r)} is finished\\. ${townName(r)} is now an? .+\\.$`));
    const card = monthCard(g, last.mark, 'GER', { whole: true });
    expect(card.home.some((x) => x.region === r.id)).toBe(false);
    expect([...card.also, ...card.alsoFull].some((t) => t.includes(`${townName(r)} is now a`))).toBe(true);
  });
});

describe('the war diary tells of ground that changed hands without a battle (find D)', () => {
  const war = (): Game => startOpen(createGame(3, 'GER'));
  const month = 5;
  const quiet = (g: Game): boolean => DIARY.quiet.some((q) => diaryEntry(g) === `${turnToDate(month).label}. ${q}`);
  /** Provinces of Germany's own, the worthiest first, with no battle fought over them. */
  const own = (g: Game): Region[] => g.regions.filter((r) => r.owner === 'GER' && r.ctrl === 'GER').sort((a, b) => b.fac - a.fac || a.id - b.id);
  const lose = (g: Game, r: Region, to: string): void => { r.ctrl = to; r.prev = 'GER'; r.since = month; };

  it('never says "quiet" of a month in which the enemy took ground from him, and names it', () => {
    const g = war();
    g.turn = month + 1;
    g.reports = g.reports.filter((r) => r.turn !== month);
    expect(g.nations.GER.atWar).toContain('POL');
    expect(quiet(g)).toBe(true);
    const [a, b, c, d] = own(g);
    lose(g, a, 'POL');
    expect(quiet(g)).toBe(false);
    const one = diaryEntry(g)!;
    expect(one.startsWith(`${turnToDate(month).label}. `)).toBe(true);
    expect(one).toContain(placeName(a.name));
    expect(one).toContain('Polish');
    expect(one).not.toMatch(/\{\w+\}/);
    lose(g, b, 'POL'); lose(g, c, 'POL'); lose(g, d, 'POL');
    expect(diaryEntry(g)).toContain(`${placeName(a.name)}, ${placeName(b.name)} and 2 more provinces`);
  });

  it('tells of ground taken without a battle, and of both; ground that changed hands in peace or in another month is not its business', () => {
    const g = war();
    g.turn = month + 1;
    g.reports = g.reports.filter((r) => r.turn !== month);
    const polish = g.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'POL').sort((a, b) => b.fac - a.fac || a.id - b.id);
    const take = (r: Region, when = month): void => { r.prev = r.ctrl; r.ctrl = 'GER'; r.since = when; };
    take(polish[0]);
    const won = diaryEntry(g)!;
    expect(quiet(g)).toBe(false);
    expect(won).toContain(placeName(polish[0].name));
    expect(DIARY.wonQuiet.some((t) => won.endsWith(t.replace('{gained}', placeName(polish[0].name))))).toBe(true);
    const gone = own(g)[0];
    lose(g, gone, 'POL');
    const both = diaryEntry(g)!;
    expect(both).toContain(placeName(gone.name));
    expect(DIARY.wonAlso.some((t) => both.endsWith(t.replace('{gained}', placeName(polish[0].name))))).toBe(true);

    const h = war();
    h.turn = month + 1;
    h.reports = h.reports.filter((r) => r.turn !== month);
    // Another month's taking; and a province gone to a country he is not at war with.
    const hp = h.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'POL');
    hp[0].prev = 'POL'; hp[0].ctrl = 'GER'; hp[0].since = month - 1;
    const peaceful = Object.keys(h.nations).find((n) => n !== 'GER' && h.nations[n].alive && !h.nations.GER.atWar.includes(n))!;
    const mine = h.regions.find((r) => r.owner === 'GER' && r.ctrl === 'GER')!;
    mine.ctrl = peaceful; mine.prev = 'GER'; mine.since = month;
    expect(DIARY.quiet.some((q) => diaryEntry(h) === `${turnToDate(month).label}. ${q}`)).toBe(true);
  });

  it('is told in the news with its month before the colon, so that the line\'s first sentence is the entry\'s news', () => {
    const g = war();
    setDiary(g, true);
    g.turn = month + 1;
    g.reports = g.reports.filter((r) => r.turn !== month);
    // (The Ruhr: a place whose name takes "the" inside a sentence, which the news gives every place by itself.)
    const ruhr = g.regions.find((r) => r.name === 'Ruhr' && r.ctrl === 'GER')!;
    lose(g, ruhr, 'POL');
    const told: string[] = [];
    const before = g.headlines.length;
    diaryMonth(g, 'GER', (t) => { told.push(t); headline(g, 'info', t, 'GER'); });
    expect(told.length).toBe(1);
    expect(told[0]).toContain('the Ruhr');
    expect(g.headlines.slice(before).map((h) => h.text)).toEqual([told[0]]);
    const label = turnToDate(month).label;
    expect(told[0].startsWith(`From the war diary, ${label}: `)).toBe(true);
    // (What a month report's row gives of a line of news: its first sentence.)
    const first = /^.*?[.!?](?=\s|$)/.exec(told[0])![0];
    expect(first.length).toBeGreaterThan(`From the war diary, ${label}: `.length + 20);
    // The diary's own page keeps the entry as it was written, its month at its head.
    expect(g.stories.diary).toEqual([{ t: month, text: `${label}. ${told[0].slice(`From the war diary, ${label}: `.length)}` }]);
  });
});
