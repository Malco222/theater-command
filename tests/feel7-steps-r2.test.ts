// The picture steps of the campaign's seventh round (Tools/map_feel/feel7.steps.txt): every sentence that file tells the
// Mac's reader to look for is asked of the rules here, on the three saved wars that lie beside it (see feel6-steps-r2).
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel7.steps.txt');
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(name: string): void { TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`)); TC().r2Ship(SHIP); }
const todo = (): { k: string; t: string; tip: string; tone?: number }[] => TC().view().todo;
const row = (title: string): { k: string; t: string; tip: string; tone?: number } => todo().find((t) => t.t === title)!;
interface Button { label: string; act: string; ok: boolean }
interface Row { title: string; lines: string[]; buttons: Button[] }
interface Page { title: string; headline: string; top: Button[]; sections: { heading: string; text: string; rows?: Row[] }[] }
const moves = (): Page => TC().page('moves');
const part = (heading: string): Row[] => moves().sections.find((s) => s.heading === heading)?.rows ?? [];
/** The button of the page that carries these words and no more, as the step's press finds it. */
function press(words: string): string {
  expect(orders).toContain(`press\t${words}`);
  const p = moves(), all = [...p.top, ...p.sections.flatMap((s) => (s.rows ?? []).flatMap((r) => r.buttons))].filter((b) => b.label === words);
  expect([words, all.length, all[0]?.ok]).toEqual([words, 1, true]);
  const note = TC().act(all[0].act).note;
  says(`"${note}"`);
  return note;
}
/** Words that scroll-to looks for stand on one button of the page. */
const once = (words: string): void => {
  expect(orders).toContain(`scroll-to\t${words}`);
  expect(moves().sections.flatMap((s) => (s.rows ?? []).flatMap((r) => r.buttons)).filter((b) => b.label === words)).toHaveLength(1);
};

describe('the seventh round\'s picture steps say what the rules give', () => {
  it('has twenty-five steps, each numbered above it', () => {
    expect(orders).toHaveLength(25);
    for (let i = 1; i <= 25; i++) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
  });

  it('Belgium, May 1940: the enemy masses before Brussels', () => {
    load('feel7-bel-may1940');
    const [first] = todo();
    expect(orders).toContain(`press\t${first.t}`);
    expect([first.t.length, first.tone, first.k]).toEqual([28, 2, 'page:moves']);
    says(`"${first.tip}"`);
    const help = moves().sections[0], town = help.rows![0];
    says(`${help.heading} and, first in it, "${town.title}" with the button ${town.buttons[0].label}`);
  }, 120000);

  it('Germany, September 1940: shores, small corps, and an order given once', () => {
    load('feel7-ger-sep1940');
    expect(orders).toContain(`press\t${row('12 CORPS WAIT IN THE REAR').t}`);
    expect(row('12 CORPS WAIT IN THE REAR').k).toBe('page:moves');
    const p = moves();
    says(`"${p.headline}"`);
    expect(p.top.map((b) => b.label)).toEqual(['SEND 12 CORPS UP']);
    expect(p.sections[0].heading).toBe('ATTACKS WORTH MAKING  \u00B7  1');
    says(`"${p.sections[0].rows![0].title}"`);
    once('LAND 1 CORPS');
    const [shore] = part('SHORES YOU COULD LAND ON  \u00B7  1');
    says(`SHORES YOU COULD LAND ON \u00B7 1 with "${shore.title}"`);
    for (const l of shore.lines) says(`"${l}"`);
    says(shore.buttons.map((b) => b.label).join(', '));
    once('MAKE 4 INTO 3');
    const [small] = part('JOIN SMALL CORPS INTO BIGGER ONES');
    says(`"${small.title}", "${small.lines[0]}"`);
    press('MAKE 4 INTO 3');
    expect(moves().headline).toContain('The front has a place for 4');
    expect(part('JOIN SMALL CORPS INTO BIGGER ONES')).toEqual([]);
    once('SEND THEM UP EVERY MONTH');
    says(`EVERY MONTH with "${part('EVERY MONTH')[0].title}"`);
    press('SEND THEM UP EVERY MONTH');
    const [kept] = part('EVERY MONTH');
    says(`"${kept.title}", with the button ${kept.buttons[0].label}`);
    // (Armies that wait make the button ask first: two presses.)
    expect(TC().view().round.bright).toBe(9);
    const { month } = TC().endMonth();
    says(`"${month.lead.headline}"`);
    expect([month.date, month.bands.length]).toEqual(['September 1940', 2]);
    says(`"${month.home[0].text}"`);
  }, 120000);

  it('America, September 1943: ships for the armies that wait for them', () => {
    load('feel7-usa-sep1943');
    expect(row('7 CORPS WAIT FOR SHIPS').k).toBe('page:moves');
    expect(orders).toContain('press\t7 CORPS WAIT FOR SHIPS');
    says(`"${moves().headline}"`);
    const sea = part('SEND THEM BY SEA');
    expect(sea).toHaveLength(3);
    says(`"${sea[0].title}"`);
    says(`"${sea[0].lines[0]}"`);
    says(`"${sea[0].lines.at(-1)}"`);
    press('SHIP 2 CORPS OUT');
    says(`"${moves().headline}"`);
  }, 120000);

  it('the Soviet Union, December 1941: an order to hold, given once', () => {
    load('feel3-sov-dec1941');
    expect(orders).toContain(`press\t${row('22 CORPS WAIT IN THE REAR').t}`);
    expect(row('22 CORPS WAIT IN THE REAR').k).toBe('page:moves');
    const every = part('EVERY MONTH');
    expect(every).toHaveLength(2);
    for (const r of every) says(`"${r.title}"`);
    says(`under it "${every[1].lines[0]}"`);
    once('HOLD THEM EVERY MONTH');
    press('HOLD THEM EVERY MONTH');
    const now = part('EVERY MONTH')[1];
    says(`"${now.title}" with ${now.buttons[0].label}`);
    // The same orders, all in one place on YOUR STAFF, with the two on towns beside them.
    expect(orders).toContain('open-page\tstaff');
    const staff = (): Page['sections'][number] => TC().page('staff').sections[0];
    says(`${staff().heading}, "${staff().text}"`);
    expect(staff().rows!.map((r) => r.buttons.length)).toEqual([1, 1, 1, 1, 1]);
    for (const r of staff().rows!) says(`"${r.title}" with ${r.buttons[0].label}`);
    expect(todo().some((t) => / DAMAGED$/.test(t.t) || /damaged/i.test(t.tip))).toBe(true);
    expect(orders).toContain('press\tREPAIR THEM EVERY MONTH');
    says(`"${TC().act(staff().rows![1].buttons[0].act).note}"`);
    says(`"${staff().rows![1].title}" with ${staff().rows![1].buttons[0].label}`);
    expect(todo().some((t) => / DAMAGED$/.test(t.t))).toBe(false);
  }, 120000);
});
