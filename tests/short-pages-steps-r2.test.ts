// The picture steps of the short pages (Tools/map_feel/shortpages.steps.txt; Rules/short-pages.ts, release 2, 26 December
// 2026). Every sentence that file tells the Mac's reader to look for is asked of the rules here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
// (the saved war is of the whole world, as his game lays it)
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Row { title: string; lines: string[]; alarm?: string; buttons: { label: string; act: string }[] }
interface Page { title: string; sections: { heading: string; text: string; rows: Row[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const page = (id: string): Page => TC().page(id, -1, true) as Page;
/** The page as it stands after a press on the first button that carries these words. */
const press = (p: Page, label: string): Page => {
  const b = p.sections.flatMap((s) => s.rows).flatMap((r) => r.buttons).find((x) => x.label === label)!;
  expect(b.act).toMatch(/^open:/);
  return page(b.act.slice('open:'.length));
};
const words = (p: Page): number => [p.title, ...p.sections.flatMap((s) => [s.heading, s.text, ...s.rows.flatMap((r) => [r.title, ...r.lines, r.alarm ?? ''])])].join(' ').split(/\s+/).filter((w) => /[\p{L}\p{N}]/u.test(w)).length;
const list = (p: Page, heading: string): Row[] => p.sections.find((s) => s.heading === heading)!.rows.filter((r) => r.title);
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

describe('the picture steps (Tools/map_feel/shortpages.steps.txt) say what the rules give', () => {
  const steps = read('Tools/map_feel/shortpages.steps.txt'), orders = steps.split('\n').filter((l) => l && !l.startsWith('#')).map((l) => l.split('\t'));
  const plain = (t: string): string => t.replace(/\s+/g, ' ');
  const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
  const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
  const order = (k: number, ...what: string[]): void => { expect(orders[k - 1]).toEqual(what); };

  it('has twenty steps, each with its number above it, and names its row of OPTIONS', () => {
    expect(orders).toHaveLength(20);
    for (let k = 1; k <= 20; k++) if (![3, 4, 12, 16].includes(k)) expect(steps).toMatch(new RegExp(`^# ${String(k).padStart(3, '0')}[:,-]`, 'm'));
    const row = /TEXT\("shortpages"\), EKind::Variable, TEXT\("([^"]*)"\)/.exec(read('Source/TheaterCommand/Release2Ship.cpp'))![1];
    says(`"${row}"`);
    expect(row).toContain(orders[4][1]);
    expect(read('Source/TheaterCommand/Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("r2:shortpages"), TEXT("screen") }');
  });

  it('Britain, April 1942', () => {
    order(1, 'load', 'feel7-far-uk-apr1942.save.json');
    TC().load(read('Tools/map_feel/feel7-far-uk-apr1942.save.json')); TC().r2Ship(SHIP);
    const whole = words(TC().page('crossings') as Page);
    order(7, 'open-page', 'crossings');
    let p = page('crossings');
    says(`opens with ${Math.round(words(p) / 100) * 100} words in place of ${(Math.round(whole / 1000) * 1000).toLocaleString('en-US')}.`);
    let rows = list(p, 'THE CROSSINGS');
    expect(rows).toHaveLength(5);
    expect([rows[0].title, rows[0].lines.length, rows[0].buttons.map((b) => b.label)]).toEqual(['Gibraltar to Sardinia', 3, ['NAME THIS THE PLAN', 'MORE']]);
    expect(rows.filter((r) => r.alarm).map((r) => r.title)).toEqual(['Midway to Sapporo', 'Ulithi to Palau']);
    expect(p.sections.at(-1)).toMatchObject({ heading: 'HOW IT WORKS', rows: [{ buttons: [{ label: 'THE CROSSINGS' }] }] });
    order(8, 'press', 'MORE');
    p = press(p, 'MORE'); rows = list(p, 'THE CROSSINGS');
    expect([rows[0].lines.length, rows[0].lines[1], rows[0].buttons.at(-1)!.label]).toEqual([21, 'The way: the Western Mediterranean', 'LESS']);
    order(9, 'press', 'LESS');
    p = press(p, 'LESS');
    expect(p).toEqual(page('crossings'));
    order(10, 'press', 'SHOW ALL 19');
    p = press(p, 'SHOW ALL 19');
    expect(list(p, 'THE CROSSINGS')).toHaveLength(19);
    order(12, 'press', 'SHOW FEWER');
    p = press(p, 'SHOW FEWER');
    expect(list(p, 'THE CROSSINGS')).toHaveLength(5);
    order(13, 'press', 'THE CROSSINGS');
    p = press(p, 'THE CROSSINGS');
    const text = p.sections.at(-1)!.rows.at(-1)!;
    says(`"${text.lines[0]}"`);
    expect([text.title, text.buttons.map((b) => b.label)]).toEqual(['THE CROSSINGS', ['PUT IT AWAY']]);
    order(14, 'open-page', 'staff');
    p = page('staff');
    const [depth] = list(p, 'HOW DEEP YOU PLAY');
    says(`"${depth.title}"`);
    expect([list(p, 'HOW DEEP YOU PLAY').length, list(p, 'THE HISTORY DIAL').length, list(p, 'THE HISTORY DIAL')[0].buttons.at(-1)!.label]).toEqual([1, 1, 'TURN THE DIAL']);
    order(16, 'press', depth.buttons.at(-1)!.label);
    p = press(p, 'CHANGE HOW DEEP YOU PLAY');
    expect(list(p, 'HOW DEEP YOU PLAY').map((r) => r.buttons[0].label)).toEqual(['GO TO FIELD COMMAND', 'PUT THE OTHERS AWAY', 'GO TO SUPREME COMMAND']);
    order(17, 'press', 'PUT THE OTHERS AWAY');
    press(p, 'PUT THE OTHERS AWAY');
    order(18, 'open-page', 'spies');
    p = page('spies');
    expect(p.sections.at(-1)!.rows[0].buttons.map((b) => b.label)).toEqual(expect.arrayContaining(['ABOUT THIS PAGE', 'RADIO-DETECTION VANS']));
    expect(p.sections.at(-1)!.rows[0].buttons).toHaveLength(7);
    expect(p.sections.find((s) => /FILE$/.test(s.heading))).toMatchObject({ rows: [{ buttons: [{ label: 'SHOW ALL 10' }] }] });
    order(19, 'open-page', 'crossings');
    p = page('crossings');
    expect(p.sections.at(-1)!.rows.at(-1)!.title).toBe('THE CROSSINGS');
    expect(list(p, 'THE CROSSINGS')).toHaveLength(5);
  }, 120000);
});
