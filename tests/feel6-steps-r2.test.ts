// The picture steps of the campaign's sixth round (Tools/map_feel/feel6.steps.txt): every sentence that file tells the
// Mac's reader to look for is asked of the rules here, on the two saved wars that lie beside it, so that a change of words,
// or a rules change that moves a scene, is seen here before a Mac run is read against a stale file.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel6.steps.txt');
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(name: string): void { TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`)); TC().r2Ship(SHIP); }
const todo = (): string[] => TC().view().todo.map((t: { t: string }) => t.t);
interface Button { label: string; act: string; ok: boolean }
interface Row { title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { title: string; headline: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
const moves = (): Page => TC().page('moves');
/** The button of the page that carries these words and no more, as the step's press finds it. */
function press(words: string): string {
  expect(orders).toContain(`press\t${words}`);
  const p = moves(), all = [...p.top, ...p.sections.flatMap((s) => s.rows.flatMap((r) => r.buttons))].filter((b) => b.label === words);
  expect([words, all.length > 0, all[0]?.ok]).toEqual([words, true, true]);
  return TC().act(all[0].act).note;
}
const holder = (name: string): string => { const g = loadGame(TC().save().text)!; return g.regions.find((r) => r.name === name)!.ctrl; };

describe('the sixth round\'s picture steps say what the rules give', () => {
  it('has thirteen steps, each numbered above it', () => {
    expect(orders).toHaveLength(13);
    for (let i = 1; i <= 13; i++) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
  });

  it('the Soviet Union, December 1941', () => {
    load('feel3-sov-dec1941');
    expect(todo()).toContain('GROUND YOU COULD TAKE THIS MONTH');
    expect(todo()).not.toContain('THE ROAD TO KUOPIO IS OPEN');
    const p = moves(), part = p.sections[0];
    says(`"${p.headline}"`);
    expect(p.top.map((b) => b.label)).toEqual(['ATTACK AT 3 PLACES', 'TAKE 1 OPEN PROVINCE', 'SEND 22 CORPS UP', 'HOLD 1 ARMY WITH NOTHING TO DO']);
    says(part.heading);
    says(`"${part.rows[0].title}" and "${part.rows[0].lines[0]}"`);
    says(`"${part.rows[1].title}" and "${part.rows[1].lines[0]}" over "${part.rows[1].lines[1]}"`);
    expect(part.rows.map((r) => r.buttons.map((b) => b.label))).toEqual(part.rows.map((r) => (r.title.startsWith('Storm ') ? ['STORM IT', 'PICK UP THE ARMY'] : ['ATTACK', 'OPEN ITS CARD'])));
    // (The biggest battle, and the first card's own place: the list's last steps open it.)
    const big = part.rows.filter((r) => r.lines.some((l) => l.startsWith('The biggest battle')));
    expect(big).toHaveLength(1);
    says(`in the row "${big[0].title}", the line "${big[0].lines.find((l) => l.startsWith('The biggest battle'))}"`);
    const card = part.rows.flatMap((r) => r.buttons).find((b) => b.label === 'OPEN ITS CARD')!, [, , army, at] = card.act.split(':').map(Number), g = loadGame(TC().save().text)!;
    says(`the army at ${g.regions[army].name} in hand`);
    says(`"The attack on ${g.regions[at].name}"`);
    const note = press('ATTACK AT 3 PLACES');
    says(`"${note}"`);
    const q = moves(), then = q.sections[0];
    expect(then.text).toContain(note);
    says(`first button reads ${q.top[0].label}`);
    expect([holder('Tikhvin'), holder('Uman')]).toEqual(['SOV', 'SOV']);
    const orel = then.rows.find((r) => r.title.startsWith('Orel'))!;
    says(`"${orel.title}", with "${orel.lines[0]}" first and "${orel.lines.at(-1)}" in amber`);
    expect(orel.tones!.at(-1)).toBe('amber');
    // (The words scroll-to looks for stand on a button below the attacks, and on none above.)
    const to = orders.find((l) => l.startsWith('scroll-to\t'))!.slice(10), has = (rows: Row[]): boolean => rows.some((r) => r.buttons.some((b) => b.label === to));
    expect(has(then.rows)).toBe(false);
    expect(has(q.sections[1].rows)).toBe(true);
  }, 120000);

  it('Germany, December 1941', () => {
    load('feel4-ger-dec1941');
    // (YOU BESIEGE 3 TOWNS stood beside it until 26 December 2026: the same three, each with a safe storm.)
    expect(todo()).toEqual(expect.arrayContaining(['GROUND YOU COULD TAKE THIS MONTH']));
    const part = moves().sections[0];
    says(part.heading);
    for (const r of part.rows.slice(0, 4)) says(`"${r.title}"`);
    says(`"${part.rows[3].lines.at(-1)}"`);
    says(`"${press('ATTACK AT 3 PLACES')}"`);
    expect(todo().some((t) => t.startsWith('YOU BESIEGE'))).toBe(false);
  }, 120000);
});
