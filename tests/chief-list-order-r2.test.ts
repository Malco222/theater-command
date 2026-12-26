// The chief of staff's list on the 3D game's screen, after the campaign playtest of 24 December 2026 (find 5): "3 CORPS
// HAVE NO SUPPLIES" stood third in November 1940 while the screen draws five rows, so a sixth row was never seen, even a
// red one. What he loses this month comes first; and where more than five rows would stand, the chores share one.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { setDamage } from '../src/campaign/citydamage';
import { addCorps, capture, computeSupply, handsUpIn, removeCorps } from '../src/campaign/game';
import { shareLastRow, type WarnedRow } from '../src/campaign/morewarnings';
import { quietSentence } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const todo = (): Todo[] => (TC().view() as { todo: Todo[] }).todo;
const names = (rows: Todo[]): string => rows.map((r) => r.t).join(' | ');
const put = (g: Game): void => { expect(TC().load(saveGame(g))).toBeTruthy(); };

const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; });

function start(human: string): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship: SHIP });
  TC().r2Ship(SHIP);
}
/** A German corps set down in the middle of England, on ground no supplies of its reach: it lays down its arms this month. */
function strand(g: Game): void {
  const r = g.regions.find((x) => x.ctrl === 'UK' && !x.cap && x.nb.length > 1 && x.nb.every((j) => g.regions[j].ctrl === 'UK'))!;
  for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
  capture(g, r, 'GER');
  const c = addCorps(g, 'GER', '91st Test Corps', 'inf', 1, r.name, {});
  c.org = 0.2;
  c.ap = 0; // (no march left in it, so that the list names no open road beside it)
  computeSupply(g);
  expect(handsUpIn(g, c)).toBe(1);
}

describe('the chief\'s list: what is lost this month first, and the chores in one row', () => {
  it('puts a corps about to lay down its arms at the head, over the idle generals and teams, and keeps the order below it', () => {
    start('GER');
    const before = todo();
    expect(before.length).toBeGreaterThan(2);
    expect(before.length).toBeLessThanOrEqual(5);
    const g = game();
    strand(g);
    put(g);
    const after = todo();
    // (Until find A37 of the Pacific playtest of 24 December 2026 this was A CORPS HAS NO SUPPLIES, whose advice is to
    // march back. No road leads home from Kent: a corps only a ship can reach has the row that says so, forgotten.ts.)
    expect(after[0], names(after)).toMatchObject({ t: 'A CORPS CUT OFF IN KENT', tone: 2 });
    // (With the sixth round's row that is six, so the chores share one; the rest stand as they stood.)
    expect(after.length).toBeLessThanOrEqual(5);
    // (the province the corps stands in can build too: the towns' number is left out)
    const bare = (rows: Todo[]): string[] => rows.map((r) => r.t.replace(/^\d+ TOWNS/, 'TOWNS'));
    // (Release 2's next aim, the campaign playtest of 24 December 2026, findings 1 and 8: the aim's row stands first
    // while the list has room for it, and gives way when a sixth row comes, so that no job of his is sent into a
    // shared row for it. The jobs below stand as they stood.)
    // (The sixth round of the same day: the ground his armies could take has a row in war's first month, which makes six.)
    expect(before.some((r) => r.t.startsWith('NEXT AIM'))).toBe(false);
    expect(bare(before)[0]).toBe('GROUND YOU COULD TAKE THIS MONTH');
    // (The Pacific playtest of the same day, find J61: with a red row on the list, what only offers him something, here
    // the idle design teams and the towns that can build, stands after every other job.)
    const offers = (t: string): boolean => /RESEARCH TEAMS|WORTH BUILDING IN$|^GROUND YOU/.test(t), jobs = bare(before);
    expect(jobs.filter(offers)).toHaveLength(3);
    expect(bare(after.slice(1))).toEqual([...jobs.filter((t) => !offers(t)), 'GROUND YOU COULD TAKE THIS MONTH', '3 CHORES WAIT']);
    expect(after.at(-1)!.tip).toMatch(/2 research teams are idle \(RESEARCH\); \d+ towns are worth building in/);
    expect(after.some((r) => /NEXT AIM/.test(r.t))).toBe(false);
  }, 240000);

  it('never sends the screen more than five rows while chores stand among them: they share a row that names each', () => {
    start('GER');
    const g = game();
    strand(g);
    setDamage(g, g.regions[g.nations.GER.capital], 12);
    // (Two corps wait in the rear as the war opens, and that few are not told of at all.)
    addCorps(g, 'GER', '92nd Test Corps', 'inf', 3, 'Bavaria', {});
    put(g);
    const rows = todo();
    expect(rows.length, names(rows)).toBeLessThanOrEqual(5);
    expect(rows[0]).toMatchObject({ t: 'A CORPS CUT OFF IN KENT', tone: 2 }); // (as above: find A37)
    const heap = rows.at(-1)!;
    // (Find A26: the empty offices of the cabinet are a third chore, once chores share a row; J61: a red row stands, so
    // the towns, an offer, are named last; A2: the towns counted are those the treasury pays for; find 5
    // of the campaign playtest of the same day: and those worth building in.)
    // (Find 1 of the third playtest of 24 December 2026: three corps that wait behind the front are a chore too. So few take
    // no row from his next aim, as the first test shows, and share this one.)
    // (The sixth round of the same day: the ground he could take has a row of its own, so the idle design teams share too.)
    expect(heap.t, names(rows)).toBe('5 CHORES WAIT');
    expect(heap.tone).toBeUndefined();
    // Click to open what the first of them would open.
    expect(heap.k).toBe('page:moves');
    expect(heap.tip).toMatch(/^None of these is due, so they share one row while the list is long: 3 corps wait in the rear \(MOVE THE ARMY\); Berlin is damaged \(DAMAGED TOWNS\); \d+ ministries stand empty \(THE CABINET\); 2 research teams are idle \(RESEARCH\); \d+ towns are worth building in \(BUILD\)\. Click to open the first\.$/);
    // The things left idle keep their own rows while there is room.
    expect(rows.some((r) => / AWAITS? A COMMAND$/.test(r.t))).toBe(true);
    expect(rows.some((r) => r.t === 'NOTHING IS ON ORDER')).toBe(true);
    // With more on the list still, the idle generals and teams join the row one by one, only as many as it takes.
    const h = game();
    h.corps.find((c) => c.name === '91st Test Corps')!.ap = 3;
    put(h);
    const longer = todo();
    expect(longer.length, names(longer)).toBe(5);
    expect(longer.map((r) => r.t).slice(1)).toEqual([expect.stringMatching(/ AWAITS? A COMMAND$/), 'NOTHING IS ON ORDER', expect.stringMatching(/^GROUND YOU|OPEN$|GUARD|BARS THE WAY/), '5 CHORES WAIT']);
    expect(longer.at(-1)!.tip).toMatch(/2 research teams are idle \(RESEARCH\)/);
    // The fold is the list's alone: the count of months a standing job was left goes on as before.
    TC().endMonth();
    const stood = (game().flags as unknown as { todoStood?: Record<string, number> }).todoStood;
    expect(stood).toMatchObject({ towns: 1, ruins: 1 });
  }, 240000);
});

// The rest of find 5: a sixth red or amber row was never drawn. No war can lay this out yet: the list writes five kinds of
// urgent row at most, so the rows here are the list's own words, handed to the piece the list is sent through.
describe('more warnings than the screen has rows', () => {
  const row = (k: string, t: string, tone?: number): WarnedRow => ({ k, t, tip: `${t}.`, ...(tone ? { tone } : {}) });
  const five = [row('goto:1', 'HELSINKI IS BESIEGED', 2), row('goto:2', '3 CORPS HAVE NO SUPPLIES', 2), row('page:cabinet', 'THE CABINET WANTS A HEAD', 2), row('goto:3', 'TAKEN GROUND GOES BACK', 1), row('siege:4', 'THE ENEMY IS BESIDE VYBORG', 1)];
  const more = [row('goto:5', 'A CORPS HAS NO SUPPLIES', 1), row('page:cabinet', 'YOUR PROMISE IS DUE NEXT MONTH', 1)];
  const chores = row('page:repairs', '4 CHORES WAIT');
  const share = (rows: WarnedRow[]): WarnedRow[] => shareLastRow(rows, (r) => r.tone ?? 0, 5, (t) => quietSentence(t, (w) => w === 'vyborg' || w === 'helsinki'));

  it('five warnings keep a row each, and the list is not touched', () => {
    const rows = [...five, chores];
    expect(share(rows)).toBe(rows);
  });

  it('with more, the fifth row names every one that has none, and a press opens the first of them', () => {
    const out = share([...five, ...more, chores]);
    expect(out.map((r) => r.t)).toEqual(['HELSINKI IS BESIEGED', '3 CORPS HAVE NO SUPPLIES', 'THE CABINET WANTS A HEAD', 'TAKEN GROUND GOES BACK', '3 MORE WARNINGS', '4 CHORES WAIT']);
    expect(out[4]).toEqual({ k: 'siege:4', t: '3 MORE WARNINGS', tone: 1, tip: 'More warnings stand than the list has rows, so these share the last: The enemy is beside Vyborg; A corps has no supplies; Your promise is due next month. Click to open the first.' });
  });

  it('is red if any of them is red', () => {
    const red = [...five.slice(0, 3), row('goto:8', 'TURKU IS BESIEGED', 2), row('goto:9', 'OULU IS BESIEGED', 2), ...five.slice(3)];
    expect(share(red)[4]).toMatchObject({ t: '3 MORE WARNINGS', tone: 2, k: 'goto:9' });
  });
});
