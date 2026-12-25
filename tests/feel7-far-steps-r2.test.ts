// The picture steps of the campaign's seventh round that need the whole world (Tools/map_feel/feel7-far.steps.txt): the way
// home. Every sentence that file tells the Mac's reader to look for is asked of the rules here (see feel7-steps-r2).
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
  it('has five steps, each numbered above it', () => {
    expect(orders).toHaveLength(5);
    for (let i = 1; i <= 5; i++) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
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
});
