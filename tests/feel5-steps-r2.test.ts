// The picture steps of the campaign's fifth round (Tools/map_feel/feel5.steps.txt): every sentence that file tells the
// Mac's reader to look for is asked of the rules here, on the two saved wars that lie beside it and on the start its last
// scene makes, so that a change of words, or a rules change that moves a scene, is seen here before a Mac run is read
// against a stale file.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import type { Corps } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel5.steps.txt');
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(name: string): void { TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`)); TC().r2Ship(SHIP); }
const todo = (): string[] => TC().view().todo.map((t: { t: string }) => t.t);
interface Button { label: string; act: string; ok: boolean }
interface Row { title: string; lines: string[]; buttons: Button[] }
interface Page { title: string; headline: string; note: string; top: Button[]; sections: { heading: string; rows: Row[] }[] }
/** The button of a page that carries these words and no more, as the step's press finds it. */
function press(page: Page, words: string): string {
  expect(orders).toContain(`press\t${words}`);
  const all = [...page.top, ...page.sections.flatMap((s) => s.rows.flatMap((r) => r.buttons))].filter((b) => b.label === words);
  expect([words, all.length > 0, all[0]?.ok]).toEqual([words, true, true]);
  return TC().act(all[0].act).note;
}

describe('the fifth round\'s picture steps say what the rules give', () => {
  it('starts its three scenes as written', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual(['load\tfeel3-sov-dec1941.save.json', 'load\tfeel5-ita-mar1941.save.json', 'start\tGRE 1939-09 seed 1']);
    expect(orders).toHaveLength(26);
    expect(SHIP).toContain('staffspendsrule');
  });

  it('the Soviet Union, December 1941: one page moves the army, one press each', () => {
    load('feel3-sov-dec1941');
    expect([TC().view().date, TC().view().round.bright]).toEqual(['December 1941', 23]);
    expect(todo()).toContain('23 CORPS WAIT IN THE REAR');
    expect(orders).toContain('press\t23 CORPS WAIT IN THE REAR');
    const moves = (): Page => TC().page('moves');
    let p = moves();
    expect(p.title).toBe('MOVE THE ARMY');
    says(`"${p.headline}"`);
    expect(p.top.map((b) => b.label)).toEqual(['ATTACK AT 3 PLACES', 'TAKE 1 OPEN PROVINCE', 'SEND 23 CORPS UP', 'HOLD 1 ARMY WITH NOTHING TO DO']);
    const first = p.sections.find((s) => s.heading.startsWith('BRING THE RESERVES UP'))!.rows[0];
    says(`"${first.title}", with "${first.lines[0]}"`);
    says(first.buttons.map((b) => b.label).join(' and '));
    const behind = p.sections.find((x) => x.heading === 'CLOSE UP BEHIND THE FRONT')!.rows[0];
    says(`CLOSE UP BEHIND THE FRONT with one entry, "${behind.title}"`);
    says(`"${press(p, 'SEND 23 CORPS UP')}"`);
    p = moves();
    expect(p.top.map((b) => b.label)).not.toContain('SEND 23 CORPS UP');
    const road = p.sections.find((s) => s.heading.startsWith('ON THEIR WAY'))!;
    says(road.heading);
    expect(road.rows[0].buttons.map((b) => b.label)).toEqual(['GO THERE', 'STOP THEM']);
    says(`"${press(p, 'TAKE 1 OPEN PROVINCE')}"`);
    says(`"${press(moves(), 'HOLD 1 ARMY WITH NOTHING TO DO')}"`);
    expect(orders).toContain('scroll-to\tTO THE THINNEST FRONT');
    says(`"${press(moves(), 'TO THE THINNEST FRONT')}"`);
    p = moves();
    const corps = p.sections.find((s) => s.heading.startsWith('NEW CORPS'))!.rows[0];
    says(`"${corps.title}", with ${corps.buttons[0].label} as its button`);
    expect(todo().some((t) => t.endsWith('CORPS WAIT IN THE REAR'))).toBe(false);
    expect(TC().view().round.bright).toBe(14);
    says('counts 14 armies where it counted 23');
  }, 120000);

  it('Italy, March 1941: the war question names who joins, one order crosses the sea, and the board shows the best value first', () => {
    load('feel5-ita-mar1941');
    expect(TC().view().date).toBe('March 1941');
    const war = (TC().warPlan('GRE').lines as string[]);
    says(`"${war[0]}" and "${war[1]}"`);
    // (one line more since the row goodname is on, 26 December 2026: "Your name: ...", what this war does to how others see him)
    expect(war).toHaveLength(8);
    expect(war.filter((l) => l.startsWith('Your name: '))).toHaveLength(1);
    const pay = war.find((l) => l.startsWith('Your industry goes'))!;
    says(`"${pay.slice(0, pay.indexOf('. ') < 0 ? undefined : pay.indexOf('. ') + 1)}"`);
    const g = loadGame(TC().save().text)!, rome = g.byName.Rome;
    const army = rome.units.filter((c: Corps) => c.nat === 'ITA' && !c.dead);
    expect(army.map((c) => c.name)).toContain('XIII Corps');
    expect(army).toHaveLength(2);
    // (Quick building, ON since 24 December 2026: the BUILD door opens on UNITS, and the towns stand under CITIES)
    expect(orders.slice(orders.indexOf('key\t1'), orders.indexOf('key\t1') + 2)).toEqual(['key\t1', 'press\tCITIES']);
    const board = TC().homeFront();
    expect(board.towns.slice(0, 2).map((t: { town: string; best: { label: string; cost: number } }) => [t.town, t.best.label, t.best.cost])).toEqual([['Rome', 'Market hall', 720], ['Milan', 'Market hall', 720]]);
    says(`"${TC().move(army.map((c) => c.id), g.byName.Tripoli.id).note}"`);
    const after = loadGame(TC().save().text)!;
    expect(army.map((c) => after.byName.Anzio.units.some((u: Corps) => u.id === c.id))).toEqual([true, true]);
    // (the board's heading and the switch's row on OPTIONS stand in the 3D game's own source)
    expect(read('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp')).toContain('Build in your towns, best value first');
    const pc = read('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('Add(TEXT("staffspendsrule"), TEXT("The staff spends"), TEXT("With recruitment on your staff\'s desk it spends its share of each month\'s money');
    says('"With recruitment on your staff\'s desk it spends its share of each month\'s money ..."');
  }, 120000);

  it('Greece, October 1939: the bids for its exports stand in the list, and one press sells them', () => {
    const door = TC().starts() as { level: string; depth: string; history: number };
    TC().start({ human: 'GRE', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
    TC().r2Ship(SHIP);
    expect(TC().view().round.bright).toBe(0); // (no army waits: the step ends the month with one press)
    TC().endMonth();
    const row = TC().view().todo[0];
    expect([TC().view().date, row.t, row.tone]).toEqual(['October 1939', 'BIDS WAIT FOR YOUR GREEK EXPORTS', 1]);
    expect(orders).toContain(`press\t${row.t}`);
    expect(notes).toContain(`(${row.t.length} letters`);
    const goods = (): Page => TC().page('goods');
    const p = goods(), rows = p.sections[0].rows;
    expect(p.title).toBe('YOUR GOODS FOR SALE');
    says(`"${p.headline}"`); says(`"${rows[0].title}"`); for (const l of rows[0].lines) says(`"${l}"`);
    says(`"${rows[rows.length - 2].title}" and "${rows[rows.length - 1].title}"`);
    says(`"${press(p, 'SELL FOR 257 A MONTH')}"`);
    expect(goods().headline).toBe('Your goods are sold for 257 a month');
    says(`"${goods().headline}"`);
    says(goods().note.slice(0, goods().note.indexOf('. ') + 1));
    expect(todo()).not.toContain(row.t);
  }, 120000);
});
