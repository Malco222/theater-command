// The Mac's picture steps of Grounded aircraft burn less (Tools/pacific_run/grounded.steps.txt): every sentence that
// file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside it,
// loaded as the 3D game loads it (the ship list's ON rows, of which this rule is not one: the saved game carries its
// switch), so that a change of words, or a rules change that moves the scene, is seen here before a Mac run is read
// against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { groundedOn } from '../src/campaign/grounded';
import { stopOf } from '../src/campaign/history';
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
const steps = read(`${DIR}grounded.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'jap-1943-04-oil-is-short';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { k: string; t: string; tip: string; tone?: number }
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string }[] }
interface Page { title: string; headline: string; sections: { heading: string; rows: Entry[] }[] }
const list = (): Row[] => TC().view().todo as Row[];
const page = (): Page => TC().page('oil') as Page;
const can = (): Entry[] => page().sections.find((s) => s.heading === 'WHAT YOU CAN DO')!.rows;
const out = (): { heading: string; titles: string[] } => { const s = page().sections.find((x) => x.heading.startsWith('GOES OUT'))!; return { heading: s.heading.replace(/\s+/g, ' '), titles: s.rows.map((r) => r.title.replace(/\s+/g, ' ')) }; };
const resting = (): string[] => game().airFleets.filter((f) => f.nat === 'JAP' && f.mission === 'rest').map((f) => f.name);

describe('the picture steps of Grounded aircraft burn less say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and off in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(14);
    says('ONE launch, 14 steps');
    // (the row is off until the owner has answered: the scene must not lean on the ship list)
    expect(SHIP).not.toContain('groundedrule');
    says('OFF in the ship list until the owner answers its card');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), groundedOn(g), TC().view().grounded, resting()]).toEqual(['JAP', 'April 1943', 3, true, true, []]);
    says('history stop 3');
    says('Japan, April 1943');
    const row = list().find((r) => r.k === 'page:oil')!;
    expect([row.t, row.tone]).toEqual(['OIL RUNS OUT IN 2 MONTHS', 1]);
    says('In the chief\'s list, in amber: OIL RUNS OUT IN 2 MONTHS');
    expect(orders).toContain('press\tOIL RUNS OUT IN 2 MONTHS');
  });

  it('the page names five quiet groups and what standing them down saves, with the order beside it', () => {
    load();
    expect(page().headline).toBe('Enough for 2 months at this rate');
    says('headed "Enough for 2 months at this rate"');
    const rows = can(), mine = rows.findIndex((r) => r.buttons.some((b) => b.act === 'ground:down'));
    expect(mine).toBe(1);
    says('the second entry is titled "Up to 2.2 a month"');
    expect(rows[mine].title).toBe('Up to 2.2 a month');
    const text = rows[mine].lines.join(' ');
    expect(text).toBe('Aircraft burn 13.9 a month. Five air groups on patrol (720 aircraft) have had nothing to fly at since last month: no battle and no raid within their reach, and no raid of their own. Stood down they would burn a quarter, 2.2 a month less, and fly nothing until you put them back on patrol.');
    says(`"${text}"`);
    expect(rows[mine].buttons.map((b) => b.label)).toEqual(['STAND DOWN THE QUIET GROUPS']);
    says('the button STAND DOWN THE QUIET GROUPS');
    expect(out()).toMatchObject({ heading: 'GOES OUT EACH MONTH · 24.6' });
    expect(out().titles).toContain('Aircraft · 13.9');
    says('GOES OUT EACH MONTH · 24.6 with the line "Aircraft · 13.9"');
  });

  it('the order stands them down, and the books show the quarter on a line of its own', () => {
    load();
    expect(orders).toContain('press\tSTAND DOWN THE QUIET GROUPS\tdoes');
    const did = TC().act('ground:down') as { ok: boolean; note: string; open: string };
    expect([did.ok, did.open]).toEqual([true, 'oil']);
    expect(did.note).toBe('Five air groups stand down: 1st Air Brigade, 8th Air Brigade, 2nd Air Division and 2 more. They burn 2.2 a month less, and fly nothing until they are put back on patrol.');
    says(`"${did.note}"`);
    expect(resting().sort()).toEqual(['14th Air Brigade', '15th Air Brigade', '1st Air Brigade', '2nd Air Division', '8th Air Brigade']);
    const mine = can().find((r) => r.buttons.some((b) => b.act === 'ground:up'))!;
    expect([mine.title, mine.lines.join(' '), mine.buttons.map((b) => b.label)]).toEqual(['Where it goes', 'Five air groups (720 aircraft) stand down and burn 0.7 a month in place of 2.9.', ['ALL BACK ON PATROL']]);
    says('under "Where it goes" and reads "Five air groups (720 aircraft) stand down and burn 0.7 a month in place of 2.9."');
    says('with the button ALL BACK ON PATROL');
    expect(out().heading).toBe('GOES OUT EACH MONTH · 22.4');
    expect(out().titles).toEqual(expect.arrayContaining(['Aircraft · 11.1', 'Aircraft stood down · 0.7']));
    says('GOES OUT EACH MONTH · 22.4 has two lines for the aircraft, "Aircraft · 11.1" and "Aircraft stood down · 0.7"');
  });

  it('the month ends on the second press, a raid finds two of them on the ground, and the second order puts all five back', () => {
    load();
    expect(TC().view().round.bright).toBe(22);
    says('22 armies at the front still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().act('ground:down');
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } } };
    expect(TC().view().date).toBe('May 1943');
    expect(e.month?.lead?.headline).toBe('The Pacific Fleet is struck from the air');
    says('May 1943, and the month\'s card, which leads "The Pacific Fleet is struck from the air"');
    const amber = list().filter((r) => r.tone === 1).map((r) => r.t);
    expect(amber.slice(0, 2)).toEqual(['OIL RUNS OUT IN 1 MONTH', '2 STOOD-DOWN AIR GROUPS MISSED A FIGHT']);
    says('both in amber: OIL RUNS OUT IN 1 MONTH, and under it 2 STOOD-DOWN AIR GROUPS MISSED A FIGHT');
    const row = list().find((r) => r.t === '2 STOOD-DOWN AIR GROUPS MISSED A FIGHT')!;
    expect(row.k).toBe('page:oil');
    const begins = '1st Air Brigade and 2nd Air Division stand down to save oil, and since last month there was fighting within their reach: a raid on Batavia.';
    expect(row.tip.startsWith(begins)).toBe(true);
    says(`its tip begins "${begins}"`);
    expect(orders).toContain('press\t2 STOOD-DOWN AIR GROUPS MISSED A FIGHT');
    expect(page().headline).toBe('Enough for 1 month at this rate');
    says('headed "Enough for 1 month at this rate"');
    const mine = can().find((r) => r.buttons.some((b) => b.act === 'ground:up'))!;
    expect(mine.lines.join(' ').endsWith('Since last month there was fighting within reach of 1st Air Brigade and 2nd Air Division.')).toBe(true);
    says('now ends "Since last month there was fighting within reach of 1st Air Brigade and 2nd Air Division."');
    expect(orders).toContain('press\tALL BACK ON PATROL\tdoes');
    const up = TC().act('ground:up') as { ok: boolean; note: string };
    expect([up.ok, up.note]).toEqual([true, 'Five air groups are back on patrol.']);
    says('"Five air groups are back on patrol."');
    expect(resting()).toEqual([]);
    expect(out().titles.filter((t) => t.startsWith('Aircraft'))).toEqual(['Aircraft · 13.8']);
    says('one line for the aircraft again, "Aircraft · 13.8"');
    expect(list().some((r) => /STOOD-DOWN/.test(r.t))).toBe(false);
    says('The amber row of the stood-down groups is gone from the chief\'s list');
  }, 600000);

  it('the Options steps open the shelf the switch stands on', () => {
    expect(orders.slice(-4)).toEqual(['press\tMENU', 'press\tOPTIONS', 'press\tTHE AIR', 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("groundedrule"), TEXT("Grounded aircraft burn less")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("groundedrule"), TEXT("air") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("air"), TEXT("THE AIR")');
    says('the switch "Grounded aircraft burn less" reads ON');
  });
});
