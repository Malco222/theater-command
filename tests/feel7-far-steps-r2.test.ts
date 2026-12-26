// The picture steps of the campaign's seventh round that need the whole world (Tools/map_feel/feel7-far.steps.txt): the way
// home, a garrison that can break out by itself, and another way round. Every sentence that file tells the Mac's reader to look for is asked of the rules here (see feel7-steps-r2).
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
// (the saved war is of the whole world, as his game lays it)
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel7-far.steps.txt');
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

describe('the way home\'s picture steps say what the rules give', () => {
  it('has twelve steps, each numbered above it', () => {
    expect(orders).toHaveLength(12);
    for (let i = 1; i <= 12; i++) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
  });

  it('Belgium led from the Congo, August and September 1940', () => {
    load('feel7-far-bel-aug1940');
    const [enemy] = todo();
    says(`amber, ${enemy.t}.`);
    expect([enemy.tone, enemy.k.startsWith('goto:')]).toEqual([1, true]);
    says(`"${enemy.tip}"`);
    expect(TC().view().round.bright).toBe(0); // (no army waits: the step ends the month with one press)
    expect(TC().endMonth().view.date).toBe('September 1940');
    const [aim] = todo();
    expect(orders).toContain(`press\t${aim.t}`);
    expect([aim.k, aim.tone]).toEqual(['page:goals', undefined]);
    const goals: Page = TC().page('goals'), last = goals.sections.at(-1)!, [home] = last.rows!;
    says(goals.title);
    says(last.heading);
    says(`"${last.text.split('\n')[0]}"`);
    says(`"${home.title.slice(3)}", under it "${home.lines[0]}" and a button ${home.buttons[0].label}`);
    // (The only button of that name on the page: the step's press finds it.)
    expect(goals.sections.flatMap((s) => (s.rows ?? []).flatMap((r) => r.buttons)).map((b) => b.label)).toEqual(['GO THERE']);
    expect(orders).toContain('press\tGO THERE');
  }, 120000);

  it('Britain, April 1942: Calcutta breaks out by itself', () => {
    load('feel7-far-uk-apr1942');
    const [town] = todo(), open = row('3 PROVINCES LIE OPEN');
    says(`chief's list, ${town.t}.`);
    expect(town.k.startsWith('goto:')).toBe(true);
    says(`"${town.tip.slice(town.tip.indexOf('Its garrison can break out'))}"`);
    expect([open.k, orders.includes(`press\t${open.t}`)]).toEqual(['page:moves', true]);
    const page: Page = TC().page('moves'), [first] = page.sections, [ring] = first.rows!;
    says(`"${page.headline}"`);
    says(`section ${first.heading} with one row, "${ring.title}", under it "${ring.lines.join(' ')}" and the buttons ${ring.buttons.map((b) => b.label).join(' and ')}`);
    expect(first.rows).toHaveLength(1);
    // (The only SALLY OUT on the page: the step's press finds it.)
    expect(page.sections.flatMap((s) => (s.rows ?? []).flatMap((r) => r.buttons)).filter((b) => b.label === 'SALLY OUT')).toHaveLength(1);
    expect(orders).toContain('press\tSALLY OUT');
    const done = TC().act(ring.buttons[0].act);
    says(`"${done.note.split(' It cost you')[0]}"`);
    const after: Page = TC().page('moves');
    says(`"${after.headline.split('. ')[0]}."`);
    // (The enemy next door shuts the town in again the next month, on any dice: so the page and the list go on to the help that could stop it.)
    const [next] = after.sections, [help] = next.rows!;
    expect([next.heading, next.rows!.length]).toEqual([first.heading, 1]);
    says(`"${help.title}", under it "${help.lines[0].split('. ')[0]}.", with the button ${help.buttons[0].label}`);
    says(`a list whose first row is ${todo()[0].t} where`);
  }, 120000);

  it('Germany, February 1941: another way round, and its price', () => {
    load('feel7-far-ger-feb1941');
    const still = todo()[1];
    says(`second in the chief's list, ${still.t}. Its card: "${still.tip}"`);
    expect([still.k, orders.includes(`press\t${still.t}`)]).toEqual(['page:moves', true]);
    const [way, around] = (TC().page('moves') as Page).sections, [lux] = around.rows!;
    says(`section, ${way.heading}, and as its second, ${around.heading} and two rows. The first: "${lux.title}", under it "${lux.lines[0]}", "${lux.lines[1]}"`);
    expect(around.rows).toHaveLength(2);
    says(`its buttons ${lux.buttons.map((b) => b.label).join(' and ')}`);
    expect(lux.buttons.map((b) => b.act.split(':').slice(0, 2).join(':'))).toEqual(['goto:army', 'goto:region']);
    const view = TC().view(), there = Number(lux.buttons[1].act.split(':')[2]);
    expect(TC().province(there).name).toBe('Luxembourg');
    expect(view.date).toBe('February 1941');
  }, 120000);
});
