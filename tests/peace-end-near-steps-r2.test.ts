// The Mac's picture steps of the end that needs no treaty (Tools/pacific_run/peace-end-near.steps.txt): every sentence
// that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside
// it, loaded as the 3D game loads it (the ship list's ON rows), so that a change of words, or a rules change that
// moves the scene, is seen here before a Mac run is read against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { collapseTo } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read(`${DIR}peace-end-near.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1943-08-japan-near-its-end';
function load(): void {
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
interface Entry { nat: string; title: string; lines: string[]; tones: string[]; buttons: { label: string }[] }
interface Page { title: string; headline: string; sections: { heading: string; rows: Entry[] }[] }

describe('the picture steps of the end that needs no treaty say what the rules give', () => {
  it('is six orders on its one saved game', () => {
    expect(orders).toEqual([`load\t${NAME}.json\tdoes`, 'press\tJAPAN IS ABOUT TO GIVE UP', 'close', 'end-month', 'end-month\t\tdoes', 'close']);
    says('ONE launch, 6 steps');
  });

  it('PEACE TALKS says in green that Japan is about to give up, the month before it does', () => {
    load();
    const g = loadGame(TC().save().text)!;
    expect([g.human, TC().view().date]).toEqual(['USA', 'August 1943']);
    says('America, August 1943');
    // (the playtest by hand of 25 December 2026: one row of the chief's list says it, and opens the room)
    const chip = (TC().view().todo as { k: string; t: string; tip: string }[]).find((r) => r.t === 'JAPAN IS ABOUT TO GIVE UP')!;
    expect(chip.k).toBe('page:peace');
    says('In the chief\'s list stands the row JAPAN IS ABOUT TO GIVE UP');
    const page = TC().page('peace') as Page;
    expect([page.title, page.headline]).toEqual(['PEACE TALKS', 'Japan is about to give up.']);
    says('the room PEACE TALKS. Headline "Japan is about to give up."');
    const row = page.sections.flatMap((s) => s.rows).find((r) => r.nat === 'JAP')!;
    expect(row.lines).toHaveLength(10);
    says('Under Japan ten lines');
    expect(row.lines[1]).toMatch(/by sea: Yes\.$/);
    expect(row.lines[2]).toMatch(/by land: Yes\.$/);
    expect(row.lines[3]).toContain('Not yet. You are 20 short; ');
    says('"Not yet. You are 20 short; ..."');
    // (the count laid open under the ground's row, three lines)
    expect(row.lines[4]).toMatch(/^Counted for you, 16, its own ground that you or your allies hold: Tokyo \(6\), Yokohama \(2\), /);
    expect(row.lines[5]).toMatch(/^Counted against you, 31, your own ground that it or its allies hold: Manila \(3\), /);
    expect(row.lines[6]).toBe('16 for you less 31 against you leaves 15 against you. It takes 5 for you.');
    says('then the count in three lines: "Counted for you, 16, ...", "Counted against you, 31, ..." and "16 for you less 31 against you leaves 15 against you. It takes 5 for you."');
    expect(row.lines.slice(7, 9)).toEqual(['0 of 4 months.', 'Japan will not talk yet.']);
    says('"0 of 4 months.", "Japan will not talk yet."');
    const line = 'Japan is about to give up without a treaty. Its capital is yours. 38% of its homeland is in enemy hands. It has no will to fight left, and gives up within the month unless its side wins ground back first. That needs no peace talks.';
    expect(row.lines[9]).toBe(line);
    expect(row.tones[9]).toBe('green');
    says(`in green, the new line: "${line}"`);
    expect(chip.tip).toBe(line);
    expect(row.buttons.map((b) => b.label)).toEqual(['ASK FOR PEACE']);
    says('The button ASK FOR PEACE beside it');
    // (the line is the fall's own check, asked and not acted on)
    expect(collapseTo(g, 'JAP', 'USA')).toBe('USA');
  });

  it('the month ends on the second press and Japan gives up', () => {
    load();
    expect(TC().view().round.question).toBe('11 armies still have moves left: 10 at the front and 1 newly raised');
    says('11 armies still have moves left: the first press shows the nudge');
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } } };
    expect(TC().view().date).toBe('September 1943');
    expect(e.month?.lead?.headline).toBe('Japan lays down its arms: 69 provinces pass to you, Osaka and Manila among them');
    says('September 1943, and the month\'s card says what the line promised: "Japan lays down its arms: 69 provinces pass to you, Osaka and Manila among them"');
    expect(loadGame(TC().save().text)!.nations.JAP.alive).toBe(false);
  }, 600000);
});
