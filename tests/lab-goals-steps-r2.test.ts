// The picture steps of the goals for the research teams (Tools/map_feel/labgoals.steps.txt; src/campaign/labgoals.ts, release 2,
// 25 December 2026). Every sentence that file tells the Mac's reader to look for is asked of the rules here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
// (the saved war is of the whole world, as his game lays it)
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Node { id: string; name: string; stop: boolean; tag: string; go?: string }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const act = (a: string): unknown => TC().act(a);
const press = (id: string): { ok: boolean; why: string } => TC().techStart(id) as { ok: boolean; why: string };
const nodes = (): Node[] => (TC().tech() as { nodes: Node[] }).nodes;
const idle = (): string | undefined => (TC().view() as { todo: { t: string }[] }).todo.find((r) => /TEAMS? (IS|ARE) IDLE$/.test(r.t))?.t;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

describe('the picture steps (Tools/map_feel/labgoals.steps.txt) say what the rules give', () => {
  const steps = read('Tools/map_feel/labgoals.steps.txt'), orders = steps.split('\n').filter((l) => l && !l.startsWith('#')).map((l) => l.split('\t'));
  const plain = (t: string): string => t.replace(/\s+/g, ' ');
  const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
  const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
  const named = (n: string): Node => nodes().find((x) => x.name === n)!;
  const order = (k: number, ...what: string[]): void => { expect(orders[k - 1]).toEqual(what); };

  it('has eighteen steps, each with its number above it', () => {
    expect(orders).toHaveLength(18);
    for (let k = 1; k <= 18; k++) if (k !== 3 && k !== 4) expect(steps).toMatch(new RegExp(`^# ${String(k).padStart(3, '0')}[:-]`, 'm'));
  });

  it('Belgium, August 1940', () => {
    order(1, 'load', 'feel7-far-bel-aug1940.save.json');
    TC().load(read('Tools/map_feel/feel7-far-bel-aug1940.save.json')); TC().r2Ship(SHIP);
    expect(idle()).toBe('A DESIGN TEAM IS IDLE');
    says(`In the chief's list ${idle()}`);
    expect((TC().view() as { labGoals: boolean }).labGoals).toBe(false);
    expect(read('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp')).toContain(`TEXT("${orders[5][1]}")`);
    act('labgoalsrule:on');
    order(9, 'research', 'look Heavy tanks');
    says(`read ${plain(named('Heavy tanks').go!)}, whole`);
    order(10, 'research', 'Heavy tanks');
    says(`"${press(named('Heavy tanks').id).why}"`);
    expect([named('Heavy tanks').tag, named('Heavy tanks').go, named('Medium tanks').tag, named('Medium tanks').stop]).toEqual(['YOUR GOAL', 'DROP THIS GOAL', 'ON THE WAY', true]);
    order(12, 'research', 'Monoplane fighters');
    says(`the button read ${plain(named('Monoplane fighters').go!)}.`);
    says(`"${press(named('Monoplane fighters').id).why}"`);
    expect(idle()).toBeUndefined();
    const row = (TC().page('staff') as { sections: { rows: { title: string; lines: string[]; buttons: { label: string }[] }[] }[] }).sections[0].rows.at(-1)!;
    says(`"${row.title}"`); says(`"${row.lines[0]}"`);
    order(16, 'press', row.buttons[0].label);
    expect(named('Monoplane fighters').go).toBe('DROP THIS GOAL');
    order(17, 'research', 'Monoplane fighters');
    says(`"${press(named('Monoplane fighters').id).why}"`);
  }, 120000);
});
