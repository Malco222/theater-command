// The picture steps of the second round after the campaign feel playtest (Tools/map_feel/feel2.steps.txt): every
// sentence that file tells the Mac's reader to look for is asked of the rules here, on the start the steps make (the
// wider chart, seed 1, the rows that ship on) and on the saved war that lies beside the file. So a change of words is
// seen here before a Mac run is read against a stale file. Nothing of how it looks can be pinned here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp: without them the list has no row for
// the towns that can build. Added with the third round's file, 24 December 2026: every sentence here held with them)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel2.steps.txt');
/** The file's notes as one line of text, so that a sentence folded over two lines is still found. */
const notes = steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' ').replace(/\s+/g, ' ');
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function start(human: string): void {
  const door = TC().starts() as { level: string; depth: string; history: number };
  TC().start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
  TC().r2Ship(SHIP);
}
const todo = (): string[] => TC().view().todo.map((t: { t: string }) => t.t);
const says = (sentence: string): void => { expect(notes).toContain(sentence.replace(/\s+/g, ' ')); };

describe('the second round\'s picture steps say what the rules give', () => {
  it('starts its four scenes as written', () => {
    const lines = steps.split('\n').filter((l) => l && !l.startsWith('#'));
    expect(lines.filter((l) => /^(start|load)\t/.test(l))).toEqual(['start\tGRE 1939-09 seed 1', 'start\tFIN 1939-09 seed 1', 'load\tfeel2-ger-may1941.save.json', 'start\tGER 1939-09 seed 1']);
    expect(lines).toHaveLength(23);
    // (the two steps the Mac's run of 24 December 2026 could not press: the player's step reader has no O key, and the
    // first BUILD on the screen is the top bar's)
    expect(lines).toContain('open-page\tgoals');
    expect(lines.filter((l) => l.startsWith('press\tBUILD'))).toEqual(['press\tBUILD#2']);
    // (Quick building, ON since 24 December 2026: the BUILD door opens on UNITS, and the towns' board stands under CITIES)
    lines.forEach((l, i) => { if (l === 'key\t1') expect(lines[i + 1]).toBe('press\tCITIES'); });
  });

  it('Greece: the list ends with the aim, and the objectives page has its entry', () => {
    start('GRE');
    // (Quick building gives a small country money on its first day: the two rows on spending it stand before the empty ministries.)
    expect(todo()).toEqual(['YOUR GOAL NEEDS A LEAGUE', '2 RESEARCH TEAMS ARE IDLE', 'NOTHING IS ON ORDER', '2 TOWNS ARE WORTH BUILDING IN', 'NEXT AIM: NEW RESEARCH']);
    says('YOUR GOAL NEEDS A LEAGUE, 2 RESEARCH TEAMS ARE IDLE, NOTHING IS ON ORDER, 2 TOWNS ARE WORTH BUILDING IN, NEXT AIM: NEW RESEARCH');
    const entry = TC().page('goals').sections.find((s: { heading: string }) => s.heading.startsWith('NEXT AIM'));
    expect(entry.heading).toBe('NEXT AIM  \u00B7  NEW RESEARCH');
    expect(entry.text.split('\n')).toEqual(['Your research teams finish one more project by the end of August 1940: 2 in all.', 'An offer, never a duty: nothing is lost by leaving it, and another follows.', 'It runs to the end of August 1940 (12 months left).']);
    for (const line of entry.text.split('\n')) says(line);
    expect(entry.rows[0].title).toBe('\u25CB  2 research projects finished');
    expect(entry.rows[0].lines).toEqual(['1 finished today: one more to come. 2 of your research teams stand idle: open RESEARCH and give them work.']);
    says(entry.rows[0].lines[0]);
    // (the screen the aim speaks of is one press away)
    expect(entry.rows[0].buttons.map((b: { label: string; act: string }) => [b.label, b.act])).toEqual([['OPEN RESEARCH', 'open:research']]);
    says(`with a button ${entry.rows[0].buttons[0].label}`);
  }, 60000);

  // (What the board says where nothing can be paid for, BUILD ON DAY ONE, is pinned in tests/build-day-one-r2.test.ts: with
  // Quick building on, a small country has money on its first day.)
  it('Finland: something can be paid for on the first day, and the list has five rows', () => {
    start('FIN');
    expect(todo()).toHaveLength(5);
    expect(todo().slice(3)).toEqual(['NOTHING IS ON ORDER', '2 TOWNS ARE WORTH BUILDING IN']);
    const p = TC().page('home');
    expect(p.title).toBe('BUILD  \u00B7  FINLAND  \u00B7  SEPTEMBER 1939  \u00B7  A TURN IS A MONTH');
    says(p.title);
    expect(p.headline).toBe('2,188 to spend, +889 a month');
    says(`"${p.headline}"`);
    const first = 'You raise the forces and run the towns and trade yourself.';
    expect(p.home.staff.line.startsWith(first)).toBe(true);
    says(first);
    // (find 48 of the campaign playtest of 25 December 2026: the plan is offered from two buildings on)
    const [plan, town] = p.home.towns;
    expect([plan.region, plan.town, plan.size, plan.best.label, plan.best.cost, plan.best.ok]).toEqual([-1, "The staff's plan", 'one press, 2 towns', '2 buildings', 1620, true]);
    says('as the first row "The staff\'s plan" with the kind "one press, 2 towns" and "2 buildings" for 1,620, and as the first town Helsinki, "capital", its building the market hall for 810, each with a lit BUILD');
    expect([town.town, town.size]).toEqual(['Helsinki', 'capital']);
    expect([town.best.label, town.best.cost, town.best.ok]).toEqual(['Market hall', 810, true]);
    expect(town.region).toBeGreaterThanOrEqual(0);
  }, 60000);

  // (re-pinned with find 5 of the campaign playtest of 24 December 2026: the plan orders the best return first, and the
  // list counts the towns worth building in)
  it('Germany, May 1941: the plan in three sizes, and what one press does', () => {
    TC().load(read('../unreal/TheaterCommand/Tools/map_feel/feel2-ger-may1941.save.json'));
    TC().r2Ship(SHIP);
    expect(TC().view().date).toBe('May 1941');
    const p = TC().page('home');
    expect(p.headline).toBe('27,548 to spend, +4,794 a month');
    expect(p.home.tiles.find((t: { k: string }) => t.k === 'towns').sub).toMatch(/^22 worth building in /);
    says(`"${p.headline}"`);
    const row = p.home.towns[0];
    expect([row.region, row.town, row.size]).toEqual([-1, "The staff's plan", 'one press, many towns']);
    expect([row.best, ...row.more].map((b: { label: string; cost: number; months: number }) => [b.label, b.cost, b.months])).toEqual([['8 buildings', 6280, 3], ['17 buildings', 13390, 3], ['22 buildings', 16780, 3], ['15 buildings, and so every month', 11770, 3]]);
    expect(row.best.effect.startsWith('Up to a quarter of the treasury, in 8 towns: market hall at Hanover, market hall at Magdeburg, merchant quarter at Munich and 5 more. The best return comes first, in every town you hold, and only what earns its price back ')).toBe(true);
    says('Up to a quarter of the treasury, in 8 towns: market hall at Hanover, market hall at Magdeburg, merchant quarter at Munich and 5 more. The best return comes first, in every town you hold, and only what earns its price back');
    expect(row.more[0].effect.startsWith('Up to half the treasury, in 17 towns: ')).toBe(true);
    expect(row.more[1].effect.startsWith('All you can spare, with at least 3,000 kept in hand, about two months of upkeep and orders, in 22 towns: ')).toBe(true);
    expect(p.home.towns[1].town).toBe('Hanover');
    expect(p.home.towns[1].best.effect.startsWith('Pays back in 20 months')).toBe(true);
    expect(p.home.towns.filter((t: { state: string; best: unknown }) => t.state === 'ready').pop()).toMatchObject({ town: '60 more towns', best: null });
    expect(p.home.counts.going).toBe(2);
    const did = TC().act(row.best.act);
    expect(did.note).toBe('8 buildings ordered in 8 towns for 6,280: market hall at Hanover, market hall at Magdeburg, merchant quarter at Munich and 5 more. 21,268 is left in the treasury. Any of them can be taken back this month.');
    says(did.note);
    const after = TC().page('home').home;
    expect([after.towns[0].region, after.towns[0].best.label, after.towns[0].best.cost, after.counts.going]).toEqual([-1, '6 buildings', 4680, 10]);
  }, 60000);

  it('Germany, September 1939: the look at Oslo from Konigsberg', () => {
    start('GER');
    const g = loadGame(TC().save().text)!;
    const kon = g.byName.Konigsberg.id;
    const here = TC().view().corps.filter((c: { nat: string; reg: number }) => c.nat === 'GER' && c.reg === kon);
    expect(here.map((c: { name: string }) => c.name)).toEqual(['Konigsberg garrison']);
    const shore = TC().landingPlan(here.map((c: { id: number }) => c.id), g.byName.Oslo.id).shore as string;
    expect(shore).toBe('A LANDING AT OSLO\nIf you declare war, your ships can carry the corps in your hand there this month. You cannot see what stands there.');
    says('"A LANDING AT OSLO" and "If you declare war, your ships can carry the corps in your hand there this month. You cannot see what stands there."');
  }, 60000);
});
